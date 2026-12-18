#include "fx.h"

#include <math.h>
#include <string.h>

#include "draw.h"
#include "sprite.h"

static const CjFont *text_font;

void fx_set_font(const CjFont *font) { text_font = font; }

void fx_clear(CjFx *f) { f->n = 0; }

CjParticle *fx_spawn(CjFx *f, CjFxKind kind, double x, double y) {
    CjParticle *p;
    if (f->n >= CJ_MAX_PARTICLES) return NULL;
    p = &f->p[f->n++];
    memset(p, 0, sizeof *p);
    p->kind = kind; p->x = x; p->y = y; p->life = 1; p->size = 2; p->color = 0xffffffff;
    p->alpha = 0.55; p->seed = cj_rand() * 6;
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
        p->x += p->vx * dt; p->y += p->vy * dt; p->rot += p->vr * dt;
        if (p->kind == FX_DROP && p->stain && p->vy > 0 && f->solid) { /* blood: a drop that lands leaves a stain */
            int tx = (int)floor(p->x / 16), ty = (int)floor(p->y / 16);
            if (f->solid(f->solid_ctx, tx, ty)) {
                p->kind = FX_STAIN; p->y = ty * 16; p->vx = p->vy = p->g = p->vr = 0; p->stain = 0; p->t = 0; p->life = 30;
                p->size *= 1.4 + cj_rand() * 0.6;
                continue;
            }
        }
        if (p->floor > 0 && p->y >= p->floor) { /* pieces that land and bounce */
            double f = exp(-7 * dt);
            p->y = p->floor;
            if (p->vy > 70) { p->vy = -p->vy * 0.33; p->vx *= 0.6; p->vr *= 0.55; } else p->vy = 0;
            p->vx *= f; p->vr *= f;
            if (p->kind == FX_HAT) { double up = floor(p->rot / CJ_TAU + 0.5) * CJ_TAU; p->rot += (up - p->rot) * fmin(1, dt * 9); } /* settles on its brim */
        }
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
            draw_ellipse(p->x, p->y, r, r, col_alpha(p->color, a * a * p->alpha), 0);
            break;
        case FX_PIECE: {
            double c = cos(p->rot), sn = sin(p->rot), hw = p->size / 2, ht = p->size / 3, hb = p->size * 0.66 - ht;
            double q[8] = {-hw, -ht, hw, -ht, hw, hb, -hw, hb};
            int j;
            for (j = 0; j < 4; j++) {
                double x = q[j * 2], y = q[j * 2 + 1];
                q[j * 2] = p->x + x * c - y * sn; q[j * 2 + 1] = p->y + x * sn + y * c;
            }
            draw_poly(q, 4, col_alpha(p->color, fmin(1, a * 1.6)), 0);
            break;
        }
        case FX_DROP:
            draw_ellipse(p->x, p->y, p->size * 0.85, p->size * 1.15, col_alpha(p->color, fmin(1, a * 3)), 0);
            break;
        case FX_STAIN: {
            double s = p->size * fmin(1, 0.35 + p->t * 7), al = fmin(1, a * 4) * 0.92;
            draw_ellipse(p->x, p->y - 0.3, s * 1.8, s * 0.5, col_alpha(0x8e0c1fff, al), 0);
            draw_ellipse(p->x - s * 0.5, p->y - 0.6, s * 0.5, s * 0.14, col_alpha(0xff828cff, 0.35 * al), 0);
            break;
        }
        case FX_PART:
            spr_draw_ex(strcmp(p->part, "hat") == 0 ? spr("explorer", "hat_safari") : spr("death", p->part), p->x, p->y, p->rot, p->flip < 0 ? -1 : 1, 1, col_alpha(0xffffffff, fmin(1, a * 6)), 0);
            break;
        case FX_CHUNK:
            spr_draw_sub((CjSprite *)p->img, p->u, p->v, p->uw, p->vh, p->x, p->y, p->rot, col_alpha(p->color, fmin(1, a * 4)));
            break;
        case FX_HAT:
            spr_draw_ex(spr("explorer", "hat_safari"), p->x, p->y, p->rot, p->flip < 0 ? -1 : 1, 1, col_alpha(0xffffffff, fmin(1, a * 3)), 0);
            break;
        case FX_TEXT:
            if (text_font) { /* outlinedText: a 4 px dark outline */
                double al = fmin(1, a * 2);
                int j;
                for (j = 0; j < 8; j++) {
                    double an = j * CJ_TAU / 8;
                    font_draw(text_font, p->text, (float)(p->x + cos(an) * 2), (float)(p->y + sin(an) * 2), (float)p->size, CJ_ALIGN_CENTER, col_alpha(0x1d1030ff, al));
                }
                font_draw(text_font, p->text, (float)p->x, (float)p->y, (float)p->size, CJ_ALIGN_CENTER, col_alpha(p->color, al));
            }
            break;
        case FX_HEART: { /* heartPath: two cubic lobes */
            double hx = p->x + sin(p->t * 4 + p->seed) * 3, hy = p->y, sz = p->size, pts[2 * 34];
            int n = 0, j;
            for (j = 0; j <= 16; j++) { /* left lobe, from the tip up to the dip */
                double u = j / 16.0, v = 1 - u;
                pts[n++] = v * v * v * hx + 3 * v * v * u * (hx - sz * 1.6) + 3 * v * u * u * (hx - sz * 0.7) + u * u * u * hx;
                pts[n++] = v * v * v * (hy + sz * 0.9) + 3 * v * v * u * (hy - sz * 0.1) + 3 * v * u * u * (hy - sz * 1.3) + u * u * u * (hy - sz * 0.45);
            }
            for (j = 1; j <= 16; j++) { /* right lobe, back down to the tip */
                double u = j / 16.0, v = 1 - u;
                pts[n++] = v * v * v * hx + 3 * v * v * u * (hx + sz * 0.7) + 3 * v * u * u * (hx + sz * 1.6) + u * u * u * hx;
                pts[n++] = v * v * v * (hy - sz * 0.45) + 3 * v * v * u * (hy - sz * 1.3) + 3 * v * u * u * (hy - sz * 0.1) + u * u * u * (hy + sz * 0.9);
            }
            /* fan from the middle of the heart, which every edge point can see */
            {   double c[2 * 35];
                c[0] = hx; c[1] = hy - sz * 0.2;
                memcpy(c + 2, pts, sizeof(double) * n);
                c[n + 2] = pts[0]; c[n + 3] = pts[1];
                draw_poly(c, n / 2 + 2, col_alpha(p->color, fmin(1, a * 2)), 0); }
            break;
        }
        case FX_CONFETTI: {
            double c = cos(p->rot), sn = sin(p->rot), sx = cos(p->t * 9 + p->seed), q[8] = {-3, -1.6, 3, -1.6, 3, 1.6, -3, 1.6};
            int j;
            for (j = 0; j < 4; j++) {
                double x = q[j * 2] * sx, y = q[j * 2 + 1];
                q[j * 2] = p->x + x * c - y * sn; q[j * 2 + 1] = p->y + x * sn + y * c;
            }
            draw_poly(q, 4, col_alpha(p->color, fmin(1, a * 2.5)), 0);
            break;
        }
        case FX_RIPPLE:
            r = p->size * (0.3 + k);
            draw_ellipse_line(p->x, p->y, r, r * 0.26, 2.2 * a + 0.5, col_alpha(p->color, a));
            break;
        default:
            draw_ellipse(p->x, p->y, p->size, p->size, col_alpha(p->color, a), 0);
            break;
        }
    }
}
