/* Drawing of world 1's foes and level objects: ghosts, bats, the fireball, the red lever, its sign and bunker,
 * level 10's boss, pipe, valve, cage and princess (art.js drawGhost, drawBat, drawBullet, drawLever, drawSign,
 * drawBunker, drawBoss, drawPipe, drawValve, drawCage, drawPrincess, drawHelpBubble). */
#ifndef CJ_FOES_H
#define CJ_FOES_H

#include "render.h"

/* behind the exits: warning signs */
void foes_draw_signs(const CjScene *s);
/* between the exits and the explorer: level 10's pipe, cage and valve, the bunker, levers, boss, ghosts, fireballs */
void foes_draw_mid(const CjScene *s);
/* over the explorer: bats */
void foes_draw_front(const CjScene *s);

/* a ghost, (x, y) the corner of its box; suit: level 2's hazmat suit (0..1); swell scales it; mouth 0..1 opens it */
void foes_draw_ghost(double x, double y, int dir, double t, double seed, double suit, double swell, double mouth);
/* the suit the ghosts wear (level 2, once the siren has gone) */
double foes_ghost_suit(const CjWorld *w);

/* the boss at (bx, by) (his 200x210 box), walking (walk: his stride's phase), in pose P (drawBoss) */
void draw_boss(double bx, double by, double t, double walk, const CjBossPose *P);
/* the same scaled by (sx, sy) about (cx, cy) and faded to alpha (the finale: he goes soft under the water) */
void draw_boss_ex(double bx, double by, double t, double walk, const CjBossPose *P, double sx, double sy, double cx, double cy, double alpha);

#endif
