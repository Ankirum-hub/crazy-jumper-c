#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cj.h"

#define TOAST_TIME 2.6f
#define DEATH_TIME 0.8    /* step 2: a pause, then the level starts again (death scenes come in step 4) */
#define EXIT_TIME 0.55    /* as onExit in game.js */

static const char *LEVEL_ORDER[] = {"L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "L9", "L10"};
#define NLEVELS ((int)(sizeof LEVEL_ORDER / sizeof LEVEL_ORDER[0]))

const char *game_next_level(const char *id) {
    int i;
    for (i = 0; i + 1 < NLEVELS; i++)
        if (strcmp(LEVEL_ORDER[i], id) == 0) return LEVEL_ORDER[i + 1];
    return NULL;
}

static void toast(CjGame *g, const char *text) {
    g->toast = text;
    g->toast_t = 0;
}

static void message(CjGame *g, const char *text) {
    snprintf(g->message, sizeof g->message, "%s", text);
    g->message_t = 1.6;
}

int game_goto(CjGame *g, const char *level) {
    char id[16];
    snprintf(id, sizeof id, "%s", level); /* level may be g->level_id itself */
    if (!level_load(&g->def, id)) {
        message(g, "Level not found");
        return 0;
    }
    memcpy(g->level_id, id, sizeof id);
    world_init(&g->world, &g->def);
    g->loaded = 1;
    g->state = CJ_GS_PLAY;
    g->state_t = 0;
    g->next_id[0] = 0;
    return 1;
}

void game_init(CjGame *g, const char *start) {
    memset(g, 0, sizeof *g);
    input_init(&g->input);
    font_load(&g->font_display, "display");
    font_load(&g->font_text, "text");
    game_goto(g, start && *start ? start : "L1");
}

static const char *death_text(CjDeath c) {
    switch (c) {
    case CJ_DIE_FALL: return "Fell";
    case CJ_DIE_LAVA: return "Melted in the lava";
    case CJ_DIE_SPEAR: return "Speared";
    case CJ_DIE_PIT: return "The floor gave way";
    case CJ_DIE_STAKES: return "Impaled by stakes";
    case CJ_DIE_SPIKE: return "Impaled on the stake";
    default: return "Dead";
    }
}

static void on_exit(CjGame *g, const CjEvent *e) {
    const char *next = NULL;
    if (strcmp(e->kind, "next") == 0) {
        next = g->def.next[0] ? g->def.next : game_next_level(g->level_id);
        if (!next) next = "L1"; /* after L10 comes the ending (step 4) */
    } else {
        /* level 4's red path: the purple cemetery; level 7's wrong exit: the green one */
        next = strcmp(e->kind, "lose") == 0 ? "C1" : strcmp(e->kind, "bad") == 0 ? "C2" : "L5";
        message(g, strcmp(e->kind, "bad") == 0 ? "Bad choice" : "You died");
    }
    snprintf(g->next_id, sizeof g->next_id, "%s", next);
    g->state = CJ_GS_EXITING;
    g->state_t = 0;
}

static void step(CjGame *g, double dt) {
    uint32_t held = g->input.held, pressed = input_take(&g->input);
    g->time += dt;
    g->steps++;
    if (g->message_t > 0) g->message_t -= dt;
    if (!g->loaded) return;

    if (pressed & CJ_A_RESTART) { game_goto(g, g->level_id); return; }
    if (pressed & CJ_A_SELECT) { /* step 2 stand-in for the level selector: next level */
        const char *n = game_next_level(g->level_id);
        game_goto(g, n ? n : "L1");
        return;
    }

    if (g->state == CJ_GS_PLAY) {
        CjPlayInput in;
        CjEvents ev;
        int i;
        in.left = (held & CJ_A_LEFT) != 0;
        in.right = (held & CJ_A_RIGHT) != 0;
        in.jump_held = (held & CJ_A_JUMP) != 0;
        in.jump_pressed = (pressed & CJ_A_JUMP) != 0;
        in.down = (held & CJ_A_DOWN) != 0;
        world_step(&g->world, &in, dt, &ev);
        for (i = 0; i < ev.n; i++) {
            const CjEvent *e = &ev.ev[i];
            if (e->type == CJ_EV_DIE) {
                g->state = CJ_GS_DYING;
                g->state_t = 0;
                g->deaths++;
                message(g, death_text(e->cause));
                break;
            }
            if (e->type == CJ_EV_EXIT) { on_exit(g, e); break; }
        }
    } else {
        g->state_t += dt;
        if (g->state == CJ_GS_DYING && g->state_t >= DEATH_TIME) game_goto(g, g->level_id);
        else if (g->state == CJ_GS_EXITING && g->state_t >= EXIT_TIME) game_goto(g, g->next_id);
    }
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
        step(g, CJ_DT);
    }
}

/* ---------- drawing (placeholder shapes until the sprites of step 3) ---------- */

typedef struct { const char *name; CjColor sky_top, sky_bottom, top, body, edge; } Theme;
static const Theme THEMES[] = {
    {"sky", 0x3d95ffff, 0xd4f0ffff, 0x76d64eff, 0xad6c3bff, 0x3a2214ff},
    {"meadow", 0x55b3ffff, 0xeaf8ffff, 0x6fd14aff, 0xa8693aff, 0x382012ff},
    {"sunset", 0x36276aff, 0xffd393ff, 0xa6c64aff, 0xcf9459ff, 0x4a2716ff},
    {"night", 0x040a1dff, 0x1f3f73ff, 0x59b394ff, 0x5a6b91ff, 0x121a30ff},
    {"castle", 0x241010ff, 0x3a1a18ff, 0xa47c6bff, 0x74443bff, 0x1d0b09ff},
    {"choice", 0x1a0b1dff, 0x0c1026ff, 0x8a8a9aff, 0x4a4a5aff, 0x111118ff},
    {"picnic", 0x9a6a3bff, 0x7a4f2aff, 0xb08a5aff, 0x6a4a2aff, 0x2c1a0dff},
    {"grave", 0x0b0516ff, 0x74408fff, 0x8b63baff, 0x4a3f60ff, 0x140c1fff},
    {"graveGreen", 0x030c06ff, 0x3d7a3dff, 0x6fbf4fff, 0x3e5244ff, 0x0b170fff},
    {"hall", 0x3d2a2aff, 0x2a1c1cff, 0xc4283cff, 0xa39484ff, 0x2b201bff},
};

static const Theme *theme_of(const char *name) {
    size_t i;
    for (i = 0; i < sizeof THEMES / sizeof THEMES[0]; i++)
        if (strcmp(THEMES[i].name, name) == 0) return &THEMES[i];
    return &THEMES[0];
}

static void fill(double x, double y, double w, double h, CjColor c) {
    CjRect r;
    r.x = (float)x; r.y = (float)y; r.w = (float)w; r.h = (float)h;
    plat_fill_rect(&r, c);
}

static CjColor mix(CjColor a, CjColor b, double t) {
    int i;
    CjColor out = 0;
    for (i = 0; i < 4; i++) {
        int ca = (a >> (24 - 8 * i)) & 255, cb = (b >> (24 - 8 * i)) & 255;
        out |= (CjColor)(int)(ca + (cb - ca) * t + 0.5) << (24 - 8 * i);
    }
    return out;
}

static void draw_tiles(const CjGame *g, const Theme *th) {
    const CjWorld *w = &g->world;
    int tx, ty;
    for (ty = 0; ty < CJ_ROWS; ty++) {
        for (tx = 0; tx < w->cols; tx++) {
            int c = w->grid[ty * w->cols + tx];
            double x = tx * CJ_TILE, y = ty * CJ_TILE;
            int open_above = ty == 0 || !CJ_SOLID[w->grid[(ty - 1) * w->cols + tx] & 127];
            switch (c) {
            case '!': fill(x, y, 16, 16, 0xff6a1aff); fill(x, y, 16, 4, 0xffd23fff); break;
            case 'x': fill(x + 6, y, 4, 16, 0x9aa0b0ff); break;
            case 'T': fill(x + 4, y, 8, 16, 0x7a5230ff); break;
            case 'P': fill(x, y, 16, 16, th->body); fill(x, y, 16, 1, th->top); break;
            case 'g': fill(x, y, 16, 16, 0x3fd06aff); break;
            case 'R': fill(x, y, 16, 16, 0xb02a3aff); if (open_above) fill(x, y, 16, 4, 0xff6070ff); break;
            case 'B': fill(x, y, 16, 16, 0x2a4ab0ff); if (open_above) fill(x, y, 16, 4, 0x70a0ffff); break;
            case 'U': fill(x, y, 16, 16, 0x6b6f5aff); break;
            case 'K': case 'b': case 'S': case '#': case 'k':
                fill(x, y, 16, 16, th->body);
                if (open_above) fill(x, y, 16, 5, th->top);
                break;
            default: break;
            }
        }
    }
}

static void draw_exits(const CjGame *g) {
    int i;
    for (i = 0; i < g->world.nexits; i++) {
        const CjExit *e = &g->world.exits[i];
        fill(e->x + 4, e->y, 24, 32, 0x2a1a10ff);
        fill(e->x + 7, e->y + 3, 18, 29, strcmp(e->kind, "next") == 0 ? 0xffd25aff : 0xd8404aff);
    }
}

static void draw_player(const CjGame *g) {
    const CjPlayer *p = &g->world.player;
    double a = g->acc / CJ_DT, x = p->px + (p->x - p->px) * a, y = p->py + (p->y - p->py) * a;
    double eye = p->facing > 0 ? x + p->w - 7 : x + 3;
    if (g->state == CJ_GS_DYING) return;
    fill(x, y, p->w, p->h, 0xe9b98aff);     /* body */
    fill(x - 2, y - 2, p->w + 4, 8, 0xe8dcb0ff); /* sun helmet */
    fill(x, y + 16, p->w, p->h - 16, 0x6b4a2aff); /* trousers */
    fill(eye, y + 9, 3, 3, 0x1a1a1aff);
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
    const Theme *th = theme_of(g->loaded ? g->def.theme : "sky");
    int i;
    for (i = 0; i < 24; i++) fill(0, i * 20, CJ_W, 20, mix(th->sky_top, th->sky_bottom, i / 23.0));
    if (g->loaded) {
        char buf[64];
        draw_tiles(g, th);
        draw_exits(g);
        if (g->world.has_player) draw_player(g);
        font_draw(&g->font_display, g->def.name, 10, 14, 15, CJ_ALIGN_LEFT, 0xffffffe0);
        snprintf(buf, sizeof buf, "Deaths: %d", g->deaths);
        font_draw(&g->font_text, buf, 630, 14, 12, CJ_ALIGN_RIGHT, 0xffffffc0);
        if (g->state == CJ_GS_EXITING) fill(0, 0, CJ_W, CJ_H, CJ_RGBA(255, 255, 255, (int)(fmin(1, g->state_t / EXIT_TIME) * 200)));
    }
    if (g->message_t > 0) {
        double a = fmin(1, g->message_t * 3);
        font_draw(&g->font_display, g->message, 320, 240, 26, CJ_ALIGN_CENTER, CJ_RGBA(255, 255, 255, (int)(a * 255)));
    }
    if (g->toast) draw_toast(g);
}
