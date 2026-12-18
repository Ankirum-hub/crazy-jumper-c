#include "explorer.h"

#include <math.h>
#include <string.h>

#include "draw.h"
#include "sprite.h"
#include "world.h"

void vis_reset(CjVis *v) {
    memset(v, 0, sizeof *v);
    v->sx = v->sy = 1;
    v->next_blink = 2;
}

void vis_step(CjVis *v, int on_ground, double vx, double dt) {
    const double k = 260, damp = 13;
    v->vsx += ((1 - v->sx) * k - v->vsx * damp) * dt; v->sx += v->vsx * dt;
    v->vsy += ((1 - v->sy) * k - v->vsy * damp) * dt; v->sy += v->vsy * dt;
    v->hat_v += (-v->hat * 400 - v->hat_v * 18) * dt; v->hat += v->hat_v * dt;
    if (on_ground) v->phase += fabs(vx) * dt * 0.085;
    v->next_blink -= dt;
    if (v->next_blink <= 0) { v->blink = 0.13; v->next_blink = 2 + cj_rand() * 3.5; }
    v->blink = fmax(0, v->blink - dt);
}

void vis_jump(CjVis *v) { v->sx = 0.74; v->sy = 1.3; v->vsx = v->vsy = 0; }
void vis_land(CjVis *v, double speed) {
    double k = fmin(1, speed / PHYS_MAX_FALL);
    v->sx = 1 + 0.38 * k; v->sy = 1 - 0.32 * k; v->vsx = v->vsy = 0; v->hat_v = -90 * k;
}
void vis_bonk(CjVis *v) { v->hat_v = 60; }

typedef struct { double fx, fy, sx, sy; int f; CjColor tint; } Rig;

/* a part whose own origin goes to (lx, ly) of his frame, turned by a */
static void part(const Rig *r, CjSprite *s, double lx, double ly, double a) {
    spr_draw_ex(s, r->fx + lx * r->sx * r->f, r->fy + ly * r->sy, a * r->f, r->sx * r->f, r->sy, r->tint, 0);
}

void draw_explorer(double fx, double fy, const CjExplorerPose *o) {
    static const char *FACES[] = {"head_normal", "head_blink", "head_shock", "head_dead", "head_love"};
    double la = 0, lb = 0, aa = 0.15, ab = -0.15, bob = 0, hy, fl;
    int tpose = !o->on_ground && o->vy >= 0;
    Rig r;
    r.fx = fx; r.fy = fy; r.sx = o->sx; r.sy = o->sy; r.f = o->facing < 0 ? -1 : 1;
    r.tint = col_alpha(0xffffffff, o->alpha);
    if (!o->on_ground) {
        double side = fmax(0, fmin(1, (fabs(o->vx) - 40) / 60)); /* 0: straight up or down, 1: well sideways */
        if (o->vy < 0) { /* going up: arms raised in a V; sideways, they swing */
            double s = sin(o->t * 12);
            la = -0.95; lb = 0.55; aa = -2.35 + (0.15 + 0.55 * s) * side; ab = 2.35 + (-2.15 - 0.75 * s) * side;
        } else { /* coming down: arms out in a T, flapping a little when going sideways */
            la = -0.3; lb = 0.4; bob = -0.4;
            aa = -CJ_PI / 2 + 0.35 * sin(o->t * 13) * side; ab = CJ_PI / 2 + 0.35 * sin(o->t * 13 + 2.4) * side;
        }
    } else if (fabs(o->vx) > 25) {
        double s = sin(o->phase);
        la = s * 0.9; lb = -s * 0.9; aa = -s * 0.95; ab = s * 0.95; bob = -fabs(cos(o->phase)) * 1.3;
    } else bob = sin(o->t * 2.4) * 0.35;
    if (o->pose == POSE_SHOCK) { la = -0.35; lb = 0.35; aa = -2.05; ab = 2.05; bob = 0; } /* arms flung up */
    else if (o->pose == POSE_FLAIL) { /* headless: arms groping about, legs walking (or dangling in a fall) */
        double s = o->on_ground ? sin(o->phase) : 0.3 * sin(o->t * 9);
        la = s * 0.75; lb = -s * 0.75; aa = -2.3 + sin(o->t * 13) * 0.6; ab = 2.1 + sin(o->t * 11 + 1) * 0.6; bob = o->on_ground ? -fabs(cos(o->phase)) : 0;
    } else if (o->pose == POSE_CARRY) { la = 0; lb = 0; aa = -1.25; ab = 1.1; bob = 0; } /* both arms under the princess he carries */
    else if (o->pose == POSE_LIMP) { /* skewered: arms and legs hang towards the ground, swinging a little */
        double h = o->hang, w = sin(o->t * 5);
        la = h + 0.25 + w * 0.12; lb = h - 0.2 - w * 0.12; aa = h + 0.5 + w * 0.15; ab = h - 0.45 - w * 0.15; bob = 0;
    } else if (o->pose == POSE_PANIC) { /* running about on fire: legs running, both arms up and flailing */
        double s = sin(o->phase), w = sin(o->t * 31);
        la = s * 0.95; lb = -s * 0.95; aa = -2.3 + w * 0.45; ab = 2.2 - w * 0.45; bob = -fabs(cos(o->phase)) * 1.4;
    } else if (o->pose == POSE_HANG) { /* hanging from a ledge by the fingertips, legs kicking */
        double k = sin(o->t * 15);
        aa = -2.9; ab = o->one_hand ? 0.35 + 0.2 * sin(o->t * 9) : 2.95; la = 0.55 * k; lb = -0.55 * k; bob = 0;
    }
    if (o->pose != POSE_NONE) tpose = 0;

    if (!tpose) part(&r, spr("explorer", "arm"), -2.5, -15.5 + bob, ab);
    part(&r, spr("explorer", "leg"), -2.3, -7.2, lb);
    part(&r, spr("explorer", "backpack"), 0, bob, 0);
    if (tpose) part(&r, spr("explorer", "arm"), -2.5, -15.5 + bob, ab); /* falling: the far arm shows over the backpack */
    part(&r, spr("explorer", "torso"), 0, bob, 0);
    part(&r, spr("explorer", "leg"), 2, -7.2, la);
    if (o->facing > 0) part(&r, spr("explorer", "holster"), 0, bob, 0); /* on his right hip: only seen when he faces right */
    fl = sin(o->t * 22) * (fabs(o->vx) > 60 || !o->on_ground ? 1.2 : 0.2);
    part(&r, spr("explorer", "scarf_knot_red"), 0, bob, 0);
    part(&r, spr("explorer", "scarf_tail_red"), -4, -17.4 + bob, atan2(fl, 5.5)); /* fluttering about the knot */
    part(&r, spr("explorer", "arm"), 2.6, -15.4 + bob, aa);
    hy = -23.2 + bob;
    if (o->headless) { /* the cut of the neck above the scarf */
        double nx = r.fx + 0.6 * r.sx * r.f, ax = fabs(r.sx), ny = r.fy + (-17.6 + bob) * r.sy;
        draw_ellipse(r.fx + 0.8 * r.sx * r.f, ny, 4.4 * ax, 1.7 * r.sy, col_alpha(0xb5322eff, o->alpha), 0);
        draw_ellipse_line(r.fx + 0.8 * r.sx * r.f, ny, 4.4 * ax, 1.7 * r.sy, 1.2, col_alpha(0x26160eff, o->alpha));
        draw_ellipse(r.fx + 0.8 * r.sx * r.f, ny - 0.2 * r.sy, 2.4 * ax, 0.8 * r.sy, col_alpha(0xe8736bff, o->alpha), 0);
        draw_ellipse(nx, ny - 0.2 * r.sy, 0.9 * ax, 0.55 * r.sy, col_alpha(0xf3ecdcff, o->alpha), 0);
        return;
    }
    part(&r, spr("explorer", FACES[o->face]), 0, hy, 0);
    if (o->blush > 0) {
        Rig b = r;
        b.tint = col_alpha(0xffffffff, o->alpha * o->blush);
        part(&b, spr("explorer", "blush"), 0, hy, 0);
    }
    if (!o->no_hat) part(&r, spr("explorer", "hat_safari"), 1.2, hy - 3.8 + o->hat, 0);
}
