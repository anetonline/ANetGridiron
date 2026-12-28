/* ANetGridiron -- each player's settings (data/players/). */
#ifndef AG_PREFS_H
#define AG_PREFS_H
typedef struct { int colors, sound, music, mouse, speed;      /* speed: 0 relaxed, 1 normal, 2 fast */ } Prefs;
extern Prefs g_prefs;
void prefs_load(const char *name);
void prefs_save(const char *name);
#endif
