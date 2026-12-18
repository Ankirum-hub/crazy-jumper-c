/* The save: levels cleared, deaths and settings (the web game's `save` object).
 * Kept as plain "key value" lines so that later content (world 2, the bonus,
 * the speedrun, secrets) only adds keys; unknown keys are kept as they are. */
#ifndef CJ_SAVE_H
#define CJ_SAVE_H

#define SAVE_MAX_DONE 64
#define SAVE_MAX_EXTRA 2048

typedef struct {
    char done[SAVE_MAX_DONE][12]; /* ids of the levels cleared */
    int ndone;
    int deaths;
    int muted;
    int volume;      /* 0..100 %, 75 by default */
    int fullscreen;
    int rumble;
    char extra[SAVE_MAX_EXTRA];   /* lines this version does not know, written back untouched */
} CjSave;

void save_defaults(CjSave *s);
/* Reads "key value" lines over the defaults. */
void save_parse(CjSave *s, const char *text);
/* Writes the save as text; returns its length. */
int  save_format(const CjSave *s, char *buf, int size);
int  save_done(const CjSave *s, const char *id);
void save_set_done(CjSave *s, const char *id);
/* Through the platform: the player's own save file. */
void save_load(CjSave *s);
void save_store(const CjSave *s);

#endif
