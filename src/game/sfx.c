#include "sfx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/platform.h"

#define MAX_SFX 128

static struct { char name[16]; float gain; int handle; } sounds[MAX_SFX];
static int nsounds, muted, alarm_voice = -1;

void sfx_init(void) {
    char *text = NULL, *p;
    nsounds = 0;
    alarm_voice = -1;
    if (plat_read_asset("sfx/sfx.txt", &text) < 0 || !text) return;
    for (p = text; p && *p && nsounds < MAX_SFX; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
        char name[16];
        float gain;
        if (*p == '#' || sscanf(p, "%15s %f", name, &gain) != 2) continue;
        snprintf(sounds[nsounds].name, sizeof sounds[0].name, "%s", name);
        sounds[nsounds].gain = gain;
        sounds[nsounds].handle = -2; /* loaded when first played */
        nsounds++;
    }
    free(text);
}

void sfx_settings(int m, int volume) {
    double v = volume < 0 ? 0 : volume > 100 ? 100 : volume;
    muted = m;
    plat_sound_volume(m ? 0.0f : (float)(2 * (v / 100) * (v / 100)));
    if (m) sfx_stop_alarm();
}

static int start(const char *name, double k, double offset) {
    int i;
    if (muted) return -1;
    for (i = 0; i < nsounds; i++)
        if (strcmp(sounds[i].name, name) == 0) {
            if (sounds[i].handle == -2) sounds[i].handle = plat_sound(name);
            return sounds[i].handle < 0 ? -1 : plat_sound_play(sounds[i].handle, (float)(sounds[i].gain * k), (float)offset);
        }
    return -1;
}

void sfx_play(const char *name) { start(name, 1, 0); }

void sfx_play_k(const char *name, double k) {
    if (strcmp(name, "land") == 0) k = (0.05 + 0.2 * k) / 0.25; /* noise(0.09, 0.05 + 0.2 * k, ...), recorded with k = 1 */
    else if (strcmp(name, "tok") == 0) k = (0.12 + 0.16 * k) / 0.28; /* tone(..., 0.12 + 0.16 * k) and its click */
    start(name, k, 0);
}

void sfx_alarm(double s) {
    if (alarm_voice >= 0 && plat_sound_playing(alarm_voice)) return;
    alarm_voice = s < 9.92 ? start("alarm", 1, s) : -1;
}

void sfx_stop_alarm(void) {
    if (alarm_voice >= 0) plat_sound_stop(alarm_voice);
    alarm_voice = -1;
}
