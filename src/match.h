/* ANetGridiron -- a game as the caller sees it: calling plays, and playing them. */
#ifndef AG_MATCH_H
#define AG_MATCH_H
#include "tape.h"
/* Plays on until the game is over (1), or the caller leaves it for later or is gone (0).
 * save is called before anything that counts is shown; when it returns 0 the
 * game stops there. */
int  match_play(Game *g, int music, int (*save)(void));
void match_scoreboard(const Game *g);                       /* rows 1-2 */
void match_tape(const Tape *t);                             /* a play against another caller, and what came of it */
void match_stats(const Game *g);                            /* a page of numbers; waits for a key */
#endif
