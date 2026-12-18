#include "foes.h"
#include "death.h"
#include "desert.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "draw.h"
#include "finale.h"
#include "sprite.h"

#define GHOST_FRAMES 12
#define BAT_FRAMES 12
#define WARN_FRAMES 8
#define FIREBALL_FRAMES 12
#define BUNKER_FRAMES 16
#define ROARS 10

static double lerp(double a, double b, double k) { return a + (b - a) * k; }
static double smooth(double a, double b, double x) { double k = fmax(0, fmin(1, (x - a) / (b - a))); return k * k * (3 - 2 * k); }
/* frame of a motion of period 2 pi / freq at time t */
static int frame_of(double t, double freq, double ph, int n) {
    double u = fmod(t * freq + ph, CJ_TAU);
    if (u < 0) u += CJ_TAU;
    return (int)(u / CJ_TAU * n) % n;
}
static CjSprite *foe(const char *fmt, int i) {
    char name[40];
    snprintf(name, sizeof name, fmt, i);
    return spr("foes", name);
}
/* art.js glow() through its exported sprite (radius 32 at scale 1) */
static void glow(double x, double y, double r, CjColor c, double a, int add) {
    spr_draw_ex(spr("objects", "glow"), x, y, 0, r / 32, r / 32, col_alpha(c, a), add ? CJ_BLEND_ADD : 0);
}

/* ---------- level 2 ---------- */

void foes_draw_signs(const CjScene *s) {
    int i;
    for (i = 0; i < s->w->nsigns; i++) {
        char name[40];
        snprintf(name, sizeof name, "%s_sign%d", s->id, i);
        spr_draw_ex(spr("foes", name), s->w->signs[i].x + 52, s->w->signs[i].y + 72, sin(s->t * 47) * 0.05 * dx_sign_shake(s->dx), 1, 1, 0xffffffff, 0);
    }
}

static void draw_bunker(const CjScene *s) {
    const CjWorld *w = s->w;
    double k = smooth(0, 0.5, w->alarm_t), top = w->bunker_y + 32 - 40 * k;
    spr_draw_ex(foe("bunker%d", (int)floor(k * BUNKER_FRAMES + 0.5)), w->bunker_x + 13, w->bunker_y + 32, sin(s->t * 47) * 0.03 * dx_sign_shake(s->dx), 1, 1, 0xffffffff, 0);
    if (sin(s->t * 14) > 0 && k > 0.2) { /* its warning light blinks */
        double lx = w->bunker_x + 23, ly = top - 8;
        draw_ellipse(lx, ly, 1.9, 1.9, 0xff4a3aff, 0);
        glow(lx, ly, 8, 0xff3c28ff, 0.8, 1);
    }
}

static void draw_lever(const CjLever *l, double t) {
    double cx = l->x + 16, by = l->y + 32;
    double blink = l->on ? (sin(t * 26) > 0 ? 0.95 : 0.15) : 0.35 + 0.2 * sin(t * 5);
    spr_draw_ex(spr("foes", "lever_arm"), cx, by - 8, l->on ? 0.62 : -0.62, 1, 1, 0xffffffff, 0);
    spr_draw(spr("foes", "lever_base"), cx, by, 0xffffffff);
    draw_ellipse(cx, by - 5, 2, 2, l->on && blink > 0.5 ? 0xffd0d0ff : 0x8a1d1dff, 0);
    glow(cx, by - 5, l->on ? 22 : 12, 0xff3228ff, blink, 1);
}

/* ---------- level 10 ---------- */

/* the boss's frame: scaled about (cx, cy) in the finale */
typedef struct { double sx, sy, cx, cy; CjColor tint; } BossXf;
static double bxf_x(const BossXf *T, double x) { return T->cx + (x - T->cx) * T->sx; }
static double bxf_y(const BossXf *T, double y) { return T->cy + (y - T->cy) * T->sy; }

/* the fork arm: a capsule from the shoulder to the fist with an icing band (cookieShape, icingZig) */
static void boss_arm(const BossXf *T, double x0, double y0, double x1, double y1) {
    double dx = x1 - x0, dy = y1 - y0, al = hypot(dx, dy), ux = al > 0 ? dx / al : 1, uy = al > 0 ? dy / al : 0;
    double pts[2 * 35], zig[10];
    int n = 0, i;
    /* in the arm's frame the capsule runs from x = -10 to al, 20 px thick: circle centres at 0 and al - 10 */
    for (i = 0; i <= 16; i++) {
        double a = -CJ_PI / 2 + CJ_PI * i / 16, lx = al - 10 + cos(a) * 10, ly = sin(a) * 10;
        pts[n++] = bxf_x(T, x0 + lx * ux - ly * uy); pts[n++] = bxf_y(T, y0 + lx * uy + ly * ux);
    }
    for (i = 0; i <= 16; i++) {
        double a = CJ_PI / 2 + CJ_PI * i / 16, lx = cos(a) * 10, ly = sin(a) * 10;
        pts[n++] = bxf_x(T, x0 + lx * ux - ly * uy); pts[n++] = bxf_y(T, y0 + lx * uy + ly * ux);
    }
    draw_poly(pts, n / 2, col_alpha(0xb8692eff, (T->tint & 255) / 255.0), 0);
    pts[n] = pts[0]; pts[n + 1] = pts[1]; /* closed outline */
    draw_polyline(pts, n / 2 + 1, 3 * T->sx, col_alpha(0x3a1a09ff, (T->tint & 255) / 255.0), 0);
    for (i = 0; i <= 4; i++) { /* the icing band across the arm, 3 px from the shoulder */
        double lx = 3 - (i % 2 ? 2.4 : -2.4), ly = -6 + 3 * i;
        zig[i * 2] = bxf_x(T, x0 + lx * ux - ly * uy); zig[i * 2 + 1] = bxf_y(T, y0 + lx * uy + ly * ux);
    }
    draw_polyline(zig, 5, 2.2 * T->sx, col_alpha(0xfff7ecff, (T->tint & 255) / 255.0), 0);
}

static void boss_part(const BossXf *T, CjSprite *sp, double x, double y, double ang) {
    spr_draw_ex(sp, bxf_x(T, x), bxf_y(T, y), ang, T->sx, T->sy, T->tint, 0);
}

void draw_boss_ex(double bx, double by, double t, double walk, const CjBossPose *P, double sx, double sy, double cx, double cy, double alpha) {
    double sw = sin(walk), l1 = fmax(0, sw) * 6, l2 = fmax(0, -sw) * 6, bob = -fabs(sw) * 2.4 + P->lift, roar = P->roar;
    double ang = roar > 0 ? -0.07 * roar : 0, hx = bx + 96, hy = by + 70 + bob, ca = cos(ang), sa = sin(ang);
    double pulse = fmax(roar, 0.65 + 0.35 * sin(t * 4)), fb = -fabs(sw) * 2.4 + sin(walk * 2) * 1.2;
    int head = roar > 0.04 ? (int)fmax(1, floor(roar * ROARS + 0.5)) : 0, i;
    BossXf T;
    T.sx = sx; T.sy = sy; T.cx = cx; T.cy = cy; T.tint = col_alpha(0xffffffff, alpha);
    draw_ellipse(bxf_x(&T, bx + 102), bxf_y(&T, by + 192), 62 * sx, 6.5 * sy, col_alpha(0x0000004c, alpha), 0);
    boss_part(&T, spr("foes", "boss_leg_back"), bx, by - l2, 0);
    boss_part(&T, spr("foes", "boss_body"), bx, by + bob, 0);
    boss_part(&T, spr("foes", "boss_leg_front"), bx, by - l1, 0);
    boss_part(&T, foe("boss_head%d", head), hx, hy, ang);
    for (i = 0; i < 2; i++) { /* the candy eyes' red glow */
        double ex = (i ? 98.5 : 63.5) - 96, ey = 48 - 70;
        glow(bxf_x(&T, hx + ex * ca - ey * sa), bxf_y(&T, hy + ex * sa + ey * ca), 9 * sx, 0xff281eff, 0.8 * pulse * alpha, 1);
    }
    if (P->full > 0) { /* his cheeks stuffed, bulging in and out as he chews; the mouth again over them */
        double fu = P->full, ch = P->chew * 1.6;
        char name[24];
        for (i = 0; i < 2; i++) { /* points of the head's frame: (px - 96, py - 70) about (hx, hy), turned by ang */
            double d = i ? 1 : -1, cx = i ? 110 : 56, P_[8], ex, ey, rx = (10 + ch) * fu * sx, ry = (11 - ch * 0.5) * fu * sy;
            double pts[8] = {cx + d * 2 * fu, 70 - ch * d * 0.6, cx - 3 * d, 64, cx, 68, cx + d * 2 * fu, 66};
            int j;
            CjRadial g = {0};
            for (j = 0; j < 4; j++) {
                ex = pts[j * 2] - 96; ey = pts[j * 2 + 1] - 70;
                P_[j * 2] = bxf_x(&T, hx + ex * ca - ey * sa); P_[j * 2 + 1] = bxf_y(&T, hy + ex * sa + ey * ca);
            }
            g.x0 = P_[2]; g.y0 = P_[3]; g.r0 = 2 * sx; g.x1 = P_[4]; g.y1 = P_[5]; g.r1 = 16 * sx;
            g.n = 2; g.stop[1] = 1; g.col[0] = col_alpha(0xf0b070ff, alpha); g.col[1] = col_alpha(0xb86a2cff, alpha);
            draw_ellipse_shaded(P_[0], P_[1], rx, ry, radial_at, &g, 0);
            draw_ellipse_line(P_[0], P_[1], rx, ry, 2.4 * sx, col_alpha(0x3a1a09ff, alpha));
            draw_ellipse(P_[6], P_[7], 6 * fu * sx, 3.6 * fu * sy, col_alpha(0xff505066, alpha), 0);
        }
        snprintf(name, sizeof name, "boss_mouth%d", head);
        boss_part(&T, spr("death", name), hx, hy, ang);
    }
    boss_arm(&T, bx + 76, by + 104 + P->lift + fb, bx + P->fx, by + P->fy + fb);
    boss_part(&T, spr("foes", "boss_fork"), bx + P->fx, by + P->fy + fb, P->a);
}

void draw_boss(double bx, double by, double t, double walk, const CjBossPose *P) {
    draw_boss_ex(bx, by, t, walk, P, 1, 1, 0, 0, 1);
}

/* ---------- ghosts, fireballs, bats ---------- */

/* (x, y): its box's corner; swell scales it about its middle (the gulp); mouth 0..1 opens it wide to suck a soul
   in, with a swirl down the throat (or the suit's intake) */
void foes_draw_ghost(double x, double y, int dir, double t, double seed, double suit, double swell, double mouth) {
    int f = frame_of(t, 6, seed, GHOST_FRAMES);
    const char *side = dir > 0 ? "r" : "l";
    char name[24];
    double cx = x + 16, cy = y + 17, sw = swell > 0 ? swell : 1, m = mouth;
    if (suit < 1) {
        snprintf(name, sizeof name, "ghost_%s%d", side, f);
        spr_draw_ex(spr("foes", name), cx, cy, 0, sw, sw, 0xffffffff, 0);
    }
    if (suit > 0) { /* suiting up: the hazmat suit pops on with a little overshoot */
        double k = suit, sc = suit >= 1 ? 1 : 0.3 + 0.7 * (1 + 2.6 * pow(k - 1, 3) + 1.6 * pow(k - 1, 2));
        snprintf(name, sizeof name, "hazmat_%s%d", side, f);
        spr_draw_ex(spr("foes", name), cx, cy, 0, sc * sw, sc * sw, col_alpha(0xffffffff, suit >= 1 ? 1 : fmin(1, k * 2.5)), 0);
    }
    if (suit >= 1 && m > 0.02) { /* the gas mask's intake opens */
        double mx = cx + dir * 1.3 * 0.6 * sw, my = cy + 1.6 * sw, pts[17 * 2];
        int i;
        draw_ellipse(mx, my, (1.1 + 1.6 * m) * sw, (1 + 1.5 * m) * sw, 0x0d0b16ff, 0);
        for (i = 0; i <= 16; i++) { double a = i * 0.7 + t * 14, r = (i / 16.0) * 1.6 * m * sw; pts[i * 2] = mx + cos(a) * r; pts[i * 2 + 1] = my + sin(a) * r; }
        draw_polyline(pts, 17, 0.8 * sw, col_alpha(0x96c8ffff, 0.7 * m), 0);
    } else if (suit < 1 && m > 0) { /* its mouth stretched wide */
        double ex = dir * 1.7, mx = cx + (ex + dir * m) * sw, my = cy + (4.2 + m) * sw, pts[19 * 2];
        int i;
        draw_ellipse(mx, my, (2.1 + 3.6 * m) * sw, (2.5 + 5 * m + sin(t * 4 + seed) * 0.7 * (1 - m)) * sw, 0x1b1531ff, 0);
        if (m > 0.2) { /* a swirling vortex down the throat */
            for (i = 0; i <= 18; i++) { double a = i * 0.7 + t * 14, r = (i / 18.0) * 3.6 * m * sw; pts[i * 2] = mx + cos(a) * r; pts[i * 2 + 1] = my + sin(a) * r * 1.3; }
            draw_polyline(pts, 19, 0.9 * sw, col_alpha(0x96c8ffff, 0.7 * m), 0);
        }
    }
}

static void draw_bat(const CjBat *b, double x, double y, double t) {
    double sx = b->dir < 0 ? -1 : 1;
    int i;
    if (b->state == CJ_BAT_ROOST) { /* asleep, swaying, with a z now and then */
        spr_draw_ex(spr("foes", "bat_asleep"), x, y - 8, sin(t * 1.6) * 0.07, 1, 1, 0xffffffff, 0);
        for (i = 0; i < 2; i++) {
            double k = fmod(t * 0.55 + i * 0.5, 1), zx = x + 7 + k * 7, zy = y + 4 - k * 16, sz = 1.6 + k * 1.6;
            double z[8] = {zx - sz, zy - sz, zx + sz, zy - sz, zx - sz, zy + sz, zx + sz, zy + sz};
            draw_polyline(z, 4, 0.9, col_alpha(0xe9dcffff, sin(k * CJ_PI) * 0.85), 0);
        }
    } else if (b->state == CJ_BAT_WARN) {
        double u = fmod(t * 26, 9);
        spr_draw_ex(foe("bat_warn%d", (int)(u / 9 * WARN_FRAMES) % WARN_FRAMES), x + sin(t * 70) * 0.9, y, 0, sx, 1, 0xffffffff, 0);
    } else if (b->state == CJ_BAT_DIVE) spr_draw_ex(spr("foes", "bat_dive"), x, y, 0, sx, 1, 0xffffffff, 0);
    else spr_draw_ex(foe("bat_fly%d", frame_of(t, 19, 0, BAT_FRAMES)), x, y, 0, sx, 1, 0xffffffff, 0);
}

double foes_ghost_suit(const CjWorld *w) { return w->alarm ? smooth(0.7, 1.0, w->alarm_t) : 0; }

void foes_draw_mid(const CjScene *s) {
    const CjWorld *w = s->w;
    double t = s->t, a = s->a, suit = foes_ghost_suit(w);
    int i;
    if (w->has_valve) finale_draw_back(s->fin, w, s->id, t);
    if (w->has_bunker && w->alarm) draw_bunker(s);
    for (i = 0; i < w->nlevers; i++) draw_lever(&w->levers[i], t);
    if (w->has_princess) finale_draw_princess(s->fin, w, t);
    if (s->fin->active) finale_draw_boss(s->fin, t);
    else if (w->has_boss) {
        CjBossPose P = boss_pose(&w->boss);
        double bx = lerp(w->boss.px, w->boss.x, a), by = w->boss.y, walk = w->boss.dist / 44 * CJ_PI;
        if (s->dx) dx_boss(s->dx, &P, &bx, &by, &walk); /* skewering and eating the explorer */
        draw_boss(bx, by, t, walk, &P);
    }
    for (i = 0; i < w->nghosts; i++) {
        const CjGhost *g = &w->ghosts[i];
        if (s->fx_ghost != i + 1) foes_draw_ghost(lerp(g->px, g->x, a), lerp(g->py, g->y, a), g->dir, t, i * 2.1, suit, 1, 0);
    }
    desert_foes(w, a, t);
    for (i = 0; i < w->nbullets; i++) {
        const CjBullet *b = &w->bullets[i];
        double x = lerp(b->px, b->x, a), y = lerp(b->py, b->y, a);
        spr_draw_ex(foe("fireball%d", frame_of(t, 31, 0, FIREBALL_FRAMES)), x, y, 0, b->vx > 0 ? -1 : 1, 1, 0xffffffff, CJ_BLEND_ADD);
        draw_ellipse(x, y, 3.4 + sin(t * 40) * 0.4, 3.4, 0xfffbe6ff, 0);
    }
}

void foes_draw_front(const CjScene *s) {
    int i;
    desert_sky(s->w, s->a, s->t); /* 2-2: eagles over the explorer */
    for (i = 0; i < s->w->nbats; i++) {
        const CjBat *b = &s->w->bats[i];
        if (s->fx_bat != i + 1) draw_bat(b, lerp(b->px, b->x, s->a), lerp(b->py, b->y, s->a), s->t);
    }
}
