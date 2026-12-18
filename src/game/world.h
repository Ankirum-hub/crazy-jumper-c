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
#define ALARM_TIME 10.0     /* level 2: seconds from the red lever to the blast */

/* level 10's boss, a giant gingerbread man (core.js BOSS_*, THRUST, LAUGH) */
#define BOSS_WAIT 0.75
#define BOSS_W 156
#define BOSS_SPEED 60.0
#define BULLET_SPEED 650.0  /* level 9's fireball */
#define SKEL_SPEED 42.0     /* world 2: skeletons, drums of death, cacti (trunk half width, arm reach) */
#define ROLLER_SPEED 95.0
#define ROLLER_HIT 16.0
#define CACTUS_HW 5.0
#define CACTUS_ARM 11.0
#define CROC_SPEED 55.0
#define CROC_HW 32.0
#define CROC_BACK 8.0
#define EAGLE_SPEED 100.0
#define EAGLE_RX 15.0
#define EAGLE_RY 8.0
#define GHOST_AMP 16.0
#define THRUST_GROWL 0.12
#define THRUST_WIND 0.55
#define THRUST_UP 0.67
#define THRUST_HOLD 2.05
#define THRUST_END 2.5
#define LAUGH_AT 0.78

#define CJ_MAX_EXITS 8
#define CJ_MAX_SPIKES 8
#define CJ_MAX_CRUMBLES 16
#define CJ_MAX_CELLS 96
#define CJ_MAX_EVENTS 16
#define CJ_MAX_GHOSTS 8
#define CJ_MAX_BATS 4
#define CJ_MAX_BULLETS 4
#define CJ_MAX_LEVERS 2
#define CJ_MAX_SIGNS 2
#define CJ_MAX_SKELS 12
#define CJ_MAX_ROLLERS 8
#define CJ_MAX_CACTI 16
#define CJ_MAX_DECOS 16
#define CJ_MAX_CROCS 8
#define CJ_MAX_EAGLES 8

typedef struct {
    double x, y, w, h, vx, vy, px, py;
    int on_ground, facing;
    double coyote, buffer, grace, air;
    int dead;           /* set by the game layer when a death starts */
    int ride;           /* world 2: the crocodile he stands on, or -1 */
} CjPlayer;

typedef struct { int left, right, jump_held, jump_pressed, down; } CjPlayInput;

typedef struct { double x, y; char kind[12]; } CjExit;
typedef struct { double x, top, base; } CjSpike;
typedef struct {
    short cells[CJ_MAX_CELLS][2];
    int n, done, code;  /* code: the blocks' tile before they started to go */
    double x0, y0, x1, y1, t;
} CjCrumble;

/* ghosts drift to and fro (x0, y0: where they were placed) */
typedef struct { double x0, y0, x, y, px, py, ph, per; int dir; } CjGhost;

/* bats: hang asleep, then hover over the explorer, shriek (warn) over where he stands, dive at it, climb back */
typedef enum { CJ_BAT_ROOST, CJ_BAT_HOVER, CJ_BAT_WARN, CJ_BAT_DIVE, CJ_BAT_CLIMB } CjBatState;
typedef struct {
    double x, y, px, py, vx, vy, t, ph, dl, ax, ay;
    CjBatState state;
    int dir;
} CjBat;

typedef struct { double x, y, px, py, vx; } CjBullet;   /* level 9's fireball, bouncing between the walls */
typedef struct { double x, y; int on; } CjLever;
typedef struct { double x, y; char text[64]; } CjSign;
typedef struct { double x, y, px, vx, dist, tt, wait; int soaked; } CjBoss;
/* world 2 (the desert): skeletons walking to and fro (x: middle of the feet, y: the ground under them); the rolling
   drums of death (x, y: the axle, ang: their spin); cacti (x, y: the foot of the trunk); scenery (a secret scarab) */
typedef struct { double x, y, px, x0, x1, vx, ph, jaw; int dir; } CjSkel;
typedef struct { double x, y, px, x0, x1, vx, ang, pang; } CjRoller;
typedef struct { double x, y, h; int arms; } CjCactus;
typedef struct { double x, y; char kind[16]; } CjDeco;
/* 2-2: crocodiles floating to and fro (their back, top, carries him); eagles swooping along a zigzag */
typedef struct { double x, px, y, top, x0, x1, vx, ph; int dir; } CjCroc;
typedef struct { double x, y, px, py, x0, x1, vx, base, amp, per, ph; int dir; } CjEagle;
/* wide levels: the camera (x: the left edge of the screen in the level) follows him, or moves on at speed */
typedef struct { double x, px, y, py, speed, delay, max, min; int on, follow; } CjCam;
typedef struct { double fx, fy, ux, uy, tip_x, tip_y; } CjFork;
typedef struct { double a, fx, fy, lift, roar, full, chew; } CjBossPose; /* full, chew: cheeks stuffed (level 10's death) */

typedef enum {
    CJ_EV_JUMP, CJ_EV_LAND, CJ_EV_BONK, CJ_EV_DIE, CJ_EV_EXIT,
    CJ_EV_CRUMBLE, CJ_EV_CRUMBLED, CJ_EV_SLIP,
    CJ_EV_RICOCHET, CJ_EV_BAT_WAKE, CJ_EV_BAT_WARN, CJ_EV_BAT_DIVE,
    CJ_EV_GROWL, CJ_EV_LAUGH, CJ_EV_THRUST, CJ_EV_STOMP,
    CJ_EV_LEVER, CJ_EV_NUKE, CJ_EV_VALVE, CJ_EV_PRINCESS,
    CJ_EV_ROLLTURN
} CjEventType;

typedef enum {
    CJ_DIE_NONE, CJ_DIE_FALL, CJ_DIE_LAVA, CJ_DIE_SPEAR, CJ_DIE_TILE,
    CJ_DIE_PIT, CJ_DIE_STAKES, CJ_DIE_SPIKE,
    CJ_DIE_GHOST, CJ_DIE_BAT, CJ_DIE_BULLET, CJ_DIE_BOSS,
    CJ_DIE_SKELETON, CJ_DIE_ROLLER, CJ_DIE_CACTUS, CJ_DIE_CRUSH, CJ_DIE_WATER, CJ_DIE_EAGLE,
    CJ_DIE_NUKE                 /* level 2: the blast at the end of the countdown (never from the physics) */
} CjDeath;

typedef struct {
    CjEventType type;
    CjDeath cause;
    double x, y, v;
    double fx, fy;      /* thrust: where the boss's feet are */
    int tx, ty;
    int who;            /* ghost, bat or bullet index */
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
    CjGhost ghosts[CJ_MAX_GHOSTS];
    int nghosts;
    CjBat bats[CJ_MAX_BATS];
    int nbats;
    CjBullet bullets[CJ_MAX_BULLETS];
    int nbullets;
    CjLever levers[CJ_MAX_LEVERS];
    int nlevers;
    CjSign signs[CJ_MAX_SIGNS];
    int nsigns;
    int has_boss, has_valve, has_cage, has_princess, has_bunker;
    CjBoss boss;
    double valve_x, valve_y, cage_x, cage_y, princess_x, princess_y, bunker_x, bunker_y;
    int valve_open;
    int alarm;          /* level 2's countdown is running (exits sealed) */
    double alarm_t;
    int alarm_done;
    CjCam cam;
    CjSkel skels[CJ_MAX_SKELS];
    int nskels;
    CjRoller rollers[CJ_MAX_ROLLERS];
    int nrollers;
    CjCactus cacti[CJ_MAX_CACTI];
    int ncacti;
    CjDeco decos[CJ_MAX_DECOS];
    int ndecos;
    CjCroc crocs[CJ_MAX_CROCS];
    int ncrocs;
    CjEagle eagles[CJ_MAX_EAGLES];
    int neagles;
    int has_water;
    double water;       /* the surface of the river (2-2) */
} CjWorld;

extern unsigned char CJ_SOLID[128], CJ_KILL[128], CJ_VIS[128];

void world_init(CjWorld *w, const CjLevelDef *def);
void world_step(CjWorld *w, const CjPlayInput *inp, double dt, CjEvents *ev);

#define CJ_SKEL_HW 5.5
#define CJ_SKEL_H 27
#define CJ_ROLLER_R 13
#define CJ_ROLLER_SPIKE 6

/* exposed for tests and drawing */
void world_clear_hazards(CjWorld *w);   /* the physics tests play the levels without foes */
CjBossPose boss_pose(const CjBoss *b);
CjFork fork_geom(const CjBoss *b, const CjBossPose *pose);
double laugh_mouth(double t);
int  tile_code(const CjWorld *w, int tx, int ty);
int  solid_at(const CjWorld *w, int tx, int ty);
int  grounded(const CjWorld *w, const CjPlayer *p);
/* one physics step of the explorer alone (the death scenes: he still comes down, or runs about on fire) */
void world_step_player(const CjWorld *w, CjPlayer *p, const CjPlayInput *inp, double dt);

#endif
