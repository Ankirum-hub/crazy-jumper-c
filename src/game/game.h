/* The game: state, fixed-step update and drawing. No SDL here. */
#ifndef CJ_GAME_H
#define CJ_GAME_H

#include "explorer.h"
#include "finale.h"
#include "font.h"
#include "fx.h"
#include "input.h"
#include "level.h"
#include "world.h"

typedef enum { CJ_GS_PLAY, CJ_GS_DYING, CJ_GS_EXITING, CJ_GS_ENDING } CjGameState;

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
    int deaths;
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
} CjGame;

/* start: first level id (NULL: L1) */
void game_init(CjGame *g, const char *start);
/* One rendered frame: reads input, runs as many 1/120 s steps as dt covers. */
void game_frame(CjGame *g, const CjRawInput *raw, double dt);
void game_render(CjGame *g);
/* Loads a level (restarting it if it is the current one). */
int  game_goto(CjGame *g, const char *id);
/* The level after id in world 1's order, or NULL. */
const char *game_next_level(const char *id);

#endif
