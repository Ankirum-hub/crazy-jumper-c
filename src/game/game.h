/* The game: state, fixed-step update and drawing. No SDL here. */
#ifndef CJ_GAME_H
#define CJ_GAME_H

#include "font.h"
#include "input.h"

typedef struct {
    CjInput input;
    CjFont font_display, font_text;
    double acc;          /* time not yet simulated */
    double time;         /* simulated time */
    long steps;          /* physics steps run */
    const char *toast;   /* short message at the top ("Controller ready") */
    float toast_t;
    int quit;
    /* step 1 test scene: a box moved by the controls */
    float box_x, box_y;
    uint32_t last_pressed;
    float pressed_flash[CJ_A_COUNT];
} CjGame;

void game_init(CjGame *g);
/* One rendered frame: reads input, runs as many 1/120 s steps as dt covers. */
void game_frame(CjGame *g, const CjRawInput *raw, double dt);
void game_render(CjGame *g);

#endif
