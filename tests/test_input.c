#include <string.h>

#include "../src/game/input.h"
#include "test.h"

static CjRawInput raw(uint32_t keys, uint32_t pad, int connected) {
    CjRawInput r;
    memset(&r, 0, sizeof r);
    r.keys = keys; r.pad = pad; r.pad_connected = connected;
    return r;
}

static void keyboard_mapping(void) {
    CjInput in;
    CjRawInput r = raw(CJ_K_UP | CJ_K_ENTER, 0, 0);
    input_init(&in);
    input_feed(&in, &r);
    CHECK(in.held == (CJ_A_UP | CJ_A_JUMP | CJ_A_CONFIRM | CJ_A_SHOOT));
    CHECK(input_take(&in) == in.held);
    CHECK(input_take(&in) == 0);            /* a press is taken once */
    input_feed(&in, &r);                    /* still held: no new press */
    CHECK(input_take(&in) == 0);
    r = raw(CJ_K_ESC, 0, 0);
    input_feed(&in, &r);
    CHECK(input_take(&in) == (CJ_A_PAUSE | CJ_A_BACK));
}

static void press_between_steps_is_kept(void) {
    /* at 240 FPS a press and release can both happen before the next 120 Hz step */
    CjInput in;
    CjRawInput down = raw(CJ_K_SPACE, 0, 0), up = raw(0, 0, 0);
    input_init(&in);
    input_feed(&in, &down);
    input_feed(&in, &up);
    CHECK(in.held == 0);
    CHECK(input_take(&in) == CJ_A_JUMP);
}

static void first_pad_press_is_swallowed(void) {
    CjInput in;
    CjRawInput r = raw(0, 0, 1);
    input_init(&in);
    CHECK(input_feed(&in, &r) == CJ_IEV_NONE);       /* plugged in, nothing pressed */
    CHECK(in.device == CJ_DEV_KEYS);
    r = raw(0, CJ_P_SOUTH, 1);
    CHECK(input_feed(&in, &r) == CJ_IEV_PAD_READY);  /* "Controller ready" */
    CHECK(in.device == CJ_DEV_PAD);
    CHECK(in.held == 0 && input_take(&in) == 0);     /* that press does nothing else */
    r = raw(0, CJ_P_SOUTH | CJ_P_EAST, 1);
    input_feed(&in, &r);                             /* still swallowed until all is let go */
    CHECK(input_take(&in) == 0);
    r = raw(0, 0, 1);
    input_feed(&in, &r);
    r = raw(0, CJ_P_SOUTH, 1);
    CHECK(input_feed(&in, &r) == CJ_IEV_NONE);
    CHECK(input_take(&in) == CJ_A_JUMP);             /* the next press works */
}

static void pad_layout(void) {
    CjInput in;
    CjRawInput r = raw(0, 0, 1);
    input_init(&in);
    in.pad_seen = 1;
    r.pad = CJ_P_EAST | CJ_P_WEST | CJ_P_NORTH | CJ_P_START | CJ_P_BACK;
    input_feed(&in, &r);
    CHECK(in.held == (CJ_A_CONFIRM | CJ_A_JUMP_B | CJ_A_SHOOT | CJ_A_BACK | CJ_A_RESTART_RUN | CJ_A_PAUSE | CJ_A_SELECT));
    r = raw(0, 0, 1);
    r.lx = -0.44f; r.ly = 0.59f;                     /* under the stick thresholds */
    input_feed(&in, &r);
    CHECK(in.held == 0);
    r.lx = -0.46f; r.ly = 0.61f;
    input_feed(&in, &r);
    CHECK(in.held == (CJ_A_LEFT | CJ_A_DOWN));
}

static void cursor_and_disconnect(void) {
    CjInput in;
    CjRawInput r = raw(0, CJ_P_SOUTH, 1);
    input_init(&in);
    input_feed(&in, &r);
    CHECK(!input_cursor_visible(&in));
    r = raw(0, 0, 1);
    r.mouse_moved = 5;
    input_feed(&in, &r);
    CHECK(!input_cursor_visible(&in));               /* a nudge does not wake the mouse */
    r.mouse_moved = 8;
    input_feed(&in, &r);
    CHECK(input_cursor_visible(&in));                /* more than 12 px does */
    r = raw(0, 0, 0);
    CHECK(input_feed(&in, &r) == CJ_IEV_PAD_LOST);
    r = raw(0, CJ_P_EAST, 1);
    CHECK(input_feed(&in, &r) == CJ_IEV_PAD_READY);  /* plugged back: swallowed again */
}

int main(void) {
    keyboard_mapping();
    press_between_steps_is_kept();
    first_pad_press_is_swallowed();
    pad_layout();
    cursor_and_disconnect();
    return TEST_END();
}
