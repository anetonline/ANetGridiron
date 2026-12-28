/* ANetGridiron -- the caller's league: a season, the Daily Challenge, records, and
 * keeping it all (data/coaches/). */
#ifndef AG_LEAGUE_H
#define AG_LEAGUE_H
#include "game.h"
#define WEEKS 8                                             /* then the semifinals and the A-Net Bowl */
#define SEMIS WEEKS
#define BOWL  (WEEKS + 1)
#define SEASON_OVER (WEEKS + 2)
enum { CAMP_RUN, CAMP_PASS, CAMP_LINE, CAMP_FRONT, CAMP_COVER, CAMP_KICK, CAMPS };
enum { TROPHY_WIN, TROPHY_SHUTOUT, TROPHY_FORTY, TROPHY_COMEBACK, TROPHY_OT, TROPHY_SNOW, TROPHY_PERFECT, TROPHY_BOWL, TROPHY_BOWL_HARD, TROPHY_THREE, TROPHY_DAILY, TROPHY_WEEK, TROPHIES };
extern const struct Trophy { const char *name, *how; } g_trophy[TROPHIES];
typedef struct { int w, l, t, pf, pa; } Record;
typedef struct { signed char a, b; short sa, sb; } Pairing;    /* sa < 0: not played yet */

/* written to disk as it is: only types that are the same size on every system */
typedef struct {
    char     magic[8];
    int      size, revision;
    char     name[64];
    /* the season */
    int      team, season, week, level, points;             /* points: this season's, for the boards */
    uint32_t seed;
    Record   table[TEAMS];
    Pairing  week_of[WEEKS + 2][TEAMS / 2];
    int      camp[CAMPS], camp_due;
    int      champion;                                      /* once it's over */
    int      playing, counts;                               /* a season game is under way (g); counts: it's the first of its day */
    Game     g;
    /* the day: UTC, yyyymmdd */
    int32_t  day;
    int      games_today, day_score;
    /* the Daily Challenge */
    int32_t  drill_day, last_drill;
    int      drill_on, drill_score, drill_streak;
    Game     drill;
    /* for good */
    int      careerw, careerl, careert, titles, best_season, best_drill, high_score, seasons;
    int      long_td, trophies;
    int      calls[OFF_PLAYS], defs[DEF_PLAYS];
    /* for the other BBSes: only a day's first SHARED_GAMES add to it, so games_per_day can't help */
    int      fair, shared, best_shared;                     /* this game's one of them; this season; the best one */
    int      spare[24];                                     /* zero: room, so the size can stay */
} Coach;
typedef struct { char name[64]; long score; int team; } LeagueRow;
#define SHARED_GAMES 3
typedef struct { char bbs[64]; int games_per_day; } Config;
extern Config g_cfg;

long  today_utc(void);
void  config_load(void);
int   coach_load(Coach *c, const char *name);               /* 1 found; 0 a new coach: team -1 */
int   coach_save(Coach *c);                                 /* 0: another node has saved this coach since */
int   coach_exists(const char *name);
void  coach_rename(const char *from, const char *to);
void  season_new(Coach *c, int team, int level);
int   season_rival(const Coach *c);                         /* this week's, -1: not playing */
int   season_can_play(const Coach *c);
int   season_start(Coach *c);                               /* game c->g is ready */
int   season_finish(Coach *c, int trophies_before);         /* c->g is over: returns its points; the rest of the week is played */
void  season_order(const Coach *c, int *teams);             /* the standings, best first */
int   game_points(const Game *g);
void  drill_day(Coach *c);                                  /* a new day: a new challenge */
void  drill_setup(Game *g, long day);
void  drill_start(Coach *c);
int   drill_points(const Game *g);
int   drill_finish(Coach *c);
int   trophies_after(Coach *c, const Game *g, int season_game);        /* new ones, as bits */
enum { BOARD_SEASON, BOARD_DAY, BOARD_DRILL, BOARD_TITLES, BOARD_WINS, BOARDS };
int   league_board(int board, LeagueRow *r, int max);
#endif
