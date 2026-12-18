#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int font_parse(CjFont *f, const char *text) {
    const char *p = text;
    int n = 0;
    memset(f->glyph, 0, sizeof f->glyph);
    f->size = f->line = f->ascent = 0;
    while (*p) {
        int cp;
        CjGlyph g;
        if (sscanf(p, "font %f %f %f", &f->size, &f->line, &f->ascent) == 3) {
            /* header */
        } else if (sscanf(p, "g %d %f %f %f %f %f %f %f", &cp, &g.x, &g.y, &g.w, &g.h, &g.xoff, &g.yoff, &g.adv) == 8) {
            if (cp >= 0 && cp < 128) { f->glyph[cp] = g; n++; }
        }
        p = strchr(p, '\n');
        if (!p) break;
        p++;
    }
    return n;
}

int font_load(CjFont *f, const char *name) {
    char path[256], *text = NULL;
    snprintf(path, sizeof path, "fonts/%s.fnt", name);
    f->image = -1;
    if (plat_read_asset(path, &text) < 0) return 0;
    font_parse(f, text);
    free(text);
    snprintf(path, sizeof path, "fonts/%s", name);
    f->image = plat_image(path);
    return f->image >= 0 && f->size > 0;
}

float font_width(const CjFont *f, const char *text, float px) {
    float w = 0;
    if (f->size <= 0) return 0;
    for (; *text; text++) {
        unsigned char c = (unsigned char)*text;
        if (c < 128) w += f->glyph[c].adv;
    }
    return w * px / f->size;
}

void font_draw(const CjFont *f, const char *text, float x, float y, float px, CjAlign align, CjColor color) {
    float k, base;
    if (f->image < 0 || f->size <= 0) return;
    k = px / f->size;
    if (align == CJ_ALIGN_CENTER) x -= font_width(f, text, px) / 2;
    else if (align == CJ_ALIGN_RIGHT) x -= font_width(f, text, px);
    /* middle of the capital letters sits on y */
    base = y + f->glyph['H'].h * k / 2;
    for (; *text; text++) {
        unsigned char c = (unsigned char)*text;
        const CjGlyph *g;
        if (c >= 128) continue;
        g = &f->glyph[c];
        if (g->w > 0 && g->h > 0) {
            CjRect src, dst;
            src.x = g->x; src.y = g->y; src.w = g->w; src.h = g->h;
            dst.x = x + g->xoff * k; dst.y = base + g->yoff * k; dst.w = g->w * k; dst.h = g->h * k;
            plat_draw_image(f->image, &src, &dst, color, 0);
        }
        x += g->adv * k;
    }
}
