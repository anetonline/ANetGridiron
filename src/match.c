/* ANetGridiron -- a game as the caller sees it.  See match.h. */
#include "match.h"
#include "caps.h"
#include "field.h"
#include "hot.h"
#include "prefs.h"
#include "snd.h"
#include "stage.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Sim s_sim;
static int s_key, s_auto;                                   /* a key that came while a frame was due; plays run by themselves */
static int (*s_save)(void);
static int s_lost;                                          /* it couldn't be kept */
static void save(const Game *g) { (void)g; if (s_save && !s_lost && !s_save()) s_lost = 1; }

/* ------------------------------------------------------------------ */
/*  The scoreboard and the lines below the field                       */
/* ------------------------------------------------------------------ */
static Color rgb_of(uint32_t c) { return TC_RGB(c >> 16 & 255, c >> 8 & 255, c & 255); }
static void name_plate(int x, int team, int ball, int left)
{
    const Team *t = &g_team[team];
    Color bg = st_shade(rgb_of(t->home)), fg = st_shade(TC_RGB(255, 255, 255));
    char b[24];
    int light = ((t->home >> 16 & 255) * 3 + (t->home >> 8 & 255) * 6 + (t->home & 255)) / 10 > 150;
    if (left) snprintf(b, sizeof b, " %-13.13s%c", t->name, ball ? 0xAF : ' '); else snprintf(b, sizeof b, "%c%13.13s ", ball ? 0xAE : ' ', t->name);
    scr_put2(x, 1, b, light ? st_shade(TC_RGB(0, 0, 0)) : fg, bg);
}
void match_scoreboard(const Game *g)
{
    static const char *const Q[] = { "", "1st", "2nd", "3rd", "4th", "OT", "2OT", "3OT", "4OT" };
    char b[80], t[8];
    int i, s;
    scr_fill(1, 1, 80, 2, ' ', ATTR(GRAY, BLACK));
    name_plate(1, g->team[0], g->poss == 0, 1); name_plate(66, g->team[1], g->poss == 1, 0);
    snprintf(b, sizeof b, " %2d ", g->score[0]); scr_put(17, 1, b, ATTR(YELLOW, BLACK)); snprintf(b, sizeof b, " %2d ", g->score[1]); scr_put(61, 1, b, ATTR(YELLOW, BLACK));
    if (g->state == G_OVER) snprintf(b, sizeof b, "FINAL"); else if (g->quarter > 4) snprintf(b, sizeof b, "%s", Q[g->quarter > 8 ? 8 : g->quarter]); else snprintf(b, sizeof b, "%s  %d:%02d", Q[g->quarter], g->clock / 60, g->clock % 60);
    scr_center(1, b, ATTR(WHITE, BLACK));
    game_situation(g, b, sizeof b); scr_center(2, b, ATTR(LCYAN, BLACK));
    for (s = 0; s < 2; s++) { for (i = 0; i < 3; i++) t[i] = i < g->timeouts[s] ? (char)254 : (char)250; t[3] = 0; scr_put(s ? 77 : 2, 2, t, ATTR(BROWN, BLACK)); }
}
static void low_line(const char *t, uint8_t a) { scr_fill(1, 23, 80, 1, ' ', ATTR(GRAY, BLACK)); scr_center(23, t, a); }

/* One frame later: keys that came meanwhile are kept.  Time by the clock; a
 * slow line gets fewer frames, not a growing lag. */
#ifdef GRID_FAST                                            /* for tests: whole seasons in a minute */
#define term_pace_ready(ms) ((void)(ms), 1)
#define T_(ms) 5
#else
#define T_(ms) (ms)
#endif
static uint64_t s_next;
static void pace(int ms)
{
#ifdef GRID_FAST
    ms = 1;
#endif
    uint64_t now;
    for (;;) {
        int k = ui_poll();
        if (k != KEY_NONE) s_key = k;
        now = term_now();
        if ((now >= s_next && term_pace_ready(ms)) || !term_online()) break;
        if (k == KEY_NONE) term_sleep(now < s_next && s_next - now < 4 ? (int)(s_next - now) : 4);
    }
    s_next = now < s_next + (uint64_t)ms ? s_next + (uint64_t)ms : now + (uint64_t)ms;
}
static int key(void) { int k = s_key; s_key = 0; return k >= 'a' && k <= 'z' ? k - 32 : k; }
static int step_ms(void) { static const int MS[3] = { 68, 54, 42 }; return T_(MS[g_prefs.speed > 2 ? 1 : g_prefs.speed]); }

/* ------------------------------------------------------------------ */
/*  The playbook                                                       */
/* ------------------------------------------------------------------ */
enum { ASK_LEAVE = -1, ASK_GONE = -2 };
static void card(int i, int on, int offense)
{
    int x = i % 4 * 20 + 1, y = 3 + i / 4 * 6;
    char b[24];
    snprintf(b, sizeof b, " %-18.18s", (offense ? g_off_play : g_def_play)[i].name);
    st_back((i % 4) * 160, (i / 4) * 96 + 32, 156, 80);
    if (on) st_put(HD_CARD, (i % 4) * 160 + 4 - (st_hd() ? 0 : 4), (i / 4) * 96 + 32 + (st_hd() ? 1 : 0));
    ui_word(x, y + 5, b, 19, 0, on);
}
static int s_over;
static void hover(void) { int k = hot_at(g_mouse_x, g_mouse_y); if (k >= 500 && k < 520) s_over = k - 500; }
static int over(void) { return s_over >= 0; }

typedef struct { int key, play; const char *text; } Extra;
static int ask_play(Game *g, int offense)
{
    static int last[2] = { P_SLANTS, D_BASE };
    static const Extra X[] = { { 'F', P_FIELDGOAL, "~Field goal" }, { 'P', P_PUNT, "~Punt" }, { 'K', P_KNEEL, "~Kneel" }, { 'S', P_SPIKE, "~Spike" } };
    int n = offense ? OFF_PLAYS : DEF_PLAYS, sel = last[!offense], k, i, fresh = 1, was = -1, shown = 0;
    s_over = -1;
    uint64_t opened = term_now();
    for (;;) {
        if (fresh) {
            ui_forget(); st_picture_at(offense ? PIC_OFFENSE : PIC_DEFENSE, 3); match_scoreboard(g);
            for (i = 0; i < n; i++) { card(i, i == sel, offense); hot_area(i % 4 * 20 + 1, 3 + i / 4 * 6, 19, 6, 500 + i); }
            scr_fill(1, 21, 80, 3, ' ', ATTR(GRAY, BLACK));
            {
                char b[110] = ""; int c = game_advice(g); char tip[60];
                if (offense) for (i = 0; i < 4; i++) if (game_legal(g, X[i].play)) { strcat(b, X[i].text); strcat(b, "   "); }
                if (g->timeouts[0] && g->running) strcat(b, "~Time-out   ");
                if (offense) strcat(b, g->tempo == T_HURRY ? "~Huddle: hurry" : g->tempo == T_MILK ? "~Huddle: slow" : "~Huddle: normal");
                ui_line(21, b);
                if (g->state == G_TRY) snprintf(tip, sizeof tip, offense ? "Kick for one (F), or call a play for two." : "They may kick, or go for two.");
                else snprintf(tip, sizeof tip, "Coach's tip: %s", (offense ? g_off_play : g_def_play)[c].name);
                if (shown) { snprintf(tip, sizeof tip, "Display: %s", caps_color_name(g_prefs.colors)); shown = 0; }
                scr_center(23, tip, ATTR(DGRAY, BLACK));
            }
            ui_footer("~Arrows pick   ~Enter call it   ~Coach's tip   ~Auto   ~Numbers   ~Display   ~Quit"); was = -1; fresh = 0;
        }
        if (was != sel) { scr_fill(1, 22, 80, 1, ' ', ATTR(GRAY, BLACK)); scr_center(22, (offense ? g_off_play : g_def_play)[sel].hint, ATTR(WHITE, BLACK)); was = sel; }
        st_show(); scr_flush(); g_ui_hover = hover; g_ui_tick = over;
        k = ui_key(IDLE_MS);
        if (k == KEY_TICK) { if (s_over < n && s_over != sel) { card(sel, 0, offense); sel = s_over; card(sel, 1, offense); } s_over = -1; continue; }
        if (k == KEY_NONE) return ASK_GONE;
        /* a gamepad's A or B meant for the play that just ended: not a call, and not a way out */
        if (term_pad_here() && term_now() - opened < 1000 && (k == KEY_ENTER || k == ' ' || k == KEY_ESC)) { opened = term_now(); continue; }
        i = sel;
        if (k == KEY_LEFT) i = sel ? sel - 1 : n - 1; else if (k == KEY_RIGHT) i = (sel + 1) % n;
        else if (k == KEY_UP) i = sel >= 4 ? sel - 4 : sel; else if (k == KEY_DOWN) i = sel + 4 < n ? sel + 4 : sel;
        else if (k == KEY_ENTER || k == ' ') { last[!offense] = sel; snd_sfx(SFX_SELECT); return sel; }
        else if (k >= 500 && k < 500 + n) { last[!offense] = k - 500; snd_sfx(SFX_SELECT); return k - 500; }
        else if (k == 'C') { k = game_advice(g); if (k < n) i = k; else return k; }
        else if (k == 'A') { s_auto = 1; return game_advice(g); }
        else if (k == 'D') { g_prefs.colors = caps_next_color(g_prefs.colors); caps_set_color(g_prefs.colors); st_forget_macros(); scr_invalidate(); fresh = shown = 1; continue; }
        else if (k == 'N') { match_stats(g); fresh = 1; continue; }
        else if (k == 'T') { if (game_timeout(g, 0)) { snd_sfx(SFX_WHISTLE); save(g); } fresh = 1; continue; }
        else if (k == 'H' && offense) { g->tempo = (g->tempo + 1) % 3; fresh = 1; continue; }
        else if (k == 'Q' || k == KEY_ESC) return ASK_LEAVE;
        else if (offense) { int j; for (j = 0; j < 4; j++) if (k == X[j].key && game_legal(g, X[j].play)) { snd_sfx(SFX_SELECT); return X[j].play; } }
        if (i != sel) { snd_sfx(SFX_TICK); card(sel, 0, offense); sel = i; card(sel, 1, offense); }
    }
}

/* ------------------------------------------------------------------ */
/*  A kick: stop the needle twice                                      */
/* ------------------------------------------------------------------ */
static void meter(const char *what, float v, int aim)
{
    int i, at = (int)(v * 40);
    scr_fill(1, 23, 80, 1, ' ', ATTR(GRAY, BLACK)); scr_put(8, 23, what, ATTR(WHITE, BLACK));
    for (i = 0; i <= 40; i++) {
        int good = aim ? abs(i - 20) < 4 : i > 30 && i < 37, fair = aim ? abs(i - 20) < 10 : i > 20;
        scr_putc(22 + i, 23, i == at ? 219 : 176, i == at ? ATTR(WHITE, BLACK) : ATTR(good ? LGREEN : fair ? BROWN : RED, BLACK));
    }
}
static void take_kick(Game *g, Sim *s, int guide)
{
    int phase;
    float v[2] = { 0, 0 };
    ui_footer(guide ? "~Space stops the needle: first the power, then the aim" : "~Space");
    for (phase = 0; phase < 2 && term_online(); phase++) {
        uint64_t t0 = term_now();
        for (s_key = 0; term_online(); ) {
            float t = (float)((term_now() - t0) % 1500) / 750.f;
            int k;
            v[phase] = t < 1 ? t : 2 - t;
            field_frame(g, s, 1, 0, 0); meter(phase ? "Aim" : "Power", v[phase], phase); scr_flush(); term_pace_sent(); pace(50);
            k = key();
            if (k == ' ' || k == KEY_ENTER || k == KEY_CLICK) { snd_sfx(SFX_TICK); break; }
            if (k == 'A') { s_auto = 1; return; }
            if (term_now() - t0 > (uint64_t)T_(60000)) return;            /* asleep: the computer kicks */
        }
    }
    s->power = v[0]; s->aim = (v[1] - .5f) * 2.f;
    low_line(g_off_play[s->off].name, ATTR(YELLOW, BLACK)); ui_footer("~Auto");
}

/* ------------------------------------------------------------------ */
/*  A play                                                             */
/* ------------------------------------------------------------------ */
/* a gamepad: A snaps, the other buttons throw to receivers 1 to 5; on defense A dives and B ('1') switches */
static const int PAD_KEYS[][2] = { { 305, '1' }, { 308, '2' }, { 307, '3' }, { 310, '4' }, { 311, '5' }, { 0, 0 } };
static void steering(SimInput *in, int k)
{
    static uint64_t until; static int dx, dy;
    in->dx = in->dy = 0;
    if (term_held(HOLD_LEFT)) in->dx--;
    if (term_held(HOLD_RIGHT)) in->dx++;
    if (term_held(HOLD_UP)) in->dy--;
    if (term_held(HOLD_DOWN)) in->dy++;
    if (!in->dx) in->dx = term_stick() < -.45f ? -1 : term_stick() > .45f ? 1 : 0;
    if (in->dx || in->dy) { until = 0; return; }
    /* a terminal that doesn't tell when a key is let go: it counts a while */
    if (k == KEY_LEFT || k == KEY_RIGHT) { dx = k == KEY_LEFT ? -1 : 1; if (term_now() > until) dy = 0; until = term_now() + 650; }
    if (k == KEY_UP || k == KEY_DOWN) { dy = k == KEY_UP ? -1 : 1; if (term_now() > until) dx = 0; until = term_now() + 650; }
    if (term_now() < until && !s_auto) { in->dx = dx; in->dy = dy; }
}
static void receivers(const Game *g)                        /* below the field: who's who */
{
    int i, n = 0, x;
    for (i = RB; i <= WRC; i++) n += (int)strlen(team_player(g->team[0], i)) + 4 + (i < WRC ? 2 : 0);
    scr_fill(1, 23, 80, 1, ' ', ATTR(GRAY, BLACK));
    for (i = RB, x = n < 80 ? 41 - n / 2 : 1; i <= WRC; i++) {
        char b[4] = { ' ', (char)('0' + i), ' ', 0 };
        const char *who = team_player(g->team[0], i);
        if (st_hd()) scr_put(x, 23, b, ATTR(YELLOW, BLACK)); else scr_put2(x, 23, b, FIELD_TAG_INK, FIELD_TAG);
        scr_put(x + 4, 23, who, ATTR(WHITE, BLACK)); hot_area(x, 23, 4 + (int)strlen(who), 1, '0' + i); x += (int)strlen(who) + 6;
    }
}
static int live(Game *g, Sim *s, int hands)                 /* 0: the caller is gone */
{
    int mine = g->poss == 0, pass = s->off >= P_SLANTS && s->off <= P_PAPOST, kick = s->off >= P_FIELDGOAL, k, done = 0, tags, wait = 0, last_ball = B_HELD, was_you = -1, frames = 0;
    uint64_t t0;
    char b[90];
    SimInput in;
    Report dummy;
    (void)dummy;
    ui_forget(); term_mouse(g_prefs.mouse ? MOUSE_CLICKS : MOUSE_OFF); g_ui_raw_click = 1; field_enter(g); field_center(g, s); match_scoreboard(g); term_pace_reset(); s_key = 0;
    term_pad_map(PAD_KEYS); term_hold_start();
    snprintf(b, sizeof b, "%s", mine || kick ? g_off_play[s->off].name : g_def_play[s->def].name); low_line(b, ATTR(YELLOW, BLACK));
    if (hands && kick && mine) take_kick(g, s, 1);
    else if (hands) {
        if (mine && pass) receivers(g);
        if (mine && term_pad_here()) ui_footer(pass ? "~A snap, then ~B ~X ~Y ~LB ~RB throw to 1 2 3 4 5   the stick moves" : "~A snap, then steer the runner with the stick");
        else if (mine) ui_footer(pass ? "~Space snap, then ~1-~5 throw to him   ~6 throw it away   ~Arrows move   ~Auto" : "~Space snap, then steer the runner with the ~Arrows   ~Auto");
        else if (term_pad_here()) ui_footer(kick ? "The stick steers your returner" : "The stick moves your man   ~A dive   ~B switch to the nearest man");
        else ui_footer(kick ? "~Arrows steer your returner   ~Auto" : "~Arrows move   ~Space dive   ~S switch to the nearest man   ~Auto");
        for (t0 = term_now(); term_online(); ) {            /* lined up */
            field_frame(g, s, hands, mine && pass, 0); scr_flush(); term_pace_sent(); pace(60); k = key();
            if (mine && (k == ' ' || k == KEY_ENTER || k == KEY_CLICK)) break;
            if (k == 'A') { s_auto = 1; s->you = -1; hands = 0; break; }
            if (!mine && term_now() - t0 > T_(1300)) break;
            if (!mine && (k == 'S' || k == '1')) { in = (SimInput){ 0 }; s->you = s->you == LB2 ? LB1 : s->you == LB1 ? LB3 : s->you == LB3 ? S1 : LB2; }
            if (term_now() - t0 > (uint64_t)(IDLE_MS / 3)) { s_auto = 1; s->you = -1; hands = 0; break; }
        }
    } else for (t0 = term_now(); term_online() && term_now() - t0 < T_(600); ) { field_frame(g, s, 0, 0, 0); scr_flush(); term_pace_sent(); pace(60); }
    if (s->off < P_KICKOFF) snd_sfx(SFX_SNAP); else snd_sfx(SFX_WHISTLE);
    tags = mine && pass && hands; t0 = term_now(); s_next = t0;
    for (; term_online(); ) {
        int steps;
        memset(&in, 0, sizeof in); in.hands = hands; k = key();
        if (hands) {
            steering(&in, k);
            if (!field_right(g)) { in.dx = -in.dx; in.dy = -in.dy; }
            if (mine && !s->thrown && k >= '1' && k <= '6') in.throw_to = k - '0';
            if (k == KEY_CLICK) {
                int m = tags ? field_man_at(g, s, g_mouse_x, g_mouse_y) : 0;
                if (m && !s->thrown) in.throw_to = m; else if (!mine) in.dive = 1;
            }
            if (!mine || s->res.picked) { if (k == ' ') in.dive = 1; if (k == 'S' || k == '\t' || k == '1') in.swap = 1; }
            if (k == 'A') { s_auto = 1; s->you = -1; hands = 0; }
        }
        steps = (int)((term_now() - t0) / (uint64_t)step_ms()) - done;
        if (steps < 0) steps = 0;
        if (steps > 3) { done += steps - 3; steps = 3; }    /* after a hitch it doesn't rush to catch up */
        while (steps-- > 0) { sim_step(s, &in); in.throw_to = in.dive = in.swap = 0; done++; }
        if (s->ball != last_ball) { if (s->ball == B_KICK) snd_sfx(SFX_KICK); else if (s->ball == B_AIR) snd_sfx(SFX_THROW); else if (s->ball == B_HELD && last_ball != B_HELD) snd_sfx(SFX_CATCH); last_ball = s->ball; }
        if (tags && (s->thrown || s->over || !hands)) { tags = 0; low_line(g_off_play[s->off].name, ATTR(YELLOW, BLACK)); }
        if (s->say[0]) { low_line(s->say, ATTR(LGREEN, BLACK)); if (strstr(s->say, "BROKEN")) snd_sfx(SFX_HIT); s->say[0] = 0; }
        if (s->you != was_you) { was_you = s->you; frames = 0; }
        frames++;
        if (s->over && !wait) { wait = 1; if (s->res.kind == R_TACKLE || s->res.kind == R_SAFETY) snd_sfx(SFX_HIT); snd_sfx(SFX_WHISTLE); t0 = term_now(); done = 0; }
        field_frame(g, s, hands, tags, s->over && s->res.kind == R_TD); scr_flush(); term_pace_sent(); pace(step_ms());
        if (wait && (term_now() - t0 > (uint64_t)T_(s->res.kind == R_TD ? 1700 : 750) || (k && term_now() - t0 > 300))) break;
    }
    term_hold_stop(); g_ui_raw_click = 0;
    return term_online();
}
static void scene(Game *g, const Report *r, int picture)     /* ours */
{
    ui_forget(); st_picture_at(picture, 3); match_scoreboard(g);
    { char b[80]; snprintf(b, sizeof b, "%.79s", r->text); scr_center(20, b, ATTR(YELLOW, BLACK)); }
    ui_footer("~Enter go on"); snd_sfx(picture == PIC_TOUCHDOWN ? SFX_FANFARE : SFX_CHEER); st_show(); scr_flush(); s_key = 0; ui_key(T_(6000));
}
static void result(Game *g, const Report *r)                /* over the field, which stays */
{
    if (!s_auto && !r->flag[0] && r->side == 0 && (r->points == 6 || r->points == 3)) { scene(g, r, r->points == 6 ? PIC_TOUCHDOWN : PIC_GOOD); return; }
    match_scoreboard(g);
    if (r->flag[0]) { low_line(r->flag, ATTR(YELLOW, BLACK)); snd_sfx(SFX_WHISTLE); scr_center(24, "", 0); scr_fill(1, 24, 80, 1, ' ', ATTR(GRAY, BLACK)); if (r->text[0]) scr_center(24, r->text, ATTR(WHITE, BLACK)); }
    else { char b[80]; snprintf(b, sizeof b, "%.79s", r->text); low_line(b, r->points || r->turnover || r->big ? ATTR(YELLOW, BLACK) : ATTR(WHITE, BLACK)); scr_fill(1, 24, 80, 1, ' ', ATTR(GRAY, BLACK)); if (r->first) scr_center(24, "First down!", ATTR(LGREEN, BLACK)); }
    if (r->points >= 2 || r->big) snd_sfx(r->side == 1 || (r->side < 0 && r->was == 1) ? SFX_GROAN : SFX_CHEER);
    scr_flush(); s_key = 0; ui_key(T_(s_auto ? 900 : r->points || r->turnover || r->flag[0] ? 3500 : 1900));
}

void match_tape(const Tape *t)
{
    Game g = t->after;
    s_auto = 0;
    if (t->frames) {
        uint64_t t0;
        int last = B_HELD, over = 0;
        ui_forget(); term_mouse(MOUSE_OFF); field_enter(&t->g); tape_show(t, 0, &s_sim); field_center(&t->g, &s_sim); match_scoreboard(&t->g); term_pace_reset(); s_key = 0;
        { char b[80]; snprintf(b, sizeof b, t->g.off < OFF_PLAYS ? "%s  against  %s" : "%s", g_off_play[t->g.off].name, g_def_play[t->g.def].name); low_line(b, ATTR(YELLOW, BLACK)); }
        for (t0 = term_now(); term_online() && term_now() - t0 < T_(900); ) { field_frame(&t->g, &s_sim, 0, 0, 0); scr_flush(); term_pace_sent(); pace(60); }
        snd_sfx(t->g.off < P_KICKOFF ? SFX_SNAP : SFX_WHISTLE);
        for (t0 = term_now(); term_online(); ) {
            float f = (float)(term_now() - t0) / (float)T_(108);
            int k = key();
            if (k == KEY_ENTER || k == ' ') f = (float)t->frames;
            tape_show(t, f, &s_sim);
            if (s_sim.ball != last) { if (s_sim.ball == B_KICK) snd_sfx(SFX_KICK); else if (s_sim.ball == B_AIR) snd_sfx(SFX_THROW); else if (s_sim.ball == B_HELD && last != B_HELD) snd_sfx(SFX_CATCH); last = s_sim.ball; }
            if (s_sim.over && !over) { over = 1; if (s_sim.res.kind == R_TACKLE || s_sim.res.kind == R_SAFETY) snd_sfx(SFX_HIT); snd_sfx(SFX_WHISTLE); }
            field_frame(&t->g, &s_sim, 0, 0, s_sim.over && s_sim.res.kind == R_TD); scr_flush(); term_pace_sent();
            if (f >= (float)t->frames) break;
            pace(54);
        }
    } else { ui_forget(); scr_clear(ATTR(GRAY, BLACK)); }
    if (term_online()) result(&g, &t->r);
}

/* ------------------------------------------------------------------ */
/*  The numbers                                                        */
/* ------------------------------------------------------------------ */
void match_stats(const Game *g)
{
    static const char *const L[] = { "First downs", "Runs - yards", "Passes caught - thrown", "Passing yards", "Times sacked", "Turnovers", "Third downs made", "Penalties - yards", "Time with the ball" };
    char b[3][40];
    int i, s, y;
    ui_page(" THE NUMBERS ");
    for (s = 0; s < 2; s++) { snprintf(b[0], 40, "%s %d", g_team[g->team[s]].name, g->score[s]); scr_put(s ? 58 : 38, 3, b[0], ATTR(YELLOW, BLACK)); }
    for (i = 0; i < 9; i++) {
        for (s = 0; s < 2; s++) {
            const SideStats *t = &g->st[s]; char *o = b[s];
            if (i == 0) snprintf(o, 40, "%d", t->firsts); else if (i == 1) snprintf(o, 40, "%d - %d", t->runs, t->runyards); else if (i == 2) snprintf(o, 40, "%d - %d", t->comp, t->att); else if (i == 3) snprintf(o, 40, "%d", t->passyards);
            else if (i == 4) snprintf(o, 40, "%d", t->sacks); else if (i == 5) snprintf(o, 40, "%d", t->turnovers); else if (i == 6) snprintf(o, 40, "%d of %d", t->thirdmade, t->third); else if (i == 7) snprintf(o, 40, "%d - %d", t->flags, t->flagyards); else snprintf(o, 40, "%d:%02d", t->secs / 60, t->secs % 60);
        }
        scr_put(8, 5 + i, L[i], ATTR(GRAY, BLACK)); scr_put(38, 5 + i, b[0], ATTR(WHITE, BLACK)); scr_put(58, 5 + i, b[1], ATTR(WHITE, BLACK));
    }
    scr_put(8, 15, "Scoring", ATTR(LCYAN, BLACK));
    for (i = g->lines > 7 ? g->lines - 7 : 0, y = 16; i < g->lines; i++, y++) { const ScoreLine *l = &g->line[i]; char w[16]; if (l->quarter > 4) snprintf(w, sizeof w, "OT"); else snprintf(w, sizeof w, "Q%d %d:%02d", l->quarter, l->clock / 60 % 10, l->clock % 60); scr_printf(8, y, ATTR(GRAY, BLACK), "%-8s %s  %s", w, g_team[g->team[l->side]].code, l->how); }
    if (!g->lines) scr_put(8, 16, "Nobody yet.", ATTR(GRAY, BLACK));
    ui_footer("~Enter back"); scr_flush(); ui_key(IDLE_MS);
}

/* ------------------------------------------------------------------ */
/*  The game                                                           */
/* ------------------------------------------------------------------ */
int match_play(Game *g, int music, int (*save_it)(void))
{
    Report r;
    s_save = save_it; s_auto = 0; s_lost = 0; snd_music(music);
    if (g->snapped) { game_finish_snapped(g, &r); save(g); }                                       /* the line dropped in the middle of a play */
    while (g->state != G_OVER && term_online() && !s_lost) {
        int mine = g->poss == 0, off, def, hands;
        if (g->state == G_KICKOFF) { off = mine ? P_KICKOFF : game_cpu_offense(g); def = D_BASE; if (mine && !s_auto && g->quarter >= 4 && g->score[0] < g->score[1]) { ui_page(" KICKOFF "); match_scoreboard(g); scr_center(10, "Kick it deep, or try to get it right back?", ATTR(WHITE, BLACK)); ui_footer("~Deep   ~Onside kick"); scr_flush(); if (ui_key(IDLE_MS) == 'O') off = P_ONSIDE; } }
        else {
            int c = s_auto ? game_advice(g) : ask_play(g, mine);
            if (c == ASK_GONE || c == ASK_LEAVE) { save(g); return 0; }
            off = mine ? c : game_cpu_offense(g); def = mine ? game_cpu_defense(g) : c;
        }
        if (!mine) { g->tempo = g->quarter == 4 && g->score[1] < g->score[0] && g->clock < 120 ? T_HURRY : g->quarter == 4 && g->score[1] > g->score[0] ? T_MILK : T_NORMAL; }
        hands = s_auto ? 0 : mine ? 1 : 2;
        if (!game_snap(g, &s_sim, off, def, hands, &r)) { save(g); result(g, &r); continue; }
        save(g); if (s_lost) break;                         /* from here on the play counts, whatever happens to the line */
        if (!live(g, &s_sim, hands)) return 0;
        if (hands == 0 && s_auto && s_key == 'A') s_auto = 0;
        while (!s_sim.over) sim_step(&s_sim, NULL);
        game_result(g, &s_sim, &r); save(g); if (s_lost) break;
        result(g, &r);
        if (s_auto) { int k = ui_poll(); if (k == KEY_NONE) k = s_key; if (k != KEY_NONE && k) s_auto = 0; }
        if (r.half || (r.quarter_end && !r.over)) { s_auto = 0; match_stats(g); }
    }
    return g->state == G_OVER && !s_lost && term_online();
}
