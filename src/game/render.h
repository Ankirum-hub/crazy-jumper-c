/* Drawing of a level: scenery, tiles, lava, props, exits, the explorer, particles. */
#ifndef CJ_RENDER_H
#define CJ_RENDER_H

#include "explorer.h"
#include "finale.h"
#include "fx.h"
#include "sprite.h"
#include "world.h"

/* a crumbling block's look, captured when it starts to go (drawn shaking until it breaks) */
typedef struct { CjSprite *spr; CjColor tint; int top; double crack[10]; } CjCrumbLook;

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
    int fx_ghost, fx_bat; /* 1 + the index of the ghost or bat that a death scene draws itself; 0: none */
    const CjCrumbLook (*crumb)[CJ_MAX_CELLS]; /* per crumble of the world (NULL: none) */
    int live;             /* playing: the crumbling blocks shake */
    const struct CjDx *dx; /* the special death scene, drawn over the foes (NULL: none) */
} CjScene;

void render_level(const CjScene *s);
/* the sprite and tint of a block as the level draws it (crumbling blocks break into pieces of it) */
CjSprite *render_tile_sprite(const CjWorld *w, const char *theme, int tx, int ty, CjColor *tint);
/* the scenery alone, for the level selector (no level behind it) */
void render_backdrop(const char *id, const char *theme, double t);

#endif
