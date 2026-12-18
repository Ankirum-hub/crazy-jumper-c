#include "level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/platform.h"

static const char *line_end(const char *p) {
    while (*p && *p != '\n') p++;
    return p;
}

static void copy_field(char *dst, int size, const char *s, const char *e) {
    int n = (int)(e - s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == ' ')) n--;
    if (n >= size) n = size - 1;
    memcpy(dst, s, (size_t)n);
    dst[n] = 0;
}

static int parse_ent(CjEnt *e, const char *p, const char *end) {
    memset(e, 0, sizeof *e);
    while (p < end && *p == ' ') p++;
    {
        const char *s = p;
        while (p < end && *p != ' ' && *p != '\r') p++;
        copy_field(e->kind, sizeof e->kind, s, p);
    }
    while (p < end) {
        while (p < end && (*p == ' ' || *p == '\r')) p++;
        if (p >= end) break;
        if (e->nargs >= CJ_MAX_ARGS) return 0;
        if (*p == '"') {
            const char *s = ++p;
            while (p < end && *p != '"') p++;
            if (p >= end) return 0;
            copy_field(e->str[e->nargs], sizeof e->str[0], s, p);
            e->is_str[e->nargs] = 1;
            p++;
        } else if (*p == '-' && (p + 1 == end || p[1] == ' ' || p[1] == '\r')) {
            e->missing[e->nargs] = 1;
            p++;
        } else {
            char *q;
            e->num[e->nargs] = strtod(p, &q);
            if (q == p) return 0;
            p = q;
        }
        e->nargs++;
    }
    return e->kind[0] != 0;
}

int level_parse(CjLevelDef *def, const char *id, const char *text, char *msg, int msg_size) {
    const char *p = text;
    int row = -1;
    memset(def, 0, sizeof *def);
    snprintf(def->id, sizeof def->id, "%s", id);
    while (*p) {
        const char *e = line_end(p);
        if (row >= 0 && row < def->rows) {
            if ((int)(e - p) < def->cols) { snprintf(msg, msg_size, "%s: tile row %d too short", id, row); return 0; }
            memcpy(&def->tiles[row * def->cols], p, (size_t)def->cols);
            row++;
        } else if (*p == '#' || p == e || *p == '\r') {
            /* comment or blank */
        } else if (strncmp(p, "name ", 5) == 0) copy_field(def->name, sizeof def->name, p + 5, e);
        else if (strncmp(p, "theme ", 6) == 0) copy_field(def->theme, sizeof def->theme, p + 6, e);
        else if (strncmp(p, "next ", 5) == 0) copy_field(def->next, sizeof def->next, p + 5, e);
        else if (strncmp(p, "world ", 6) == 0) def->world = atoi(p + 6);
        else if (strncmp(p, "scroll ", 7) == 0) {
            def->scroll = 1;
            sscanf(p + 7, "%d %lf %lf", &def->scroll_follow, &def->scroll_speed, &def->scroll_delay);
        }
        else if (strncmp(p, "tiles ", 6) == 0) {
            if (sscanf(p + 6, "%d %d", &def->cols, &def->rows) != 2 || def->cols < 1 || def->cols > CJ_MAX_COLS ||
                def->rows != CJ_ROWS) {
                snprintf(msg, msg_size, "%s: bad tiles size", id);
                return 0;
            }
            row = 0;
        } else if (strncmp(p, "ent ", 4) == 0) {
            if (def->nents >= CJ_MAX_ENTS || !parse_ent(&def->ents[def->nents], p + 4, e)) {
                snprintf(msg, msg_size, "%s: bad entity line", id);
                return 0;
            }
            def->nents++;
        } else {
            snprintf(msg, msg_size, "%s: unknown line", id);
            return 0;
        }
        p = *e ? e + 1 : e;
    }
    if (row != def->rows) { snprintf(msg, msg_size, "%s: missing tile rows", id); return 0; }
    return 1;
}

int level_load(CjLevelDef *def, const char *id) {
    char path[64], *text = NULL, msg[96];
    int ok;
    snprintf(path, sizeof path, "levels/%s.txt", id);
    if (plat_read_asset(path, &text) < 0) return 0;
    ok = level_parse(def, id, text, msg, sizeof msg);
    free(text);
    return ok;
}

double ent_num(const CjEnt *e, int i, double dflt) {
    if (i < 0 || i >= e->nargs || e->missing[i] || e->is_str[i]) return dflt;
    return e->num[i];
}
