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

enum { CJ_FLIP_X = 1, CJ_FLIP_Y = 2 };

/* Images: name is relative to the assets folder, without ".png"
 * (e.g. "fonts/text", "sprites/meadow/block"). Returns a handle >= 0, or -1. */
int  plat_image(const char *name);
void plat_image_size(int image, int *w, int *h);
/* src in image pixels (NULL = whole image), dst in logical pixels.
 * tint multiplies the image colour; its alpha is the opacity. */
void plat_draw_image(int image, const CjRect *src, const CjRect *dst, CjColor tint, int flags);
void plat_fill_rect(const CjRect *r, CjColor c);
void plat_clear(CjColor c);

/* Reads a whole file from the assets folder into a malloc'd, NUL-terminated
 * buffer. Returns its size, or -1. The caller frees *out with free(). */
long plat_read_asset(const char *path, char **out);

#endif
