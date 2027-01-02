/* ANetGridiron -- the caller's league.  See league.h. */
#include "league.h"
#include "files.h"
#include "scorehub.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#define getpid _getpid
#else
#include <dirent.h>
#include <unistd.h>
#endif
#define MAGIC "AGRID20"
#define DIR_ "data/coaches"
Config g_cfg = { "this BBS", 3 };
const struct Trophy g_trophy[TROPHIES] = {
    { "First win", "Win a season game" }, { "Shutout", "Win without giving up a point" }, { "Forty burger", "Score 40 in a game" }, { "Comeback", "Win after trailing at the half" }, { "Overtime", "Win in overtime" }, { "Snow day", "Win in the snow" },
    { "Perfect", "Win all eight regular games" }, { "Champion", "Win the A-Net Bowl" }, { "Iron coach", "Win the Bowl on Hard" }, { "Dynasty", "Win three Bowls" }, { "Two-minute", "Win a Daily Challenge" }, { "Week of clutch", "Play seven Daily Challenges in a row" } };

long today_utc(void) { time_t t = time(NULL); struct tm *m = gmtime(&t); return m ? (m->tm_year + 1900) * 10000L + (m->tm_mon + 1) * 100L + m->tm_mday : 0; }
static long day_number(long d)                              /* days since some day long ago */
{
    long y = d / 10000, m = d / 100 % 100, k = d % 100;
    if (m < 3) { y--; m += 12; }
    return 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + k;
}
void config_load(void)
{
    char l[200], *v;
    FILE *f = fopen("anetgridiron.cfg", "r");
    if (!f) return;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (l[0] == '#' || !(v = strchr(l, '='))) continue;
        *v++ = 0;
        if (!strcmp(l, "bbs_name")) snprintf(g_cfg.bbs, sizeof g_cfg.bbs, "%s", v);
        else if (!strcmp(l, "games_per_day")) { int n = atoi(v); g_cfg.games_per_day = n < 1 ? 1 : n > 50 ? 50 : n; }
    }
    fclose(f);
}

/* ------------------------------------------------------------------ */
/*  Keeping it                                                         */
/* ------------------------------------------------------------------ */
static void path_of(const char *name, char *out, size_t n)
{
    uint32_t h = 2166136261u, h2 = 5381;
    for (; *name; name++) { unsigned char c = (unsigned char)*name; if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32); h = (h ^ c) * 16777619u; h2 = h2 * 33 + c; }
    snprintf(out, n, DIR_ "/%08x%08x.dat", (unsigned)h, (unsigned)h2);
}
static uint32_t sum_of(const Coach *c) { const unsigned char *p = (const unsigned char *)c; uint32_t h = 2166136261u; size_t i; for (i = 0; i < sizeof *c; i++) h = (h ^ p[i]) * 16777619u; return h; }
static int read_file(const char *path, Coach *c)           /* -1: there but it can't be opened */
{
    uint32_t h = 0;
    int ok;
    FILE *f = open_kept_as(path, "rb", &ok);
    if (!f) return ok ? -1 : 0;
    ok = fread(c, sizeof *c, 1, f) == 1 && fread(&h, 4, 1, f) == 1; fclose(f);
    c->name[63] = 0;
    return ok && !memcmp(c->magic, MAGIC, 8) && c->size == (int)sizeof *c && h == sum_of(c) && c->team >= -1 && c->team < TEAMS;
}
static int write_file(const char *path, const Coach *c)     /* the old one stays until the new one is whole; and one from before that */
{
    char tmp[120], bak[120];
    uint32_t h = sum_of(c);
    FILE *f, *o;
    int ok;
    snprintf(tmp, sizeof tmp, "%s.%d.tmp", path, (int)getpid());
    if (!(f = fopen(tmp, "wb"))) return 0;
    ok = fwrite(c, sizeof *c, 1, f) == 1 && fwrite(&h, 4, 1, f) == 1 && fflush(f) == 0;
#ifndef _WIN32
    ok = ok && fsync(fileno(f)) == 0;
#endif
    ok = fclose(f) == 0 && ok;
    if (!ok) { remove(tmp); return 0; }
    if (c->revision % 16 == 0) {                            /* now and then a second copy */
        char b[4096]; size_t n;
        snprintf(bak, sizeof bak, "%s.bak", path);
        if ((f = fopen(path, "rb"))) { if ((o = fopen(bak, "wb"))) { while ((n = fread(b, 1, sizeof b, f)) > 0) if (fwrite(b, 1, n, o) != n) break; fclose(o); } fclose(f); }
    }
    if (!replace_file(tmp, path)) { remove(tmp); return 0; }
    return 1;
}
int coach_load(Coach *c, const char *name)
{
    char p[100], bak[120];
    path_of(name, p, sizeof p); snprintf(bak, sizeof bak, "%s.bak", p);
    { int r = read_file(p, c); if (r < 0) return -1; if (r) { drill_day(c); return 1; } }
    { FILE *f = fopen(p, "rb"); if (f) { char bad[120]; fclose(f); snprintf(bad, sizeof bad, "%s.bad", p); remove(bad); rename(p, bad); } }        /* there, but not readable: put aside, never written over */
    if (read_file(bak, c) == 1) { drill_day(c); return 1; }
    memset(c, 0, sizeof *c); memcpy(c->magic, MAGIC, 8); c->size = (int)sizeof *c; snprintf(c->name, sizeof c->name, "%s", name); c->team = -1; c->champion = -1;
    drill_day(c);
    return 0;
}
int coach_exists(const char *name) { char p[100]; int bad; FILE *f; path_of(name, p, sizeof p); f = open_kept_as(p, "rb", &bad); if (f) fclose(f); return f || bad; }
int coach_save(Coach *c)
{
    static Coach there;
    char p[100];
    void *l;
    int ok = 0, r;
    make_dir("data"); make_dir(DIR_); path_of(c->name, p, sizeof p);
    l = lock_file(DIR_ "/lock");
    if (!l) return 0;
    r = read_file(p, &there);
    if (!r || (r > 0 && there.revision == c->revision)) { c->revision++; ok = write_file(p, c); if (!ok) c->revision--; }
    unlock_file(l);
    return ok;
}
void coach_rename(const char *from, const char *to)
{
    static Coach c;
    char a[100], b[100];
    path_of(from, a, sizeof a); path_of(to, b, sizeof b);
    if (!strcmp(a, b) || read_file(a, &c) != 1) return;
    snprintf(c.name, sizeof c.name, "%s", to);
    if (write_file(b, &c)) remove(a);
}

/* ------------------------------------------------------------------ */
/*  The season                                                         */
/* ------------------------------------------------------------------ */
static int s_ring(uint32_t *r, int n) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; if (!*r) *r = 1; return (int)((*r >> 3) % (uint32_t)n); }
void season_new(Coach *c, int team, int level)
{
    int o[TEAMS], i, w;
    uint32_t r = (uint32_t)time(NULL) * 2654435761u ^ (uint32_t)getpid() * 40503u;
    if (!r) r = 1;
    c->team = team; c->level = level; c->season++; c->week = 0; c->points = c->shared = 0; c->champion = -1; c->playing = c->counts = 0; c->camp_due = 0; c->seed = r;
    memset(c->table, 0, sizeof c->table); memset(c->camp, 0, sizeof c->camp); memset(c->week_of, 0, sizeof c->week_of);
    for (i = 0; i < TEAMS; i++) o[i] = i;
    for (i = TEAMS - 1; i > 0; i--) { int j = s_ring(&r, i + 1), t = o[i]; o[i] = o[j]; o[j] = t; }
    for (w = 0; w < WEEKS; w++) for (i = 0; i < TEAMS / 2; i++) {        /* everybody turns around the first one: never the same rival twice */
        int a = i == 0 ? 0 : 1 + (i - 1 + w) % (TEAMS - 1), b = 1 + (TEAMS - 2 - i + w) % (TEAMS - 1);
        c->week_of[w][i].a = (signed char)o[a]; c->week_of[w][i].b = (signed char)o[b]; c->week_of[w][i].sa = c->week_of[w][i].sb = -1;
    }
}
static int games_in(int week) { return week < WEEKS ? TEAMS / 2 : week == SEMIS ? 2 : 1; }
static const Pairing *mine(const Coach *c)
{
    int i;
    if (c->week >= SEASON_OVER || c->team < 0) return NULL;
    for (i = 0; i < games_in(c->week); i++) if (c->week_of[c->week][i].a == c->team || c->week_of[c->week][i].b == c->team) return &c->week_of[c->week][i];
    return NULL;
}
int season_rival(const Coach *c) { const Pairing *p = mine(c); return !p ? -1 : p->a == c->team ? p->b : p->a; }
int season_can_play(const Coach *c) { return c->playing || (season_rival(c) >= 0 && !(c->day == today_utc() && c->games_today >= g_cfg.games_per_day)); }
static int pct(const Record *r) { int n = r->w + r->l + r->t; return n ? (r->w * 2 + r->t) * 1000 / n : 0; }
void season_order(const Coach *c, int *o)
{
    int i, j;
    for (i = 0; i < TEAMS; i++) o[i] = i;
    for (i = 1; i < TEAMS; i++) for (j = i; j > 0; j--) {
        const Record *a = &c->table[o[j]], *b = &c->table[o[j - 1]];
        int d = pct(a) - pct(b);
        if (!d) d = (a->pf - a->pa) - (b->pf - b->pa);
        if (!d) d = a->pf - b->pf;
        if (d > 0) { int t = o[j]; o[j] = o[j - 1]; o[j - 1] = t; } else break;
    }
}
int season_start(Coach *c)
{
    int them = season_rival(c);
    uint32_t r = c->seed + (uint32_t)c->week * 7919u;
    if (c->playing || !season_can_play(c)) return 0;
    if (c->day != today_utc()) { c->day = today_utc(); c->games_today = 0; c->day_score = 0; }
    game_new(&c->g, c->team, them, c->level, c->week >= SEMIS, r * 2654435761u ^ (uint32_t)time(NULL));
    memcpy(c->g.camp, c->camp, sizeof c->g.camp);
    c->counts = c->games_today == 0; c->fair = c->games_today < SHARED_GAMES; c->games_today++; c->playing = 1;
    return 1;
}
static void book(Record *t, int a, int b, int sa, int sb)
{
    Record *x = &t[a], *y = &t[b];
    x->pf += sa; x->pa += sb; y->pf += sb; y->pa += sa;
    if (sa > sb) { x->w++; y->l++; } else if (sa < sb) { x->l++; y->w++; } else { x->t++; y->t++; }
}
static void others(Coach *c)                                /* the rest of the week, played by the computer, play by play */
{
    int i;
    for (i = 0; i < games_in(c->week); i++) {
        Pairing *p = &c->week_of[c->week][i];
        Game g; Report r;
        if (p->sa >= 0) continue;
        game_new(&g, p->a, p->b, 1, c->week >= SEMIS, c->seed ^ (uint32_t)(c->week * 100 + i + 1) * 2654435761u); g.even = 1;
        while (g.state != G_OVER) game_auto(&g, &r);
        p->sa = (short)g.score[0]; p->sb = (short)g.score[1];
        if (c->week < WEEKS) book(c->table, p->a, p->b, p->sa, p->sb);
    }
}
static void next_week(Coach *c)
{
    others(c); c->week++;
    if (c->week == SEMIS) {
        int o[TEAMS], i;
        season_order(c, o);
        for (i = 0; i < 2; i++) { Pairing *p = &c->week_of[SEMIS][i]; p->a = (signed char)o[i]; p->b = (signed char)o[3 - i]; p->sa = p->sb = -1; }
    } else if (c->week == BOWL) {
        const Pairing *x = c->week_of[SEMIS]; Pairing *p = &c->week_of[BOWL][0];
        p->a = x[0].sa > x[0].sb ? x[0].a : x[0].b; p->b = x[1].sa > x[1].sb ? x[1].a : x[1].b; p->sa = p->sb = -1;
    } else if (c->week == SEASON_OVER) {
        const Pairing *p = &c->week_of[BOWL][0];
        c->champion = p->sa > p->sb ? p->a : p->b; c->seasons++;
    }
}
/* The same on every BBS, whatever the sysop's settings: a season is ten games at
 * most, and of a day's games the first three count for the other BBSes. */
int game_points(const Game *g)
{
    static const int TIMES[3] = { 2, 3, 4 };
    int us = g->score[0], them = g->score[1], d = us - them, p = us > them ? 100 : us == them ? 40 : 0;
    if (d > 0) p += d > 28 ? 28 : d;
    p += us > 40 ? 40 : us;
    return p * TIMES[g->level > 2 ? 1 : g->level] / 2;
}
int season_finish(Coach *c, int before)
{
    Game *g = &c->g;
    int us = g->score[0], them = g->score[1], p = game_points(g), i;
    Pairing *q = (Pairing *)mine(c);
    (void)before;
    if (!c->playing || g->state != G_OVER || !q) return 0;
    c->playing = 0;
    if (q->a == c->team) { q->sa = (short)us; q->sb = (short)them; } else { q->sa = (short)them; q->sb = (short)us; }
    if (c->week < WEEKS) book(c->table, c->team, season_rival(c), us, them); else if (us > them) p += (c->week == BOWL ? 300 : 150) * (c->level + 2) / 2;
    if (us > them) c->careerw++; else if (us < them) c->careerl++; else c->careert++;
    if (us > c->high_score) c->high_score = us;
    for (i = 0; i < OFF_PLAYS; i++) c->calls[i] += g->calls[0][i];
    for (i = 0; i < DEF_PLAYS; i++) c->defs[i] += g->def_calls[0][i];
    c->points += p;
    if (c->counts && c->day == today_utc()) { c->day_score = p; if (p) hub_queue(c->name, p, HUB_BESTDAY); }
    if (c->week == BOWL && us > them) c->titles++;
    if (c->points > c->best_season) c->best_season = c->points;
    if (c->fair) c->shared += p;
    if (c->shared > c->best_shared) { c->best_shared = c->shared; hub_queue(c->name, c->shared, HUB_CAREER); }
    c->camp_due = 1;
    next_week(c);
    while (c->week < SEASON_OVER && season_rival(c) < 0) next_week(c);        /* not in the playoffs: it's played without us */
    return p;
}

/* ------------------------------------------------------------------ */
/*  The Daily Challenge: one last drive, the same everywhere            */
/* ------------------------------------------------------------------ */
void drill_setup(Game *g, long day)
{
    uint32_t r = (uint32_t)day * 2654435761u ^ 0xA5E7u;
    int us, them, need, ball, clock, i;
    for (i = 0; i < 5; i++) s_ring(&r, 7);
    us = s_ring(&r, TEAMS); them = (us + 1 + s_ring(&r, TEAMS - 1)) % TEAMS;
    need = 4 + s_ring(&r, 3); ball = 18 + s_ring(&r, 18); clock = 85 + s_ring(&r, 36);
    game_drill(g, us, them, r, need, ball, clock);
    g->weather = s_ring(&r, 10) < 6 ? s_ring(&r, 2) : 2 + s_ring(&r, 2);
}
void drill_day(Coach *c) { if (c->drill_day != today_utc()) { c->drill_day = today_utc(); c->drill_on = 0; c->drill_score = 0; } }
void drill_start(Coach *c)
{
    drill_day(c);
    if (c->drill_on) return;
    c->drill_on = 1; drill_setup(&c->drill, c->drill_day);
    c->drill_streak = c->last_drill && day_number(c->drill_day) - day_number(c->last_drill) == 1 ? c->drill_streak + 1 : 1;
    c->last_drill = c->drill_day;
}
/* the yards toward the end zone; getting there; and the seconds left */
int drill_points(const Game *g)
{
    int won = g->score[0] > g->score[1], y = won ? 100 - g->drive_from : g->far_ball > g->drive_from ? g->far_ball - g->drive_from : 0;
    return y * 5 + (won ? 500 + g->clock * 5 + g->timeouts[0] * 25 : 0);
}
int drill_finish(Coach *c)
{
    int p = drill_points(&c->drill);
    if (c->drill_on != 1) return c->drill_score;
    c->drill_on = 2; c->drill_score = p;
    if (p > c->best_drill) c->best_drill = p;
    if (p > 0 && c->drill_day == today_utc()) hub_queue(c->name, p, HUB_TODAY);        /* finished after midnight: it's another day's board */
    return p;
}

int trophies_after(Coach *c, const Game *g, int season_game)
{
    int was = c->trophies, t = 0, win = g->score[0] > g->score[1], half0 = g->q[0][0] + g->q[0][1], half1 = g->q[1][0] + g->q[1][1];
    if (!season_game) { if (win) t |= 1 << TROPHY_DAILY; if (c->drill_streak >= 7) t |= 1 << TROPHY_WEEK; }
    else {
        if (win) t |= 1 << TROPHY_WIN;
        if (win && !g->score[1]) t |= 1 << TROPHY_SHUTOUT;
        if (g->score[0] >= 40) t |= 1 << TROPHY_FORTY;
        if (win && half0 < half1) t |= 1 << TROPHY_COMEBACK;
        if (win && g->quarter > 4) t |= 1 << TROPHY_OT;
        if (win && g->weather == W_SNOW) t |= 1 << TROPHY_SNOW;
        if (c->table[c->team].w == WEEKS) t |= 1 << TROPHY_PERFECT;
        if (c->week == SEASON_OVER && c->champion == c->team) { t |= 1 << TROPHY_BOWL; if (c->level == 2) t |= 1 << TROPHY_BOWL_HARD; }
        if (c->titles >= 3) t |= 1 << TROPHY_THREE;
    }
    c->trophies |= t;
    return c->trophies & ~was;
}

/* ------------------------------------------------------------------ */
/*  Everybody here                                                     */
/* ------------------------------------------------------------------ */
static void rank(LeagueRow *r, int *n, int max, const Coach *c, int board)
{
    long v = 0, t = today_utc();
    int i;
    switch (board) {
        case BOARD_SEASON: v = c->best_season; break;
        case BOARD_DAY: v = c->day == t ? c->day_score : 0; break;
        case BOARD_DRILL: v = c->drill_day == t && c->drill_on == 2 ? c->drill_score : 0; break;
        case BOARD_TITLES: v = c->titles; break;
        case BOARD_WINS: v = c->careerw; break;
    }
    if (v <= 0) return;
    for (i = *n < max ? (*n)++ : max; i > 0 && r[i - 1].score < v; i--) if (i < max) r[i] = r[i - 1];
    if (i < max) { snprintf(r[i].name, sizeof r[i].name, "%s", c->name); r[i].score = v; r[i].team = c->team; }
}
int league_board(int board, LeagueRow *r, int max)
{
    static Coach c;
    char p[400];
    int n = 0;
#ifdef _WIN32
    WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA(DIR_ "\\*.dat", &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do { snprintf(p, sizeof p, DIR_ "/%s", d.cFileName); if (read_file(p, &c)) rank(r, &n, max, &c, board); } while (FindNextFileA(h, &d));
    FindClose(h);
#else
    struct dirent *e; DIR *d = opendir(DIR_);
    if (!d) return 0;
    while ((e = readdir(d))) { size_t k = strlen(e->d_name); if (k > 4 && !strcmp(e->d_name + k - 4, ".dat")) { snprintf(p, sizeof p, DIR_ "/%.300s", e->d_name); if (read_file(p, &c)) rank(r, &n, max, &c, board); } }
    closedir(d);
#endif
    return n;
}
