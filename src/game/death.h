/* The special death scenes of world 1 (game.js: startMelt, startBurn, startSoul, startDrain, startPit and their
 * update and draw functions). The world stands still meanwhile; the scene moves the explorer itself, then asks for
 * the level again. Deaths without a scene of their own burst him into pieces (die() in game.c). */
#ifndef CJ_DEATH_H
#define CJ_DEATH_H

#include "fx.h"
#include "world.h"

typedef enum { DX_NONE, DX_MELT, DX_BURN, DX_SOUL, DX_DRAIN, DX_PIT, DX_STAKES, DX_SPIKE, DX_BEHEAD, DX_IMPALE, DX_NUKE } CjDxKind;

#define CJ_DX_STAKES 48

/* the hat: on his head, flying off, then floating (melt); falling onto the ash (burn) */
typedef struct {
    int state;                  /* 0 on the head, 1 flying, 2 landed */
    double x, y, tx, vx, vy, g, rot, vr, float_y, sink, t0, squash, smoke;
} CjDxHat;

typedef struct CjDx {
    CjDxKind kind;
    double t, acc;
    double x, y;                /* the middle of his feet */
    int facing, side, done;
    /* melt */
    double vy, floor_y, surface, clip, sink, steam, drip;
    int lava, blubs;
    /* burn */
    int dir, collapsed;
    double phase, ember, smoke;
    /* soul, drain: the ghost or bat (its index, -1: none) and where it was */
    int who;
    double w0x, w0y, fall_t;
    int gulped, boned, groaned, fell, landed, slurps;
    /* pit: the hole (x0..x1 under top), where he hangs */
    double x0, x1, top, from_x, from_y, hx, hy, fall_v, fall_y;
    int grabbed, slipped;
    /* stakes (level 8): the ones shooting out of the trap's open faces, the one through him, where he goes */
    struct { double x, y, a, len, w, delay; } stakes[CJ_DX_STAKES];
    int nstakes, best, spike;
    double to_x, to_y, drip_t;
    /* behead (the cemetery fence, the spear tiles): the head flying off; the body down at down_t */
    struct { double x, y, vx, vy, rot, vr, r, land_t; int ground, bounces; } head;
    int down;
    double down_t;
    /* impale (level 10): the boss where he stood, his poses to aim and stab from, sounds already played */
    double bx, by, fb, walk, cx, cy;
    CjBossPose p0, aim, stab;
    unsigned once;
    int to_l9;                  /* then back to level 9, not this level again */
    /* nuke (level 2): the blast's middle on the floor; the hat shot up and landing back on the skull */
    double ox, gy;
    struct { double x, y0, y, vy, g, rot, vr, squash; int on; } nhat;
    int has_hat;
    CjDxHat hat;
    int rumble;                 /* the player's vibration setting */
    double flash, shake;        /* taken by the game */
    CjColor flash_col;
    double at_x, at_y;          /* where the iris closes on the way back */
} CjDx;

/* Starts the scene of e's death, if it has one (returns 1). */
int  dx_start(CjDx *d, CjWorld *w, CjFx *fx, const CjEvent *e, int rumble);
/* Returns 1 once, when the level should start again (closing the iris on at_x, at_y). */
int  dx_update(CjDx *d, CjWorld *w, CjFx *fx, double dt);
/* t: the scene's clock (game.t). dx_draw: between the world and the particles; dx_draw_back: behind the tiles
   (without the shake); dx_draw_top: over the particles */
void dx_draw(const CjDx *d, const CjWorld *w, double t);
void dx_draw_back(const CjDx *d, double t);
void dx_draw_top(const CjDx *d, double t);
/* level 10: the boss's pose and place while he eats the explorer (returns 0, nothing changed, otherwise) */
int  dx_boss(const CjDx *d, CjBossPose *P, double *bx, double *by, double *walk);
/* level 2: how hard the blast shakes the signs and the bunker (0..1) */
double dx_sign_shake(const CjDx *d);

#endif
