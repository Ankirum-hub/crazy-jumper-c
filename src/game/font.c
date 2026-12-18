#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int font_parse(CjFont *f, const char *text) {
    const char *p = text;
    int n = 0;
    memset(f->glyph, 0, sizeof f->glyph);
    f->nextra = 0;
    f->size = f->line = f->ascent = 0;
    while (*p) {
        int cp;
        CjGlyph g;
        if (sscanf(p, "font %f %f %f", &f->size, &f->line, &f->ascent) == 3) {
            /* header */
        } else if (sscanf(p, "g %d %f %f %f %f %f %f %f", &cp, &g.x, &g.y, &g.w, &g.h, &g.xoff, &g.yoff, &g.adv) == 8) {
            if (cp >= 0 && cp < 128) { f->glyph[cp] = g; n++; }
            else if (cp >= 128 && f->nextra < 24) { f->extra_cp[f->nextra] = cp; f->extra[f->nextra++] = g; n++; }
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

/* the next character of UTF-8 text */
static int next_cp(const char **t) {
    const unsigned char *s = (const unsigned char *)*t;
    int cp = s[0], n = 0;
    if (cp >= 0xf0) { cp &= 7; n = 3; } else if (cp >= 0xe0) { cp &= 15; n = 2; } else if (cp >= 0xc0) { cp &= 31; n = 1; }
    else if (cp >= 0x80) { *t += 1; return -1; }
    s++;
    while (n-- > 0 && (*s & 0xc0) == 0x80) cp = (cp << 6) | (*s++ & 63);
    *t = (const char *)s;
    return cp;
}

/* the glyph of cp, from this font or its fallback (*k becomes the fallback's scale) */
static const CjGlyph *glyph_of(const CjFont **f, int cp) {
    int i, pass;
    for (pass = 0; pass < 2 && *f; pass++) {
        if (cp >= 0 && cp < 128) { if ((*f)->glyph[cp].adv > 0 || cp == ' ') return &(*f)->glyph[cp]; }
        else for (i = 0; i < (*f)->nextra; i++) if ((*f)->extra_cp[i] == cp) return &(*f)->extra[i];
        *f = (*f)->fallback;
    }
    return NULL;
}

float font_width(const CjFont *f, const char *text, float px) {
    float w = 0;
    if (f->size <= 0) return 0;
    while (*text) {
        const CjFont *u = f;
        const CjGlyph *g = glyph_of(&u, next_cp(&text));
        if (g) w += g->adv * px / u->size;
    }
    return w;
}

void font_draw(const CjFont *f, const char *text, float x, float y, float px, CjAlign align, CjColor color) {
    float k, base;
    if (f->image < 0 || f->size <= 0) return;
    k = px / f->size;
    if (align == CJ_ALIGN_CENTER) x -= font_width(f, text, px) / 2;
    else if (align == CJ_ALIGN_RIGHT) x -= font_width(f, text, px);
    /* middle of the capital letters sits on y */
    base = y + f->glyph['H'].h * k / 2;
    while (*text) {
        const CjFont *u = f;
        const CjGlyph *g = glyph_of(&u, next_cp(&text));
        float ku;
        if (!g) continue;
        ku = px / u->size;
        if (g->w > 0 && g->h > 0 && u->image >= 0) {
            CjRect src, dst;
            src.x = g->x; src.y = g->y; src.w = g->w; src.h = g->h;
            dst.x = x + g->xoff * ku; dst.y = base + g->yoff * ku; dst.w = g->w * ku; dst.h = g->h * ku;
            plat_draw_image(u->image, &src, &dst, color, 0);
        }
        x += g->adv * ku;
    }
    (void)k;
}
