/* Level data files (assets/levels/<id>.txt, written by tools/export_levels.js). */
#ifndef CJ_LEVEL_H
#define CJ_LEVEL_H

#define CJ_TILE 16
#define CJ_ROWS 30
#define CJ_MAX_COLS 160
#define CJ_MAX_ENTS 128
#define CJ_MAX_ARGS 10

typedef struct {
    char kind[16];
    int nargs;
    double num[CJ_MAX_ARGS];      /* numeric value of each arg (0 for strings) */
    char str[CJ_MAX_ARGS][40];    /* text of string args, "" for numbers */
    unsigned char is_str[CJ_MAX_ARGS];
    unsigned char missing[CJ_MAX_ARGS]; /* "-": undefined in the web game */
} CjEnt;

typedef struct {
    char id[16], name[40], theme[24], next[16];
    int cols, rows;
    int world;                    /* 1 or 2 */
    int scroll, scroll_follow;    /* wide levels: the camera follows him (follow), or moves on at speed after delay */
    double scroll_speed, scroll_delay;
    unsigned char tiles[CJ_ROWS * CJ_MAX_COLS];
    int nents;
    CjEnt ents[CJ_MAX_ENTS];
} CjLevelDef;

/* Parses a level file. Returns 1 on success, 0 on error (msg says why). */
int level_parse(CjLevelDef *def, const char *id, const char *text, char *msg, int msg_size);
/* Loads assets/levels/<id>.txt through the platform. */
int level_load(CjLevelDef *def, const char *id);
/* Arg i of an entity as a number, or dflt when absent ("-" or past the end). */
double ent_num(const CjEnt *e, int i, double dflt);

#endif
