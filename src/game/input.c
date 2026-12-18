#include "input.h"

#include <string.h>

#define STICK_X 0.45f   /* thresholds of the web game (pollPad) */
#define STICK_Y 0.6f
#define MOUSE_WAKE 12.0f

void input_init(CjInput *in) {
    memset(in, 0, sizeof *in);
    in->device = CJ_DEV_KEYS;
}

static uint32_t key_actions(uint32_t k) {
    uint32_t a = 0;
    if (k & CJ_K_LEFT) a |= CJ_A_LEFT;
    if (k & CJ_K_RIGHT) a |= CJ_A_RIGHT;
    if (k & CJ_K_UP) a |= CJ_A_UP | CJ_A_JUMP;
    if (k & CJ_K_DOWN) a |= CJ_A_DOWN;
    if (k & CJ_K_SPACE) a |= CJ_A_JUMP;
    if (k & CJ_K_ENTER) a |= CJ_A_CONFIRM | CJ_A_SHOOT;
    if (k & CJ_K_ESC) a |= CJ_A_PAUSE | CJ_A_BACK;
    if (k & CJ_K_P) a |= CJ_A_PAUSE;
    if (k & CJ_K_R) a |= CJ_A_RESTART;
    if (k & CJ_K_H) a |= CJ_A_SELECT;
    if (k & CJ_K_O) a |= CJ_A_OPTIONS;
    if (k & CJ_K_M) a |= CJ_A_MUTE;
    return a;
}

static uint32_t pad_actions(const CjRawInput *r) {
    uint32_t p = r->pad, a = 0;
    if ((p & CJ_P_DLEFT) || r->lx < -STICK_X) a |= CJ_A_LEFT;
    if ((p & CJ_P_DRIGHT) || r->lx > STICK_X) a |= CJ_A_RIGHT;
    if ((p & CJ_P_DUP) || r->ly < -STICK_Y) a |= CJ_A_UP;
    if ((p & CJ_P_DDOWN) || r->ly > STICK_Y) a |= CJ_A_DOWN;
    if (p & CJ_P_SOUTH) a |= CJ_A_JUMP;
    if (p & CJ_P_EAST) a |= CJ_A_CONFIRM | CJ_A_JUMP_B;
    if (p & CJ_P_WEST) a |= CJ_A_SHOOT | CJ_A_BACK;
    if (p & CJ_P_NORTH) a |= CJ_A_RESTART_RUN;
    if (p & CJ_P_START) a |= CJ_A_PAUSE;
    if (p & CJ_P_BACK) a |= CJ_A_SELECT;
    return a;
}

CjInputEvent input_feed(CjInput *in, const CjRawInput *raw) {
    CjInputEvent ev = CJ_IEV_NONE;
    uint32_t ka = key_actions(raw->keys), pa = 0;

    if (!raw->pad_connected) {
        if (in->pad_was_connected) {
            ev = CJ_IEV_PAD_LOST;
            if (in->device == CJ_DEV_PAD) in->device = CJ_DEV_KEYS;
        }
        in->pad_seen = in->pad_swallow = 0;
        in->prev_pad_actions = 0;
    } else {
        pa = pad_actions(raw);
        if (!in->pad_seen && pa) {
            /* a controller shows up with its first press: that press only switches to it */
            in->pad_seen = in->pad_swallow = 1;
            in->device = CJ_DEV_PAD;
            in->mouse_wake = 0;
            ev = CJ_IEV_PAD_READY;
        }
        if (in->pad_swallow) {
            if (pa) pa = 0; else in->pad_swallow = 0;
        }
        if (pa) { in->device = CJ_DEV_PAD; in->mouse_wake = 0; }
    }
    in->pad_was_connected = raw->pad_connected;

    if (raw->keys & ~in->prev_keys) in->device = CJ_DEV_KEYS;
    if (in->device == CJ_DEV_PAD && raw->mouse_moved > 0) {
        in->mouse_wake += raw->mouse_moved;
        if (in->mouse_wake >= MOUSE_WAKE) in->device = CJ_DEV_MOUSE;
    }

    {
        uint32_t held = ka | pa;
        uint32_t prev = key_actions(in->prev_keys) | in->prev_pad_actions;
        in->pending |= held & ~prev;
        in->held = held;
    }
    {   /* raw presses for the menus; the stick works as the D-pad */
        uint32_t pd = raw->pad_connected ? raw->pad : 0;
        if (raw->lx < -STICK_X) pd |= CJ_P_DLEFT;
        if (raw->lx > STICK_X) pd |= CJ_P_DRIGHT;
        if (raw->ly < -STICK_Y) pd |= CJ_P_DUP;
        if (raw->ly > STICK_Y) pd |= CJ_P_DDOWN;
        in->key_hit = raw->keys & ~in->prev_keys;
        in->pad_hit = in->pad_swallow || ev == CJ_IEV_PAD_READY ? 0 : pd & ~in->prev_pad;
        in->pad_dirs = pd & (CJ_P_DLEFT | CJ_P_DRIGHT | CJ_P_DUP | CJ_P_DDOWN);
        in->prev_pad = pd;
        in->mx = raw->mouse_x; in->my = raw->mouse_y;
        in->mouse_in = raw->mouse_in; in->mouse_down = raw->mouse_down;
        in->click = raw->mouse_clicked;
        if (in->click) in->device = CJ_DEV_MOUSE;
    }
    in->prev_keys = raw->keys;
    in->prev_pad_actions = pa;
    return ev;
}

uint32_t input_take(CjInput *in) {
    uint32_t p = in->pending;
    in->pending = 0;
    return p;
}

int input_cursor_visible(const CjInput *in) { return in->device != CJ_DEV_PAD; }
