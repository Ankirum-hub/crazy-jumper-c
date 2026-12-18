#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cj.h"
#include "draw.h"
#include "render.h"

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
    vis_reset(&g->vis);
    fx_clear(&g->fx);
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
        static const CjColor SPARKS[] = {0xfff3b0ff, 0xffd23fff, 0xffffffff, 0x9fe8ffff};
        CjParticle *r;
        fx_sparks(&g->fx, e->x, e->y, 30, SPARKS, 4, 200, 0.8);
        if ((r = fx_spawn(&g->fx, FX_RING, e->x, e->y)) != NULL) { r->size = 60; r->life = 0.5; r->color = 0xffe9a0ff; }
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

/* the explorer's springs, his dust, and the level's own sparks and bubbles (animatePlayer, ambient) */
static void animate(CjGame *g, double dt) {
    const CjWorld *w = &g->world;
    const CjPlayer *p = &w->player;
    CjVis *v = &g->vis;
    int dir = p->vx > 0 ? 1 : p->vx < 0 ? -1 : 0, i, tx, ty;
    vis_step(v, p->on_ground, p->vx, dt);
    if (p->on_ground && dir && dir != v->last_dir && fabs(p->vx) > 60) fx_dust(&g->fx, p->x + p->w / 2, p->y + p->h, 4, 8, 0);
    if (dir) v->last_dir = dir;
    {   /* lava: bubbles and sparks from its surface, one random spot at a time */
        int tops[CJ_ROWS * CJ_MAX_COLS], n = 0;
        CjParticle *q;
        for (ty = 0; ty < CJ_ROWS; ty++)
            for (tx = 0; tx < w->cols; tx++)
                if (w->grid[ty * w->cols + tx] == '!' && (ty == 0 || w->grid[(ty - 1) * w->cols + tx] != '!')) tops[n++] = ty * w->cols + tx;
        if (n && cj_rand() < dt * 9) {
            int k = tops[(int)(cj_rand() * n) % n];
            if ((q = fx_spawn(&g->fx, FX_BUBBLE, (k % w->cols) * 16 + cj_rand() * 16, (k / w->cols) * 16 + 5)) != NULL) {
                q->life = 0.5 + cj_rand() * 0.4; q->size = 2 + cj_rand() * 2.5;
            }
        }
        if (n && cj_rand() < dt * 7) {
            int k = tops[(int)(cj_rand() * n) % n];
            if ((q = fx_spawn(&g->fx, FX_SPARK, (k % w->cols) * 16 + cj_rand() * 16, (k / w->cols) * 16 + 2)) != NULL) {
                q->vx = (cj_rand() - 0.5) * 20; q->vy = -30 - cj_rand() * 50; q->drag = 0.5;
                q->life = 1 + cj_rand(); q->size = 1 + cj_rand(); q->color = cj_rand() < 0.5 ? 0xffb347ff : 0xff6a2aff;
            }
        }
    }
    if (!w->alarm)
        for (i = 0; i < w->nexits; i++) {
            CjParticle *q;
            if (cj_rand() < dt * 3 && (q = fx_spawn(&g->fx, FX_SPARK, w->exits[i].x + 4 + cj_rand() * 24, w->exits[i].y + 6 + cj_rand() * 18)) != NULL) {
                q->vy = -14; q->life = 0.9; q->size = 0.9 + cj_rand(); q->color = 0xfff2b0ff;
            }
        }
    if (strcmp(g->def.theme, "night") == 0 && cj_rand() < dt * 2) { /* fireflies */
        CjParticle *q = fx_spawn(&g->fx, FX_SPARK, cj_rand() * 640, 200 + cj_rand() * 240);
        if (q) { q->vx = (cj_rand() - 0.5) * 16; q->vy = (cj_rand() - 0.5) * 16; q->life = 2.2; q->size = 1.1; q->color = 0xd8ff8aff; }
    }
}

static void step(CjGame *g, double dt) {
    uint32_t held = g->input.held, pressed = input_take(&g->input);
    g->time += dt;
    g->steps++;
    g->scene_t += dt;
    fx_update(&g->fx, dt);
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
            const CjPlayer *p = &g->world.player;
            if (e->type == CJ_EV_JUMP) { vis_jump(&g->vis); fx_dust(&g->fx, p->x + p->w / 2, p->y + p->h, 5, 10, 0); }
            else if (e->type == CJ_EV_LAND) {
                double k = fmin(1, e->v / PHYS_MAX_FALL);
                vis_land(&g->vis, e->v);
                if (k > 0.25) fx_dust(&g->fx, p->x + p->w / 2, p->y + p->h, 3 + (int)floor(9 * k + 0.5), 18, 0);
            } else if (e->type == CJ_EV_BONK) { vis_bonk(&g->vis); fx_dust(&g->fx, p->x + p->w / 2, p->y, 3, 8, 0); }
            if (e->type == CJ_EV_DIE) {
                g->state = CJ_GS_DYING;
                g->state_t = 0;
                g->deaths++;
                message(g, death_text(e->cause));
                break;
            }
            if (e->type == CJ_EV_EXIT) { on_exit(g, e); break; }
        }
        if (g->world.has_player) animate(g, dt);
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

/* ---------- drawing ---------- */

static void fill(double x, double y, double w, double h, CjColor c) { draw_rect(x, y, w, h, c); }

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
    plat_clear(0x000000ff);
    if (g->loaded) {
        CjScene sc;
        memset(&sc, 0, sizeof sc);
        sc.w = &g->world;
        sc.id = g->level_id;
        sc.t = g->scene_t;
        sc.a = g->state == CJ_GS_PLAY ? fmin(1, g->acc / CJ_DT) : 1;
        sc.vis = &g->vis;
        sc.fx = &g->fx;
        sc.draw_player = g->state != CJ_GS_DYING;
        sc.player_scale = g->state == CJ_GS_EXITING ? fmax(0, 1 - g->state_t * 2.2) : 1;
        render_level(&sc);
    }
    if (g->message_t > 0) {
        double a = fmin(1, g->message_t * 3);
        font_draw(&g->font_display, g->message, 320, 240, 26, CJ_ALIGN_CENTER, CJ_RGBA(255, 255, 255, (int)(a * 255)));
    }
    if (g->toast) draw_toast(g);
}
