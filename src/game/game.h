/* The game: state, fixed-step update and drawing. No SDL here. */
#ifndef CJ_GAME_H
#define CJ_GAME_H

#include "death.h"
#include "explorer.h"
#include "finale.h"
#include "font.h"
#include "fx.h"
#include "input.h"
#include "level.h"
#include "render.h"
#include "save.h"
#include "world.h"

typedef enum { CJ_GS_PLAY, CJ_GS_INTRO, CJ_GS_DYING, CJ_GS_EXITING, CJ_GS_FROZEN, CJ_GS_ENDING } CjGameState;

/* what is on screen: a level, or one of the menu screens (the title and end screens are small levels where the
   explorer can run about; the level selector has no level) */
typedef enum { CJ_SC_LEVEL, CJ_SC_TITLE, CJ_SC_SELECT, CJ_SC_END } CjScreen;
/* the panels over the game (HTML overlays in the web game) */
typedef enum { CJ_OV_NONE, CJ_OV_DIALOG, CJ_OV_PAUSE, CJ_OV_OPTS } CjOverlay;

typedef struct { const char *title, *text; } CjPage;

/* going to another scene: the iris closes on a point, the scene changes, the iris opens */
typedef struct {
    int phase;           /* 0 none, 1 closing, 2 opening */
    double t, dur, x, y;
    char next[16];
    int restart;         /* the same level again: no title card */
    const CjPage *pages; /* a message to show once there (level 4's story) */
    int npages;
} CjIris;

typedef struct {
    CjInput input;
    CjFont font_display, font_text;
    double acc;          /* time not yet simulated */
    double time;         /* simulated time */
    long steps;          /* physics steps run */
    const char *toast;   /* short message at the top ("Controller ready") */
    float toast_t;
    int quit;

    char level_id[16];
    CjLevelDef def;
    CjWorld world;
    int loaded;
    CjGameState state;
    double state_t;
    char next_id[16];    /* where to go once the death or exit is over */
    CjVis vis;           /* his squash, stretch and blinking */
    CjFx fx;             /* particles */
    double scene_t;      /* time for the animated scenery */
    char message[64];    /* shown in the middle for a moment (exits to the cemeteries) */
    double message_t;
    double shake;        /* screen shake, px */
    double flash;        /* coloured flash over the screen (0..1) */
    CjColor flash_col;
    int count;           /* level 2: seconds left on the countdown, as last shown */
    int alarm_eek, alarm_suited, bunker_shut;
    CjFinale fin;        /* level 10: the valve's finale and the rescue */
    CjDx dx;             /* a special death scene (melt, burn, soul, drain, pit) */

    CjSave save;
    CjScreen screen;
    CjIris iris;
    double card_t;       /* the level's title card, -1 when none */
    int skip;            /* a key was pressed during the title card */
    double exit_x, exit_y;  /* the exit he went through */
    double frozen_t;     /* a wrong exit: the message comes after a moment */
    char frozen_kind[8];
    /* menus */
    int focus;           /* the focused button or card of a menu screen */
    CjOverlay overlay;
    int ov_focus;        /* the focused control of the panel */
    int opts_from_pause;
    const CjPage *pages; /* the message shown */
    int npages, page;
    char after_dialog[16]; /* scene to go to once it is read ("" none, "pause": back to the pause menu) */
    int nav_dir;         /* controller: the direction held, for auto-repeat */
    double nav_t;
    int hover;           /* the control under the mouse pointer (-1 none) */
    CjCrumbLook crumb[CJ_MAX_CRUMBLES][CJ_MAX_CELLS]; /* the crumbling blocks' looks */
} CjGame;

/* start: first level id (NULL: L1) */
void game_init(CjGame *g, const char *start);
/* One rendered frame: reads input, runs as many 1/120 s steps as dt covers. */
void game_frame(CjGame *g, const CjRawInput *raw, double dt);
void game_render(CjGame *g);
/* Loads a scene at once (restarting it if it is the current one): a level id, "title", "select" or "end". */
int  game_goto(CjGame *g, const char *id);
/* Goes to a scene through the iris (goto in game.js); at_x, at_y: where it closes, on screen (< 0: on him). */
void game_go(CjGame *g, const char *id, int restart, int fast, double at_x, double at_y);
/* Is id one of the playable levels (L1..L10, C1, C2)? */
int  game_is_level(const char *id);
void game_persist(CjGame *g);
/* The level after id in world 1's order, or NULL. */
const char *game_next_level(const char *id);

#endif
