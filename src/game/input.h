/* Input: turns raw keyboard and controller state into game actions.
 *
 * The platform fills a CjRawInput each frame. Keyboard keys arrive already
 * grouped (CJ_K_*), controller buttons by position (CJ_P_*: SOUTH is the
 * bottom face button whatever its label: Xbox A, PlayStation cross,
 * Nintendo B). */
#ifndef CJ_INPUT_H
#define CJ_INPUT_H

#include <stdint.h>

enum { /* keyboard groups */
    CJ_K_LEFT = 1 << 0,   /* Left arrow, A */
    CJ_K_RIGHT = 1 << 1,  /* Right arrow, D */
    CJ_K_UP = 1 << 2,     /* Up arrow, W */
    CJ_K_DOWN = 1 << 3,   /* Down arrow, S */
    CJ_K_SPACE = 1 << 4,
    CJ_K_ENTER = 1 << 5,  /* Enter, keypad Enter */
    CJ_K_ESC = 1 << 6,
    CJ_K_P = 1 << 7,
    CJ_K_R = 1 << 8,
    CJ_K_H = 1 << 9,
    CJ_K_O = 1 << 10,
    CJ_K_M = 1 << 11,
};

enum { /* controller buttons, by position */
    CJ_P_SOUTH = 1 << 0, CJ_P_EAST = 1 << 1, CJ_P_WEST = 1 << 2, CJ_P_NORTH = 1 << 3,
    CJ_P_START = 1 << 4, CJ_P_BACK = 1 << 5, CJ_P_LB = 1 << 6, CJ_P_RB = 1 << 7,
    CJ_P_DLEFT = 1 << 8, CJ_P_DRIGHT = 1 << 9, CJ_P_DUP = 1 << 10, CJ_P_DDOWN = 1 << 11,
};

enum { /* game actions */
    CJ_A_LEFT = 1 << 0, CJ_A_RIGHT = 1 << 1, CJ_A_UP = 1 << 2, CJ_A_DOWN = 1 << 3,
    CJ_A_JUMP = 1 << 4,
    CJ_A_CONFIRM = 1 << 5,     /* Enter, right face button */
    CJ_A_SHOOT = 1 << 6,       /* Enter, left face button (levels with the revolver) */
    CJ_A_BACK = 1 << 7,        /* Escape, left face button (menus) */
    CJ_A_PAUSE = 1 << 8,       /* Escape, P, START */
    CJ_A_RESTART = 1 << 9,     /* R */
    CJ_A_SELECT = 1 << 10,     /* H, SELECT: level selector */
    CJ_A_OPTIONS = 1 << 11,    /* O */
    CJ_A_MUTE = 1 << 12,       /* M */
    CJ_A_RESTART_RUN = 1 << 13, /* top face button: restart the speedrun */
    CJ_A_JUMP_B = 1 << 14      /* right face button: jumps too in the levels (not on the menu screens) */
};
#define CJ_A_COUNT 15

typedef enum { CJ_DEV_KEYS, CJ_DEV_PAD, CJ_DEV_MOUSE } CjDevice;

typedef enum { CJ_IEV_NONE, CJ_IEV_PAD_READY, CJ_IEV_PAD_LOST } CjInputEvent;

typedef struct {
    uint32_t keys;      /* CJ_K_* held */
    uint32_t pad;       /* CJ_P_* held */
    float lx, ly;       /* left stick, -1..1 */
    int pad_connected;  /* a controller is plugged in */
    float mouse_moved;  /* mouse travel this frame, in window pixels */
    float mouse_x, mouse_y; /* pointer, in logical pixels */
    int mouse_in;       /* the pointer is over the window */
    int mouse_down;     /* left button held */
    int mouse_clicked;  /* left button pressed this frame */
} CjRawInput;

typedef struct {
    uint32_t held;      /* CJ_A_* held now */
    uint32_t pending;   /* CJ_A_* pressed since the last input_take */
    CjDevice device;    /* last device used */
    int pad_seen;       /* the first controller press was made */
    int pad_swallow;    /* that first press is still held: ignore it */
    int pad_was_connected;
    uint32_t prev_keys, prev_pad_actions;
    float mouse_wake;   /* mouse travel while on the controller */
    /* for the menus, once per rendered frame: */
    uint32_t key_hit;   /* CJ_K_* pressed this frame */
    uint32_t pad_hit;   /* CJ_P_* pressed this frame (the stick counts as the D-pad) */
    uint32_t pad_dirs;  /* CJ_P_D* held, stick included */
    float mx, my;       /* pointer */
    int mouse_in, mouse_down, click;
    uint32_t prev_pad;
} CjInput;

void input_init(CjInput *in);
/* Called once per rendered frame. Returns an event for a toast, if any. */
CjInputEvent input_feed(CjInput *in, const CjRawInput *raw);
/* Called once per physics step: the presses waiting since the last step. */
uint32_t input_take(CjInput *in);
/* The mouse pointer is shown unless the controller is in use. */
int input_cursor_visible(const CjInput *in);

#endif
