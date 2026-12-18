#include <string.h>

#include "../src/game/cj.h"
#include "../src/game/game.h"
#include "test.h"

static CjGame g;
static CjRawInput none;

static void run(double seconds) {
    int i, n = (int)(seconds * 120 + 0.5);
    for (i = 0; i < n; i++) game_frame(&g, &none, CJ_DT);
}

/* puts the player on an exit of the current level */
static void walk_into_exit(const char *kind) {
    int i;
    for (i = 0; i < g.world.nexits; i++)
        if (strcmp(g.world.exits[i].kind, kind) == 0) {
            g.world.player.x = g.world.exits[i].x + 6;
            g.world.player.y = g.world.exits[i].y + 4;
            return;
        }
    CHECK(0 && "no such exit");
}

int main(void) {
    int i;

    /* fonts baked from the web game load and measure */
    game_init(&g, NULL);
    CHECK(g.font_text.size == 32 && g.font_display.size == 48);
    CHECK(g.font_text.glyph['A'].adv > 0);
    CHECK_NEAR(font_width(&g.font_text, "AA", 16), g.font_text.glyph['A'].adv, 1e-4);

    /* fixed 120 Hz step whatever the frame rate */
    for (i = 0; i < 60; i++) game_frame(&g, &none, 1.0 / 60);
    CHECK(g.steps == 120);
    game_init(&g, NULL);
    for (i = 0; i < 240; i++) game_frame(&g, &none, 1.0 / 240);
    CHECK(g.steps == 120 || g.steps == 119);  /* float rounding of the remainder */
    game_init(&g, NULL);
    game_frame(&g, &none, 1.0);               /* a hitch is clamped to 0.05 s: 6 steps */
    CHECK(g.steps == 6);

    /* every world 1 level loads, with a player */
    {
        static const char *ids[] = {"L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "L9", "L10", "C1", "C2"};
        for (i = 0; i < 12; i++) {
            CHECK(game_goto(&g, ids[i]));
            CHECK(g.world.has_player && g.world.cols == 40);
        }
    }

    /* an exit leads to the next level after 0.55 s */
    game_init(&g, "L1");
    walk_into_exit("next");
    run(0.05);
    CHECK(g.state == CJ_GS_EXITING);
    run(0.6);
    CHECK(strcmp(g.level_id, "L2") == 0 && g.state == CJ_GS_PLAY);

    /* level 4's red path: the purple cemetery, which leads to level 3 */
    game_goto(&g, "L4");
    walk_into_exit("lose");
    run(0.7);
    CHECK(strcmp(g.level_id, "C1") == 0);
    walk_into_exit("next");
    run(0.7);
    CHECK(strcmp(g.level_id, "L3") == 0);

    /* level 7's wrong exit: the green cemetery, then level 6 */
    game_goto(&g, "L7");
    walk_into_exit("bad");
    run(0.7);
    CHECK(strcmp(g.level_id, "C2") == 0);
    walk_into_exit("next");
    run(0.7);
    CHECK(strcmp(g.level_id, "L6") == 0);

    /* a fall restarts the level */
    game_goto(&g, "L1");
    g.world.player.y = 520;
    run(0.05);
    CHECK(g.state == CJ_GS_DYING && g.deaths == 1);
    run(1.0);
    CHECK(g.state == CJ_GS_PLAY && strcmp(g.level_id, "L1") == 0);
    CHECK_NEAR(g.world.player.x, g.world.spawn_x + 6, 1e-9);

    /* the boss sends him back to level 9; the red lever starts the countdown, the blast kills */
    game_goto(&g, "L10");
    g.world.player.x = g.world.player.px = 300; /* in his way (at the far left, under his fork, he would be safe) */
    while (g.state == CJ_GS_PLAY && g.world.t < 10) run(0.1);
    CHECK(g.state == CJ_GS_DYING && g.deaths == 2);
    run(1.0);
    CHECK(strcmp(g.level_id, "L9") == 0 && g.state == CJ_GS_PLAY);
    game_goto(&g, "L2");
    g.world.player.x = g.world.player.px = 584;
    run(0.05);
    CHECK(g.world.alarm && g.count == 10 && g.world.has_bunker);
    run(11.0); /* 10 s, the blast, then the level again */
    CHECK(g.deaths == 3 && strcmp(g.level_id, "L2") == 0 && !g.world.alarm);

    /* level 10's valve: the finale, the princess runs to him, the rescue, then back to the start (for now) */
    game_goto(&g, "L10");
    g.world.player.x = g.world.player.px = 584;
    run(0.05);
    CHECK(g.fin.active && g.world.boss.soaked);
    run(6.0);
    CHECK(!g.world.has_boss && g.fin.freed);
    run(1.0);
    CHECK(g.state == CJ_GS_ENDING && g.fin.carry);
    run(3.0);
    CHECK(strcmp(g.level_id, "L1") == 0 && g.state == CJ_GS_PLAY);

    /* R restarts at once */
    none.keys = CJ_K_R;
    game_frame(&g, &none, CJ_DT);
    none.keys = 0;
    CHECK(g.state == CJ_GS_PLAY && g.world.t < 0.02);

    /* "Controller ready" toast, gone after 2.6 s */
    game_init(&g, NULL);
    memset(&none, 0, sizeof none);
    none.pad_connected = 1;
    none.pad = CJ_P_SOUTH;
    game_frame(&g, &none, 0.01);
    CHECK(g.toast && strcmp(g.toast, "Controller ready") == 0);
    none.pad = 0;
    for (i = 0; i < 60; i++) game_frame(&g, &none, 0.05);
    CHECK(g.toast == NULL);
    return TEST_END();
}
