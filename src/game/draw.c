#include "draw.h"

#include <math.h>
#include <stdint.h>

CjColor col_alpha(CjColor c, double a) {
    int al = (int)((c & 255) * (a < 0 ? 0 : a > 1 ? 1 : a) + 0.5);
    return (c & 0xffffff00u) | (CjColor)al;
}

CjColor col_mix(CjColor a, CjColor b, double t) {
    CjColor out = 0;
    int i;
    for (i = 0; i < 4; i++) {
        int sh = 24 - 8 * i, ca = (a >> sh) & 255, cb = (b >> sh) & 255;
        out |= (CjColor)(int)(ca + (cb - ca) * t + 0.5) << sh;
    }
    return out;
}

void draw_rect(double x, double y, double w, double h, CjColor c) {
    CjRect r;
    r.x = (float)x; r.y = (float)y; r.w = (float)w; r.h = (float)h;
    plat_fill_rect(&r, c);
}

static CjVertex vtx(double x, double y, CjColor c) {
    CjVertex v;
    v.x = (float)x; v.y = (float)y; v.color = c; v.u = v.v = 0;
    return v;
}

void draw_vgrad(double x, double y, double w, double h, CjColor top, CjColor bottom, int flags) {
    CjVertex v[4];
    static const int idx[6] = {0, 1, 2, 2, 1, 3};
    v[0] = vtx(x, y, top); v[1] = vtx(x + w, y, top); v[2] = vtx(x, y + h, bottom); v[3] = vtx(x + w, y + h, bottom);
    plat_draw_triangles(-1, v, 4, idx, 6, flags);
}

#define SEG 28

void draw_ellipse(double x, double y, double rx, double ry, CjColor c, int flags) {
    CjVertex v[SEG + 1];
    int idx[SEG * 3], i;
    v[0] = vtx(x, y, c);
    for (i = 0; i < SEG; i++) {
        double a = CJ_TAU * i / SEG;
        v[i + 1] = vtx(x + cos(a) * rx, y + sin(a) * ry, c);
        idx[i * 3] = 0; idx[i * 3 + 1] = i + 1; idx[i * 3 + 2] = (i + 1) % SEG + 1;
    }
    plat_draw_triangles(-1, v, SEG + 1, idx, SEG * 3, flags);
}

void draw_ellipse_shaded(double x, double y, double rx, double ry, CjShade col, const void *u, int flags) {
    enum { RINGS = 5, SEGS = 28 };
    CjVertex v[1 + RINGS * SEGS];
    int idx[SEGS * 3 + (RINGS - 1) * SEGS * 6], i, r, m = 0;
    v[0] = vtx(x, y, col(x, y, u));
    for (r = 0; r < RINGS; r++)
        for (i = 0; i < SEGS; i++) {
            double a = CJ_TAU * i / SEGS, k = (r + 1.0) / RINGS, px = x + cos(a) * rx * k, py = y + sin(a) * ry * k;
            v[1 + r * SEGS + i] = vtx(px, py, col(px, py, u));
        }
    for (i = 0; i < SEGS; i++) { idx[m++] = 0; idx[m++] = 1 + i; idx[m++] = 1 + (i + 1) % SEGS; }
    for (r = 0; r + 1 < RINGS; r++)
        for (i = 0; i < SEGS; i++) {
            int a = 1 + r * SEGS + i, b = 1 + r * SEGS + (i + 1) % SEGS;
            idx[m++] = a; idx[m++] = b; idx[m++] = a + SEGS;
            idx[m++] = b; idx[m++] = b + SEGS; idx[m++] = a + SEGS;
        }
    plat_draw_triangles(-1, v, 1 + RINGS * SEGS, idx, m, flags);
}

CjColor grad_at(const double *stop, const CjColor *col, int n, double k) {
    int i;
    if (k <= stop[0]) return col[0];
    for (i = 1; i < n; i++)
        if (k <= stop[i]) return col_mix(col[i - 1], col[i], (k - stop[i - 1]) / (stop[i] - stop[i - 1]));
    return col[n - 1];
}

/* the largest w with |p - c(w)| = r(w), r(w) >= 0, as canvas createRadialGradient */
CjColor radial_at(double x, double y, const void *radial) {
    const CjRadial *g = (const CjRadial *)radial;
    double cdx = g->x1 - g->x0, cdy = g->y1 - g->y0, dr = g->r1 - g->r0, pdx = x - g->x0, pdy = y - g->y0;
    double a = cdx * cdx + cdy * cdy - dr * dr, b = pdx * cdx + pdy * cdy + g->r0 * dr, c = pdx * pdx + pdy * pdy - g->r0 * g->r0, w;
    if (fabs(a) < 1e-9) w = b != 0 ? c / (2 * b) : 0;
    else {
        double disc = b * b - a * c, s = sqrt(fmax(0, disc)), w1 = (b + s) / a, w2 = (b - s) / a;
        w = fmax(w1, w2);
        if (g->r0 + w * dr < 0) w = fmin(w1, w2);
    }
    return grad_at(g->stop, g->col, g->n, fmax(0, fmin(1, w)));
}

void draw_ellipse_line(double x, double y, double rx, double ry, double width, CjColor c) {
    CjVertex v[SEG * 2];
    int idx[SEG * 6], i;
    for (i = 0; i < SEG; i++) {
        double a = CJ_TAU * i / SEG, ca = cos(a), sa = sin(a);
        v[i * 2] = vtx(x + ca * (rx - width / 2), y + sa * (ry - width / 2), c);
        v[i * 2 + 1] = vtx(x + ca * (rx + width / 2), y + sa * (ry + width / 2), c);
    }
    for (i = 0; i < SEG; i++) {
        int a = i * 2, b = ((i + 1) % SEG) * 2;
        idx[i * 6] = a; idx[i * 6 + 1] = a + 1; idx[i * 6 + 2] = b;
        idx[i * 6 + 3] = b; idx[i * 6 + 4] = a + 1; idx[i * 6 + 5] = b + 1;
    }
    plat_draw_triangles(-1, v, SEG * 2, idx, SEG * 6, 0);
}

void draw_ring_grad(double x, double y, double r0, double r1, CjColor c0, CjColor c1) {
    CjVertex v[SEG * 2];
    int idx[SEG * 6], i;
    for (i = 0; i < SEG; i++) {
        double a = CJ_TAU * i / SEG, ca = cos(a), sa = sin(a);
        v[i * 2] = vtx(x + ca * r0, y + sa * r0, c0);
        v[i * 2 + 1] = vtx(x + ca * r1, y + sa * r1, c1);
    }
    for (i = 0; i < SEG; i++) {
        int a = i * 2, b = ((i + 1) % SEG) * 2;
        idx[i * 6] = a; idx[i * 6 + 1] = a + 1; idx[i * 6 + 2] = b;
        idx[i * 6 + 3] = b; idx[i * 6 + 4] = a + 1; idx[i * 6 + 5] = b + 1;
    }
    plat_draw_triangles(-1, v, SEG * 2, idx, SEG * 6, 0);
}

void draw_glow(double x, double y, double r, CjColor c, int flags) {
    /* a radial gradient from c at the centre to transparent at r, in two rings for a softer falloff */
    CjVertex v[1 + SEG * 2];
    int idx[SEG * 9], i, n = 0;
    CjColor mid = col_alpha(c, 0.5), edge = c & 0xffffff00u;
    v[0] = vtx(x, y, c);
    for (i = 0; i < SEG; i++) {
        double a = CJ_TAU * i / SEG;
        v[1 + i] = vtx(x + cos(a) * r * 0.5, y + sin(a) * r * 0.5, mid);
        v[1 + SEG + i] = vtx(x + cos(a) * r, y + sin(a) * r, edge);
    }
    for (i = 0; i < SEG; i++) {
        int j = (i + 1) % SEG;
        idx[n++] = 0; idx[n++] = 1 + i; idx[n++] = 1 + j;
        idx[n++] = 1 + i; idx[n++] = 1 + SEG + i; idx[n++] = 1 + j;
        idx[n++] = 1 + j; idx[n++] = 1 + SEG + i; idx[n++] = 1 + SEG + j;
    }
    plat_draw_triangles(-1, v, 1 + SEG * 2, idx, n, flags);
}

void draw_poly(const double *pts, int n, CjColor c, int flags) {
    CjVertex v[256];
    int idx[256 * 3], i, k = 0;
    if (n < 3) return;
    if (n > 256) n = 256;
    for (i = 0; i < n; i++) v[i] = vtx(pts[i * 2], pts[i * 2 + 1], c);
    for (i = 1; i + 1 < n; i++) { idx[k++] = 0; idx[k++] = i; idx[k++] = i + 1; }
    plat_draw_triangles(-1, v, n, idx, k, flags);
}

int quad_points(double *out, int max, double x0, double y0, double cx, double cy, double x1, double y1, int steps) {
    int i, n = 0;
    for (i = 1; i <= steps && n < max; i++) {
        double t = (double)i / steps, u = 1 - t;
        out[n * 2] = u * u * x0 + 2 * u * t * cx + t * t * x1;
        out[n * 2 + 1] = u * u * y0 + 2 * u * t * cy + t * t * y1;
        n++;
    }
    return n;
}

void draw_polyline(const double *pts, int n, double width, CjColor c, int flags) {
    CjVertex v[512];
    int idx[512 * 3], i, k = 0;
    if (n < 2) return;
    if (n > 256) n = 256;
    for (i = 0; i < n; i++) {
        int a = i > 0 ? i - 1 : i, b = i + 1 < n ? i + 1 : i;
        double dx = pts[b * 2] - pts[a * 2], dy = pts[b * 2 + 1] - pts[a * 2 + 1], l = sqrt(dx * dx + dy * dy);
        double nx = l > 0 ? -dy / l * width / 2 : 0, ny = l > 0 ? dx / l * width / 2 : 0;
        v[i * 2] = vtx(pts[i * 2] + nx, pts[i * 2 + 1] + ny, c);
        v[i * 2 + 1] = vtx(pts[i * 2] - nx, pts[i * 2 + 1] - ny, c);
    }
    for (i = 0; i + 1 < n; i++) {
        idx[k++] = i * 2; idx[k++] = i * 2 + 1; idx[k++] = i * 2 + 2;
        idx[k++] = i * 2 + 2; idx[k++] = i * 2 + 1; idx[k++] = i * 2 + 3;
    }
    plat_draw_triangles(-1, v, n * 2, idx, k, flags);
}

static uint32_t rnd_state = 0x9e3779b9u;
void cj_srand(unsigned seed) { rnd_state = seed ? seed : 0x9e3779b9u; }
double cj_rand(void) {
    rnd_state ^= rnd_state << 13;
    rnd_state ^= rnd_state >> 17;
    rnd_state ^= rnd_state << 5;
    return (rnd_state >> 8) / 16777216.0;
}

double hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (double)(h ^ (h >> 16)) / 4294967296.0;
}

void rng_seed(CjRng *r, unsigned seed) { r->s = seed % 2147483647u; if (!r->s) r->s = 1; }
double rng_next(CjRng *r) {
    r->s = (unsigned)((uint64_t)r->s * 16807u % 2147483647u);
    return r->s / 2147483647.0;
}
