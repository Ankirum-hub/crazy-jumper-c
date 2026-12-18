/* Sound effects: the web game's synthesised sounds, recorded as WAV files by tools/export_sounds.py. */
#ifndef CJ_SFX_H
#define CJ_SFX_H

/* Reads assets/sfx/sfx.txt (each sound's gain). */
void sfx_init(void);
/* The settings: muted, volume 0..100 % (the output gain 2 x (v / 100)^2 of game.js) */
void sfx_settings(int muted, int volume);
void sfx_play(const char *name);
/* k scales the sound as SFX.play(name, k) does for the few that take it (land) */
void sfx_play_k(const char *name, double k);
/* level 2's siren: started part-way when s seconds of the countdown have gone (again after a pause) */
void sfx_alarm(double s);
void sfx_stop_alarm(void);

#endif
