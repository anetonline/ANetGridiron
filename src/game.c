/* ANetGridiron -- a game of football.  See game.h. */
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* The teams and most of the players are made up; the stars are friends of the A-Net, by their handles (STARS). */
const Team g_team[TEAMS] = {
    { "Gulf Coast",   "Stingrays",    "RAY", { 77, 79, 77, 77, 77, 78 },   0, 0x0E8C94, 0xF2C230, 0xF4F4F0 },
    { "Pacific NW",   "Night Owls",   "OWL", { 74, 82, 76, 74, 78, 79 }, -12, 0x35307C, 0x9CD63C, 0x35307C },
    { "Great Lakes",  "Iron Wolves",  "WLF", { 82, 72, 82, 81, 75, 74 },  16, 0x5A6470, 0xE2572B, 0xC9CED6 },
    { "High Plains",  "Thunderbirds", "TBD", { 78, 79, 77, 74, 75, 76 },   0, 0xC62F2F, 0xFFD24A, 0xFFFFFF },
    { "Desert",       "Copperheads",  "CPR", { 80, 75, 77, 80, 76, 74 },   8, 0xB4591E, 0x1E1E24, 0xEAD7B0 },
    { "Capital",      "Sentinels",    "SEN", { 74, 77, 78, 82, 82, 77 },   0, 0x1D3F8C, 0xD9DDE4, 0xD9DDE4 },
    { "Atlantic",     "Barracudas",   "BAR", { 75, 83, 75, 74, 73, 77 }, -14, 0x1583C4, 0xFF8A3C, 0xFFFFFF },
    { "Bay Area",     "Phantoms",     "PHM", { 74, 81, 76, 76, 79, 80 },  -9, 0x23232B, 0xB9A2FF, 0x8C8C98 },
    { "Mountain",     "Mammoths",     "MAM", { 84, 71, 84, 78, 74, 74 },  18, 0x6B4326, 0xE8DCC0, 0xE8DCC0 },
    { "Midwest",      "Cyclones",     "CYC", { 79, 77, 78, 78, 77, 76 },   4, 0x8E1F45, 0xF3B72E, 0xF3B72E },
    { "Lone Star",    "Firehawks",    "FHK", { 82, 80, 76, 73, 74, 75 },   5, 0xE2541B, 0x25324F, 0x25324F },
    { "Northland",    "Glaciers",     "GLC", { 75, 74, 80, 84, 81, 81 },   2, 0x7FC4E8, 0x17375E, 0xFFFFFF },
};
const char *team_player(int team, int man)
{
    static const char *const LAST[] = { "Marsh", "Tolliver", "Beck", "Okoro", "Delgado", "Whitlock", "Pryor", "Lindgren", "Castillo", "Boone", "Ramsey", "Kowalski", "Fontaine", "Hale", "Mercer", "Vance", "Tanaka", "Sutter", "Briggs", "Holloway", "Quade", "Navarro", "Stroud", "Pickett", "Ames", "Larkin", "Dupree", "Falk", "Gentry", "Osei",
        "Rourke", "Medina", "Thorpe", "Yates", "Carver", "Bright", "Nyberg", "Colter", "Easley", "Fisk", "Grady", "Hutto", "Ingram", "Jessup", "Kemp", "Lowry", "Maddox", "Noble", "Orlov", "Parrish", "Rizzo", "Sizemore", "Tate", "Upshaw", "Vickers", "Wade", "Young", "Zeller", "Ballard", "Crews", "Dawkins" };      /* 61 */
    static const struct { int team, man; const char *handle; } STARS[] = {
        { 0, QB, "StingRay" }, { 0, RB, "Cozmo" }, { 1, QB, "Xbit" }, { 2, LB2, "Deuce" }, { 3, RB, "C64Vette" }, { 4, QB, "Codefenix" }, { 5, WRA, "Amessyroom" }, { 6, QB, "Eastside" }, { 6, WRB, "Pailie420" },
        { 7, QB, "MeaTLoTioN" }, { 8, RB, "Andy" }, { 9, QB, "Basis" }, { 10, RB, "Winzlo" }, { 11, QB, "Snwblnd" } };
    static char ring[4][24];
    static int at;
    char *b = ring[at = (at + 1) & 3];
    int k = team * 23 + man;
    size_t i;
    for (i = 0; i < sizeof STARS / sizeof STARS[0]; i++) if (STARS[i].team == team && STARS[i].man == man) { snprintf(b, 24, "%s", STARS[i].handle); return b; }
    snprintf(b, 24, "%c. %s", "DJMTCRKABLES"[(k * 5 + team) % 12], LAST[(k * 17 + 3) % 61]);      /* 17 and 61 share no factor: nobody twice on a team */
    return b;
}
int team_number(int team, int man)
{
    static const unsigned char LOW[MEN] = { 1, 20, 80, 10, 14, 17, 70, 64, 52, 66, 76, 90, 92, 95, 97, 50, 54, 57, 21, 24, 31, 36 };
    return LOW[man] + (team * 7 + man * 3) % (man == QB ? 9 : 3);
}

int game_rand(Game *g, int n)
{
    uint32_t r = g->rng;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    g->rng = r ? r : 1;
    return (int)((g->rng >> 3) % (uint32_t)n);
}
static int within(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void game_new(Game *g, int us, int them, int level, int playoff, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->team[0] = us; g->team[1] = them; g->level = level; g->playoff = playoff; g->rng = seed ? seed : 1;
    g->weather = game_rand(g, 10) < 5 ? W_CLEAR : game_rand(g, 10) < 5 ? W_NIGHT : game_rand(g, 10) < 6 ? W_RAIN : W_SNOW;
    g->wind = game_rand(g, 9) - 4;
    g->quarter = 1; g->clock = g->qsecs = QUARTER_SECS; g->timeouts[0] = g->timeouts[1] = 3;
    g->opening = game_rand(g, 2);                       /* who receives */
    g->poss = !g->opening; g->state = G_KICKOFF; g->ball = 35;
}
void game_drill(Game *g, int us, int them, uint32_t seed, int need, int ball, int clock)
{
    game_new(g, us, them, 1, 1, seed);
    g->drill = 1; g->quarter = 4; g->clock = clock; g->poss = 0; g->state = G_SCRIMMAGE; g->ball = ball; g->down = 1; g->need = 10;
    g->score[1] = 17 + need; g->score[0] = 17; g->drive_from = ball; g->timeouts[0] = 2; g->timeouts[1] = 0;
}

/* ------------------------------------------------------------------ */
/*  What the computer calls                                            */
/* ------------------------------------------------------------------ */
int game_legal(const Game *g, int off)
{
    if (g->state == G_KICKOFF) return off == P_KICKOFF || off == P_ONSIDE;
    if (g->state == G_TRY) return off < OFF_PLAYS || off == P_FIELDGOAL;
    if (g->state != G_SCRIMMAGE) return 0;
    if (off == P_KICKOFF || off == P_ONSIDE) return 0;
    if (g->drill && (off == P_FIELDGOAL || off == P_PUNT || off == P_KNEEL)) return 0;        /* only a touchdown wins it */
    if (off == P_FIELDGOAL) return g->ball >= 50;
    if (off == P_PUNT) return g->down == 4 && g->ball < 75;
    if (off == P_SPIKE) return g->down < 4 && g->running;
    return 1;
}
static int behind(const Game *g, int side) { return g->score[!side] - g->score[side]; }
static int left(const Game *g) { return g->clock + (g->quarter < 4 ? (4 - g->quarter) * g->qsecs : 0); }
static int pick(Game *g, const unsigned char *w, int n)
{
    int i, sum = 0, r;
    for (i = 0; i < n; i++) sum += w[i];
    for (r = game_rand(g, sum), i = 0; i < n - 1 && r >= w[i]; i++) r -= w[i];
    return i;
}
int game_cpu_offense(Game *g)
{
    int s = g->poss, down = behind(g, s), t = left(g), togo = 100 - g->ball, lean = g_team[g->team[s]].lean, i;
    unsigned char w[OFF_PLAYS] = { 14, 16, 13, 7, 0, 14, 9, 13, 10, 9, 4, 9 };
    if (g->state == G_KICKOFF) return down > 0 && t < 100 && down <= 16 && (t < 60 || down > 8) ? P_ONSIDE : P_KICKOFF;
    if (g->state == G_TRY) { if (g->quarter == 4 && (down == 2 || down == 5 || down == 10)) return game_rand(g, 2) ? P_SLANTS : P_DIVE; return P_FIELDGOAL; }
    if (down < 0 && g->quarter == 4 && t < 45 * (5 - g->down) - 20 * g->timeouts[!s] && t < 110 && g->down < 4) return P_KNEEL;
    if (g->quarter == 4 && t <= 5 && down > 0 && down <= 3 && togo <= 42) return P_FIELDGOAL;
    if (g->quarter == 2 && g->clock <= 8 && togo <= 40) return P_FIELDGOAL;
    if (g->running && g->quarter == 4 && down > 0 && g->clock < 25 && g->down < 3 && g->clock > 5) return P_SPIKE;
    if (g->down == 4 && !g->drill) {
        int desperate = down > 0 && g->quarter >= 4 && t < 80;
        if (togo <= 37 && !(desperate && down > 3)) { if (!(g->need <= 1 && togo > 3 && down > -8 && game_rand(g, 3) == 0)) return P_FIELDGOAL; }
        else if (!desperate && !(g->need <= 2 && togo < 50 && game_rand(g, 5) < 3)) return P_PUNT;
    }
    if (lean > 0) for (i = 0; i <= P_DRAW; i++) w[i] = (unsigned char)(w[i] + lean * w[i] / 25);
    if (lean < 0) for (i = P_SLANTS; i < OFF_PLAYS; i++) w[i] = (unsigned char)(w[i] - lean * w[i] / 25);
    if (g->need <= 2) { w[P_DIVE] = 34; w[P_SNEAK] = g->need <= 1 ? 18 : 0; w[P_VERTS] = 1; w[P_OFFTACKLE] = 22; }
    if (g->need >= 8 && g->down >= 3) { w[P_DIVE] = w[P_OFFTACKLE] = 2; w[P_SWEEP] = 4; w[P_CROSS] = 22; w[P_CURLS] = 16; w[P_VERTS] = 12; w[P_DRAW] = 8; }
    if (down > 0 && g->quarter == 4 && t < 110) { w[P_DIVE] = w[P_OFFTACKLE] = 1; w[P_SWEEP] = 3; w[P_VERTS] = 14; w[P_FLOOD] = 18; w[P_CROSS] = 18; }
    if (down < 0 && g->quarter == 4 && t < 140) { w[P_DIVE] = 34; w[P_OFFTACKLE] = 30; w[P_VERTS] = 0; }
    if (togo < 12) { w[P_VERTS] = 1; w[P_SLANTS] = 24; w[P_DIVE] = (unsigned char)(w[P_DIVE] + 8); }
    if (g->weather >= W_RAIN) { w[P_VERTS] = (unsigned char)(w[P_VERTS] / 2); w[P_DIVE] = (unsigned char)(w[P_DIVE] + 5); }
    for (i = 0; i < 2; i++) if (g->recent[s][i] > 0) w[g->recent[s][i] - 1] = (unsigned char)(w[g->recent[s][i] - 1] / 2 + (w[g->recent[s][i] - 1] > 0));      /* not the same thing again and again */
    return pick(g, w, OFF_PLAYS);
}

/* It watches: the plays you've called lately, and most, get the defense that stops them more often. */
int game_cpu_defense(Game *g)
{
    static const unsigned char STOPS[OFF_PLAYS][DEF_PLAYS] = {            /* from the simulator's own numbers (tests/plays) */
        [P_DIVE] = { 1, 2, 5, 2, 0, 9, 0 }, [P_OFFTACKLE] = { 0, 0, 5, 8, 3, 7, 0 }, [P_SWEEP] = { 3, 5, 0, 0, 0, 8, 0 }, [P_DRAW] = { 3, 3, 5, 0, 0, 8, 0 }, [P_SNEAK] = { 0, 0, 0, 3, 5, 8, 0 },
        [P_SLANTS] = { 2, 1, 6, 5, 4, 2, 0 }, [P_SCREEN] = { 0, 1, 5, 4, 6, 6, 0 }, [P_CURLS] = { 4, 5, 5, 1, 2, 3, 0 }, [P_FLOOD] = { 3, 2, 3, 2, 5, 3, 1 }, [P_CROSS] = { 1, 6, 4, 0, 1, 4, 1 },
        [P_VERTS] = { 1, 4, 1, 4, 5, 2, 5 }, [P_PAPOST] = { 6, 2, 3, 2, 1, 2, 3 } };
    int o = g->poss, i, j, sharp = g->level == 0 ? 0 : g->level == 1 ? 2 : 3, w[DEF_PLAYS] = { 26, 20, 20, 13, 6, 9, 2 }, down = behind(g, o), t = left(g), sum = 0, r;
    if (g->state != G_SCRIMMAGE && g->state != G_TRY) return D_BASE;
    if (g->need <= 2 || 100 - g->ball <= 3) { w[D_STACK] = 40; w[D_PREVENT] = 0; w[D_COVER3] = 8; }
    if (g->need >= 9 && g->down >= 3) { w[D_STACK] = 1; w[D_COVER3] = 30; w[D_LBBLITZ] = 18; w[D_PREVENT] = g->need > 15 ? 18 : 5; }
    if (g->quarter == 4 && down > 0 && t < 60) { w[D_PREVENT] = g->ball < 60 ? 24 : 4; w[D_STACK] = 0; w[D_COVER3] = 32; }
    if (100 - g->ball < 20) w[D_PREVENT] = 0;
    for (i = 0; i < 6; i++) if ((j = g->recent[o][i] - 1) >= 0 && j < OFF_PLAYS) for (r = 0; r < DEF_PLAYS; r++) w[r] += STOPS[j][r] * sharp * (i < 3 ? 2 : 1) / 2;
    for (j = 0, r = 0; j < OFF_PLAYS; j++) r += g->calls[o][j];
    if (r > 8) for (j = 0; j < OFF_PLAYS; j++) if (g->calls[o][j] * 4 > r) for (i = 0; i < DEF_PLAYS; i++) w[i] += STOPS[j][i] * sharp * 2;         /* a quarter of all your calls */
    for (i = 0; i < DEF_PLAYS; i++) sum += w[i];
    for (r = game_rand(g, sum), i = 0; i < DEF_PLAYS - 1 && r >= w[i]; i++) r -= w[i];
    return i;
}
int game_advice(const Game *g) { Game c = *g; c.rng ^= 0x5A5A5A5Au; if (!c.rng) c.rng = 1; return g->poss == 0 ? game_cpu_offense(&c) : game_cpu_defense(&c); }

/* ------------------------------------------------------------------ */
/*  Words                                                              */
/* ------------------------------------------------------------------ */
static const char *spot_at(const Game *g, int side, int ball, char *b)
{
    if (ball == 50) snprintf(b, 16, "the 50"); else snprintf(b, 16, "the %.3s %d", g_team[g->team[ball < 50 ? side : !side]].code, (ball < 50 ? ball : 100 - ball) % 100);
    return b;
}
const char *game_spot(const Game *g, char *b) { return spot_at(g, g->poss, g->ball, b); }
void game_situation(const Game *g, char *b, int n)
{
    static const char *const D[] = { "", "1st", "2nd", "3rd", "4th" };
    char s[16];
    if (g->state == G_KICKOFF) snprintf(b, (size_t)n, "%s kick off", g_team[g->team[g->poss]].name);
    else if (g->state == G_TRY) snprintf(b, (size_t)n, "The try after the touchdown");
    else if (g->state == G_OVER) snprintf(b, (size_t)n, "Final");
    else if (g->need >= 100 - g->ball) snprintf(b, (size_t)n, "%s & goal at %s", D[within(g->down, 1, 4)], game_spot(g, s));
    else snprintf(b, (size_t)n, "%s & %d at %s", D[within(g->down, 1, 4)], g->need, game_spot(g, s));
}

/* ------------------------------------------------------------------ */
/*  The snap                                                           */
/* ------------------------------------------------------------------ */
float game_x(const Game *g) { return (float)g->ball + 10.f; }
static SideRating rating(const Game *g, int side)
{
    SideRating r = g_team[g->team[side]].r;
    if (side == 0) { r.run += g->camp[0]; r.pass += g->camp[1]; r.line += g->camp[2]; r.def += g->camp[3]; r.cover += g->camp[4]; r.kick += g->camp[5]; }
    if (side == 1 && !g->even) { int d = g->level == 0 ? -7 : g->level == 2 ? 5 : -1; r.run += d; r.pass += d; r.line += d; r.def += d; r.cover += d; r.kick += d; }
    return r;
}
static void seat(Game *g, Sim *s, int hands)
{
    SideRating r[2];
    float x = game_x(g);
    r[0] = rating(g, g->poss); r[1] = rating(g, !g->poss);
    if (g->state == G_TRY) x = g->off == P_FIELDGOAL ? 95.f : 108.f;
    sim_start(s, g->off, g->def, x, g->state == G_SCRIMMAGE ? x + (float)g->need : 110.f, r, g->seed, hands);
    if (g->off < OFF_PLAYS) {                                             /* the last six calls, this one first */
        int i, same = 0, runs = 0;
        for (i = 1; i < 6; i++) { int c = g->recent[g->poss][i] - 1; same += c == g->off; runs += c >= 0 && g_off_play[c].run; }
        if (g->off == P_PAPOST) sim_seen(s, same ? same + 2 : 0, same > 1 ? 0 : (float)(runs > 3 ? 3 : runs) / 3.f);      /* a fake works once */
        else sim_seen(s, same > 1 ? g_off_play[g->off].run ? same - 1 : same + 1 : 0, (float)(runs > 3 ? 3 : runs) / 3.f);
    }
    s->level = g->level; s->wet = g->weather == W_RAIN ? 1 : g->weather == W_SNOW ? 2 : 0;
    s->wind = (float)g->wind * (g->poss ? -1.f : 1.f) * (g->quarter % 2 ? 1.f : -1.f);
}
static void push(int *list, int v) { memmove(list + 1, list, 5 * sizeof *list); list[0] = v; }
static void quarter_over(Game *g, Report *r);
static void spend(Game *g, int secs, Report *r)
{
    if (secs <= 0 || g->state == G_TRY || g->quarter > 4) return;
    if (secs > g->clock) secs = g->clock;
    g->clock -= secs; g->st[g->poss].secs += secs;
    if (g->clock <= 0) r->quarter_end = 1;
}
/* the clock between plays */
static int runoff(const Game *g) { return !g->running ? 0 : g->tempo == T_HURRY ? 5 : g->tempo == T_MILK ? 24 : 13; }

int game_snap(Game *g, Sim *s, int off, int def, int hands, Report *r)
{
    int o = g->poss, k;
    memset(r, 0, sizeof *r); r->side = -1; r->was = o;
    if (g->state == G_SCRIMMAGE) {
        int run = runoff(g);
        if (off == P_SPIKE) run = 3;
        if (off == P_KNEEL && g->running) run = 28;
        if (run >= g->clock) {                                            /* the clock beat them to it */
            if (g->quarter < 4 || (g->quarter == 4 && run - g->clock > 0)) { spend(g, run, r); g->running = 0; snprintf(r->text, sizeof r->text, "The clock runs out."); quarter_over(g, r); return 0; }
        }
        spend(g, run, r); r->quarter_end = 0;
        if (off < OFF_PLAYS && (k = game_rand(g, 1000)) < 22) {           /* somebody jumps */
            int d = k < 12 ? -5 : 5, side = k < 12 ? o : !o;
            if (g->ball + d < 1) d = 1 - g->ball;
            if (d > 0 && g->ball + d > 99) d = 99 - g->ball;
            g->ball += d; g->need -= d; g->running = 0; g->st[side].flags++; g->st[side].flagyards += d < 0 ? -d : d;
            snprintf(r->flag, sizeof r->flag, "%s, %s: %d yard%s.", d < 0 ? "False start" : "Offside", g_team[g->team[side]].name, d < 0 ? -d : d, d == 1 || d == -1 ? "" : "s");
            if (g->need <= 0) { g->down = 1; g->need = within(10, 1, 100 - g->ball); r->first = 1; g->st[o].firsts++; }
            return 0;
        }
    }
    g->off = off; g->def = def; g->snapped = 1; g->seed = (uint32_t)game_rand(g, 0x1FFFFFFF) * 7u + 1u;
    if (off < OFF_PLAYS) { push(g->recent[o], off + 1); g->calls[o][off]++; push(g->def_recent[!o], def + 1); g->def_calls[!o][def]++; }
    seat(g, s, hands);
    return 1;
}

static void scored(Game *g, int side, int pts, const char *how, Report *r)
{
    ScoreLine *l;
    g->score[side] += pts; g->q[side][within(g->quarter - 1, 0, 4)] += pts;
    r->points = pts; r->side = side;
    if (g->lines == SCORES) { memmove(g->line, g->line + 1, (SCORES - 1) * sizeof g->line[0]); g->lines--; }
    l = &g->line[g->lines++]; l->side = side; l->clock = g->clock; l->quarter = g->quarter; l->points = pts; snprintf(l->how, sizeof l->how, "%s", how);
}
static void first_ten(Game *g, int side, int ball)
{
    g->poss = side; g->ball = within(ball, 1, 99); g->down = 1; g->need = within(10, 1, 100 - g->ball); g->state = G_SCRIMMAGE; g->running = 0; g->drive_plays = 0; g->drive_from = g->ball;
}
static void kickoff(Game *g, int side, int from) { g->poss = side; g->state = G_KICKOFF; g->ball = from; g->running = 0; }
static void over(Game *g, Report *r) { g->state = G_OVER; g->running = 0; r->over = 1; }

/* Overtime: each side gets the ball at the other's 25; still level, again (a season game ends level after two). */
static void ot_next(Game *g, Report *r)
{
    int s;
    if (g->ot_had[0] == g->ot_had[1]) {
        if (g->score[0] != g->score[1] || (!g->playoff && g->ot_had[0] >= 2)) { over(g, r); return; }
        g->quarter = 5 + g->ot_had[0]; s = (g->opening + g->ot_had[0]) & 1;
    } else s = g->ot_had[0] < g->ot_had[1] ? 0 : 1;
    g->ot_had[s]++; first_ten(g, s, 75);
}
static void quarter_over(Game *g, Report *r)
{
    r->quarter_end = 1;
    if (g->quarter == 1 || g->quarter == 3) { g->quarter++; g->clock = g->qsecs; return; }
    if (g->quarter == 2) { g->quarter = 3; g->clock = g->qsecs; g->timeouts[0] = g->timeouts[1] = 3; r->half = 1; kickoff(g, g->opening, 35); return; }
    if (g->quarter == 4) {
        if (g->score[0] != g->score[1] || g->drill) { over(g, r); return; }
        g->quarter = 5; g->clock = 0; g->ot_had[0] = g->ot_had[1] = 0; g->timeouts[0] = g->timeouts[1] = 1; ot_next(g, r);
    }
}
int game_timeout(Game *g, int side)
{
    if (g->timeouts[side] <= 0 || !g->running || g->state != G_SCRIMMAGE) return 0;
    g->timeouts[side]--; g->running = 0;
    return 1;
}

static int r0(float v) { return (int)floorf(v + .5f); }
void game_result(Game *g, const Sim *s, Report *r)
{
    const PlayResult *p = &s->res;
    int o = g->poss, d = !o, ot = g->quarter > 4, from = g->ball, off = g->off, gain, spot, was_first = g->need, kick = off >= P_FIELDGOAL, i;
    const char *us = g_team[g->team[o]].name, *them = g_team[g->team[d]].name;
    char at[16], who[24], to[24], tk[24];
    SideStats *st = &g->st[o];
    memset(r, 0, sizeof *r); r->side = -1; r->was = o;
    g->snapped = 0;
    snprintf(who, sizeof who, "%s", team_player(g->team[o], QB)); snprintf(to, sizeof to, "%s", team_player(g->team[o], p->target > 0 ? p->target : 1)); snprintf(tk, sizeof tk, "%s", p->tackler >= 11 ? team_player(g->team[d], p->tackler) : p->tackler >= 0 ? team_player(g->team[o], p->tackler) : "nobody");

    if (g->state == G_TRY) {                                              /* one or two more */
        int good = off == P_FIELDGOAL ? p->kind == R_FG_GOOD : p->kind == R_TD && p->side == 0, back = p->kind == R_TD && p->side == 1;
        if (good) { scored(g, o, off == P_FIELDGOAL ? 1 : 2, off == P_FIELDGOAL ? "Extra point" : "Two-point try", r); snprintf(r->text, sizeof r->text, off == P_FIELDGOAL ? "The extra point is good." : "Two more points! The %s are in!", us); }
        else if (back) { scored(g, d, 2, "Returned the try", r); snprintf(r->text, sizeof r->text, "The %s take it all the way back for two!", them); }
        else snprintf(r->text, sizeof r->text, off == P_FIELDGOAL ? (p->kind == R_FG_BLOCK ? "The extra point is blocked!" : "The extra point is no good!") : "They stop the two-point try!");
        if (ot) ot_next(g, r); else if (g->clock <= 0) { kickoff(g, o, 35); quarter_over(g, r); } else kickoff(g, o, 35);
        if (g->drill) over(g, r);
        return;
    }
    if (off == P_KICKOFF || off == P_ONSIDE) {
        spend(g, off == P_ONSIDE ? 3 : p->kind == R_TOUCHBACK ? 0 : r0(p->secs * .8f), r);
        if (p->kind == R_TD) {
            if (p->side) { scored(g, d, 6, "Kickoff return", r); snprintf(r->text, sizeof r->text, "%s takes the kickoff ALL THE WAY! Touchdown!", team_player(g->team[d], S2)); g->poss = d; g->state = G_TRY; r->big = 1; }
            else { scored(g, o, 6, "Fumbled kickoff", r); g->state = G_TRY; }
        } else if (p->side == 0) { r->turnover = 1; first_ten(g, o, within(r0(p->x) - 10, 1, 99)); snprintf(r->text, sizeof r->text, off == P_ONSIDE ? "The onside kick works! %s ball!" : "Fumble on the return! %s ball!", us); }
        else {
            spot = p->kind == R_TOUCHBACK ? 25 : p->kind == R_OUT && !p->returned ? 35 : within(100 - (r0(p->x) - 10), 1, 99);
            first_ten(g, d, spot);
            if (p->kind == R_TOUCHBACK) snprintf(r->text, sizeof r->text, "Touchback. The %s start at their 25.", them);
            else if (p->kind == R_OUT && !p->returned) snprintf(r->text, sizeof r->text, "The kickoff goes out of bounds! The %s start at their 35.", them);
            else if (off == P_ONSIDE) snprintf(r->text, sizeof r->text, "The %s fall on the onside kick at %s.", them, spot_at(g, d, spot, at));
            else snprintf(r->text, sizeof r->text, "%s brings it back to %s.", team_player(g->team[d], S2), spot_at(g, d, spot, at));
        }
        if (g->clock <= 0) quarter_over(g, r);
        return;
    }
    g->drive_plays++;
    if (off == P_FIELDGOAL) {
        spend(g, 4, r);
        if (p->kind == R_FG_GOOD) { char h[60]; snprintf(h, sizeof h, "%s %d yard field goal", team_player(g->team[o], KICKER), 117 - from); scored(g, o, 3, h, r); snprintf(r->text, sizeof r->text, "The %d-yard field goal is GOOD!", 117 - from); if (ot) ot_next(g, r); else kickoff(g, o, 35); }
        else { snprintf(r->text, sizeof r->text, p->kind == R_FG_BLOCK ? "BLOCKED! The %d-yard field goal never gets there." : "The %d-yard field goal is no good.", 117 - from); r->turnover = p->kind == R_FG_BLOCK; if (ot) ot_next(g, r); else first_ten(g, d, within(107 - from, 20, 99)); }
        if (g->drill) over(g, r);
        if (g->clock <= 0 && !ot) quarter_over(g, r);
        return;
    }
    if (off == P_PUNT) {
        spend(g, r0(p->secs * .8f), r);
        if (p->kind == R_TD && p->side) { scored(g, d, 6, "Punt return", r); snprintf(r->text, sizeof r->text, "%s brings the punt ALL THE WAY BACK! Touchdown!", team_player(g->team[d], S2)); g->poss = d; g->state = G_TRY; r->big = 1; if (ot) ot_next(g, r); }
        else if (p->side == 0) { first_ten(g, o, within(r0(p->x) - 10, 1, 99)); r->turnover = 1; snprintf(r->text, sizeof r->text, "The punt is dropped! The %s get it back!", us); }
        else {
            spot = p->kind == R_TOUCHBACK ? 20 : within(100 - (r0(p->x) - 10), 1, 99);
            if (ot) ot_next(g, r); else first_ten(g, d, spot);
            snprintf(r->text, sizeof r->text, p->kind == R_TOUCHBACK ? "The punt goes into the end zone: %d yards, touchback." : p->returned ? "A %d-yard punt, brought back to %s." : "A %d-yard punt, down at %s.", p->kind == R_TOUCHBACK ? 100 - from : r0(p->air), spot_at(g, d, spot, at));
        }
        if (g->drill) over(g, r);
        if (g->clock <= 0 && !ot) quarter_over(g, r);
        return;
    }
    (void)kick;
    /* a play from scrimmage */
    gain = p->kind == R_INCOMPLETE ? 0 : r0(p->x) - 10 - from;
    if (p->kind == R_TD && p->side == 0) gain = 100 - from;
    if (from + gain > 99 && p->kind != R_TD) gain = 99 - from;
    if (from + gain < 1 && p->kind != R_SAFETY && !p->side) gain = 1 - from;
    if (p->picked || (p->side && p->returned)) gain = 0;
    spend(g, off == P_SPIKE ? 1 : r0(p->secs * .9f) + 1, r);
    /* a flag during the play: taken when it helps */
    if (off < OFF_PLAYS && !p->fumble && !g->drill) {
        int f = game_rand(g, 1000);
        if (f < 24 && !p->side && (gain > 3 || p->kind == R_TD) && !p->sack) {
            int y = within(10, 0, from / 2);
            g->ball -= y; g->need += y; st->flags++; st->flagyards += y; g->running = 0; snprintf(r->flag, sizeof r->flag, "Holding, %s: %d yard%s. The play doesn't count.", us, y, y == 1 ? "" : "s"); snprintf(r->text, sizeof r->text, "%s", p->kind == R_TD ? "The touchdown comes back!" : "A good gain comes back.");
            if (g->clock <= 0 && !ot) quarter_over(g, r);
            return;
        }
        if (f > 965 && p->kind == R_INCOMPLETE && p->target > 0 && p->air > 4) {
            int y = within(r0(p->air), 5, 25);
            if (g->ball + y > 99) y = 99 - g->ball;
            g->ball += y; g->st[d].flags++; g->st[d].flagyards += y; g->down = 1; g->need = within(10, 1, 100 - g->ball); st->firsts++; r->first = 1; g->running = 0;
            snprintf(r->flag, sizeof r->flag, "Pass interference, %s: %d yard%s and a first down!", them, y, y == 1 ? "" : "s"); snprintf(r->text, sizeof r->text, "%s never had a chance to catch it.", to);
            if (g->clock <= 0 && !ot) {                                    /* a half can't end on the defense's foul: one more play */
                if (g->quarter == 2 || g->quarter == 4) { g->clock = 1; r->quarter_end = 0; } else quarter_over(g, r);
            }
            return;
        }
    }
    r->gain = gain;
    if (g->down == 3) { st->third++; if (p->kind == R_TD && !p->side) st->thirdmade++; }
    if (p->tackler >= 11) { g->man[d][p->tackler].tackles++; if (p->sack) g->man[d][p->tackler].sacks++; }
    if (p->picked && p->carrier >= 11) g->man[d][p->carrier].picks++;
    if (p->sack) { st->sacks++; st->passyards += gain; r->sack = 1; }
    else if (p->passed) {
        st->att++;
        if (p->caught) { st->comp++; st->passyards += gain; if (p->target > 0) { g->man[o][p->target].catches++; g->man[o][p->target].catchyards += gain; } }
    } else { i = p->carrier >= 0 && p->carrier < 11 ? p->carrier : QB; st->runs++; st->runyards += gain; g->man[o][i].runs++; g->man[o][i].runyards += gain; }
    r->big = gain >= 20;
    if (p->kind == R_TD) {
        int side = p->side ? d : o;
        char h[60];
        if (p->side) { st->turnovers++; r->turnover = 1; snprintf(h, sizeof h, "%s interception return", team_player(g->team[d], p->carrier >= 11 ? p->carrier : CB1)); snprintf(r->text, sizeof r->text, "INTERCEPTED! %s takes it all the way! Touchdown, %s!", team_player(g->team[d], p->carrier >= 11 ? p->carrier : CB1), them); }
        else if (p->caught) { g->man[o][p->target].td++; g->man[o][QB].td++; snprintf(h, sizeof h, "%.20s %d yard pass from %.20s", to, gain, who); snprintf(r->text, sizeof r->text, "TOUCHDOWN! %s to %s, %d yard%s!", who, to, gain, gain == 1 ? "" : "s"); }
        else { i = p->carrier >= 0 && p->carrier < 11 ? p->carrier : QB; g->man[o][i].td++; snprintf(h, sizeof h, "%s %d yard run", team_player(g->team[o], i), gain); snprintf(r->text, sizeof r->text, "TOUCHDOWN! %s runs it in from %d!", team_player(g->team[o], i), gain); }
        scored(g, side, 6, h, r); g->poss = side; g->state = G_TRY; g->running = 0; r->big = 1;
        if (!p->side && gain >= was_first) st->firsts++;
        if (g->drill) { if (side == 0 && g->score[0] > g->score[1]) over(g, r); else if (side) over(g, r); }
        if (!g->drill && ot && g->ot_had[0] == g->ot_had[1] && g->score[g->poss] > g->score[!g->poss]) over(g, r);
        if (!g->drill && g->quarter == 4 && g->clock <= 0 && (behind(g, side) > 2 || behind(g, side) < 0)) over(g, r);      /* the try can't change anything */
        return;
    }
    if (p->kind == R_SAFETY) {
        int side = p->side ? o : d;                                       /* who gets the two */
        scored(g, side, 2, "Safety", r); snprintf(r->text, sizeof r->text, "Tackled in the end zone! SAFETY! Two points for the %s!", g_team[g->team[side]].name);
        if (ot) { over(g, r); return; }
        kickoff(g, !side, 20);
        if (g->drill) over(g, r);
        if (g->clock <= 0) quarter_over(g, r);
        return;
    }
    if (p->side) {                                                        /* the other team has it */
        spot = p->kind == R_TOUCHBACK ? 20 : within(100 - (r0(p->x) - 10), 1, 99);
        st->turnovers++; r->turnover = 1;
        if (p->picked) snprintf(r->text, sizeof r->text, "INTERCEPTED by %s! %s ball at %s.", team_player(g->team[d], p->carrier >= 11 ? p->carrier : S1), them, spot_at(g, d, spot, at));
        else snprintf(r->text, sizeof r->text, "FUMBLE! The %s have it at %s!", them, spot_at(g, d, spot, at));
        if (ot) ot_next(g, r); else first_ten(g, d, spot);
        if (g->drill) over(g, r);
        if (g->clock <= 0 && !ot) quarter_over(g, r);
        return;
    }
    if (p->picked) {                                                      /* and the thief fumbled it back */
        st->turnovers++; first_ten(g, o, within(r0(p->x) - 10, 1, 99)); snprintf(r->text, sizeof r->text, "Intercepted, then FUMBLED! The %s get it right back!", us);
        if (g->clock <= 0 && !ot) quarter_over(g, r);
        return;
    }
    if (off == P_KNEEL) snprintf(r->text, sizeof r->text, "%s takes a knee.", who);
    else if (off == P_SPIKE) snprintf(r->text, sizeof r->text, "%s spikes it. The clock stops.", who);
    else if (p->sack) snprintf(r->text, sizeof r->text, "SACKED! %s gets %s, a loss of %d.", tk, who, -gain);
    else if (p->kind == R_INCOMPLETE) { if (p->target > 0) snprintf(r->text, sizeof r->text, "Incomplete, meant for %s.", to); else snprintf(r->text, sizeof r->text, "%s throws it away.", who); }
    else if (p->fumble) snprintf(r->text, sizeof r->text, "Fumble! But the %s fall on it.", us);
    else {
        const char *run = team_player(g->team[o], p->carrier >= 0 && p->carrier < 11 ? p->carrier : QB), *y = gain == 1 || gain == -1 ? "yard" : "yards";
        if (p->caught) { if (gain < 0) snprintf(r->text, sizeof r->text, "%s to %s, but it loses %d.", who, to, -gain); else if (!gain) snprintf(r->text, sizeof r->text, "%s to %s for no gain.", who, to); else snprintf(r->text, sizeof r->text, "%s to %s for %d %s%s", who, to, gain, y, gain >= 20 ? "!" : "."); }
        else if (gain < 0) snprintf(r->text, sizeof r->text, "%s stops %s for a loss of %d.", tk, run, -gain);
        else if (!gain) snprintf(r->text, sizeof r->text, "%s stops %s for nothing.", tk, run);
        else snprintf(r->text, sizeof r->text, "%s %s for %d %s%s", run, p->scramble ? "scrambles" : "runs", gain, y, gain >= 20 ? "!" : ".");
    }
    g->ball = within(from + gain, 1, 99);
    if (g->ball > g->far_ball) g->far_ball = g->ball;
    g->running = !(p->kind == R_INCOMPLETE || p->kind == R_OUT || off == P_SPIKE);
    if (gain >= g->need) { if (g->down == 3) st->thirdmade++; g->down = 1; g->need = within(10, 1, 100 - g->ball); st->firsts++; r->first = 1; }
    else {
        g->need -= gain;
        if (++g->down > 4) {
            r->turnover = 1; strncat(r->text, " Turnover on downs!", sizeof r->text - strlen(r->text) - 1);
            if (g->drill) over(g, r); else if (ot) ot_next(g, r); else first_ten(g, d, 100 - g->ball);
        }
    }
    if (g->clock <= 0 && !ot && g->state != G_OVER) quarter_over(g, r);
}

void game_finish_snapped(Game *g, Report *r)
{
    Sim s;
    seat(g, &s, 0);
    while (!s.over) sim_step(&s, NULL);
    game_result(g, &s, r);
}
void game_auto(Game *g, Report *r)
{
    Sim s;
    int off = game_cpu_offense(g), def = game_cpu_defense(g);
    g->tempo = g->quarter == 4 && left(g) < 120 ? (behind(g, g->poss) > 0 ? T_HURRY : behind(g, g->poss) < 0 ? T_MILK : T_NORMAL) : g->quarter == 2 && g->clock < 60 ? T_HURRY : T_NORMAL;
    if (g->clock < 90 && g->quarter % 2 == 0) { if (behind(g, g->poss) > 0) { if (g->running && g->clock > 8) game_timeout(g, g->poss); } else if (behind(g, !g->poss) > 0 && g->quarter == 4) game_timeout(g, !g->poss); }
    if (!game_legal(g, off)) off = g->state == G_KICKOFF ? P_KICKOFF : P_SLANTS;
    if (game_snap(g, &s, off, def, 0, r)) { while (!s.over) sim_step(&s, NULL); game_result(g, &s, r); }
}
