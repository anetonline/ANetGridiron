/* ANetGridiron -- one play, as it happens: 22 players on the field, twenty
 * steps a second.  No drawing and no rules of downs here (game.c), so the
 * tests can run thousands of plays.
 *
 * Yards.  x runs along the field: 0-10 is the end zone of the team that
 * snaps the ball, 110-120 the other one; that team always goes toward
 * larger x, and the view turns the picture around.  y: 0 to 53.3 across.
 * Players 0-10 are the team that snaps or kicks, 11-21 the other. */
#ifndef AG_SIM_H
#define AG_SIM_H
#include <stdint.h>

#define SIM_HZ   20
#define FIELD_W  53.3f
#define MEN      22

/* where everybody is in the array */
enum { QB, RB, TE, WRA, WRB, WRC, LT, LG, CN, RG, RT, DE1, DT1, DT2, DE2, LB1, LB2, LB3, CB1, CB2, S1, S2 };
#define TARGETS 5                       /* RB, TE, WRA, WRB, WRC: receivers 1-5 */

enum { P_DIVE, P_OFFTACKLE, P_SWEEP, P_DRAW, P_SNEAK, P_SLANTS, P_SCREEN, P_CURLS, P_FLOOD, P_CROSS, P_VERTS, P_PAPOST, OFF_PLAYS,
       P_KNEEL = OFF_PLAYS, P_SPIKE, P_FIELDGOAL, P_PUNT, P_KICKOFF, P_ONSIDE, ALL_PLAYS };
enum { D_BASE, D_COVER3, D_MAN, D_LBBLITZ, D_ALLOUT, D_STACK, D_PREVENT, DEF_PLAYS };
typedef struct { const char *name, *hint; int run; } PlayInfo;
extern const PlayInfo g_off_play[ALL_PLAYS], g_def_play[DEF_PLAYS];

typedef struct { int run, pass, line, def, cover, kick; } SideRating;      /* 60-95 */

enum { M_SET, M_ROUTE, M_BLOCK, M_CARRY, M_RUSH, M_ZONE, M_COVER, M_CHASE, M_DOWN };
typedef struct {
    float x, y, vx, vy, speed;
    int   mode, foe;                    /* the man he blocks or covers, -1 none */
    float zx, zy;                       /* his zone, or where he runs to */
    float hold;                         /* seconds till the block breaks; or still beaten */
    float down;                         /* seconds on the ground */
    int   leg;                          /* of his route */
    float face;                         /* -1 or 1 */
} Man;

enum { B_HELD, B_AIR, B_KICK, B_DEAD };                       /* the ball */
enum { R_NONE, R_TACKLE, R_OUT, R_TD, R_SAFETY, R_INCOMPLETE, R_TOUCHBACK, R_FG_GOOD, R_FG_MISS, R_FG_BLOCK, R_DOWNED };
typedef struct {
    int   kind;                         /* R_* */
    int   side;                         /* who has it afterward: 0 the snapping team, 1 the other */
    float x;                            /* where */
    int   sack, picked, fumble, passed, caught, target, carrier, tackler, scramble, returned;
    float air;                          /* yards the pass or kick flew */
    float secs;
} PlayResult;

typedef struct {
    int   hands;                        /* 1: a caller plays the snapping team, 2: the other; 0: nobody */
    int   dx, dy;                       /* steering: -1, 0, 1 */
    int   throw_to;                     /* 1-5, 6: away */
    int   dive, swap;                   /* one press each */
} SimInput;

typedef struct {
    int      off, def, over;
    uint32_t rng;
    float    los, t, first;             /* line of scrimmage, seconds since the snap, the line to gain (x) */
    SideRating r[2];
    int      level;                     /* 0 easy, 1 normal, 2 hard: only for a caller's opponent */
    int      wet;                       /* 0 dry, 1 rain, 2 snow */
    int      seen;                      /* how often they've just seen this play: 0-4 */
    float    fooled;                    /* how much they believe a fake: 0-1 */
    float    wind;                      /* yards a second along x */
    Man      m[MEN];
    int      carrier, ball;             /* carrier: -1 in the air */
    float    bx, by, bz, fx, fy, tx, ty, ft, fd;   /* the ball: now, from, to, seconds flown and in all */
    int      target, you;               /* you: the man the caller steers, -1 none */
    int      handoff, faked, thrown;
    float    react[MEN];                /* when each defender knows what's up */
    float    power, aim;                /* a kick: 0-1, -1..1 */
    PlayResult res;
    char     say[32];                   /* a word for the crowd: "BROKEN TACKLE" */
} Sim;

void sim_start(Sim *s, int off, int def, float los, float first, const SideRating r[2], uint32_t seed, int hands);
void sim_seen(Sim *s, int seen, float fooled);      /* after sim_start: the defense has been watching */
void sim_step(Sim *s, const SimInput *in);          /* 1/20 second; over: finished */
int  sim_rand(Sim *s, int n);
float sim_open(const Sim *s, int man);              /* yards to the nearest defender */
float sim_fg_chance(float yards, int kick, int wet);   /* for a kick left to the computer */
#endif
