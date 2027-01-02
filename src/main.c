/* ANetGridiron -- football for BBSes: call the play, then play it.
 * by StingRay - A-Net Online BBS
 *
 * Entry point: OpenDoors set-up, and the front page. */
#include "OpenDoor.h"
#include "caps.h"
#include "chat.h"
#include "door.h"
#include "files.h"
#include "hot.h"
#include "names.h"
#include "nodelay.h"
#include "office.h"
#include "prefs.h"
#include "scorehub.h"
#include "snd.h"
#include "stage.h"
#include "ui.h"
#include "versus.h"
#include "version.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void options(void)
{
    static const char HOT[] = "DGSMU";
    int sel = 0, k, i;
    for (;;) {
        const char *why = caps_hd_why_not();
        char t[5][70];
        int go = 0;
        snprintf(t[0], sizeof t[0], "Display    %s", caps_color_name(g_prefs.colors));
        snprintf(t[1], sizeof t[1], "Speed      %s", g_prefs.speed == 2 ? "fast" : g_prefs.speed ? "normal" : "relaxed");
        snprintf(t[2], sizeof t[2], "Sound      %s", !snd_kind() ? "none on this terminal" : g_prefs.sound ? "on" : "off");
        snprintf(t[3], sizeof t[3], "Music      %s", !snd_music_ok() ? "none on this terminal" : g_prefs.music ? "on" : "off");
        snprintf(t[4], sizeof t[4], "Mouse      %s", !term_mouse_ok() ? "none on this terminal" : g_prefs.mouse ? "on" : "off");
        ui_page(" OPTIONS ");
        for (i = 0; i < 5; i++) {
            char b[80];
            snprintf(b, sizeof b, " %c  %-60.70s", HOT[i], t[i]);
            ui_word(8, 6 + i * 2, b, 64, 2, i == sel); hot_area(8, 6 + i * 2, 64, 1, HOT[i]);
        }
        scr_printf(8, 17, ATTR(DGRAY, BLACK), "Your terminal: %.56s", caps_describe());
        if (why) scr_put(8, 18, why, ATTR(YELLOW, BLACK));
        ui_footer("~Up/~Down   ~Enter changes it   ~Q back"); scr_flush();
        k = ui_key(IDLE_MS);
        if (k == KEY_UP) { sel = (sel + 4) % 5; continue; }
        if (k == KEY_DOWN) { sel = (sel + 1) % 5; continue; }
        if (k == KEY_ENTER || k == ' ' || k == KEY_LEFT || k == KEY_RIGHT) go = 1;
        for (i = 0; i < 5; i++) if (k == HOT[i]) { sel = i; go = 1; }
        if (!go) return;
        if (sel == 0) { g_prefs.colors = caps_next_color(g_prefs.colors); caps_set_color(g_prefs.colors); st_forget_macros(); scr_invalidate(); }
        else if (sel == 1) g_prefs.speed = (g_prefs.speed + 1) % 3;
        else if (sel == 2) { g_snd.sound = g_prefs.sound = !g_prefs.sound; snd_apply(); }
        else if (sel == 3) { g_snd.music = g_prefs.music = !g_prefs.music; snd_apply(); snd_music(MUS_MENU); }
        else g_prefs.mouse = !g_prefs.mouse;
        prefs_save(g_name); snd_sfx(SFX_SELECT);
    }
}
/* ------------------------------------------------------------------ */
/*  The front page                                                     */
/* ------------------------------------------------------------------ */
enum { M_SEASON, M_DAILY, M_VERSUS, M_FUN, M_LEADERS, M_TROPHIES, M_LOBBY, M_OPTIONS, M_HELP, M_QUIT, ITEMS };
static int s_over;
static void hover(void) { int k = hot_at(g_mouse_x, g_mouse_y); if (k >= 500 && k < 500 + ITEMS) s_over = k - 500; }
/* The line above the menu: who else is around, on any A-Net BBS */
static char s_around[100];
static int s_around_hot;                                    /* somebody wants a game */
static int around(void)                                     /* 1: it has changed */
{
    char b[100] = "", who[40], bbs[70];
    int players, boards, chatting, mine = 0, n = versus_look(who, sizeof who, bbs, sizeof bbs, &mine), hot = n > 0, was = s_around_hot;
    chat_counts(&players, &boards, &chatting); players--;       /* they count us, too */
    if (mine) snprintf(b, sizeof b, "Your game against %.24s is still on! Press P to get back to it.", who);
    else if (n == 1) snprintf(b, sizeof b, "%.24s of %.28s wants a game! Press P to play.", who, bbs);
    else if (n > 1) snprintf(b, sizeof b, "%d coaches want a game! Press P to play one.", n);
    else if (chat_on() && players == 0) snprintf(b, sizeof b, "Nobody else is online right now.");
    else if (chat_on() && players > 0) {
        snprintf(b, sizeof b, "%d other caller%s online in A-Net games", players, players == 1 ? "" : "s");
        if (boards > 1) snprintf(b + strlen(b), sizeof b - strlen(b), ", on %d BBSes", boards);
        if (chatting) snprintf(b + strlen(b), sizeof b - strlen(b), ", %d in chat", chatting);
        strcat(b, ".");
    }
    if (!strcmp(b, s_around)) return 0;
    snprintf(s_around, sizeof s_around, "%s", b); s_around_hot = hot;
    if (hot && !was) snd_sfx(SFX_WHISTLE);
    return 1;
}
static int over(void) { return around() || s_over >= 0; }
static void front(void)
{
    static const char *const T[ITEMS] = { " Season", " Daily Challenge", " Play a caller", " Exhibition", " Leaders", " Trophy case", " Chat", " Options", " How to play", " Quit" }, HOT[] = "SDPELTCOHQ";
    int sel = 0, fresh = 1, i, k;
    while (term_online() && !office_lost()) {
        if (fresh) {
            const Coach *c = &g_coach;
            char b[110];
            snd_music(MUS_MENU); drill_day(&g_coach); ui_forget(); st_picture(PIC_TITLE);
            if (c->team < 0) snprintf(b, sizeof b, "Welcome, %.40s! Pick a team and take them to the A-Net Bowl.", g_name);
            else if (c->playing) snprintf(b, sizeof b, "Coach %.40s, your game is waiting: %s %d, %s %d.", g_name, g_team[c->g.team[0]].name, c->g.score[0], g_team[c->g.team[1]].name, c->g.score[1]);
            else snprintf(b, sizeof b, "Coach %.40s   %s %d-%d%s", g_name, g_team[c->team].name, c->table[c->team].w, c->table[c->team].l, c->drill_on == 2 ? "" : "   Today's challenge is waiting.");
            scr_center(17, b, ATTR(LCYAN, BLACK));
            ui_footer("~Arrows   ~Enter choose");
            scr_printf(74, 24, ATTR(DGRAY, BLACK), "%s", "v" GRID_VERSION); fresh = 0;
        }
        for (i = 0; i < ITEMS; i++) { char b[24]; static const int X[ITEMS] = { 5, 16, 36, 54, 68, 5, 22, 32, 45, 62 }, W[ITEMS] = { 9, 17, 15, 12, 10, 14, 7, 10, 14, 7 }; int x = X[i], y = i < 5 ? 20 : 22; snprintf(b, sizeof b, "%-*s", W[i], T[i]); ui_word(x, y, b, W[i], 2, i == sel); hot_area(x, y, W[i], 1, 500 + i); }
        around(); scr_fill(1, 18, 80, 1, ' ', ATTR(GRAY, BLACK)); scr_center(18, s_around, ATTR(s_around_hot ? YELLOW : LGREEN, BLACK));
        st_show(); scr_flush(); s_over = -1; g_ui_hover = hover; g_ui_tick = over;
        k = ui_key(IDLE_MS);
        if (k == KEY_TICK) { if (s_over >= 0) sel = s_over; continue; }
        if (k == KEY_NONE || k == KEY_ESC) return;
        i = sel;
        if (k == KEY_LEFT) i = (sel + ITEMS - 1) % ITEMS; else if (k == KEY_RIGHT) i = (sel + 1) % ITEMS;
        else if (k == KEY_UP || k == KEY_DOWN) i = (sel + 5) % ITEMS;
        if (i != sel) { sel = i; snd_sfx(SFX_TICK); continue; }
        if (k >= 500 && k < 500 + ITEMS) sel = k - 500;
        else if (k != KEY_ENTER && k != ' ') { const char *h = k > 32 && k < 127 ? strchr(HOT, k) : NULL; if (!h) continue; sel = (int)(h - HOT); }
        snd_sfx(SFX_SELECT); fresh = 1;
        switch (sel) {
            case M_SEASON: office_season(); break;
            case M_DAILY: office_daily(); break;
            case M_VERSUS: office_versus(); break;
            case M_FUN: office_exhibition(); break;
            case M_LEADERS: office_leaders(); break;
            case M_TROPHIES: office_trophies(); break;
            case M_LOBBY: office_lobby(); break;
            case M_OPTIONS: options(); break;
            case M_HELP: office_help(); break;
            default: return;
        }
    }
}
/* ------------------------------------------------------------------ */
/*  Boards the BBS can show: bulletins/ANETGRID.ANS and GRIDDAY.ANS     */
/* ------------------------------------------------------------------ */
static void bulletin(const char *path, const char *title, int board)
{
    LeagueRow r[10];
    int n = league_board(board, r, 10), i;
    char tmp[80];
    FILE *f;
    snprintf(tmp, sizeof tmp, "%s.%ld", path, (long)term_now());
    if (!(f = fopen(tmp, "wb"))) return;
    fprintf(f, "\x1b[0m\x1b[2J\x1b[H\r\n\x1b[1;33;42m  A-NET GRIDIRON  \x1b[0m  \x1b[1;37m%s\x1b[0m\x1b[36m  %.30s\x1b[0m\r\n\r\n", title, strcmp(g_cfg.bbs, "this BBS") ? g_cfg.bbs : "");
    for (i = 0; i < n; i++) fprintf(f, "  \x1b[1;30m%2d  \x1b[1;37m%-30.30s \x1b[0;36m%-14s\x1b[1;32m%8ld\x1b[0m\r\n", i + 1, r[i].name, r[i].team >= 0 ? g_team[r[i].team].name : "", r[i].score);
    if (!n) fprintf(f, "  Nobody yet. The top spot is free.\r\n");
    fprintf(f, "\r\n");
    if (fclose(f) || !replace_file(tmp, path)) remove(tmp);
}
static void bulletins(void)
{
    make_dir("bulletins");
    bulletin("bulletins/ANETGRID.ANS", "Best seasons", BOARD_SEASON);
    bulletin("bulletins/GRIDDAY.ANS", "Today's two-minute drill", BOARD_DRILL);
}
/* ------------------------------------------------------------------ */
/*  In and out                                                         */
/* ------------------------------------------------------------------ */
static int name_used(const char *n) { return coach_exists(n); }
static void name_moved(const char *from, const char *to) { coach_rename(from, to); }
static void before_exit(void)                               /* a dropped line and an expired time limit come here too */
{
    versus_done();
    chat_stop();
    term_pads_stop();
    snd_stop();
    caps_stop();
    term_shutdown();
}
int main(int argc, char *argv[])
{
    int i;
    if (argc == 2 && !strcmp(argv[1], "--version")) { printf("ANetGridiron %s\n", GRID_VERSION); return 0; }
    go_home(argc, argv);
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN);                               /* a hang-up reads as lost carrier, it doesn't kill the door */
#endif
    make_dir("data");
    if ((i = hub_cli(argc, argv)) >= 0) return i;
    if ((i = chat_cli(argc, argv)) >= 0) return i;
    fix_drop_file(argc, argv);
    od_parse_cmd_line(argc, argv);
    od_control.od_disable |= DIS_NAME_PROMPT | DIS_BPS_SETTING;
    snprintf(od_control.od_prog_name, sizeof od_control.od_prog_name, "ANetGridiron");
    snprintf(od_control.od_prog_version, sizeof od_control.od_prog_version, "%s", GRID_VERSION);
    od_init();
    if (od_control.od_use_socket && od_control.baud) socket_nodelay((long)od_control.od_open_handle);
    drop_cleanup();
    { FILE *f = fopen(".anetgridiron-maintenance", "r"); if (f) { fclose(f); od_printf("ANetGridiron is being updated. Please try again shortly.\n\r"); od_exit(0, FALSE); return 0; } }
    od_control.od_page_pausing = FALSE;
    od_control.od_inactivity = 0;                           /* our own idle timers */
    od_set_statusline(STATUS_NONE);
    config_load();
    { NamesHooks h = { "ANetGridiron", name_used, name_moved }; names_choose(&h, g_name, sizeof g_name); }
    if (coach_load(&g_coach, g_name) < 0) { od_printf("\r\nYour season can't be opened right now; it's safe. Please try again in a moment.\r\n"); od_exit(0, FALSE); return 0; }
    od_control.od_before_exit = before_exit;
    prefs_load(g_name);
    term_init();
    caps_detect();
    caps_start(); term_pads_start();
    caps_set_color(g_prefs.colors);
    g_snd.sound = g_prefs.sound; g_snd.music = g_prefs.music;
    snd_start();
    hub_spawn_sync();
    chat_start(g_name);
    front();
    if (term_online()) { ui_forget(); snd_music(MUS_NONE); scr_clear(ATTR(GRAY, BLACK)); scr_center(11, "Thanks for playing ANetGridiron!", ATTR(YELLOW, BLACK)); scr_flush(); term_sleep(700); scr_clear(ATTR(GRAY, BLACK)); scr_flush(); }
    bulletins();
    hub_spawn_sync();
    od_exit(0, FALSE);
    return 0;
}
