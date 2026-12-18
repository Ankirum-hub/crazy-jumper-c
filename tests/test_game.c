#include <string.h>

#include "../src/game/cj.h"
#include "../src/game/game.h"
#include "test.h"

static CjGame g;

int main(void) {
    CjRawInput r;
    int i;
    memset(&r, 0, sizeof r);

    /* fonts baked from the web game load and measure */
    game_init(&g);
    CHECK(g.font_text.size == 32 && g.font_display.size == 48);
    CHECK(g.font_text.glyph['A'].adv > 0);
    CHECK_NEAR(font_width(&g.font_text, "AA", 16), g.font_text.glyph['A'].adv, 1e-4);

    /* fixed 120 Hz step whatever the frame rate */
    for (i = 0; i < 60; i++) game_frame(&g, &r, 1.0 / 60);
    CHECK(g.steps == 120);
    game_init(&g);
    for (i = 0; i < 240; i++) game_frame(&g, &r, 1.0 / 240);
    CHECK(g.steps == 120 || g.steps == 119);  /* float rounding of the remainder */
    game_init(&g);
    game_frame(&g, &r, 1.0);                  /* a hitch is clamped to 0.05 s: 6 steps */
    CHECK(g.steps == 6);

    /* held right for 1 s moves 190 px (PHYS.run) */
    game_init(&g);
    r.keys = CJ_K_RIGHT;
    {
        float x0 = g.box_x;
        for (i = 0; i < 120; i++) game_frame(&g, &r, CJ_DT);
        CHECK_NEAR(g.box_x - x0, 190, 0.5);
    }

    /* "Controller ready" toast, gone after 2.6 s */
    game_init(&g);
    memset(&r, 0, sizeof r);
    r.pad_connected = 1;
    r.pad = CJ_P_SOUTH;
    game_frame(&g, &r, 0.01);
    CHECK(g.toast && strcmp(g.toast, "Controller ready") == 0);
    r.pad = 0;
    for (i = 0; i < 60; i++) game_frame(&g, &r, 0.05);
    CHECK(g.toast == NULL);
    return TEST_END();
}
