/* ANetGridiron -- coach against coach: two callers, on any two BBSes.  Both pick
 * in secret; when both are in, the play runs on both screens.  hub/match_hub.py
 * is what stands between them. */
#ifndef AG_VERSUS_H
#define AG_VERSUS_H
#include <stddef.h>
void office_versus(void);
/* For the front page, called often and never slow: how many coaches wait for a
 * game (-1: no word yet), and the first one's name and BBS.  2 in *mine: the
 * caller's own game against them is still on. */
int  versus_look(char *who, size_t n, char *bbs, size_t m, int *mine);
void versus_done(void);                                     /* on the way out: lets the last question come home */
#endif
