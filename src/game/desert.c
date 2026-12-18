/* World 2's desert (desert.js): the far scenery with its parallax, the sand floor, the sandstone plates, and the
 * desert's foes (cacti, walking skeletons, drums of death). The shapes with fixed looks are sprites (group desert). */
#include "desert.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "draw.h"
#include "sprite.h"

#define SAND_TOP 448
#define SKEL_F 12

static double lerp(double a, double b, double k) { return a + (b - a) * k; }

static const double PYR[6][3] = {{372, 150, 0.36}, {520, 196, 0.36}, {930, 120, 0.36}, {1180, 170, 0.36}, {1560, 150, 0.36}, {1720, 110, 0.36}};
static const double OBL[3][3] = {{150, 196, 0.36}, {800, 150, 0.36}, {1420, 180, 0.36}};
static const double PALM[6][2] = {{248, 0.62}, {690, 0.62}, {1010, 0.62}, {1500, 0.62}, {1880, 0.62}, {2260, 0.62}};

static double dune_line(double base, double amp, double k, double ph, double x) {
    return base - amp * (0.55 * sin(x * k + ph) + 0.3 * sin(x * k * 2.3 + ph * 1.7) + 0.15 * sin(x * k * 5.1 + ph));
}
static void dunes(double base, double amp, double k, double ph, double off, CjColor fill, CjColor lip) {
    CjVertex v[2 * 83];
    int idx[6 * 82], n = 0, m = 0, i;
    double line[2 * 83];
    for (i = 0; i < 82; i++) {
        double x = -4 + i * 8, y = dune_line(base, amp, k, ph, x + off);
        v[n].x = (float)x; v[n].y = (float)y; v[n].color = fill; v[n].u = v[n].v = 0; n++;
        v[n].x = (float)x; v[n].y = 490; v[n].color = fill; v[n].u = v[n].v = 0; n++;
        line[i * 2] = x; line[i * 2 + 1] = y;
        if (i) { int a = n - 4; idx[m++] = a; idx[m++] = a + 2; idx[m++] = a + 1; idx[m++] = a + 2; idx[m++] = a + 3; idx[m++] = a + 1; }
    }
    plat_draw_triangles(-1, v, n, idx, m, 0);
    if (lip) draw_polyline(line, 82, 1.6, lip, 0);
}

void desert_scenery(double t, double cx) {
    int i;
    char name[24];
    dunes(396, 10, 0.006, 1.3, cx * 0.12, 0xf0cf98ff, 0); /* far dunes */
    for (i = 0; i < 3; i++) {
        double sx = OBL[i][0] - cx * OBL[i][2];
        if (sx > -40 && sx < 680) { snprintf(name, sizeof name, "obelisk_%d", (int)OBL[i][1]); spr_draw(spr("desert", name), sx, 404, 0xffffffff); }
    }
    for (i = 0; i < 6; i++) {
        double sx = PYR[i][0] - cx * PYR[i][2], h = PYR[i][1];
        if (sx > -h && sx < 640 + h) { snprintf(name, sizeof name, "pyramid_%d", (int)h); spr_draw(spr("desert", name), sx, 408, 0xffffffff); }
    }
    dunes(414, 8, 0.009, 0.4, cx * 0.4, 0xebc282ff, 0xfff0c899);
    for (i = 0; i < 6; i++) {
        double sx = PALM[i][0] - cx * PALM[i][1];
        if (sx > -40 && sx < 680) spr_draw(spr("desert", "palm"), sx, dune_line(414, 8, 0.009, 0.4, sx + cx * 0.4) + 3, 0xffffffff);
    }
    dunes(434, 6, 0.014, 2.2, cx * 0.7, 0xe4b571ff, 0xffecbeb3);
    for (i = 0; i < 5; i++) { /* shimmering heat over the sand */
        double y = 420 + i * 5, a = sin(t * 1.7 + i) * 6;
        draw_rect(-4, y + a * 0.15, 648, 1.2, 0xfff5d72e);
    }
}

static double crest(double x) { return SAND_TOP - 0.6 + sin(x * 0.045) * 0.9 + sin(x * 0.13) * 0.5; }

/* the sand floor, in world coordinates: x0..x1 is what the screen shows */
static void sand_floor(double x0, double x1) {
    double a = floor(x0 / 8) * 8 - 8, b = x1 + 16, line[2 * 120], x;
    int i, n = 0, nn;
    draw_vgrad(x0 - 2, SAND_TOP + 2, x1 - x0 + 4, (480 - SAND_TOP) * 0.35, 0xf3cf86ff, 0xe2ae62ff, 0);
    draw_vgrad(x0 - 2, SAND_TOP + 2 + (480 - SAND_TOP) * 0.35, x1 - x0 + 4, (480 - SAND_TOP) * 0.65, 0xe2ae62ff, 0xc88f4aff, 0);
    for (x = a; x <= b && n < 120; x += 8) { line[n * 2] = x; line[n * 2 + 1] = crest(x); n++; }
    { /* a soft wavy crest along the top */
        CjVertex v[240];
        int idx[6 * 119], m = 0;
        for (i = 0; i < n; i++) {
            v[i * 2].x = (float)line[i * 2]; v[i * 2].y = (float)line[i * 2 + 1]; v[i * 2].color = 0xf3cf86ff; v[i * 2].u = v[i * 2].v = 0;
            v[i * 2 + 1] = v[i * 2]; v[i * 2 + 1].y = SAND_TOP + 6;
            if (i) { int k = i * 2 - 2; idx[m++] = k; idx[m++] = k + 2; idx[m++] = k + 1; idx[m++] = k + 2; idx[m++] = k + 3; idx[m++] = k + 1; }
        }
        plat_draw_triangles(-1, v, n * 2, idx, m, 0);
    }
    draw_polyline(line, n, 1.4, 0xfff0c4ff, 0);
    /* ripples and pebbles, the same wherever the camera is (hashed on the world x) */
    for (i = (int)floor(x0 / 22) - 1, nn = (int)ceil(x1 / 22) + 1; i <= nn; i++) {
        double h1 = hash2(i, 5), h2 = hash2(i, 11), rx = i * 22 + h1 * 12, ry = SAND_TOP + 7 + h2 * 20, p[2 * 8];
        int k;
        p[0] = rx - 7; p[1] = ry;
        k = 1 + quad_points(p + 2, 7, rx - 7, ry, rx, ry - 2.6, rx + 7, ry, 6);
        draw_polyline(p, k, 1, 0x96602c59, 0);
        p[0] = rx - 6; p[1] = ry - 1.2;
        k = 1 + quad_points(p + 2, 7, rx - 6, ry - 1.2, rx, ry - 3.6, rx + 6, ry - 1.2, 6);
        draw_polyline(p, k, 1, 0xfff0c873, 0);
        if (h2 > 0.72) draw_ellipse(rx + 9, SAND_TOP + 4 + h1 * 6, 1.8, 1.2, h1 > 0.5 ? 0xb98552ff : 0xd8b07aff, 0);
    }
}

/* the sandstone plates: blocks of 'E' tiles, numbered as findPlates finds them (their sprites <id>_plate<i>) */
static void plates(const CjWorld *w, const char *id, double cx) {
    static unsigned char seen[CJ_ROWS * CJ_MAX_COLS];
    static int stack[CJ_ROWS * CJ_MAX_COLS];
    int i, n = w->cols * CJ_ROWS, count = 0;
    memset(seen, 0, (size_t)n);
    for (i = 0; i < n; i++) {
        int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, sp = 0;
        char name[32];
        if (w->grid[i] != 'E' || seen[i]) continue;
        stack[sp++] = i; seen[i] = 1;
        while (sp) {
            int k = stack[--sp], tx = k % w->cols, ty = k / w->cols, d;
            static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
            if (tx < x0) x0 = tx;
            if (tx > x1) x1 = tx;
            if (ty < y0) y0 = ty;
            for (d = 0; d < 4; d++) {
                int nx = tx + DX[d], ny = ty + DY[d], m = ny * w->cols + nx;
                if (nx >= 0 && nx < w->cols && ny >= 0 && ny < CJ_ROWS && !seen[m] && w->grid[m] == 'E') { seen[m] = 1; stack[sp++] = m; }
            }
        }
        if ((x1 + 1) * 16 > cx - 12 && x0 * 16 < cx + 652) {
            snprintf(name, sizeof name, "%s_plate%d", id, count);
            spr_draw(spr("desert", name), x0 * 16, y0 * 16, 0xffffffff);
        }
        count++;
    }
}

static double wave(double x, double t) { return SAND_TOP + 3 + sin(x * 0.07 + t * 2.4) * 1.3 + sin(x * 0.023 - t * 1.3) * 0.8; }

/* the river: a wavy surface over a deep green-blue, glints drifting */
static void water(double x0, double x1, double t) {
    CjVertex v[2 * 130];
    int idx[6 * 129], n = 0, m = 0, i, nn;
    double line[2 * 130], x;
    for (x = x0; n < 130; x += 6) {
        double xx = fmin(x, x1), y = wave(xx, t);
        CjVertex *a = &v[n * 2], *b = a + 1;
        a->x = b->x = (float)xx; a->y = (float)y; b->y = 481; a->u = a->v = b->u = b->v = 0;
        a->color = col_mix(0x59c6c9ff, 0x2f8fa8ff, (y - SAND_TOP) / ((481 - SAND_TOP) * 0.4)); b->color = 0x1d5f7aff;
        line[n * 2] = xx; line[n * 2 + 1] = y;
        if (n) { int k = n * 2 - 2; idx[m++] = k; idx[m++] = k + 2; idx[m++] = k + 1; idx[m++] = k + 2; idx[m++] = k + 3; idx[m++] = k + 1; }
        n++;
        if (xx >= x1) break;
    }
    plat_draw_triangles(-1, v, n * 2, idx, m, 0);
    draw_polyline(line, n, 1.3, 0xe6fffad9, 0);
    for (i = (int)floor(x0 / 26), nn = (int)ceil(x1 / 26); i <= nn; i++) { /* glints drifting */
        double h1 = hash2(i, 3), h2 = hash2(i, 9), xx = i * 26 + fmod(h1 * 26 + t * (6 + h2 * 8), 26), yy = SAND_TOP + 3 + 6 + h2 * 22, p[4];
        if (xx < x0 + 3 || xx > x1 - 3) continue;
        p[0] = xx - 4; p[1] = yy; p[2] = xx + 4; p[3] = yy;
        draw_polyline(p, 2, 1, col_alpha(0xdcfaffff, 0.25 + 0.3 * fmax(0, sin(t * 2 + i))), 0);
    }
}
/* the sand's edge where it meets the water */
static void bank(double x, int side) {
    double p[2 * 12];
    int n = 1;
    p[0] = x; p[1] = SAND_TOP - 1;
    n += quad_points(p + 2, 10, x, SAND_TOP - 1, x + side * 7, SAND_TOP + 4, x + side * 4, 481, 9);
    p[n * 2] = x; p[n * 2 + 1] = 481; n++;
    draw_poly(p, n, 0xe2ae62ff, 0);
    p[0] = x; p[1] = SAND_TOP;
    n = 1 + quad_points(p + 2, 10, x, SAND_TOP, x + side * 7, SAND_TOP + 4, x + side * 4, 481, 9);
    draw_polyline(p, n, 1, 0xa86f36ff, 0);
}

void desert_ground(const CjWorld *w, const char *id, double cx, double t) {
    double x0 = cx - 8, x1 = cx + 648;
    int i;
    char name[24];
    if (!w->has_water) sand_floor(x0, x1);
    else { /* stretches of sand and of river along the bottom row */
        int row = (CJ_ROWS - 2) * w->cols, a = (int)fmax(0, floor(x0 / 16)), b = (int)fmin(w->cols - 1, floor(x1 / 16)), s0 = a, tx;
        double edges[64][2];
        int ne = 0;
        for (tx = a + 1; tx <= b + 1; tx++) {
            int ws = w->grid[row + s0] == 'W';
            if (tx <= b && (w->grid[row + tx] == 'W') == ws) continue;
            if (ws) water(s0 * 16, tx * 16, t);
            else { CjRect r = {(float)(s0 * 16), -10, (float)((tx - s0) * 16), 500}; plat_clip(&r); sand_floor(s0 * 16, tx * 16); plat_clip(NULL); }
            if (tx <= b && ne < 64) { edges[ne][0] = tx * 16; edges[ne][1] = ws ? -1 : 1; ne++; }
            s0 = tx;
        }
        for (i = 0; i < ne; i++) bank(edges[i][0], (int)edges[i][1]);
    }
    plates(w, id, cx);
    for (i = 0; i < w->ndecos; i++) {
        const CjDeco *d = &w->decos[i];
        if (strcmp(d->kind, "scarab") == 0) /* 2-1's secret scarab, bobbing over its stone */
            spr_draw(spr("desert", "scarab"), d->x + 16, d->y + 32 + sin(t * 2.6) * 2, 0xffffffff);
        else if (d->x > cx - 90 && d->x < cx + 730) { /* 2-2: palms, papyrus, lotus, pebbles by the river */
            snprintf(name, sizeof name, "%s_deco%d", id, i);
            spr_draw(spr("desert", name), d->x, d->y, 0xffffffff);
        }
    }
}

void desert_foes(const CjWorld *w, double a, double t) {
    double cx = lerp(w->cam.px, w->cam.x, a);
    int i;
    char name[24];
    for (i = 0; i < w->ncacti; i++) {
        const CjCactus *c = &w->cacti[i];
        if (c->x <= cx - 70 || c->x >= cx + 710) continue;
        snprintf(name, sizeof name, "cactus_%d_%d", (int)c->h, c->arms);
        spr_draw(spr("desert", name), c->x, c->y, 0xffffffff);
    }
    for (i = 0; i < w->nskels; i++) {
        const CjSkel *s = &w->skels[i];
        double jaw = 0.3 + 0.3 * sin(t * 11 + s->ph), u = fmod(s->ph, CJ_TAU);
        if (s->x <= cx - 70 || s->x >= cx + 710) continue;
        if (u < 0) u += CJ_TAU;
        snprintf(name, sizeof name, "skel%d_%d", (int)(u / CJ_TAU * SKEL_F + 0.5) % SKEL_F, (int)floor(jaw / 0.3 + 0.5));
        spr_draw_ex(spr("desert", name), lerp(s->px, s->x, a), s->y + 0.5, 0, s->dir, 1, 0xffffffff, 0);
    }
    for (i = 0; i < w->ncrocs; i++) {
        const CjCroc *c = &w->crocs[i];
        double x = lerp(c->px, c->x, a), yawn = pow(fmax(0, sin(t * 0.8 + c->ph)), 10), u = fmod(t + c->ph, CJ_TAU);
        if (x <= cx - 70 || x >= cx + 710) continue;
        snprintf(name, sizeof name, "croc%d_%d", (int)(u / CJ_TAU * 16) % 16, (int)floor(yawn * 2 + 0.5));
        spr_draw_ex(spr("desert", name), x, c->y + sin(t * 2.2 + c->ph) * 0.8, 0, c->dir, 1, 0xffffffff, 0);
    }
    for (i = 0; i < w->nrollers; i++) {
        const CjRoller *r = &w->rollers[i];
        double x = lerp(r->px, r->x, a);
        if (r->x <= cx - 140 || r->x >= cx + 780) continue;
        draw_ellipse(x, SAND_TOP + 1, CJ_ROLLER_R + 6, 3, 0x46230a4c, 0);
        spr_draw_ex(spr("desert", "roller"), x, r->y, lerp(r->pang, r->ang, a), 1, 1, 0xffffffff, 0);
    }
}

void desert_sky(const CjWorld *w, double a, double t) {
    int i;
    char name[16];
    for (i = 0; i < w->neagles; i++) {
        const CjEagle *e = &w->eagles[i];
        double u = fmod(t * 10 + e->ph, CJ_TAU);
        snprintf(name, sizeof name, "eagle%d", (int)(u / CJ_TAU * 12) % 12);
        spr_draw_ex(spr("desert", name), lerp(e->px, e->x, a), lerp(e->py, e->y, a), 0, e->dir, 1, 0xffffffff, 0);
    }
}
