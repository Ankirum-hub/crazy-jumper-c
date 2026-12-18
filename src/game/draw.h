/* Drawing helpers built on the platform's rectangles, images and triangles. */
#ifndef CJ_DRAW_H
#define CJ_DRAW_H

#include "../platform/platform.h"

#define CJ_PI 3.14159265358979323846
#define CJ_TAU (2 * CJ_PI)

CjColor col_alpha(CjColor c, double a);          /* c with its alpha multiplied by a (0..1) */
CjColor col_mix(CjColor a, CjColor b, double t);
void draw_rect(double x, double y, double w, double h, CjColor c);
/* vertical gradient: top colour to bottom colour */
void draw_vgrad(double x, double y, double w, double h, CjColor top, CjColor bottom, int flags);
void draw_ellipse(double x, double y, double rx, double ry, CjColor c, int flags);
/* a ring from radius r0 (colour c0) to r1 (colour c1), as a radial gradient between two stops */
void draw_ring_grad(double x, double y, double r0, double r1, CjColor c0, CjColor c1);
void draw_ellipse_line(double x, double y, double rx, double ry, double width, CjColor c);
/* a radial glow (bright centre fading out), as glow() in art.js; additive when flags has CJ_BLEND_ADD */
void draw_glow(double x, double y, double r, CjColor c, int flags);
/* an ellipse filled with a colour that varies over it: col(x, y, u) at the points of a mesh of rings */
typedef CjColor (*CjShade)(double x, double y, const void *u);
void draw_ellipse_shaded(double x, double y, double rx, double ry, CjShade col, const void *u, int flags);
/* a canvas radial gradient: from circle (x0, y0, r0) to circle (x1, y1, r1), n colour stops */
typedef struct { double x0, y0, r0, x1, y1, r1; int n; double stop[4]; CjColor col[4]; } CjRadial;
CjColor radial_at(double x, double y, const void *radial);
/* the colour at k (0..1) along n gradient stops */
CjColor grad_at(const double *stop, const CjColor *col, int n, double k);
/* polygon fill (convex or star-shaped around its first point), points as x0, y0, x1, y1... */
void draw_poly(const double *pts, int n, CjColor c, int flags);
/* points of a quadratic curve from (x0, y0) through control (cx, cy) to (x1, y1), excluding the start */
int  quad_points(double *out, int max, double x0, double y0, double cx, double cy, double x1, double y1, int steps);
/* a thick polyline */
void draw_polyline(const double *pts, int n, double width, CjColor c, int flags);

/* the game's own random numbers (not those of the physics, which has none) */
double cj_rand(void);
void cj_srand(unsigned seed);
/* art.js's hash2 and rng (Park-Miller), for the same scenery as the web game */
double hash2(int x, int y);
typedef struct { unsigned s; } CjRng;
void   rng_seed(CjRng *r, unsigned seed);
double rng_next(CjRng *r);

#endif
