#include "save.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/platform.h"

void save_defaults(CjSave *s) {
    memset(s, 0, sizeof *s);
    s->volume = 75;
    s->rumble = 1;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void save_parse(CjSave *s, const char *text) {
    const char *p = text;
    while (p && *p) {
        const char *end = strchr(p, '\n');
        char line[256], key[32], val[200];
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (n >= sizeof line) n = sizeof line - 1;
        memcpy(line, p, n);
        line[n] = 0;
        if (n && line[n - 1] == '\r') line[n - 1] = 0;
        p = end ? end + 1 : NULL;
        if (!line[0] || line[0] == '#') continue;
        val[0] = 0;
        if (sscanf(line, "%31s %199[^\n]", key, val) < 1) continue;
        if (strcmp(key, "done") == 0) {
            char *tok = strtok(val, " ");
            while (tok) { save_set_done(s, tok); tok = strtok(NULL, " "); }
        } else if (strcmp(key, "deaths") == 0) s->deaths = clampi(atoi(val), 0, 999999999);
        else if (strcmp(key, "muted") == 0) s->muted = atoi(val) != 0;
        else if (strcmp(key, "volume") == 0) s->volume = clampi(atoi(val), 0, 100);
        else if (strcmp(key, "fullscreen") == 0) s->fullscreen = atoi(val) != 0;
        else if (strcmp(key, "rumble") == 0) s->rumble = atoi(val) != 0;
        else if (strlen(s->extra) + strlen(line) + 2 < sizeof s->extra) { strcat(s->extra, line); strcat(s->extra, "\n"); }
    }
}

int save_format(const CjSave *s, char *buf, int size) {
    int n, i;
    n = snprintf(buf, (size_t)size, "# Crazy Jumper save\ndone");
    for (i = 0; i < s->ndone && n < size; i++) n += snprintf(buf + n, (size_t)(size - n), " %s", s->done[i]);
    if (n < size)
        n += snprintf(buf + n, (size_t)(size - n), "\ndeaths %d\nmuted %d\nvolume %d\nfullscreen %d\nrumble %d\n%s",
                      s->deaths, s->muted, s->volume, s->fullscreen, s->rumble, s->extra);
    return n < size ? n : size - 1;
}

int save_done(const CjSave *s, const char *id) {
    int i;
    for (i = 0; i < s->ndone; i++)
        if (strcmp(s->done[i], id) == 0) return 1;
    return 0;
}

void save_set_done(CjSave *s, const char *id) {
    if (save_done(s, id) || s->ndone >= SAVE_MAX_DONE || strlen(id) >= sizeof s->done[0]) return;
    strcpy(s->done[s->ndone++], id);
}

void save_load(CjSave *s) {
    char *text = NULL;
    save_defaults(s);
    if (plat_load_save(&text) >= 0 && text) save_parse(s, text);
    free(text);
}

void save_store(const CjSave *s) {
    static char buf[SAVE_MAX_EXTRA + 1024];
    int n = save_format(s, buf, sizeof buf);
    plat_store_save(buf, n);
}
