#include "finale.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "draw.h"
#include "explorer.h"
#include "foes.h"
#include "sfx.h"
#include "sprite.h"

#define PIPE_X 618
#define PIPE_Y 11
#define PIPE_FLOOR 464
#define PRINCESS_FRAMES 12
#define CAGE_OPEN 8

/* FIN in game.js: seconds from the valve */
#define FIN_FLOW 0.3
#define FIN_BURST 1.25
#define FIN_POUR0 1.3
#define FIN_POUR1 3.5
#define FIN_MELT0 1.55
#define FIN_MELT1 3.1
#define FIN_DROP0 3.75
#define FIN_DROP1 4.95
#define FIN_OPEN0 5.1
#define FIN_OPEN1 5.6
#define FIN_OUT 5.7
/* CARRY: seconds from the moment he reaches her */
#define CARRY_LIFT 0.4
#define CARRY_KISS 1.0
#define CARRY_PECK 1.3
#define CARRY_END 2.8
#define CRY_AFTER 5.0
#define KISS_BLUSH 3.2

static double smooth(double a, double b, double x) { double k = fmax(0, fmin(1, (x - a) / (b - a))); return k * k * (3 - 2 * k); }
static double ease_in_out(double k) { return k < 0.5 ? 2 * k * k : 1 - pow(2 - 2 * k, 2) / 2; }
static double lerp(double a, double b, double k) { return a + (b - a) * k; }
static int frame_of(double t, double freq, int n) {
    double u = fmod(t * freq, CJ_TAU);
    if (u < 0) u += CJ_TAU;
    return (int)(u / CJ_TAU * n) % n;
}
static CjSprite *foe(const char *fmt, int i) {
    char name[40];
    snprintf(name, sizeof name, fmt, i);
    return spr("foes", name);
}

void finale_start(CjFinale *f, const CjWorld *w) {
    memset(f, 0, sizeof *f);
    f->active = 1;
    f->burst_x = w->has_boss ? fmax(40, fmin(600, w->boss.x + 100)) : 320;
    f->bx = w->has_boss ? w->boss.x : 0;
    f->by = w->has_boss ? w->boss.y : 272;
    f->walk = w->has_boss ? w->boss.dist / 44 * CJ_PI : 0;
    f->cage_x = w->cage_x; f->cage_y = f->cage_y0 = w->cage_y;
    sfx_play("valve");
}

static CjParticle *dot(CjFx *fx, double x, double y, double vx, double vy, double life, double size, CjColor c) {
    CjParticle *q = fx_spawn(fx, FX_DOT, x, y);
    if (q) { q->vx = vx; q->vy = vy; q->g = 900; q->life = life; q->size = size; q->color = c; }
    return q;
}

static void heart(CjFx *fx, double x, double y, double vx, double vy, double life, double size) {
    CjParticle *q = fx_spawn(fx, FX_HEART, x, y);
    if (q) { q->vx = vx; q->vy = vy; q->life = life; q->size = size; q->color = 0xff5d8fff; }
}

void finale_update(CjFinale *f, CjWorld *w, CjFx *fx, double dt) {
    double t0 = f->t, m;
    int i;
#define AT(x) (t0 < (x) && f->t >= (x))
    if (f->carry) { /* he holds her; caught in a jump, he lands with her */
        CjPlayer *p = &w->player;
        double c0 = f->carry_t;
        f->carry_t += dt;
        if (f->carry_fl > 0 && p->y + p->h < f->carry_fl) {
            f->carry_vy += PHYS_G * PHYS_FALL_MULT * dt;
            p->y = p->py = fmin(f->carry_fl - p->h, p->y + f->carry_vy * dt);
        }
        if (c0 < CARRY_LIFT * 0.5 && f->carry_t >= CARRY_LIFT * 0.5) sfx_play("boing");
        if (c0 < CARRY_PECK && f->carry_t >= CARRY_PECK) { /* she kisses his cheek, he goes red */
            sfx_play("kiss");
            double hx = p->x + p->w / 2 + f->carry_face * 6, hy = p->y + 6;
            f->blush = KISS_BLUSH;
            for (i = 0; i < 8; i++) heart(fx, hx + (cj_rand() - 0.5) * 16, hy, (cj_rand() - 0.5) * 50, -50 - cj_rand() * 40, 1.4, 3 + cj_rand() * 3);
        }
        if (f->blush > 0) f->blush = fmax(0, f->blush - dt);
        if (cj_rand() < dt * 6) heart(fx, w->princess_x + 16 + (cj_rand() - 0.5) * 20, w->princess_y + 6, 0, -40, 1.6, 4 + cj_rand() * 3);
        return;
    }
    f->t += dt;
    f->spin += dt * (f->t < 0.7 ? 16 : 16 * fmax(0, 1 - (f->t - 0.7) / 0.8));
    if (AT(FIN_FLOW)) sfx_play("gurgle");
    if (AT(FIN_POUR0)) sfx_play("pour");
    if (AT(FIN_MELT0)) sfx_play("scream");
    if (AT(FIN_MELT0 + 0.5)) sfx_play("fizz");
    if (AT(FIN_DROP0) && w->has_cage) sfx_play("chain");
    if (AT(FIN_DROP1) && w->has_cage) sfx_play("clunk");
    if (AT(FIN_OPEN0) && w->has_cage) sfx_play("creak");
    if (AT(FIN_BURST)) {
        sfx_play("burst");
        f->shake = 5;
        for (i = 0; i < 16; i++)
            dot(fx, f->burst_x + (cj_rand() - 0.5) * 16, PIPE_Y + 8, (cj_rand() - 0.5) * 220, -40 + cj_rand() * 160, 0.6 + cj_rand() * 0.4, 1.2 + cj_rand() * 1.4, 0xaae1fff2);
    }
    m = smooth(FIN_MELT0, FIN_MELT1, f->t);
    if (f->t > FIN_POUR0 && f->t < FIN_POUR1) { /* splashes where the water lands: on his head while he lasts, then on the floor */
        double hit_y = m < 0.9 ? f->by + 30 + m * 150 : 462;
        for (i = 0; i < 3; i++)
            dot(fx, f->burst_x + (cj_rand() - 0.5) * 30, hit_y, (cj_rand() - 0.5) * 200, -80 - cj_rand() * 140, 0.5 + cj_rand() * 0.3, 1 + cj_rand() * 1.4, 0xaae1ffe6);
        if (m > 0.05 && m < 1 && cj_rand() < dt * 30) {
            CjParticle *q = fx_spawn(fx, FX_PIECE, f->bx + 50 + cj_rand() * 100, f->by + 60 + cj_rand() * 120 * (1 - m));
            if (q) {
                q->vx = (cj_rand() - 0.5) * 50; q->vy = cj_rand() * 40; q->g = 600; q->drag = 1; q->vr = (cj_rand() - 0.5) * 6;
                q->life = 0.8; q->size = 2 + cj_rand() * 2.5; q->color = cj_rand() < 0.5 ? 0xb77a45ff : 0x8a5530ff; q->floor = 462;
            }
        }
    }
    if (AT(FIN_MELT1 + 0.4)) w->has_boss = 0; /* nothing left but a soggy heap */
    if (w->has_cage) {
        f->cage_y = f->cage_y0 + (408 - f->cage_y0) * ease_in_out(smooth(FIN_DROP0, FIN_DROP1, f->t));
        if (AT(FIN_DROP1)) fx_dust(fx, f->cage_x + 20, 462, 10, 50, 0xf0d7beff);
        if (AT(FIN_OUT)) {
            f->freed = 1;
            sfx_play("free");
            w->has_princess = 1; w->princess_x = f->cage_x + 4; w->princess_y = 432;
            for (i = 0; i < 8; i++) heart(fx, f->cage_x + 20 + (cj_rand() - 0.5) * 24, 430, 0, -40 - cj_rand() * 30, 1.6, 4 + cj_rand() * 3);
        }
    }
    if (f->freed && w->has_princess) {
        const CjPlayer *p = &w->player;
        f->pr_wait += dt;
        if (!f->pr_cry && f->pr_wait > CRY_AFTER) { f->pr_cry = 1; f->pr_sob = 0; } /* he has not come to her: she bursts into tears */
        if (f->pr_cry) {
            if ((f->pr_sob -= dt) <= 0) { f->pr_sob = 1.5; sfx_play("sob"); }
            if (cj_rand() < dt * 9) {
                int s;
                for (s = -1; s <= 1; s += 2) {
                    CjParticle *q = fx_spawn(fx, FX_DOT, w->princess_x + 16 + s * 3 + (cj_rand() - 0.5), w->princess_y + 15);
                    if (q) { q->vx = s * (25 + cj_rand() * 30); q->vy = -50 - cj_rand() * 40; q->g = 700; q->drag = 0.5; q->life = 0.6; q->size = 0.9 + cj_rand() * 0.5; q->color = 0x82cdfff2; }
                }
            }
        } else if (w->has_player && !p->dead) { /* she runs to her rescuer */
            double d = p->x + p->w / 2 - (w->princess_x + 16);
            if (fabs(d) > 2) w->princess_x += (d > 0 ? 1 : -1) * fmin(fabs(d), 75 * dt);
        }
    }
#undef AT
}

void finale_carry(CjFinale *f, CjWorld *w, CjFx *fx) {
    static const CjColor COLS[] = {0xff4d6dff, 0xffd23fff, 0x4dd2ffff, 0x8aff7aff, 0xc77dffff};
    CjPlayer *p = &w->player;
    int i;
    f->carry = 1; f->carry_t = 0; f->carry_vy = 0;
    f->carry_face = w->princess_x + 16 < p->x + p->w / 2 ? -1 : 1;
    f->carry_fl = w->princess_y + 32;
    f->pr_cry = 0;
    p->facing = f->carry_face;
    for (i = 0; i < 90; i++) {
        double a = -CJ_PI / 2 + (cj_rand() - 0.5) * 2.2, v = 180 + cj_rand() * 260;
        CjParticle *q = fx_spawn(fx, FX_CONFETTI, w->princess_x + 16, w->princess_y + 10);
        if (!q) break;
        q->vx = cos(a) * v; q->vy = sin(a) * v; q->g = 260; q->drag = 1.6; q->vr = (cj_rand() - 0.5) * 12;
        q->life = 2 + cj_rand(); q->color = COLS[i % 5];
    }
}

int finale_done(const CjFinale *f) { return f->carry && f->carry_t >= CARRY_END; }

/* ---------- drawing ---------- */

static void add_rect(double x, double y, double w, double h, CjColor c) {
    double q[8] = {x, y, x + w, y, x + w, y + h, x, y + h};
    draw_poly(q, 4, c, CJ_BLEND_ADD);
}

/* the water rushing through the pipe (a bright pulse) and the pipe torn open over the boss */
static void draw_pipe_fx(double flow, double burst_x, double burst) {
    if (flow > 0) {
        double l1 = PIPE_FLOOR - 40 - PIPE_Y, l2 = PIPE_X - burst_x, d = flow * (l1 + l2), up = fmin(d, l1);
        add_rect(PIPE_X - 2.5, PIPE_FLOOR - 40 - up, 5, up, 0x78c8ff8c);
        if (d > l1) add_rect(PIPE_X - fmin(d - l1, l2), PIPE_Y - 2.5, fmin(d - l1, l2), 5, 0x78c8ff8c);
    }
    if (burst > 0) {
        double pts[2 * 10], l[4];
        int n = 0, i;
        pts[n++] = burst_x - 12 * burst; pts[n++] = PIPE_Y + 5;
        for (i = 0; i <= 6; i++) { pts[n++] = burst_x - 12 * burst + i * 4 * burst; pts[n++] = PIPE_Y + 5 + (i % 2 ? 3.5 : 0.5) * burst; }
        pts[n++] = burst_x + 12 * burst; pts[n++] = PIPE_Y + 5;
        draw_poly(pts, n / 2, 0x1a1e26ff, 0);
        l[0] = burst_x - 13 * burst; l[1] = PIPE_Y + 5; l[2] = burst_x - 15 * burst; l[3] = PIPE_Y + 9 * burst;
        draw_polyline(l, 2, 1.2, 0xc9d3dfff, 0);
        l[0] = burst_x + 13 * burst; l[1] = PIPE_Y + 5; l[2] = burst_x + 16 * burst; l[3] = PIPE_Y + 8 * burst;
        draw_polyline(l, 2, 1.2, 0xc9d3dfff, 0);
    }
}

static void draw_princess_at(double x, double y, double t, int kind, int face) {
    /* kind: 0 waving for help, 1 happy, 2 crying; face -1 left (as exported), 1 right */
    static const char *K[] = {"princess_wave%d", "princess_happy%d", "princess_cry%d"};
    spr_draw_ex(foe(K[kind], frame_of(t, kind ? 9 : 10, PRINCESS_FRAMES)), x + 16, y + 32, 0, face > 0 ? -1 : 1, 1, 0xffffffff, 0);
}

void finale_draw_end_princess(const CjWorld *w, double t) {
    /* the end screen: she stands at (560, 432), happy, and turns to him when he comes near */
    const CjPlayer *p = &w->player;
    int face = -1;
    if (w->has_player && !p->dead && fabs(p->x + p->w / 2 - 576) < 90) face = p->x + p->w / 2 < 576 ? -1 : 1;
    draw_princess_at(560, 432, t, 1, face);
}

static void help_bubble(const char *name, double x, double y, double t) {
    double b = sin(t * 5) * 1.6, s = 1 + fmax(0, sin(t * 5)) * 0.06;
    spr_draw_ex(spr("foes", name), x + 16, y + 6 + b, 0, s, s, 0xffffffff, 0);
}

void finale_draw_back(const CjFinale *f, const CjWorld *w, const char *id, double t) {
    double ft = f->active ? f->t : 0;
    (void)id;
    spr_draw(spr("foes", "pipe"), 0, 0, 0xffffffff);
    if (f->active) draw_pipe_fx(smooth(FIN_FLOW, FIN_BURST, ft), f->burst_x, smooth(FIN_BURST, FIN_BURST + 0.08, ft));
    if (w->has_cage) {
        double cx = f->active ? f->cage_x : w->cage_x, cy = f->active ? f->cage_y : w->cage_y, yy;
        double open = f->active ? smooth(FIN_OPEN0, FIN_OPEN1, ft) : 0;
        for (yy = PIPE_Y + 4; yy < cy - 4; yy += 6) draw_ellipse_line(cx + 20, yy + 3, 1.8, 3, 2, 0x3b3344ff); /* the chain */
        spr_draw(spr("foes", "cage_back"), cx, cy, 0xffffffff);
        if (!f->freed) draw_princess_at(cx + 4, cy + 20, t, f->active && ft > FIN_MELT1 ? 1 : 0, -1);
        spr_draw(foe("cage_open%d", (int)floor(open * CAGE_OPEN + 0.5)), cx, cy, 0xffffffff);
        if (!f->active || ft < FIN_MELT1) help_bubble("help", cx - 40, cy + 4, t);
    }
    if (w->has_valve) {
        double vx = PIPE_X - 6, vy = w->valve_y + 7;
        spr_draw(spr("foes", "valve_body"), vx, vy, 0xffffffff);
        spr_draw_ex(spr("foes", "valve_wheel"), vx, vy, f->active ? f->spin : 0, 1, 1, 0xffffffff, 0);
    }
}

void finale_draw_princess(const CjFinale *f, const CjWorld *w, double t) {
    const CjPlayer *p = &w->player;
    int face = f->pr_cry && p->x + p->w / 2 >= w->princess_x + 16 ? 1 : -1;
    if (f->carry) return;
    draw_princess_at(w->princess_x, w->princess_y, t, f->pr_cry ? 2 : 1, face);
    if (f->pr_cry) help_bubble("help_comeback", w->princess_x, w->princess_y - 34, t);
}

/* the boss's remains: a soggy heap with his two candy eyes (drawBossMush) */
static void draw_mush(double x, double y, double k, double t) {
    double hw = 26 + 40 * k, hh = 4 + 10 * k, top[2 * 13], ol[2 * 15];
    CjVertex v[2 * 13];
    int idx[12 * 6], i, n = 0;
    if (k <= 0) return;
    draw_ellipse(x, y, hw + 6, 3, 0x0a05144c, 0);
    for (i = 0; i <= 12; i++) {
        double u = i / 12.0, xx = x - hw + u * hw * 2, bump = sin(u * CJ_PI) * hh * (0.85 + 0.15 * sin(i * 2.7 + t * 2));
        top[i * 2] = xx; top[i * 2 + 1] = y - bump;
        v[i * 2].x = (float)xx; v[i * 2].y = (float)(y - bump); v[i * 2].color = col_mix(0xb77a45ff, 0x6e4222ff, 1 - bump / hh);
        v[i * 2 + 1].x = (float)xx; v[i * 2 + 1].y = (float)y; v[i * 2 + 1].color = 0x6e4222ff;
        v[i * 2].u = v[i * 2].v = v[i * 2 + 1].u = v[i * 2 + 1].v = 0;
    }
    for (i = 0; i < 12; i++) {
        int a = i * 2, b = a + 2;
        idx[n++] = a; idx[n++] = a + 1; idx[n++] = b; idx[n++] = b; idx[n++] = a + 1; idx[n++] = b + 1;
    }
    plat_draw_triangles(-1, v, 26, idx, n, 0);
    memcpy(ol, top, sizeof top);
    ol[26] = x + hw; ol[27] = y; ol[28] = x - hw; ol[29] = y;
    draw_polyline(ol, 15, 1.5, 0x3a1d0cff, 0);
    draw_ellipse(x - hw * 0.3, y - hh * 0.7, hw * 0.25, hh * 0.18, 0xffebc859, 0);
    for (i = 0; i < 5; i++) { /* runny icing */
        double xx = x - hw * 0.6 + i * hw * 0.3, c[2 * 9];
        int m = 2;
        c[0] = xx; c[1] = y - hh * 0.55;
        m += quad_points(c + 2, 8, xx, y - hh * 0.55, xx + 3, y - hh * 0.75, xx + 6, y - hh * 0.5, 8);
        draw_polyline(c, m, 1.6, 0xffffffcc, 0);
    }
    if (k > 0.5) { /* candy eyes floating on top */
        double e = (k - 0.5) * 2;
        for (i = 0; i < 2; i++) {
            double ex = x + (i ? 10 : -10) * (1 + k), ey = y - hh * 0.8 + sin(t * 3 + i) * 0.8;
            draw_ellipse(ex, ey, 4.2 * e, 4.2 * e, 0xffffffff, 0);
            draw_ellipse_line(ex, ey, 4.2 * e, 4.2 * e, 1, 0x3a1d0cff);
            draw_ellipse(ex + 0.8, ey, 2 * e, 2 * e, 0xe8283aff, 0);
        }
    }
}

/* water pouring from the burst pipe (drawWaterfall); k: 0..1 width */
static void draw_waterfall(double x, double top, double bottom, double k, double t) {
    CjVertex v[3 * 40];
    int idx[39 * 12], nv = 0, ni = 0, rows = 0, i;
    double w = 6 + 34 * k, y;
    if (k <= 0) return;
    for (y = top; y <= bottom + 11.99 && rows < 40; y += 12, rows++) {
        double yy = fmin(y, bottom), spread = w / 2 * fmin(1, (yy - top) / 40 + 0.4);
        double l = x - spread + sin(yy * 0.08 + t * 18) * 1.4, r = x + spread + sin(yy * 0.07 - t * 17) * 1.4;
        CjVertex a = {(float)l, (float)yy, 0x5aaaff59, 0, 0}, c = {(float)((l + r) / 2), (float)yy, 0xaae1ffbf, 0, 0}, b = {(float)r, (float)yy, 0x5aaaff59, 0, 0};
        v[nv++] = a; v[nv++] = c; v[nv++] = b;
    }
    for (i = 0; i + 1 < rows; i++) {
        int o = i * 3, q = o + 3, j;
        for (j = 0; j < 2; j++) {
            idx[ni++] = o + j; idx[ni++] = o + j + 1; idx[ni++] = q + j;
            idx[ni++] = q + j; idx[ni++] = o + j + 1; idx[ni++] = q + j + 1;
        }
    }
    plat_draw_triangles(-1, v, nv, idx, ni, 0);
    for (i = 0; i < 5; i++) { /* streaks running down */
        double sx = x + (i - 2) * w * 0.18, off = fmod(t * 520 + i * 97, 90);
        for (y = top + off; y < bottom; y += 90) {
            double l[4] = {sx, y, sx + sin(y) * 0.8, fmin(bottom, y + 22)};
            draw_polyline(l, 2, 1.2, 0xffffffbf, 0);
        }
    }
}

/* the water spreading on the floor (drawFloodPool) */
static void draw_flood(double x, double y, double r, double t, double a) {
    CjVertex v[2 * 40];
    double line[2 * 40];
    int idx[39 * 6], nv = 0, ni = 0, n = 0, i;
    double k;
    if (r <= 1 || a <= 0) return;
    for (k = -r; k <= r + 0.001 && n < 40; k += 8, n++) {
        double kk = fmin(k, r), yy = y - 4.5 - sin(kk * 0.12 + t * 6) * 1.2 - (1 - fabs(kk) / r) * 2;
        CjVertex tv = {(float)(x + kk), (float)yy, col_alpha(0x8cd2ffbf, a), 0, 0}, bv = {(float)(x + kk), (float)y, col_alpha(0x3c82dc8c, a), 0, 0};
        v[nv++] = tv; v[nv++] = bv;
        line[n * 2] = x + kk; line[n * 2 + 1] = yy;
    }
    for (i = 0; i + 1 < n; i++) {
        int o = i * 2;
        idx[ni++] = o; idx[ni++] = o + 1; idx[ni++] = o + 2; idx[ni++] = o + 2; idx[ni++] = o + 1; idx[ni++] = o + 3;
    }
    plat_draw_triangles(-1, v, nv, idx, ni, 0);
    draw_polyline(line, n, 1, col_alpha(0xffffffb3, a), 0);
}

void finale_draw_boss(const CjFinale *f, double t) {
    double m = smooth(FIN_MELT0, FIN_MELT1, f->t), cx = f->bx + 100, fy = f->by + 192, k;
    if (m < 1 && f->t < FIN_MELT1 + 0.4) { /* sagging and going soft under the water */
        double sh = f->t > FIN_BURST ? sin(t * 60) * 1.2 * (1 - m) : 0;
        CjBossPose P = {0, 70, 116, 0, 0, 0, 0};
        P.a = 0.25 * smooth(0, 0.5, f->t); P.fx = 70; P.fy = 116; P.lift = 0;
        P.roar = f->t > FIN_BURST ? 1 : 0.6 * smooth(0, 0.4, f->t);
        draw_boss_ex(f->bx + sh, f->by, t, f->walk, &P, 1 + 0.35 * m, fmax(0.06, 1 - 0.88 * m), cx, fy, 1 - smooth(0.65, 1, m));
    }
    draw_mush(cx, 464, smooth(FIN_MELT0 + 0.5, FIN_MELT1 + 0.4, f->t), t);
    k = smooth(FIN_BURST, FIN_BURST + 0.15, f->t) * (1 - smooth(FIN_POUR1 - 0.25, FIN_POUR1, f->t));
    draw_waterfall(f->burst_x, PIPE_Y + 4, 462, k, t);
    draw_flood(f->burst_x, 464.5, 150 * smooth(FIN_POUR0, FIN_POUR1, f->t), t, 1 - smooth(FIN_POUR1, FIN_POUR1 + 1.2, f->t));
}

/* he holds the princess in his arms; she raises her head and kisses his cheek (drawCarry) */
void finale_draw_carry(const CjFinale *f, const CjWorld *w, double t) {
    const CjPlayer *p = &w->player;
    double k = smooth(0, CARRY_LIFT, f->carry_t);
    double kiss = smooth(CARRY_KISS - 0.3, CARRY_KISS, f->carry_t) * (1 - smooth(CARRY_PECK + 0.25, CARRY_PECK + 0.6, f->carry_t));
    double fx = p->x + p->w / 2, fy = p->y + p->h + 0.5, bl = fmin(1, f->blush / 0.8), face = f->carry_face;
    double tx = lerp(13, -13.5, k), ty = lerp(0, -13, k) - 2.5 * kiss, ang = CJ_PI / 2 * k - 0.45 * kiss;
    CjExplorerPose o;
    memset(&o, 0, sizeof o);
    o.facing = f->carry_face; o.sx = o.sy = 1; o.on_ground = 1; o.t = t; o.alpha = 1;
    o.face = f->blush > 0.9 ? FACE_LOVE : FACE_NORMAL; o.blush = bl; o.pose = POSE_CARRY;
    draw_explorer(fx, fy, &o);
    /* from standing beside him to lying in his arms; then up to his cheek */
    spr_draw_ex(foe(kiss > 0.45 ? "princess_pucker%d" : "princess_happy%d", frame_of(t, 9, PRINCESS_FRAMES)),
                fx + face * tx, fy + ty, face * ang, face * lerp(1, 0.75, k), 1, 0xffffffff, 0);
    spr_draw_ex(spr("explorer", "arm"), fx + face * 2.6, fy - 15.4, face * -1.25, face, 1, 0xffffffff, 0); /* his near arm round her */
}
