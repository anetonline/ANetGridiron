/* ANetGridiron -- the coach's office.  See office.h. */
#include "office.h"
#include "chat.h"
#include "hot.h"
#include "match.h"
#include "prefs.h"
#include "scorehub.h"
#include "snd.h"
#include "stage.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
Coach g_coach;
char g_name[64];
static int s_lost;
static const char *const LEVEL[3] = { "Easy", "Normal", "Hard" };
int office_lost(void) { return s_lost; }
int office_save(void)
{
    if (s_lost) return 0;
    if (coach_save(&g_coach)) return 1;
    s_lost = 1;
    ui_page(" NOT SAVED ");
    scr_center(10, "Your league couldn't be saved. Are you playing on another node, too?", ATTR(YELLOW, BLACK)); scr_center(12, "Nothing is lost up to the last play that was. Please come back in.", ATTR(GRAY, BLACK));
    ui_footer("~Enter"); scr_flush(); ui_key(15000);
    return 0;
}
static void message(const char *title, const char *a, const char *b)
{
    ui_page(title); scr_center(10, a, ATTR(WHITE, BLACK)); if (b) scr_center(12, b, ATTR(GRAY, BLACK)); ui_footer("~Enter"); scr_flush(); ui_key(IDLE_MS);
}
static int s_over;
static void hover(void) { int k = hot_at(g_mouse_x, g_mouse_y); if (k >= 500 && k < 560) s_over = k - 500; }
static int over(void) { return s_over >= 0; }
/* one key at a list: the new place, or -1 with the key in *k */
static int browse(int *k, int sel, int n)
{
    g_ui_hover = hover; g_ui_tick = over; s_over = -1; scr_flush();
    for (;;) {
        *k = ui_key(IDLE_MS);
        if (*k == KEY_TICK) { int o = s_over; s_over = -1; if (o >= 0 && o < n && o != sel) return o; continue; }
        if (*k == KEY_UP || *k == KEY_LEFT) { snd_sfx(SFX_TICK); return (sel + n - 1) % n; }
        if (*k == KEY_DOWN || *k == KEY_RIGHT) { snd_sfx(SFX_TICK); return (sel + 1) % n; }
        if (*k >= 500 && *k < 500 + n) { sel = *k - 500; *k = KEY_ENTER; snd_sfx(SFX_SELECT); return -1 - sel - 1; }
        if (*k == ' ') *k = KEY_ENTER;
        if (*k == KEY_ENTER) { snd_sfx(SFX_SELECT); return -1 - sel - 1; }
        return -1;
    }
}
#define CHOSEN(r) ((r) < -1)
#define WHICH(r)  (-(r) - 2)

/* ------------------------------------------------------------------ */
/*  Choosing a team and a level                                        */
/* ------------------------------------------------------------------ */
static void bar(int x, int y, const char *t, int v)
{
    int i, n = (v - 60) * 2 / 3;                            /* 60-90 */
    scr_printf(x, y, ATTR(GRAY, BLACK), "%-9s", t);
    for (i = 0; i < 20; i++) scr_putc(x + 10 + i, y, i < n ? 254 : 250, ATTR(i < n ? v >= 80 ? LGREEN : v >= 76 ? YELLOW : BROWN : DGRAY, BLACK));
}
static Color rgb(uint32_t c) { return st_shade(TC_RGB(c >> 16 & 255, c >> 8 & 255, c & 255)); }
static int pick_team(const char *title, int sel, int not_this)     /* -1: never mind */
{
    int i, k, r;
    ui_page(title);
    for (;;) {
        const Team *t = &g_team[sel];
        char b[60];
        hot_clear();
        for (i = 0; i < TEAMS; i++) {
            snprintf(b, sizeof b, "  %-13s%-13s ", g_team[i].city, g_team[i].name);
            ui_word(6, 5 + i, b, 29, 0, i == sel); scr_putc2(4, 5 + i, 219, rgb(g_team[i].home), BLACK); scr_putc2(5, 5 + i, 219, rgb(g_team[i].trim), BLACK);
            hot_area(4, 5 + i, 31, 1, 500 + i);
        }
        scr_fill(40, 4, 40, 17, ' ', ATTR(GRAY, BLACK)); scr_printf(41, 5, ATTR(YELLOW, BLACK), "%s %s", t->city, t->name);
        bar(41, 7, "Running", t->r.run); bar(41, 8, "Passing", t->r.pass); bar(41, 9, "Line", t->r.line); bar(41, 10, "Front", t->r.def); bar(41, 11, "Coverage", t->r.cover); bar(41, 12, "Kicking", t->r.kick);
        scr_printf(41, 14, ATTR(GRAY, BLACK), "Quarterback  %s", team_player(sel, QB)); scr_printf(41, 15, ATTR(GRAY, BLACK), "Running back %s", team_player(sel, RB)); scr_printf(41, 16, ATTR(GRAY, BLACK), "Receivers    %s, %s", team_player(sel, WRA), team_player(sel, WRB)); scr_printf(41, 17, ATTR(GRAY, BLACK), "Linebacker   %s", team_player(sel, LB2));
        if (sel == not_this) scr_put(41, 19, "They can't play themselves.", ATTR(LRED, BLACK));
        ui_footer("~Up/~Down   ~Enter choose   ~Q back");
        r = browse(&k, sel, TEAMS);
        if (r >= 0) sel = r;
        else if (CHOSEN(r)) { sel = WHICH(r); if (sel != not_this) return sel; }
        else if (k == KEY_NONE || k == 'Q' || k == KEY_ESC) return -1;
    }
}
int office_pick_team(const char *title, int sel) { return pick_team(title, sel, -1); }
static int pick_level(int sel)
{
    static const char *const T[3] = { " Easy     The other side gives you room. Regular points.            ", " Normal   An even game. Half again as many points.                  ", " Hard     They're good, and they learn. Twice the points.            " };
    int i, k, r;
    ui_page(" HOW HARD? ");
    for (;;) {
        for (i = 0; i < 3; i++) { ui_word(7, 9 + i * 2, T[i], (int)strlen(T[i]), 2, i == sel); hot_area(7, 9 + i * 2, 68, 1, 500 + i); }
        ui_footer("~Up/~Down   ~Enter choose   ~Q back");
        r = browse(&k, sel, 3);
        if (r >= 0) sel = r;
        else if (CHOSEN(r)) return WHICH(r);
        else if (k == 'E' || k == 'N' || k == 'H') return k == 'E' ? 0 : k == 'N' ? 1 : 2;
        else if (k == KEY_NONE || k == 'Q' || k == KEY_ESC) return -1;
    }
}

/* ------------------------------------------------------------------ */
/*  The season                                                         */
/* ------------------------------------------------------------------ */
static char s_news[100];
static const char *week_name(int w, char *b) { if (w == SEMIS) return "Semifinal"; if (w == BOWL) return "The A-Net Bowl"; sprintf(b, "Week %d", w + 1); return b; }
static void trophy_news(int t)
{
    int i;
    for (i = 0; i < TROPHIES; i++) if (t >> i & 1) { char b[100]; snprintf(b, sizeof b, "New for the trophy case: %s!", g_trophy[i].name); snd_sfx(SFX_FANFARE); message(" TROPHY ", b, g_trophy[i].how); }
}
static void champions(void)
{
    char b[100];
    snd_music(MUS_BOWL); ui_forget(); st_picture(PIC_TROPHY);
    snprintf(b, sizeof b, "The %s %s are A-Net Bowl champions!", g_team[g_coach.team].city, g_team[g_coach.team].name); scr_center(19, b, ATTR(YELLOW, BLACK));
    snprintf(b, sizeof b, "Coach %.40s: season %d, %d points, %d Bowl%s won.", g_name, g_coach.season, g_coach.points, g_coach.titles, g_coach.titles == 1 ? "" : "s"); scr_center(21, b, ATTR(WHITE, BLACK));
    ui_footer("~Enter"); st_show(); scr_flush(); snd_sfx(SFX_FANFARE); ui_key(IDLE_MS); snd_music(MUS_MENU);
}
static void after_game(void)                                /* the book-keeping: kept before it's shown */
{
    Coach *c = &g_coach;
    int week = c->week, us = c->g.score[0], them = c->g.score[1], rival = c->g.team[1], p, t, counts = c->counts;
    p = season_finish(c, 0); t = trophies_after(c, &c->g, 1);
    if (!office_save()) return;
    snprintf(s_news, sizeof s_news, "%s %d, %s %d. %d points%s.", g_team[c->team].name, us, g_team[rival].name, them, p, counts ? ", and on today's board" : "");
    hub_spawn_sync(); match_stats(&c->g);
    if (week == BOWL && c->champion == c->team) champions();
    trophy_news(t);
}
static void practice(void)
{
    static const char *const T[CAMPS] = { "Running", "Passing", "Line", "Front seven", "Coverage", "Kicking" }, *const WHY[CAMPS] = { "Backs hit the hole faster and break more tackles.", "Truer throws, surer hands.", "Your quarterback gets more time, your runners more room.", "Tougher against the run, faster to the quarterback.", "Closer to their receivers. More interceptions.", "Longer, straighter kicks." };
    int sel = 0, i, k, r;
    for (;;) {
        ui_page(" PRACTICE ");
        scr_center(4, "One good week of work. What do we work on?", ATTR(WHITE, BLACK));
        for (i = 0; i < CAMPS; i++) { char b[70]; int j; snprintf(b, sizeof b, " %-14s", T[i]); ui_word(12, 7 + i * 2, b, 15, 0, i == sel); for (j = 0; j < 5; j++) scr_putc(28 + j, 7 + i * 2, j * 2 < g_coach.camp[i] ? 254 : 250, ATTR(LGREEN, BLACK)); hot_area(12, 7 + i * 2, 27, 1, 500 + i); }
        scr_center(20, WHY[sel], ATTR(LCYAN, BLACK)); ui_footer("~Up/~Down   ~Enter choose   ~Q later");
        r = browse(&k, sel, CAMPS);
        if (r >= 0) sel = r;
        else if (CHOSEN(r)) { sel = WHICH(r); if (g_coach.camp[sel] >= 10) { snd_sfx(SFX_BAD); continue; } g_coach.camp[sel] += 2; g_coach.camp_due = 0; if (office_save()) { snprintf(s_news, sizeof s_news, "A good week of practice: %s.", T[sel]); snd_sfx(SFX_WHISTLE); } return; }
        else if (k == KEY_NONE || k == 'Q' || k == KEY_ESC) return;
    }
}
static void schedule(void)
{
    const Coach *c = &g_coach;
    int w, i, y = 5;
    char b[40];
    ui_page(" SCHEDULE ");
    scr_printf(8, 3, ATTR(YELLOW, BLACK), "%s %s, season %d, %s", g_team[c->team].city, g_team[c->team].name, c->season, LEVEL[c->level]);
    for (w = 0; w < WEEKS + 2; w++) {
        int n = w < WEEKS ? TEAMS / 2 : w == SEMIS ? 2 : 1, found = 0;
        if (w > c->week || (w == c->week && w >= SEMIS && c->week_of[w][0].a == c->week_of[w][0].b)) if (w >= SEMIS) break;
        if (w == SEMIS) y++;
        for (i = 0; i < n; i++) {
            const Pairing *p = &c->week_of[w][i];
            int us = p->a == c->team, mine = us || p->b == c->team, a = us ? p->a : p->b, z = us ? p->b : p->a, sa = us ? p->sa : p->sb, sz = us ? p->sb : p->sa;
            if (!mine && w < WEEKS) continue;
            if (!mine) { a = p->a; z = p->b; sa = p->sa; sz = p->sb; }
            scr_printf(8, y, ATTR(w == c->week ? WHITE : GRAY, BLACK), "%-15s", found ? "" : week_name(w, b)); found = 1;
            if (mine) scr_printf(24, y, ATTR(w == c->week ? WHITE : GRAY, BLACK), "%s %s", g_team[z].city, g_team[z].name); else scr_printf(24, y, ATTR(GRAY, BLACK), "%s - %s", g_team[a].name, g_team[z].name);
            if (p->sa >= 0) scr_printf(54, y, ATTR(!mine ? GRAY : sa > sz ? LGREEN : sa < sz ? LRED : YELLOW, BLACK), "%s  %d - %d", !mine ? " " : sa > sz ? "W" : sa < sz ? "L" : "T", sa, sz);
            else if (w == c->week) scr_put(54, y, c->playing ? "under way" : "next", ATTR(WHITE, BLACK));
            y++;
        }
    }
    if (c->champion >= 0) scr_printf(8, y + 1, ATTR(YELLOW, BLACK), "Champions: %s %s", g_team[c->champion].city, g_team[c->champion].name);
    ui_footer("~Enter back"); scr_flush(); ui_key(IDLE_MS);
}
static int new_season(void)
{
    int l, t = pick_team(" CHOOSE YOUR TEAM ", g_coach.team < 0 ? 0 : g_coach.team, -1);
    if (t < 0 || (l = pick_level(g_coach.season ? g_coach.level : 1)) < 0) return 0;
    season_new(&g_coach, t, l);
    snprintf(s_news, sizeof s_news, "Eight games, then the best four play for the A-Net Bowl. Good luck, coach!");
    return office_save();
}
static void play_season(void)
{
    Coach *c = &g_coach;
    if (!c->playing) { if (c->camp_due && c->week < SEASON_OVER) practice(); if (s_lost || !term_online() || !season_start(c) || !office_save()) return; }
    if (match_play(&c->g, c->week == BOWL ? MUS_BOWL : MUS_GAME, office_save)) after_game();
    else if (term_online() && !s_lost) snprintf(s_news, sizeof s_news, "Your game is saved. It goes on right where you left it.");
    snd_music(MUS_MENU);
}
void office_season(void)
{
    Coach *c = &g_coach;
    int sel = 0, k = 0, r, i;
    s_news[0] = 0;
    if (c->team < 0 && !new_season()) return;
    if (c->playing && c->g.state == G_OVER) after_game();   /* the line dropped right at the end */
    while (term_online() && !s_lost) {
        enum { I_PLAY, I_PRACTICE, I_SCHEDULE, I_NEW, I_BACK, ITEMS };
        static const char *const T[ITEMS] = { " Play the game ", " Practice ", " Schedule ", " New season ", " Back " }, HOT[] = "PRSNB";
        static const unsigned U[ITEMS] = { 2, 4, 2, 2, 2 };
        int o[TEAMS], rival = season_rival(c), x, can = season_can_play(c), on[ITEMS] = { 0 };
        char b[110], w[20];
        ui_page(" THE SEASON ");
        snprintf(b, sizeof b, "%s %s   season %d   %s", g_team[c->team].city, g_team[c->team].name, c->season, LEVEL[c->level]); scr_center(2, b, ATTR(YELLOW, BLACK));
        season_order(c, o);
        scr_put(5, 4, "Standings       W  L  T   for  against", ATTR(LCYAN, BLACK));
        for (i = 0; i < TEAMS; i++) { const Record *t = &c->table[o[i]]; scr_printf(5, 5 + i, ATTR(o[i] == c->team ? YELLOW : i < 4 ? WHITE : GRAY, BLACK), "%2d %-12s %2d %2d %2d  %4d  %4d", i + 1, g_team[o[i]].name, t->w, t->l, t->t, t->pf, t->pa); }
        scr_put(5, 17, "The first four go to the playoffs.", ATTR(DGRAY, BLACK));
        if (c->week < SEASON_OVER) {
            scr_put(47, 4, week_name(c->week, w), ATTR(LCYAN, BLACK));
            for (i = 0; i < (c->week < WEEKS ? 6 : c->week == SEMIS ? 2 : 1); i++) { const Pairing *p = &c->week_of[c->week][i]; scr_printf(47, 5 + i, ATTR(p->a == c->team || p->b == c->team ? YELLOW : GRAY, BLACK), "%-12s - %s", g_team[(int)p->a].name, g_team[(int)p->b].name); }
        } else { scr_put(47, 4, "The season is over", ATTR(LCYAN, BLACK)); scr_printf(47, 5, ATTR(YELLOW, BLACK), "%s won the Bowl", g_team[c->champion].name); }
        if (c->week > 0) {
            int lw = c->week - 1, y = 13;
            scr_put(47, 12, week_name(lw, w), ATTR(LCYAN, BLACK));
            if (lw < WEEKS) for (i = 0; i < 6; i += 1) { const Pairing *p = &c->week_of[lw][i]; scr_printf(47 + i % 2 * 16, y + i / 2, ATTR(p->a == c->team || p->b == c->team ? YELLOW : GRAY, BLACK), "%s %d-%d %s", g_team[(int)p->a].code, p->sa, p->sb, g_team[(int)p->b].code); }
            else for (i = 0; i < (lw == SEMIS ? 2 : 1); i++) { const Pairing *p = &c->week_of[lw][i]; scr_printf(47, y + i, ATTR(GRAY, BLACK), "%s %d-%d %s", g_team[(int)p->a].name, p->sa, p->sb, g_team[(int)p->b].name); }
        }
        scr_printf(47, 17, ATTR(WHITE, BLACK), "Season points %d", c->points);
        if (s_news[0]) scr_center(19, s_news, ATTR(LGREEN, BLACK));
        if (rival < 0) snprintf(b, sizeof b, "Start a new season whenever you like: the same team, or another.");
        else if (c->playing) { snprintf(b, sizeof b, "Under way: %s %d, %s %d.", g_team[c->g.team[0]].name, c->g.score[0], g_team[c->g.team[1]].name, c->g.score[1]); }
        else if (!can) snprintf(b, sizeof b, "That's all the games for today (%d a day here). The next one is tomorrow.", g_cfg.games_per_day);
        else snprintf(b, sizeof b, "Next: the %s %s.", g_team[rival].city, g_team[rival].name);
        scr_center(20, b, ATTR(GRAY, BLACK));
        on[I_PLAY] = can && rival >= 0; on[I_PRACTICE] = c->camp_due && c->week < SEASON_OVER && !c->playing; on[I_SCHEDULE] = on[I_NEW] = on[I_BACK] = 1;
        if (!on[sel]) sel = on[I_PLAY] ? I_PLAY : on[I_PRACTICE] ? I_PRACTICE : c->week >= SEASON_OVER ? I_NEW : I_SCHEDULE;
    again:
        for (i = 0, x = 9; i < ITEMS; i++) { int n = (int)strlen(T[i]); if (on[i]) { ui_word(x, 22, T[i], n, U[i], i == sel); hot_area(x, 22, n, 1, 500 + i); } else scr_put(x, 22, T[i], ATTR(DGRAY, BLACK)); x += n + 2; }
        ui_footer("~Left/~Right   ~Enter choose   ~Q back");
        r = browse(&k, sel, ITEMS);
        if (r >= 0) { int d = (k == KEY_LEFT || k == KEY_UP) ? ITEMS - 1 : 1; while (!on[r]) r = (r + d) % ITEMS; sel = r; goto again; }
        if (CHOSEN(r)) sel = WHICH(r);
        else {
            const char *h = k > 32 && k < 127 ? strchr(HOT, k) : NULL;
            if (k == KEY_NONE || k == 'Q' || k == KEY_ESC) return;
            if (!h || !on[h - HOT]) goto again;
            sel = (int)(h - HOT); snd_sfx(SFX_SELECT);
        }
        s_news[0] = 0;
        if (sel == I_PLAY) play_season();
        else if (sel == I_PRACTICE) practice();
        else if (sel == I_SCHEDULE) schedule();
        else if (sel == I_BACK) return;
        else {
            if (c->week < SEASON_OVER) { ui_page(" NEW SEASON "); scr_center(10, "This season isn't over. Leave it and start another?", ATTR(WHITE, BLACK)); ui_footer("~Yes   ~No"); scr_flush(); if (ui_key(IDLE_MS) != 'Y') continue; }
            new_season(); sel = 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  The Daily Challenge, and a game for fun                            */
/* ------------------------------------------------------------------ */
static void next_challenge(char *b, size_t n) { time_t t = time(NULL); int left = 86400 - (int)(t % 86400); snprintf(b, n, "A new one starts in %d:%02d hours.", left / 3600, left / 60 % 60); }
void office_daily(void)
{
    static const char *const SKY[WEATHERS] = { "a clear day", "a clear night", "rain", "snow" };
    Coach *c = &g_coach;
    Game peek, *g;
    char b[110];
    int k;
    drill_day(c);
    if (c->drill_on == 1 && c->drill.state == G_OVER) goto done;
    if (c->drill_on == 2) { snprintf(b, sizeof b, "You made %d points today.", c->drill_score); next_challenge(peek.line[0].how, sizeof peek.line[0].how); message(" DAILY CHALLENGE ", b, peek.line[0].how); return; }
    if (c->drill_on) peek = c->drill; else drill_setup(&peek, c->drill_day);
    g = &peek;
    ui_page(" DAILY CHALLENGE ");
    scr_center(4, "THE TWO-MINUTE DRILL", ATTR(YELLOW, BLACK));
    snprintf(b, sizeof b, "The %s %s trail the %s %s, %d to %d.", g_team[g->team[0]].city, g_team[g->team[0]].name, g_team[g->team[1]].city, g_team[g->team[1]].name, g->score[0], g->score[1]); scr_center(7, b, ATTR(WHITE, BLACK));
    snprintf(b, sizeof b, "%d:%02d to play, %d timeout%s, and %d yards to go. Only a touchdown wins it.", g->clock / 60, g->clock % 60, g->timeouts[0], g->timeouts[0] == 1 ? "" : "s", 100 - g->ball); scr_center(9, b, ATTR(WHITE, BLACK));
    snprintf(b, sizeof b, "It's %s.", SKY[g->weather]); scr_center(10, b, ATTR(GRAY, BLACK));
    scr_center(13, "Five points a yard, 500 for the win, and more for every second left.", ATTR(LCYAN, BLACK));
    scr_center(14, "The same drive for every coach on every BBS. One try a day.", ATTR(LCYAN, BLACK));
    snprintf(b, sizeof b, "Days in a row: %d     Your best: %d", c->drill_streak, c->best_drill); scr_center(17, b, ATTR(GRAY, BLACK));
    if (c->drill_on) scr_center(19, "Yours is under way, and goes on where it stopped.", ATTR(LGREEN, BLACK));
    ui_footer("~Play   ~Leaders   ~Q back"); scr_flush();
    k = ui_key(IDLE_MS);
    if (k == 'L') { office_leaders(); return; }
    if (k != 'P' && k != KEY_ENTER && k != ' ') return;
    if (!c->drill_on) { drill_start(c); if (!office_save()) return; }       /* it's yours from here on */
    if (!match_play(&c->drill, MUS_GAME, office_save)) { snd_music(MUS_MENU); return; }
done:
    {
        int won = c->drill.score[0] > c->drill.score[1], p = drill_finish(c), t = trophies_after(c, &c->drill, 0);
        if (!office_save()) return;
        hub_spawn_sync(); snd_music(MUS_MENU); snd_sfx(won ? SFX_FANFARE : SFX_GROAN);
        snprintf(b, sizeof b, "%s %d points.", won ? "You did it!" : "So close.", p); message(" DAILY CHALLENGE ", b, "See how everybody else did on the leaders page.");
        trophy_news(t);
    }
}
void office_exhibition(void)
{
    static Game g;                                          /* stays while the caller is here */
    int a, b, l;
    if (!g.quarter || g.state == G_OVER) {
        if ((a = pick_team(" YOUR TEAM ", g_coach.team < 0 ? 0 : g_coach.team, -1)) < 0 || (b = pick_team(" THE OTHER TEAM ", (a + 3) % TEAMS, a)) < 0 || (l = pick_level(1)) < 0) return;
        game_new(&g, a, b, l, 0, (uint32_t)time(NULL) * 2654435761u ^ (uint32_t)term_now());
    }
    if (match_play(&g, MUS_GAME, NULL)) match_stats(&g);
    snd_music(MUS_MENU);
}

/* ------------------------------------------------------------------ */
/*  Leaders                                                            */
/* ------------------------------------------------------------------ */
static void cut(char *out, size_t n, const char *s) { size_t k = strlen(s); snprintf(out, n, "%s", s); if (k >= n && n > 3) { out[n - 2] = out[n - 3] = '.'; } }
void office_leaders(void)
{
    static const char *const T[BOARDS] = { " Best season ", " Today's game ", " Daily Challenge ", " Bowls won ", " Wins " };
    static const char *const SAY[BOARDS] = { "A season's points: ten games at most, more on the harder levels.", "The first season game of the day (UTC).", "Today's two-minute drill, the same for everybody.", "A-Net Bowls, over the years.", "Season games won, over the years." };
    static const char *const HUB[BOARDS] = { HUB_CAREER, HUB_BESTDAY, HUB_TODAY, NULL, NULL };
    static int tab;
    int i, n, x, k, r;
    for (;;) {
        LeagueRow l[15]; HubRow h[15];
        long age = -1;
        char a[40], b[40];
        ui_page(" LEADERS ");
        for (i = 0, x = 5; i < BOARDS; i++) { int w = (int)strlen(T[i]); ui_word(x, 3, T[i], w, 0, i == tab); hot_area(x, 3, w, 1, 500 + i); x += w + 1; }
        scr_center(5, SAY[tab], ATTR(GRAY, BLACK));
        scr_put(4, 7, "On this BBS", ATTR(LCYAN, BLACK));
        n = league_board(tab, l, 13);
        for (i = 0; i < n; i++) { cut(a, 21, l[i].name); scr_printf(4, 8 + i, ATTR(!strcmp(l[i].name, g_name) ? YELLOW : WHITE, BLACK), "%2d %-20s %7ld", i + 1, a, l[i].score); }
        if (!n) scr_put(4, 8, "Nobody yet. The top spot is free.", ATTR(GRAY, BLACK));
        if (HUB[tab]) {
            scr_put(39, 7, "On every BBS", ATTR(LCYAN, BLACK));
            n = hub_enabled() ? hub_board(HUB[tab], h, 13, &age) : 0;
            for (i = 0; i < n; i++) { cut(a, 15, h[i].player); cut(b, 16, h[i].bbs); scr_printf(39, 8 + i, ATTR(!strcmp(h[i].player, g_name) ? YELLOW : WHITE, BLACK), "%2d %-14s %-15s %5ld", i + 1, a, b, h[i].score); }
            if (!n) scr_put(39, 8, hub_enabled() ? "Nobody yet." : "Score sharing isn't set up here.", ATTR(GRAY, BLACK));
        }
        ui_footer("~Left/~Right board   ~Q back");
        r = browse(&k, tab, BOARDS);
        if (r >= 0) tab = r; else if (CHOSEN(r)) { if (WHICH(r) == tab) return; tab = WHICH(r); } else return;
    }
}
void office_trophies(void)
{
    const Coach *c = &g_coach;
    int i;
    ui_page(" TROPHY CASE ");
    for (i = 0; i < TROPHIES; i++) {
        int x = i % 2 ? 40 : 5, y = 4 + i / 2 * 2, on = c->trophies >> i & 1;
        scr_putc(x, y, on ? 15 : 250, ATTR(on ? YELLOW : DGRAY, BLACK)); scr_put(x + 2, y, g_trophy[i].name, ATTR(on ? YELLOW : GRAY, BLACK)); scr_put(x + 2, y + 1, g_trophy[i].how, ATTR(on ? WHITE : DGRAY, BLACK));
    }
    scr_printf(6, 17, ATTR(WHITE, BLACK), "Season games   %d won, %d lost, %d tied", c->careerw, c->careerl, c->careert); scr_printf(6, 18, ATTR(WHITE, BLACK), "A-Net Bowls    %d won in %d season%s", c->titles, c->seasons, c->seasons == 1 ? "" : "s"); scr_printf(6, 19, ATTR(WHITE, BLACK), "Best season    %d points", c->best_season); scr_printf(6, 20, ATTR(WHITE, BLACK), "Best drill     %d points", c->best_drill); scr_printf(6, 21, ATTR(WHITE, BLACK), "Most points in a game  %d", c->high_score);
    ui_footer("~Enter back"); scr_flush(); ui_key(IDLE_MS);
}
void office_help(void)
{
    static const char *const P[5][16] = {
      { "*THE IDEA", "You're the coach and the players. Call a play from the chalkboard, then", "play it: throw the pass, steer the runner, make the tackle.", "", "Ten yards in four tries (downs) keeps the ball yours. A touchdown is 6", "points, a field goal 3, a safety 2. After a touchdown, kick for 1 or try a", "play for 2.", "", "The blue line is where the play starts. The yellow line is the first down.", "", "*AUTO", "A lets your team play by itself. Any key takes it back.", NULL },
      { "*WITH THE BALL", "Space        snap it", "1 to 5       throw to that receiver, or click on him", "6            throw it away, before they sack you", "Arrows       steer whoever has the ball; let go and he finds his own way", "", "Throw before the receiver is where you want the ball: he runs to it.", "", "*KICKING", "Space stops the needle twice: first for power, then for aim. Green is good.", "On fourth down the chalkboard has F for a field goal and P for a punt.", NULL },
      { "*ON DEFENSE", "Arrows       move your man, the one with the ring", "S            switch to the man nearest the ball", "Space        dive for the tackle", "", "Guess what they'll do. Blitz a passing down and you may get a sack, or", "leave a man open. The other coach watches what you call, too: call the", "same play all day and it stops working.", "", "*THE CLOCK", "H changes the huddle: hurry when you're behind, slow when you're ahead.", "T is a timeout, three each half. S spikes the ball to stop the clock.", NULL },
      { "*THE SEASON", "Eight games against eight teams. The best four play the semifinals, and", "the winners the A-Net Bowl. After every game you choose what to practice.", "Leave any time: a game goes on right where you left it.", "", "*POINTS", "A win is worth 100, plus what you score and what you win by. Normal pays", "half again as much, Hard twice as much. Playoff wins are extra. The first", "three games of a day count on the boards shared with other BBSes.", "", "*DAILY CHALLENGE", "One drive with the clock running out, the same on every BBS. One try a day.", NULL },
      { "*PLAY A CALLER", "Two coaches, on any two BBSes. Nobody steers: you both call a play in", "secret, and when both are in it runs on both screens. After 25 seconds", "your coach calls one for you. Y yells something across the field.", "", "Lost the line? Come back within two minutes and the game goes on. After", "that, or if you quit, the other coach wins.", "", "These games have a board of their own (B, before the game). Three a day", "count between the same two coaches.", NULL } };
    int p = 0, i, k;
    for (;;) {
        ui_page(" HOW TO PLAY ");
        for (i = 0; i < 16 && P[p][i]; i++) { const char *t = P[p][i]; scr_put(4, 4 + i, *t == '*' ? t + 1 : t, *t == '*' ? ATTR(YELLOW, BLACK) : ATTR(GRAY, BLACK)); }
        scr_printf(70, 22, ATTR(DGRAY, BLACK), "%d of 5", p + 1);
        ui_footer("~Left/~Right page   ~Q back"); scr_flush(); k = ui_key(IDLE_MS);
        if (k == KEY_LEFT || k == KEY_UP) p = (p + 4) % 5;
        else if (k == KEY_RIGHT || k == KEY_DOWN) p = (p + 1) % 5;
        else if ((k == KEY_ENTER || k == ' ') && p < 4) p++;
        else return;
    }
}

/* ------------------------------------------------------------------ */
/*  The A-Net lobby                                                    */
/* ------------------------------------------------------------------ */
static void said(int y, const char *s)                      /* "player @ bbs [game]: text" */
{
    const char *at = strstr(s, " @ "), *br = at ? strstr(at, " [") : NULL, *colon = br ? strstr(br, "]: ") : NULL;
    char part[96];
    int x = 2;
    if (!strncmp(s, "[Lobby]", 7)) { scr_printf(2, y, ATTR(YELLOW, BLACK), "%.78s", s); return; }
    if (!strncmp(s, "[Mail", 5) || !strncmp(s, "[DM", 3)) { scr_printf(2, y, ATTR(LMAGENTA, BLACK), "%.78s", s); return; }
    if (s[0] == ' ' || !colon) { scr_printf(2, y, ATTR(WHITE, BLACK), "%.78s", s); return; }
    snprintf(part, sizeof part, "%.*s", (int)(at - s), s); scr_put(x, y, part, ATTR(LCYAN, BLACK)); x += (int)strlen(part);
    snprintf(part, sizeof part, "%.*s", (int)(br - at), at); scr_put(x, y, part, ATTR(DGRAY, BLACK)); x += (int)strlen(part);
    snprintf(part, sizeof part, "%.*s", (int)(colon + 1 - br), br); scr_put(x, y, part, ATTR(strstr(part, HUB_GAME) ? LGREEN : GREEN, BLACK)); x += (int)strlen(part);
    if (x < 80) scr_printf(x, y, ATTR(WHITE, BLACK), "%.*s", 80 - x, colon + 1);
}
void office_lobby(void)
{
    static char l[CHAT_LINES][96];
    char in[CHAT_TEXT_MAX + 1] = "", t[96];
    int up = 0, dirty = 1, rows = 17, idle = 0;
    unsigned serial = 0, seen = ~0u;
    if (!chat_on()) { message(" THE A-NET LOBBY ", "The A-Net lobby isn't set up on this BBS.", chat_status()[0] ? chat_status() : "The sysop can join it by enrolling with the A-Net Score Hub."); return; }
    chat_set_location(1); ui_page(" THE A-NET LOBBY "); ui_footer("~Enter send   ~Up/~Down older lines   ~Esc back");
    while (term_online()) {
        int n = chat_lines(l, CHAT_LINES, &serial), k, i, first, len = (int)strlen(in);
        if (serial != seen || dirty || idle % 5 == 0) {
            int p, b, c, most = n > rows ? n - rows : 0;
            if (serial != seen && seen != ~0u && !up) snd_sfx(SFX_TICK);
            seen = serial; dirty = 0;
            if (up > most) up = most;
            scr_fill(2, 2, 78, 21, ' ', ATTR(GRAY, BLACK));
            chat_counts(&p, &b, &c); snprintf(t, sizeof t, "%d online, %d BBS%s, %d chatting", p, b, b == 1 ? "" : "es", c); scr_center(2, t, ATTR(DGRAY, BLACK));
            first = n - rows - up; if (first < 0) first = 0;
            for (i = 0; i < rows && first + i < n - up; i++) said(3 + i, l[first + i]);
            if (!n) scr_center(10, "Nobody has said anything yet. Say hello!", ATTR(GRAY, BLACK));
            if (up) scr_printf(62, 20, ATTR(YELLOW, BLACK), "%d newer below", up);
            if (chat_status()[0]) scr_printf(3, 21, ATTR(LRED, BLACK), "%.74s", chat_status());
            else scr_printf(72, 21, ATTR(DGRAY, BLACK), "%3d/%d", len, CHAT_TEXT_MAX);
            scr_putc(3, 22, 16, ATTR(YELLOW, BLACK)); scr_printf(5, 22, ATTR(WHITE, BLACK), "%s_", in + (len > 72 ? len - 72 : 0));
            scr_flush();
        }
        k = ui_key_typed(200);
        if (k == KEY_NONE) { if (++idle > 5 * 60 * 10) break; continue; }
        idle = 0; dirty = 1;
        if (k == KEY_ESC) break;
        if (k == KEY_UP) up++;
        else if (k == KEY_DOWN) { if (up) up--; }
        else if (k == KEY_BKSP) { if (len) in[len - 1] = 0; }
        else if (k == KEY_ENTER) { if (!strcmp(in, "/quit") || !strcmp(in, "/q")) break; if (in[0]) { if (chat_send(in)) { in[0] = 0; up = 0; } else snd_sfx(SFX_BAD); } }
        else if (k >= 32 && k < 127 && k != '`' && len < CHAT_TEXT_MAX) { in[len] = (char)k; in[len + 1] = 0; }
    }
    chat_set_location(0);
}
