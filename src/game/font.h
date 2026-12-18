/* Bitmap fonts baked by tools/gen_font.py (assets/fonts/<name>.png + .fnt). */
#ifndef CJ_FONT_H
#define CJ_FONT_H

#include "../platform/platform.h"

typedef struct { float x, y, w, h, xoff, yoff, adv; } CjGlyph;

typedef struct CjFont {
    int image;            /* -1 if the font failed to load */
    float size, line, ascent;
    CjGlyph glyph[128];   /* ASCII; adv == 0 for missing glyphs */
    int nextra;           /* a few more characters (é, ×, arrows, …, ·), text is UTF-8 */
    int extra_cp[24];
    CjGlyph extra[24];
    const struct CjFont *fallback; /* for characters this font lacks (the text font's arrows) */
} CjFont;

typedef enum { CJ_ALIGN_LEFT, CJ_ALIGN_CENTER, CJ_ALIGN_RIGHT } CjAlign;

int   font_load(CjFont *f, const char *name);
/* Parses .fnt text into f (no image). Returns the number of glyphs read. */
int   font_parse(CjFont *f, const char *text);
/* Width in logical pixels of text drawn at px size. */
float font_width(const CjFont *f, const char *text, float px);
/* y is the vertical middle of the text, like textBaseline 'middle' on the web. */
void  font_draw(const CjFont *f, const char *text, float x, float y, float px, CjAlign align, CjColor color);

#endif
