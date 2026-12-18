/* The explorer drawn from his parts (drawExplorer in art.js) and the springs that squash him (game.vis). */
#ifndef CJ_EXPLORER_H
#define CJ_EXPLORER_H

#include "../platform/platform.h"

typedef struct {
    double sx, sy, vsx, vsy;  /* squash and stretch, springing back to 1 */
    double hat, hat_v;        /* the hat bouncing on his head */
    double phase;             /* walk cycle */
    double blink, next_blink;
    int last_dir;
} CjVis;

typedef enum { FACE_NORMAL, FACE_BLINK, FACE_SHOCK, FACE_DEAD, FACE_LOVE } CjFace;

/* drawExplorer's o.pose: the arms and legs of special moments */
typedef enum { POSE_NONE, POSE_SHOCK, POSE_FLAIL, POSE_CARRY, POSE_LIMP, POSE_PANIC, POSE_HANG } CjPoseKind;

typedef struct {
    int facing, on_ground;
    double sx, sy, vx, vy, phase, t, hat, alpha, blush;
    CjFace face;
    int no_hat;
    CjPoseKind pose;
    double hang;              /* POSE_LIMP: how far his limbs hang towards the ground */
    int one_hand;             /* POSE_HANG: the back hand has let go of the ledge */
    int headless;             /* the head is gone: the cut of the neck shows above the scarf */
} CjExplorerPose;

void vis_reset(CjVis *v);
/* one step of the springs (animatePlayer); returns 1 when he blinks */
void vis_step(CjVis *v, int on_ground, double vx, double dt);
void vis_jump(CjVis *v);
void vis_land(CjVis *v, double speed);
void vis_bonk(CjVis *v);

/* fx, fy: the middle of his feet */
void draw_explorer(double fx, double fy, const CjExplorerPose *o);

#endif
