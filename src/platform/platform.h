/* Platform layer interface.
 *
 * The game logic (src/game) is plain C99 with no SDL. It only talks to the
 * machine through the functions declared here. Each platform (SDL2 for
 * Windows/Mac/Linux today, consoles later) provides its own implementation in
 * src/platform/<name>/. Coordinates are logical pixels of the 640x480 screen;
 * the platform scales them to the real display.
 */
#ifndef CJ_PLATFORM_H
#define CJ_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

/* 0xRRGGBBAA */
typedef uint32_t CjColor;
typedef struct { float x, y, w, h; } CjRect;

/* CJ_BLEND_ATOP (triangles, inside a layer): paints only over what the layer already holds and keeps its
 * opacity (canvas "source-atop"), to tint a figure drawn there. CJ_BLEND_MUL (triangles): multiplies what is
 * already drawn by the colour (canvas "multiply" with an opaque colour). */
enum { CJ_FLIP_X = 1, CJ_FLIP_Y = 2, CJ_BLEND_ADD = 4, CJ_BLEND_ATOP = 8, CJ_BLEND_MUL = 16 };

typedef struct { float x, y; CjColor color; float u, v; } CjVertex;

/* Images: name is relative to the assets folder, without ".png"
 * (e.g. "fonts/text", "sprites/meadow/block"). Returns a handle >= 0, or -1. */
int  plat_image(const char *name);
void plat_image_size(int image, int *w, int *h);
/* src in image pixels (NULL = whole image), dst in logical pixels.
 * tint multiplies the image colour; its alpha is the opacity. */
void plat_draw_image(int image, const CjRect *src, const CjRect *dst, CjColor tint, int flags);
/* Same, turned by angle (radians, clockwise on screen) about (cx, cy), a point
 * given relative to dst's top-left corner. Flips apply before the turn. */
void plat_draw_image_ex(int image, const CjRect *src, const CjRect *dst, float angle, float cx, float cy,
                        CjColor tint, int flags);
/* Triangles with a colour per corner (gradients), textured when image >= 0
 * (u, v from 0 to 1). idx lists 3 vertex numbers per triangle. */
void plat_draw_triangles(int image, const CjVertex *v, int nv, const int *idx, int ni, int flags);
void plat_fill_rect(const CjRect *r, CjColor c);
void plat_clear(CjColor c);
/* Moves everything drawn after it by (x, y) logical pixels (the screen shake). */
void plat_set_offset(float x, float y);
/* Only draws inside r (logical pixels, moved by the offset like the rest); NULL: everywhere again. */
void plat_clip(const CjRect *r);

/* Offscreen layers (the web game's spriteCtx): an image of w x h logical pixels, at the sprites' resolution.
 * Between plat_layer_begin (which clears it) and plat_layer_end everything is drawn into it, in its own
 * logical pixels, with no offset. It is then drawn like any image, tint included. Returns a handle, or -1. */
int  plat_layer(int w, int h);
void plat_layer_begin(int layer);
void plat_layer_end(void);

/* Reads a whole file from the assets folder into a malloc'd, NUL-terminated
 * buffer. Returns its size, or -1. The caller frees *out with free(). */
long plat_read_asset(const char *path, char **out);

/* The save file (progress and settings), kept in the player's own data folder.
 * plat_load_save works like plat_read_asset; plat_store_save returns 1 on success. */
long plat_load_save(char **out);
int  plat_store_save(const char *data, long n);

/* Sounds: assets/sfx/<name>.wav (mono 16-bit). Returns a handle >= 0, or -1. */
int  plat_sound(const char *name);
/* Starts a sound at gain (1: as recorded), offset seconds into it. Returns a voice id >= 0, or -1. */
int  plat_sound_play(int sound, float gain, float offset);
void plat_sound_stop(int voice);
int  plat_sound_playing(int voice);
/* The gain over every sound (the web game's output gain); a limiter follows it, as in the web game. */
void plat_sound_volume(float gain);

/* Window and controller. */
void plat_set_fullscreen(int on);
int  plat_fullscreen(void);
/* Controller vibration: strong and weak motors 0..1, for ms milliseconds. */
void plat_rumble(float strong, float weak, int ms);

#endif
