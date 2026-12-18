#include "fx.h"

#include <math.h>
#include <string.h>

#include "draw.h"

void fx_clear(CjFx *f) { f->n = 0; }

CjParticle *fx_spawn(CjFx *f, CjFxKind kind, double x, double y) {
    CjParticle *p;
    if (f->n >= CJ_MAX_PARTICLES) return NULL;
    p = &f->p[f->n++];
    memset(p, 0, sizeof *p);
    p->kind = kind; p->x = x; p->y = y; p->life = 1; p->size = 2; p->color = 0xffffffff;
    return p;
}

void fx_dust(CjFx *f, double x, double y, int n, double spread, CjColor col) {
    int i;
    for (i = 0; i < n; i++) {
        CjParticle *p = fx_spawn(f, FX_DUST, x + (cj_rand() - 0.5) * spread, y - cj_rand() * 2);
        if (!p) return;
        p->vx = (cj_rand() - 0.5) * 70; p->vy = -cj_rand() * 35; p->drag = 4;
        p->life = 0.35 + cj_rand() * 0.3; p->size = 2 + cj_rand() * 2.5;
        p->color = col ? col : 0xfff6e4ff;
    }
}

void fx_sparks(CjFx *f, double x, double y, int n, const CjColor *cols, int ncols, double speed, double life) {
    int i;
    for (i = 0; i < n; i++) {
        double a = cj_rand() * CJ_TAU, v = speed * (0.4 + cj_rand() * 0.6);
        CjParticle *p = fx_spawn(f, FX_SPARK, x, y);
        if (!p) return;
        p->vx = cos(a) * v; p->vy = sin(a) * v; p->drag = 2.5; p->g = 60;
        p->life = life * (0.6 + cj_rand() * 0.6); p->size = 1.2 + cj_rand() * 1.8;
        p->color = cols[(int)(cj_rand() * ncols) % ncols];
    }
}

void fx_update(CjFx *f, double dt) {
    int i;
    for (i = f->n - 1; i >= 0; i--) {
        CjParticle *p = &f->p[i];
        double d;
        p->t += dt;
        if (p->t >= p->life) { f->p[i] = f->p[--f->n]; continue; }
        d = exp(-p->drag * dt);
        p->vx *= d; p->vy *= d; p->vy += p->g * dt;
        p->x += p->vx * dt; p->y += p->vy * dt;
    }
}

void fx_draw(const CjFx *f) {
    int i;
    for (i = 0; i < f->n; i++) {
        const CjParticle *p = &f->p[i];
        double k = p->t / p->life, a = 1 - k, r;
        switch (p->kind) {
        case FX_DUST:
            r = p->size * (0.7 + k);
            draw_ellipse(p->x, p->y, r, r, col_alpha(p->color, a * 0.75), 0);
            break;
        case FX_SPARK:
            r = p->size * (0.4 + a * 0.8);
            draw_ellipse(p->x, p->y, r * 2.2, r * 2.2, col_alpha(p->color, a * 0.35), CJ_BLEND_ADD);
            draw_ellipse(p->x, p->y, r, r, col_alpha(p->color, a), CJ_BLEND_ADD);
            break;
        case FX_RING:
            r = p->size * (0.2 + k);
            draw_ellipse_line(p->x, p->y, r, r, 3 * a + 0.5, col_alpha(p->color, a));
            break;
        case FX_BUBBLE:
            r = p->size * sin(k * CJ_PI);
            draw_ellipse(p->x, p->y, r, r * 0.8, col_alpha(0xffcf5aff, 0.9), 0);
            draw_ellipse(p->x, p->y + r * 0.2, r * 0.6, r * 0.4, col_alpha(0xff7a22ff, 0.9), 0);
            break;
        case FX_SMOKE:
            r = p->size * (0.5 + k * 1.6);
            draw_ellipse(p->x, p->y, r, r, col_alpha(p->color, a * a * 0.55), 0);
            break;
        default:
            draw_ellipse(p->x, p->y, p->size, p->size, col_alpha(p->color, a), 0);
            break;
        }
    }
}
