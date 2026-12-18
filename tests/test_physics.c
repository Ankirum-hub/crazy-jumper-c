/* Replays the web game's recorded runs (made by tools/golden_player.js from core.js) and checks the C
 * simulation step by step: tests/golden/player.txt for the player's physics (no moving hazards),
 * tests/golden/hazards.txt for world 1's ghosts, bats, fireball, boss, lever and valve. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/game/world.h"
#include "test.h"

#define EPS 1e-3

static const char *cause_name(CjDeath c) {
    switch (c) {
    case CJ_DIE_FALL: return "fall";
    case CJ_DIE_LAVA: return "lava";
    case CJ_DIE_SPEAR: return "spear";
    case CJ_DIE_TILE: return "tile";
    case CJ_DIE_PIT: return "pit";
    case CJ_DIE_STAKES: return "stakes";
    case CJ_DIE_SPIKE: return "spike";
    case CJ_DIE_GHOST: return "ghost";
    case CJ_DIE_BAT: return "bat";
    case CJ_DIE_BULLET: return "bullet";
    case CJ_DIE_BOSS: return "boss";
    case CJ_DIE_SKELETON: return "skeleton";
    case CJ_DIE_ROLLER: return "roller";
    case CJ_DIE_CACTUS: return "cactus";
    case CJ_DIE_CRUSH: return "crush";
    case CJ_DIE_WATER: return "water";
    case CJ_DIE_EAGLE: return "eagle";
    default: return "?";
    }
}

static CjLevelDef def;
static CjWorld world;

/* the hazards' state in the order of the recorder's "h" lines */
static int hazard_values(const CjWorld *w, double *v) {
    int n = 0, i;
    for (i = 0; i < w->nghosts; i++) { v[n++] = w->ghosts[i].x; v[n++] = w->ghosts[i].y; }
    for (i = 0; i < w->nbats; i++) { v[n++] = w->bats[i].x; v[n++] = w->bats[i].y; v[n++] = w->bats[i].state; }
    for (i = 0; i < w->nbullets; i++) { v[n++] = w->bullets[i].x; v[n++] = w->bullets[i].vx; }
    if (w->has_boss) { v[n++] = w->boss.x; v[n++] = w->boss.tt; }
    v[n++] = w->alarm ? w->alarm_t : 0;
    if (w->cam.on) v[n++] = w->cam.x;
    for (i = 0; i < w->nskels; i++) v[n++] = w->skels[i].x;
    for (i = 0; i < w->nrollers; i++) { v[n++] = w->rollers[i].x; v[n++] = w->rollers[i].ang; }
    for (i = 0; i < w->ncrocs; i++) v[n++] = w->crocs[i].x;
    for (i = 0; i < w->neagles; i++) { v[n++] = w->eagles[i].x; v[n++] = w->eagles[i].y; }
    return n;
}

static int replay(const char *path, int hazards, int *runs, int *steps) {
    FILE *f = fopen(path, "r");
    char line[512], id[16] = "", end_got[40] = "end timeout -";
    int seed = 0, step = 0, bad = 0, run_failed = 0;
    CHECK(f != NULL);
    if (!f) return 1;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strncmp(line, "run ", 4) == 0) {
            double px, py;
            int placed = sscanf(line + 4, "%15s %d %lf %lf", id, &seed, &px, &py) == 4;
            CHECK(level_load(&def, id));
            world_init(&world, &def);
            if (!hazards) world_clear_hazards(&world);
            if (placed) {
                world.player.x = world.player.px = px;
                world.player.y = world.player.py = py;
                world.player.on_ground = grounded(&world, &world.player);
            }
            step = 0;
            run_failed = 0;
            strcpy(end_got, "end timeout -");
            (*runs)++;
        } else if (line[0] == 'h' && line[1] == ' ') {
            double want[64], got[64];
            int n = hazard_values(&world, got), m = 0, off = 2, used, i;
            while (m < 64 && sscanf(line + off, "%lf%n", &want[m], &used) == 1) { off += used; m++; }
            for (i = 0; i < n && i < m; i++) if (fabs(got[i] - want[i]) > EPS) break;
            if (!run_failed && (n != m || i < n)) {
                printf("%s seed %d step %d: hazard value %d: C %.4f web %.4f (%d/%d values)\n", id, seed, step, i,
                       i < n ? got[i] : 0, i < m ? want[i] : 0, n, m);
                run_failed = 1;
                bad++;
            }
        } else if (line[0] == 's' && line[1] == ' ') {
            int bits, g, i;
            double x, y, vx, vy;
            CjPlayInput in;
            CjEvents ev;
            sscanf(line + 2, "%d %lf %lf %lf %lf %d", &bits, &x, &y, &vx, &vy, &g);
            memset(&in, 0, sizeof in);
            in.left = bits & 1; in.right = (bits >> 1) & 1; in.jump_held = (bits >> 2) & 1; in.jump_pressed = (bits >> 3) & 1;
            world_step(&world, &in, 1.0 / 120, &ev);
            step++;
            (*steps)++;
            if (!run_failed && (fabs(world.player.x - x) > EPS || fabs(world.player.y - y) > EPS ||
                                fabs(world.player.vx - vx) > EPS || fabs(world.player.vy - vy) > EPS ||
                                world.player.on_ground != g)) {
                printf("%s seed %d step %d: C (%.4f %.4f %.4f %.4f %d) web (%.4f %.4f %.4f %.4f %d)\n", id, seed, step,
                       world.player.x, world.player.y, world.player.vx, world.player.vy, world.player.on_ground, x, y, vx, vy, g);
                run_failed = 1;
                bad++;
            }
            for (i = 0; i < ev.n; i++) {
                if (ev.ev[i].type == CJ_EV_DIE) { snprintf(end_got, sizeof end_got, "end die %s", cause_name(ev.ev[i].cause)); break; }
                if (ev.ev[i].type == CJ_EV_EXIT) { snprintf(end_got, sizeof end_got, "end exit %s", ev.ev[i].kind); break; }
                if (ev.ev[i].type == CJ_EV_NUKE) { strcpy(end_got, "end nuke -"); break; }
                if (ev.ev[i].type == CJ_EV_VALVE) { strcpy(end_got, "end valve -"); break; }
                if (ev.ev[i].type == CJ_EV_PRINCESS) { strcpy(end_got, "end princess -"); break; }
            }
        } else if (strncmp(line, "end ", 4) == 0) {
            if (strcmp(line, end_got) != 0 && !run_failed) {
                printf("%s seed %d: C \"%s\", web \"%s\"\n", id, seed, end_got, line);
                bad++;
            }
        }
    }
    fclose(f);
    return bad;
}

int main(void) {
    int runs = 0, steps = 0, bad;
    bad = replay(CJ_SOURCE_TESTS "/golden/player.txt", 0, &runs, &steps);
    printf("player: %d runs, %d steps compared\n", runs, steps);
    CHECK(runs > 30 && steps > 10000);
    CHECK(bad == 0);
    runs = steps = 0;
    bad = replay(CJ_SOURCE_TESTS "/golden/hazards.txt", 1, &runs, &steps);
    printf("hazards: %d runs, %d steps compared\n", runs, steps);
    CHECK(runs > 30 && steps > 10000);
    CHECK(bad == 0);
    runs = steps = 0;
    bad = replay(CJ_SOURCE_TESTS "/golden/desert.txt", 1, &runs, &steps); /* world 2: the camera, skeletons, drums */
    printf("desert: %d runs, %d steps compared\n", runs, steps);
    CHECK(runs == 16 && steps > 4000);
    CHECK(bad == 0);
    return TEST_END();
}
