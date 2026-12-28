/* ANetGridiron -- pictures and what moves on them, in units of 1/8 column and
 * 1/16 row, as HD pictures or as half blocks. */
#ifndef AG_STAGE_H
#define AG_STAGE_H
#include "term.h"
#include "hd.h"
void  st_picture(int picture);               /* the screen cleared, and the picture at its top */
void  st_picture_at(int picture, int row);   /* with its top at that text row */
void  st_blank(void);                        /* the screen cleared, no picture */
int   st_hd(void);                           /* drawing real pictures */
void  st_put(int id, int x, int y);          /* HD_*, with its see-through parts */
void  st_put2(int id, int x, int y, int flip);          /* facing the other way */
void  st_clip(int top, int bottom);          /* put nothing above or below these lines */
void  st_forget_macros(void);                /* the terminal was reset */
void  st_tile(int id, int x, int y, int top, int bottom);     /* only what's between those two lines; no see-through parts */
void  st_fill(int x, int y, int w, int h, Color c);      /* one color; only without HD */
void  st_back(int x, int y, int w, int h);   /* the picture again, as it was without anything on it */
void  st_clear(int x, int y, int w, int h);  /* the same, in whole cells, and any text there gone */
void  st_hole(int x, int y, int w, int h);   /* these whole cells will hold a picture: call it before st_put() on an st_blank() page */
void  st_show(void);                         /* what was put since the last time goes out with the next scr_flush() */
void  st_text(int x, int y, const char *s, uint8_t attr);     /* after st_show(): cells of text over a picture that keeps changing */
void  st_paint(int x, int y, Color c);       /* one dot, 80 across and 48 down; only without HD */
/* Without HD, after st_show(): one character over the picture, on its own or the picture's color. */
#define ST_SEE 0xFFFFFFFFu
void  st_char(int x, int y, int c, Color ink, Color paper);
Color st_dot(int x, int y);                  /* the picture's color there */
Color st_ink_of(int id, int x, int y);       /* a color out of a small sprite, for st_paint(); st_shade() it for st_char() */
Color st_shade(Color c);                     /* as this terminal shows it: in 256 colors, keeping the hue */
#endif
