/* ANetGridiron -- the field on the screen: rows 3-22, scrolling sideways with
 * the ball.  As HD pictures or half blocks. */
#ifndef AG_FIELD_H
#define AG_FIELD_H
#include "game.h"
#define FIELD_TAG     ((Color)MAGENTA)                      /* the receivers' numbers without HD: no team wears it */
#define FIELD_TAG_INK ((Color)WHITE)
#define FIELD_ROW 3                                         /* the crowd's first row; the grass starts two below */
void field_enter(const Game *g);                            /* the whole screen becomes the field */
void field_center(const Game *g, const Sim *s);             /* the camera jumps there */
/* One frame.  hands: the caller plays the side with the ball (1), the other (2) or neither;
 * tags: numbers over the receivers; cheer: the crowd is up. */
void field_frame(const Game *g, const Sim *s, int hands, int tags, int cheer);
int  field_right(const Game *g);                            /* 1: the side with the ball goes to the right */
int  field_man_at(const Game *g, const Sim *s, int col, int row);      /* the receiver (1-5) under the mouse, or 0 */
void field_point(const Game *g, const Sim *s, int col, int row, float *x, float *y);     /* that cell on the field, in the simulator's yards */
#endif
