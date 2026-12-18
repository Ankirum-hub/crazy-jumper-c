/* Particles: dust, sparks, rings, lava bubbles (spawn, dust, sparks, drawParts in game.js). */
#ifndef CJ_FX_H
#define CJ_FX_H

#include "../platform/platform.h"
#include "font.h"

typedef enum { FX_DOT, FX_DUST, FX_SPARK, FX_RING, FX_BUBBLE, FX_SMOKE, FX_PIECE, FX_TEXT, FX_HEART, FX_CONFETTI, FX_RIPPLE,
               FX_PART, FX_HAT,  /* a loose bone (death/<part>), the hat knocked off */
               FX_DROP, FX_STAIN,
               FX_CHUNK } CjFxKind; /* a piece of a crumbled block (its tile sprite's part) */ /* blood: a drop that leaves a stain where it lands */

typedef struct {
    CjFxKind kind;
    double x, y, vx, vy, g, drag, life, t, size, rot, vr, seed;
    double alpha;        /* FX_SMOKE opacity (0.55 by default) */
    double floor;        /* > 0: lands and bounces there */
    CjColor color;
    char text[8];        /* FX_TEXT */
    const char *part;    /* FX_PART: bone, pelvis, ribs, skull */
    int flip;            /* FX_PART, FX_HAT: -1 mirrored */
    int stain;           /* FX_DROP: still falling, stains the ground it hits */
    void *img;           /* FX_CHUNK: the tile's sprite (CjSprite), the piece (u, v, uw, vh) and its tint */
    double u, v, uw, vh;
} CjParticle;

#define CJ_MAX_PARTICLES 600

typedef struct {
    CjParticle p[CJ_MAX_PARTICLES];
    int n;
    /* the level's solid tiles, for the drops that stain (NULL: none) */
    int (*solid)(const void *ctx, int tx, int ty);
    const void *solid_ctx;
} CjFx;

void fx_clear(CjFx *f);
CjParticle *fx_spawn(CjFx *f, CjFxKind kind, double x, double y);
void fx_dust(CjFx *f, double x, double y, int n, double spread, CjColor col);
void fx_sparks(CjFx *f, double x, double y, int n, const CjColor *cols, int ncols, double speed, double life);
void fx_update(CjFx *f, double dt);
void fx_draw(const CjFx *f);
/* the font of FX_TEXT particles (the display font, outlined) */
void fx_set_font(const CjFont *font);

#endif
