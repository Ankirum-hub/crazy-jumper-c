#include "death.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cj.h"
#include "draw.h"
#include "explorer.h"
#include "foes.h"
#include "sfx.h"
#include "sprite.h"

#define TILE CJ_TILE
#define WH 480
#define LAVA '!'
#define OL 0x26160eff

/* game.js: MELT, BURN, SOUL, DRAIN, PIT */
#define MELT_DUR 1.75
#define MELT_END 2.85
#define MELT_POP 0.32
#define BURN_RUN 1.2
#define BURN_COLLAPSE 1.75
#define BURN_END 2.95
#define SOUL_GRAB 0.3
#define SOUL_S0 0.32
#define SOUL_S1 1.5
#define SOUL_BONES 1.62
#define SOUL_COLLAPSE 2.5
#define SOUL_END 3.45
#define DRAIN_LATCH 0.28
#define DRAIN_S0 0.32
#define DRAIN_S1 2.05
#define DRAIN_FALL 2.15
#define DRAIN_END 3.35
#define PIT_GRAB 0.16
#define PIT_SLIP1 0.8
#define PIT_SLIP 1.2
#define PIT_END 2.1

#define JAWS 5          /* death/skel<j>: the skeleton's jaw dropping */
#define FEED_P 6        /* death/bat_feed<p>_<i>: plumpness steps and wing frames */
#define FEED_F 8
#define FAT_F 12

static double R(void) { return cj_rand(); }
static double smooth(double a, double b, double x) { double k = fmax(0, fmin(1, (x - a) / (b - a))); return k * k * (3 - 2 * k); }
static double clamp01(double x) { return fmax(0, fmin(1, x)); }
static int frame_of(double t, double freq, int n) {
    double u = fmod(t * freq, CJ_TAU);
    if (u < 0) u += CJ_TAU;
    return (int)(u / CJ_TAU * n) % n;
}
static void glow(double x, double y, double r, CjColor c, double a, int add) {
    spr_draw_ex(spr("objects", "glow"), x, y, 0, r / 32, r / 32, col_alpha(c, a), add ? CJ_BLEND_ADD : 0);
}
static void rumble(const CjDx *d, float strong, float weak, int ms) { if (d->rumble) plat_rumble(strong, weak, ms); }

static CjParticle *part(CjFx *fx, CjFxKind kind, double x, double y, double vx, double vy, double drag, double life, double size, CjColor c) {
    CjParticle *q = fx_spawn(fx, kind, x, y);
    if (!q) return NULL;
    q->vx = vx; q->vy = vy; q->drag = drag; q->life = life; q->size = size; q->color = c;
    return q;
}
static void smoke(CjFx *fx, double x, double y, double vx, double vy, double drag, double life, double size, CjColor c, double alpha) {
    CjParticle *q = part(fx, FX_SMOKE, x, y, vx, vy, drag, life, size, c);
    if (q) q->alpha = alpha;
}
static void text(CjFx *fx, const char *s, double x, double y, double vy, double drag, double life, double size, CjColor c) {
    CjParticle *q = part(fx, FX_TEXT, x, y, 0, vy, drag, life, size, c);
    if (q) snprintf(q->text, sizeof q->text, "%s", s);
}

/* ---------- the explorer in an offscreen layer (spriteCtx), to tint him as a whole ---------- */

static int body_layer(void) {
    static int layer = -2;
    if (layer == -2) layer = plat_layer(64, 64);
    return layer;
}
static CjExplorerPose dx_pose(const CjDx *d, double t) {
    CjExplorerPose o;
    memset(&o, 0, sizeof o);
    o.facing = d->facing; o.on_ground = 1; o.sx = o.sy = 1; o.alpha = 1; o.t = t;
    o.pose = POSE_SHOCK; o.face = FACE_SHOCK;
    return o;
}
/* draws him into the layer, his feet at (32, 60); the tints follow until layer_done. Returns 0 without layers. */
static int layer_begin(const CjExplorerPose *o) {
    int l = body_layer();
    if (l < 0) return 0;
    plat_layer_begin(l);
    draw_explorer(32, 60, o);
    return 1;
}
static void layer_tint(CjColor c) { draw_vgrad(0, 0, 64, 64, c, c, CJ_BLEND_ATOP); }
/* the layer at (x, y) (its top-left corner), turned by angle about (cx, cy) of it and scaled by (sx, sy) */
static void layer_draw(double x, double y, double sx, double sy, double angle, double cx, double cy, double alpha) {
    CjRect d;
    d.x = (float)x; d.y = (float)y; d.w = (float)(64 * sx); d.h = (float)(64 * sy);
    plat_draw_image_ex(body_layer(), NULL, &d, (float)angle, (float)(cx * sx), (float)(cy * sy), col_alpha(0xffffffff, alpha), 0);
}

/* ---------- melting in lava ---------- */

static double melt_floor(const CjWorld *w, double cx, double feet, int *lava) {
    int tx = (int)floor(cx / TILE), ty;
    for (ty = (int)fmax(0, floor((feet - 8) / TILE)); ty < CJ_ROWS; ty++) {
        int c;
        if (ty * TILE < feet - 8) continue;
        c = tile_code(w, tx, ty) & 127;
        if (c == LAVA) { *lava = 1; return ty * TILE; }
        if (CJ_SOLID[c] || CJ_KILL[c]) { *lava = 0; return ty * TILE; }
    }
    *lava = 0;
    return WH + 40;
}

static void start_melt(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p) {
    static const CjColor HOT[] = {0xffd27aff, 0xff8a2aff, 0xffffffff};
    double cx = p->x + p->w / 2, feet = p->y + p->h, fy, hx;
    int lava;
    fy = melt_floor(w, cx, feet, &lava);
    d->kind = DX_MELT;
    d->x = cx; d->floor_y = lava ? fmax(feet, fy) : fy; d->y = fmin(feet, d->floor_y);
    d->vy = fmax(0, p->vy) * 0.3; d->lava = lava; d->surface = fy; d->clip = fy + 3;
    hx = cx - p->facing * 12; /* the hat lands beside the body, still over the lava when there is lava */
    if (lava) {
        int ty = (int)floor(fy / TILE), a = (int)floor(cx / TILE), b = a;
        while (a > 0 && (tile_code(w, a - 1, ty) & 127) == LAVA) a--;
        while (b < w->cols - 1 && (tile_code(w, b + 1, ty) & 127) == LAVA) b++;
        hx = fmax(a * TILE + 9, fmin((b + 1) * TILE - 9, hx));
    }
    d->has_hat = 1;
    d->hat.state = 0; d->hat.x = cx + 1.2 * p->facing; d->hat.tx = hx; d->hat.y = feet - 27; d->hat.g = 640;
    d->hat.float_y = lava ? fy + 2 : fy - 2.6;
    sfx_play("sizzle"); sfx_play("melt");
    rumble(d, 0.85f, 0.7f, 260); /* a jolt, then a low melting buzz (at 0.26 s) */
    fx_sparks(fx, cx, fmin(feet, fy), 14, HOT, 3, 150, 0.5);
}

static void melt_state(const CjDx *d, double *k, double *m, double *squash) {
    *k = fmin(1, d->t / MELT_DUR); *m = smooth(0.1, 1, *k); *squash = 1 - 0.88 * *m;
}

static void update_melt(CjDx *d, CjFx *fx, double dt) {
    static const CjColor HOT[] = {0xffd27aff, 0xff8a2aff};
    double k, m, squash, spread, base, top;
    CjDxHat *h = &d->hat;
    CjParticle *q;
    melt_state(d, &k, &m, &squash);
    spread = 1 + 1.6 * m;
    if (d->y < d->floor_y) { d->vy += 1100 * dt; d->y = fmin(d->floor_y, d->y + d->vy * dt); }
    d->sink = d->lava ? 12 * smooth(0.6, 1, k) : 0;
    base = d->y + d->sink; top = base - 34 * squash;
    d->steam -= dt; d->drip -= dt;
    if (d->steam <= 0 && d->t < 2.2) {
        d->steam = 0.05;
        smoke(fx, d->x + (R() - 0.5) * 12 * spread, fmin(top, d->lava ? d->surface : top) - 2, (R() - 0.5) * 14, -32 - R() * 22, 0.5, 0.9 + R() * 0.4, 2.5 + R() * 2.5, 0xf4eee8ff, 0.45);
        if (d->lava) part(fx, FX_BUBBLE, d->x + (R() - 0.5) * 30, d->surface + 5, 0, 0, 0, 0.45 + R() * 0.3, 2 + R() * 2.5, 0xffffffff);
    }
    if (d->drip <= 0 && m > 0.05 && k < 0.95) { /* molten drops running off the body */
        double side = R() < 0.5 ? -1 : 1, y0 = base - (6 + R() * 18) * squash;
        d->drip = 0.07;
        if ((q = part(fx, FX_DOT, d->x + side * (4 + R() * 4) * (1 + 0.8 * m), y0, side * 6, 10, 0, sqrt(2 * fmax(1, base - y0) / 420) + 0.05, 1.3 + R() * 0.8, R() < 0.5 ? 0xffc04aff : 0xff7a22ff)) != NULL) q->g = 420;
    }
    if (h->state == 0) {
        h->y = base - 27 * squash;
        if (d->t >= MELT_POP) { /* pops off as the head starts to melt, does one turn and lands flat */
            double vy0 = 140, air = (vy0 + sqrt(vy0 * vy0 + 2 * h->g * fmax(0, h->float_y - h->y))) / h->g;
            h->state = 1; h->vy = -vy0; h->vx = (h->tx - h->x) / air; h->vr = -d->facing * CJ_TAU / air;
        }
    } else if (h->state == 1) {
        h->vy += h->g * dt; h->y += h->vy * dt; h->x += h->vx * dt; h->rot += h->vr * dt;
        if (h->vy > 0 && h->y >= h->float_y) {
            h->y = h->float_y; h->x = h->tx; h->state = 2; h->rot = 0; h->t0 = d->t;
            fx_sparks(fx, h->x, h->float_y, 6, HOT, 2, 70, 0.35);
        }
    } else {
        double st = d->t - h->t0;
        h->rot = sin(st * 3.1) * 0.1 * exp(-st * 0.8); h->y = h->float_y + sin(st * 2.6) * 0.7;
        if (d->lava && d->t > 2.0) h->sink = fmin(14, (d->t - 2.0) * 22);
        if (R() < dt * 9) smoke(fx, h->x + (R() - 0.5) * 10, h->y - 6, (R() - 0.5) * 8, -24 - R() * 14, 0.5, 1, 2 + R() * 1.5, 0x3d3533ff, 0.45);
    }
    if (d->lava && d->blubs == 0 && d->t > 1.72) {
        d->blubs = 1; sfx_play("blub");
        if ((q = part(fx, FX_RIPPLE, d->x, d->surface + 3.5, 0, 0, 0, 0.5, 24, 0xffe08aff)) != NULL) (void)q;
    }
    if (d->lava && d->blubs == 1 && d->t > 2.05) { d->blubs = 2; sfx_play("blub"); part(fx, FX_BUBBLE, h->x, d->surface + 3, 0, 0, 0, 0.6, 5, 0xffffffff); }
    d->at_x = d->x; d->at_y = base - 8;
}

static void draw_melt(const CjDx *d) {
    double k, m, squash, base;
    const CjDxHat *h = &d->hat;
    CjRect clip = {-20, -20, 680, 0};
    melt_state(d, &k, &m, &squash);
    base = d->y + d->sink;
    clip.h = (float)(d->clip + 20);
    glow(d->x, base - 10, 34, 0xff7828ff, 0.55 * (1 - k * 0.5), 1);
    if (!d->lava) { /* a puddle on the ground, cooling down */
        double c = clamp01((d->t - MELT_DUR) / 0.9);
        draw_ellipse(d->x, base - 0.8, 4 + 15 * m, 1.2 + 2 * m, col_mix(0xff8a2aff, 0x56281aff, c), 0);
        draw_ellipse(d->x - 2, base - 1.4, 1.5 + 6 * m, 0.5 + 0.6 * m, col_alpha(0xffeca0ff, 0.7 * (1 - c)), 0);
    }
    if (squash > 0.13 || !d->lava) {
        CjExplorerPose o = dx_pose(d, d->t);
        o.no_hat = 1;
        if (layer_begin(&o)) {
            CjColor glowc = col_alpha(CJ_RGBA(255, 236, 150, 255), 0.25 + 0.65 * m);
            CjVertex v[22 * 4];
            int idx[22 * 6], i, nv = 0, ni = 0;
            const double top = 22, bot = 61, rows = 22, hs = (bot - top) / rows;
            layer_tint(col_alpha(CJ_RGBA(255, (int)lround(118 - 58 * m), 30, 255), fmin(0.72, 0.15 + d->t * 0.75)));
            draw_vgrad(0, 26, 64, 35, CJ_RGBA(255, 240, 170, 0), glowc, CJ_BLEND_ATOP);
            draw_vgrad(0, 61, 64, 3, glowc, glowc, CJ_BLEND_ATOP);
            plat_layer_end();
            /* cut into rows, the lower ones spreading out into a puddle, a wave running up them */
            for (i = 0; i < rows; i++) {
                double sy0 = top + i * hs, hgt = fmax(0, (60 - sy0) / (60 - top));
                double spread = 1 + m * 1.6 * (1 - hgt) * (1 - hgt) - 0.12 * m * hgt, wave = sin(hgt * 7 + d->t * 7) * 1.8 * m;
                double x0 = d->x - 32 * spread + wave, y0 = base - (60 - sy0) * squash, x1 = x0 + 64 * spread, y1 = y0 + hs * squash + 0.35;
                float v0 = (float)(sy0 / 64), v1 = (float)((sy0 + hs) / 64);
                CjVertex a = {(float)x0, (float)y0, 0xffffffff, 0, v0}, b = {(float)x1, (float)y0, 0xffffffff, 1, v0};
                CjVertex c = {(float)x1, (float)y1, 0xffffffff, 1, v1}, e = {(float)x0, (float)y1, 0xffffffff, 0, v1};
                v[nv] = a; v[nv + 1] = b; v[nv + 2] = c; v[nv + 3] = e;
                idx[ni++] = nv; idx[ni++] = nv + 1; idx[ni++] = nv + 2; idx[ni++] = nv; idx[ni++] = nv + 2; idx[ni++] = nv + 3;
                nv += 4;
            }
            if (d->lava) plat_clip(&clip);
            plat_draw_triangles(body_layer(), v, nv, idx, ni, 0);
            if (d->lava) plat_clip(NULL);
        }
    }
    if (d->lava) draw_ellipse_line(d->x, d->surface + 3.5, 8 + 11 * m, 1.5 + 1.2 * m, 1.4, col_alpha(0xfff0aaff, 0.85 * (1 - k * 0.6)));
    if (d->lava && h->state == 2) plat_clip(&clip);
    spr_draw_ex(spr("explorer", "hat_safari"), h->x, h->y + h->sink, h->rot, d->facing, 1, 0xffffffff, 0);
    if (d->lava && h->state == 2) plat_clip(NULL);
}

/* ---------- level 9's fireball: he catches fire, runs about, chars black and crumbles into ash ---------- */

static void start_burn(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p, int b) {
    static const CjColor HOT[] = {0xffd27aff, 0xff8a2aff, 0xffffffff};
    d->kind = DX_BURN;
    d->dir = p->facing;
    if (b >= 0 && b < w->nbullets) { /* the fireball bursts on him */
        CjBullet *u = &w->bullets[b];
        if (u->vx) d->dir = u->vx > 0 ? 1 : -1;
        fx_sparks(fx, u->x, u->y, 18, HOT, 3, 210, 0.45);
        part(fx, FX_RING, u->x, u->y, 0, 0, 0, 0.3, 34, 0xffd27aff);
        memmove(u, u + 1, sizeof *u * (size_t)(w->nbullets - b - 1));
        w->nbullets--;
    }
    if (p->on_ground) { p->vy = -210; p->on_ground = 0; } /* jumps with the shock */
    d->x = p->x + p->w / 2; d->y = p->y + p->h;
    sfx_play("ignite"); sfx_play("burn");
    rumble(d, 0.8f, 0.6f, 240);
    d->flash = 0.5; d->flash_col = CJ_RGBA(255, 150, 40, 255);
}

/* the flames' size: they flare up, rage while he runs, dwindle, then small flames on the ash */
static double burn_fire(double t) {
    if (t < 0.18) return t / 0.18;
    if (t < 1.3) return 1;
    if (t < BURN_COLLAPSE) return 1 - 0.6 * (t - 1.3) / (BURN_COLLAPSE - 1.3);
    return 0.4 * fmax(0, 1 - (t - BURN_COLLAPSE) / 0.9);
}

static void update_burn(CjDx *d, CjWorld *w, CjFx *fx, double dt) {
    CjPlayer *p = &w->player;
    double fire, top;
    CjDxHat *h = &d->hat;
    if (!d->collapsed) {
        int running = d->t > 0.12 && d->t < BURN_RUN, dd = (int)floor((d->t - 0.12) / 0.3) % 2 == 0 ? d->dir : -d->dir;
        CjPlayInput inp;
        memset(&inp, 0, sizeof inp);
        inp.left = running && dd < 0; inp.right = running && dd > 0;
        d->acc += dt;
        while (d->acc >= CJ_DT) { d->acc -= CJ_DT; world_step_player(w, p, &inp, CJ_DT); }
        d->facing = p->facing; d->phase += fabs(p->vx) * dt * 0.1;
        d->x = p->x + p->w / 2; d->y = fmin(p->y + p->h, WH + 40);
    }
    fire = burn_fire(d->t); top = d->collapsed ? 10 : 30;
    d->ember -= dt;
    if (fire > 0.05 && d->ember <= 0) {
        CjParticle *q;
        d->ember = 0.035;
        if ((q = part(fx, FX_SPARK, d->x + (R() - 0.5) * 16, d->y - 4 - R() * top, (R() - 0.5) * 34, -60 - R() * 90, 1, 0.45 + R() * 0.5, 0.9 + R() * 1.2, R() < 0.5 ? 0xffd27aff : 0xff7a22ff)) != NULL) q->g = -15;
    }
    d->smoke -= dt;
    if (d->smoke <= 0 && d->t > 0.25 && d->t < BURN_END - 0.3) {
        d->smoke = d->collapsed ? 0.09 : 0.055;
        smoke(fx, d->x + (R() - 0.5) * 10, d->y - top - 2 - R() * 6, (R() - 0.5) * 12, -28 - R() * 22, 0.5, 1.1 + R() * 0.4, 2.4 + R() * 2.2, 0x2c2422ff, 0.5);
    }
    if (!d->collapsed && d->t >= BURN_COLLAPSE) {
        static const CjColor ASH[] = {0x1d1817ff, 0x2f2826ff, 0x4a413dff, 0x6c625cff}, EMBER[] = {0xff7a22ff, 0xffd27aff};
        int i;
        d->collapsed = 1;
        sfx_play("poof"); rumble(d, 0.3f, 0.2f, 160);
        for (i = 0; i < 34; i++) {
            CjParticle *q = part(fx, FX_PIECE, d->x + (R() - 0.5) * 12, d->y - 2 - R() * 28, (R() - 0.5) * 100, -R() * 70, 0.6, 0.8 + R() * 0.7, 1.5 + R() * 2.6, ASH[i % 4]);
            if (q) { q->g = 820; q->vr = (R() - 0.5) * 12; q->floor = d->y - 0.6; }
        }
        for (i = 0; i < 9; i++) smoke(fx, d->x + (R() - 0.5) * 18, d->y - 6 - R() * 20, (R() - 0.5) * 30, -18 - R() * 26, 0.8, 1 + R() * 0.5, 4 + R() * 3, 0x3a322fff, 0.55);
        fx_sparks(fx, d->x, d->y - 12, 10, EMBER, 2, 90, 0.5);
        d->has_hat = 1;
        memset(h, 0, sizeof *h);
        h->x = d->x + 1.2 * d->facing; h->y = d->y - 27; h->vy = -80; h->g = 760; h->float_y = d->y - 6.6;
    }
    if (d->has_hat && h->state == 0) {
        h->vy += h->g * dt; h->y += h->vy * dt;
        if (h->vy > 0 && h->y >= h->float_y) {
            h->y = h->float_y; h->state = 2; h->squash = 1;
            sfx_play("bonk"); fx_dust(fx, h->x, d->y - 1, 6, 14, CJ_RGBA(120, 110, 105, 255));
        }
    } else if (d->has_hat) {
        h->squash = fmax(0, h->squash - dt * 5); h->smoke -= dt;
        if (h->smoke <= 0) { h->smoke = 0.16; smoke(fx, h->x + (R() - 0.5) * 8, h->y - 6, (R() - 0.5) * 6, -22 - R() * 10, 0.5, 1, 1.8 + R() * 1.2, 0x3d3533ff, 0.4); }
    }
    d->at_x = d->x; d->at_y = d->y - 8;
}

/* drawFlames: tongues of fire, additive; front: a thinner layer licking the body's sides */
static void flames(double x, double y, double hw, double h, double t, double k, int front) {
    static const struct { CjColor c; double a, sc; } BACK[] = {{0xff4012ff, 0.5, 1}, {0xff9226ff, 0.55, 0.74}, {0xffeca0ff, 0.7, 0.44}},
                                                      FRONT[] = {{0xff5418ff, 0.4, 0.8}, {0xffaa3cff, 0.38, 0.5}};
    int L, nl = front ? 2 : 3, i;
    if (k <= 0.01) return;
    if (!front) glow(x, y - h * 0.4, h * 0.95, 0xff6e1eff, 0.42 * k, 1);
    for (L = 0; L < nl; L++) {
        CjColor c = front ? FRONT[L].c : BACK[L].c;
        double al = front ? FRONT[L].a : BACK[L].a, sc = front ? FRONT[L].sc : BACK[L].sc;
        c = col_alpha(c, al * fmin(1, k * 1.4));
        for (i = 0; i < 7; i++) {
            double u = (i + 0.5) / 7 * 2 - 1, ph = t * (8 + i * 1.1) + i * 2.4 + sc * 3, pts[2 * 32];
            double fh, fw, fx, base, tx, ty;
            int n = 1;
            if (front && fabs(u) < 0.5) continue;
            fh = h * sc * k * (0.55 + 0.45 * fabs(sin(ph))) * (1 - 0.4 * u * u);
            fw = hw * 0.46 * (0.75 + 0.25 * sc) * (0.85 + 0.15 * sin(ph * 0.7));
            fx = x + u * hw * (0.55 + 0.45 * sc) + sin(ph * 1.3) * 1.2; base = y - 1 - (1 - u * u) * h * 0.12;
            tx = fx + sin(ph * 0.9 + u) * fw * 0.9; ty = base - fh;
            pts[0] = fx; pts[1] = base - fh * 0.3; /* the fan's middle */
            pts[2] = fx - fw; pts[3] = base; n = 2;
            n += quad_points(pts + n * 2, 32 - n, fx - fw, base, fx - fw * 1.15, base - fh * 0.5, tx, ty, 8);
            n += quad_points(pts + n * 2, 32 - n, tx, ty, fx + fw * 1.15, base - fh * 0.5, fx + fw, base, 8);
            n += quad_points(pts + n * 2, 32 - n, fx + fw, base, fx, base + fw * 0.7, fx - fw, base, 6);
            draw_poly(pts, n, c, CJ_BLEND_ADD);
        }
    }
}

/* drawAshHeap: k its growth, hot the embers' glow */
static void ash_heap(double x, double y, double k, double t, double hot) {
    double hw = 13 * (0.55 + 0.45 * k), hh = 7.5 * k;
    int i;
    if (k <= 0) return;
    spr_draw_ex(spr("death", "ash_heap"), x, y, 0, 0.55 + 0.45 * k, fmax(0.15, k), 0xffffffff, 0);
    if (hot <= 0 || hh < 0.3) return;
    for (i = 0; i < 6; i++) {
        double ex = x + sin(i * 7.3) * hw * 0.62, ey = y - 1.2 - fabs(cos(i * 3.1)) * hh * 0.55, s = sin(t * 5.5 + i * 2.1), a = hot * (0.35 + 0.65 * s * s);
        glow(ex, ey, 4, 0xff6e1eff, a, 1);
        draw_ellipse(ex, ey, 0.9, 0.65, col_alpha(0xffcd6eff, a), CJ_BLEND_ADD);
    }
}

static void draw_burn(const CjDx *d, double T) {
    double fire = burn_fire(d->t), ch = smooth(0.1, 1.3, d->t), x = d->x, y = d->y + 0.5;
    const CjDxHat *h = &d->hat;
    glow(x, y - 4, 30, 0xff7828ff, 0.4 * fire, 1);
    flames(x, y, d->collapsed ? 9 : 13, d->collapsed ? 13 : 42, T, fire, 0); /* behind the body */
    if (!d->collapsed) {
        int panic = d->t < BURN_RUN, i;
        CjExplorerPose o = dx_pose(d, T);
        o.pose = panic ? POSE_PANIC : POSE_SHOCK; o.phase = d->phase;
        if (layer_begin(&o)) {
            layer_tint(CJ_RGBA(28, 20, 18, (int)lround(255 * 0.93 * ch)));
            if (ch > 0.25) /* glowing cracks in the charred body */
                for (i = 0; i < 9; i++) {
                    double s = sin(T * 7 + i * 2.3), a = fmin(1, (ch - 0.25) * 2) * (0.3 + 0.7 * s * s);
                    draw_ellipse(32 + sin(i * 12.9) * 6.5, 56 - fmod(i * 4.1, 30), 1 + (i % 2) * 0.6, 0.8, col_alpha(CJ_RGBA(255, 120 + (i % 3) * 40, 40, 255), a), CJ_BLEND_ATOP);
                }
            plat_layer_end();
            layer_draw(x - 32 + (panic ? 0 : sin(T * 70) * 0.7), y - 60, 1, 1, 0, 0, 0, 1);
        }
        flames(x, y, 12, 26, T, fire, 1);
    } else ash_heap(x, y, smooth(BURN_COLLAPSE, BURN_COLLAPSE + 0.22, d->t), T, fmax(0, 1 - (d->t - BURN_COLLAPSE) / 1.1));
    if (d->has_hat)
        spr_draw_ex(spr("death", "hat_burnt"), h->x, h->y + 0.5, h->state == 0 ? sin(d->t * 15) * 0.25 : 0,
                    d->facing * (1 + 0.2 * h->squash), 1 - 0.25 * h->squash, 0xffffffff, 0);
}

/* ---------- ghosts: one touch and the ghost sucks his soul out; the body turns to bones and falls apart ---------- */

static void start_soul(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p, int gi) {
    double cx = p->x + p->w / 2;
    d->kind = DX_SOUL;
    d->who = gi >= 0 && gi < w->nghosts ? gi : -1;
    d->side = d->who >= 0 ? (w->ghosts[gi].x + 16 >= cx ? 1 : -1) : -p->facing;
    if (d->who >= 0) { d->w0x = w->ghosts[gi].x; d->w0y = w->ghosts[gi].y; }
    d->x = cx; d->y = fmin(p->y + p->h, WH + 40);
    sfx_play("soul"); rumble(d, 0.2f, 0.55f, 1300);
    text(fx, "!", cx + 2, p->y - 12, -50, 3, 0.7, 26, 0xff3b3bff);
}

static void bone(CjDx *d, CjFx *fx, const char *name, double dx, double dy, double lift) {
    CjParticle *q = fx_spawn(fx, FX_PART, d->x + dx * d->facing, d->y + dy);
    if (!q) return;
    q->part = name; q->vx = (R() - 0.5) * 80; q->vy = -30 - R() * 70; q->g = 900; q->drag = 0.3; q->vr = (R() - 0.5) * 9;
    q->life = 1.8; q->flip = d->facing; q->floor = d->y - lift;
    if (strcmp(name, "skull") == 0) { q->vy = -90; q->vx = d->facing * 40; }
    if (strcmp(name, "hat") == 0) { q->vy = -150; q->vx = -d->facing * 55; q->vr = -d->facing * 6; }
}

static void update_soul(CjDx *d, CjWorld *w, CjFx *fx, double dt) {
    CjPlayer *p = &w->player;
    if (!d->collapsed) { /* caught mid-jump: the body still comes down */
        CjPlayInput none;
        memset(&none, 0, sizeof none);
        d->acc += dt;
        while (d->acc >= CJ_DT) { d->acc -= CJ_DT; world_step_player(w, p, &none, CJ_DT); }
        d->x = p->x + p->w / 2; d->y = fmin(p->y + p->h, WH + 40);
    }
    if (d->who >= 0) { /* glides up beside his head and stays there, bobbing */
        CjGhost *g = &w->ghosts[d->who];
        double k = smooth(0, SOUL_GRAB, d->t), tx = d->x + d->side * 24 - 16, ty = d->y - 58;
        g->x = d->w0x + (tx - d->w0x) * k; g->y = d->w0y + (ty - d->w0y) * k + sin(d->t * 5) * 1.5 * k;
        g->px = g->x; g->py = g->y; g->dir = -d->side;
    }
    if (!d->gulped && d->t >= SOUL_S1) { d->gulped = 1; sfx_play("gulp"); rumble(d, 0.4f, 0.2f, 120); }
    if (!d->boned && d->t >= SOUL_BONES) { d->boned = 1; fx_dust(fx, d->x, d->y - 14, 8, 20, CJ_RGBA(200, 200, 215, 255)); }
    if (!d->collapsed && d->t >= SOUL_COLLAPSE) {
        d->collapsed = 1; sfx_play("bones"); rumble(d, 0.3f, 0.15f, 160);
        bone(d, fx, "bone", -3.2, -7.5, 1.3); bone(d, fx, "bone", 2.6, -7.5, 1.3); bone(d, fx, "bone", -4, -13, 1.3); bone(d, fx, "bone", 4.2, -13, 1.3);
        bone(d, fx, "pelvis", 0, -7.6, 1.8); bone(d, fx, "ribs", 0, -12.8, 3); bone(d, fx, "skull", 2.4, -24, 5.6); bone(d, fx, "hat", 0, -27, 2.6);
        fx_dust(fx, d->x, d->y, 10, 26, CJ_RGBA(240, 225, 205, 255));
    }
    d->at_x = d->x; d->at_y = d->y - 12;
}

static void draw_soul(const CjDx *d, const CjWorld *w, double T) {
    double k = smooth(SOUL_S0, SOUL_S1, d->t), mx, my, bx = d->x, by = d->y - 13;
    const CjGhost *g = d->who >= 0 ? &w->ghosts[d->who] : NULL;
    mx = g ? g->x + 16 + g->dir * 2 : d->x + d->side * 24;
    my = g ? g->y + 22 : d->y - 36;
    if (d->t < SOUL_BONES) { /* the body, emptied: it greys and trembles */
        CjExplorerPose o = dx_pose(d, T * 3);
        if (layer_begin(&o)) {
            layer_tint(col_alpha(CJ_RGBA(150, 155, 172, 255), 0.8 * k));
            plat_layer_end();
            layer_draw(d->x - 32 + (d->t > SOUL_S0 ? sin(T * 70) * 0.6 : 0), d->y + 0.5 - 60, 1, 1, 0, 0, 0, 1 - smooth(SOUL_BONES - 0.12, SOUL_BONES, d->t));
        }
    }
    if (d->t >= SOUL_BONES - 0.12 && !d->collapsed) { /* the skeleton, its jaw dropping, the hat still on */
        char name[16];
        snprintf(name, sizeof name, "skel%d", (int)lround(smooth(SOUL_BONES, SOUL_BONES + 0.3, d->t) * (JAWS - 1)));
        spr_draw_ex(spr("death", name), d->x, d->y + 0.5, 0, d->facing, 1, col_alpha(0xffffffff, smooth(SOUL_BONES - 0.12, SOUL_BONES + 0.04, d->t)), 0);
        spr_draw_ex(spr("explorer", "hat_safari"), d->x + 1.2 * d->facing, d->y - 26.5, 0, d->facing, 1, 0xffffffff, 0);
    }
    if (d->t > SOUL_S0 && d->t < SOUL_S1 + 0.04) { /* the soul: a pale copy of him drawn out of the chest into the ghost's mouth */
        double u = k * k, sx = bx + (mx - bx) * u, sy = by + (my - by) * u - sin(u * CJ_PI) * 12, sc = fmax(0.05, 1 - 0.9 * u);
        double scx = sc * (1 + 0.6 * sin(u * CJ_PI)), scy = sc * (1 - 0.15 * sin(u * CJ_PI));
        CjExplorerPose o = dx_pose(d, T * 3);
        int i;
        for (i = 0; i < 12; i++) { /* the stream */
            double q = fmod(T * 1.7 + i / 12.0, 1), qx = bx + (mx - bx) * q, qy = by + (my - by) * q - sin(q * CJ_PI) * 12 + sin(q * 13 + T * 9) * 2.5;
            glow(qx, qy, 5, CJ_RGBA(170, 220, 255, 255), 0.6 * sin(q * CJ_PI) * fmin(1, (d->t - SOUL_S0) * 5), 1);
        }
        glow(sx, sy, 8 + 20 * sc, CJ_RGBA(150, 210, 255, 255), 0.55, 1);
        o.no_hat = 1;
        if (layer_begin(&o)) {
            layer_tint(col_alpha(CJ_RGBA(205, 236, 255, 255), 0.9));
            plat_layer_end();
            layer_draw(sx - 32 * scx, sy - 47 * scy, scx, scy, atan2(my - by, mx - bx) * 0.35 * u, 32, 47, 0.78);
        }
    }
    if (g) { /* the ghost last, so the soul vanishes into its mouth */
        double mouth = smooth(0.12, 0.34, d->t) * (1 - smooth(SOUL_S1 - 0.04, SOUL_S1 + 0.12, d->t)), e = d->t - SOUL_S1;
        double swell = e > 0 && e < 0.35 ? 1 + 0.22 * sin(e / 0.35 * CJ_PI) : 1;
        foes_draw_ghost(g->x, g->y, g->dir, T, 0, foes_ghost_suit(w), swell, mouth);
    }
}

/* ---------- bats: it latches onto his neck and drinks him dry; the husk keels over, the bat burps and flutters off ---------- */

static void start_drain(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p, int bi) {
    double cx = p->x + p->w / 2;
    d->kind = DX_DRAIN;
    d->who = bi >= 0 && bi < w->nbats ? bi : -1;
    d->side = d->who >= 0 ? (w->bats[bi].x >= cx ? 1 : -1) : p->facing;
    if (d->who >= 0) { d->w0x = w->bats[bi].x; d->w0y = w->bats[bi].y; }
    d->x = cx; d->y = fmin(p->y + p->h, WH + 40);
    sfx_play("bite"); sfx_play("screech"); rumble(d, 0.35f, 0.4f, 150);
    text(fx, "!", cx + 2, p->y - 12, -50, 3, 0.7, 26, 0xff3b3bff);
}

static void update_drain(CjDx *d, CjWorld *w, CjFx *fx, double dt) {
    CjPlayer *p = &w->player;
    double k = smooth(DRAIN_S0, DRAIN_S1, d->t);
    CjBat *b = d->who >= 0 ? &w->bats[d->who] : NULL;
    if (!d->fell) { /* caught mid-jump: he still comes down, bat and all */
        CjPlayInput none;
        memset(&none, 0, sizeof none);
        d->acc += dt;
        while (d->acc >= CJ_DT) { d->acc -= CJ_DT; world_step_player(w, p, &none, CJ_DT); }
        d->x = p->x + p->w / 2; d->y = fmin(p->y + p->h, WH + 40);
    }
    if (b) {
        if (!d->fell) { /* clinging to the side of his neck, which gets thinner */
            double m = smooth(0, DRAIN_LATCH, d->t), tx = d->x + d->side * (7.6 - 2.6 * k), ty = d->y - 19.5 + 2 * k;
            b->x = d->w0x + (tx - d->w0x) * m; b->y = d->w0y + (ty - d->w0y) * m; b->dir = -d->side;
        } else { /* off it goes, heavy and wobbly */
            double e = d->t - d->fall_t;
            b->x += d->side * (50 + 70 * fmin(1, e)) * dt; b->y += (-120 + sin(e * 8) * 50) * dt; b->dir = d->side;
        }
        b->px = b->x; b->py = b->y;
    }
    if (d->t >= DRAIN_S0 && d->t < DRAIN_S1 - 0.1) {
        int n = (int)floor((d->t - DRAIN_S0) / 0.34), i;
        if (n >= d->slurps) {
            d->slurps = n + 1; sfx_play("slurp"); rumble(d, 0.12f, 0.2f, 70);
            for (i = 0; i < 3; i++) {
                CjParticle *q = part(fx, FX_DOT, d->x + d->side * 3, d->y - 18 - 2 * k, d->side * (10 + R() * 30), -30 - R() * 40, 0, 0.28 + R() * 0.2, 0.9 + R() * 0.7, 0xcf1530ff);
                if (q) q->g = 500;
            }
        }
        if (R() < dt * 12 * k) part(fx, FX_DUST, d->x + (R() - 0.5) * 12 * (1 - 0.4 * k), d->y - R() * 26, (R() - 0.5) * 16, -8 - R() * 14, 3, 0.5, 1.3, CJ_RGBA(214, 194, 150, 255)); /* dry flakes */
    }
    if (!d->groaned && d->t >= DRAIN_S0 + 0.1) { d->groaned = 1; sfx_play("shrivel"); }
    if (!d->fell && d->t >= DRAIN_FALL) {
        d->fell = 1; d->fall_t = d->t; sfx_play("burp");
        if (b) text(fx, "BURP!", b->x + d->side * 8, b->y - 16, -35, 1.5, 1, 16, 0xff8fa3ff);
    }
    if (d->fell && !d->landed && d->t >= d->fall_t + 0.3) {
        d->landed = 1; sfx_play("crunch"); rumble(d, 0.25f, 0.15f, 120); d->shake = 2;
        fx_dust(fx, d->x + d->facing * 14, d->y, 12, 26, CJ_RGBA(225, 205, 165, 255));
    }
    d->at_x = d->x; d->at_y = d->y - 12;
}

static void draw_drain(const CjDx *d, const CjWorld *w, double T) {
    static const double WRINKLES[][3] = {{-2.6, -26, 2}, {2.8, -25.5, 1.8}, {0.4, -20.5, 2.2}, {-4.4, -14.5, 2.4}, {3.6, -13.5, 2.2},
                                         {-1, -11, 2.6}, {2.4, -8.6, 2}, {-3.2, -5.5, 1.8}, {3, -3.6, 1.6}};
    double k = smooth(DRAIN_S0, DRAIN_S1, d->t);
    const CjBat *b = d->who >= 0 ? &w->bats[d->who] : NULL;
    CjExplorerPose o = dx_pose(d, T * 3);
    o.face = k > 0.8 ? FACE_DEAD : FACE_SHOCK; o.pose = k < 0.7 ? POSE_SHOCK : POSE_NONE;
    o.sx = 1 - 0.38 * k; o.sy = 1 - 0.13 * k;
    if (layer_begin(&o)) { /* drained: pale, then the dull brown of a dried leaf, wrinkled */
        int i;
        layer_tint(col_alpha(CJ_RGBA(196, 172, 128, 255), 0.66 * k));
        if (k > 0.1)
            for (i = 0; i < 9; i++) {
                double cx = 32 + WRINKLES[i][0] * o.sx, cy = 60 + WRINKLES[i][1] * o.sy, l = WRINKLES[i][2], pts[2 * 17];
                int n = 1;
                pts[0] = cx - l; pts[1] = cy;
                n += quad_points(pts + 2, 16, cx - l, cy, cx - l / 3, cy - 1, cx, cy, 8);
                n += quad_points(pts + n * 2, 17 - n, cx, cy, cx + l / 3, cy + 1, cx + l, cy - 0.3, 8);
                draw_polyline(pts, n, 0.7, col_alpha(CJ_RGBA(78, 52, 30, 255), 0.75 * k), CJ_BLEND_ATOP);
            }
        plat_layer_end();
        if (d->fell) { double q = fmin(1, (d->t - d->fall_t) / 0.3); layer_draw(d->x - 32, d->y + 0.5 - 60, 1, 1, d->facing * CJ_PI / 2 * q * q, 32, 60, 1); }
        else layer_draw(d->x - 32 + (d->t > DRAIN_S0 ? sin(T * 60) * 0.5 * (1 - 0.6 * k) : 0), d->y + 0.5 - 60, 1, 1, 0, 0, 0, 1);
    }
    if (b) {
        double gulp = !d->fell && d->t > DRAIN_S0 ? fmax(0, sin((d->t - DRAIN_S0) / 0.34 * CJ_TAU)) * 0.08 : 0, sx = b->dir < 0 ? -1 : 1;
        char name[24];
        if (d->fell) snprintf(name, sizeof name, "bat_fat%d", frame_of(T, 19, FAT_F));
        else snprintf(name, sizeof name, "bat_feed%d_%d", (int)lround(k * (FEED_P - 1)), frame_of(T, 9, FEED_F));
        spr_draw_ex(spr("death", name), b->x, b->y, 0, sx * (1 + gulp), 1 + gulp, 0xffffffff, 0);
    }
}

/* ---------- level 8's floor traps: the floor gives way, he catches the edge, hangs on, slips and drops ---------- */

static void start_pit(CjDx *d, CjWorld *w, CjPlayer *p, int ci) {
    double cx = p->x + p->w / 2;
    const CjCrumble *c;
    int left;
    if (ci < 0 || ci >= w->ncrumbles) return;
    c = &w->crumbles[ci];
    left = cx - c->x0 <= c->x1 - cx;
    d->kind = DX_PIT;
    d->x0 = c->x0; d->x1 = c->x1; d->top = c->y0; d->side = left ? -1 : 1;
    d->from_x = cx; d->from_y = p->y + p->h;
    d->hx = left ? c->x0 + 7 : c->x1 - 7; d->hy = c->y0 + 22;
    d->x = d->hx; d->y = d->hy;
}

static void update_pit(CjDx *d, CjFx *fx, double dt) {
    if (!d->grabbed && d->t >= PIT_GRAB) {
        d->grabbed = 1; sfx_play("grab"); rumble(d, 0.4f, 0.3f, 120);
        fx_dust(fx, d->side < 0 ? d->x0 : d->x1, d->top, 5, 6, CJ_RGBA(206, 198, 218, 255));
    }
    if (!d->slipped && d->t >= PIT_SLIP) { d->slipped = 1; sfx_play("whistle"); fx_dust(fx, d->side < 0 ? d->x0 : d->x1, d->top, 4, 6, CJ_RGBA(206, 198, 218, 255)); }
    if (d->slipped) { d->fall_v += 1500 * dt; d->fall_y += d->fall_v * dt; }
    d->at_x = d->hx; d->at_y = d->top - 12;
}

static void fist(double hx, double hy) {
    double l[4];
    draw_ellipse(hx, hy, 2.6, 2.1, 0xf2bd92ff, 0);
    draw_ellipse_line(hx, hy, 2.6, 2.1, 1.1, OL);
    l[0] = hx - 1; l[1] = hy - 1.6; l[2] = hx - 1; l[3] = hy + 0.4;
    draw_polyline(l, 2, 0.6, col_alpha(CJ_RGBA(80, 40, 20, 255), 0.55), 0);
    l[0] = hx + 0.9; l[2] = hx + 0.9;
    draw_polyline(l, 2, 0.6, col_alpha(CJ_RGBA(80, 40, 20, 255), 0.55), 0);
}

static void draw_pit(const CjDx *d, double T) {
    int hanging = d->grabbed && !d->slipped;
    double x, y;
    CjExplorerPose o = dx_pose(d, T);
    CjRect above = {-50, -50, 740, 0}, hole;
    if (!d->grabbed) { double k = smooth(0, PIT_GRAB, d->t); x = d->from_x + (d->hx - d->from_x) * k; y = d->from_y + (d->hy - d->from_y) * k; } /* drops and lunges for the edge */
    else { x = d->hx + (hanging ? sin(T * 13) * 0.6 : 0); y = d->hy + d->fall_y + (hanging ? fabs(sin(T * 7)) * 1.2 : 0); }
    o.facing = d->side; o.pose = hanging ? POSE_HANG : POSE_SHOCK; o.one_hand = d->t >= PIT_SLIP1;
    /* below the floor line, only the hole shows him */
    above.h = (float)(d->top + 50);
    hole.x = (float)d->x0; hole.y = (float)d->top; hole.w = (float)(d->x1 - d->x0); hole.h = 260;
    plat_clip(&above); draw_explorer(x, y, &o);
    plat_clip(&hole); draw_explorer(x, y, &o);
    plat_clip(NULL);
    if (hanging) { /* fists clinging to the edge of the floor; the last one slides towards the hole before letting go */
        double edge = d->side < 0 ? d->x0 : d->x1, slide = smooth(PIT_SLIP1, PIT_SLIP, d->t) * 3.5;
        fist(edge + d->side * (5.5 - slide), d->top - 1.3);
        if (d->t < PIT_SLIP1) fist(edge + d->side * 1.6, d->top - 1.3 + sin(T * 13) * 0.3);
        spr_draw(spr("death", "sweat"), x - d->side * 8, y - 33 + fmod(T * 1.6, 1) * 5, col_alpha(0xffffffff, 0.95));
    }
}

/* ---------- blood and stakes (levels 7 and 8) ---------- */

/* bleed(): drops that leave a stain where they land */
static void bleed(CjFx *fx, double x, double y, int n, double vx, double vy, double spread, double size) {
    int i;
    for (i = 0; i < n; i++) {
        CjParticle *q = part(fx, FX_DROP, x + (R() - 0.5) * 3, y + (R() - 0.5) * 3, vx + (R() - 0.5) * spread, vy + (R() - 0.5) * spread, 0.4, 2.4,
                             size * (0.65 + R() * 0.7), R() < 0.7 ? 0xc4122cff : 0xe5273fff);
        if (q) { q->g = 900; q->stain = 1; }
    }
}

/* a convex polygon (local x, y pairs) cut to the side x >= a (keep > 0) or x <= a (keep < 0) */
static int cut(const double *in, int n, double a, int keep, double *out) {
    int i, m = 0;
    for (i = 0; i < n; i++) {
        const double *p = in + i * 2, *q = in + ((i + 1) % n) * 2;
        int pin = keep > 0 ? p[0] >= a : p[0] <= a, qin = keep > 0 ? q[0] >= a : q[0] <= a;
        if (pin) { out[m * 2] = p[0]; out[m * 2 + 1] = p[1]; m++; }
        if (pin != qin) { double k = (a - p[0]) / (q[0] - p[0]); out[m * 2] = a; out[m * 2 + 1] = p[1] + (q[1] - p[1]) * k; m++; }
    }
    return m;
}

/* a local frame along a stake: (bx, by) its base, turned by ang; colour from a callback of the local point */
typedef struct { double bx, by, c, s; } Frame;
static void to_world(const Frame *F, double x, double y, float *ox, float *oy) {
    *ox = (float)(F->bx + x * F->c - y * F->s); *oy = (float)(F->by + x * F->s + y * F->c);
}
static void fan(const Frame *F, const double *pts, int n, CjColor (*col)(double x, double y, const void *u), const void *u, int flags) {
    CjVertex v[16];
    int idx[42], i, k = 0;
    if (n < 3) return;
    for (i = 0; i < n && i < 16; i++) { to_world(F, pts[i * 2], pts[i * 2 + 1], &v[i].x, &v[i].y); v[i].color = col(pts[i * 2], pts[i * 2 + 1], u); v[i].u = v[i].v = 0; }
    for (i = 1; i + 1 < n && i < 15; i++) { idx[k++] = 0; idx[k++] = i; idx[k++] = i + 1; }
    plat_draw_triangles(-1, v, n, idx, k, flags);
}
static void line_local(const Frame *F, double x0, double y0, double x1, double y1, double w, CjColor c) {
    double p[4];
    float a, b;
    to_world(F, x0, y0, &a, &b); p[0] = a; p[1] = b;
    to_world(F, x1, y1, &a, &b); p[2] = a; p[3] = b;
    draw_polyline(p, 2, w, c, 0);
}

/* the wood across the stake: light on top, dark underneath (a gradient over its width w) */
static CjColor wood(double x, double y, const void *u) {
    double w = *(const double *)u, k = y / (w / 2);
    (void)x;
    return k < 0 ? col_mix(0xb98049ff, 0xe6bb80ff, -k) : col_mix(0xb98049ff, 0x7a4e27ff, k);
}
static CjColor flat(double x, double y, const void *u) { (void)x; (void)y; return *(const CjColor *)u; }

/* drawStake: a sharpened stake from (bx, by) along ang, len long, w thick; from > 0: only beyond that distance */
static void stake(double bx, double by, double ang, double len, double w, double from) {
    Frame F;
    double tip, sh, up[8], lo[8], o[2 * 12], shape[10];
    int n, i;
    CjColor hi = col_alpha(0xffebc3ff, 0.6);
    if (len < 0.5) return;
    F.bx = bx; F.by = by; F.c = cos(ang); F.s = sin(ang);
    tip = fmin(len, w * 2); sh = len - tip;
    up[0] = -3; up[1] = -w / 2; up[2] = sh; up[3] = -w / 2; up[4] = len; up[5] = 0; up[6] = -3; up[7] = 0;
    lo[0] = -3; lo[1] = 0; lo[2] = len; lo[3] = 0; lo[4] = sh; lo[5] = w / 2; lo[6] = -3; lo[7] = w / 2;
    n = cut(up, 4, from > 0 ? from : -3, 1, o); fan(&F, o, n, wood, &w, 0);
    n = cut(lo, 4, from > 0 ? from : -3, 1, o); fan(&F, o, n, wood, &w, 0);
    shape[0] = -3; shape[1] = -w / 2; shape[2] = sh; shape[3] = -w / 2; shape[4] = len; shape[5] = 0; shape[6] = sh; shape[7] = w / 2; shape[8] = -3; shape[9] = w / 2;
    n = cut(shape, 5, from > 0 ? from : -3, 1, o);
    for (i = 0; i < n; i++) { /* the outline, but not across the cut */
        const double *p = o + i * 2, *q = o + ((i + 1) % n) * 2;
        if (from > 0 && fabs(p[0] - from) < 1e-6 && fabs(q[0] - from) < 1e-6) continue;
        if (from <= 0 && p[0] == -3 && q[0] == -3) continue;
        line_local(&F, p[0], p[1], q[0], q[1], 1, 0x3a2311ff);
    }
    { double t[6] = {sh, -w / 2 + 0.5, len - 0.6, 0, sh, w / 2 - 0.5}; /* the sharpened point's light face */
      n = cut(t, 3, from > 0 ? from : -3, 1, o); fan(&F, o, n, flat, &hi, 0); }
    if (from <= 0) { /* the grain */
        line_local(&F, 0, -w * 0.18, sh * 0.85, -w * 0.12, 0.6, col_alpha(0x46280fff, 0.45));
        line_local(&F, 2, w * 0.2, sh * 0.6, w * 0.17, 0.6, col_alpha(0x46280fff, 0.45));
    }
}

/* stakeBlood: the stake soaked from pt to the point; streaks run from run0 back towards the base over runL */
typedef struct { double a, b; } Span;
static CjColor soak(double x, double y, const void *u) {
    const Span *s = u;
    double k = (x - s->a) / (s->b - s->a);
    (void)y;
    if (k < 0.3) return col_mix(CJ_RGBA(150, 12, 32, 0), col_alpha(CJ_RGBA(165, 14, 36, 255), 0.85), k / 0.3);
    return col_mix(col_alpha(CJ_RGBA(165, 14, 36, 255), 0.85), col_alpha(CJ_RGBA(120, 8, 26, 255), 0.95), (k - 0.3) / 0.7);
}
static void stake_blood(double bx, double by, double ang, double len, double w, double pt, double run0, double runL) {
    Frame F;
    double tip, sh, shape[10], a[2 * 12], b[2 * 12];
    int n;
    if (len < 1) return;
    F.bx = bx; F.by = by; F.c = cos(ang); F.s = sin(ang);
    tip = fmin(len, w * 2); sh = len - tip;
    shape[0] = -3; shape[1] = -w / 2; shape[2] = sh; shape[3] = -w / 2; shape[4] = len; shape[5] = 0; shape[6] = sh; shape[7] = w / 2; shape[8] = -3; shape[9] = w / 2;
    if (pt < len) {
        Span s;
        double mid;
        s.a = pt; s.b = len; mid = pt + 0.3 * (len - pt);
        n = cut(shape, 5, pt, 1, a); n = cut(a, n, mid, -1, b); fan(&F, b, n, soak, &s, 0);
        n = cut(shape, 5, mid, 1, a); fan(&F, a, n, soak, &s, 0);
        if (len - pt - 7 > 0) { /* wet shine */
            CjColor c = col_alpha(0xff96a0ff, 0.5);
            double r[8] = {pt + 3, -w * 0.3, len - 4, -w * 0.3, len - 4, -w * 0.3 + 0.6, pt + 3, -w * 0.3 + 0.6};
            n = cut(r, 4, -1e9, 1, a); fan(&F, a, n, flat, &c, 0);
        }
    }
    if (runL > 0) {
        static const double RUN[3][3] = {{0.12, 1.5, 1}, {-0.22, 1, 0.7}, {0.32, 0.8, 0.45}};
        int i;
        for (i = 0; i < 3; i++) {
            double yy = w * RUN[i][0], lw = RUN[i][1], L = runL * RUN[i][2], end;
            float ex, ey;
            if (L < 0.5) continue;
            end = fmax(-2, run0 - L);
            line_local(&F, run0, yy, end, yy, lw, col_alpha(CJ_RGBA(150, 12, 32, 255), 0.9));
            to_world(&F, end, yy, &ex, &ey);
            draw_ellipse(ex, ey, lw * 0.9, lw * 0.9, col_alpha(CJ_RGBA(150, 12, 32, 255), 0.95), 0);
        }
    }
}

/* drawDizzy: three stars circling over his head */
static void dizzy(double cx, double cy, double t) {
    int i, k;
    for (i = 0; i < 3; i++) {
        double a = t * 6 + i * CJ_TAU / 3, x = cx + cos(a) * 12, y = cy + sin(a) * 3.5, s = 2.6 + sin(a) * 0.6, p[2 * 12];
        p[0] = x; p[1] = y;
        for (k = 0; k <= 10; k++) { double r = k % 2 ? s * 0.45 : s, b = k / 10.0 * CJ_TAU - CJ_PI / 2; p[(k + 1) * 2] = x + cos(b) * r; p[(k + 1) * 2 + 1] = y + sin(b) * r; }
        draw_poly(p, 12, 0xffd23fff, 0);
        draw_polyline(p + 2, 11, 1, 0x3a1630ff, 0);
    }
}

/* ---------- level 8's raised traps: stakes shoot out of the face he touched and run him through ---------- */

#define STAKES_OUT 0.08
#define STAKES_END 1.6
#define SPIKE_SINK 0.24
#define SPIKE_DIZZY 0.4
#define SPIKE_END 1.8
#define SPIKE_TIP 12

static void start_stakes(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p, const CjEvent *e) {
    int dx = e->side == 'L' ? -1 : e->side == 'R' ? 1 : 0, dy = e->side == 'U' ? -1 : e->side == 'D' ? 1 : 0, i, j;
    double ang = atan2(dy, dx), cx = p->x + p->w / 2, cy = p->y + p->h - 12, bd = 1e18;
    static short cells[CJ_MAX_CELLS][2];
    static unsigned char seen[CJ_ROWS * CJ_MAX_COLS];
    int nc = 0, top = 0, code = tile_code(w, e->tx, e->ty);
    d->kind = DX_STAKES;
    /* the trap's blocks: those of its code joined to the one he touched (tileGroup) */
    memset(seen, 0, sizeof seen);
    cells[0][0] = (short)e->tx; cells[0][1] = (short)e->ty; seen[e->ty * w->cols + e->tx] = 1; top = 1;
    while (nc < top) {
        static const int N[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        int tx = cells[nc][0], ty = cells[nc][1];
        nc++;
        for (j = 0; j < 4; j++) {
            int nx = tx + N[j][0], ny = ty + N[j][1];
            if (nx < 0 || nx >= w->cols || ny < 0 || ny >= CJ_ROWS || seen[ny * w->cols + nx] || tile_code(w, nx, ny) != code || top >= CJ_MAX_CELLS) continue;
            seen[ny * w->cols + nx] = 1; cells[top][0] = (short)nx; cells[top][1] = (short)ny; top++;
        }
    }
    for (i = 0; i < nc; i++) {
        int tx = cells[i][0], ty = cells[i][1], nx = tx + dx, ny = ty + dy;
        if ((nx >= 0 && nx < w->cols && ny >= 0 && ny < CJ_ROWS && seen[ny * w->cols + nx]) || solid_at(w, nx, ny)) continue; /* open faces only */
        for (j = 0; j < 2 && d->nstakes < CJ_DX_STAKES; j++) {
            double off = j ? 11.5 : 4.5;
            d->stakes[d->nstakes].x = dx ? tx * TILE + (dx > 0 ? TILE : 0) : tx * TILE + off;
            d->stakes[d->nstakes].y = dy ? ty * TILE + (dy > 0 ? TILE : 0) : ty * TILE + off;
            d->stakes[d->nstakes].a = ang + (R() - 0.5) * 0.16; d->stakes[d->nstakes].len = 25 + R() * 6;
            d->stakes[d->nstakes].w = 4.6 + R() * 0.8; d->stakes[d->nstakes].delay = R() * 0.04;
            d->nstakes++;
        }
    }
    if (!d->nstakes) {
        d->stakes[0].x = e->tx * TILE + 8 + dx * 8; d->stakes[0].y = e->ty * TILE + 8 + dy * 8;
        d->stakes[0].a = ang; d->stakes[0].len = 28; d->stakes[0].w = 5; d->stakes[0].delay = 0;
        d->nstakes = 1;
    }
    for (i = 0; i < d->nstakes; i++) { /* the one nearest his middle runs him through, the point out of his back */
        double h = hypot(d->stakes[i].x - cx, d->stakes[i].y - cy);
        if (h < bd) { bd = h; d->best = i; }
    }
    d->stakes[d->best].a = ang; d->stakes[d->best].len = 31; d->stakes[d->best].delay = 0;
    d->to_x = d->stakes[d->best].x + cos(ang) * (31 - 11); d->to_y = d->stakes[d->best].y + sin(ang) * (31 - 11);
    if (!dx) d->to_x += 6 * p->facing; /* upright: through the backpack, behind the head */
    d->from_x = cx; d->from_y = cy; d->drip_t = 0.1;
    sfx_play("stakes"); sfx_play("splat"); rumble(d, 1, 0.8f, 260); d->shake = 5;
    bleed(fx, cx, cy, 20, cos(ang) * 110, sin(ang) * 110 - 90, 200, 1.3); /* a spurt where it goes in */
    for (i = 0; i < d->nstakes; i++)
        for (j = 0; j < 2; j++) {
            CjParticle *q = part(fx, FX_PIECE, d->stakes[i].x, d->stakes[i].y, cos(ang) * (50 + R() * 90) + (R() - 0.5) * 70, sin(ang) * (50 + R() * 90) - R() * 60,
                                 1, 0.5 + R() * 0.3, 1.4 + R() * 1.6, R() < 0.5 ? 0xc48a4fff : 0x8a5a2eff);
            if (q) { q->g = 700; q->vr = (R() - 0.5) * 16; }
        }
}

static void update_stakes(CjDx *d, CjFx *fx, double dt) {
    if ((d->drip_t -= dt) <= 0 && d->t < STAKES_END - 0.2) { /* drips from the body */
        double k = fmin(1, d->t / STAKES_OUT);
        d->drip_t = 0.1 + R() * 0.16;
        bleed(fx, d->from_x + (d->to_x - d->from_x) * k + (R() - 0.5) * 8, d->from_y + (d->to_y - d->from_y) * k + 10, 1, 0, 20, 30, 1.1);
    }
    d->at_x = d->to_x; d->at_y = d->to_y;
}

static double stake_out(const CjDx *d, int i) { double k = clamp01((d->t - d->stakes[i].delay) / STAKES_OUT); return 1 - pow(1 - k, 3); }

static void draw_stakes(const CjDx *d, double T) {
    int i, up;
    double m = stake_out(d, d->best), x = d->from_x + (d->to_x - d->from_x) * m, y = d->from_y + (d->to_y - d->from_y) * m;
    double ba = d->stakes[d->best].a, bl = d->stakes[d->best].len, bw = d->stakes[d->best].w, bx = d->stakes[d->best].x, by = d->stakes[d->best].y;
    CjExplorerPose o = dx_pose(d, T);
    for (i = 0; i < d->nstakes; i++) stake(d->stakes[i].x, d->stakes[i].y, d->stakes[i].a, d->stakes[i].len * stake_out(d, i), d->stakes[i].w, 0);
    o.pose = d->t < 0.06 ? POSE_SHOCK : POSE_LIMP;
    draw_explorer(x, y + 12, &o);
    stake(bx, by, ba, bl * m, bw, bl - 9); /* the point sticking out of him */
    up = sin(ba) < -0.5; /* pointing up: the blood runs down the wood to the trap */
    stake_blood(bx, by, ba, bl * m, bw, bl * m - 10, up ? bl * m - 18 : 0, up ? fmax(0, (d->t - 0.12) * 55) : 0);
    if (d->t > 0.35) dizzy(x + d->facing, y - 22, T);
}

/* ---------- level 7: dropping onto the stake with the skull ---------- */

static void start_spike(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p, int si) {
    const CjSpike *s;
    int i;
    if (si < 0 || si >= w->nspikes) return;
    s = &w->spikes[si];
    d->kind = DX_SPIKE; d->spike = si;
    d->x = s->x + 6 * d->facing; d->from_y = fmin(p->y + p->h, s->top); d->to_y = s->top + 11 - 8; d->drip_t = 0.15;
    sfx_play("stakes"); sfx_play("splat"); rumble(d, 1, 0.8f, 260); d->shake = 4;
    bleed(fx, s->x + 2 * d->facing, s->top - 10, 22, 25 * d->facing, -170, 230, 1.3); /* a spurt as the point goes in */
    for (i = 0; i < 6; i++) {
        CjParticle *q = part(fx, FX_PIECE, s->x + (R() - 0.5) * 6, s->top - 4, (R() - 0.5) * 160, -60 - R() * 120, 1, 0.5 + R() * 0.3, 2 + R() * 2, R() < 0.5 ? 0xb98049ff : 0xe6bb80ff);
        if (q) { q->g = 700; q->vr = (R() - 0.5) * 16; }
    }
    fx_dust(fx, s->x, s->top, 6, 18, CJ_RGBA(240, 225, 205, 255));
}

static void update_spike(CjDx *d, CjFx *fx, double dt) {
    if ((d->drip_t -= dt) <= 0 && d->t > SPIKE_SINK && d->t < SPIKE_END - 0.2) { /* drips off his boots */
        d->drip_t = 0.12 + R() * 0.18;
        bleed(fx, d->x + (R() - 0.5) * 6, d->to_y - 1, 1, 0, 15, 25, 1.1);
    }
    d->at_x = d->x; d->at_y = d->to_y - 14;
}

static void draw_spike(const CjDx *d, const CjWorld *w, double T) {
    const CjSpike *s = &w->spikes[d->spike];
    double k = 1 - pow(1 - fmin(1, d->t / SPIKE_SINK), 3), fy = d->from_y + (d->to_y - d->from_y) * k, tip = s->top - SPIKE_TIP;
    double sway = d->t > SPIKE_SINK ? sin((d->t - SPIKE_SINK) * 9) * exp(-(d->t - SPIKE_SINK) * 3) * 0.06 : 0;
    double len = s->base + 2 - tip, sy = s->top + 11, below = s->base + 2 - (sy + 8), pool = clamp01((d->t - 0.6) / 0.9), run = fmin(9, fmax(0, (d->t - 0.25) * 30));
    double bx = s->x - 2 * sin(sway), by = s->base + 2 * cos(sway); /* the stake's foot, turned with the sway about (x, base) */
    CjExplorerPose o = dx_pose(d, T);
    o.pose = d->t < 0.06 ? POSE_SHOCK : POSE_LIMP;
    if (layer_begin(&o)) { /* he sways with the stake */
        plat_layer_end();
        layer_draw(d->x - 32, fy - 60, 1, 1, sway, s->x - (d->x - 32), s->base - (fy - 60), 1);
    } else draw_explorer(d->x, fy, &o);
    stake(bx, by, -CJ_PI / 2 + sway, len, 8, len - 11); /* the point out through the backpack */
    stake_blood(bx, by, -CJ_PI / 2 + sway, len, 8, len - 11, below, fmin(below, fmax(0, (d->t - 0.45) * 60)));
    if (pool > 0) { /* a pool spreading at its foot */
        draw_ellipse(s->x + 0.5, s->base + 0.6, 3 + 8 * pool, 1 + 1.6 * pool, col_alpha(CJ_RGBA(128, 10, 28, 255), 0.9), 0);
        draw_ellipse(s->x - 2 * pool, s->base, 3 * pool, 0.5 * pool, col_alpha(CJ_RGBA(255, 130, 140, 255), 0.3), 0);
    }
    if (run > 0) { /* blood trickling over the skull */
        double a[4] = {s->x + 2.6, sy - 6.4, s->x + 3.4, sy - 6.4 + run}, b[4] = {s->x - 1.8, sy - 6.8, s->x - 2.4, sy - 6.8 + run * 0.6};
        CjColor c = col_alpha(CJ_RGBA(160, 14, 36, 255), 0.9);
        draw_polyline(a, 2, 1.3, c, 0); draw_polyline(b, 2, 1.3, c, 0);
        draw_ellipse(s->x + 3.4, sy - 6.4 + run, 1, 1.2, col_alpha(CJ_RGBA(160, 14, 36, 255), 0.95), 0);
    }
    if (d->t > SPIKE_DIZZY) dizzy(d->x + d->facing, fy - 34, T);
}

/* ---------- the cemetery fence's spear tips take his head off ---------- */

#define BEHEAD_STIFF 0.32
#define BEHEAD_STUMBLE 1.45
#define BEHEAD_END 2.9

static int solid_px(const CjWorld *w, double x, double y) { return solid_at(w, (int)floor(x / TILE), (int)floor(y / TILE)); }

static void neck_drop(CjFx *fx, double x, double y, double vx, double vy, double drag, double life, double size, CjColor c, double g) {
    CjParticle *q = part(fx, FX_DOT, x, y, vx, vy, drag, life, size, c);
    if (q) q->g = g;
}

static void start_behead(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p) {
    static const CjColor SHINE[] = {0xffffffff, 0xcfe8ffff, 0xffe08aff};
    double cx = p->x + p->w / 2, feet = p->y + p->h, kx = cx, best = 1e9, hx, hy;
    int tx, ty, i;
    for (ty = (int)floor(p->y / TILE) - 1; ty <= (int)floor(feet / TILE) + 1; ty++) /* the spear tip that did it: the body goes the other way */
        for (tx = (int)floor(p->x / TILE) - 1; tx <= (int)floor((p->x + p->w) / TILE) + 1; tx++)
            if ((tile_code(w, tx, ty) & 127) == 'x') { double e = fabs(tx * TILE + 8 - cx); if (e < best) { best = e; kx = tx * TILE + 8; } }
    d->kind = DX_BEHEAD;
    d->side = cx < kx ? -1 : cx > kx ? 1 : -d->facing;
    d->x = cx; d->y = feet;
    hx = cx + d->facing; hy = feet - 23.2;
    d->head.x = hx; d->head.y = hy; d->head.vx = d->side * (85 + R() * 35); d->head.vy = -320 - R() * 40; d->head.vr = d->side * (8 + R() * 4); d->head.r = 6.6;
    sfx_play("shing"); sfx_play("pop"); rumble(d, 0.5f, 0.3f, 160); d->shake = 3;
    d->flash = 0.3; d->flash_col = 0xffffffff;
    text(fx, "SHING!", cx, p->y - 18, -45, 1.5, 1, 22, 0xe8f4ffff);
    fx_sparks(fx, kx, fmin(feet, floor(feet / TILE) * TILE), 10, SHINE, 3, 160, 0.4);
    for (i = 0; i < 12; i++) neck_drop(fx, hx, hy + 6, (R() - 0.5) * 120 + d->side * 30, -60 - R() * 150, 0.4, 0.5 + R() * 0.4, 1.1 + R(), R() < 0.7 ? 0xcf1530ff : 0xff4b5cff, 900);
}

static void update_behead(CjDx *d, CjWorld *w, CjFx *fx, double dt) {
    CjPlayer *p = &w->player;
    double G = 1150, nx, ny;
    if (!d->down) {
        d->acc += dt;
        while (d->acc >= CJ_DT) {
            int walk = d->t > BEHEAD_STIFF && p->on_ground, was = p->on_ground; /* blind steps on the ground only; in the air it just drops */
            CjPlayInput inp;
            memset(&inp, 0, sizeof inp);
            if (walk) { inp.left = d->side < 0; inp.right = d->side > 0; }
            d->acc -= CJ_DT;
            world_step_player(w, p, &inp, CJ_DT);
            if (walk && p->on_ground) p->vx = fmax(-72, fmin(72, p->vx)); /* a slow, blind stagger */
            if (p->on_ground) d->phase += fabs(p->vx) * CJ_DT * 0.085;
            if (!was && p->on_ground && d->t > 0.05) { fx_dust(fx, p->x + p->w / 2, p->y + p->h, 6, 14, CJ_RGBA(255, 246, 228, 255)); sfx_play_k("land", 0.6); }
        }
        d->x = p->x + p->w / 2; d->y = fmin(p->y + p->h, WH + 40);
        if ((d->t >= BEHEAD_STUMBLE && p->on_ground) || p->y > WH + 40) {
            d->down = 1; d->down_t = d->t; d->facing = p->facing;
            sfx_play("thud"); fx_dust(fx, d->x + d->facing * 12, d->y, 10, 24, CJ_RGBA(255, 246, 228, 255)); rumble(d, 0.3f, 0.2f, 120);
        }
        if (d->t < 1.1 && R() < dt * 26) /* a little fountain from the neck */
            neck_drop(fx, d->x + 0.8 * p->facing, d->y - 17.6, (R() - 0.5) * 50, -110 - R() * 90, 0, 0.45 + R() * 0.25, 1 + R() * 0.8, R() < 0.7 ? 0xcf1530ff : 0xff4b5cff, 900);
    }
    d->head.vy = fmin(d->head.vy + G * dt, 640);
    nx = d->head.x + d->head.vx * dt;
    if (solid_px(w, nx + (d->head.vx > 0 ? 1 : d->head.vx < 0 ? -1 : 0) * d->head.r, d->head.y)) { d->head.vx = -d->head.vx * 0.45; d->head.vr = -d->head.vr * 0.5; nx = d->head.x; }
    d->head.x = nx;
    ny = d->head.y + d->head.vy * dt;
    if (d->head.vy > 0 && solid_px(w, d->head.x, ny + d->head.r)) {
        d->head.y = floor((ny + d->head.r) / TILE) * TILE - d->head.r;
        if (d->head.vy > 120) {
            double v = d->head.vy;
            d->head.vy = -v * 0.42; d->head.vx *= 0.7; d->head.vr = d->head.vx / d->head.r; d->head.bounces++;
            sfx_play_k("tok", fmin(1, v / 500)); fx_dust(fx, d->head.x, d->head.y + d->head.r, 3, 8, CJ_RGBA(255, 246, 228, 255));
        } else { d->head.vy = 0; if (!d->head.ground) d->head.land_t = d->t; d->head.ground = 1; }
    } else if (d->head.vy < 0 && solid_px(w, d->head.x, ny - d->head.r)) d->head.vy = -d->head.vy * 0.3;
    else { d->head.y = ny; if (d->head.ground && !solid_px(w, d->head.x, d->head.y + d->head.r + 2)) d->head.ground = 0; }
    if (d->head.ground) { /* slides to a stop and rocks back upright, hat on top */
        double up = floor(d->head.rot / CJ_TAU + 0.5) * CJ_TAU;
        d->head.vx *= exp(-dt * 7);
        d->head.rot += (up - d->head.rot) * fmin(1, dt * 12);
    } else d->head.rot += d->head.vr * dt;
    if (!d->head.ground && d->t < 1.2 && R() < dt * 14) neck_drop(fx, d->head.x, d->head.y + 5, d->head.vx * 0.3, 20, 0, 0.4, 1 + R() * 0.6, 0xcf1530ff, 700);
    d->at_x = d->head.x; d->at_y = d->head.y;
}

static void draw_behead(const CjDx *d, const CjWorld *w, double T) {
    const CjPlayer *p = &w->player;
    CjExplorerPose o = dx_pose(d, T);
    double c = cos(d->head.rot), s = sin(d->head.rot), f = d->facing;
    o.facing = p->facing < 0 ? -1 : 1; o.headless = 1; o.pose = d->down ? POSE_SHOCK : POSE_FLAIL; o.on_ground = p->on_ground;
    o.vx = p->vx; o.vy = p->vy; o.phase = d->phase; o.face = FACE_NORMAL;
    if (d->down) {
        double k = fmin(1, (d->t - d->down_t) / 0.28);
        if (layer_begin(&o)) { plat_layer_end(); layer_draw(d->x - 32, d->y + 0.5 - 60, 1, 1, d->facing * CJ_PI / 2 * k * k, 32, 60, 1); }
    } else draw_explorer(d->x, d->y + 0.5, &o);
    { /* the head: the cut under the chin, the face (dead once it has settled), the hat */
        double lx, ly;
        const char *face = d->head.ground && d->t - d->head.land_t > 0.25 ? "head_dead" : "head_shock";
        lx = -0.2 * f; ly = 5.4;
        draw_ellipse(d->head.x + lx * c - ly * s, d->head.y + lx * s + ly * c, 3.8, 1.7, 0xb5322eff, 0);
        draw_ellipse_line(d->head.x + lx * c - ly * s, d->head.y + lx * s + ly * c, 3.8, 1.7, 1.2, OL);
        lx = -1 * f; ly = 0;
        spr_draw_ex(spr("explorer", face), d->head.x + lx * c - ly * s, d->head.y + lx * s + ly * c, d->head.rot, f, 1, 0xffffffff, 0);
        lx = 0.2 * f; ly = -3.8;
        spr_draw_ex(spr("explorer", "hat_safari"), d->head.x + lx * c - ly * s, d->head.y + lx * s + ly * c, d->head.rot, f, 1, 0xffffffff, 0);
    }
    if (d->t < 0.2) { /* the flash of the cut across the neck */
        double k = d->t / 0.2, nx = d->x + 0.8 * d->facing, ny = d->y - 17.6, l[4];
        l[0] = nx - 22 * d->side; l[1] = ny + 6; l[2] = nx + 22 * d->side; l[3] = ny - 6;
        draw_polyline(l, 2, 2.6 * (1 - k) + 0.6, col_alpha(0xebf5ffff, 1 - k), CJ_BLEND_ADD);
    }
}

/* ---------- level 10: skewered on the boss's fork and eaten ---------- */

#define I_AIM 0.16
#define I_STAB 0.3
#define I_LIFT 0.85
#define I_EAT0 1.3
#define I_EAT1 1.7
#define I_SLURP 1.95
#define I_GULP 2.85
#define I_BURP 3.25
#define I_END 4.3
#define SKEWER 52.0
enum { O_STRUCK = 1, O_LAUGH = 2, O_OPEN = 4, O_CHOMP = 8, O_GULP = 16, O_BURP = 32, O_LAUGH2 = 64 };

static double ease_in_out(double k) { return k < 0.5 ? 2 * k * k : 1 - (2 - 2 * k) * (2 - 2 * k) / 2; }
static double lerp_ang(double a, double b, double k) {
    double d = fmod(b - a, CJ_TAU);
    if (d > CJ_PI) d -= CJ_TAU;
    if (d < -CJ_PI) d += CJ_TAU;
    return a + d * k;
}
static int once(CjDx *d, unsigned bit) { if (d->once & bit) return 0; d->once |= bit; return 1; }

static void start_impale(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p) {
    const CjBoss *B = &w->boss;
    double cx = p->x + p->w / 2, cy = p->y + p->h / 2, dx, dy, dist, ux, uy, L, a, back;
    d->kind = DX_IMPALE; d->to_l9 = 1;
    d->bx = B->x; d->by = B->y; d->walk = B->dist / 44 * CJ_PI;
    d->fb = -fabs(sin(d->walk)) * 2.4 + sin(d->walk * 2) * 1.2;
    d->p0 = boss_pose(B); d->cx = cx; d->cy = cy;
    /* aim from the shoulder at his middle: the tines' middle has to end up there (arm length kept sane) */
    dx = cx - B->x - 76; dy = cy - B->y - d->fb - 104; dist = hypot(dx, dy);
    if (dist == 0) dist = 1;
    ux = dx / dist; uy = dy / dist;
    L = fmax(10, fmin(95, dist - SKEWER)); a = atan2(-uy, -ux); back = fmax(4, L - 26);
    d->aim = d->p0; d->aim.a = a; d->aim.fx = 76 + ux * back; d->aim.fy = 104 + uy * back;
    d->stab = d->aim; d->stab.fx = 76 + ux * L; d->stab.fy = 104 + uy * L;
    sfx_play("swoosh"); rumble(d, 0.3f, 0.2f, 120);
    text(fx, "!", cx + 2, p->y - 10, -50, 3, 0.7, 26, 0xff3b3bff);
}

static void impale_pose(const CjDx *d, CjBossPose *P) {
    static const CjBossPose UP = {CJ_PI / 2, 26, 34, 0, 0, 0, 0};
    double t = d->t, ea = 2.55;
    CjBossPose EAT = {0}, REST = {0, 70, 116, 0, 0, 0, 0};
    const CjBossPose *A = &UP, *B = &UP;
    double k = 0;
    EAT.a = ea; EAT.fx = 83 + cos(ea) * SKEWER; EAT.fy = 74 + 4 + sin(ea) * SKEWER;
    memset(P, 0, sizeof *P);
    if (t < I_AIM) { A = &d->p0; B = &d->aim; k = smooth(0, I_AIM, t); }
    else if (t < I_STAB) { double u = 1 - (t - I_AIM) / (I_STAB - I_AIM); A = &d->aim; B = &d->stab; k = 1 - u * u * u; }
    else if (t < I_LIFT) { A = &d->stab; B = &UP; k = smooth(I_STAB, I_LIFT, t); }
    else if (t < I_EAT0) k = 0; /* holds the catch up high and shakes it */
    else if (t < I_EAT1) { B = &EAT; k = ease_in_out(smooth(I_EAT0, I_EAT1, t)); } /* to his mouth */
    else { A = &EAT; B = &REST; k = ease_in_out(smooth(I_SLURP, I_SLURP + 0.5, t)); } /* the empty fork back down */
    P->a = lerp_ang(A->a, B->a, k); P->fx = A->fx + (B->fx - A->fx) * k; P->fy = A->fy + (B->fy - A->fy) * k;
    if (t >= I_LIFT && t < I_EAT0) {
        double e = t - I_LIFT;
        P->a += 0.1 * sin(e * 15) * exp(-e * 2.5); P->fy += 3.5 * sin(e * 9) * exp(-e * 1.2);
    }
    P->roar = t < I_STAB ? 0.35 * smooth(0, I_STAB, t) : fmin(1, (t - I_STAB) * 5) * (0.8 + 0.2 * sin(t * 30));
    if (t >= I_EAT0) { /* jaws wide for him, then shut on him and chewing, cheeks full; the gulp; the burp */
        P->roar = t < I_SLURP - 0.05 ? 1 : t < I_GULP ? 0.22 * fabs(sin((t - I_SLURP) * 11)) : t < I_BURP ? 0
                : t < I_BURP + 0.45 ? 0.85 : t < I_END - 0.6 ? 0.55 + 0.25 * sin(t * 34) : 0;
        P->full = t < I_SLURP - 0.1 ? 0 : t < I_GULP ? fmin(1, (t - I_SLURP + 0.1) * 6) : fmax(0, 1 - (t - I_GULP) * 5);
        P->chew = t > I_SLURP && t < I_GULP ? sin((t - I_SLURP) * 11) : 0;
    }
    if (t > I_STAB && t < I_LIFT) P->lift = -4 * sin((t - I_STAB) / (I_LIFT - I_STAB) * CJ_PI);
}
/* where the explorer sits on the tines, and the boss's mouth, in the world */
static void skewer_at(const CjDx *d, const CjBossPose *P, double *x, double *y) {
    *x = d->bx + P->fx - cos(P->a) * SKEWER; *y = d->by + P->fy + d->fb - sin(P->a) * SKEWER;
}
static void boss_mouth(const CjDx *d, double *x, double *y) {
    CjBossPose P;
    impale_pose(d, &P);
    *x = d->bx + 83; *y = d->by + 74 - fabs(sin(d->walk)) * 2.4 + P.lift;
}

int dx_boss(const CjDx *d, CjBossPose *P, double *bx, double *by, double *walk) {
    if (!d || d->kind != DX_IMPALE) return 0;
    impale_pose(d, P);
    *bx = d->bx; *by = d->by; *walk = d->walk;
    return 1;
}

static void update_impale(CjDx *d, CjFx *fx, double t0) {
    double t = d->t, mx, my;
    int i;
    boss_mouth(d, &mx, &my);
    if (t >= I_STAB && once(d, O_STRUCK)) {
        static const CjColor C[] = {0xffffffff, 0xfff2b0ff, 0xffd23fff};
        CjBossPose P;
        double sx, sy;
        CjParticle *q;
        impale_pose(d, &P); skewer_at(d, &P, &sx, &sy);
        sfx_play("stab"); rumble(d, 1, 0.8f, 280); d->shake = 6;
        fx_sparks(fx, sx, sy, 16, C, 3, 230, 0.4);
        if ((q = fx_spawn(fx, FX_RING, sx, sy)) != NULL) { q->size = 42; q->life = 0.35; q->color = 0xffffffff; }
    }
    if (t >= I_STAB + 0.2 && once(d, O_LAUGH)) sfx_play("evil");
    if (t >= I_EAT0 && once(d, O_OPEN)) sfx_play("growl");
    if (t >= I_SLURP - 0.12 && once(d, O_CHOMP)) { /* off the tines and in */
        sfx_play("chomp"); rumble(d, 0.7f, 0.5f, 200); d->shake = fmax(d->shake, 4);
        text(fx, "CHOMP!", mx - 30, my - 40, -50, 1.5, 0.9, 22, 0xffffffff);
    }
    if (t > I_SLURP && t < I_GULP && floor(t / 0.29) != floor(t0 / 0.29)) { /* munching: crumbs fly */
        static const CjColor C[] = {0xe8b98aff, 0xc47b43ff, 0x3a5ea8ff, 0xf2bd92ff};
        sfx_play("bite");
        for (i = 0; i < 4; i++) {
            CjParticle *q = part(fx, FX_PIECE, mx + (R() - 0.5) * 20, my + 4, (R() - 0.7) * 120, -60 - R() * 90, 0.6, 0.8, 2 + R() * 2, C[i]);
            if (q) { q->g = 600; q->vr = (R() - 0.5) * 20; }
        }
    }
    if (t >= I_GULP && once(d, O_GULP)) { sfx_play("gulp"); text(fx, "GULP!", mx - 26, my - 30, -40, 1.4, 0.5, 22, 0xffffffff); }
    if (t >= I_BURP && once(d, O_BURP)) { /* and back out comes his hat */
        CjParticle *q;
        sfx_play("burp"); d->shake = fmax(d->shake, 3);
        text(fx, "BURP!", mx - 34, my - 24, -35, 1.2, 1.1, 24, 0xffd23fff);
        if ((q = part(fx, FX_HAT, mx - 10, my + 2, -150, -220, 0.4, 2.6, 1, 0xffffffff)) != NULL) { q->g = 620; q->vr = -9; q->flip = -1; q->floor = 461; }
        for (i = 0; i < 6; i++) smoke(fx, mx - 8, my + 2, -60 - R() * 60, -20 + R() * 30, 1.5, 0.7, 3 + R() * 2, 0xc8beaaff, 0.4);
    }
    if (t >= I_BURP + 0.4 && once(d, O_LAUGH2)) sfx_play("evil");
    d->at_x = mx; d->at_y = my;
}

static void draw_impale(const CjDx *d, double T) {
    CjExplorerPose o = dx_pose(d, T);
    CjBossPose P;
    double sx, sy, k, x, y, rot, sc = 1;
    if (d->t < I_STAB) { /* frozen with fright while the fork comes */
        o.t = T * 3;
        draw_explorer(d->cx + sin(T * 57) * 0.4, d->cy + 14, &o);
        return;
    }
    if (d->t >= I_SLURP) return; /* eaten */
    impale_pose(d, &P); skewer_at(d, &P, &sx, &sy);
    k = smooth(I_STAB, I_STAB + 0.06, d->t);
    x = d->cx + (sx - d->cx) * k; y = d->cy + (sy - d->cy) * k; rot = P.a;
    if (d->t > I_SLURP - 0.22) { /* slurped off the tines into his mouth, legs kicking */
        double u = smooth(I_SLURP - 0.22, I_SLURP, d->t), mx, my;
        boss_mouth(d, &mx, &my);
        x += (mx - x) * u; y += (my - y) * u; sc = 1 - 0.85 * u; rot += u * 2.2;
    }
    /* the body across the tines, limbs hanging; the tips of the tines poke out on the far side */
    o.facing = -1; o.pose = sc < 1 ? POSE_PANIC : POSE_LIMP; o.hang = rot; o.phase = T * 22; o.t = T;
    if (layer_begin(&o)) { plat_layer_end(); layer_draw(x - 32 * sc, y - 48 * sc, sc, sc, rot, 32, 48, 1); }
    if (sc == 1) {
        spr_draw_ex(spr("death", "fork_tips"), d->bx + P.fx, d->by + P.fy + d->fb, P.a, 1, 1, 0xffffffff, 0);
        if (d->t > I_LIFT - 0.2) dizzy(x - cos(rot) + 11.2 * sin(rot), y - sin(rot) - 11.2 * cos(rot) - 9, T); /* seeing stars */
    }
}

/* ---------- level 2: the atomic blast at the end of the countdown ---------- */

#define N_XRAY 0.7
#define N_COLLAPSE 1.75
#define N_END 2.8

static void start_nuke(CjDx *d, CjWorld *w, CjFx *fx, CjPlayer *p) {
    double vy0 = 330, gh = 520, air = 2 * vy0 / gh;
    int i;
    d->kind = DX_NUKE;
    d->x = p->x + p->w / 2; d->y = fmin(p->y + p->h, WH + 40);
    d->ox = 300; d->gy = 476;
    (void)w;
    sfx_stop_alarm(); sfx_play("nuke"); rumble(d, 1, 1, 1300); d->shake = 11;
    /* the hat shoots straight up, does two turns and lands back on the skull */
    d->nhat.x = d->x + 1.2 * d->facing; d->nhat.y0 = d->nhat.y = d->y - 27; d->nhat.vy = -vy0; d->nhat.g = gh;
    d->nhat.vr = -d->facing * 2 * CJ_TAU / air;
    for (i = 0; i < 22; i++)
        part(fx, FX_DUST, d->ox + (R() - 0.5) * 200, 466, (R() < 0.5 ? -1 : 1) * (200 + R() * 260), -R() * 40, 2, 0.7 + R() * 0.4, 4 + R() * 4, 0xffd6aaff);
}

static void update_nuke(CjDx *d, CjWorld *w, CjFx *fx, double dt) {
    CjPlayer *p = &w->player;
    double t = d->t;
    CjParticle *q;
    if (!d->collapsed) { /* caught mid-jump: the body still comes down */
        CjPlayInput none;
        double ny;
        memset(&none, 0, sizeof none);
        d->acc += dt;
        while (d->acc >= CJ_DT) { d->acc -= CJ_DT; world_step_player(w, p, &none, CJ_DT); }
        ny = fmin(p->y + p->h, WH + 40);
        if (!d->nhat.on) d->nhat.y0 += ny - d->y;
        d->x = p->x + p->w / 2; d->y = ny;
        d->nhat.x = d->x + 1.2 * d->facing;
    }
    if (t < 1.6) d->shake = fmax(d->shake, 3.2 * (1 - t / 1.6));
    /* shock wave raising dust along the floor, embers and falling ash */
    if (t < 0.6 && R() < dt * 70) {
        double x = d->ox + (R() < 0.5 ? -1 : 1) * t * 900;
        if (x > 16 && x < 624) part(fx, FX_DUST, x, 463, (x > d->ox ? 1 : -1) * 120, -30 - R() * 40, 3, 0.6, 3 + R() * 3, 0xffe1beff);
    }
    if (t > 0.25 && t < 2.6 && R() < dt * 28 && (q = part(fx, FX_SPARK, R() * 640, 470, (R() - 0.5) * 30, -50 - R() * 90, 0.4, 1.4 + R(), 0.9 + R() * 1.3, R() < 0.5 ? 0xffb347ff : 0xff6a2aff)) != NULL)
        q->g = -10;
    if (t > 0.6 && R() < dt * 22) part(fx, FX_DOT, R() * 640, -4, 10 + R() * 20, 30 + R() * 30, 0, 3, 0.8 + R() * 0.9, 0x5a504ee6);
    /* the skeleton's skull smokes */
    if (t > N_XRAY && !d->collapsed && (d->smoke -= dt) <= 0) {
        d->smoke = 0.07;
        smoke(fx, d->x + d->facing * (1 + R() * 3), d->y - 30, (R() - 0.5) * 10, -26 - R() * 16, 0.6, 0.9, 2.2 + R() * 1.6, 0x4a3f3cff, 0.5);
    }
    if (!d->nhat.on && !d->collapsed) {
        d->nhat.vy += d->nhat.g * dt; d->nhat.y += d->nhat.vy * dt; d->nhat.rot += d->nhat.vr * dt;
        if (d->nhat.vy > 0 && d->nhat.y >= d->nhat.y0) { d->nhat.y = d->nhat.y0; d->nhat.on = 1; d->nhat.rot = 0; d->nhat.squash = 1; sfx_play("bonk"); }
    }
    if (d->nhat.on) d->nhat.squash = fmax(0, d->nhat.squash - dt * 5);
    if (!d->collapsed && t >= N_COLLAPSE) {
        d->collapsed = 1; sfx_play("bones"); rumble(d, 0.3f, 0.15f, 160);
        bone(d, fx, "bone", -3.2, -7.5, 1.3); bone(d, fx, "bone", 2.6, -7.5, 1.3); bone(d, fx, "bone", -4, -13, 1.3); bone(d, fx, "bone", 4.2, -13, 1.3);
        bone(d, fx, "pelvis", 0, -7.6, 1.8); bone(d, fx, "ribs", 0, -12.8, 3); bone(d, fx, "skull", 2.4, -24, 5.6);
        bone(d, fx, "hat", 0, -27 + (d->nhat.y - d->nhat.y0), 2.6);
        fx_dust(fx, d->x, d->y, 10, 26, CJ_RGBA(240, 225, 205, 255));
    }
    d->at_x = d->x; d->at_y = d->y - 12;
}

double dx_sign_shake(const CjDx *d) {
    return d && d->kind == DX_NUKE && d->t < 1.4 ? 1 - d->t / 1.4 : 0;
}

/* the mushroom cloud (makeMushroom, drawMushroom): its billows from rng(4242) */
typedef struct { int ring; double a, r, s, ph, dx, dy; } Billow;
static const CjColor HOT[3] = {0xfffbe4ff, 0xffc860ff, 0xe66020ff}, SMOKE_C[3] = {0xd6c0aaff, 0x947664ff, 0x543e36ff};
static CjColor mixh(CjColor smoke_c, CjColor hot, double k) { return col_mix(smoke_c, hot, k); }

typedef struct { double x0, x1; CjColor c[4]; } HGrad;
static CjColor hgrad(double x, double y, const void *u) {
    static const double ST[4] = {0, 0.36, 0.7, 1};
    const HGrad *g = (const HGrad *)u;
    (void)y;
    return grad_at(ST, g->c, 4, fmax(0, fmin(1, (x - g->x0) / (g->x1 - g->x0))));
}
typedef struct { double y0, y1; CjColor c0, c1; } VGrad;
static CjColor vgrad(double x, double y, const void *u) {
    const VGrad *g = (const VGrad *)u;
    (void)x;
    return col_mix(g->c0, g->c1, fmax(0, fmin(1, (y - g->y0) / (g->y1 - g->y0))));
}

/* the stem as rows of points (L: left edge, R: right), filled across in columns with a shade */
static void stem_fill(const double *L, const double *Rt, int rows, CjShade col, const void *u, int flags) {
    enum { COLS = 6 };
    CjVertex v[19 * (COLS + 1)];
    int idx[18 * COLS * 6], i, j, m = 0;
    for (i = 0; i < rows; i++)
        for (j = 0; j <= COLS; j++) {
            double k = (double)j / COLS, x = L[i * 2] + (Rt[i * 2] - L[i * 2]) * k, y = L[i * 2 + 1];
            CjVertex *q = &v[i * (COLS + 1) + j];
            q->x = (float)x; q->y = (float)y; q->color = col(x, y, u); q->u = q->v = 0;
        }
    for (i = 0; i + 1 < rows; i++)
        for (j = 0; j < COLS; j++) {
            int a = i * (COLS + 1) + j, b = a + COLS + 1;
            idx[m++] = a; idx[m++] = a + 1; idx[m++] = b;
            idx[m++] = a + 1; idx[m++] = b + 1; idx[m++] = b;
        }
    plat_draw_triangles(-1, v, rows * (COLS + 1), idx, m, flags);
}

void dx_draw_back(const CjDx *d, double T) {
    static Billow cap[37], stem_b[18], skirt[16];
    static int made = 0;
    double t, grow, capY, R0, cool, sw, top, H, L[19 * 2], Rt[19 * 2], outline[40 * 2];
    struct { double x, y, r, ph, k; } c[37];
    struct { double x, y, rx, ry; } sk[16];
    int i, j, n = 0;
    (void)T;
    if (!d || d->kind != DX_NUKE) return;
    if (!made) {
        CjRng r;
        rng_seed(&r, 4242);
        for (i = 0; i < 24; i++) { Billow *b = &cap[i]; b->ring = 1; b->a = i / 24.0 * CJ_TAU + rng_next(&r) * 0.2; b->r = 0.8 + rng_next(&r) * 0.3; b->s = 0.3 + rng_next(&r) * 0.14; b->ph = rng_next(&r) * CJ_TAU; }
        for (i = 24; i < 37; i++) { Billow *b = &cap[i]; b->ring = 0; b->dx = (rng_next(&r) - 0.5) * 1.25; b->dy = -0.15 - rng_next(&r) * 0.5; b->s = 0.34 + rng_next(&r) * 0.18; b->ph = rng_next(&r) * CJ_TAU; }
        for (i = 0; i < 18; i++) { Billow *b = &stem_b[i]; b->r = i / 17.0; b->dx = (rng_next(&r) - 0.5) * 0.6; b->s = 0.75 + rng_next(&r) * 0.4; b->ph = rng_next(&r) * CJ_TAU; }
        for (i = 0; i < 16; i++) { Billow *b = &skirt[i]; b->dx = (rng_next(&r) - 0.5) * 2; b->s = 0.55 + rng_next(&r) * 0.6; b->ph = rng_next(&r) * CJ_TAU; }
        made = 1;
    }
    t = d->t;
    grow = 1 - pow(1 - fmin(1, t / 2.4), 3);
    capY = d->gy - 30 - 270 * grow; R0 = 26 + 76 * pow(fmin(1, t / 1.5), 0.6);
    cool = smooth(0.35, 1.3, t);
#define HEAT(k) fmax(0, fmin(1, 1.3 - t / 1.25 - (k) * 0.35))
    glow(d->ox, capY, R0 * 2.6, 0xffaa5aff, fmax(0.14, 0.75 - t * 0.35), 1);
    glow(d->ox, d->gy - 10, 170, 0xff8c3cff, fmax(0.12, 0.65 - t * 0.3), 1);
    for (i = 0; i < 16; i++) {
        double r = (12 + 24 * grow) * skirt[i].s;
        sk[i].x = d->ox + skirt[i].dx * (40 + 120 * grow); sk[i].y = d->gy - r * 0.3; sk[i].rx = r * 1.45; sk[i].ry = r * 0.66;
    }
    sw = 9 + 11 * grow; top = capY + R0 * 0.2; H = d->gy - top;
    for (i = 0; i <= 18; i++) {
        double k = i / 18.0, wd = sw * (1 - 0.32 * sin(k * CJ_PI)) * (1 + 3 * fmax(0, 0.18 - k)), wob = sin(t * 2.2 + k * 6.5) * 2.2;
        L[i * 2] = d->ox + wob - wd; L[i * 2 + 1] = d->gy - H * k;
        Rt[i * 2] = d->ox + wob + wd; Rt[i * 2 + 1] = d->gy - H * k;
    }
    for (i = 0; i < 37; i++) {
        const Billow *b = &cap[i];
        if (b->ring) { double a = b->a + t * 0.5; c[i].x = d->ox + cos(a) * R0 * b->r; c[i].y = capY + sin(a) * R0 * 0.3 * b->r + R0 * 0.1; c[i].k = 0.55 + 0.45 * sin(a); }
        else { c[i].x = d->ox + b->dx * R0 * 0.9; c[i].y = capY + b->dy * R0; c[i].k = fmax(0, 0.2 + b->dy * 0.4); }
        c[i].r = R0 * b->s * (1 + 0.05 * sin(t * 3 + b->ph)); c[i].ph = b->ph;
    }
    for (i = 1; i < 37; i++) /* back to front, by height */
        for (j = i; j > 0 && c[j - 1].y > c[j].y; j--) { double tmp[sizeof c[0] / sizeof(double)]; memcpy(tmp, &c[j], sizeof c[0]); memcpy(&c[j], &c[j - 1], sizeof c[0]); memcpy(&c[j - 1], tmp, sizeof c[0]); }
    if (cool > 0) { /* a cartoon outline around the whole silhouette once it has cooled into smoke */
        CjColor ol = col_alpha(0x3a241cff, 0.9 * cool);
        for (i = 0; i <= 18; i++) { outline[n * 2] = L[i * 2]; outline[n * 2 + 1] = L[i * 2 + 1]; n++; }
        for (i = 18; i >= 0; i--) { outline[n * 2] = Rt[i * 2]; outline[n * 2 + 1] = Rt[i * 2 + 1]; n++; }
        outline[n * 2] = outline[0]; outline[n * 2 + 1] = outline[1]; n++;
        draw_polyline(outline, n, 4, ol, 0);
        for (i = 0; i < 16; i++) draw_ellipse(sk[i].x, sk[i].y, sk[i].rx + 2, sk[i].ry + 2, ol, 0);
        for (i = 0; i < 37; i++) draw_ellipse(c[i].x, c[i].y, c[i].r + 2, c[i].r + 2, ol, 0);
    }
    {
        double hs = HEAT(0.45);
        HGrad g;
        VGrad cg;
        g.x0 = d->ox - sw * 1.3; g.x1 = d->ox + sw * 1.3;
        g.c[0] = mixh(SMOKE_C[2], HOT[2], hs); g.c[1] = mixh(SMOKE_C[0], HOT[0], hs); g.c[2] = mixh(SMOKE_C[1], HOT[1], hs); g.c[3] = g.c[0];
        stem_fill(L, Rt, 19, hgrad, &g, 0);
        /* hot core still glowing at the foot of the stem */
        cg.y0 = d->gy; cg.y1 = d->gy - H * 0.5;
        cg.c0 = col_alpha(0xffaa46ff, 0.55 * (1 - cool * 0.6)); cg.c1 = 0xff782800;
        stem_fill(L, Rt, 19, vgrad, &cg, CJ_BLEND_ADD);
    }
    if (t > 0.5) { /* condensation collar around the stem */
        double ca = fmin(1, (t - 0.5) * 2.5) * fmax(0, 1 - (t - 1.6) * 1.2), cy = d->gy - H * 0.55, cw = sw * 2.6;
        if (ca > 0) {
            draw_ellipse_line(d->ox, cy, cw, cw * 0.2, 3.2, col_alpha(0xfaf4e8ff, 0.8 * ca));
            draw_ellipse_line(d->ox, cy - 1.2, cw * 0.9, cw * 0.16, 1.2, col_alpha(0xffffffff, 0.5 * ca));
        }
    }
    for (i = 0; i < 16; i++) {
        VGrad g;
        double hk = HEAT(0.85);
        g.y0 = sk[i].y - sk[i].ry; g.y1 = sk[i].y + sk[i].ry; g.c0 = mixh(SMOKE_C[0], HOT[0], hk); g.c1 = mixh(SMOKE_C[2], HOT[2], hk);
        draw_ellipse_shaded(sk[i].x, sk[i].y, sk[i].rx, sk[i].ry, vgrad, &g, 0);
    }
    for (i = 0; i < 37; i++) { /* one billow: lit from the top left; the underside darkens its rim */
        double x = c[i].x, y = c[i].y, r = c[i].r, heat = HEAT(c[i].k);
        CjRadial g;
        memset(&g, 0, sizeof g);
        g.x0 = x - r * 0.32; g.y0 = y - r * 0.42; g.r0 = r * 0.05; g.x1 = x; g.y1 = y; g.r1 = r;
        g.n = 3; g.stop[1] = 0.62; g.stop[2] = 1;
        g.col[0] = mixh(SMOKE_C[0], HOT[0], heat); g.col[1] = mixh(SMOKE_C[1], HOT[1], heat);
        g.col[2] = mixh(col_mix(SMOKE_C[1], SMOKE_C[2], 0.12 + 0.88 * c[i].k), HOT[2], heat);
        draw_ellipse_shaded(x, y, r, r, radial_at, &g, 0);
    }
    /* fire light on the underside of the cap */
    spr_draw_ex(spr("objects", "glow"), d->ox, capY + R0 * 0.32, 0, R0 * 1.05 / 32, R0 * 1.05 * 0.26 / 32, col_alpha(0xff8c32ff, 0.45 * (1 - cool * 0.5)), CJ_BLEND_ADD);
#undef HEAT
}

static void draw_nuke(const CjDx *d) {
    double t = d->t;
    if (t < 0.9) { /* the shock ring */
        double k = t / 0.9, r = 20 + 760 * ease_in_out(k);
        draw_ellipse_line(d->ox, d->gy - 20, r, r * 0.72, 2 + 12 * (1 - k), col_alpha(0xfffaebff, 0.75 * (1 - k)));
    }
    { /* everything turns orange (multiply) */
        double a = fmin(0.62, t * 3) * (t > 2.2 ? fmax(0.55, 1 - (t - 2.2) * 0.4) : 1);
        CjColor c = CJ_RGBA(255, (int)(255 * (1 - a + a * 0x9a / 255.0)), (int)(255 * (1 - a + a * 0x55 / 255.0)), 255);
        draw_vgrad(-20, -20, 680, 520, c, c, CJ_BLEND_MUL);
    }
    if (t >= N_XRAY && !d->collapsed) {
        char name[8];
        snprintf(name, sizeof name, "skel%d", (int)lround(clamp01((t - 0.95) / 0.25) * (JAWS - 1)));
        spr_draw_ex(spr("death", name), d->x, d->y + 0.5, 0, d->facing, 1, 0xffffffff, 0);
    }
    if (!d->collapsed) {
        double sq = d->nhat.squash;
        spr_draw_ex(spr("explorer", "hat_safari"), d->nhat.x, d->nhat.y + 0.5, d->nhat.rot, d->facing * (1 + 0.2 * sq), 1 - 0.25 * sq, 0xffffffff, 0);
    }
}

void dx_draw_top(const CjDx *d, double T) {
    double t, a;
    (void)T;
    if (!d || d->kind != DX_NUKE) return;
    t = d->t;
    a = t < 0.12 ? 1 : pow(fmax(0, 1 - (t - 0.12) / 0.85), 1.6);
    if (a > 0) draw_rect(-20, -20, 680, 520, col_alpha(0xfffdf0ff, a));
    if (t < N_XRAY) {
        CjExplorerPose o = dx_pose(d, T);
        o.no_hat = 1;
        if (t < 0.2 || (int)floor(t / 0.07) % 2 == 0) { /* x-ray: his silhouette dark blue, the bones glowing through */
            if (layer_begin(&o)) {
                layer_tint(0x0e1d4fff);
                plat_layer_end();
                glow(d->x, d->y + 0.5 - 15, 30, 0x78dcffff, 0.55, 1);
                layer_draw(d->x - 32, d->y + 0.5 - 60, 1, 1, 0, 0, 0, 0.93);
            }
            spr_draw_ex(spr("death", "skel_xray"), d->x, d->y + 0.5, 0, d->facing, 1, 0xffffffff, 0);
        } else draw_explorer(d->x, d->y + 0.5, &o);
    }
}

/* ---------- the scene ---------- */

int dx_start(CjDx *d, CjWorld *w, CjFx *fx, const CjEvent *e, int rumble_on) {
    CjPlayer *p = &w->player;
    memset(d, 0, sizeof *d);
    d->rumble = rumble_on;
    d->who = -1;
    d->facing = p->facing < 0 ? -1 : 1;
    if (!e) return 0;
    switch (e->cause) {
    case CJ_DIE_LAVA: start_melt(d, w, fx, p); break;
    case CJ_DIE_BULLET: start_burn(d, w, fx, p, e->who); break;
    case CJ_DIE_GHOST: start_soul(d, w, fx, p, e->who); break;
    case CJ_DIE_BAT: start_drain(d, w, fx, p, e->who); break;
    case CJ_DIE_PIT: start_pit(d, w, p, e->crumble); break;
    case CJ_DIE_STAKES: start_stakes(d, w, fx, p, e); break;
    case CJ_DIE_SPIKE: start_spike(d, w, fx, p, e->who); break;
    case CJ_DIE_SPEAR: start_behead(d, w, fx, p); break;
    case CJ_DIE_BOSS: start_impale(d, w, fx, p); break;
    case CJ_DIE_NUKE: start_nuke(d, w, fx, p); break;
    default: break;
    }
    if (d->kind != DX_NONE) p->dead = 1;
    return d->kind != DX_NONE;
}

int dx_update(CjDx *d, CjWorld *w, CjFx *fx, double dt) {
    double t0 = d->t, end = 0;
    if (d->kind == DX_NONE || d->done) return 0;
    d->t += dt;
    switch (d->kind) {
    case DX_MELT: update_melt(d, fx, dt); end = MELT_END; if (t0 < 0.26 && d->t >= 0.26) rumble(d, 0.15f, 0.45f, 1100); break;
    case DX_BURN: update_burn(d, w, fx, dt); end = BURN_END; if (t0 < 0.3 && d->t >= 0.3) rumble(d, 0.12f, 0.35f, 1100); break;
    case DX_SOUL: update_soul(d, w, fx, dt); end = SOUL_END; break;
    case DX_DRAIN: update_drain(d, w, fx, dt); end = DRAIN_END; break;
    case DX_PIT: update_pit(d, fx, dt); end = PIT_END; break;
    case DX_STAKES: update_stakes(d, fx, dt); end = STAKES_END; break;
    case DX_SPIKE: update_spike(d, fx, dt); end = SPIKE_END; break;
    case DX_BEHEAD: update_behead(d, w, fx, dt); end = BEHEAD_END; break;
    case DX_IMPALE: update_impale(d, fx, t0); end = I_END; break;
    case DX_NUKE: update_nuke(d, w, fx, dt); end = N_END; break;
    default: break;
    }
    if (d->t >= end) { d->done = 1; return 1; }
    return 0;
}

void dx_draw(const CjDx *d, const CjWorld *w, double t) {
    switch (d->kind) {
    case DX_MELT: draw_melt(d); break;
    case DX_BURN: draw_burn(d, t); break;
    case DX_SOUL: draw_soul(d, w, t); break;
    case DX_DRAIN: draw_drain(d, w, t); break;
    case DX_PIT: draw_pit(d, t); break;
    case DX_STAKES: draw_stakes(d, t); break;
    case DX_SPIKE: draw_spike(d, w, t); break;
    case DX_BEHEAD: draw_behead(d, w, t); break;
    case DX_IMPALE: draw_impale(d, t); break;
    case DX_NUKE: draw_nuke(d); break;
    default: break;
    }
}
