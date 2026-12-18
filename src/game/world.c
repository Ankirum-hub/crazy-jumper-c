#include "world.h"

#include <math.h>
#include <string.h>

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
    p->px = p->x;
    p->py = p->y;
}

int grounded(const CjWorld *w, const CjPlayer *p) {
    double feet = p->y + p->h;
    int ty = (int)js_round(feet / TILE), x0, x1, tx;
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
        /* world 2 adds crocodiles, ledges and lifts here */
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

/* ---------- world ---------- */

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
        /* ghosts, bats, fireball, lever, boss, valve, princess, cage, signs and props: step 4 */
    }
    if (w->has_player) {
        make_player(&w->player, w->spawn_x, w->spawn_y);
        w->player.on_ground = grounded(w, &w->player);
    }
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

void world_step(CjWorld *w, const CjPlayInput *inp, double dt, CjEvents *ev) {
    CjPlayer *p = &w->player;
    StepEv pe;
    int i, tx, ty;
    ev->n = 0;
    w->t += dt;
    /* hazards (updateHazards): ghosts, bats, fireball and boss come in step 4 */
    for (i = 0; i < w->ncrumbles; i++)
        if (!w->crumbles[i].done && (w->crumbles[i].t += dt) >= CRUMBLE_DELAY) finish_crumble(w, i, ev);
    if (!w->has_player) return;

    pe = step_player(w, p, inp, dt);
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
            e.cause = CJ_DIE_SPIKE; e.x = s->x; e.y = s->top;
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
    if (pe.fell) { die(ev, CJ_DIE_FALL); return; }
    if (rect_hits(w, p->x + 2, p->y + 3, p->w - 4, p->h - 5, CJ_KILL)) {
        int lava = rect_touches_char(w, p->x + 2, p->y + 3, p->w - 4, p->h - 5, LAVA);
        int spear = rect_touches_char(w, p->x + 2, p->y + 3, p->w - 4, p->h - 5, 'x');
        die(ev, lava ? CJ_DIE_LAVA : spear ? CJ_DIE_SPEAR : CJ_DIE_TILE);
        return;
    }
    /* deadly hazards (ghosts, bats, fireball, boss): step 4 */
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
    /* lever, princess and valve: step 4 */
    if (rect_touches_char(w, p->x - 1, p->y - 1, p->w + 2, p->h + 2, EXIT_TILE)) {
        CjEvent e = event(CJ_EV_EXIT);
        strcpy(e.kind, "next");
        e.x = p->x + 10; e.y = p->y + 28;
        push(ev, &e);
    }
}
