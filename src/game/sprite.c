#include "sprite.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_GROUPS 48
#define MAX_PER_GROUP 256

typedef struct {
    char name[40];
    int n, loaded;
    CjSprite s[MAX_PER_GROUP];
} Group;

static Group groups[MAX_GROUPS];
static int ngroups;

static Group *group(const char *name) {
    char path[96], *text = NULL, *p;
    Group *g;
    int i;
    for (i = 0; i < ngroups; i++)
        if (strcmp(groups[i].name, name) == 0) return &groups[i];
    if (ngroups >= MAX_GROUPS) return NULL;
    g = &groups[ngroups++];
    memset(g, 0, sizeof *g);
    snprintf(g->name, sizeof g->name, "%s", name);
    snprintf(path, sizeof path, "sprites/%s/sprites.txt", name);
    if (plat_read_asset(path, &text) < 0) return g;
    for (p = text; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
        CjSprite *s;
        if (*p == '#' || *p == '\n' || g->n >= MAX_PER_GROUP) continue;
        s = &g->s[g->n];
        if (sscanf(p, "%31s %f %f", s->name, &s->ox, &s->oy) == 3) { s->image = -2; g->n++; }
    }
    free(text);
    g->loaded = 1;
    return g;
}

CjSprite *spr(const char *gname, const char *name) {
    Group *g = group(gname);
    int i;
    if (!g) return NULL;
    for (i = 0; i < g->n; i++)
        if (strcmp(g->s[i].name, name) == 0) {
            CjSprite *s = &g->s[i];
            if (s->image == -2) {
                char path[96];
                int w, h;
                snprintf(path, sizeof path, "sprites/%s/%s", gname, name);
                s->image = plat_image(path);
                plat_image_size(s->image, &w, &h);
                s->w = (float)w / CJ_SPRITE_SCALE;
                s->h = (float)h / CJ_SPRITE_SCALE;
            }
            return s->image >= 0 ? s : NULL;
        }
    return NULL;
}

void spr_draw(CjSprite *s, double x, double y, CjColor tint) {
    CjRect d;
    if (!s) return;
    d.x = (float)(x + s->ox); d.y = (float)(y + s->oy); d.w = s->w; d.h = s->h;
    plat_draw_image(s->image, NULL, &d, tint, 0);
}

void spr_draw_ex(CjSprite *s, double x, double y, double angle, double sx, double sy, CjColor tint, int flags) {
    CjRect d;
    double ax = fabs(sx), px, py;
    int flip = sx < 0;
    if (!s) return;
    d.w = (float)(s->w * ax);
    d.h = (float)(s->h * sy);
    px = flip ? (s->ox + s->w) * ax : -s->ox * ax;  /* the origin point inside the drawn rectangle */
    py = -s->oy * sy;
    d.x = (float)(x - px);
    d.y = (float)(y - py);
    plat_draw_image_ex(s->image, NULL, &d, (float)angle, (float)px, (float)py, tint, flags | (flip ? CJ_FLIP_X : 0));
}

void spr_draw_rect(CjSprite *s, double x, double y, double w, double h, CjColor tint, int flags) {
    CjRect d;
    if (!s) return;
    d.x = (float)x; d.y = (float)y; d.w = (float)w; d.h = (float)h;
    plat_draw_image_ex(s->image, NULL, &d, 0, 0, 0, tint, flags);
}

void spr_draw_sub(CjSprite *s, double u, double v, double uw, double vh, double x, double y, double angle, CjColor tint) {
    CjRect src, d;
    if (!s || s->image < 0) return;
    src.x = (float)(u * 2); src.y = (float)(v * 2); src.w = (float)(uw * 2); src.h = (float)(vh * 2); /* images are 2x */
    d.x = (float)(x - uw / 2); d.y = (float)(y - vh / 2); d.w = (float)uw; d.h = (float)vh;
    plat_draw_image_ex(s->image, &src, &d, (float)angle, (float)(uw / 2), (float)(vh / 2), tint, 0);
}
