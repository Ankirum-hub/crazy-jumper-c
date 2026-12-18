/* Level 10's finale (game.js startFinale, updateFinale, drawFinaleBack, drawFinaleBoss, the rescue's carry):
 * the valve sends water along the ceiling pipe, it bursts over the boss and dissolves him, the cage comes down,
 * the princess steps out and runs to the explorer (she cries if he keeps her waiting), he sweeps her up and she
 * kisses his cheek. */
#ifndef CJ_FINALE_H
#define CJ_FINALE_H

#include "fx.h"
#include "world.h"

typedef struct {
    int active;
    double t, spin, burst_x, bx, by, walk;
    double cage_x, cage_y, cage_y0;
    int freed;
    double pr_wait, pr_sob;
    int pr_cry;
    int carry;            /* he holds her: the rescue's last scene */
    double carry_t, carry_vy, carry_fl;
    int carry_face;
    double blush;
    double shake;         /* asked of the game's screen shake */
} CjFinale;

void finale_start(CjFinale *f, const CjWorld *w);
void finale_update(CjFinale *f, CjWorld *w, CjFx *fx, double dt);
/* the explorer reaches the princess */
void finale_carry(CjFinale *f, CjWorld *w, CjFx *fx);
/* 1 once the rescue's scene is over */
int  finale_done(const CjFinale *f);

/* drawing: level 10's pipe, cage, princess and valve (also before the finale); the boss going soft; the carry */
void finale_draw_back(const CjFinale *f, const CjWorld *w, const char *id, double t);
void finale_draw_boss(const CjFinale *f, double t);
void finale_draw_princess(const CjFinale *f, const CjWorld *w, double t);
void finale_draw_end_princess(const CjWorld *w, double t);
void finale_draw_carry(const CjFinale *f, const CjWorld *w, double t);

#endif
