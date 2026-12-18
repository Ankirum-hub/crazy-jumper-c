/* Drawing of a level: scenery, tiles, lava, props, exits, the explorer, particles. */
#ifndef CJ_RENDER_H
#define CJ_RENDER_H

#include "explorer.h"
#include "finale.h"
#include "fx.h"
#include "world.h"

typedef struct {
    const CjWorld *w;
    const char *id;     /* level id, for its background and props */
    double t;           /* scene time */
    double a;           /* interpolation between the last two physics steps (0..1) */
    const CjVis *vis;
    const CjFx *fx;
    int draw_player;
    double player_scale;  /* shrinks as he goes through an exit */
    double ox, oy;        /* screen shake: the level moves, the sky behind it does not */
    const CjFinale *fin;  /* level 10's finale (never NULL) */
} CjScene;

void render_level(const CjScene *s);
/* the scenery alone, for the level selector (no level behind it) */
void render_backdrop(const char *id, const char *theme, double t);

#endif
