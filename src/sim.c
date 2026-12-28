/* ANetGridiron -- one play, as it happens.  See sim.h. */
#include "sim.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define DT (1.f / SIM_HZ)
#define MID (FIELD_W / 2)

const PlayInfo g_off_play[ALL_PLAYS] = {
    { "Dive",           "Straight ahead. A yard when you need one.", 1 },
    { "Off tackle",     "Behind the right side of the line.", 1 },
    { "Sweep",          "Race for the corner. Big gain or a loss.", 1 },
    { "Draw",           "Looks like a pass. Beats a blitz.", 1 },
    { "QB sneak",       "Inches to go.", 1 },
    { "Quick slants",   "Three steps and throw. Beats man coverage.", 0 },
    { "Screen",         "Let them come, then dump it to the back.", 0 },
    { "Curls",          "Eight yards, turn around. Beats zones.", 0 },
    { "Flood right",    "Three receivers, three depths, one side.", 0 },
    { "Crossers",       "They run past each other. Needs some time.", 0 },
    { "Four verticals", "Everybody go deep!", 0 },
    { "Play action",    "Fake the run, throw behind it.", 0 },
    { "Take a knee",    "Run the clock. Lose a yard.", 1 },
    { "Spike it",       "Stop the clock. Costs a down.", 0 },
    { "Field goal",     "Three points.", 0 },
    { "Punt",           "Give it up, far away.", 0 },
    { "Kick deep",      "", 0 },
    { "Onside kick",    "Try to get it right back.", 0 },
};
const PlayInfo g_def_play[DEF_PLAYS] = {
    { "Cover 2",        "Two deep, five under. Sound against anything.", 0 },
    { "Cover 3",        "Three deep. Safe, but short throws are there.", 0 },
    { "Man to man",     "Everyone takes a man. One deep safety.", 0 },
    { "Linebacker blitz", "Six rush. The quarterback has to hurry.", 0 },
    { "All-out blitz",  "Seven rush! Nobody is home behind them.", 0 },
    { "Stack the line", "Stop the run. Weak against the pass.", 0 },
    { "Prevent",        "Nothing deep. Gives up the short ones.", 0 },
};

int sim_rand(Sim *s, int n)
{
    uint32_t r = s->rng;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    s->rng = r ? r : 1;
    return (int)((s->rng >> 3) % (uint32_t)n);
}
static float rnd(Sim *s) { return (float)sim_rand(s, 10000) / 10000.f; }                    /* 0-1 */
static float bell(Sim *s) { return (rnd(s) + rnd(s) + rnd(s) + rnd(s) - 2.f) * 1.7f; }       /* about -1..1, mostly near 0 */
static float dist(float ax, float ay, float bx, float by) { return hypotf(ax - bx, ay - by); }
static float apart(const Man *a, const Man *b) { return dist(a->x, a->y, b->x, b->y); }
static float lim(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static int team(int i) { return i >= 11; }
static float ahead(int i) { return team(i) ? -1.f : 1.f; }
static void say(Sim *s, const char *t) { snprintf(s->say, sizeof s->say, "%s", t); }

float sim_open(const Sim *s, int man)
{
    float best = 99;
    int i, from = team(man) ? 0 : 11;
    for (i = from; i < from + 11; i++) if (s->m[i].down <= 0) { float d = apart(&s->m[i], &s->m[man]); if (d < best) best = d; }
    return best;
}

/* ------------------------------------------------------------------ */
/*  Routes: legs of (yards past the line, yards toward the middle)     */
/* ------------------------------------------------------------------ */
typedef struct { signed char d, in; } Leg;
#define LEGS 3
/* in the order RB, TE, WRA (top), WRB (bottom), WRC (slot, bottom) */
static const Leg ROUTE[OFF_PLAYS][TARGETS][LEGS] = {
    [P_SLANTS] = { { { 1, -8 }, { 3, -14 }, { 3, -15 } }, { { 5, 0 }, { 6, 3 }, { 6, 5 } }, { { 3, 0 }, { 9, 9 }, { 16, 20 } }, { { 3, 0 }, { 9, 9 }, { 16, 20 } }, { { 2, 0 }, { 4, -8 }, { 6, -11 } } },
    [P_SCREEN] = { { { -5, -7 }, { -4, -10 }, { -4, -10 } }, { { 9, 2 }, { 18, 4 }, { 25, 4 } }, { { 12, 0 }, { 22, 0 }, { 30, 0 } }, { { 12, 0 }, { 22, 0 }, { 30, 0 } }, { { 8, 5 }, { 14, 12 }, { 18, 16 } } },
    [P_CURLS]  = { { { 1, -5 }, { 4, -6 }, { 4, -6 } }, { { 8, 0 }, { 6, 2 }, { 6, 2 } }, { { 12, 0 }, { 9, 2 }, { 9, 2 } }, { { 12, 0 }, { 9, 2 }, { 9, 2 } }, { { 7, 0 }, { 5, 1 }, { 5, 1 } } },
    [P_FLOOD]  = { { { 1, -10 }, { 3, -17 }, { 5, -18 } }, { { 7, 0 }, { 10, 8 }, { 11, 16 } }, { { 10, 0 }, { 16, 10 }, { 18, 24 } }, { { 14, 0 }, { 26, -1 }, { 40, -1 } }, { { 9, 0 }, { 12, -8 }, { 12, -11 } } },
    [P_CROSS]  = { { { 0, -6 }, { 3, -9 }, { 3, -10 } }, { { 5, 3 }, { 7, 14 }, { 8, 26 } }, { { 12, 0 }, { 14, 12 }, { 15, 28 } }, { { 14, 0 }, { 22, 8 }, { 36, 16 } }, { { 4, 3 }, { 5, 14 }, { 6, 30 } } },
    [P_VERTS]  = { { { 1, -5 }, { 4, -7 }, { 5, -7 } }, { { 12, 0 }, { 24, 2 }, { 44, 2 } }, { { 12, 0 }, { 26, 0 }, { 50, 0 } }, { { 12, 0 }, { 26, 0 }, { 50, 0 } }, { { 12, 0 }, { 24, 3 }, { 44, 4 } } },
    [P_PAPOST] = { { { 0, 1 }, { 3, -4 }, { 5, -8 } }, { { 2, 1 }, { 9, 8 }, { 12, 18 } }, { { 13, 0 }, { 24, 9 }, { 42, 17 } }, { { 14, 0 }, { 17, -4 }, { 18, -5 } }, { { 6, 0 }, { 11, 8 }, { 12, 20 } } },
};
static int is_pass(int p) { return p >= P_SLANTS && p <= P_PAPOST; }
static int is_run(int p) { return p <= P_SNEAK; }

static void route_goal(const Sim *s, int i, float *x, float *y)
{
    const Leg *l = &ROUTE[s->off][i - RB][s->m[i].leg];
    const Man *m = &s->m[i];
    *x = lim(s->los + (float)l->d, 1, 118);
    *y = lim(m->zy + (m->zy < MID ? 1.f : -1.f) * (float)l->in, 1.5f, FIELD_W - 1.5f);
}

/* ------------------------------------------------------------------ */
/*  Lining up                                                          */
/* ------------------------------------------------------------------ */
static void place(Sim *s, int i, float x, float y, float speed)
{
    Man *m = &s->m[i];
    memset(m, 0, sizeof *m);
    m->x = lim(x, .5f, 119.5f); m->y = lim(y, 1, FIELD_W - 1); m->speed = speed * (s->wet == 2 ? .93f : s->wet ? .97f : 1); m->foe = -1; m->face = ahead(i); m->zx = m->x; m->zy = m->y;
}
static float quick(int rating) { return (float)(rating - 75) * .022f; }        /* yards a second */
static void zone(Sim *s, int i, float d, float y) { s->m[i].mode = M_ZONE; s->m[i].zx = s->los + d; s->m[i].zy = y; }
static void cover(Sim *s, int i, int who) { s->m[i].mode = M_COVER; s->m[i].foe = who; }

static void line_up(Sim *s)
{
    const SideRating *o = &s->r[0], *d = &s->r[1];
    float L = s->los, run = quick(o->run), wr = quick(o->pass), df = quick(d->def), cv = quick(d->cover);
    int i, close = s->off == P_SNEAK || s->off == P_DIVE;
    place(s, QB, L - (is_run(s->off) || s->off == P_PAPOST ? 1.6f : 5.f), MID, 7.0f);
    place(s, RB, L - 6.2f, MID + (s->off == P_SWEEP ? 2.5f : is_run(s->off) || s->off == P_PAPOST ? 0 : 2.6f), 8.3f + run);
    place(s, TE, L - .6f, MID + 5.4f, 7.6f + wr);
    place(s, WRA, L - .6f, 6, 8.7f + wr);
    place(s, WRB, L - .6f, FIELD_W - 6, 8.7f + wr);
    place(s, WRC, L - 1.5f, close ? MID - 5.6f : FIELD_W - 14, 8.5f + wr);
    for (i = LT; i <= RT; i++) { place(s, i, L - .8f, MID + (float)(i - CN) * 1.8f, 5.6f); s->m[i].mode = M_BLOCK; }
    for (i = RB; i <= WRC; i++) s->m[i].mode = is_pass(s->off) ? M_ROUTE : M_BLOCK;
    for (i = DE1; i <= DE2; i++) { static const float Y[4] = { -5.2f, -1.6f, 1.6f, 5.6f }; place(s, i, L + .9f, MID + Y[i - DE1], i == DE1 || i == DE2 ? 7.1f + df : 5.9f + df); s->m[i].mode = M_RUSH; }
    for (i = LB1; i <= LB3; i++) place(s, i, L + 4.6f, MID + (float)(i - LB2) * 6.f, 7.6f + df);
    place(s, CB1, L + 5, 6.5f, 8.65f + cv); place(s, CB2, L + 5, FIELD_W - 6.5f, 8.65f + cv);
    place(s, S1, L + 13, MID - 9, 8.4f + cv); place(s, S2, L + 12, MID + 10, 8.4f + cv);
    switch (s->def) {
    case D_BASE:
        zone(s, CB1, 5, 6); zone(s, CB2, 5, FIELD_W - 6); zone(s, LB1, 8, MID - 9); zone(s, LB2, 9, MID); zone(s, LB3, 8, MID + 9); zone(s, S1, 18, MID - 13); zone(s, S2, 18, MID + 13); break;
    case D_COVER3:
        zone(s, CB1, 18, 8); zone(s, CB2, 18, FIELD_W - 8); zone(s, S1, 20, MID); zone(s, S2, 7, MID + 14); zone(s, LB1, 7, MID - 13); zone(s, LB2, 7, MID - 3); zone(s, LB3, 7, MID + 6); break;
    case D_MAN:
        cover(s, CB1, WRA); cover(s, CB2, WRB); cover(s, S2, WRC); cover(s, LB3, TE); cover(s, LB1, RB); zone(s, LB2, 8, MID); zone(s, S1, 20, MID);
        s->m[S2].x = L + 6; s->m[S2].y = s->m[WRC].y; break;
    case D_LBBLITZ:
        cover(s, CB1, WRA); cover(s, CB2, WRB); cover(s, S2, WRC); cover(s, LB3, TE); zone(s, S1, 16, MID); s->m[LB1].mode = s->m[LB2].mode = M_RUSH;
        s->m[LB1].x = s->m[LB2].x = L + 2.4f; s->m[S2].x = L + 6; s->m[S2].y = s->m[WRC].y; break;
    case D_ALLOUT:
        cover(s, CB1, WRA); cover(s, CB2, WRB); cover(s, S2, WRC); for (i = LB1; i <= LB3; i++) { s->m[i].mode = M_RUSH; s->m[i].x = L + 1.8f; } cover(s, S1, TE); s->m[S1].x = L + 9; s->m[S1].y = MID + 4;
        s->m[S2].x = L + 6; s->m[S2].y = s->m[WRC].y; break;
    case D_STACK:
        cover(s, CB1, WRA); cover(s, CB2, WRB); for (i = LB1; i <= LB3; i++) { s->m[i].x = L + 2.7f; s->m[i].y = MID + (float)(i - LB2) * 4.4f; if (i == LB2) zone(s, i, 3.5f, s->m[i].y); else s->m[i].mode = M_RUSH; } s->m[S2].x = L + 5; s->m[S2].y = MID + 8; cover(s, S2, WRC); zone(s, S1, 11, MID); break;
    default:
        s->m[CB1].x = s->m[CB2].x = L + 11; s->m[S1].x = s->m[S2].x = L + 20; zone(s, CB1, 24, 8); zone(s, CB2, 24, FIELD_W - 8); zone(s, S1, 28, MID - 7); zone(s, S2, 28, MID + 7); zone(s, LB1, 13, MID - 14); zone(s, LB2, 14, MID); zone(s, LB3, 13, MID + 14); break;
    }
    for (i = 0; i < MEN; i++) s->m[i].speed *= 1 + bell(s) * .035f;        /* some downs he's a step quicker */
    for (i = 11; i < MEN; i++) if (s->m[i].mode == M_ZONE) { s->m[i].zx += bell(s) * 1.6f; s->m[i].zy += bell(s) * 1.8f; }
    for (i = 11; i < MEN; i++) {                         /* nobody lines up in the seats */
        if (s->m[i].x > 119) s->m[i].x = 119;
        if (s->m[i].zx > 118) s->m[i].zx = 118;
        /* the front reads the play first; a fake holds the ones who read the run */
        s->react[i] = (i <= DE2 ? .25f : i <= LB3 ? .55f : .95f) + rnd(s) * .3f - (float)(d->def - 75) * .008f + (s->def == D_STACK ? -.42f : s->def == D_PREVENT ? .35f : 0);
        if (s->off == P_SWEEP) s->react[i] += .22f;
        if (s->off == P_OFFTACKLE) s->react[i] += .12f;
        if (s->off == P_DRAW) s->react[i] += i <= LB3 && i >= LB1 ? .6f : .35f;
    }
}

static void line_up_kick(Sim *s)
{
    int i, ko = s->off != P_PUNT;
    float L = s->los;
    for (i = 0; i < 11; i++) {
        if (ko) place(s, i, L - (i ? 1.f : 7.f), i ? 3.f + (float)(i - 1) * 5.2f : MID, i ? 8.3f : 6.5f);
        else if (i == 0) place(s, 0, L - 14, MID, 6.5f);
        else place(s, i, L - .8f, i == 1 ? 4 : i == 2 ? FIELD_W - 4 : MID + (float)(i - 6.5f) * 1.9f, i <= 2 ? 8.6f : 7.7f);
        s->m[i].mode = M_CHASE;
    }
    for (i = 11; i < MEN; i++) {
        int k = i - 11;
        if (s->off == P_ONSIDE) place(s, i, L + 10.5f + (float)(k % 2) * 3, 4 + (float)k * 4.5f, 7.8f);
        else if (ko) place(s, i, k < 10 ? L + 14 + (float)(k / 4) * 13.f : 104, k < 10 ? 7 + (float)(k % 4) * 13 + (float)(k / 4) * 2 : MID, k < 10 ? 7.7f : 8.6f);
        else place(s, i, k < 8 ? L + 1 + (float)(k % 2) * 5 : k < 10 ? L + 24 : lim(L + 44, 0, 108), k < 8 ? MID + (float)(k - 3.5f) * 2.6f : k == 8 ? MID - 11 : k == 9 ? MID + 11 : MID, k < 10 ? 7.6f : 8.6f);
        s->m[i].mode = M_BLOCK;
    }
}

void sim_seen(Sim *s, int seen, float fooled)
{
    int i;
    s->seen = seen; s->fooled = fooled;
    for (i = 11; i < MEN; i++) { s->react[i] -= .13f * (float)seen; s->m[i].speed *= 1 + .014f * (float)seen; }
}

void sim_start(Sim *s, int off, int def, float los, float first, const SideRating r[2], uint32_t seed, int hands)
{
    memset(s, 0, sizeof *s);
    s->off = off; s->def = def; s->los = los; s->first = first; s->r[0] = r[0]; s->r[1] = r[1]; s->rng = seed ? seed : 1; s->level = 1; s->power = -1; s->fooled = .6f;
    s->target = -1; s->res.target = s->res.carrier = s->res.tackler = -1;
    if (off >= P_PUNT && off <= P_ONSIDE) line_up_kick(s); else line_up(s);
    s->carrier = QB; s->ball = B_HELD; s->bx = s->m[QB].x; s->by = s->m[QB].y; s->bz = 1;
    s->you = hands == 1 ? QB : hands == 2 ? (off >= P_PUNT ? S2 : LB2) : -1;
}

/* ------------------------------------------------------------------ */
/*  Moving                                                             */
/* ------------------------------------------------------------------ */
static void go(Man *m, float tx, float ty, float speed)
{
    float dx = tx - m->x, dy = ty - m->y, d = hypotf(dx, dy), ax, ay, a, most = 17.f * DT;
    if (d < .05f) { m->vx *= .6f; m->vy *= .6f; return; }
    if (d < speed * .25f) speed = d / .25f;
    ax = dx / d * speed - m->vx; ay = dy / d * speed - m->vy; a = hypotf(ax, ay);
    if (a > most) { ax *= most / a; ay *= most / a; }
    m->vx += ax; m->vy += ay;
    if (fabsf(m->vx) > .4f) m->face = m->vx > 0 ? 1.f : -1.f;
}
/* run at where he'll be */
static void hunt(Sim *s, int i, int who, float speed)
{
    Man *m = &s->m[i], *c = &s->m[who];
    float d = apart(m, c), t = lim(d / 9.f, 0, 1.6f);
    go(m, c->x + c->vx * t + (d > 4 ? ahead(who) * .8f : 0), c->y + c->vy * t, speed);
}

static void finish(Sim *s, int kind, int side, float x)
{
    if (s->over) return;
    s->over = 1; s->res.kind = kind; s->res.side = side; s->res.x = x; s->res.secs = s->t; s->ball = B_DEAD;
    if (s->carrier >= 0) s->res.carrier = s->carrier;
}

/* who's free to block, and whom */
static void block(Sim *s, int i)
{
    Man *m = &s->m[i];
    int j, best = -1, side = team(i), from = side ? 0 : 11, c = s->carrier >= 0 ? s->carrier : i;
    float score = 1e9f, cx = s->carrier >= 0 ? s->m[c].x : s->tx, cy = s->carrier >= 0 ? s->m[c].y : s->ty;
    if (m->foe >= 0 && s->m[m->foe].down <= 0 && s->m[m->foe].hold > 0) {       /* engaged: stay in front of him */
        Man *f = &s->m[m->foe];
        go(m, f->x + (cx - f->x) * .12f, f->y + (cy - f->y) * .12f, 4);
        return;
    }
    m->foe = -1;
    for (j = from; j < from + 11; j++) {
        Man *f = &s->m[j];
        float d;
        int k, taken = 0;
        if (f->down > 0 || f->hold != 0) continue;                       /* held already, or just got away */
        for (k = side ? 11 : 0; k < (side ? 22 : 11); k++) if (k != i && s->m[k].foe == j && s->m[k].mode == M_BLOCK) taken = 1;
        d = apart(m, f) + .35f * dist(f->x, f->y, cx, cy) + (float)taken * 5;
        if (i >= LT && i <= RT && !side && f->mode != M_RUSH && is_pass(s->off)) d += 4;
        if (d < score) { score = d; best = j; }
    }
    if (best < 0 || (is_pass(s->off) && !side && !s->thrown && i >= LT && i <= RT && apart(m, &s->m[best]) > 5)) { go(m, m->zx - (is_pass(s->off) && !side ? 1.8f : 0), m->zy, 3); return; }
    m->foe = best;
    {
        Man *f = &s->m[best];
        float d = apart(m, f), lead = lim(d / 8, 0, 1);
        go(m, f->x + f->vx * lead + (cx - f->x) * .18f, f->y + f->vy * lead + (cy - f->y) * .18f, i >= LT && i <= RT && !side ? 5.6f : m->speed * .93f);
        if (d < 1.15f) {                                                /* got him: for how long? */
            float good = (float)(s->r[side].line - s->r[!side].def) * .012f, edge = !side && is_run(s->off) && ((s->off == P_SWEEP && (i == TE || i == WRB || i == WRC)) || (s->off == P_OFFTACKLE && (i == TE || i == RT || i == RG))) ? 1.6f : !side && s->off == P_DRAW ? 1.35f : 1, base = s->off == P_PUNT ? .32f : s->off > P_PUNT ? .55f : is_pass(s->off) && !side && !s->thrown ? 1.8f : i >= LT && i <= RT && !side ? 1.6f : .95f;
            if (s->def == D_STACK && !side && is_run(s->off)) base *= .5f;               /* too many to block */
            f->hold = lim(base * edge * (1 + good) * (.3f + 1.4f * rnd(s)), .25f, 7);
            f->foe = f->mode == M_COVER ? f->foe : -1;
        }
    }
}

/* the runner picks his way: of thirteen headings, the one that goes farthest */
static void carry(Sim *s, int i)
{
    Man *m = &s->m[i];
    float best = -1e9f, bx = 0, by = 0, up = ahead(i);
    int k, j, from = team(i) ? 0 : 11;
    float skill = m->speed * (s->res.caught ? .92f : .96f);
    if (!s->thrown && !s->res.returned && s->t < 1.75f && i == RB && is_run(s->off) && m->x < s->los - 1.6f && sim_open(s, i) > 1.9f) {       /* to the hole first */
        float hy = s->off == P_SWEEP ? MID + 15 : s->off == P_OFFTACKLE ? MID + 3.9f : s->off == P_DRAW ? MID - .9f : MID + 1;
        if (s->off != P_SWEEP || m->y < MID + 8) { go(m, s->los + (s->off == P_SWEEP ? -2.5f : 1.5f), hy, skill * .93f); return; }
    }
    for (k = -6; k <= 6; k++) {
        float a = (float)k * .21f, dx = cosf(a) * up, dy = sinf(a), v = dx * up * 4.2f;
        float ex = m->x + dx * 5, ey = m->y + dy * 5;
        for (j = from; j < from + 11; j++) {
            const Man *f = &s->m[j];
            float px, py, d, q;
            if (f->down > 0) continue;
            for (q = 1.5f; q <= 6; q += 1.5f) {                        /* how close will he be to me along the way? */
                float t = q / 8;
                px = f->x + f->vx * t * .6f; py = f->y + f->vy * t * .6f;
                d = dist(m->x + dx * q, m->y + dy * q, px, py);
                if (d < 3) v -= (3 - d) * (f->hold > 0 ? .4f : 1.2f) * (1.35f - q * .15f);
            }
        }
        if (ey < 1.5f || ey > FIELD_W - 1.5f) v -= 5;
        if (k * (m->vy > 0 ? 1 : -1) >= 0) v += .25f;
        (void)ex;
        if (v > best) { best = v; bx = dx; by = dy; }
    }
    go(m, m->x + bx * 6, m->y + by * 6, skill);
}

static void throw_at(Sim *s, int who)
{
    Man *q = &s->m[QB], *w;
    float gx, gy, d = 0, t = .5f, err, open;
    int k;
    s->thrown = 1; s->res.passed = 1; s->res.target = s->target = who; s->fx = q->x; s->fy = q->y; s->carrier = -1; s->ball = B_AIR; s->ft = 0;
    if (who < 0) { s->tx = q->x + 18; s->ty = q->y < MID ? -4 : FIELD_W + 4; s->fd = 1; s->res.air = 0; return; }
    w = &s->m[who]; gx = w->x; gy = w->y;
    for (k = 0; k < 3; k++) {                                           /* lead him */
        float rx, ry, a;
        gx = w->x + w->vx * t; gy = w->y + w->vy * t;
        if (w->mode == M_ROUTE) { route_goal(s, who, &rx, &ry); a = dist(w->x, w->y, rx, ry); if (hypotf(w->vx, w->vy) * t > a) { float f = a / (hypotf(w->vx, w->vy) * t + .01f); gx = w->x + (gx - w->x) * (.4f * f + .6f * f); gy = w->y + (gy - w->y) * f; } }
        d = dist(q->x, q->y, gx, gy); t = .18f + d / (d > 26 ? 21.f : 24.f);
    }
    open = sim_open(s, QB);
    err = (.35f + d * .036f + (d > 20 ? (d - 20) * .07f : 0)) * (1 + (float)(78 - s->r[0].pass) * .012f) * (open < 2 ? 1.7f : open < 3.5f ? 1.25f : 1) * (s->wet ? 1.15f : 1);
    s->tx = lim(gx + bell(s) * err, 0, 121); s->ty = lim(gy + bell(s) * err, -2, FIELD_W + 2); s->fd = t; s->res.air = s->tx - s->los;
}

/* the passer left to himself: takes the first man open enough, less picky as time passes */
static void pocket(Sim *s, int ours)
{
    Man *q = &s->m[QB];
    static const float READY[OFF_PLAYS] = { [P_SLANTS] = .75f, [P_SCREEN] = 1.25f, [P_CURLS] = 1.5f, [P_FLOOD] = 1.5f, [P_CROSS] = 1.7f, [P_VERTS] = 1.9f, [P_PAPOST] = 1.75f };
    float heat = sim_open(s, QB), want, best = -1e9f, back = s->off == P_SLANTS ? 5.5f : s->off == P_VERTS || s->off == P_PAPOST ? 8.5f : 7;
    int i, pick = -1, rushers = 0, look;
    float ready;
    for (i = 11; i < MEN; i++) rushers += s->m[i].mode == M_RUSH;
    ready = READY[s->off] - (rushers > 6 ? .45f : rushers > 5 ? .15f : 0);         /* he sees it coming */
    if (ready < .6f) ready = .6f;
    if (s->off == P_SCREEN) back = 9;
    if (heat < 2.6f && s->t > 1) { int j, n = 11; for (j = 11; j < MEN; j++) if (s->m[j].down <= 0 && apart(q, &s->m[j]) < apart(q, &s->m[n])) n = j; go(q, q->x + (q->x - s->m[n].x) * 2 + 1, q->y + (q->y - s->m[n].y) * 3, q->speed * .8f); }
    else go(q, s->los - back, MID, q->speed * .75f);
    if (s->t < ready) return;
    want = lim(3.9f - (s->t - ready) * .9f, 1.9f, 4);
    if (heat < 3) want -= rushers > 6 ? 1.3f : .5f;
    want += bell(s) * .7f;                                               /* he doesn't see everything right */
    {                                                                     /* one man at a time, the first look anywhere */
        static const unsigned char LOOK[TARGETS] = { WRA, WRC, WRB, TE, RB };
        int n = (int)((s->t - ready) / (rushers > 5 ? .2f : .32f));
        look = s->off == P_SCREEN ? RB : n > 7 ? 0 : LOOK[(n + (int)(s->los * 7 + s->m[WRA].speed * 1000)) % TARGETS];
    }
    for (i = RB; i <= WRC; i++) {
        const Man *w = &s->m[i];
        float t = dist(q->x, q->y, w->x, w->y) / 22, o = 99, v;
        int j;
        if (w->down > 0 || w->mode != M_ROUTE || (look && look != i)) continue;
        for (j = 11; j < MEN; j++) if (s->m[j].down <= 0) { float e = dist(w->x + w->vx * t, w->y + w->vy * t, s->m[j].x + s->m[j].vx * t * .7f, s->m[j].y + s->m[j].vy * t * .7f); if (e < o) o = e; }
        v = lim(o, 0, 6) + lim((w->x - s->los) * .045f, -.5f, 1.1f) + (s->off == P_SCREEN && i == RB ? 3 : 0);
        if (w->x + w->vx * t >= s->first) v += .7f;
        if (o < want && !(s->off == P_SCREEN && i == RB && o > 1.5f)) continue;
        if (v > best) { best = v; pick = i; }
    }
    if (pick >= 0) { throw_at(s, pick); return; }
    if (s->t > 3.4f && q->x < s->los && (heat > 3 || rnd(s) < .05f)) { q->mode = M_CARRY; s->res.scramble = 1; return; }
    if (heat < 1.7f && s->t > 1.6f && rnd(s) < .09f) throw_at(s, -1);
    (void)ours;
}

static void come_down(Sim *s)                     /* the pass gets there */
{
    Man *w = s->target >= 0 ? &s->m[s->target] : NULL;
    int j, near = -1;
    float dw, dn = 99, p, pick;
    if (!w || s->tx < 0 || s->tx > 120 || s->ty < 0 || s->ty > FIELD_W) { finish(s, R_INCOMPLETE, 0, s->los); return; }
    dw = dist(w->x, w->y, s->tx, s->ty);
    for (j = 11; j < MEN; j++) if (s->m[j].down <= 0) { float d = dist(s->m[j].x, s->m[j].y, s->tx, s->ty); if (d < dn) { dn = d; near = j; } }
    p = dw < .9f ? .9f : dw < 2.8f ? .9f - (dw - .9f) * .4f : 0;
    p += (float)(s->r[0].pass - 78) * .004f;
    if (dn < 2.2f) p -= (2.2f - dn) * .24f * (1 + (float)(s->r[1].cover - 75) * .01f);
    if (s->res.air > 14) p -= (s->res.air - 14) * .011f;
    if (s->wet) p -= .05f;
    p -= .04f * (float)s->seen;                             /* they knew it was coming */
    pick = dn < 1.5f ? (1.5f - dn) * .035f + (dw > dn + .5f ? .035f : 0) + (float)(s->r[1].cover - 75) * .001f : 0;
    if (dn < 2.5f) pick += .012f * (float)s->seen;
    if (rnd(s) < pick) {
        s->carrier = near; s->ball = B_HELD; s->res.picked = 1; s->res.returned = 1; s->m[near].mode = M_CARRY; s->m[near].hold = 0; say(s, "INTERCEPTED!");
        if (s->you >= 0) s->you = team(s->you) ? near : s->you;
        return;
    }
    if (rnd(s) < p) {
        s->carrier = s->target; s->ball = B_HELD; s->res.caught = 1; w->mode = M_CARRY; if (s->you >= 0 && !team(s->you)) s->you = s->target;
        if (dn > 3.5f && s->tx - s->los > 12) say(s, "WIDE OPEN!");
        return;
    }
    finish(s, R_INCOMPLETE, 0, s->los);
}

static void tackle(Sim *s, int d)
{
    int c = s->carrier, side = team(c), helpers = 0, j;
    Man *m = &s->m[c], *f = &s->m[d];
    float p, mv = hypotf(m->vx, m->vy);
    for (j = side ? 0 : 11; j < (side ? 11 : 22); j++) if (j != d && s->m[j].down <= 0 && s->m[j].hold <= 0 && apart(&s->m[j], m) < 1.9f) helpers++;
    p = .74f + (float)helpers * .14f + (float)(s->r[!side].def - (side ? 75 : s->r[0].run)) * .006f;
    if (f->hold > 0) p *= .3f;                                            /* an arm, from inside a block */
    if (f->foe == c && f->mode == M_CHASE && f->vx * m->vx < 0) p += .05f;
    if (c == QB && !s->thrown) p += .12f;
    if (c == s->you) p -= .06f;
    if (mv < 2) p += .15f;
    if (rnd(s) >= p) { f->down = f->hold > 0 ? .1f : .9f; if (f->hold <= 0) { say(s, "BROKEN TACKLE!"); m->vx *= .72f; m->vy *= .72f; } return; }
    s->res.tackler = d; m->down = 9; f->down = 9;
    if (rnd(s) < (c == QB && !s->thrown ? .045f : .011f) + (s->wet ? .006f : 0)) {
        s->res.fumble = rnd(s) < .47f ? 2 : 1;                            /* 2: the other team has it */
        say(s, "FUMBLE!");
        finish(s, R_TACKLE, s->res.fumble == 2 ? !side : side, m->x);
        return;
    }
    s->res.sack = c == QB && !s->thrown && is_pass(s->off) && m->x < s->los && !side;
    if (!side && m->x < 10) { finish(s, R_SAFETY, 0, m->x); return; }
    if (side && m->x > 110) { finish(s, s->res.returned ? R_TOUCHBACK : R_SAFETY, 1, m->x); return; }
    finish(s, R_TACKLE, side, m->x);
}

/* ------------------------------------------------------------------ */
/*  Kicks                                                              */
/* ------------------------------------------------------------------ */
float sim_fg_chance(float yards, int kick, int wet)
{
    float c = 1.02f - (yards > 28 ? (yards - 28) * .0145f : 0) - (yards > 48 ? (yards - 48) * .024f : 0) + (float)(kick - 75) * .006f - (float)wet * .05f;
    return lim(c, .02f, .99f);
}
static void kick(Sim *s, const SimInput *in)
{
    Man *k = &s->m[QB];
    float pw = s->power, am = s->aim, len, kr = (float)(s->r[0].kick - 75);
    (void)in;
    if (pw < 0) { pw = .88f + bell(s) * .11f; am = bell(s) * .35f; }        /* the computer's foot */
    s->fx = k->x; s->fy = k->y; s->ft = 0; s->ball = B_KICK; s->carrier = -1;
    if (s->off == P_ONSIDE) { len = 11 + rnd(s) * 5; s->fd = 1.3f; }
    else if (s->off == P_KICKOFF) { len = (66 + kr * .4f) * lim(pw, .3f, 1.1f) + 8 + s->wind; s->fd = 3.7f; }
    else { len = (52 + kr * .35f) * lim(pw, .3f, 1.1f) + 14 + s->wind; s->fd = 3.9f; }
    if (s->wet) len *= .95f;
    s->tx = lim(k->x + len + bell(s) * 3, 0, 124); s->ty = lim(MID + am * 17 + bell(s) * 3, -3, FIELD_W + 3);
    s->res.air = s->tx - s->los;
}
static void kick_lands(Sim *s)
{
    int j, c = S2, i;
    float d = 1e9f;
    if (s->off == P_ONSIDE) {                                             /* a scramble for it */
        for (j = 0; j < MEN; j++) { float e = dist(s->m[j].x, s->m[j].y, s->tx, s->ty) ; if (e < d) { d = e; c = j; } }
        if (team(c) != (rnd(s) >= .14f)) { for (d = 1e9f, i = team(c) ? 0 : 11, j = i; j < i + 11; j++) { float e = dist(s->m[j].x, s->m[j].y, s->tx, s->ty); if (e < d) { d = e; c = j; } } }
        s->carrier = c; s->m[c].down = 9; s->bx = s->tx; s->by = s->ty; say(s, team(c) ? "RECOVERED" : "THEY GOT IT BACK!"); finish(s, R_DOWNED, team(c), lim(s->tx, 1, 109)); return;
    }
    if (s->tx >= 119 || (s->tx > 110 && (s->off == P_PUNT || rnd(s) < .75f))) { finish(s, R_TOUCHBACK, 1, 110); return; }
    if (s->ty < 0 || s->ty > FIELD_W) { finish(s, R_OUT, 1, s->off == P_KICKOFF ? 75.f : s->tx); return; }
    for (j = 11; j < MEN; j++) { float e = dist(s->m[j].x, s->m[j].y, s->tx, s->ty); if (e < d) { d = e; c = j; } }
    if (s->off == P_PUNT && sim_open(s, c) < 7.5f && d < 4) { s->carrier = c; say(s, "FAIR CATCH"); finish(s, R_DOWNED, 1, s->tx); return; }
    if (d > 5) { finish(s, R_DOWNED, 1, s->tx); return; }
    s->carrier = c; s->ball = B_HELD; s->m[c].mode = M_CARRY; s->res.returned = 1; s->thrown = 1;
    if (s->you >= 11) s->you = c;
    for (i = 11; i < MEN; i++) if (i != c) s->m[i].mode = M_BLOCK;
}

/* ------------------------------------------------------------------ */
/*  A step                                                             */
/* ------------------------------------------------------------------ */
static void defend(Sim *s, int i)
{
    Man *m = &s->m[i];
    int c = s->carrier, side = team(i), known = s->t > s->react[i];
    float sp = m->speed;
    if (i == s->you) sp *= 1.03f;
    if (c >= 0 && team(c) != side && (s->thrown || s->res.scramble || (is_run(s->off) && known) || s->res.returned || (s->off == P_SNEAK))) { m->mode = M_CHASE; hunt(s, i, c, sp); return; }
    if (s->ball == B_AIR && s->thrown) {                                   /* it's in the air: go get it */
        float d = dist(m->x, m->y, s->tx, s->ty);
        if (s->ft > .22f - (float)(s->r[1].cover - 75) * .004f && d < 18) { go(m, s->tx, s->ty, sp); return; }
    }
    if (m->mode == M_RUSH) { if (s->off == P_DRAW && !known && !s->seen) { go(m, s->los - 6, m->y + (MID - m->y) * .25f, sp * .8f); return; } if (c >= 0) hunt(s, i, c, sp); return; }
    if (m->mode == M_COVER && m->foe >= 0) {
        Man *w = &s->m[m->foe];
        float cushion = w->x > m->x - 1 ? 0 : lim((m->x - w->x) * .25f, 0, 2);
        if (m->foe == RB && w->x < s->los + 1) { go(m, lim(m->x, s->los + 3.5f, 119), w->y, sp * .8f); return; }      /* he waits for the back to come out */
        go(m, w->x + w->vx * .12f + cushion + .7f, w->y + w->vy * .06f + (MID - w->y > 0 ? .5f : -.5f), sp * .985f);
        return;
    }
    if (s->off == P_PAPOST && s->t < .4f + .75f * s->fooled && i >= LB1) { go(m, s->los + 1.5f, m->y, sp * (i <= LB3 ? .7f : 0)); return; }      /* bites on the fake */
    {                                                                     /* his zone, leaning to whoever is in it */
        int j, who = -1;
        float r = i <= LB3 ? 8.5f : 11.f, d0 = 99, x = m->zx, y = m->zy;
        for (j = RB; j <= WRC; j++) { float d = dist(s->m[j].x, s->m[j].y, m->zx, m->zy); if (s->m[j].mode == M_ROUTE && d < r && d < d0) { d0 = d; who = j; } }
        if (who >= 0) { float w = .72f; x = m->zx * (1 - w) + (s->m[who].x + s->m[who].vx * .2f + 1.2f) * w; y = m->zy * (1 - w) + (s->m[who].y + s->m[who].vy * .2f) * w; }
        if (m->zx - s->los > 14) for (j = RB; j <= WRC; j++) if (s->m[j].mode == M_ROUTE && s->m[j].x > x - 4 && fabsf(s->m[j].y - m->zy) < 13) x = s->m[j].x + 3.8f;   /* never let him behind you */
        go(m, lim(x, 0, 119), y, sp * (who >= 0 ? .97f : .85f));
    }
}

static void steer(Sim *s, const SimInput *in)
{
    Man *m = &s->m[s->you];
    float k = in->dx && in->dy ? .7071f : 1;
    if (in->dx || in->dy) go(m, m->x + (float)in->dx * k * 9, m->y + (float)in->dy * k * 9, m->speed * (s->you == s->carrier ? 1.02f : 1.05f));
    else { m->vx *= .8f; m->vy *= .8f; }
}

void sim_step(Sim *s, const SimInput *in)
{
    static const SimInput NOBODY;
    int i, j, c;
    if (!in) in = &NOBODY;
    s->t += DT;
    if (s->over) {                                                        /* the bodies come to rest */
        for (i = 0; i < MEN; i++) { Man *m = &s->m[i]; m->vx *= .82f; m->vy *= .82f; m->x += m->vx * DT; m->y += m->vy * DT; }
        return;
    }
    if (s->off == P_KNEEL) { s->m[QB].down = 9; if (s->t > .9f) { s->res.tackler = -1; finish(s, s->los - 1 < 10 ? R_SAFETY : R_TACKLE, 0, s->los - 1); } return; }
    if (s->off == P_SPIKE) { if (s->t > .6f) { s->res.passed = 1; finish(s, R_INCOMPLETE, 0, s->los); } return; }
    if (s->off == P_FIELDGOAL) {
        float yards = 120 - s->los + 7;
        if (s->ball == B_HELD && s->t > .55f) {
            float pw = s->power, am = s->aim, reach = 51 + (float)(s->r[0].kick - 75) * .5f - (float)s->wet * 2;
            s->ball = B_KICK; s->ft = 0; s->fd = lim(yards / 24, 1.1f, 2.6f); s->fx = s->los - 7; s->fy = MID; s->tx = 120.5f; s->ty = MID; s->carrier = -1; s->res.air = yards;
            if (pw < 0) { s->res.kind = rnd(s) < sim_fg_chance(yards, s->r[0].kick, s->wet) ? R_FG_GOOD : R_FG_MISS; if (s->res.kind == R_FG_MISS) s->ty = MID + (rnd(s) < .5f ? -5.f : 5.f); }
            else { float off = am * (3 + yards * .09f) + s->wind * .3f + bell(s) * yards * .017f; s->ty = MID + off; s->res.kind = fabsf(off) < 3.08f && reach * (.32f + .8f * pw) + 6 >= yards ? R_FG_GOOD : R_FG_MISS; if (fabsf(off) < 3.08f && s->res.kind == R_FG_MISS) { s->tx = s->fx + reach * (.32f + .8f * pw) + 4; } }
            if (rnd(s) < .018f) s->res.kind = R_FG_BLOCK;
        }
        if (s->ball == B_KICK) {
            float f; s->ft += DT; f = lim(s->ft / s->fd, 0, 1); s->bx = s->fx + (s->tx - s->fx) * f; s->by = s->fy + (s->ty - s->fy) * f; s->bz = 4 * f * (1 - f) * 11 + f * 5;
            if (s->res.kind == R_FG_BLOCK && s->ft > .3f) { int k = s->res.kind; say(s, "BLOCKED!"); finish(s, k, 1, s->los - 7); }
            else if (s->ft >= s->fd) { int k = s->res.kind; finish(s, k, 1, s->los - 7); }
        }
        for (i = LT; i <= RT; i++) block(s, i);
        for (i = DE1; i <= LB3; i++) go(&s->m[i], s->los - 5, MID + (s->m[i].y - MID) * .6f, 5);
    } else if (s->off >= P_PUNT) {
        if (s->ball == B_HELD && s->carrier == QB && s->t > (s->off == P_PUNT ? 1.f : .7f)) kick(s, in);
        else if (s->ball == B_HELD && s->carrier == QB && s->off != P_PUNT) go(&s->m[QB], s->los, MID, 7);
        if (s->ball == B_KICK) {
            float f; s->ft += DT; f = lim(s->ft / s->fd, 0, 1); s->bx = s->fx + (s->tx - s->fx) * f; s->by = s->fy + (s->ty - s->fy) * f; s->bz = 4 * f * (1 - f) * (s->off == P_ONSIDE ? 2 : 16) + 1 - f;
            if (s->ft >= s->fd) kick_lands(s);
        }
        for (i = 0; i < 11 && !s->over; i++) {
            if (s->m[i].down > 0) { s->m[i].down -= DT; continue; }
            if (i == QB) { if (s->ball != B_HELD || s->carrier != QB) go(&s->m[i], s->los + 12, MID, 5); continue; }
            if (s->ball == B_HELD && s->carrier == QB) continue;
            if (s->carrier >= 0) hunt(s, i, s->carrier, s->m[i].speed);
            else { float keep = (s->m[i].y - s->ty) * .5f; go(&s->m[i], s->tx - 5, s->ty + keep, s->m[i].speed * (s->off == P_PUNT ? .97f : .95f)); }
        }
        for (i = 11; i < MEN && !s->over; i++) {
            if (s->m[i].down > 0) { s->m[i].down -= DT; continue; }
            if (i == s->carrier) { if (i == s->you && (in->dx || in->dy)) steer(s, in); else carry(s, i); continue; }
            if (s->carrier < 11 && i == S2 && s->off != P_ONSIDE && s->ball == B_KICK) { if (s->tx < 110) go(&s->m[i], s->tx, s->ty, s->m[i].speed); continue; }
            if (s->ball == B_KICK && s->off == P_ONSIDE) go(&s->m[i], s->tx, s->ty, 6);
            else if (s->ball == B_KICK && s->off == P_KICKOFF) go(&s->m[i], s->m[i].zx + 9, s->m[i].zy, 5);
            else if (s->ball == B_KICK || s->carrier >= 11) block(s, i);
        }
    } else {
        Man *q = &s->m[QB];
        if (is_run(s->off) && s->off != P_SNEAK && !s->handoff && s->carrier == QB) {
            float when = s->off == P_DRAW ? 1.05f : s->off == P_SWEEP ? .3f : .5f;
            if (s->off == P_DRAW) go(q, s->los - 4.5f, MID, 5); else go(q, s->los - 4, MID + 1, 5);
            if (s->off != P_DRAW || s->t > .75f) go(&s->m[RB], q->x - .3f, q->y + .2f, 6);
            if (s->t > when && (apart(q, &s->m[RB]) < (s->off == P_SWEEP ? 6.f : 1.6f) || s->t > when + .5f)) { s->handoff = 1; s->carrier = RB; s->m[RB].mode = M_CARRY; if (s->you == QB) s->you = RB; }
        }
        for (i = 0; i < 11; i++) {
            Man *m = &s->m[i];
            if (m->down > 0) { m->down -= DT; continue; }
            if (s->res.returned) { if (s->carrier == i) carry(s, i); else if (s->carrier >= 0) { if (i == s->you && (in->dx || in->dy)) steer(s, in); else hunt(s, i, s->carrier, m->speed); } continue; }
            if (i == s->carrier) {
                if (i == QB && is_pass(s->off) && !s->thrown && m->mode != M_CARRY) {
                    if (s->you == QB) {
                        if (in->throw_to >= 1 && in->throw_to <= TARGETS) { throw_at(s, in->throw_to); continue; }
                        if (in->throw_to == 6) { throw_at(s, -1); continue; }
                        if (in->dx || in->dy) steer(s, in); else if (s->t < 1.3f) go(m, s->los - 7, MID, m->speed * .75f); else { m->vx *= .8f; m->vy *= .8f; }
                        if (m->x > s->los + .3f) { m->mode = M_CARRY; s->res.scramble = 1; }
                    } else pocket(s, 0);
                } else if (i == QB && is_run(s->off) && s->off != P_SNEAK) ;
                else if (i == s->you && (in->dx || in->dy)) steer(s, in);
                else if (i == QB && s->off == P_SNEAK) go(m, m->x + 5, MID + .9f, 4.8f);
                else carry(s, i);
                continue;
            }
            if (m->mode == M_ROUTE && !s->res.caught) {
                float x, y;
                if (s->thrown && s->target == i && s->ft > .12f) { go(m, s->tx, s->ty, m->speed); continue; }
                if (s->off == P_PAPOST && i == RB && s->t < .55f) { go(m, q->x, q->y + .5f, 6); continue; }
                route_goal(s, i, &x, &y);
                if (dist(m->x, m->y, x, y) < 1.1f && m->leg < LEGS - 1) { m->leg++; route_goal(s, i, &x, &y); }
                go(m, x, y, m->speed * (i == RB ? .85f : .97f));
                continue;
            }
            if (i == QB) { m->vx *= .8f; m->vy *= .8f; continue; }
            if (i == RB && !s->handoff && is_run(s->off) && s->off != P_SNEAK) continue;
            if (s->off == P_SCREEN && i >= LG && i <= CN + 1 && !s->thrown && s->t > .7f) { go(m, s->los + 1, MID + 9 + (float)(i - LG) * 1.8f, 5.6f); continue; }
            m->mode = M_BLOCK; block(s, i);
        }
        for (i = 11; i < MEN; i++) {
            Man *m = &s->m[i];
            if (m->down > 0) { m->down -= DT; continue; }
            if (s->res.returned) { if (i == s->carrier) { if (i == s->you && (in->dx || in->dy)) steer(s, in); else carry(s, i); } else { m->hold = 0; m->mode = M_BLOCK; block(s, i); } continue; }
            if (i == s->you && (in->dx || in->dy) && m->hold <= 0) { steer(s, in); continue; }
            defend(s, i);
        }
        if (s->ball == B_AIR) {
            float f; s->ft += DT; f = lim(s->ft / s->fd, 0, 1); s->bx = s->fx + (s->tx - s->fx) * f; s->by = s->fy + (s->ty - s->fy) * f; s->bz = 1.8f + 4 * f * (1 - f) * s->fd * 2.4f;
            if (s->ft >= s->fd) come_down(s);
        }
    }
    if (s->over) return;
    for (i = 0; i < MEN; i++) {                                           /* everybody moves; a held man hardly */
        Man *m = &s->m[i];
        if (m->hold > 0) { m->hold -= DT; m->vx *= .22f; m->vy *= .22f; if (m->hold <= 0) m->hold = -.8f; }
        else if (m->hold < 0) { m->hold += DT; if (m->hold > 0) m->hold = 0; }
        if (m->down > 0) { m->vx *= .7f; m->vy *= .7f; }
        m->x += m->vx * DT; m->y += m->vy * DT;
        if (i != s->carrier) { m->y = lim(m->y, .4f, FIELD_W - .4f); m->x = lim(m->x, .2f, 119.8f); }
    }
    for (i = 0; i < MEN; i++) for (j = i + 1; j < MEN; j++) {              /* two can't stand in one place */
        Man *a = &s->m[i], *b = &s->m[j];
        float d = apart(a, b);
        if (d < .75f && d > .001f && i != s->carrier && j != s->carrier && a->down <= 0 && b->down <= 0) { float p = (.75f - d) * .5f / d; a->x += (a->x - b->x) * p; a->y += (a->y - b->y) * p; b->x -= (a->x - b->x) * p; b->y -= (a->y - b->y) * p; }
    }
    if ((c = s->carrier) >= 0) {
        Man *m = &s->m[c];
        s->bx = m->x + m->face * .35f; s->by = m->y; s->bz = 1;
        if (m->y < 0 || m->y > FIELD_W) { if (!team(c) && m->x < 10) finish(s, R_SAFETY, 0, m->x); else if (team(c) && m->x > 110) finish(s, R_TOUCHBACK, 1, 110); else finish(s, R_OUT, team(c), m->x); s->res.sack = c == QB && !s->thrown && is_pass(s->off) && m->x < s->los; return; }
        if (!team(c) && m->x >= 110) { finish(s, R_TD, 0, 110); return; }
        if (team(c) && m->x <= 10) { finish(s, R_TD, 1, 10); return; }
        if (!(s->off >= P_PUNT && c == QB)) for (i = team(c) ? 0 : 11; i < (team(c) ? 11 : 22) && !s->over; i++) {
            Man *f = &s->m[i];
            float reach = i == s->you && in->dive ? 2.2f : 1.05f;
            if (f->down > 0 || apart(f, m) > reach) continue;
            if (i == s->you && in->dive) f->down = 1.2f;                    /* he dives: gets him, or eats grass */
            if (f->hold > 0 && sim_rand(s, 7)) continue;
            f->down = 0; tackle(s, i);
        }
    }
    if (in->swap && s->you >= 11 && !s->over) {                            /* the defender nearest the ball */
        float d = 1e9f; int n = s->you;
        for (i = 11; i < MEN; i++) if (i != s->you && s->m[i].down <= 0 && s->m[i].hold <= 0) { float e = dist(s->m[i].x, s->m[i].y, s->ball == B_AIR ? s->tx : s->bx, s->ball == B_AIR ? s->ty : s->by); if (e < d) { d = e; n = i; } }
        s->you = n;
    }
    if (s->t > 14 && !s->over) finish(s, s->carrier >= 0 ? R_TACKLE : R_INCOMPLETE, s->carrier >= 0 ? team(s->carrier) : 0, s->carrier >= 0 ? s->m[s->carrier].x : s->los);
}
