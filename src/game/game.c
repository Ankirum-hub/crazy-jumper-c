#include "game.h"

#include <stdio.h>
#include <string.h>

#include "cj.h"

#define TOAST_TIME 2.6f
#define BOX_SPEED 190.0f   /* PHYS.run */

static const char *ACTION_NAMES[CJ_A_COUNT] = {
    "Left", "Right", "Up", "Down", "Jump", "Confirm", "Shoot",
    "Back", "Pause", "Restart", "Select", "Options", "Mute", "Restart run",
};

void game_init(CjGame *g) {
    memset(g, 0, sizeof *g);
    input_init(&g->input);
    font_load(&g->font_display, "display");
    font_load(&g->font_text, "text");
    g->box_x = CJ_W / 2 - 10;
    g->box_y = 300;
}

static void toast(CjGame *g, const char *text) {
    g->toast = text;
    g->toast_t = 0;
}

static void step(CjGame *g, float dt) {
    uint32_t held = g->input.held, pressed = input_take(&g->input);
    int i;
    if (held & CJ_A_LEFT) g->box_x -= BOX_SPEED * dt;
    if (held & CJ_A_RIGHT) g->box_x += BOX_SPEED * dt;
    if (held & CJ_A_UP) g->box_y -= BOX_SPEED * dt;
    if (held & CJ_A_DOWN) g->box_y += BOX_SPEED * dt;
    if (g->box_x < 0) g->box_x = 0;
    if (g->box_x > CJ_W - 20) g->box_x = CJ_W - 20;
    if (g->box_y < 200) g->box_y = 200;
    if (g->box_y > CJ_H - 28) g->box_y = CJ_H - 28;
    for (i = 0; i < CJ_A_COUNT; i++) {
        if (pressed & (1u << i)) g->pressed_flash[i] = 0.3f;
        else if (g->pressed_flash[i] > 0) g->pressed_flash[i] -= dt;
    }
    g->time += dt;
    g->steps++;
}

void game_frame(CjGame *g, const CjRawInput *raw, double dt) {
    CjInputEvent ev = input_feed(&g->input, raw);
    if (ev == CJ_IEV_PAD_READY) toast(g, "Controller ready");
    else if (ev == CJ_IEV_PAD_LOST) toast(g, "Controller disconnected");
    if (dt < 0) dt = 0;
    if (dt > CJ_MAX_FRAME) dt = CJ_MAX_FRAME;
    if (g->toast) {
        g->toast_t += (float)dt;
        if (g->toast_t > TOAST_TIME) g->toast = NULL;
    }
    g->acc += dt;
    while (g->acc >= CJ_DT) {
        g->acc -= CJ_DT;
        step(g, (float)CJ_DT);
    }
}

static void fill(float x, float y, float w, float h, CjColor c) {
    CjRect r;
    r.x = x; r.y = y; r.w = w; r.h = h;
    plat_fill_rect(&r, c);
}

static void draw_toast(CjGame *g) {
    /* as drawn by game.js: dark pill at the top, white bold text, fades in and out */
    float k = g->toast_t, a = k * 5, tw;
    if (a > 1) a = 1;
    if ((TOAST_TIME - k) * 3 < a) a = (TOAST_TIME - k) * 3;
    if (a <= 0) return;
    tw = font_width(&g->font_text, g->toast, 13);
    fill(320 - tw / 2 - 16, 42, tw + 32, 28, CJ_RGBA(12, 16, 40, (int)(0.82f * a * 255)));
    font_draw(&g->font_text, g->toast, 320, 56.5f, 13, CJ_ALIGN_CENTER, CJ_RGBA(255, 255, 255, (int)(a * 255)));
}

void game_render(CjGame *g) {
    static const char *DEVICES[] = {"Keyboard", "Controller", "Mouse"};
    char buf[64];
    int i;
    plat_clear(CJ_RGBA(24, 30, 64, 255));
    font_draw(&g->font_display, "CRAZY JUMPER", 320, 40, 40, CJ_ALIGN_CENTER, CJ_RGBA(255, 214, 90, 255));
    font_draw(&g->font_text, "C port - step 1: window, loop and controls", 320, 84, 14, CJ_ALIGN_CENTER, CJ_RGBA(220, 228, 255, 255));
    snprintf(buf, sizeof buf, "Device: %s", DEVICES[g->input.device]);
    font_draw(&g->font_text, buf, 320, 108, 13, CJ_ALIGN_CENTER, CJ_RGBA(160, 175, 230, 255));
    for (i = 0; i < CJ_A_COUNT; i++) {
        float x = 24 + (i % 7) * 86, y = 132 + (i / 7) * 30;
        int on = (g->input.held >> i) & 1;
        float f = g->pressed_flash[i] > 0 ? g->pressed_flash[i] / 0.3f : 0;
        CjColor bg = on ? CJ_RGBA(255, 214, 90, 255) : CJ_RGBA(44, 52, 100, 255);
        fill(x, y, 80, 24, bg);
        if (f > 0) fill(x, y + 22, 80 * f, 2, CJ_RGBA(255, 255, 255, 255));
        font_draw(&g->font_text, ACTION_NAMES[i], x + 40, y + 12, 11, CJ_ALIGN_CENTER,
                  on ? CJ_RGBA(30, 24, 10, 255) : CJ_RGBA(220, 228, 255, 255));
    }
    fill(0, 198, CJ_W, 2, CJ_RGBA(70, 80, 140, 255));
    fill(g->box_x, g->box_y, 20, 28, CJ_RGBA(240, 200, 140, 255));
    snprintf(buf, sizeof buf, "%ld steps (%.2f s)", g->steps, g->time);
    font_draw(&g->font_text, buf, 632, 470, 11, CJ_ALIGN_RIGHT, CJ_RGBA(120, 135, 190, 255));
    if (g->toast) draw_toast(g);
}
