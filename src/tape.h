/* ANetGridiron -- a play on tape: for a game against another caller one door
 * plays it out, and both show the tape.  The other door's bytes aren't trusted. */
#ifndef AG_TAPE_H
#define AG_TAPE_H
#include "game.h"
#define TAPE_FRAMES 260                                     /* ten a second */
#define TAPE_MAN 5
#define TAPE_FRAME (16 + MEN * TAPE_MAN)
#define TAPE_VER 1                                          /* both doors have to agree on all of this */
typedef struct {
    Game   g;                                               /* before the play, from the home side */
    Game   after;
    Report r;
    int    frames;                                          /* 0: a flag before the snap, or the clock ran out */
    unsigned char f[TAPE_FRAMES][TAPE_FRAME];
} Tape;
void tape_play(Tape *t, Game *g, int off, int def);         /* a whole play: g goes on, t has it */
void tape_show(const Tape *t, float frame, Sim *s);         /* what the field needs, at 0 .. frames-1 */
void tape_flip(Tape *t);                                    /* from the other side: side 0 is always the one who looks */
char *tape_pack(const Tape *t);                             /* base64, malloc'd; NULL: no room */
int   tape_unpack(Tape *t, const char *text);               /* 0: not a tape */
#endif
