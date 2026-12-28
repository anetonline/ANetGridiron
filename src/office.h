/* ANetGridiron -- the coach's office: everything between the games. */
#ifndef AG_OFFICE_H
#define AG_OFFICE_H
#include "league.h"
extern Coach g_coach;
extern char g_name[64];
int  office_save(void);                     /* 0: it couldn't be kept; the caller has been told */
int  office_lost(void);
void office_season(void);
void office_daily(void);
void office_exhibition(void);
void office_leaders(void);
void office_trophies(void);
void office_help(void);
void office_lobby(void);
int  office_pick_team(const char *title, int sel);  /* -1: never mind */
#endif
