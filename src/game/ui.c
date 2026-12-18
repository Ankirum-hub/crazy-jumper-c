#include "ui.h"

#include <math.h>
#include <string.h>

#include "cj.h"
#include "draw.h"

#define ARC_STEPS 8
#define RR_POINTS (4 * (ARC_STEPS + 1))

/* the outline of a rounded rectangle, clockwise from the top-left corner's arc */
static int rr_points(double *pts, double x, double y, double w, double h, double r) {
    static const double CX[4] = {0, 1, 1, 0}, CY[4] = {0, 0, 1, 1};
    int c, i, n = 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 0) r = 0;
    for (c = 0; c < 4; c++) {
        double cx = x + (CX[c] ? w - r : r), cy = y + (CY[c] ? h - r : r), a0 = CJ_PI + c * CJ_PI / 2;
        for (i = 0; i <= ARC_STEPS; i++) {
            double a = a0 + i * (CJ_PI / 2) / ARC_STEPS;
            pts[n * 2] = cx + cos(a) * r;
            pts[n * 2 + 1] = cy + sin(a) * r;
            n++;
        }
    }
    return n;
}

static CjVertex vtx(double x, double y, CjColor c) {
    CjVertex v;
    v.x = (float)x; v.y = (float)y; v.color = c; v.u = v.v = 0;
    return v;
}

void ui_rrect(double x, double y, double w, double h, double r, CjColor top, CjColor bottom) {
    double pts[RR_POINTS * 2];
    CjVertex v[RR_POINTS + 1];
    int idx[RR_POINTS * 3], n, i, k = 0;
    if (w <= 0 || h <= 0) return;
    n = rr_points(pts, x, y, w, h, r);
    v[0] = vtx(x + w / 2, y + h / 2, col_mix(top, bottom, 0.5));
    for (i = 0; i < n; i++) v[i + 1] = vtx(pts[i * 2], pts[i * 2 + 1], col_mix(top, bottom, (pts[i * 2 + 1] - y) / h));
    for (i = 0; i < n; i++) { idx[k++] = 0; idx[k++] = 1 + i; idx[k++] = 1 + (i + 1) % n; }
    plat_draw_triangles(-1, v, n + 1, idx, k, 0);
}

void ui_rrect_line(double x, double y, double w, double h, double r, double lw, CjColor c) {
    double o[RR_POINTS * 2], in[RR_POINTS * 2], d = lw / 2;
    CjVertex v[RR_POINTS * 2];
    int idx[RR_POINTS * 6], n, i, k = 0;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    n = rr_points(o, x - d, y - d, w + lw, h + lw, r + d);
    rr_points(in, x + d, y + d, w - lw, h - lw, r - d > 0 ? r - d : 0);
    for (i = 0; i < n; i++) { v[i * 2] = vtx(o[i * 2], o[i * 2 + 1], c); v[i * 2 + 1] = vtx(in[i * 2], in[i * 2 + 1], c); }
    for (i = 0; i < n; i++) {
        int a = i * 2, b = ((i + 1) % n) * 2;
        idx[k++] = a; idx[k++] = a + 1; idx[k++] = b;
        idx[k++] = b; idx[k++] = a + 1; idx[k++] = b + 1;
    }
    plat_draw_triangles(-1, v, n * 2, idx, k, 0);
}

void ui_rrect_dash(double x, double y, double w, double h, double r, double lw, double dash, double gap, CjColor c) {
    double pts[(RR_POINTS + 1) * 2], seg[64 * 2], pos = 0;
    int n = rr_points(pts, x, y, w, h, r), i, ns = 0, on = 1;
    double left = dash;
    pts[n * 2] = pts[0]; pts[n * 2 + 1] = pts[1];
    seg[0] = pts[0]; seg[1] = pts[1]; ns = 1;
    for (i = 0; i < n; i++) {
        double ax = pts[i * 2], ay = pts[i * 2 + 1], bx = pts[i * 2 + 2], by = pts[i * 2 + 3];
        double len = hypot(bx - ax, by - ay), u = 0;
        while (len - u > 1e-9) {
            double step = fmin(left, len - u), k;
            u += step; left -= step; pos += step;
            k = u / len;
            if (on && ns < 64) { seg[ns * 2] = ax + (bx - ax) * k; seg[ns * 2 + 1] = ay + (by - ay) * k; ns++; }
            if (left <= 1e-9) {
                if (on && ns > 1) draw_polyline(seg, ns, lw, c, 0);
                on = !on; left = on ? dash : gap;
                seg[0] = ax + (bx - ax) * k; seg[1] = ay + (by - ay) * k; ns = 1;
            }
        }
        if (on && ns < 64) { seg[ns * 2] = bx; seg[ns * 2 + 1] = by; if (ns == 0 || seg[ns * 2 - 2] != bx || seg[ns * 2 - 1] != by) ns++; }
    }
    if (on && ns > 1) draw_polyline(seg, ns, lw, c, 0);
    (void)pos;
}

float ui_fit(const CjFont *f, const char *text, float size, float max_w) {
    float s;
    for (s = size; s > 6; s -= 1)
        if (font_width(f, text, s) <= max_w) return s;
    return 6;
}

void ui_outlined(const CjFont *f, const char *text, double x, double y, float size, CjColor fill, CjColor stroke,
                 double lw, CjAlign align, float max_w) {
    int j, n;
    double r;
    if (max_w > 0) { float s2 = ui_fit(f, text, size, max_w); lw = lw * s2 / size; size = s2; }
    r = lw / 2;
    n = r > 3 ? 16 : 12;
    for (j = 0; j < n; j++) { /* the stroke: the text pushed round a circle of half its width */
        double a = j * CJ_TAU / n;
        font_draw(f, text, (float)(x + cos(a) * r), (float)(y + sin(a) * r), size, align, stroke);
        if (r > 3) font_draw(f, text, (float)(x + cos(a) * r * 0.55), (float)(y + sin(a) * r * 0.55), size, align, stroke);
    }
    font_draw(f, text, (float)x, (float)y, size, align, fill);
}

void ui_button(const CjFont *f, const char *label, double x, double y0, double w, double h, int hover, int down, int focus) {
    double lift = down ? 2 : hover ? -2 : 0, y = y0 + lift, r = fmin(16, h / 2);
    float fs;
    ui_rrect(x + 2, y0 + 7, w, h, r, 0x0a143259, 0x0a143259);
    ui_rrect(x, y0 + 4, w, h, r, UI_NAVY, UI_NAVY);
    ui_rrect(x, y, w, h, r, 0xffffffff, hover ? 0xcfeaffff : 0xdce6f3ff);
    ui_rrect_line(x, y, w, h, r, 3, UI_NAVY);
    ui_rrect(x + 6, y + 4, w - 12, h * 0.28, r * 0.6, 0xffffffe6, 0xffffffe6);
    fs = ui_fit(f, label, (float)floor(h * 0.5 + 0.5), (float)(w - 20));
    font_draw(f, label, (float)(x + w / 2), (float)(y + h / 2 + 2), fs, CJ_ALIGN_CENTER, UI_NAVY);
    if (focus) ui_rrect_dash(x - 5, y - 5, w + 10, h + 10, r + 4, 2.5, 6, 5, 0xffd23fff);
}

void ui_pill(double x, double y, double w, double h) {
    ui_rrect(x, y, w, h, h / 2, 0x0c10288c, 0x0c10288c);
    ui_rrect_line(x, y, w, h, h / 2, 1, 0xffffff2e);
}

void ui_iris(double x, double y, double r) {
    /* the screen dark except a circle: a ring from the circle out past the corners */
    enum { N = 64 };
    CjVertex v[N * 2];
    int idx[N * 6], i, k = 0;
    double R = r + 1200;
    for (i = 0; i < N; i++) {
        double a = i * CJ_TAU / N;
        v[i * 2] = vtx(x + cos(a) * r, y + sin(a) * r, 0x0b0a18ff);
        v[i * 2 + 1] = vtx(x + cos(a) * R, y + sin(a) * R, 0x0b0a18ff);
    }
    for (i = 0; i < N; i++) {
        int a = i * 2, b = ((i + 1) % N) * 2;
        idx[k++] = a; idx[k++] = a + 1; idx[k++] = b;
        idx[k++] = b; idx[k++] = a + 1; idx[k++] = b + 1;
    }
    plat_draw_triangles(-1, v, N * 2, idx, k, 0);
}

int ui_wrap(const CjFont *f, const char *text, float size, float max_w, char *buf, int bufsize, const char **lines, int max_lines) {
    int n = 0, len = (int)strlen(text);
    char *p;
    if (len >= bufsize) len = bufsize - 1;
    memcpy(buf, text, (size_t)len);
    buf[len] = 0;
    p = buf;
    while (*p && n < max_lines) {
        char *brk = NULL, *q = p, save;
        for (;;) { /* the longest run of whole words that fits */
            char *sp = q;
            while (*sp && *sp != ' ' && *sp != '\n') sp++;
            save = *sp; *sp = 0;
            if (brk && font_width(f, p, size) > max_w) { *sp = save; break; }
            *sp = save;
            brk = sp;
            if (!*sp || *sp == '\n') break;
            q = sp + 1;
        }
        lines[n++] = p;
        if (!*brk) break;
        *brk = 0;
        p = brk + 1;
    }
    return n;
}
