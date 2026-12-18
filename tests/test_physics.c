/* Replays the web game's recorded runs (tests/golden/player.txt, made by
 * tools/golden_player.js from core.js) and checks the C physics step by step. */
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
    default: return "?";
    }
}

static CjLevelDef def;
static CjWorld world;

int main(void) {
    FILE *f = fopen(CJ_SOURCE_TESTS "/golden/player.txt", "r");
    char line[256], id[16] = "", end_got[40] = "end timeout -";
    int seed = 0, step = 0, runs = 0, steps = 0, bad = 0, run_failed = 0;
    CHECK(f != NULL);
    if (!f) return TEST_END();
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strncmp(line, "run ", 4) == 0) {
            sscanf(line + 4, "%15s %d", id, &seed);
            CHECK(level_load(&def, id));
            world_init(&world, &def);
            step = 0;
            run_failed = 0;
            strcpy(end_got, "end timeout -");
            runs++;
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
            steps++;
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
            }
        } else if (strncmp(line, "end ", 4) == 0) {
            if (strcmp(line, end_got) != 0 && !run_failed) {
                printf("%s seed %d: C \"%s\", web \"%s\"\n", id, seed, end_got, line);
                bad++;
            }
        }
    }
    fclose(f);
    printf("%d runs, %d steps compared\n", runs, steps);
    CHECK(runs > 30 && steps > 10000);
    CHECK(bad == 0);
    return TEST_END();
}
