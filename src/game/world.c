#include "world.h"
#include "cj.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define TILE CJ_TILE
#define ROWS CJ_ROWS
#define WH 480

enum { WALL = '~', EMPTY = '.', LAVA = '!', TRAP = 'K', TRAP_GO = 'k', BAD = 'b', STAKE = 'T', EXIT_TILE = 'g' };

unsigned char CJ_SOLID[128], CJ_KILL[128], CJ_VIS[128];

static void tables_init(void) {
    const char *s;
    if (CJ_SOLID['#']) return;
    for (s = "#~yRBgbSKkUPTEZCHNMXQJwIGOVY"; *s; s++) CJ_SOLID[(int)*s] = 1;
    for (s = "!x"; *s; s++) CJ_KILL[(int)*s] = 1;
    for (s = "#RBgbSKEZCHNMXQJwIGOVY"; *s; s++) CJ_VIS[(int)*s] = 1;
}

/* Math.round of JavaScript (halves go up) */
static double js_round(double v) { return floor(v + 0.5); }
static double approach(double v, double t, double d) { return v < t ? fmin(v + d, t) : fmax(v - d, t); }
static int overlap(double ax, double ay, double aw, double ah, double bx, double by, double bw, double bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

static int ellipse_rect(double cx, double cy, double rx, double ry, double x, double y, double w, double h) {
    double nx = fmax(x, fmin(cx, x + w)), ny = fmax(y, fmin(cy, y + h));
    double dx = (cx - nx) / rx, dy = (cy - ny) / ry;
    return dx * dx + dy * dy < 1;
}
static double clampd(double v, double a, double b) { return fmax(a, fmin(b, v)); }
static double sgn(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

static void push(CjEvents *ev, const CjEvent *e) {
    if (ev->n < CJ_MAX_EVENTS) ev->ev[ev->n++] = *e;
}
static CjEvent event(CjEventType type) {
    CjEvent e;
    memset(&e, 0, sizeof e);
    e.type = type;
    e.crumble = -1;
    return e;
}

/* ---------- tiles ---------- */

int tile_code(const CjWorld *w, int tx, int ty) {
    if (tx < 0 || tx >= w->cols) return WALL;
    if (ty < 0) { int c = w->grid[tx]; return CJ_SOLID[c] ? c : EMPTY; } /* side walls and solid ceilings extend upwards */
    if (ty >= ROWS) return EMPTY;
    return w->grid[ty * w->cols + tx];
}

int solid_at(const CjWorld *w, int tx, int ty) { return CJ_SOLID[tile_code(w, tx, ty) & 127] == 1; }

static int rect_hits(const CjWorld *w, double x, double y, double rw, double rh, const unsigned char *table) {
    int x0 = (int)floor(x / TILE), x1 = (int)floor((x + rw - 0.001) / TILE);
    int y0 = (int)floor(y / TILE), y1 = (int)floor((y + rh - 0.001) / TILE), tx, ty;
    for (ty = y0; ty <= y1; ty++)
        for (tx = x0; tx <= x1; tx++)
            if (table[tile_code(w, tx, ty) & 127]) return 1;
    return 0;
}

static int rect_touches_char(const CjWorld *w, double x, double y, double rw, double rh, int code) {
    int x0 = (int)floor(x / TILE), x1 = (int)floor((x + rw - 0.001) / TILE);
    int y0 = (int)floor(y / TILE), y1 = (int)floor((y + rh - 0.001) / TILE), tx, ty;
    for (ty = y0; ty <= y1; ty++)
        for (tx = x0; tx <= x1; tx++)
            if (tile_code(w, tx, ty) == code) return 1;
    return 0;
}

/* ---------- player ---------- */

static void make_player(CjPlayer *p, double sx, double sy) {
    memset(p, 0, sizeof *p);
    p->x = sx + 16 - PHYS_W / 2.0;
    p->y = sy + 32 - PHYS_H;
    p->w = PHYS_W;
    p->h = PHYS_H;
    p->facing = 1;
    p->grace = PHYS_GRACE;
    p->ride = -1;
    p->px = p->x;
    p->py = p->y;
}

static int croc_under(const CjWorld *w, const CjPlayer *p) { /* the crocodile he stands on, or -1 */
    int i;
    for (i = 0; i < w->ncrocs; i++) {
        const CjCroc *c = &w->crocs[i];
        if (fabs(p->y + p->h - c->top) < 0.01 && p->x + p->w > c->x - CROC_HW && p->x < c->x + CROC_HW) return i;
    }
    return -1;
}

int grounded(const CjWorld *w, const CjPlayer *p) {
    double feet = p->y + p->h;
    int ty = (int)js_round(feet / TILE), x0, x1, tx;
    if (w->ncrocs && croc_under(w, p) >= 0) return 1; /* standing on a crocodile's back */
    if (fabs(feet - ty * TILE) > 0.01) return 0;
    x0 = (int)floor(p->x / TILE);
    x1 = (int)floor((p->x + p->w - 0.001) / TILE);
    for (tx = x0; tx <= x1; tx++)
        if (solid_at(w, tx, ty)) return 1;
    return 0;
}

static int move_x(const CjWorld *w, CjPlayer *p, double dx) {
    double nx;
    int y0, y1, tx, ty;
    if (dx == 0) return 0;
    nx = p->x + dx;
    y0 = (int)floor(p->y / TILE);
    y1 = (int)floor((p->y + p->h - 0.001) / TILE);
    tx = dx > 0 ? (int)floor((nx + p->w - 0.001) / TILE) : (int)floor(nx / TILE);
    for (ty = y0; ty <= y1; ty++) {
        if (solid_at(w, tx, ty)) { p->x = dx > 0 ? tx * TILE - p->w : (tx + 1) * TILE; return 1; }
    }
    p->x = nx;
    return 0;
}

/* returns 1 when landing, -1 when bumping a ceiling */
static int move_y(const CjWorld *w, CjPlayer *p, double dy) {
    double ny;
    int x0, x1, tx, ty;
    if (dy == 0) return 0;
    ny = p->y + dy;
    x0 = (int)floor(p->x / TILE);
    x1 = (int)floor((p->x + p->w - 0.001) / TILE);
    if (dy > 0) {
        ty = (int)floor((ny + p->h - 0.001) / TILE);
        for (tx = x0; tx <= x1; tx++)
            if (solid_at(w, tx, ty)) { p->y = ty * TILE - p->h; return 1; }
        for (tx = 0; tx < w->ncrocs; tx++) { /* a crocodile's back is a floor, from above only */
            const CjCroc *c = &w->crocs[tx];
            if (p->x + p->w > c->x - CROC_HW && p->x < c->x + CROC_HW && p->y + p->h <= c->top + 0.5 && ny + p->h >= c->top) { p->y = c->top - p->h; p->ride = tx; return 1; }
        }
        /* world 2 adds ledges and lifts here */
    } else {
        int hit = 0, k, s;
        ty = (int)floor(ny / TILE);
        for (tx = x0; tx <= x1; tx++)
            if (solid_at(w, tx, ty)) hit = 1;
        if (hit) {
            /* corner correction: slip around a ceiling corner clipped by a few pixels */
            for (k = 1; k <= PHYS_CORNER; k++) {
                for (s = 1; s >= -1; s -= 2) {
                    if (!rect_hits(w, p->x + s * k, ny, p->w, p->h, CJ_SOLID)) { p->x += s * k; p->y = ny; return 0; }
                }
            }
            p->y = (ty + 1) * TILE;
            return -1;
        }
    }
    p->y = ny;
    return 0;
}

typedef struct { int jump, wall, bonk, fell, leave, has_land; double land; } StepEv;

static StepEv step_player(const CjWorld *w, CjPlayer *p, const CjPlayInput *inp, double dt) {
    StepEv ev;
    int dir, was, r;
    double a, top = PHYS_RUN;
    memset(&ev, 0, sizeof ev);
    p->px = p->x;
    p->py = p->y;
    dir = (inp->right ? 1 : 0) - (inp->left ? 1 : 0);
    if (dir) p->facing = dir;
    p->buffer = inp->jump_pressed ? PHYS_BUFFER : fmax(0, p->buffer - dt);
    p->coyote = p->on_ground ? PHYS_COYOTE : fmax(0, p->coyote - dt);
    if (p->grace > 0) p->grace -= dt;

    /* world 2 adds sliding (2-8), oil (2-3) and swimming (2-5) here */
    if (p->on_ground) a = dir ? (p->vx * dir < 0 ? PHYS_TURN : PHYS_ACC) : PHYS_DEC;
    else a = dir ? (p->vx * dir < 0 ? PHYS_AIR_TURN : PHYS_AIR_ACC) : PHYS_AIR_DEC;
    p->vx = approach(p->vx, dir * top, a * dt);

    if (p->buffer > 0 && p->coyote > 0) {
        p->vy = -PHYS_JUMP_V; p->on_ground = 0; p->coyote = 0; p->buffer = 0; ev.jump = 1;
    }
    if (!p->on_ground) {
        double g = PHYS_G;
        if (p->vy < 0 && !inp->jump_held) g *= PHYS_CUT_MULT;
        else if (inp->jump_held && fabs(p->vy) < PHYS_APEX_V) g *= PHYS_APEX_MULT;
        else if (p->vy > 0) g *= PHYS_FALL_MULT;
        p->vy = fmin(p->vy + g * dt, PHYS_MAX_FALL);
    }
    if (move_x(w, p, p->vx * dt)) { ev.wall = 1; p->vx = 0; }
    was = p->on_ground;
    r = move_y(w, p, p->vy * dt);
    if (r == 1) { if (!was) { ev.has_land = 1; ev.land = p->vy; } p->vy = 0; }
    else if (r == -1) { ev.bonk = 1; p->vy = 0; }
    p->on_ground = grounded(w, p);
    if (p->on_ground) { p->vy = fmin(p->vy, 0); p->air = 0; } else p->air += dt;
    if (was && !p->on_ground && !ev.jump) ev.leave = 1;
    if (p->y > WH + 24) ev.fell = 1;
    return ev;
}

void world_step_player(const CjWorld *w, CjPlayer *p, const CjPlayInput *inp, double dt) {
    (void)step_player(w, p, inp, dt);
}

/* ---------- world ---------- */

/* ---------- world 2: the camera of the wide levels, the desert's foes ---------- */

static void step_camera(CjWorld *w, double dt) {
    CjCam *c = &w->cam;
    if (!c->on) return;
    c->px = c->x; c->py = c->y;
    if (!c->follow && w->t >= c->delay) c->x = fmin(c->max, c->x + c->speed * dt);
}
static void follow_camera(CjWorld *w, const CjPlayer *p) { /* keeps him in the middle band of the screen */
    CjCam *c = &w->cam;
    double cx = p->x + p->w / 2;
    if (!c->on || !c->follow) return;
    if (cx > c->x + 340) c->x = cx - 340; else if (cx < c->x + 260) c->x = cx - 260;
    c->x = fmax(c->min, fmin(c->max, c->x));
}
/* keeps him on screen: the right edge stops him, the left edge pushes him along; pushed against a wall he is crushed */
static int screen_edges(const CjWorld *w, CjPlayer *p) {
    const CjCam *c = &w->cam;
    if (!c->on) return 0;
    if (p->x + p->w > c->x + 640) { p->x = c->x + 640 - p->w; if (p->vx > 0) p->vx = 0; }
    if (p->x < c->x) {
        move_x(w, p, c->x - p->x);
        if (p->vx < 0) p->vx = 0;
        if (p->x < c->x - 0.5) return 1;
    }
    return 0;
}
/* a skeleton walks between its bounds, turning round at them and at any wall in its way */
static void step_skeleton(const CjWorld *w, CjSkel *s, double dt) {
    double d, front;
    int wall;
    s->px = s->x;
    s->x += s->vx * dt;
    d = sgn(s->vx); front = s->x + d * (CJ_SKEL_HW + 2);
    wall = solid_at(w, (int)floor(front / TILE), (int)floor((s->y - 8) / TILE));
    if ((d < 0 && s->x <= s->x0) || (d > 0 && s->x >= s->x1) || wall) {
        s->x = d < 0 ? fmax(s->x, s->x0) : fmin(s->x, s->x1);
        if (wall) s->x = s->px;
        s->vx = -s->vx;
    }
    if (s->vx != 0) s->dir = s->vx > 0 ? 1 : -1;
    s->ph += fabs(s->x - s->px) * 0.16;
}
/* a drum of death rolls to and fro (its spin follows the ground it covers) */
static void step_roller(CjRoller *r, double dt, CjEvents *ev) {
    r->px = r->x; r->pang = r->ang;
    r->x += r->vx * dt;
    if ((r->vx < 0 && r->x <= r->x0) || (r->vx > 0 && r->x >= r->x1)) {
        CjEvent e = event(CJ_EV_ROLLTURN);
        r->x = r->vx < 0 ? r->x0 : r->x1; r->vx = -r->vx;
        e.x = r->x; e.y = r->y + CJ_ROLLER_R + CJ_ROLLER_SPIKE - 1;
        push(ev, &e);
    }
    r->ang += (r->x - r->px) / (CJ_ROLLER_R + CJ_ROLLER_SPIKE * 0.5);
}
static void step_croc(CjCroc *c, double dt) {
    c->px = c->x; c->x += c->vx * dt;
    if ((c->vx < 0 && c->x <= c->x0) || (c->vx > 0 && c->x >= c->x1)) { c->x = c->vx < 0 ? c->x0 : c->x1; c->vx = -c->vx; }
    if (c->vx != 0) c->dir = c->vx > 0 ? 1 : -1;
}
/* an eagle flies to and fro, swooping down and up again along a zigzag */
static void step_eagle(CjEagle *e, double dt) {
    double u, tri;
    e->px = e->x; e->py = e->y; e->x += e->vx * dt;
    if ((e->vx < 0 && e->x <= e->x0) || (e->vx > 0 && e->x >= e->x1)) { e->x = e->vx < 0 ? e->x0 : e->x1; e->vx = -e->vx; }
    u = fmod((e->x - e->x0) / e->per, 1); tri = u < 0.5 ? u * 2 : 2 - u * 2; /* 0 high .. 1 low */
    e->y = e->base + e->amp * tri;
    if (e->vx != 0) e->dir = e->vx > 0 ? 1 : -1;
}
static int cactus_hits(const CjCactus *c, double hx, double hy, double hw, double hh) {
    if (overlap(hx, hy, hw, hh, c->x - CACTUS_HW, c->y - c->h, CACTUS_HW * 2, c->h)) return 1;
    return c->arms > 0 && overlap(hx, hy, hw, hh, c->x - CACTUS_ARM, c->y - c->h * 0.72, CACTUS_ARM * 2, 8);
}

void world_init(CjWorld *w, const CjLevelDef *def) {
    int cols = def->cols, tx, i, k;
    tables_init();
    memset(w, 0, sizeof *w);
    w->def = def;
    w->cols = cols;
    memcpy(w->grid, def->tiles, (size_t)(cols * ROWS));
    /* In the original the avatar had no collision event with invisible blocks, so jumps went through an invisible
       ceiling (Level 7 relies on it). Keep that: an invisible top row opens onto the sky, side walls stay solid. */
    for (tx = 0; tx < cols; tx++) {
        int c = w->grid[tx];
        if ((c == WALL || c == 'y') && !CJ_SOLID[w->grid[cols + tx] & 127]) w->grid[tx] = EMPTY;
    }
    /* level 7: a stake planted in the platform (x: its axis, top: top of its blocks) */
    for (i = cols; i < cols * ROWS; i++) {
        int n = 0;
        if (w->grid[i] != STAKE || w->grid[i - cols] == STAKE || w->nspikes >= CJ_MAX_SPIKES) continue;
        while (i + n * cols < cols * ROWS && w->grid[i + n * cols] == STAKE) n++;
        w->spikes[w->nspikes].x = (i % cols) * TILE + 8;
        w->spikes[w->nspikes].top = (i / cols) * TILE;
        w->spikes[w->nspikes].base = w->spikes[w->nspikes].top + n * TILE;
        w->nspikes++;
    }
    for (k = 0; k < def->nents; k++) {
        const CjEnt *e = &def->ents[k];
        double x = ent_num(e, 0, 0), y = ent_num(e, 1, 0);
        if (strcmp(e->kind, "player") == 0) { w->has_player = 1; w->spawn_x = x; w->spawn_y = y; }
        else if (strcmp(e->kind, "exit") == 0 && w->nexits < CJ_MAX_EXITS) {
            CjExit *x1 = &w->exits[w->nexits++];
            x1->x = x; x1->y = y;
            memcpy(x1->kind, e->str[2], sizeof x1->kind - 1);
        }
        else if (strcmp(e->kind, "ghost") == 0 && w->nghosts < CJ_MAX_GHOSTS) {
            CjGhost *g = &w->ghosts[w->nghosts];
            memset(g, 0, sizeof *g);
            g->x0 = g->x = g->px = x; g->y0 = g->y = g->py = y;
            g->per = 3.2 + 0.25 * w->nghosts; g->dir = 1;
            w->nghosts++;
        } else if (strcmp(e->kind, "bat") == 0 && w->nbats < CJ_MAX_BATS) {
            CjBat *b = &w->bats[w->nbats];
            memset(b, 0, sizeof *b);
            b->x = b->px = x; b->y = b->py = y;
            b->state = CJ_BAT_ROOST; b->ph = w->nbats * 1.7; b->dir = 1;
            w->nbats++;
        } else if (strcmp(e->kind, "lever") == 0 && w->nlevers < CJ_MAX_LEVERS) {
            CjLever *l = &w->levers[w->nlevers++];
            l->x = x; l->y = y; l->on = 0;
        } else if (strcmp(e->kind, "sign") == 0 && w->nsigns < CJ_MAX_SIGNS) {
            CjSign *g = &w->signs[w->nsigns++];
            g->x = x; g->y = y;
            snprintf(g->text, sizeof g->text, "%s", e->str[2]);
        } else if (strcmp(e->kind, "bullet") == 0 && w->nbullets < CJ_MAX_BULLETS) {
            CjBullet *b = &w->bullets[w->nbullets++];
            b->x = b->px = x + 16; b->y = b->py = y + 16; b->vx = -BULLET_SPEED;
        } else if (strcmp(e->kind, "boss") == 0) {
            w->has_boss = 1;
            memset(&w->boss, 0, sizeof w->boss);
            w->boss.x = w->boss.px = x; w->boss.y = y;
            w->boss.vx = -BOSS_SPEED; w->boss.wait = BOSS_WAIT;
        } else if (strcmp(e->kind, "princess") == 0) { w->has_princess = 1; w->princess_x = x; w->princess_y = y; }
        else if (strcmp(e->kind, "valve") == 0) { w->has_valve = 1; w->valve_x = x; w->valve_y = y; }
        else if (strcmp(e->kind, "cage") == 0) { w->has_cage = 1; w->cage_x = x; w->cage_y = y; }
        else if (strcmp(e->kind, "skeleton") == 0 && w->nskels < CJ_MAX_SKELS) {
            CjSkel *k = &w->skels[w->nskels];
            double sp = ent_num(e, 4, 0), d = ent_num(e, 5, 0);
            if (sp == 0) sp = SKEL_SPEED;
            if (d == 0) d = 1;
            memset(k, 0, sizeof *k);
            k->x = k->px = x + 16; k->y = y + 32; k->x0 = ent_num(e, 2, 0); k->x1 = ent_num(e, 3, 0);
            k->vx = sp * d; k->dir = d < 0 ? -1 : 1; k->ph = w->nskels * 1.9;
            w->nskels++;
        } else if (strcmp(e->kind, "roller") == 0 && w->nrollers < CJ_MAX_ROLLERS) {
            CjRoller *r = &w->rollers[w->nrollers++];
            double sp = ent_num(e, 4, 0), d = ent_num(e, 5, 0);
            if (sp == 0) sp = ROLLER_SPEED;
            if (d == 0) d = 1;
            memset(r, 0, sizeof *r);
            r->x = r->px = x + 16; r->y = y + 32 - CJ_ROLLER_R - CJ_ROLLER_SPIKE + 1; r->x0 = ent_num(e, 2, 0); r->x1 = ent_num(e, 3, 0);
            r->vx = sp * d;
        } else if (strcmp(e->kind, "cactus") == 0 && w->ncacti < CJ_MAX_CACTI) {
            CjCactus *c = &w->cacti[w->ncacti++];
            c->x = x + 16; c->y = y + 32; c->h = ent_num(e, 2, 30); c->arms = (int)ent_num(e, 3, 1);
        } else if (strcmp(e->kind, "croc") == 0 && w->ncrocs < CJ_MAX_CROCS) {
            CjCroc *c = &w->crocs[w->ncrocs];
            double sp = ent_num(e, 4, 0), d = ent_num(e, 5, 0);
            if (sp == 0) sp = CROC_SPEED;
            if (d == 0) d = 1;
            c->x = c->px = x + 16; c->y = y + 32; c->top = y + 32 - CROC_BACK; c->x0 = ent_num(e, 2, 0); c->x1 = ent_num(e, 3, 0);
            c->vx = sp * d; c->dir = d < 0 ? -1 : 1; c->ph = w->ncrocs * 2.3;
            w->ncrocs++;
        } else if (strcmp(e->kind, "eagle") == 0 && w->neagles < CJ_MAX_EAGLES) {
            CjEagle *g = &w->eagles[w->neagles];
            double sp = ent_num(e, 4, 0);
            if (sp == 0) sp = EAGLE_SPEED;
            g->x = g->px = x + 16; g->y = g->py = y + 16; g->x0 = ent_num(e, 2, 0); g->x1 = ent_num(e, 3, 0); g->vx = sp;
            g->base = y + 16; g->amp = ent_num(e, 5, 0); g->per = ent_num(e, 6, 0);
            if (g->amp == 0) g->amp = 90;
            if (g->per == 0) g->per = 150;
            g->dir = 1; g->ph = w->neagles * 1.3;
            w->neagles++;
        } else if (strcmp(e->kind, "deco") == 0 && w->ndecos < CJ_MAX_DECOS) {
            CjDeco *d = &w->decos[w->ndecos++];
            d->x = x; d->y = y; snprintf(d->kind, sizeof d->kind, "%s", e->str[2]);
        }
    }
    for (tx = 0; tx < cols; tx++) /* world 2: the surface of the water */
        if (w->grid[(ROWS - 2) * cols + tx] == 'W') { w->has_water = 1; w->water = (ROWS - 2) * TILE; break; }
    if (def->scroll) {
        memset(&w->cam, 0, sizeof w->cam);
        w->cam.on = 1; w->cam.follow = def->scroll_follow; w->cam.speed = def->scroll_speed; w->cam.delay = def->scroll_delay;
        w->cam.max = cols * TILE - 640;
    }
    if (w->has_player) {
        make_player(&w->player, w->spawn_x, w->spawn_y);
        w->player.on_ground = grounded(w, &w->player);
        for (i = 0; i < w->nghosts; i++) w->ghosts[i].ph = w->spawn_x > w->ghosts[i].x0 ? M_PI : 0; /* ghosts first drift away from the spawn */
        if (w->cam.follow) { follow_camera(w, &w->player); w->cam.px = w->cam.x; }
    }
}

void world_clear_hazards(CjWorld *w) {
    w->nghosts = w->nbats = w->nbullets = w->nlevers = 0;
    w->has_boss = w->has_valve = w->has_princess = 0;
    w->nskels = w->nrollers = w->ncacti = w->ncrocs = w->neagles = 0;
}

/* ---------- level 10: the boss's pose and hit shapes ---------- */

static double smooth01(double k) { return k * k * (3 - 2 * k); }
static double clamp01(double k) { return fmax(0, fmin(1, k)); }

/* the evil laugh right after the opening thrust: syllables (start, length) in seconds from LAUGH_AT */
double laugh_mouth(double t) {
    static const double SYL[6][2] = {{0, 0.2}, {0.27, 0.13}, {0.44, 0.13}, {0.61, 0.13}, {0.78, 0.14}, {0.97, 0.5}};
    double u = t - LAUGH_AT, e = 0;
    int i;
    if (u < 0 || u > 1.5) return -1;
    for (i = 0; i < 6; i++) {
        double v = u - SYL[i][0];
        if (v >= 0 && v <= SYL[i][1]) e = fmax(e, sin(fmin(1, v / SYL[i][1]) * M_PI));
    }
    return e;
}

static void mix_pose(CjBossPose *P, const CjBossPose *a, const CjBossPose *b, double k) {
    P->a = a->a + (b->a - a->a) * k;
    P->fx = a->fx + (b->fx - a->fx) * k;
    P->fy = a->fy + (b->fy - a->fy) * k;
}

/* the opening move: walking from the first moment, he winds up, thrusts the fork straight up, holds it, lowers it */
CjBossPose boss_pose(const CjBoss *b) {
    static const CjBossPose REST = {0, 70, 116, 0, 0, 0, 0}, BACK = {-0.22, 80, 124, 0, 0, 0, 0}, UP = {M_PI / 2, 26, 34, 0, 0, 0, 0};
    CjBossPose P = {0, 70, 116, 0, 0, 0, 0};
    double t, L;
    if (!b || !(b->tt < THRUST_END)) return P;
    t = b->tt;
    if (t < THRUST_WIND) {
        double k = smooth01(clamp01(t / THRUST_WIND));
        mix_pose(&P, &REST, &BACK, k); P.lift = 5 * k; P.roar = k;
    } else if (t < THRUST_UP) {
        double k = 1 - pow(1 - clamp01((t - THRUST_WIND) / (THRUST_UP - THRUST_WIND)), 3);
        mix_pose(&P, &BACK, &UP, k); P.lift = 5 - 11 * k; P.roar = 1;
    } else if (t < THRUST_HOLD) {
        double d = t - THRUST_UP;
        mix_pose(&P, &UP, &UP, 0);
        P.a += 0.07 * sin(d * 42) * exp(-d * 6); /* the fork quivers after the hit */
        P.lift = -6 * exp(-d * 5); P.roar = fmax(0, 1 - d * 1.5);
    } else {
        double k = smooth01(clamp01((t - THRUST_HOLD) / (THRUST_END - THRUST_HOLD)));
        mix_pose(&P, &UP, &REST, k);
    }
    L = laugh_mouth(t); /* mouth opening on each "ha", the body bouncing with it */
    if (L >= 0) { P.roar = fmax(P.roar, 0.3 + 0.7 * L); P.lift -= 2.5 * L; }
    return P;
}

CjFork fork_geom(const CjBoss *b, const CjBossPose *P) {
    CjFork f;
    f.ux = -cos(P->a); f.uy = -sin(P->a);
    f.fx = b->x + P->fx; f.fy = b->y + P->fy;
    f.tip_x = f.fx + f.ux * 69; f.tip_y = f.fy + f.uy * 69;
    return f;
}

/* oriented box (centre, unit axis u, half extents along u and across) against an axis-aligned rectangle */
static int obb_hit(double cx, double cy, double ux, double uy, double hu, double hv, double x, double y, double w, double h) {
    double ex = w / 2, ey = h / 2, px = x + ex - cx, py = y + ey - cy, ax = fabs(ux), ay = fabs(uy);
    return fabs(px) <= ex + ax * hu + ay * hv && fabs(py) <= ey + ay * hu + ax * hv &&
        fabs(px * ux + py * uy) <= hu + ex * ax + ey * ay && fabs(py * ux - px * uy) <= hv + ex * ay + ey * ax;
}

static int boss_hits(const CjBoss *b, double hx, double hy, double hw, double hh) {
    /* hit shapes, relative to the original 200x210 sprite box: head, body, back arm, legs */
    static const double BODY[5][5] = {
        {'e', 96, 50, 55, 43}, {'r', 62, 88, 78, 76}, {'r', 136, 100, 15, 38}, {'r', 64, 160, 34, 32}, {'r', 104, 160, 34, 32}};
    CjBossPose P;
    CjFork f;
    double sx, sy, dx, dy, len;
    int i;
    for (i = 0; i < 5; i++) {
        const double *s = BODY[i];
        if (s[0] == 'r') { if (overlap(hx, hy, hw, hh, b->x + s[1], b->y + s[2], s[3], s[4])) return 1; }
        else if (ellipse_rect(b->x + s[1], b->y + s[2], s[3], s[4], hx, hy, hw, hh)) return 1;
    }
    /* the fork follows the arm; during the opening thrust it does not hurt (a very fast player can dash
       through it and over his head to the valve before his first pass) */
    if (b->tt < THRUST_END) return 0;
    P = boss_pose(b);
    f = fork_geom(b, &P);
    if (ellipse_rect(f.fx, f.fy, 11, 11, hx, hy, hw, hh)) return 1;
    if (obb_hit(f.fx + f.ux * 22, f.fy + f.uy * 22, f.ux, f.uy, 20, 5.5, hx, hy, hw, hh)) return 1;
    if (obb_hit(f.fx + f.ux * 53, f.fy + f.uy * 53, f.ux, f.uy, 13, 19, hx, hy, hw, hh)) return 1;
    sx = b->x + 76; sy = b->y + 104; dx = f.fx - sx; dy = f.fy - sy; len = hypot(dx, dy);
    if (len > 14 && obb_hit((sx + f.fx) / 2, (sy + f.fy) / 2, dx / len, dy / len, len / 2, 9, hx, hy, hw, hh)) return 1; /* raised arm */
    return 0;
}

/* a trap block or a platform piece starts its whole group (4-connected tiles of the same kind) crumbling;
   instant: the group is gone at once (both events are sent in the same step) */
static void finish_crumble(CjWorld *w, int ci, CjEvents *ev) {
    CjCrumble *c = &w->crumbles[ci];
    CjEvent e = event(CJ_EV_CRUMBLED);
    int i;
    c->done = 1;
    for (i = 0; i < c->n; i++) {
        int idx = c->cells[i][1] * w->cols + c->cells[i][0];
        w->grid[idx] = EMPTY;
        w->holes[idx] = 1;
    }
    e.crumble = ci;
    push(ev, &e);
}

static int start_crumble(CjWorld *w, int tx0, int ty0, CjEvents *ev, int instant) {
    int code = w->grid[ty0 * w->cols + tx0], stack[CJ_MAX_CELLS][2], sp = 0, ci, i;
    CjCrumble *c;
    CjEvent e;
    if (w->ncrumbles >= CJ_MAX_CRUMBLES) return -1;
    ci = w->ncrumbles++;
    c = &w->crumbles[ci];
    memset(c, 0, sizeof *c);
    c->code = code;
    w->grid[ty0 * w->cols + tx0] = TRAP_GO;
    stack[sp][0] = tx0; stack[sp][1] = ty0; sp++;
    while (sp > 0) {
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        int tx, ty, d;
        sp--;
        tx = stack[sp][0]; ty = stack[sp][1];
        if (c->n < CJ_MAX_CELLS) { c->cells[c->n][0] = (short)tx; c->cells[c->n][1] = (short)ty; c->n++; }
        for (d = 0; d < 4; d++) {
            int nx = tx + D[d][0], ny = ty + D[d][1];
            if (nx >= 0 && nx < w->cols && ny >= 0 && ny < ROWS && w->grid[ny * w->cols + nx] == code && sp < CJ_MAX_CELLS) {
                w->grid[ny * w->cols + nx] = TRAP_GO;
                stack[sp][0] = nx; stack[sp][1] = ny; sp++;
            }
        }
    }
    c->x0 = c->y0 = 1e9;
    c->x1 = c->y1 = -1e9;
    for (i = 0; i < c->n; i++) {
        double x = c->cells[i][0] * TILE, y = c->cells[i][1] * TILE;
        c->x0 = fmin(c->x0, x); c->y0 = fmin(c->y0, y);
        c->x1 = fmax(c->x1, x + TILE); c->y1 = fmax(c->y1, y + TILE);
    }
    e = event(CJ_EV_CRUMBLE);
    e.crumble = ci;
    push(ev, &e);
    if (instant) finish_crumble(w, ci, ev);
    return ci;
}

/* level 8: the trap block the player is standing on (they only go off when touched from above) */
static int touching_trap(const CjWorld *w, const CjPlayer *p, int *otx, int *oty) {
    int ty, x0, x1, tx;
    if (!p->on_ground) return 0;
    ty = (int)js_round((p->y + p->h) / TILE);
    x0 = (int)floor(p->x / TILE);
    x1 = (int)floor((p->x + p->w - 0.001) / TILE);
    for (tx = x0; tx <= x1; tx++)
        if (tile_code(w, tx, ty) == TRAP) { *otx = tx; *oty = ty; return 1; }
    return 0;
}

/* which face of tile (tx, ty) the player touches: U top, D bottom, L left, R right */
static char contact_side(const CjPlayer *p, int tx, int ty) {
    double x0 = tx * TILE, y0 = ty * TILE, ox = fmin(p->x + p->w, x0 + TILE) - fmax(p->x, x0);
    if (ox > 0.5) return p->y + p->h / 2 < y0 + TILE / 2 ? 'U' : 'D';
    return p->x + p->w / 2 < x0 + TILE / 2 ? 'L' : 'R';
}

/* a crumbled hole in the bottom row opens onto the void: a player whose centre is over it slips in,
   narrowed if the hole is narrower than the player (so a single missing block still swallows them) */
static int slip_into_hole(const CjWorld *w, CjPlayer *p) {
    int ty = (int)js_round((p->y + p->h) / TILE), tx, a, b;
    double cx, hx0, hx1, nw;
    if (ty != ROWS - 1) return 0;
    cx = p->x + p->w / 2;
    tx = (int)floor(cx / TILE);
    if (!w->holes[ty * w->cols + tx]) return 0;
    a = b = tx;
    while (a > 0 && !CJ_SOLID[w->grid[ty * w->cols + a - 1] & 127]) a--;
    while (b < w->cols - 1 && !CJ_SOLID[w->grid[ty * w->cols + b + 1] & 127]) b++;
    hx0 = a * TILE; hx1 = (b + 1) * TILE;
    nw = fmin(p->w, hx1 - hx0 - 2);
    p->w = nw;
    p->x = fmax(hx0 + 1, fmin(hx1 - 1 - nw, cx - nw / 2));
    p->px = p->x;
    p->on_ground = 0; p->coyote = 0; p->buffer = 0; p->vy = fmax(p->vy, 40);
    return 1;
}

static void push_type(CjEvents *ev, CjEventType type) {
    CjEvent e = event(type);
    push(ev, &e);
}

static void die(CjEvents *ev, CjDeath cause) {
    CjEvent e = event(CJ_EV_DIE);
    e.cause = cause;
    push(ev, &e);
}

/* ---------- moving hazards (updateHazards) ---------- */

/* cemeteries: a bat hangs asleep. It wakes up and harries the explorer: hovers above him, then stops and shrieks
   (the warning) at the spot where he stands, dives at that spot (through the platforms), pulls up and starts again.
   Whoever keeps moving when it shrieks is safe; whoever stands still is bitten */
#define BAT_WAKE 1.6
#define BAT_NEAR 210.0
#define BAT_HOVER 1.7
#define BAT_WARN 0.45
#define BAT_DIVE 320.0
#define BAT_CLIMB 0.55
#define BAT_SPEED 135.0
#define BAT_HIGH 128.0
#define BAT_REACH 175.0
#define BAT_STOP 'P'    /* tombs, columbarium, fence */

static void bat_event(CjEvents *ev, CjEventType type, int i) {
    CjEvent e = event(type);
    e.who = i;
    push(ev, &e);
}

static void step_bats(CjWorld *w, double dt, CjEvents *ev) {
    const CjPlayer *p = &w->player;
    int i;
    for (i = 0; i < w->nbats; i++) {
        CjBat *b = &w->bats[i];
        double tx, ty;
        b->px = b->x; b->py = b->y; b->t += dt;
        if (!w->has_player || p->dead) continue;
        tx = p->x + p->w / 2; ty = p->y + 6;
        if (b->state == CJ_BAT_ROOST) {
            if (w->t > BAT_WAKE || hypot(tx - b->x, ty - b->y) < BAT_NEAR) {
                b->state = CJ_BAT_HOVER; b->t = 0; b->vy = 50;
                bat_event(ev, CJ_EV_BAT_WAKE, i);
            }
            continue;
        }
        if (b->state == CJ_BAT_HOVER) {
            double gx = clampd(tx + sin(w->t * 1.3 + b->ph) * 60, 24, CJ_W - 24);
            double gy = clampd(ty - BAT_HIGH + sin(w->t * 2.6 + b->ph) * 8, 8, WH - 40);
            double dx = gx - b->x, dy = gy - b->y, d = hypot(dx, dy), want, k;
            if (d == 0) d = 1;
            want = fmin(BAT_SPEED, d * 3); k = fmin(1, dt * 4);
            b->vx += (dx / d * want - b->vx) * k; b->vy += (dy / d * want - b->vy) * k;
            b->x += b->vx * dt; b->y += b->vy * dt;
            if (b->t > BAT_HOVER && hypot(tx - b->x, ty - b->y) < BAT_REACH) { /* marks the spot where he stands now */
                b->state = CJ_BAT_WARN; b->t = 0; b->ax = tx; b->ay = ty + 4;
                bat_event(ev, CJ_EV_BAT_WARN, i);
            }
        } else if (b->state == CJ_BAT_WARN) {
            double k = exp(-dt * 8);
            b->vx *= k; b->vy *= k; b->x += b->vx * dt; b->y += b->vy * dt;
            if (b->t > BAT_WARN) {
                double dx = b->ax - b->x, dy = b->ay - b->y, d = hypot(dx, dy);
                if (d == 0) d = 1;
                b->state = CJ_BAT_DIVE; b->t = 0; b->dl = d + 40; /* through the marked spot and a bit past it */
                b->vx = dx / d * BAT_DIVE; b->vy = dy / d * BAT_DIVE;
                bat_event(ev, CJ_EV_BAT_DIVE, i);
            }
        } else if (b->state == CJ_BAT_DIVE) {
            int into;
            b->x += b->vx * dt; b->y += b->vy * dt;
            into = b->t * BAT_DIVE > 24 && tile_code(w, (int)floor(b->x / TILE), (int)floor((b->y + 6) / TILE)) == BAT_STOP;
            if (b->t * BAT_DIVE >= b->dl || b->y > WH - 26 || into) {
                b->state = CJ_BAT_CLIMB; b->t = 0; b->vx *= 0.25; b->vy = -BAT_SPEED * 1.2;
            }
        } else if (b->state == CJ_BAT_CLIMB) { /* straight back up before it comes round again */
            double k = fmin(1, dt * 6);
            b->vx += (0 - b->vx) * k; b->vy += (-BAT_SPEED * 1.2 - b->vy) * k;
            b->x += b->vx * dt; b->y += b->vy * dt;
            if (b->t > BAT_CLIMB || b->y < 40) { b->state = CJ_BAT_HOVER; b->t = 0; }
        }
        b->x = clampd(b->x, 10, CJ_W - 10); b->y = clampd(b->y, 6, WH - 24);
        if (fabs(b->vx) > 4) b->dir = b->vx > 0 ? 1 : -1;
    }
}

static void step_boss(CjWorld *w, double dt, CjEvents *ev) {
    CjBoss *B = &w->boss;
    int before;
    if (B->soaked) { B->px = B->x; return; } /* the valve has opened, he stands there dissolving */
    if (B->wait > 0) { B->px = B->x; B->wait = fmax(0, B->wait - dt); return; }
    B->px = B->x;
    if (B->tt < THRUST_END) { /* the opening fork thrust, played while walking */
        double t0 = B->tt;
        B->tt = fmin(THRUST_END, B->tt + dt);
        if (t0 < THRUST_GROWL && B->tt >= THRUST_GROWL) {
            CjEvent e = event(CJ_EV_GROWL);
            e.x = B->x + 96; e.y = B->y - 8;
            push(ev, &e);
        }
        if (t0 < LAUGH_AT && B->tt >= LAUGH_AT) push_type(ev, CJ_EV_LAUGH);
        if (t0 < THRUST_UP && B->tt >= THRUST_UP) {
            CjBossPose P = boss_pose(B);
            CjFork f = fork_geom(B, &P);
            CjEvent e = event(CJ_EV_THRUST);
            e.x = f.tip_x; e.y = f.tip_y; e.fx = B->x + 100; e.fy = B->y + 192;
            push(ev, &e);
        }
    }
    B->x += B->vx * dt;
    if (B->vx < 0 && B->x <= 16) { B->x = 16; B->vx = BOSS_SPEED; }
    if (B->vx > 0 && B->x + BOSS_W >= 624) { B->x = 624 - BOSS_W; B->vx = -BOSS_SPEED; }
    before = (int)floor(B->dist / 44);
    B->dist += fabs(B->x - B->px);
    if ((int)floor(B->dist / 44) != before) {
        CjEvent e = event(CJ_EV_STOMP);
        e.x = B->x + (((int)floor(B->dist / 44)) % 2 ? 80 : 122); e.y = B->y + 192;
        push(ev, &e);
    }
}

static void update_hazards(CjWorld *w, double dt, CjEvents *ev) {
    int i;
    step_bats(w, dt, ev);
    for (i = 0; i < w->nghosts; i++) {
        CjGhost *g = &w->ghosts[i];
        double a = 2 * M_PI * w->t / g->per + g->ph;
        g->px = g->x; g->py = g->y;
        g->x = g->x0 + GHOST_AMP * sin(a);
        g->y = g->y0 + 3 * sin(2 * M_PI * w->t / 1.7 + g->ph);
        g->dir = cos(a) >= 0 ? 1 : -1;
    }
    for (i = 0; i < w->nbullets; i++) {
        CjBullet *b = &w->bullets[i];
        double edge;
        b->px = b->x; b->py = b->y;
        b->x += b->vx * dt;
        edge = b->x + sgn(b->vx) * 5;
        if (solid_at(w, (int)floor(edge / TILE), (int)floor(b->y / TILE))) {
            CjEvent e = event(CJ_EV_RICOCHET);
            b->vx = -b->vx; b->x = b->px;
            e.x = edge; e.y = b->y;
            push(ev, &e);
        }
    }
    for (i = 0; i < w->ncrumbles; i++)
        if (!w->crumbles[i].done && (w->crumbles[i].t += dt) >= CRUMBLE_DELAY) finish_crumble(w, i, ev);
    if (w->has_boss) step_boss(w, dt, ev);
    for (i = 0; i < w->nskels; i++) step_skeleton(w, &w->skels[i], dt);
    for (i = 0; i < w->nrollers; i++) step_roller(&w->rollers[i], dt, ev);
    for (i = 0; i < w->ncrocs; i++) step_croc(&w->crocs[i], dt);
    for (i = 0; i < w->neagles; i++) step_eagle(&w->eagles[i], dt);
}

/* level 2: the red lever sounds the alarm and a little bunker rises over the exit sign, sealing it */
static void seal_exits(CjWorld *w) {
    int i, tx, ty;
    for (i = 0; i < w->nexits; i++) {
        const CjExit *e = &w->exits[i];
        for (ty = (int)floor(e->y / TILE); ty <= (int)floor((e->y + 31) / TILE); ty++)
            for (tx = (int)floor(e->x / TILE); tx <= (int)floor((e->x + 31) / TILE); tx++)
                if (tx >= 0 && tx < w->cols && ty >= 0 && ty < ROWS && !CJ_SOLID[w->grid[ty * w->cols + tx] & 127])
                    w->grid[ty * w->cols + tx] = 'U';
        w->has_bunker = 1; w->bunker_x = e->x; w->bunker_y = e->y;
    }
}

static void die_who(CjEvents *ev, CjDeath cause, int who) {
    CjEvent e = event(CJ_EV_DIE);
    e.cause = cause; e.who = who;
    push(ev, &e);
}

void world_step(CjWorld *w, const CjPlayInput *inp, double dt, CjEvents *ev) {
    CjPlayer *p = &w->player;
    StepEv pe;
    int i, tx, ty;
    ev->n = 0;
    w->t += dt;
    update_hazards(w, dt, ev);
    step_camera(w, dt);
    if (!w->has_player) return;
    if (p->on_ground && p->ride >= 0 && p->ride < w->ncrocs) { /* carried along on a crocodile's back */
        const CjCroc *c = &w->crocs[p->ride];
        move_x(w, p, c->x - c->px); p->y = c->top - p->h;
    }
    if (w->alarm && !w->alarm_done && (w->alarm_t += dt) >= ALARM_TIME) { w->alarm_done = 1; push_type(ev, CJ_EV_NUKE); return; }

    pe = step_player(w, p, inp, dt);
    p->ride = p->on_ground && w->ncrocs ? croc_under(w, p) : -1;
    follow_camera(w, p);
    if (pe.jump) push_type(ev, CJ_EV_JUMP);
    if (pe.has_land) { CjEvent e = event(CJ_EV_LAND); e.v = pe.land; push(ev, &e); }
    if (pe.bonk) push_type(ev, CJ_EV_BONK);

    /* level 8 is merciless: a floor trap block gives way under the player, a raised one shoots wooden stakes */
    if (touching_trap(w, p, &tx, &ty)) {
        if (ty == ROWS - 1) {
            int ci = start_crumble(w, tx, ty, ev, 1);
            CjEvent e = event(CJ_EV_DIE);
            e.cause = CJ_DIE_PIT; e.crumble = ci;
            push(ev, &e);
        } else {
            CjEvent e = event(CJ_EV_DIE);
            e.cause = CJ_DIE_STAKES; e.tx = tx; e.ty = ty; e.side = contact_side(p, tx, ty);
            push(ev, &e);
        }
        return;
    }
    /* level 7: landing on the stake, or dropping onto its point, runs the explorer through (from the side it is a post) */
    for (i = 0; i < w->nspikes; i++) {
        const CjSpike *s = &w->spikes[i];
        int on_top = p->on_ground && fabs(p->y + p->h - s->top) < 1 && p->x < s->x + 8 && p->x + p->w > s->x - 8;
        int on_point = p->vy >= 0 && overlap(p->x + 3, p->y + p->h - 6, p->w - 6, 6, s->x - 3, s->top - SPIKE_TIP, 6, SPIKE_TIP);
        if (on_top || on_point) {
            CjEvent e = event(CJ_EV_DIE);
            e.cause = CJ_DIE_SPIKE; e.x = s->x; e.y = s->top; e.who = i;
            push(ev, &e);
            return;
        }
    }
    if (p->on_ground) {
        int x0, x1;
        ty = (int)js_round((p->y + p->h) / TILE);
        x0 = (int)floor(p->x / TILE);
        x1 = (int)floor((p->x + p->w - 0.001) / TILE);
        for (tx = x0; tx <= x1; tx++) {
            if (tile_code(w, tx, ty) != BAD) continue;
            /* level 6: the right platform gives way under the player's feet, no time to jump off */
            start_crumble(w, tx, ty, ev, 1);
            p->on_ground = 0; p->coyote = 0; p->buffer = 0; p->vy = fmax(p->vy, 60);
            break;
        }
        if (p->on_ground && slip_into_hole(w, p)) push_type(ev, CJ_EV_SLIP);
    }
    if (screen_edges(w, p)) { die(ev, CJ_DIE_CRUSH); return; }
    if (w->has_water && p->y + p->h > w->water + 5 && rect_touches_char(w, p->x + 2, p->y + p->h - 4, p->w - 4, 4, 'W')) {
        int best = -1; /* in the water: the nearest crocodile comes for him */
        double bd = 1e9;
        for (i = 0; i < w->ncrocs; i++) { double d = fabs(w->crocs[i].x - (p->x + p->w / 2)); if (d < bd) { bd = d; best = i; } }
        die_who(ev, CJ_DIE_WATER, best);
        return;
    }
    if (pe.fell) { die(ev, CJ_DIE_FALL); return; }
    if (rect_hits(w, p->x + 2, p->y + 3, p->w - 4, p->h - 5, CJ_KILL)) {
        int lava = rect_touches_char(w, p->x + 2, p->y + 3, p->w - 4, p->h - 5, LAVA);
        int spear = rect_touches_char(w, p->x + 2, p->y + 3, p->w - 4, p->h - 5, 'x');
        die(ev, lava ? CJ_DIE_LAVA : spear ? CJ_DIE_SPEAR : CJ_DIE_TILE);
        return;
    }
    if (p->grace <= 0) {
        double hx = p->x + 3, hy = p->y + 4, hw = p->w - 6, hh = p->h - 6; /* hurtBox */
        /* level 2: from the lever to the blast the ghost is busy in its hazmat suit, harmless */
        if (!w->alarm) for (i = 0; i < w->nghosts; i++)
            if (ellipse_rect(w->ghosts[i].x + 16, w->ghosts[i].y + 17, 8.5, 12, hx, hy, hw, hh)) { die_who(ev, CJ_DIE_GHOST, i); return; }
        for (i = 0; i < w->nbats; i++)
            if (w->bats[i].state != CJ_BAT_ROOST && ellipse_rect(w->bats[i].x, w->bats[i].y, 8, 6, hx, hy, hw, hh)) { die_who(ev, CJ_DIE_BAT, i); return; }
        for (i = 0; i < w->nbullets; i++)
            if (ellipse_rect(w->bullets[i].x, w->bullets[i].y, 4.5, 4.5, hx, hy, hw, hh)) { die_who(ev, CJ_DIE_BULLET, i); return; }
        if (w->has_boss && !w->boss.soaked && boss_hits(&w->boss, hx, hy, hw, hh)) { die(ev, CJ_DIE_BOSS); return; }
        for (i = 0; i < w->nskels; i++) {
            const CjSkel *k = &w->skels[i];
            if (overlap(hx, hy, hw, hh, k->x - CJ_SKEL_HW, k->y - CJ_SKEL_H, CJ_SKEL_HW * 2, CJ_SKEL_H)) { die_who(ev, CJ_DIE_SKELETON, i); return; }
        }
        for (i = 0; i < w->nrollers; i++)
            if (ellipse_rect(w->rollers[i].x, w->rollers[i].y, ROLLER_HIT, ROLLER_HIT, hx, hy, hw, hh)) { die_who(ev, CJ_DIE_ROLLER, i); return; }
        for (i = 0; i < w->ncacti; i++)
            if (cactus_hits(&w->cacti[i], hx, hy, hw, hh)) { die_who(ev, CJ_DIE_CACTUS, i); return; }
        for (i = 0; i < w->neagles; i++)
            if (ellipse_rect(w->eagles[i].x, w->eagles[i].y, EAGLE_RX, EAGLE_RY, hx, hy, hw, hh)) { die_who(ev, CJ_DIE_EAGLE, i); return; }
    }
    if (!w->alarm) {
        for (i = 0; i < w->nexits; i++) {
            const CjExit *x = &w->exits[i];
            if (overlap(p->x, p->y, p->w, p->h, x->x + 3, x->y - 5, 25, 34)) {
                CjEvent e = event(CJ_EV_EXIT);
                memcpy(e.kind, x->kind, sizeof e.kind);
                e.x = x->x + 16; e.y = x->y + 16;
                push(ev, &e);
                return;
            }
        }
    }
    for (i = 0; i < w->nlevers; i++) {
        CjLever *l = &w->levers[i];
        if (!l->on && overlap(p->x, p->y, p->w, p->h, l->x + 4, l->y + 4, 22, 28)) {
            CjEvent e = event(CJ_EV_LEVER);
            l->on = 1; w->alarm = 1; w->alarm_t = 0; w->alarm_done = 0;
            seal_exits(w); /* the player keeps moving during the countdown */
            e.x = l->x + 16; e.y = l->y + 24;
            push(ev, &e);
            return;
        }
    }
    if (w->has_princess && overlap(p->x, p->y, p->w, p->h, w->princess_x + 7, w->princess_y + 3, 17, 29)) {
        push_type(ev, CJ_EV_PRINCESS);
        return;
    }
    if (w->has_valve && !w->valve_open && overlap(p->x, p->y, p->w, p->h, w->valve_x + 7, w->valve_y + 3, 17, 29)) {
        w->valve_open = 1;
        if (w->has_boss) w->boss.soaked = 1; /* the boss stops dead, he can no longer hurt anyone */
        push_type(ev, CJ_EV_VALVE);
        return;
    }
    if (rect_touches_char(w, p->x - 1, p->y - 1, p->w + 2, p->h + 2, EXIT_TILE)) {
        CjEvent e = event(CJ_EV_EXIT);
        strcpy(e.kind, "next");
        e.x = p->x + 10; e.y = p->y + 28;
        push(ev, &e);
    }
}
