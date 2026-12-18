/* SDL2 platform layer: Windows, macOS and Linux. */
#include <SDL.h>
#include <SDL_image.h>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../game/cj.h"
#include "../../game/game.h"
#include "../../game/menu.h"
#include "../platform.h"

#define MAX_IMAGES 2048
#define LAYER_SCALE 2   /* texels per logical pixel in a layer, as the sprites */
#define FPS_CAP 240

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_GameController *pad;
static char assets_dir[1024];

/* premul: a layer, whose colours are premultiplied by their opacity (drawing over a clear texture gives that) */
static struct { char name[96]; SDL_Texture *tex; int w, h, premul; } images[MAX_IMAGES];
static int image_count;
static SDL_BlendMode bm_premul, bm_premul_add, bm_atop;
static int layer_on;

static void init_blend_modes(void) {
    bm_premul = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                                           SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
    bm_premul_add = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD,
                                               SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
    /* source-atop with premultiplied source colours: c * dst alpha + dst * (1 - a); the alpha stays */
    bm_atop = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_DST_ALPHA, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                                         SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
}

/* the blend mode of an image drawn with flags; a renderer without custom modes falls back to plain blending */
static void texture_blend(int image, int flags) {
    SDL_Texture *t = images[image].tex;
    SDL_BlendMode m = (flags & CJ_BLEND_ADD) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND;
    if (images[image].premul) m = (flags & CJ_BLEND_ADD) ? bm_premul_add : bm_premul;
    if (SDL_SetTextureBlendMode(t, m) != 0) SDL_SetTextureBlendMode(t, (flags & CJ_BLEND_ADD) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
}

/* ---- platform.h ---- */

static void set_color(CjColor c) {
    SDL_SetRenderDrawColor(renderer, c >> 24, (c >> 16) & 255, (c >> 8) & 255, c & 255);
}

int plat_image(const char *name) {
    char path[1200];
    SDL_Surface *s;
    int i;
    for (i = 0; i < image_count; i++)
        if (strcmp(images[i].name, name) == 0) return images[i].tex ? i : -1;
    if (image_count >= MAX_IMAGES) return -1;
    i = image_count++;
    snprintf(images[i].name, sizeof images[i].name, "%s", name);
    snprintf(path, sizeof path, "%s%s.png", assets_dir, name);
    s = IMG_Load(path);
    if (!s) { SDL_Log("image %s: %s", path, IMG_GetError()); return -1; }
    images[i].tex = SDL_CreateTextureFromSurface(renderer, s);
    images[i].w = s->w;
    images[i].h = s->h;
    SDL_FreeSurface(s);
    if (images[i].tex) SDL_SetTextureBlendMode(images[i].tex, SDL_BLENDMODE_BLEND);
    return images[i].tex ? i : -1;
}

void plat_image_size(int image, int *w, int *h) {
    *w = *h = 0;
    if (image < 0 || image >= image_count) return;
    *w = images[image].w;
    *h = images[image].h;
}

static float off_x, off_y;

void plat_set_offset(float x, float y) { off_x = x; off_y = y; }

void plat_draw_image_ex(int image, const CjRect *src, const CjRect *dst, float angle, float cx, float cy,
                        CjColor tint, int flags) {
    SDL_Rect s;
    SDL_FRect d;
    SDL_FPoint c;
    SDL_Texture *t;
    if (image < 0 || image >= image_count || !(t = images[image].tex)) return;
    if (src) { s.x = (int)src->x; s.y = (int)src->y; s.w = (int)src->w; s.h = (int)src->h; }
    d.x = dst->x + off_x; d.y = dst->y + off_y; d.w = dst->w; d.h = dst->h;
    c.x = cx; c.y = cy;
    if (images[image].premul) { /* the opacity scales the colours too */
        unsigned a = tint & 255;
        SDL_SetTextureColorMod(t, (Uint8)((tint >> 24) * a / 255), (Uint8)(((tint >> 16) & 255) * a / 255), (Uint8)(((tint >> 8) & 255) * a / 255));
    } else SDL_SetTextureColorMod(t, tint >> 24, (tint >> 16) & 255, (tint >> 8) & 255);
    SDL_SetTextureAlphaMod(t, tint & 255);
    texture_blend(image, flags);
    SDL_RenderCopyExF(renderer, t, src ? &s : NULL, &d, angle * (180.0 / M_PI), &c,
                      (SDL_RendererFlip)(((flags & CJ_FLIP_X) ? SDL_FLIP_HORIZONTAL : 0) |
                                         ((flags & CJ_FLIP_Y) ? SDL_FLIP_VERTICAL : 0)));
}

void plat_draw_image(int image, const CjRect *src, const CjRect *dst, CjColor tint, int flags) {
    plat_draw_image_ex(image, src, dst, 0, 0, 0, tint, flags);
}

void plat_draw_triangles(int image, const CjVertex *v, int nv, const int *idx, int ni, int flags) {
    static SDL_Vertex buf[4096];
    SDL_Texture *t = NULL;
    int i;
    int premul = (flags & CJ_BLEND_ATOP) || (image >= 0 && image < image_count && images[image].premul);
    if (nv > 4096) nv = 4096;
    for (i = 0; i < nv; i++) {
        unsigned a = v[i].color & 255, k = premul ? a : 255;
        buf[i].position.x = v[i].x + off_x;
        buf[i].position.y = v[i].y + off_y;
        buf[i].color.r = (Uint8)((v[i].color >> 24) * k / 255);
        buf[i].color.g = (Uint8)(((v[i].color >> 16) & 255) * k / 255);
        buf[i].color.b = (Uint8)(((v[i].color >> 8) & 255) * k / 255);
        buf[i].color.a = (Uint8)a;
        buf[i].tex_coord.x = v[i].u;
        buf[i].tex_coord.y = v[i].v;
    }
    if (image >= 0 && image < image_count) {
        t = images[image].tex;
        if (t) {
            SDL_SetTextureColorMod(t, 255, 255, 255);
            SDL_SetTextureAlphaMod(t, 255);
            texture_blend(image, flags);
        }
    }
    if (flags & CJ_BLEND_ATOP) {
        if (t || SDL_SetRenderDrawBlendMode(renderer, bm_atop) != 0) return; /* no custom modes: no tint */
    } else SDL_SetRenderDrawBlendMode(renderer, (flags & CJ_BLEND_MUL) ? SDL_BLENDMODE_MOD : (flags & CJ_BLEND_ADD) ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(renderer, t, buf, nv, idx, ni);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

void plat_fill_rect(const CjRect *r, CjColor c) {
    SDL_FRect f;
    f.x = r->x + off_x; f.y = r->y + off_y; f.w = r->w; f.h = r->h;
    set_color(c);
    SDL_RenderFillRectF(renderer, &f);
}

void plat_clear(CjColor c) {
    set_color(c);
    SDL_RenderClear(renderer);
}

void plat_clip(const CjRect *r) {
    SDL_Rect c;
    if (!r) { SDL_RenderSetClipRect(renderer, NULL); return; }
    c.x = (int)floorf(r->x + off_x); c.y = (int)floorf(r->y + off_y);
    c.w = (int)ceilf(r->x + off_x + r->w) - c.x; c.h = (int)ceilf(r->y + off_y + r->h) - c.y;
    if (c.w < 0) c.w = 0;
    if (c.h < 0) c.h = 0;
    SDL_RenderSetClipRect(renderer, &c);
}

int plat_layer(int w, int h) {
    int i;
    if (image_count >= MAX_IMAGES) return -1;
    i = image_count;
    images[i].tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w * LAYER_SCALE, h * LAYER_SCALE);
    if (!images[i].tex) { SDL_Log("layer: %s", SDL_GetError()); return -1; }
    snprintf(images[i].name, sizeof images[i].name, "#layer%d", i);
    images[i].w = w * LAYER_SCALE;
    images[i].h = h * LAYER_SCALE;
    images[i].premul = 1;
    image_count++;
    return i;
}

static float layer_off_x, layer_off_y;

void plat_layer_begin(int layer) {
    if (layer < 0 || layer >= image_count || !images[layer].premul || layer_on) return;
    if (SDL_SetRenderTarget(renderer, images[layer].tex) != 0) return;
    layer_on = 1;
    layer_off_x = off_x; layer_off_y = off_y;
    off_x = off_y = 0;
    SDL_RenderSetScale(renderer, LAYER_SCALE, LAYER_SCALE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);
}

void plat_layer_end(void) {
    if (!layer_on) return;
    layer_on = 0;
    SDL_SetRenderTarget(renderer, NULL); /* back to the window, its logical size and scale */
    off_x = layer_off_x; off_y = layer_off_y;
}

long plat_read_asset(const char *path, char **out) {
    char full[1200];
    size_t n = 0;
    snprintf(full, sizeof full, "%s%s", assets_dir, path);
    *out = (char *)SDL_LoadFile(full, &n);
    if (!*out) return -1;
    {   /* hand back a malloc'd copy so the game frees it with free() */
        char *copy = (char *)malloc(n + 1);
        if (!copy) { SDL_free(*out); *out = NULL; return -1; }
        memcpy(copy, *out, n);
        copy[n] = 0;
        SDL_free(*out);
        *out = copy;
    }
    return (long)n;
}

/* ---- setup ---- */

static int dir_has_assets(const char *dir) {
    char p[1200];
    SDL_RWops *f;
    snprintf(p, sizeof p, "%sfonts/text.fnt", dir);
    f = SDL_RWFromFile(p, "rb");
    if (f) SDL_RWclose(f);
    return f != NULL;
}

static void find_assets(void) {
    char *base = SDL_GetBasePath(); /* next to the exe, or Contents/Resources/ in a Mac .app */
    if (base) {
        snprintf(assets_dir, sizeof assets_dir, "%sassets/", base);
        SDL_free(base);
        if (dir_has_assets(assets_dir)) return;
    }
#ifdef CJ_SOURCE_ASSETS
    snprintf(assets_dir, sizeof assets_dir, "%s/", CJ_SOURCE_ASSETS); /* running from the build folder */
    if (dir_has_assets(assets_dir)) return;
#endif
    snprintf(assets_dir, sizeof assets_dir, "assets/");
}

static void open_first_pad(void) {
    int i;
    if (pad) return;
    for (i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i)) != NULL) return;
}

static uint32_t read_keys(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    uint32_t m = 0;
    if (k[SDL_SCANCODE_LEFT] || k[SDL_SCANCODE_A]) m |= CJ_K_LEFT;
    if (k[SDL_SCANCODE_RIGHT] || k[SDL_SCANCODE_D]) m |= CJ_K_RIGHT;
    if (k[SDL_SCANCODE_UP] || k[SDL_SCANCODE_W]) m |= CJ_K_UP;
    if (k[SDL_SCANCODE_DOWN] || k[SDL_SCANCODE_S]) m |= CJ_K_DOWN;
    if (k[SDL_SCANCODE_SPACE]) m |= CJ_K_SPACE;
    if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER]) m |= CJ_K_ENTER;
    if (k[SDL_SCANCODE_ESCAPE]) m |= CJ_K_ESC;
    if (k[SDL_SCANCODE_P]) m |= CJ_K_P;
    if (k[SDL_SCANCODE_R]) m |= CJ_K_R;
    if (k[SDL_SCANCODE_H]) m |= CJ_K_H;
    if (k[SDL_SCANCODE_O]) m |= CJ_K_O;
    if (k[SDL_SCANCODE_M]) m |= CJ_K_M;
    return m;
}

static void read_pad(CjRawInput *r) {
    static const struct { SDL_GameControllerButton b; uint32_t bit; } MAP[] = {
        {SDL_CONTROLLER_BUTTON_A, CJ_P_SOUTH}, {SDL_CONTROLLER_BUTTON_B, CJ_P_EAST},
        {SDL_CONTROLLER_BUTTON_X, CJ_P_WEST}, {SDL_CONTROLLER_BUTTON_Y, CJ_P_NORTH},
        {SDL_CONTROLLER_BUTTON_START, CJ_P_START}, {SDL_CONTROLLER_BUTTON_BACK, CJ_P_BACK},
        {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, CJ_P_LB}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, CJ_P_RB},
        {SDL_CONTROLLER_BUTTON_DPAD_LEFT, CJ_P_DLEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, CJ_P_DRIGHT},
        {SDL_CONTROLLER_BUTTON_DPAD_UP, CJ_P_DUP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, CJ_P_DDOWN},
    };
    size_t i;
    r->pad = 0;
    r->lx = r->ly = 0;
    r->pad_connected = pad != NULL;
    if (!pad) return;
    for (i = 0; i < sizeof MAP / sizeof MAP[0]; i++)
        if (SDL_GameControllerGetButton(pad, MAP[i].b)) r->pad |= MAP[i].bit;
    r->lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
    r->ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
}

int plat_fullscreen(void) { return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0; }

void plat_set_fullscreen(int on) {
    if (on != plat_fullscreen()) SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

void plat_rumble(float strong, float weak, int ms) {
    if (pad) SDL_GameControllerRumble(pad, (Uint16)(strong * 65535), (Uint16)(weak * 65535), (Uint32)ms);
}

/* the save: save.txt in the player's data folder (AppData, Application Support, ~/.local/share) */
static const char *save_path(const char *file) {
    static char path[1200];
    char *dir = SDL_GetPrefPath("Anki", "CrazyJumper");
    if (!dir) return NULL;
    snprintf(path, sizeof path, "%s%s", dir, file);
    SDL_free(dir);
    return path;
}

long plat_load_save(char **out) {
    const char *path = save_path("save.txt");
    SDL_RWops *f;
    Sint64 n;
    *out = NULL;
    if (!path || !(f = SDL_RWFromFile(path, "rb"))) return -1;
    n = SDL_RWsize(f);
    if (n < 0 || n > (1 << 20) || !(*out = (char *)malloc((size_t)n + 1))) { SDL_RWclose(f); return -1; }
    if (SDL_RWread(f, *out, 1, (size_t)n) != (size_t)n) { SDL_RWclose(f); free(*out); *out = NULL; return -1; }
    (*out)[n] = 0;
    SDL_RWclose(f);
    return (long)n;
}

int plat_store_save(const char *data, long n) {
    /* written to a new file first, then put in place: a crash never leaves half a save */
    char tmp[1200], dst[1200];
    const char *p = save_path("save.tmp");
    SDL_RWops *f;
    if (!p) return 0;
    snprintf(tmp, sizeof tmp, "%s", p);
    snprintf(dst, sizeof dst, "%s", save_path("save.txt"));
    if (!(f = SDL_RWFromFile(tmp, "wb"))) return 0;
    if (SDL_RWwrite(f, data, 1, (size_t)n) != (size_t)n) { SDL_RWclose(f); return 0; }
    SDL_RWclose(f);
    remove(dst); /* rename() does not replace a file on Windows */
    return rename(tmp, dst) == 0;
}

static void toggle_fullscreen(void) { plat_set_fullscreen(!plat_fullscreen()); }

/* ---- sound: a small mixer of its own (no SDL_mixer), mono voices at 44.1 kHz, then the web game's output chain:
   a gain (the volume) and a DynamicsCompressor (threshold -10 dB, ratio 12, attack 2 ms, release 150 ms, with
   its automatic make-up gain) ---- */
#define MAX_SOUNDS 128
#define MAX_VOICES 32
#define AUDIO_RATE 44100

static SDL_AudioDeviceID audio_dev;
static struct { char name[32]; float *data; int len; } sounds[MAX_SOUNDS];
static int sound_count;
static struct { int sound, pos, gen, on; float gain; } voices[MAX_VOICES];
static float master_gain = 1.125f, lim_env;

static void audio_callback(void *user, Uint8 *stream, int bytes) {
    static const float THR = 0.316228f, RATIO = 12, MAKEUP = 1.8838f;
    float *out = (float *)stream;
    int frames = bytes / (int)(2 * sizeof(float)), i, v;
    const float att = 0.98872f, rel = 0.99985f; /* exp(-1 / (time x rate)) */
    (void)user;
    for (i = 0; i < frames; i++) {
        float x = 0, d, g = 1;
        for (v = 0; v < MAX_VOICES; v++) {
            if (!voices[v].on) continue;
            x += sounds[voices[v].sound].data[voices[v].pos] * voices[v].gain;
            if (++voices[v].pos >= sounds[voices[v].sound].len) voices[v].on = 0;
        }
        x *= master_gain;
        d = fabsf(x);
        lim_env = d > lim_env ? att * lim_env + (1 - att) * d : rel * lim_env + (1 - rel) * d;
        if (lim_env > THR) g = THR * powf(lim_env / THR, 1 / RATIO) / lim_env;
        x *= g * MAKEUP;
        if (x > 1) x = 1;
        if (x < -1) x = -1;
        out[i * 2] = out[i * 2 + 1] = x;
    }
}

static void open_audio(void) {
    SDL_AudioSpec want, have;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { SDL_Log("audio: %s", SDL_GetError()); return; } /* no sound card: a silent game */
    SDL_zero(want);
    want.freq = AUDIO_RATE; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 1024;
    want.callback = audio_callback;
    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0); /* SDL converts to the device's own format */
    if (!audio_dev) { SDL_Log("audio: %s", SDL_GetError()); return; }
    SDL_PauseAudioDevice(audio_dev, 0);
}

int plat_sound(const char *name) {
    char path[1200];
    SDL_AudioSpec spec;
    Uint8 *buf;
    Uint32 len;
    SDL_AudioCVT cvt;
    int i;
    for (i = 0; i < sound_count; i++)
        if (strcmp(sounds[i].name, name) == 0) return sounds[i].data ? i : -1;
    if (!audio_dev || sound_count >= MAX_SOUNDS) return -1;
    i = sound_count++;
    snprintf(sounds[i].name, sizeof sounds[i].name, "%s", name);
    snprintf(path, sizeof path, "%ssfx/%s.wav", assets_dir, name);
    if (!SDL_LoadWAV(path, &spec, &buf, &len)) { SDL_Log("sound %s: %s", path, SDL_GetError()); return -1; }
    if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq, AUDIO_F32SYS, 1, AUDIO_RATE) < 0) { SDL_FreeWAV(buf); return -1; }
    cvt.len = (int)len;
    cvt.buf = (Uint8 *)SDL_malloc((size_t)len * (size_t)cvt.len_mult);
    if (!cvt.buf) { SDL_FreeWAV(buf); return -1; }
    SDL_memcpy(cvt.buf, buf, len);
    SDL_FreeWAV(buf);
    if (cvt.needed && SDL_ConvertAudio(&cvt) < 0) { SDL_free(cvt.buf); return -1; }
    sounds[i].data = (float *)cvt.buf;
    sounds[i].len = (cvt.needed ? cvt.len_cvt : cvt.len) / (int)sizeof(float);
    return sounds[i].len > 0 ? i : -1;
}

int plat_sound_play(int sound, float gain, float offset) {
    int v, pick = -1, start;
    if (!audio_dev || sound < 0 || sound >= sound_count || !sounds[sound].data) return -1;
    start = (int)(offset * AUDIO_RATE);
    if (start >= sounds[sound].len) return -1;
    SDL_LockAudioDevice(audio_dev);
    for (v = 0; v < MAX_VOICES; v++) if (!voices[v].on) { pick = v; break; }
    if (pick < 0) { /* all busy: the one nearest its end makes room */
        int best = -1;
        for (v = 0; v < MAX_VOICES; v++) {
            int left = sounds[voices[v].sound].len - voices[v].pos;
            if (pick < 0 || left < best) { best = left; pick = v; }
        }
    }
    voices[pick].sound = sound; voices[pick].pos = start; voices[pick].gain = gain; voices[pick].on = 1;
    voices[pick].gen = (voices[pick].gen + 1) & 0xffff;
    SDL_UnlockAudioDevice(audio_dev);
    return pick | (voices[pick].gen << 8);
}

static int voice_slot(int id) {
    int v = id & 0xff;
    return id >= 0 && v < MAX_VOICES && voices[v].gen == ((id >> 8) & 0xffff) ? v : -1;
}

void plat_sound_stop(int id) {
    int v;
    if (!audio_dev) return;
    SDL_LockAudioDevice(audio_dev);
    if ((v = voice_slot(id)) >= 0) voices[v].on = 0;
    SDL_UnlockAudioDevice(audio_dev);
}

int plat_sound_playing(int id) {
    int v = voice_slot(id);
    return v >= 0 && voices[v].on;
}

void plat_sound_volume(float gain) {
    if (audio_dev) SDL_LockAudioDevice(audio_dev);
    master_gain = gain;
    if (audio_dev) SDL_UnlockAudioDevice(audio_dev);
}

/* --press: the keys held during the frame [t, t + dt) */
static uint32_t script_keys(const char *script, double t, double dt) {
    static const struct { const char *name; uint32_t bit; } K[] = {
        {"left", CJ_K_LEFT}, {"right", CJ_K_RIGHT}, {"up", CJ_K_UP}, {"down", CJ_K_DOWN}, {"space", CJ_K_SPACE},
        {"enter", CJ_K_ENTER}, {"esc", CJ_K_ESC}, {"p", CJ_K_P}, {"r", CJ_K_R}, {"h", CJ_K_H}, {"o", CJ_K_O}, {"m", CJ_K_M},
    };
    uint32_t m = 0;
    const char *p = script;
    while (*p) {
        char name[16];
        double at;
        size_t k;
        if (sscanf(p, "%15[a-z]@%lf", name, &at) == 2 && at >= t && at < t + dt)
            for (k = 0; k < sizeof K / sizeof K[0]; k++) if (strcmp(K[k].name, name) == 0) m |= K[k].bit;
        p = strchr(p, ',');
        if (!p) break;
        p++;
    }
    return m;
}

int main(int argc, char **argv) {
    static CjGame game;
    SDL_DisplayMode dm;
    int scale = 1, shot_frames = 0;
    const char *shot = NULL, *level = NULL, *presses = NULL;
    double shot_time = 0, place_x = -1, place_y = -1, run_time = 0, live_t = 0;
    Uint64 last, freq;
    double dt_prev = 1.0 / 60;
    float mouse_x = -99, mouse_y = -99;
    int mouse_in = 0, mouse_down = 0;
    int i;

    for (i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--screenshot") == 0) shot = argv[i + 1]; /* save one frame and quit (tests) */
        if (strcmp(argv[i], "--level") == 0) level = argv[i + 1];      /* start in this level (L1..L10, C1, C2) */
        if (strcmp(argv[i], "--shot-time") == 0) shot_time = atof(argv[i + 1]); /* play that many seconds first */
        if (strcmp(argv[i], "--place") == 0) sscanf(argv[i + 1], "%lf,%lf", &place_x, &place_y); /* put him there */
        if (strcmp(argv[i], "--run-time") == 0) run_time = atof(argv[i + 1]); /* play live for that long, then quit (with --press: sound checks) */
        if (strcmp(argv[i], "--press") == 0) presses = argv[i + 1]; /* keys pressed during --shot-time: "enter@0.5,o@2" */
    }

    /* controller buttons by position: the bottom face button is always "A" */
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Crazy Jumper", SDL_GetError(), NULL);
        return 1;
    }
    IMG_Init(IMG_INIT_PNG);
    find_assets();

    if (SDL_GetDesktopDisplayMode(0, &dm) == 0)
        while ((scale + 1) * CJ_W <= dm.w * 0.9 && (scale + 1) * CJ_H <= dm.h * 0.85) scale++;
    window = SDL_CreateWindow("Crazy Jumper", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              CJ_W * scale, CJ_H * scale, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) { SDL_Log("window: %s", SDL_GetError()); return 1; }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer) { SDL_Log("renderer: %s", SDL_GetError()); return 1; }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderSetLogicalSize(renderer, CJ_W, CJ_H); /* 4:3 with black bars, sprites keep their full resolution */
    init_blend_modes();

    open_first_pad();
    if (!shot) open_audio(); /* the captures stay silent */
    game_init(&game, level);
    if (place_x >= 0) {
        game.world.player.x = game.world.player.px = place_x;
        game.world.player.y = game.world.player.py = place_y;
        game.world.player.on_ground = grounded(&game.world, &game.world.player);
    }
    if (shot && shot_time > 0) { /* idle play up to the moment to capture */
        CjRawInput idle;
        double t = 0;
        memset(&idle, 0, sizeof idle);
        while (t < shot_time) {
            idle.keys = presses ? script_keys(presses, t, 1.0 / 60) : 0;
            game_frame(&game, &idle, 1.0 / 60);
            t += 1.0 / 60;
        }
    }

    freq = SDL_GetPerformanceFrequency();
    last = SDL_GetPerformanceCounter();
    while (!game.quit) {
        SDL_Event e;
        CjRawInput raw;
        Uint64 now;
        double dt;
        memset(&raw, 0, sizeof raw);
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: game.quit = 1; break;
            case SDL_KEYDOWN:
                if (!e.key.repeat && (e.key.keysym.sym == SDLK_F11 ||
                    (e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))))
                    toggle_fullscreen();
                break;
            case SDL_MOUSEMOTION: /* in logical pixels: SDL_RenderSetLogicalSize converts them */
                raw.mouse_moved += sqrtf((float)(e.motion.xrel * e.motion.xrel + e.motion.yrel * e.motion.yrel));
                mouse_x = (float)e.motion.x; mouse_y = (float)e.motion.y; mouse_in = 1;
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_LEFT) {
                    mouse_x = (float)e.button.x; mouse_y = (float)e.button.y; mouse_in = 1;
                    mouse_down = 1; raw.mouse_clicked = 1;
                }
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT) mouse_down = 0;
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_LEAVE) mouse_in = 0;
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && !shot) menu_focus_lost(&game);
                break;
            case SDL_CONTROLLERDEVICEADDED: open_first_pad(); break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad && !SDL_GameControllerGetAttached(pad)) {
                    SDL_GameControllerClose(pad);
                    pad = NULL;
                    open_first_pad();
                }
                break;
            default: break;
            }
        }
        raw.mouse_x = mouse_x; raw.mouse_y = mouse_y; raw.mouse_in = mouse_in; raw.mouse_down = mouse_down;
        raw.keys = read_keys();
        if (presses && !shot) raw.keys |= script_keys(presses, live_t, dt_prev);
        read_pad(&raw);

        now = SDL_GetPerformanceCounter();
        dt = (double)(now - last) / (double)freq;
        if (dt < 1.0 / FPS_CAP) {   /* no vsync (or a 300 Hz+ screen): keep to the FPS cap */
            SDL_Delay((Uint32)((1.0 / FPS_CAP - dt) * 1000));
            now = SDL_GetPerformanceCounter();
            dt = (double)(now - last) / (double)freq;
        }
        last = now;
        dt_prev = dt;
        live_t += dt;
        if (run_time > 0 && live_t >= run_time) game.quit = 1;

        game_frame(&game, &raw, dt);
        SDL_ShowCursor(input_cursor_visible(&game.input) ? SDL_ENABLE : SDL_DISABLE);
        game_render(&game);

        if (shot && ++shot_frames == 3) {
            int w, h;
            SDL_Surface *s;
            SDL_GetRendererOutputSize(renderer, &w, &h);
            s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
            SDL_SaveBMP(s, shot);
            SDL_FreeSurface(s);
            game.quit = 1;
        }
        SDL_RenderPresent(renderer);
    }

    if (audio_dev) SDL_CloseAudioDevice(audio_dev);
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    IMG_Quit();
    SDL_Quit();
    return 0;
}
