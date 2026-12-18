#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cj.h"
#include "draw.h"
#include "menu.h"
#include "render.h"
#include "sfx.h"
#include "sprite.h"

#define TOAST_TIME 2.6f
#define DEATH_TIME 0.85   /* die() in game.js: the burst, then the level again (the special death scenes: step 4b) */
#define EXIT_TIME 0.55    /* as onExit in game.js */

static const char *LEVEL_ORDER[] = {"L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "L9", "L10", "D1", "D2"}; /* world 2: being ported */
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

int game_is_level(const char *id) {
    int i;
    for (i = 0; i < NLEVELS; i++)
        if (strcmp(LEVEL_ORDER[i], id) == 0) return 1;
    return strcmp(id, "C1") == 0 || strcmp(id, "C2") == 0;
}

void game_persist(CjGame *g) { save_store(&g->save); }

int game_goto(CjGame *g, const char *level) {
    char id[16];
    int i;
    snprintf(id, sizeof id, "%s", level); /* level may be g->level_id itself */
    if (strcmp(id, "select") == 0) { /* the level selector: no level behind it */
        for (i = 0; i < NLEVELS; i++) if (strcmp(LEVEL_ORDER[i], g->level_id) == 0) break;
        g->focus = i < NLEVELS ? i : 0;
        g->loaded = 0;
    } else {
        if (!level_load(&g->def, id)) {
            message(g, "Level not found");
            return 0;
        }
        world_init(&g->world, &g->def);
        g->loaded = 1;
        g->focus = 0;
    }
    g->screen = strcmp(id, "select") == 0 ? CJ_SC_SELECT : strcmp(id, "title") == 0 ? CJ_SC_TITLE
              : strcmp(id, "end") == 0 ? CJ_SC_END : CJ_SC_LEVEL;
    memcpy(g->level_id, id, sizeof id);
    vis_reset(&g->vis);
    fx_clear(&g->fx);
    g->count = 0; g->alarm_eek = g->alarm_suited = g->bunker_shut = 0;
    sfx_stop_alarm();
    memset(&g->fin, 0, sizeof g->fin);
    memset(&g->dx, 0, sizeof g->dx);
    g->state = CJ_GS_PLAY;
    g->state_t = 0;
    g->next_id[0] = 0;
    g->card_t = -1;
    g->skip = 0;
    g->shake = g->flash = 0;
    g->acc = 0;
    return 1;
}

void game_go(CjGame *g, const char *id, int restart, int fast, double at_x, double at_y) {
    CjIris *ir = &g->iris;
    if (ir->phase == 1) return;
    if (at_x < 0) {
        const CjPlayer *p = &g->world.player;
        int on = g->loaded && g->world.has_player;
        at_x = on ? p->x + p->w / 2 : 320;
        at_y = on ? p->y + p->h / 2 : 240;
    }
    if (g->loaded && g->world.cam.on) at_x -= g->world.cam.x; /* wide levels: the iris is on screen */
    if (g->state == CJ_GS_PLAY || g->state == CJ_GS_INTRO) g->state = CJ_GS_FROZEN, g->frozen_kind[0] = 0;
    ir->phase = 1; ir->t = 0; ir->dur = fast ? 0.26 : 0.42; ir->x = at_x; ir->y = at_y;
    snprintf(ir->next, sizeof ir->next, "%s", id);
    ir->restart = restart;
    ir->pages = NULL; ir->npages = 0;
}

static int fx_solid(const void *w, int tx, int ty) { return solid_at((const CjWorld *)w, tx, ty); }

void game_init(CjGame *g, const char *start) {
    memset(g, 0, sizeof *g);
    input_init(&g->input);
    save_load(&g->save);
    plat_set_fullscreen(g->save.fullscreen);
    font_load(&g->font_display, "display");
    font_load(&g->font_text, "text");
    g->font_text.fallback = &g->font_display; /* its arrows */
    fx_set_font(&g->font_display);
    g->fx.solid = fx_solid; g->fx.solid_ctx = &g->world; /* blood stains the ground */
    g->hover = -1;
    sfx_init();
    sfx_settings(g->save.muted, g->save.volume);
    game_goto(g, start && *start ? start : "title");
}

static void text_part(CjGame *g, const char *text, double x, double y, double vy, double life, double size, CjColor col) {
    CjParticle *q = fx_spawn(&g->fx, FX_TEXT, x, y);
    if (!q) return;
    snprintf(q->text, sizeof q->text, "%s", text);
    q->vy = vy; q->drag = 3; q->life = life; q->size = size; q->color = col;
}

/* the flash and shake a death scene asks for */
static void take_dx(CjGame *g) {
    if (g->dx.flash > 0) { g->flash = fmax(g->flash, g->dx.flash); g->flash_col = g->dx.flash_col; g->dx.flash = 0; }
    if (g->dx.shake > 0) { g->shake = fmax(g->shake, g->dx.shake); g->dx.shake = 0; }
}

/* a crumbling platform (startCrumbleFx, endCrumbleFx): it cracks; then each block breaks into four chunks that tumble */
static void crumble_start(CjGame *g, int ci) {
    static CjWorld w0; /* the level as it was drawn before they went */
    const CjWorld *w = &w0;
    const CjCrumble *c = &g->world.crumbles[ci];
    int i, j, k;
    w0 = g->world;
    for (i = 0; i < c->n; i++) w0.grid[c->cells[i][1] * w0.cols + c->cells[i][0]] = (unsigned char)c->code;
    for (i = 0; i < c->n; i++) {
        int tx = c->cells[i][0], ty = c->cells[i][1], mine = 0, up;
        for (k = 0; k < c->n; k++) if (c->cells[k][0] == tx && c->cells[k][1] == ty - 1) mine = 1;
        up = tile_code(w, tx, ty - 1);
        g->crumb[ci][i].spr = render_tile_sprite(w, g->def.theme, tx, ty, &g->crumb[ci][i].tint);
        g->crumb[ci][i].top = !mine && !CJ_VIS[up & 127];
        { /* one jagged crack per block, drawn while it shakes */
            int v = cj_rand() < 0.5;
            for (k = 0; k <= 4; k++) {
                double q = k / 4.0, *p = &g->crumb[ci][i].crack[k * 2];
                p[0] = v ? tx * 16 + 5 + cj_rand() * 6 : tx * 16 + q * 16;
                p[1] = v ? ty * 16 + q * 16 : ty * 16 + 5 + cj_rand() * 6;
            }
        }
        for (j = 0; j < 2; j++) {
            CjParticle *q = fx_spawn(&g->fx, FX_DOT, tx * 16 + 2 + cj_rand() * 12, ty * 16 + 15);
            if (q) { q->vy = 30 + cj_rand() * 40; q->g = 700; q->life = 0.45; q->size = 0.8 + cj_rand() * 0.7; q->color = 0x463c50f2; }
        }
    }
    sfx_play("crack");
    if (g->save.rumble) plat_rumble(0.2f, 0.35f, 110);
}
static double ground_below(const CjWorld *w, double x0, double x1, double y) {
    int ty, tx;
    for (ty = (int)floor(y / 16); ty < CJ_ROWS; ty++)
        for (tx = (int)floor(x0 / 16); tx <= (int)floor(x1 / 16); tx++)
            if (solid_at(w, tx, ty)) return ty * 16;
    return -1;
}
static void crumble_end(CjGame *g, int ci) {
    const CjWorld *w = &g->world;
    const CjCrumble *c = &w->crumbles[ci];
    int i, j;
    sfx_play("crumble");
    if (g->save.rumble) plat_rumble(0.55f, 0.45f, 220);
    g->shake = fmax(g->shake, 2.6);
    for (i = 0; i < c->n; i++) {
        int tx = c->cells[i][0], ty = c->cells[i][1], top = g->crumb[ci][i].top;
        CjSprite *sp = g->crumb[ci][i].spr;
        double fl = ground_below(w, tx * 16 + 2, tx * 16 + 14, ty * 16 + 16);
        for (j = 0; j < 4 && sp; j++) {
            int qx = (j % 2) * 8, qy = j < 2 ? 0 : 8, lip = top && qy == 0 ? 6 : 0;
            double sx = tx * 16 + qx, sy = ty * 16 + qy - lip, sh = 8 + lip;
            double u = sx - (tx * 16 + sp->ox), v = sy - (ty * 16 + sp->oy);
            CjParticle *q;
            if (v < 0) { sh += v; sy -= v; v = 0; } /* no lip drawn above this block */
            if (!(q = fx_spawn(&g->fx, FX_CHUNK, sx + 4, sy + sh / 2))) break;
            q->img = sp; q->u = u; q->v = v; q->uw = 8; q->vh = sh; q->color = g->crumb[ci][i].tint;
            q->vx = (qx ? 1 : -1) * (12 + cj_rand() * 40); q->vy = -25 - cj_rand() * 45 + qy * 4; q->g = 980; q->drag = 0.2;
            q->vr = (cj_rand() - 0.5) * 10; q->life = 1.1 + cj_rand() * 0.4; q->floor = fl >= 0 ? fl - 4 : 0;
        }
        fx_dust(&g->fx, tx * 16 + 8, ty * 16 + 10, 3, 14, 0xcec6daff);
    }
}

/* the explorer bursts into pieces (die() in game.js); a death by the boss sends him back to level 9 */
static void die(CjGame *g, const CjEvent *e) {
    static const CjColor PIECES[] = {0xe6c27cff, 0xf7c79dff, 0xe8483aff, 0x6e4627ff, 0xfbf3dcff, 0x995a2dff};
    static const CjColor HOT[] = {0xffb347ff, 0xff6a2aff, 0xffe08aff}, WHITE[] = {0xffffffff, 0xffe08aff, 0xff8a8aff};
    CjPlayer *p = &g->world.player;
    double cx = p->x + p->w / 2, cy = p->y + p->h / 2;
    CjParticle *q;
    int i;
    g->state = CJ_GS_DYING;
    g->state_t = 0;
    g->save.deaths++;
    game_persist(g);
    sfx_stop_alarm();
    snprintf(g->next_id, sizeof g->next_id, "%s", e && e->cause == CJ_DIE_BOSS ? "L9" : g->level_id);
    if (dx_start(&g->dx, &g->world, &g->fx, e, g->save.rumble)) { take_dx(g); return; } /* a scene of its own */
    sfx_play("die");
    if (g->save.rumble) plat_rumble(0.9f, 0.7f, 320);
    for (i = 0; i < 26; i++) {
        double a = cj_rand() * CJ_TAU, v = 80 + cj_rand() * 230;
        if (!(q = fx_spawn(&g->fx, FX_PIECE, cx, cy))) break;
        q->vx = cos(a) * v; q->vy = sin(a) * v - 120; q->g = 700; q->drag = 1; q->vr = (cj_rand() - 0.5) * 20;
        q->life = 0.8 + cj_rand() * 0.5; q->size = 3 + cj_rand() * 3.5; q->color = PIECES[i % 6];
    }
    fx_sparks(&g->fx, cx, cy, 16, e && e->cause == CJ_DIE_TILE ? HOT : WHITE, 3, 220, 0.6);
    if ((q = fx_spawn(&g->fx, FX_RING, cx, cy)) != NULL) { q->size = 46; q->life = 0.45; q->color = 0xffffffff; }
    g->flash = 0.7; g->flash_col = 0xff3c28ff; g->shake = 7;
    p->dead = 1;
}

/* level 2: the red lever. The siren wails for 10 s while he can still run about; a bunker rises over the exit */
static void start_countdown(CjGame *g, const CjEvent *e) {
    static const CjColor RED[] = {0xff6a5aff, 0xffffffff};
    const CjPlayer *p = &g->world.player;
    fx_sparks(&g->fx, e->x, e->y - 20, 12, RED, 2, 160, 0.4);
    text_part(g, "!", p->x + p->w / 2 + 2, p->y - 12, -50, 0.8, 26, 0xff3b3bff);
    g->count = (int)ceil(ALARM_TIME);
    sfx_play("lever");
    sfx_play("grind");
    sfx_alarm(0);
    if (g->save.rumble) plat_rumble(0.25f, 0.5f, 220);
}

/* the ghost goes "!" and gets into its hazmat suit; the bunker comes up out of the ground */
static void alarm_tick(CjGame *g, double dt) {
    CjWorld *w = &g->world;
    double t = w->alarm_t;
    int i, n;
    if (!g->alarm_eek && t >= 0.15) {
        g->alarm_eek = 1;
        for (i = 0; i < w->nghosts; i++) text_part(g, "!", w->ghosts[i].x + 17, w->ghosts[i].y - 6, -45, 0.7, 20, 0xff3b3bff);
    }
    if (!g->alarm_suited && t >= 0.7) {
        g->alarm_suited = 1;
        sfx_play("suitup");
        for (i = 0; i < w->nghosts; i++) {
            CjParticle *q;
            fx_dust(&g->fx, w->ghosts[i].x + 16, w->ghosts[i].y + 17, 12, 20, 0xffffffff);
            if ((q = fx_spawn(&g->fx, FX_RING, w->ghosts[i].x + 16, w->ghosts[i].y + 17)) != NULL) { q->size = 30; q->life = 0.35; q->color = 0xffe14aff; }
        }
    }
    sfx_alarm(t); /* (again after a pause) */
    n = (int)ceil(ALARM_TIME - t);
    if (n != g->count) { g->count = n; if (g->save.rumble) plat_rumble(0.15f, 0.25f, 90); }
    if (w->has_bunker && t < 0.5 && cj_rand() < dt * 40) {
        CjParticle *q = fx_spawn(&g->fx, FX_DUST, w->bunker_x - 6 + cj_rand() * 38, w->bunker_y + 31);
        if (q) { q->vx = (cj_rand() - 0.5) * 60; q->vy = -10 - cj_rand() * 25; q->drag = 3; q->life = 0.5; q->size = 2.5 + cj_rand() * 2; q->color = 0xe6dccdff; }
    }
    if (w->has_bunker && !g->bunker_shut && t >= 0.5) {
        g->bunker_shut = 1;
        sfx_play("clunk");
        if (g->save.rumble) plat_rumble(0.5f, 0.3f, 140);
        g->shake = fmax(g->shake, 2);
        fx_dust(&g->fx, w->bunker_x + 13, w->bunker_y + 31, 10, 40, 0xe6dccdff);
    }
}

/* level 10's opening: the boss thrusts his fork straight up */
static void on_thrust(CjGame *g, const CjEvent *e) {
    static const CjColor COLS[] = {0xffffffff, 0xfff2b0ff, 0xffd23fff};
    CjParticle *q;
    int i;
    g->shake = fmax(g->shake, 6);
    sfx_play("thrust");
    if (g->save.rumble) plat_rumble(0.75f, 0.6f, 260);
    fx_sparks(&g->fx, e->x, e->y, 18, COLS, 3, 260, 0.45);
    if ((q = fx_spawn(&g->fx, FX_RING, e->x, e->y)) != NULL) { q->size = 56; q->life = 0.4; q->color = 0xffffffff; }
    for (i = 0; i < 5; i++) {
        if (!(q = fx_spawn(&g->fx, FX_DUST, e->x + (cj_rand() - 0.5) * 30, e->y + 6))) break;
        q->vx = (cj_rand() - 0.5) * 60; q->vy = -20 - cj_rand() * 30; q->drag = 3; q->life = 0.5; q->size = 2.5 + cj_rand() * 2;
    }
    fx_dust(&g->fx, e->fx, e->fy, 14, 120, 0xf0d7beff);
}

static void on_exit(CjGame *g, const CjEvent *e) {
    const char *next = NULL;
    if (strcmp(e->kind, "next") == 0) {
        static const CjColor SPARKS[] = {0xfff3b0ff, 0xffd23fff, 0xffffffff, 0x9fe8ffff};
        CjParticle *r;
        save_set_done(&g->save, g->level_id);
        game_persist(g);
        sfx_play("exit");
        if (g->save.rumble) plat_rumble(0, 0.4f, 120);
        fx_sparks(&g->fx, e->x, e->y, 30, SPARKS, 4, 200, 0.8);
        if ((r = fx_spawn(&g->fx, FX_RING, e->x, e->y)) != NULL) { r->size = 60; r->life = 0.5; r->color = 0xffe9a0ff; }
        next = g->def.next[0] ? g->def.next : game_next_level(g->level_id);
        if (!next) next = "end";
        g->state = CJ_GS_EXITING;
        g->exit_x = e->x; g->exit_y = e->y;
    } else {
        /* level 4's red path: the purple cemetery; level 7's wrong exit: the green one; "fail": back to level 5 */
        next = strcmp(e->kind, "lose") == 0 ? "C1" : strcmp(e->kind, "bad") == 0 ? "C2" : "L5";
        snprintf(g->frozen_kind, sizeof g->frozen_kind, "%s", e->kind);
        sfx_play("fail");
        g->frozen_t = 0;
        g->state = CJ_GS_FROZEN;
    }
    snprintf(g->next_id, sizeof g->next_id, "%s", next);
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
    g->shake *= exp(-dt * 9);
    if (g->shake < 0.05) g->shake = 0;
    g->flash = fmax(0, g->flash - dt * 2.2);
    if (g->card_t >= 0) {
        if (g->state != CJ_GS_INTRO || g->card_t < 0.9) g->card_t += dt;
        if (g->card_t > 1.7) g->card_t = -1;
    }
    if (!g->loaded || g->iris.phase == 1) return;

    if (g->state == CJ_GS_INTRO) { /* the title card: the level waits under it (skipped by any key) */
        if (g->card_t >= 0.9 || g->skip) { g->state = CJ_GS_PLAY; g->skip = 0; }
        else return;
    }

    if (g->state == CJ_GS_PLAY) {
        CjPlayInput in;
        CjEvents ev;
        int i;
        in.left = (held & CJ_A_LEFT) != 0;
        in.right = (held & CJ_A_RIGHT) != 0;
        uint32_t jmask = g->screen == CJ_SC_LEVEL ? CJ_A_JUMP | CJ_A_JUMP_B : CJ_A_JUMP; /* the right face button jumps too, but confirms on the menu screens */
        in.jump_held = (held & jmask) != 0;
        in.jump_pressed = (pressed & jmask) != 0;
        in.down = (held & CJ_A_DOWN) != 0;
        world_step(&g->world, &in, dt, &ev);
        for (i = 0; i < ev.n; i++) {
            const CjEvent *e = &ev.ev[i];
            const CjPlayer *p = &g->world.player;
            if (e->type == CJ_EV_JUMP) { vis_jump(&g->vis); fx_dust(&g->fx, p->x + p->w / 2, p->y + p->h, 5, 10, 0); sfx_play("jump"); }
            else if (e->type == CJ_EV_LAND) {
                double k = fmin(1, e->v / PHYS_MAX_FALL);
                vis_land(&g->vis, e->v);
                if (k > 0.25) { fx_dust(&g->fx, p->x + p->w / 2, p->y + p->h, 3 + (int)floor(9 * k + 0.5), 18, 0); sfx_play_k("land", k); }
                if (k > 0.6 && g->save.rumble) plat_rumble(0.15f, 0.3f, 70);
            } else if (e->type == CJ_EV_BONK) { vis_bonk(&g->vis); fx_dust(&g->fx, p->x + p->w / 2, p->y, 3, 8, 0); sfx_play("bonk"); }
            else if (e->type == CJ_EV_RICOCHET) {
                static const CjColor C[] = {0xffd08aff, 0xff8a3aff};
                fx_sparks(&g->fx, e->x, e->y, 6, C, 2, 120, 0.3);
            } else if (e->type == CJ_EV_STOMP) {
                g->shake = fmax(g->shake, 2.6); fx_dust(&g->fx, e->x, e->y, 7, 30, 0xf0d7beff); sfx_play("stomp");
                if (g->save.rumble) plat_rumble(0.18f, 0, 90);
            } else if (e->type == CJ_EV_GROWL) {
                g->shake = fmax(g->shake, 2); sfx_play("growl");
                if (g->save.rumble) plat_rumble(0.35f, 0.1f, 420);
            }
            else if (e->type == CJ_EV_LAUGH) sfx_play("evil");
            else if (e->type == CJ_EV_CRUMBLE && e->crumble >= 0) crumble_start(g, e->crumble);
            else if (e->type == CJ_EV_CRUMBLED && e->crumble >= 0) crumble_end(g, e->crumble);
            else if (e->type == CJ_EV_ROLLTURN) { sfx_play("rollturn"); fx_dust(&g->fx, e->x, e->y, 5, 16, 0xfae1afff); }
            else if (e->type == CJ_EV_BAT_WAKE) { sfx_play("flap"); sfx_play("screech"); }
            else if (e->type == CJ_EV_BAT_WARN) sfx_play("screech");
            else if (e->type == CJ_EV_BAT_DIVE) { sfx_play("swoosh"); sfx_play("flap"); }
            else if (e->type == CJ_EV_THRUST) on_thrust(g, e);
            else if (e->type == CJ_EV_LEVER) start_countdown(g, e);
            else if (e->type == CJ_EV_VALVE) { finale_start(&g->fin, &g->world); if (g->save.rumble) plat_rumble(0.4f, 0.3f, 200); }
            if (e->type == CJ_EV_PRINCESS) { /* the rescue: he sweeps her up (then world 2's story, not in the prototype) */
                save_set_done(&g->save, "L10");
                game_persist(g);
                sfx_play("win");
                finale_carry(&g->fin, &g->world, &g->fx);
                g->state = CJ_GS_ENDING;
                g->state_t = 0;
                break;
            }
            if (e->type == CJ_EV_DIE) { die(g, e); break; }
            if (e->type == CJ_EV_NUKE) { CjEvent n = *e; n.cause = CJ_DIE_NUKE; die(g, &n); break; } /* the blast */
            if (e->type == CJ_EV_EXIT) { on_exit(g, e); break; }
        }
        if (g->state == CJ_GS_PLAY && g->world.alarm && !g->world.alarm_done) alarm_tick(g, dt);
        if (g->state == CJ_GS_PLAY && g->fin.active) {
            finale_update(&g->fin, &g->world, &g->fx, dt);
            if (g->fin.shake > 0) { g->shake = fmax(g->shake, g->fin.shake); g->fin.shake = 0; }
        }
        if (g->world.has_player) animate(g, dt);
    } else {
        g->state_t += dt;
        if (g->state == CJ_GS_DYING && g->dx.kind != DX_NONE) { /* the scene, then the level again */
            dx_update(&g->dx, &g->world, &g->fx, dt);
            take_dx(g);
            if (g->dx.done && !g->iris.phase) game_go(g, g->dx.to_l9 ? "L9" : g->level_id, !g->dx.to_l9, 1, g->dx.at_x, g->dx.at_y);
        } else if (g->state == CJ_GS_DYING && g->state_t >= DEATH_TIME && !g->iris.phase) { /* the world stands still meanwhile */
            const CjPlayer *p = &g->world.player;
            game_go(g, g->next_id, strcmp(g->next_id, g->level_id) == 0, 1, p->x + p->w / 2, p->y + p->h / 2);
        } else if (g->state == CJ_GS_ENDING) {
            finale_update(&g->fin, &g->world, &g->fx, dt);
            if (finale_done(&g->fin) && g->overlay == CJ_OV_NONE && !g->iris.phase) game_go(g, "D1", 0, 0, 320, 300); /* on to world 2 (its kidnapping cutscene: later, as a speedrun skips it) */
        } else if (g->state == CJ_GS_EXITING && g->state_t >= EXIT_TIME && !g->iris.phase) {
            game_go(g, g->next_id, 0, 0, g->exit_x, g->exit_y);
            if (strcmp(g->next_id, "L4") == 0) menu_story_l4(g);
        } else if (g->state == CJ_GS_FROZEN && g->frozen_kind[0] && g->state_t >= 0.25 && g->overlay == CJ_OV_NONE) {
            menu_wrong_exit(g, g->frozen_kind, g->next_id);
            g->frozen_kind[0] = 0;
        }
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
    if (plat_fullscreen() != g->save.fullscreen) { /* F11 or Alt+Enter: remembered too */
        g->save.fullscreen = plat_fullscreen();
        game_persist(g);
    }
    if (!menu_frame(g, dt)) { /* a panel holds the game (the siren stops, and starts again where it was) */
        sfx_stop_alarm();
        g->acc = 0;
        input_take(&g->input);
        return;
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

/* the air-raid siren's pitch (SFX.sirenF): the countdown's red pulses follow it */
static double siren_f(double t) {
    double u, c, hi;
    if (t < 1.9) return 50 + 345 * (1 - exp(-t / 0.62));
    u = fmod(t - 1.9, 2.8); c = u < 1.4 ? u / 1.4 : 2 - u / 1.4;
    hi = t < 3.3 ? 50 + 345 * (1 - exp(-1.9 / 0.62)) : 405;
    return hi + (285 - hi) * (0.5 - 0.5 * cos(c * CJ_PI));
}

/* level 2: a red vignette pulsing with the siren and a radiation sign counting down to the blast (drawCountdown) */
static void draw_countdown(CjGame *g) {
    const CjWorld *w = &g->world;
    double t, wail, left, k, pop, a;
    int n, j;
    char num[8];
    if (!w->alarm || w->alarm_done || !w->has_player || w->player.dead) return;
    t = w->alarm_t;
    wail = fmax(0, fmin(1, (siren_f(t) - 240) / 160));
    draw_ring_grad(320, 240, 150, 430, 0xff141400, col_alpha(0xff1414ff, 0.12 + 0.24 * wail + 0.07 * sin(t * 11)));
    left = ALARM_TIME - t; n = (int)fmax(1, ceil(left)); k = n - left; /* k: 0 at the start of each second */
    pop = 1 + 0.45 * fmax(0, 1 - k / 0.18);
    a = fmin(1, t * 6) * (k > 0.85 ? 1 - (k - 0.85) / 0.15 * 0.5 : 1);
    draw_ellipse(320, 138, 44 * pop, 44 * pop, col_alpha(0x14060a8c, a), 0);
    spr_draw_ex(spr("foes", "trefoil"), 320, 138, 0, pop, pop, col_alpha(CJ_RGBA(255, 200 + (int)floor(40 * wail + 0.5), 60, 230), a), 0);
    snprintf(num, sizeof num, "%d", n);
    for (j = 0; j < 12; j++) { /* outlinedText: a 9 px dark outline */
        double an = j * CJ_TAU / 12;
        font_draw(&g->font_display, num, (float)(320 + cos(an) * 4.5 * pop), (float)(138 + (3 + sin(an) * 4.5) * pop), (float)(56 * pop), CJ_ALIGN_CENTER, col_alpha(0x1d0a10ff, a));
    }
    font_draw(&g->font_display, num, 320, (float)(138 + 3 * pop), (float)(56 * pop), CJ_ALIGN_CENTER, col_alpha(0xff3b3bff, a));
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
        sc.fin = &g->fin;
        sc.crumb = (const CjCrumbLook (*)[CJ_MAX_CELLS])g->crumb;
        sc.live = g->state == CJ_GS_PLAY;
        if (g->state == CJ_GS_DYING && g->dx.kind != DX_NONE) {
            sc.dx = &g->dx;
            if (g->dx.kind == DX_SOUL) sc.fx_ghost = g->dx.who + 1;
            if (g->dx.kind == DX_DRAIN) sc.fx_bat = g->dx.who + 1;
        }
        sc.ox = (cj_rand() * 2 - 1) * g->shake;
        sc.oy = (cj_rand() * 2 - 1) * g->shake;
        render_level(&sc);
        draw_countdown(g);
        if (g->flash > 0) draw_rect(0, 0, 640, 480, col_alpha(g->flash_col, g->flash * 0.45));
    } else if (g->screen == CJ_SC_SELECT) render_backdrop("select", "sky", g->scene_t);
    menu_draw(g);
    if (g->message_t > 0) {
        double a = fmin(1, g->message_t * 3);
        font_draw(&g->font_display, g->message, 320, 240, 26, CJ_ALIGN_CENTER, CJ_RGBA(255, 255, 255, (int)(a * 255)));
    }
    if (g->toast) draw_toast(g);
}
