#include "render.h"

#include "foes.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cj.h"
#include "death.h"
#include "desert.h"
#include "draw.h"
#include "sprite.h"

typedef enum { ST_GRASS, ST_STONE, ST_SLATE, ST_CASTLE, ST_CHOICE, ST_COBBLE, ST_SAND } Style;
typedef struct { const char *name; Style style; int clouds; } Theme;

static const Theme THEMES[] = {
    {"sky", ST_GRASS, 6}, {"meadow", ST_GRASS, 6}, {"sunset", ST_STONE, 4}, {"night", ST_SLATE, 0},
    {"castle", ST_CASTLE, 0}, {"choice", ST_CHOICE, 0}, {"picnic", ST_COBBLE, 0}, {"grave", ST_SLATE, 6},
    {"graveGreen", ST_SLATE, 6}, {"hall", ST_CASTLE, 0}, {"desert", ST_SAND, 6},
};

static const Theme *theme_of(const char *name) {
    size_t i;
    for (i = 0; i < sizeof THEMES / sizeof THEMES[0]; i++)
        if (strcmp(THEMES[i].name, name) == 0) return &THEMES[i];
    return &THEMES[0];
}

/* ---------- scenery ---------- */

static void draw_clouds(const CjScene *s, const Theme *th, double px) {
    /* makeClouds and paintAnimatedBack in the web game */
    CjRng R;
    int i;
    rng_seed(&R, (unsigned)strlen(s->id) * 31 + 7);
    for (i = 0; i < th->clouds; i++) {
        char name[48];
        CjSprite *c;
        double x0 = rng_next(&R) * 700, y = 14 + rng_next(&R) * (strcmp(th->name, "sky") == 0 ? 230 : 160);
        double v = 4 + rng_next(&R) * 8, par = 0.01 + rng_next(&R) * 0.02, a = 0.7 + rng_next(&R) * 0.3, span, x;
        snprintf(name, sizeof name, "%s_%d", th->name, i);
        if (!(c = spr("clouds", name))) continue;
        span = 640 + c->w + 40;
        x = fmod(fmod(x0 + s->t * v, span) + span, span) - c->w - 20 - (px - 320) * par;
        spr_draw(c, x, y, col_alpha(0xffffffff, a));
    }
}

static void flame(double tx, double t) {
    double f = sin(t * 13 + tx) * 1.5, pts[64];
    int n;
    pts[0] = tx - 7; pts[1] = 208; n = 1;
    n += quad_points(pts + n * 2, 31 - n, tx - 7, 208, tx - 8, 192, tx + f, 180 - fabs(f) * 2, 6);
    n += quad_points(pts + n * 2, 31 - n, tx + f, 180 - fabs(f) * 2, tx + 8, 192, tx + 7, 208, 6);
    draw_poly(pts, n, 0xff9a2eff, 0);
    pts[0] = tx - 3.5; pts[1] = 208; n = 1;
    n += quad_points(pts + n * 2, 31 - n, tx - 3.5, 208, tx - 4, 198, tx + f * 0.6, 191, 5);
    n += quad_points(pts + n * 2, 31 - n, tx + f * 0.6, 191, tx + 4, 198, tx + 3.5, 208, 5);
    draw_poly(pts, n, 0xffe27aff, 0);
}

static void draw_animated_back(const CjScene *s, const Theme *th) {
    double t = s->t;
    int i;
    if (strcmp(th->name, "night") == 0) {
        for (i = 0; i < 38; i++) {
            double x = hash2(i, 3) * 640, y = hash2(i, 9) * 300, a = 0.5 + 0.5 * sin(t * (1.5 + hash2(i, 5) * 2) + i);
            CjColor c = col_alpha(0xfffff0ff, a * 0.9);
            draw_rect(x - 0.8, y - 0.8, 1.6, 1.6, c);
            if (a > 0.92) { draw_rect(x - 3, y - 0.3, 6, 0.6, c); draw_rect(x - 0.3, y - 3, 0.6, 6, c); }
        }
    } else if (th->style == ST_SLATE) { /* the cemeteries */
        CjColor fog = strcmp(th->name, "grave") == 0 ? 0xb991eb33 : 0x8ceb9633;
        for (i = 0; i < 7; i++) { /* fog drifting along the ground */
            double x = fmod(i * 137 + t * (9 + i * 2.5), 820) - 90, y = 402 + (i % 3) * 22 + sin(t * 0.7 + i) * 4;
            CjSprite *g = spr("objects", "glow");
            if (g) spr_draw_ex(g, x, y, 0, 95.0 / 32, 26.0 / 32, fog, 0);
        }
        for (i = 0; i < 3; i++) { /* bats flitting across the moon */
            double k = fmod(t * 0.06 + i * 0.37, 1), x = -30 + k * 700, y = 70 + i * 34 + sin(t * 2.1 + i * 2) * 14;
            double f = sin(t * 22 + i * 3), sz = 1.1 - i * 0.15, pts[80];
            int n = 1;
            pts[0] = x; pts[1] = y;
            n += quad_points(pts + n * 2, 39 - n, x, y, x - 6 * sz, y - 7 * f * sz, x - 12 * sz, y - 2 * f * sz, 5);
            n += quad_points(pts + n * 2, 39 - n, x - 12 * sz, y - 2 * f * sz, x - 7 * sz, y + 1, x - 3 * sz, y + 3 * sz, 4);
            pts[n * 2] = x + 3 * sz; pts[n * 2 + 1] = y + 3 * sz; n++;
            n += quad_points(pts + n * 2, 39 - n, x + 3 * sz, y + 3 * sz, x + 7 * sz, y + 1, x + 12 * sz, y - 2 * f * sz, 4);
            n += quad_points(pts + n * 2, 39 - n, x + 12 * sz, y - 2 * f * sz, x + 6 * sz, y - 7 * f * sz, x, y, 5);
            draw_poly(pts, n, 0x0a0514d9, 0);
        }
    } else if (th->style == ST_CASTLE) {
        int hall = strcmp(th->name, "hall") == 0;
        double xs[2];
        xs[0] = hall ? 230 : 250; xs[1] = hall ? 525 : 390;
        for (i = 0; i < 2; i++) {
            double f = sin(t * 13 + xs[i]) * 1.5;
            draw_glow(xs[i], 200, 70 + f * 4, hall ? 0xffaa464c : 0xff963c52, 0);
            flame(xs[i], t);
        }
        if (hall)
            for (i = 0; i < 14; i++) { /* dust glittering in the sunbeams */
                double bx = i % 2 ? 300 : 450, k = fmod(t * 0.05 + i * 0.13, 1), x = bx - 30 - k * 90 + sin(t + i) * 8, y = 310 + k * 150;
                draw_rect(x, y, 1.4, 1.4, col_alpha(0xfffad7ff, sin(k * CJ_PI) * 0.7));
            }
    }
}

/* ---------- tiles ---------- */

static int vis_at(const CjWorld *w, int tx, int ty, int outside) {
    if (tx < 0 || tx >= w->cols || ty < 0 || ty >= CJ_ROWS) return outside;
    return CJ_VIS[w->grid[ty * w->cols + tx] & 127];
}

/* the sprite of block (tx, ty) and its tint, as draw_tiles draws it (NULL: none) */
static CjSprite *tile_sprite(const CjWorld *w, const Theme *th, int tx, int ty, CjColor *tint) {
    char name[48];
    int mask, v, depth = 0;
    *tint = 0xffffffff;
    if (!CJ_VIS[w->grid[ty * w->cols + tx] & 127]) return NULL;
    mask = vis_at(w, tx, ty - 1, 1) | vis_at(w, tx + 1, ty, 1) << 1 | vis_at(w, tx, ty + 1, 1) << 2 | vis_at(w, tx - 1, ty, 1) << 3;
    v = (int)(hash2(tx, ty) * 4) & 3;
    if (th->style == ST_GRASS || th->style == ST_SLATE) { /* deep under other blocks: darker */
        while (depth < 5 && vis_at(w, tx, ty - depth - 1, 0)) depth++;
        if (depth) { int k = (int)(255 * (1 - fmin(0.3, depth * 0.07)) + 0.5); *tint = CJ_RGBA(k, k, k, 255); }
    }
    snprintf(name, sizeof name, "m%d_v%d", mask, v);
    { char group[48]; snprintf(group, sizeof group, "tiles/%s", th->name); return spr(group, name); }
}
CjSprite *render_tile_sprite(const CjWorld *w, const char *theme, int tx, int ty, CjColor *tint) {
    const Theme *th = theme_of(theme);
    *tint = 0xffffffff;
    if (th->style == ST_CHOICE || th->style == ST_SAND) return NULL;
    return tile_sprite(w, th, tx, ty, tint);
}

static void draw_tiles(const CjScene *s, const Theme *th) {
    const CjWorld *w = s->w;
    char group[48];
    CjSprite *sp[64];
    int tx, ty, i;
    for (ty = 0; ty < CJ_ROWS; ty++) /* invisible walls: a faint frame so the player sees where they stand */
        for (tx = 0; tx < w->cols; tx++) {
            int c = w->grid[ty * w->cols + tx];
            if (c == '~' || c == 'y') draw_rect(tx * 16, ty * 16, 16, 16, 0x080a1e33);
        }
    if (th->style == ST_CHOICE) {
        char name[48];
        snprintf(name, sizeof name, "%s_tiles", s->id);
        spr_draw(spr("props", name), 0, 0, 0xffffffff);
        return;
    }
    snprintf(group, sizeof group, "tiles/%s", th->name);
    for (i = 0; i < 64; i++) {
        char name[16];
        snprintf(name, sizeof name, "m%d_v%d", i / 4, i % 4);
        sp[i] = spr(group, name);
    }
    for (ty = 0; ty < CJ_ROWS; ty++)
        for (tx = 0; tx < w->cols; tx++) {
            int mask, v, depth = 0;
            CjColor tint = 0xffffffff;
            if (!CJ_VIS[w->grid[ty * w->cols + tx] & 127]) continue;
            mask = vis_at(w, tx, ty - 1, 1) | vis_at(w, tx + 1, ty, 1) << 1 | vis_at(w, tx, ty + 1, 1) << 2 | vis_at(w, tx - 1, ty, 1) << 3;
            v = (int)(hash2(tx, ty) * 4) & 3;
            if (th->style == ST_GRASS || th->style == ST_SLATE) { /* deep under other blocks: darker */
                while (depth < 5 && vis_at(w, tx, ty - depth - 1, 0)) depth++;
                if (depth) {
                    int k = (int)(255 * (1 - fmin(0.3, depth * 0.07)) + 0.5);
                    tint = CJ_RGBA(k, k, k, 255);
                }
            }
            spr_draw(sp[mask * 4 + v], tx * 16, ty * 16, tint);
        }
}

/* blocks about to give way: shaking harder and harder, cracked (drawCrumbling) */
static void draw_crumbling(const CjScene *s) {
    int ci, i;
    if (!s->crumb) return;
    for (ci = 0; ci < s->w->ncrumbles; ci++) {
        const CjCrumble *c = &s->w->crumbles[ci];
        double k = fmin(1, c->t / CRUMBLE_DELAY), jx = s->live ? (cj_rand() - 0.5) * (1 + 2 * k) : 0, jy = s->live ? cj_rand() * 1.4 * k : 0;
        if (c->done) continue;
        for (i = 0; i < c->n; i++) {
            const CjCrumbLook *L = &s->crumb[ci][i];
            double p[10];
            int j;
            spr_draw(L->spr, c->cells[i][0] * 16 + jx, c->cells[i][1] * 16 + jy, L->tint);
            for (j = 0; j < 5; j++) { p[j * 2] = L->crack[j * 2] + jx; p[j * 2 + 1] = L->crack[j * 2 + 1] + jy; }
            draw_polyline(p, 5, 1.1, col_alpha(0x160e20ff, 0.45 + 0.45 * k), 0);
        }
    }
}

static void draw_tile_fx(const CjScene *s, const Theme *th) {
    const CjWorld *w = s->w;
    int tx, ty;
    for (ty = 0; ty < CJ_ROWS; ty++)
        for (tx = 0; tx < w->cols; tx++) {
            int c = w->grid[ty * w->cols + tx];
            double k;
            if (c != 'g' && c != 'b') continue;
            k = sin(s->t * 3 + tx * 1.3);
            if (k > 0.7) { /* a glint */
                double x = tx * 16 + 8 + sin(tx * 9) * 5, y = ty * 16 - 3 - (k - 0.7) * 20;
                double p[20] = {x, y, x, y - 3, x + 1, y - 1, x + 3, y, x + 1, y + 1, x, y + 3, x - 1, y + 1, x - 3, y, x - 1, y - 1, x, y - 3};
                draw_poly(p, 10, col_alpha(0xfff0aaff, (1 - k) * 3), 0);
            }
        }
    if (th->style == ST_CHOICE) { /* the two arrows */
        double p = 0.75 + 0.25 * sin(s->t * 3);
        int side;
        for (side = 0; side < 2; side++) {
            double x = side ? 470 : 170, y = 360, d = side ? 1 : -1;
            double pts[16] = {x + d * 6, y, x - d * 40, y - 14, x + d * 6, y - 14, x + d * 6, y - 30, x + d * 40, y,
                              x + d * 6, y + 30, x + d * 6, y + 14, x - d * 40, y + 14};
            double outline[18];
            CjColor col = col_alpha(side ? 0x5aa8ffff : 0xff5a70ff, p);
            draw_poly(pts, 8, col, 0);
            memcpy(outline, pts + 2, sizeof(double) * 14);
            outline[14] = pts[2]; outline[15] = pts[3];
            draw_polyline(outline, 8, 3, col_alpha(0xffffff99, p), 0);
        }
    }
}

/* ---------- lava (drawLava) ---------- */

static double wave(double x, double t) { return 3 + sin(x * 0.09 + t * 2.2) * 1.3 + sin(x * 0.23 - t * 3.1) * 0.9; }

static void draw_lava(const CjScene *s) {
    const CjWorld *w = s->w;
    double t = s->t;
    int tx, ty;
#define LAVA_AT(x, y) ((x) >= 0 && (x) < w->cols && (y) >= 0 && (y) < CJ_ROWS && w->grid[(y) * w->cols + (x)] == '!')
    for (ty = 0; ty < CJ_ROWS; ty++) {
        tx = 0;
        while (tx < w->cols) {
            int e, k, surf = 0;
            double x0, x1, y, x;
            if (!LAVA_AT(tx, ty)) { tx++; continue; }
            e = tx;
            while (e < w->cols && LAVA_AT(e, ty)) e++;
            x0 = tx * 16; x1 = e * 16; y = ty * 16;
            for (k = tx; k < e; k++) if (!LAVA_AT(k, ty - 1)) surf = 1;
            if (surf) {
                CjVertex v[2 * 170 + 4];
                int idx[6 * 170], n = 0, m = 0, i;
                double line[2 * 170];
                int nl = 0;
                for (x = x0; x <= x1 + 0.01 && n < 2 * 168; x += 4) {
                    double top = y + wave(x, t), mid = y + 16 * 0.35;
                    /* two bands of the gradient: hot surface to orange, orange to deep red */
                    v[n].x = (float)x; v[n].y = (float)top; v[n].color = 0xffcf4aff; v[n].u = v[n].v = 0; n++;
                    v[n].x = (float)x; v[n].y = (float)(mid > top ? mid : top); v[n].color = 0xff7a22ff; v[n].u = v[n].v = 0; n++;
                    line[nl * 2] = x; line[nl * 2 + 1] = top; nl++;
                }
                for (i = 0; i + 2 < n; i += 2) {
                    idx[m++] = i; idx[m++] = i + 1; idx[m++] = i + 2;
                    idx[m++] = i + 2; idx[m++] = i + 1; idx[m++] = i + 3;
                }
                plat_draw_triangles(-1, v, n, idx, m, 0);
                draw_vgrad(x0, y + 16 * 0.35, x1 - x0, 16 * 0.65, 0xff7a22ff, 0xb8190fff, 0);
                draw_polyline(line, nl, 1.3, 0xfff5b4e6, 0);
                draw_vgrad(x0, y - 26, x1 - x0, 30, 0xff6e1e00, 0xff782852, CJ_BLEND_ADD); /* the glow over it */
            } else {
                draw_vgrad(x0, y, x1 - x0, 16 * 0.35, 0xff6a1fff, 0xff7a22ff, 0);
                draw_vgrad(x0, y + 16 * 0.35, x1 - x0, 16 * 0.65, 0xff7a22ff, 0xb8190fff, 0);
            }
            for (x = x0 + 4; x < x1; x += 11) {
                double yy = y + 9 + sin(x + t * 1.5) * 2;
                draw_ellipse(x + sin(t + x) * 2, yy, 2.4, 1.1, 0x780a0559, 0);
            }
            tx = e;
        }
    }
#undef LAVA_AT
}

/* ---------- objects ---------- */

static void draw_props(const CjScene *s) {
    int i, n = 0;
    char name[48];
    for (i = 0; i < s->w->def->nents; i++) {
        if (strcmp(s->w->def->ents[i].kind, "prop") != 0) continue;
        snprintf(name, sizeof name, "%s_%d", s->id, n++);
        spr_draw(spr("props", name), 0, 0, 0xffffffff);
    }
    for (i = 0; i < s->w->nspikes; i++) {
        snprintf(name, sizeof name, "%s_stake%d", s->id, i);
        spr_draw(spr("props", name), 0, 0, 0xffffffff);
    }
}

static void draw_exits(const CjScene *s) {
    int i;
    for (i = 0; i < s->w->nexits; i++) {
        const CjExit *e = &s->w->exits[i];
        double a = 0.26 + 0.12 * sin(s->t * 3);
        spr_draw_ex(spr("objects", "glow"), e->x + 16, e->y + 12, 0, 30.0 / 32, 30.0 / 32, col_alpha(0xffdc78ff, a), CJ_BLEND_ADD);
        spr_draw(spr("objects", "exit_post"), e->x, e->y, 0xffffffff);
        spr_draw_ex(spr("objects", "exit_board"), e->x + 16, e->y + 10, sin(s->t * 2) * 0.03, 1, 1, 0xffffffff, 0);
    }
}

/* the floor under him, for his shadow (groundBelow) */
static int ground_below(const CjWorld *w, double x0, double x1, double y, double *gy) {
    int tx, ty;
    for (ty = (int)fmax(0, floor(y / 16)); ty < CJ_ROWS; ty++)
        for (tx = (int)floor(x0 / 16); tx <= (int)floor(x1 / 16); tx++)
            if (CJ_VIS[tile_code(w, tx, ty) & 127]) { *gy = ty * 16; return 1; }
    return 0;
}

static void draw_player(const CjScene *s) {
    const CjPlayer *p = &s->w->player;
    const CjVis *v = s->vis;
    double x = p->px + (p->x - p->px) * s->a, y = p->py + (p->y - p->py) * s->a, fx = x + p->w / 2, fy = y + p->h, gy;
    CjExplorerPose o;
    if (ground_below(s->w, x + 2, x + p->w - 2, fy - 1, &gy) && fy > -4) {
        double d = gy - fy, k = fmax(0, 1 - d / 160);
        if (k > 0) draw_ellipse(fx, gy, 10 * (0.5 + 0.5 * k), 2.6 * (0.5 + 0.5 * k), col_alpha(0x0a0519ff, 0.28 * k), 0);
    }
    memset(&o, 0, sizeof o);
    o.facing = p->facing; o.on_ground = p->on_ground;
    o.sx = v->sx * s->player_scale; o.sy = v->sy * s->player_scale;
    o.vx = p->vx; o.vy = p->vy; o.phase = v->phase; o.t = s->t;
    o.hat = fmax(-4, fmin(3, v->hat));
    o.alpha = p->grace > 0 ? 0.55 + 0.45 * pow(sin(s->t * 40), 2) : 1;
    o.face = s->w->alarm ? FACE_SHOCK : v->blink > 0 ? FACE_BLINK : FACE_NORMAL;
    draw_explorer(fx, fy + 0.5, &o);
    if (fy < 2) { /* above the top of the screen: an arrow shows where he is */
        double ax = fmax(10, fmin(630, fx)), pts[6] = {ax, 4, ax + 8, 16, ax - 8, 16}, ol[8] = {ax, 4, ax + 8, 16, ax - 8, 16, ax, 4};
        draw_poly(pts, 3, 0xffd23fff, 0);
        draw_polyline(ol, 4, 2, 0x1a2b52ff, 0);
    }
}

void render_backdrop(const char *id, const char *theme, double t) {
    CjScene sc;
    memset(&sc, 0, sizeof sc);
    sc.id = id;
    sc.t = t;
    spr_draw(spr("backgrounds", id), 0, 0, 0xffffffff);
    draw_clouds(&sc, theme_of(theme), 320);
    draw_animated_back(&sc, theme_of(theme));
}

void render_level(const CjScene *s) {
    const Theme *th = theme_of(s->w->def->theme);
    const CjPlayer *p = &s->w->player;
    double cx = s->w->cam.on ? s->w->cam.px + (s->w->cam.x - s->w->cam.px) * s->a : 0; /* wide levels: the camera */
    double px = s->w->has_player ? p->x - cx : 320;
    spr_draw(spr("backgrounds", s->id), 0, 0, 0xffffffff);
    draw_clouds(s, th, px);
    draw_animated_back(s, th);
    if (th->style == ST_SAND) desert_scenery(s->t, cx);
    if (s->dx) dx_draw_back(s->dx, s->t); /* level 2: the mushroom cloud */
    plat_set_offset((float)(s->ox - cx), (float)s->oy);
    if (th->style == ST_SAND) desert_ground(s->w, s->id, cx, s->t);
    else draw_tiles(s, th);
    draw_crumbling(s);
    draw_props(s);
    draw_lava(s);
    draw_tile_fx(s, th);
    foes_draw_signs(s);
    draw_exits(s);
    foes_draw_mid(s);
    if (strcmp(s->id, "end") == 0) finale_draw_end_princess(s->w, s->t);
    if (s->fin->carry) finale_draw_carry(s->fin, s->w, s->t);
    else if (s->draw_player && s->w->has_player) draw_player(s);
    foes_draw_front(s);
    if (s->dx) dx_draw(s->dx, s->w, s->t);
    fx_draw(s->fx);
    if (s->dx) dx_draw_top(s->dx, s->t);
    plat_set_offset(0, 0);
}
