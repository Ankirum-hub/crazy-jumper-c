/* Menu and HUD drawing: the web game's canvas UI (drawButton, hudPill, outlinedText, ...) and its HTML panels
 * (the .card overlays of style.css), drawn with the platform's triangles. */
#ifndef CJ_UI_H
#define CJ_UI_H

#include "font.h"

#define UI_NAVY 0x1a2b52ffu
#define UI_SUN 0xffd23fffu

/* rounded rectangle filled with a vertical gradient (top == bottom: plain) */
void  ui_rrect(double x, double y, double w, double h, double r, CjColor top, CjColor bottom);
/* its outline, lw wide, centred on the edge (as canvas stroke()) */
void  ui_rrect_line(double x, double y, double w, double h, double r, double lw, CjColor c);
/* a dashed outline (setLineDash) */
void  ui_rrect_dash(double x, double y, double w, double h, double r, double lw, double dash, double gap, CjColor c);
/* the size at which text fits in max_w (fitSize), from size down by 1 px */
float ui_fit(const CjFont *f, const char *text, float size, float max_w);
/* text with an outline lw wide (outlinedText); max_w > 0 shrinks it to fit */
void  ui_outlined(const CjFont *f, const char *text, double x, double y, float size, CjColor fill, CjColor stroke,
                  double lw, CjAlign align, float max_w);
/* the canvas buttons of the title and end screens (drawButton) */
void  ui_button(const CjFont *f, const char *label, double x, double y, double w, double h, int hover, int down, int focus);
/* the HUD's dark pills (hudPill) */
void  ui_pill(double x, double y, double w, double h);
/* the dark iris that closes on a point and opens again between scenes (drawIris); r: its radius */
void  ui_iris(double x, double y, double r);
/* word-wraps text in max_w: fills lines (pointers into buf) and returns their number */
int   ui_wrap(const CjFont *f, const char *text, float size, float max_w, char *buf, int bufsize, const char **lines, int max_lines);

#endif
