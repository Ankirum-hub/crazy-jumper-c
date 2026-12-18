#include <stdlib.h>
#include <string.h>

#include "../src/game/cj.h"
#include "../src/game/game.h"
#include "test.h"

static CjGame g;
extern char plat_null_sounds[16][16]; /* the last sounds started, newest first (null platform) */
static int heard(const char *name) { int j, h = 0; for (j = 0; j < 16; j++) h |= strcmp(plat_null_sounds[j], name) == 0; return h; }
static CjRawInput none;

/* one frame with keys held, then one without: a key press */
static void press(uint32_t keys) {
    none.keys = keys;
    game_frame(&g, &none, CJ_DT);
    none.keys = 0;
    game_frame(&g, &none, CJ_DT);
}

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

    /* an exit leads to the next level: 0.55 s, the iris, the title card, then play */
    game_init(&g, "L1");
    walk_into_exit("next");
    run(0.05);
    CHECK(g.state == CJ_GS_EXITING);
    run(1.0);
    CHECK(strcmp(g.level_id, "L2") == 0 && g.state == CJ_GS_INTRO && g.card_t >= 0);
    run(1.0);
    CHECK(g.state == CJ_GS_PLAY);
    CHECK(save_done(&g.save, "L1"));

    /* level 4's red path: "You died", then the purple cemetery, which leads to level 3 */
    game_goto(&g, "L4");
    walk_into_exit("lose");
    run(0.5);
    CHECK(g.overlay == CJ_OV_DIALOG && g.pages[0].title && strcmp(g.pages[0].title, "You died") == 0);
    press(CJ_K_ENTER);
    run(1.0);
    CHECK(strcmp(g.level_id, "C1") == 0);
    run(1.0);
    walk_into_exit("next");
    run(1.2);
    CHECK(strcmp(g.level_id, "L3") == 0);

    /* level 7's wrong exit: the green cemetery, then level 6 */
    game_goto(&g, "L7");
    walk_into_exit("bad");
    run(0.5);
    press(CJ_K_SPACE);
    run(1.0);
    CHECK(strcmp(g.level_id, "C2") == 0);
    run(1.0);
    walk_into_exit("next");
    run(1.2);
    CHECK(strcmp(g.level_id, "L6") == 0);

    /* a fall restarts the level (no title card); the death is counted and saved */
    {
        int d0;
        char *text = NULL;
        game_goto(&g, "L1");
        d0 = g.save.deaths;
        g.world.player.y = 520;
        run(0.05);
        CHECK(g.state == CJ_GS_DYING && g.save.deaths == d0 + 1);
        run(1.3);
        CHECK(g.state == CJ_GS_PLAY && strcmp(g.level_id, "L1") == 0);
        CHECK_NEAR(g.world.player.x, g.world.spawn_x + 6, 1e-9);
        CHECK(plat_load_save(&text) > 0 && strstr(text, "done L1") != NULL);
        free(text);

        /* the boss sends him back to level 9; the red lever starts the countdown, the blast kills */
        game_goto(&g, "L10");
        g.world.player.x = g.world.player.px = 300; /* in his way (at the far left, under his fork, he would be safe) */
        while (g.state == CJ_GS_PLAY && g.world.t < 10) run(0.1);
        CHECK(g.state == CJ_GS_DYING && g.save.deaths == d0 + 2 && g.dx.kind == DX_IMPALE); /* skewered and eaten */
        run(2.2);
        CHECK(g.state == CJ_GS_DYING && strcmp(g.level_id, "L10") == 0);
        run(2.6);
        CHECK(strcmp(g.level_id, "L9") == 0 && g.dx.kind == DX_NONE);
        game_goto(&g, "L2");
        g.world.player.x = g.world.player.px = 584;
        run(0.05);
        CHECK(g.world.alarm && g.count == 10 && g.world.has_bunker);
        run(10.1);
        CHECK(g.state == CJ_GS_DYING && g.dx.kind == DX_NUKE && heard("nuke")); /* the blast */
        run(2.5);
        CHECK(g.state == CJ_GS_DYING && strcmp(g.level_id, "L2") == 0);
        run(1.2); /* then the level again */
        CHECK(g.save.deaths == d0 + 3 && strcmp(g.level_id, "L2") == 0 && !g.world.alarm);
    }

    /* world 1's special deaths: each scene plays out (its sound, the explorer gone), then the level again */
    {
        static const struct { const char *id; double x, y; CjDxKind kind; double end; const char *sound; } S[] = {
            {"L3", 70, 400, DX_MELT, 2.85, "melt"},      /* into the lava */
            {"L9", 586, 432, DX_BURN, 2.95, "burn"},     /* the fireball */
            {"L3", 512, 344, DX_SOUL, 3.45, "soul"},     /* a ghost */
            {"L9", 312, 432, DX_DRAIN, 3.35, "screech"}, /* the bat (woken by hand) */
            {"L8", 330, 432, DX_PIT, 2.1, NULL},         /* a floor trap gives way */
            {"L8", 244, 0, DX_STAKES, 1.6, "stakes"},    /* stepping onto a raised trap (y: set below) */
            {"L7", 0, 0, DX_SPIKE, 1.8, "splat"},        /* dropping onto the stake with the skull */
            {"C1", 472, 96, DX_BEHEAD, 2.9, "shing"},    /* the fence's spear tips */
        };
        int k;
        for (k = 0; k < 8; k++) {
            double t = 0;
            game_goto(&g, S[k].id);
            g.world.player.x = g.world.player.px = S[k].x;
            g.world.player.y = g.world.player.py = S[k].y;
            g.world.player.grace = 0;
            if (S[k].kind == DX_DRAIN) { g.world.nbullets = 0; g.world.bats[0].state = CJ_BAT_DIVE; g.world.bats[0].x = S[k].x + 6; g.world.bats[0].y = S[k].y + 10; }
            if (S[k].kind == DX_BURN) g.world.bullets[0].x = S[k].x + 6, g.world.bullets[0].y = S[k].y + 16;
            if (S[k].kind == DX_STAKES) g.world.player.y = g.world.player.py = 432 - g.world.player.h - 2;
            if (S[k].kind == DX_SPIKE) {
                g.world.player.x = g.world.player.px = g.world.spikes[0].x - g.world.player.w / 2;
                g.world.player.y = g.world.player.py = g.world.spikes[0].top - 12 - g.world.player.h - 4;
            }
            while (g.state != CJ_GS_DYING && t < 5) { run(0.05); t += 0.05; }
            CHECK(g.state == CJ_GS_DYING && g.dx.kind == S[k].kind && g.world.player.dead);
            if (S[k].sound) {
                int j, heard = 0;
                for (j = 0; j < 16; j++) heard |= strcmp(plat_null_sounds[j], S[k].sound) == 0;
                CHECK(heard);
            }
            run(S[k].end - 0.3);
            CHECK(g.state == CJ_GS_DYING && strcmp(g.level_id, S[k].id) == 0); /* still playing out, not the quick burst */
            run(1.2);
            CHECK(g.state == CJ_GS_PLAY && g.dx.kind == DX_NONE && !g.world.player.dead);
        }
    }

    /* level 10's valve: the finale, the princess runs to him, the rescue, the ending's messages, the end screen */
    game_goto(&g, "L10");
    g.world.player.x = g.world.player.px = 584;
    run(0.05);
    CHECK(g.fin.active && g.world.boss.soaked);
    run(6.0);
    CHECK(!g.world.has_boss && g.fin.freed);
    run(1.0);
    CHECK(g.state == CJ_GS_ENDING && g.fin.carry);
    run(3.0);
    CHECK(g.overlay == CJ_OV_DIALOG && g.npages == 4);
    for (i = 0; i < 4; i++) press(CJ_K_ENTER);
    run(1.0);
    CHECK(g.screen == CJ_SC_END && strcmp(g.level_id, "end") == 0 && save_done(&g.save, "L10"));

    /* R restarts the level through a quick iris */
    game_goto(&g, "L3");
    run(2.0);
    press(CJ_K_R);
    run(0.6);
    CHECK(g.state == CJ_GS_PLAY && strcmp(g.level_id, "L3") == 0 && g.world.t < 0.5 && !g.iris.phase);

    /* P pauses: the level stands still until P again */
    {
        double t0;
        press(CJ_K_P);
        CHECK(g.overlay == CJ_OV_PAUSE);
        t0 = g.world.t;
        run(1.0);
        CHECK(g.world.t == t0);
        press(CJ_K_P);
        run(0.5);
        CHECK(g.overlay == CJ_OV_NONE && g.world.t > t0);
    }

    /* the title: Enter tells the story (3 messages), then level 1 opens with its title card */
    game_init(&g, NULL);
    CHECK(g.screen == CJ_SC_TITLE);
    press(CJ_K_ENTER);
    CHECK(g.overlay == CJ_OV_DIALOG && g.npages == 3);
    for (i = 0; i < 3; i++) press(CJ_K_ENTER);
    run(0.5);
    CHECK(strcmp(g.level_id, "L1") == 0 && g.state == CJ_GS_INTRO);
    run(0.5);

    /* H opens the level selector on the current level; the arrows and Enter pick another */
    press(CJ_K_H);
    run(0.5);
    CHECK(g.screen == CJ_SC_SELECT && g.focus == 0);
    press(CJ_K_RIGHT);
    press(CJ_K_DOWN);
    CHECK(g.focus == 6);
    press(CJ_K_DOWN);
    CHECK(g.focus == 11); /* Back */
    press(CJ_K_UP);
    press(CJ_K_RIGHT);
    press(CJ_K_ENTER);
    run(0.5);
    CHECK(strcmp(g.level_id, "L7") == 0);

    /* the settings: Escape closes them; the volume steps by 5 and is saved */
    press(CJ_K_O);
    CHECK(g.overlay == CJ_OV_OPTS);
    press(CJ_K_ESC);
    CHECK(g.overlay == CJ_OV_NONE);

    /* sounds: a jump, a click in the menus, the siren that stops while the game is paused */
    game_goto(&g, "L1");
    run(0.3);
    press(CJ_K_SPACE);
    CHECK(strcmp(plat_null_sounds[0], "jump") == 0);
    press(CJ_K_P);
    press(CJ_K_DOWN);
    CHECK(strcmp(plat_null_sounds[0], "click") == 0);
    press(CJ_K_ESC);
    game_goto(&g, "L2");
    g.world.player.x = g.world.player.px = 584;
    game_frame(&g, &none, CJ_DT);
    CHECK(strcmp(plat_null_sounds[0], "alarm") == 0 && strcmp(plat_null_sounds[1], "grind") == 0 && strcmp(plat_null_sounds[2], "lever") == 0);

    /* the save: unknown keys are kept for later versions */
    {
        CjSave a, b;
        char buf[4096];
        save_defaults(&a);
        save_parse(&a, "done L1 L2 C1\ndeaths 12\nvolume 40\nmuted 1\nsrBest 81.5\n");
        CHECK(a.ndone == 3 && save_done(&a, "C1") && !save_done(&a, "L3") && a.deaths == 12 && a.volume == 40 && a.muted && a.rumble);
        save_format(&a, buf, sizeof buf);
        save_defaults(&b);
        save_parse(&b, buf);
        CHECK(b.ndone == 3 && b.deaths == 12 && b.volume == 40 && b.muted && strstr(b.extra, "srBest 81.5") != NULL);
    }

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
