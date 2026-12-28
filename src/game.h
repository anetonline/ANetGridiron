/* ANetGridiron -- a game of football: downs, the clock, scoring, penalties,
 * statistics, and what the computer calls.  One play is in sim.h. */
#ifndef AG_GAME_H
#define AG_GAME_H
#include "sim.h"
#define TEAMS 12
#define QUARTER_SECS 180

typedef struct { const char *city, *name, *code; SideRating r; int lean; uint32_t home, trim, pants; } Team;    /* lean: + runs, - passes; colors 0xRRGGBB */
extern const Team g_team[TEAMS];
#define KICKER MEN                                       /* the kicker's name only: he is QB in a kick's lineup */
const char *team_player(int team, int man);              /* "D. Marsh", or a handle */
int team_number(int team, int man);

enum { W_CLEAR, W_NIGHT, W_RAIN, W_SNOW, WEATHERS };
enum { G_KICKOFF, G_SCRIMMAGE, G_TRY, G_OVER };         /* what's next */
enum { T_NORMAL, T_HURRY, T_MILK };

typedef struct { int runs, runyards, att, comp, passyards, sacks, turnovers, firsts, third, thirdmade, flags, flagyards, big, secs; } SideStats;
typedef struct { int runs, runyards, catches, catchyards, td, tackles, sacks, picks; } ManStats;     /* by position in the lineup */
typedef struct { int side, clock, quarter, points; char how[60]; } ScoreLine;
#define SCORES 24

typedef struct {
    int      team[2], level, playoff;                   /* side 0: the caller */
    int      state, quarter, clock, poss, ball, down, need, opening;       /* ball: yards from the goal of the side that has it */
    int      score[2], q[2][5], timeouts[2], weather, wind, running, tempo;
    int      ot_had[2];                                 /* overtime: drives begun */
    uint32_t rng;
    int      calls[2][ALL_PLAYS], recent[2][6];         /* what each side has shown */
    int      def_calls[2][DEF_PLAYS], def_recent[2][6];
    int      drive_plays, drive_from;
    int      camp[6];                                   /* side 0's practice this season: run, pass, line, front, cover, kick */
    int      qsecs;                                     /* a quarter: shorter against another caller */
    int      even;                                      /* two computers: no level */
    int      far_ball;                                      /* the drill: the farthest the ball got */
    int      drill;                                     /* the Daily Challenge: one drive */
    SideStats st[2];
    ManStats man[2][MEN];                               /* 0-10 offense, 11-21 defense */
    ScoreLine line[SCORES]; int lines;
    /* a play under way: finished without the caller if the line drops */
    int      snapped, off, def; uint32_t seed;
} Game;

typedef struct {
    char text[140], flag[90];                           /* what happened; a penalty */
    int  points, side;                                  /* scored, and by whom */
    int  gain, first, turnover, sack, big, was;         /* was: who had the ball */
    int  half, quarter_end, over;
} Report;

int  game_rand(Game *g, int n);
void game_new(Game *g, int us, int them, int level, int playoff, uint32_t seed);
void game_drill(Game *g, int us, int them, uint32_t seed, int need, int ball, int clock);     /* one last drive */
int  game_legal(const Game *g, int off);                /* may the side with the ball call it now? */
int  game_cpu_offense(Game *g);
int  game_cpu_defense(Game *g);
int  game_advice(const Game *g);                        /* a play for a caller who wants one */
float game_x(const Game *g);                            /* the ball for the simulator, 10-110 */
/* The snap.  power, aim: the caller's kick, power -1 for the computer's.
 * 1: s is a play to run; 0: a flag before the snap, r tells. */
int  game_snap(Game *g, Sim *s, int off, int def, int hands, Report *r);
void game_result(Game *g, const Sim *s, Report *r);     /* once s->over */
void game_finish_snapped(Game *g, Report *r);           /* the line dropped in the middle of a play */
void game_auto(Game *g, Report *r);                     /* a whole play, both sides by the computer */
int  game_timeout(Game *g, int side);
const char *game_spot(const Game *g, char *b);          /* "own 25", "GLC 40" */
void game_situation(const Game *g, char *b, int n);     /* "3rd & 7 at the GLC 40" */
#endif
