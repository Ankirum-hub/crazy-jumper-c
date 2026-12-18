/* Headless platform for unit tests: draws nothing, reads assets from disk. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform.h"

#ifndef CJ_SOURCE_ASSETS
#define CJ_SOURCE_ASSETS "assets"
#endif

int plat_image(const char *name) { (void)name; return 0; }
void plat_image_size(int image, int *w, int *h) { (void)image; *w = *h = 0; }
void plat_draw_image(int image, const CjRect *src, const CjRect *dst, CjColor tint, int flags) {
    (void)image; (void)src; (void)dst; (void)tint; (void)flags;
}
void plat_draw_image_ex(int image, const CjRect *src, const CjRect *dst, float angle, float cx, float cy,
                        CjColor tint, int flags) {
    (void)image; (void)src; (void)dst; (void)angle; (void)cx; (void)cy; (void)tint; (void)flags;
}
void plat_draw_triangles(int image, const CjVertex *v, int nv, const int *idx, int ni, int flags) {
    (void)image; (void)v; (void)nv; (void)idx; (void)ni; (void)flags;
}
void plat_fill_rect(const CjRect *r, CjColor c) { (void)r; (void)c; }
void plat_clear(CjColor c) { (void)c; }
void plat_set_offset(float x, float y) { (void)x; (void)y; }
void plat_clip(const CjRect *r) { (void)r; }
int  plat_layer(int w, int h) { (void)w; (void)h; return -1; }
void plat_layer_begin(int layer) { (void)layer; }
void plat_layer_end(void) {}

long plat_read_asset(const char *path, char **out) {
    char full[1024];
    FILE *f;
    long n;
    snprintf(full, sizeof full, "%s/%s", CJ_SOURCE_ASSETS, path);
    *out = NULL;
    if (!(f = fopen(full, "rb"))) return -1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    *out = (char *)malloc((size_t)n + 1);
    if (!*out || fread(*out, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(*out); *out = NULL; return -1; }
    (*out)[n] = 0;
    fclose(f);
    return n;
}

/* the save lives in memory: each test starts from a blank one */
static char *save_buf;
static long save_len = -1;
long plat_load_save(char **out) {
    *out = NULL;
    if (save_len < 0) return -1;
    if (!(*out = (char *)malloc((size_t)save_len + 1))) return -1;
    memcpy(*out, save_buf, (size_t)save_len);
    (*out)[save_len] = 0;
    return save_len;
}
int plat_store_save(const char *data, long n) {
    char *b = (char *)realloc(save_buf, (size_t)n + 1);
    if (!b) return 0;
    memcpy(b, data, (size_t)n);
    save_buf = b; save_len = n;
    return 1;
}
static int fullscreen;
void plat_set_fullscreen(int on) { fullscreen = on; }
int plat_fullscreen(void) { return fullscreen; }
void plat_rumble(float strong, float weak, int ms) { (void)strong; (void)weak; (void)ms; }

/* sounds: nothing is heard; the last sounds started are kept for the tests */
char plat_null_sounds[16][16];
int plat_null_nsounds;
static char sound_names[128][16];
static int nsound_names;
int plat_sound(const char *name) {
    int i;
    for (i = 0; i < nsound_names; i++) if (strcmp(sound_names[i], name) == 0) return i;
    if (nsound_names >= 128) return -1;
    snprintf(sound_names[nsound_names], sizeof sound_names[0], "%s", name);
    return nsound_names++;
}
int plat_sound_play(int sound, float gain, float offset) {
    (void)gain; (void)offset;
    if (sound < 0 || sound >= nsound_names) return -1;
    memmove(plat_null_sounds[1], plat_null_sounds[0], sizeof plat_null_sounds - sizeof plat_null_sounds[0]);
    snprintf(plat_null_sounds[0], sizeof plat_null_sounds[0], "%s", sound_names[sound]);
    if (plat_null_nsounds < 16) plat_null_nsounds++;
    return sound;
}
void plat_sound_stop(int voice) { (void)voice; }
int plat_sound_playing(int voice) { return voice >= 0; } /* nothing ends: sounds last for ever here */
void plat_sound_volume(float gain) { (void)gain; }
