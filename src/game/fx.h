/* Particles: dust, sparks, rings, lava bubbles (spawn, dust, sparks, drawParts in game.js). */
#ifndef CJ_FX_H
#define CJ_FX_H

#include "../platform/platform.h"

typedef enum { FX_DOT, FX_DUST, FX_SPARK, FX_RING, FX_BUBBLE, FX_SMOKE } CjFxKind;

typedef struct {
    CjFxKind kind;
    double x, y, vx, vy, g, drag, life, t, size;
    CjColor color;
} CjParticle;

#define CJ_MAX_PARTICLES 600

typedef struct {
    CjParticle p[CJ_MAX_PARTICLES];
    int n;
} CjFx;

void fx_clear(CjFx *f);
CjParticle *fx_spawn(CjFx *f, CjFxKind kind, double x, double y);
void fx_dust(CjFx *f, double x, double y, int n, double spread, CjColor col);
void fx_sparks(CjFx *f, double x, double y, int n, const CjColor *cols, int ncols, double speed, double life);
void fx_update(CjFx *f, double dt);
void fx_draw(const CjFx *f);

#endif
