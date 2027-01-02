/* The rules, the league and its files. */
#include "league.h"
#include "scorehub.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static long s_queued[3]; static int s_n[3];
void hub_queue(const char *who, long score, const char *b) { int i = !strcmp(b, HUB_CAREER) ? 0 : !strcmp(b, HUB_BESTDAY) ? 1 : 2; (void)who; assert(score > 0 && score < 20000); s_queued[i] = score; s_n[i]++; }
static void sane(const Game *g)
{
    int s, i, n;
    if (g->state == G_OVER) return;
    assert(g->ball >= 1 && g->ball <= 99 && g->clock >= 0 && g->quarter >= 1);
    if (g->state == G_SCRIMMAGE) assert(g->down >= 1 && g->down <= 4 && g->need >= 1 && g->need <= 100 - g->ball);
    for (s = 0; s < 2; s++) { for (i = n = 0; i < 5; i++) n += g->q[s][i]; assert(n == g->score[s] - (g->drill ? (s ? g->score[1] - n : 17) : 0) || g->drill); }
}
static int s_last_foul, s_third_td;
static int play(Game *g)
{
    Report r; int n = 0;
    while (g->state != G_OVER) {
        Game was = *g;
        int o = was.poss;
        game_auto(g, &r); sane(g); assert(++n < 500);
        if (!strncmp(r.flag, "Pass interference", 17) && (was.quarter == 2 || was.quarter == 4) && g->clock <= 1) { assert(g->quarter == was.quarter && g->state == G_SCRIMMAGE && g->poss == o && g->down == 1 && g->clock == 1); s_last_foul++; }      /* a half can't end on it */
        if (was.state == G_SCRIMMAGE && was.down == 3 && !strncmp(r.text, "TOUCHDOWN!", 10)) { assert(g->st[o].third == was.st[o].third + 1 && g->st[o].thirdmade == was.st[o].thirdmade + 1); s_third_td++; }
        assert(g->st[0].thirdmade <= g->st[0].third && g->st[1].thirdmade <= g->st[1].third);
    }
    return n;
}
int main(void)
{
    static Coach c, d;
    int i, k, drills = 0, wins = 0;
    Game g, h; Report r;
    for (i = 0; i < 240; i++) { game_new(&g, i % 12, (i + 1 + i / 12 % 11) % 12, i % 3, i % 4 == 0, 1000u + (unsigned)i * 77u); play(&g); if (i % 4 == 0) assert(g.score[0] != g.score[1]); }
    for (i = 0; i < 4000 && !s_last_foul; i++) { game_new(&g, i % 12, (i + 5) % 12 == i % 12 ? 0 : (i + 5) % 12, i % 3, 0, 900000u + (unsigned)i * 131u); play(&g); }
    printf("fouls with no time left: %d; touchdowns on third down: %d\n", s_last_foul, s_third_td); assert(s_last_foul && s_third_td);
    /* cut off in the middle of a play: it ends one way, however often it's looked at */
    game_new(&g, 0, 3, 1, 0, 5); for (i = 0; i < 9; i++) game_auto(&g, &r);
    { Sim s; if (game_snap(&g, &s, P_CURLS, D_MAN, 1, &r)) { h = g; game_finish_snapped(&g, &r); game_finish_snapped(&h, &r); assert(!memcmp(&g, &h, sizeof g)); } }
    /* a league of three seasons, saved and read back all the way */
    assert(!coach_load(&c, "Tester")); assert(c.team == -1); g_cfg.games_per_day = 1000;
    for (k = 0; k < 3; k++) {
        int games = 0, o[TEAMS], w = 0, l = 0;
        season_new(&c, (k * 5) % 12, k); assert(coach_save(&c));
        for (i = 0; i < WEEKS; i++) { int seen[TEAMS] = { 0 }, j; for (j = 0; j < TEAMS / 2; j++) { seen[(int)c.week_of[i][j].a]++; seen[(int)c.week_of[i][j].b]++; } for (j = 0; j < TEAMS; j++) assert(seen[j] == 1); }
        while (c.week < SEASON_OVER) {
            assert(season_start(&c)); assert(coach_save(&c)); play(&c.g); season_finish(&c, 0); trophies_after(&c, &c.g, 1); c.camp[games % CAMPS] += 2; assert(coach_save(&c)); games++;
            assert(coach_load(&d, "tester")); assert(!memcmp(&c, &d, sizeof c));
        }
        assert(games >= WEEKS && games <= WEEKS + 2); season_order(&c, o);
        for (i = 0; i < TEAMS; i++) { assert(c.table[i].w + c.table[i].l + c.table[i].t == WEEKS); w += c.table[i].w; l += c.table[i].l; }
        assert(w == l && c.champion >= 0); assert(c.shared <= c.points); if (k) assert(c.shared == 0 && c.points > 0);        /* all in one day here: the first three games only */
 printf("season %d: %d points, champion %s, trophies %x\n", k + 1, c.points, g_team[c.champion].name, c.trophies);
    }
    /* a day's fourth game is for this BBS alone, however many the sysop allows */
    { static Coach a; long best; coach_load(&a, "Busy"); s_n[0] = 0; best = 0;
      season_new(&a, 2, 2); for (i = 0; i < 6 && a.week < WEEKS; i++) { int p; assert(season_start(&a)); assert(a.fair == (i < SHARED_GAMES)); play(&a.g); p = season_finish(&a, 0); if (i < SHARED_GAMES) best += p; assert(a.shared == best); }
      assert(a.best_shared == best && a.points >= best && (!s_n[0] || s_queued[0] == best)); }
    d.revision--; assert(!coach_save(&d));                 /* a second session with old news may not write */
    for (i = 0; i < 60; i++) { drill_setup(&g, 20270100L + i % 28 + i / 28 * 100 + 1); drill_setup(&h, 20270100L + i % 28 + i / 28 * 100 + 1); assert(!memcmp(&g, &h, sizeof g)); while (g.state != G_OVER) { if (g.state == G_SCRIMMAGE) { int o = game_advice(&g); assert(o != P_PUNT && o != P_FIELDGOAL && o != P_KNEEL); } game_auto(&g, &r); } drills++; wins += g.score[0] > g.score[1]; assert(drill_points(&g) >= 0 && drill_points(&g) < 2000); }
    printf("drills won by the computer: %d of %d\n", wins, drills);
    { LeagueRow rows[10]; coach_load(&d, "Other"); d.team = 1; d.best_season = 9999; coach_save(&d); assert(league_board(BOARD_SEASON, rows, 10) == 2 && !strcmp(rows[0].name, "Other")); }
    coach_rename("Tester", "New Name"); assert(coach_exists("New Name") && !coach_exists("Tester"));
    puts("all good"); return 0;
}
