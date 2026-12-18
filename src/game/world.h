/* The simulation of one level: tiles, player physics, traps, exits.
 * A faithful port of the web game's core.js (makeWorld, stepPlayer, stepWorld):
 * same constants, same order of operations, doubles like JavaScript. */
#ifndef CJ_WORLD_H
#define CJ_WORLD_H

#include "level.h"

/* PHYS in core.js */
#define PHYS_W 20
#define PHYS_H 28
#define PHYS_RUN 190.0
#define PHYS_ACC 2100.0
#define PHYS_DEC 2600.0
#define PHYS_TURN 3600.0
#define PHYS_AIR_ACC 1500.0
#define PHYS_AIR_TURN 2200.0
#define PHYS_AIR_DEC 1100.0
#define PHYS_JUMP_H 110.0
#define PHYS_APEX_T 0.42
#define PHYS_FALL_MULT 1.35
#define PHYS_CUT_MULT 2.6
#define PHYS_APEX_MULT 0.55
#define PHYS_APEX_V 70.0
#define PHYS_MAX_FALL 560.0
#define PHYS_COYOTE 0.1
#define PHYS_BUFFER 0.13
#define PHYS_CORNER 6
#define PHYS_GRACE 0.6
#define PHYS_G (2 * PHYS_JUMP_H / (PHYS_APEX_T * PHYS_APEX_T))
#define PHYS_JUMP_V (PHYS_G * PHYS_APEX_T)

#define CRUMBLE_DELAY 0.15
#define SPIKE_TIP 12

#define CJ_MAX_EXITS 8
#define CJ_MAX_SPIKES 8
#define CJ_MAX_CRUMBLES 16
#define CJ_MAX_CELLS 96
#define CJ_MAX_EVENTS 16

typedef struct {
    double x, y, w, h, vx, vy, px, py;
    int on_ground, facing;
    double coyote, buffer, grace, air;
} CjPlayer;

typedef struct { int left, right, jump_held, jump_pressed, down; } CjPlayInput;

typedef struct { double x, y; char kind[12]; } CjExit;
typedef struct { double x, top, base; } CjSpike;
typedef struct {
    short cells[CJ_MAX_CELLS][2];
    int n, done;
    double x0, y0, x1, y1, t;
} CjCrumble;

typedef enum {
    CJ_EV_JUMP, CJ_EV_LAND, CJ_EV_BONK, CJ_EV_DIE, CJ_EV_EXIT,
    CJ_EV_CRUMBLE, CJ_EV_CRUMBLED, CJ_EV_SLIP
} CjEventType;

typedef enum {
    CJ_DIE_NONE, CJ_DIE_FALL, CJ_DIE_LAVA, CJ_DIE_SPEAR, CJ_DIE_TILE,
    CJ_DIE_PIT, CJ_DIE_STAKES, CJ_DIE_SPIKE
} CjDeath;

typedef struct {
    CjEventType type;
    CjDeath cause;
    double x, y, v;
    int tx, ty;
    char side;          /* stakes: U D L R, the face he touched */
    char kind[12];      /* exit: next, lose, bad, fail */
    int crumble;        /* index in crumbles, or -1 */
} CjEvent;

typedef struct {
    CjEvent ev[CJ_MAX_EVENTS];
    int n;
} CjEvents;

typedef struct {
    const CjLevelDef *def;
    int cols;
    unsigned char grid[CJ_ROWS * CJ_MAX_COLS];
    unsigned char holes[CJ_ROWS * CJ_MAX_COLS];
    double t;
    int has_player;
    CjPlayer player;
    double spawn_x, spawn_y;
    CjExit exits[CJ_MAX_EXITS];
    int nexits;
    CjSpike spikes[CJ_MAX_SPIKES];
    int nspikes;
    CjCrumble crumbles[CJ_MAX_CRUMBLES];
    int ncrumbles;
    int alarm;          /* level 2's countdown is running (exits sealed) */
} CjWorld;

extern unsigned char CJ_SOLID[128], CJ_KILL[128], CJ_VIS[128];

void world_init(CjWorld *w, const CjLevelDef *def);
void world_step(CjWorld *w, const CjPlayInput *inp, double dt, CjEvents *ev);

/* exposed for tests and drawing */
int  tile_code(const CjWorld *w, int tx, int ty);
int  solid_at(const CjWorld *w, int tx, int ty);
int  grounded(const CjWorld *w, const CjPlayer *p);

#endif
