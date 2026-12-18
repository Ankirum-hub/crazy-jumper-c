/* Sprites: PNG images exported from the web game (tools/export_sprites.py).
 * assets/sprites/<group>/sprites.txt gives each image's origin: the logical
 * position of its top-left corner relative to the point it is drawn at. */
#ifndef CJ_SPRITE_H
#define CJ_SPRITE_H

#include "../platform/platform.h"

#define CJ_SPRITE_SCALE 2   /* the images are 2x the logical size */

typedef struct {
    char name[32];
    int image;          /* platform handle, loaded on first draw; -2 not loaded yet */
    float ox, oy;       /* origin, logical pixels */
    float w, h;         /* size, logical pixels (0 until loaded) */
} CjSprite;

/* The sprite group/name, or NULL if it does not exist. */
CjSprite *spr(const char *group, const char *name);
/* Draws the sprite with its origin point at (x, y). */
void spr_draw(CjSprite *s, double x, double y, CjColor tint);
/* Draws it turned by angle (radians) about its origin point placed at (x, y),
 * scaled by sx, sy (sx < 0 mirrors it). */
void spr_draw_ex(CjSprite *s, double x, double y, double angle, double sx, double sy, CjColor tint, int flags);
/* Draws it stretched to the rectangle (x, y, w, h). */
/* a piece of the sprite: (u, v) its top-left from the image's top-left, uw x vh logical pixels; centred on (x, y), turned */
void spr_draw_sub(CjSprite *s, double u, double v, double uw, double vh, double x, double y, double angle, CjColor tint);
void spr_draw_rect(CjSprite *s, double x, double y, double w, double h, CjColor tint, int flags);

#endif
