/* ANetGridiron -- coach against coach.  See versus.h.
 *
 * The door of the one who was waiting (side 0, "home") plays each play out and
 * sends the tape (tape.h) with the whole game in it: whoever loses the line
 * goes on from the last one.  Requests go out from a thread, one at a time. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "versus.h"
#include "chat.h"
#include "hot.h"
#include "match.h"
#include "office.h"
#include "prefs.h"
#include "scorehub.h"
#include "sha256.h"
#include "snd.h"
#include "stage.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef CRITICAL_SECTION Mutex;
#define M_INIT(m) InitializeCriticalSection(&(m))
#define M_LOCK(m) EnterCriticalSection(&(m))
#define M_UNLOCK(m) LeaveCriticalSection(&(m))
#else
#include <pthread.h>
typedef pthread_mutex_t Mutex;
#define M_INIT(m) pthread_mutex_init(&(m), NULL)
#define M_LOCK(m) pthread_mutex_lock(&(m))
#define M_UNLOCK(m) pthread_mutex_unlock(&(m))
#endif
#define PICK_SECS 25
#define DUEL_QUARTER 90
#define OFFS 8
#define DEFS 5
#define TIMEOUT_BIT 64
static const int OFF_OF[OFFS] = { P_DIVE, P_SWEEP, P_DRAW, P_SLANTS, P_SCREEN, P_CROSS, P_VERTS, P_PAPOST }, DEF_OF[DEFS] = { D_BASE, D_COVER3, D_MAN, D_LBBLITZ, D_STACK };        /* as in tools/scenes.py */

/* ------------------------------------------------------------------ */
/*  The line to the hub                                                */
/* ------------------------------------------------------------------ */
static Mutex s_mu;
static int s_ready, s_busy, s_have;                         /* a request is out; its answer is here */
static char *s_body, *s_reply;
static long s_status;
static HubCfg s_cfg;
static char s_url[300], s_session[33], s_caller[65];
static long long s_seq;
#ifdef _WIN32
static DWORD WINAPI errand(LPVOID arg)
#else
static void *errand(void *arg)
#endif
{
    char sig[65], *r;
    long st = 0;
    (void)arg;
    hmac_hex(s_cfg.secret, s_body, strlen(s_body), sig);
    r = hub_http(s_url, s_body, sig, &st);
    M_LOCK(s_mu); s_reply = r; s_status = st; s_have = 1; M_UNLOCK(s_mu);
    return 0;
}
static int line_open(void)
{
    char seed[160];
    if (!s_ready) { M_INIT(s_mu); s_ready = 1; }
    if (s_busy) return s_url[0] != 0;
    s_url[0] = 0;
    if (!hub_load_cfg(&s_cfg) || strlen(s_cfg.secret) < 32) return 0;
    if (s_cfg.match_url[0]) snprintf(s_url, sizeof s_url, "%s", s_cfg.match_url);
    else if (strstr(s_cfg.url, "://scores.a-net.online")) snprintf(s_url, sizeof s_url, "https://chat.a-net.online/v1/match");
    else snprintf(s_url, sizeof s_url, "%s/v1/match", s_cfg.url);
    if (strncmp(s_url, "https://", 8) && strncmp(s_url, "http://127.0.0.1:", 17) && strncmp(s_url, "http://localhost:", 17)) { s_url[0] = 0; return 0; }
    snprintf(seed, sizeof seed, "anetgridiron-caller|%s", g_name); hmac_hex(s_cfg.secret, seed, strlen(seed), s_caller);
    chat_random_hex(s_session, 32, g_name);
    return 1;
}
/* rest: more of the JSON, from its comma on */
static int ask(const char *op, const char *rest)
{
    char bbs[140];
    size_t n = strlen(rest) + 500;
    if (s_busy || !hub_json_escape(s_cfg.bbs, bbs, sizeof bbs)) return 0;
    free(s_body);
    if (!(s_body = malloc(n))) return 0;
    snprintf(s_body, n, "{\"bbs\":\"%s\",\"game\":\"%s\",\"session\":\"%s\",\"op\":\"%s\",\"seq\":%lld,\"timestamp\":%lld%s}", bbs, HUB_GAME, s_session, op, ++s_seq, (long long)time(NULL), rest);
    s_busy = 1; s_have = 0;
#ifdef _WIN32
    { HANDLE h = CreateThread(NULL, 0, errand, NULL, 0, NULL); if (!h) { s_busy = 0; return 0; } CloseHandle(h); }
#else
    { pthread_t t; if (pthread_create(&t, NULL, errand, NULL)) { s_busy = 0; return 0; } pthread_detach(t); }
#endif
    return 1;
}
static int answered(char **reply, long *status)             /* 1: the answer to the last ask(); the caller frees it */
{
    int h;
    if (!s_busy) return 0;
    M_LOCK(s_mu); h = s_have; if (h) { *reply = s_reply; *status = s_status; s_reply = NULL; s_have = 0; } M_UNLOCK(s_mu);
    if (h) s_busy = 0;
    return h;
}
static long num(const char *r, const char *key, long other) { long long v; return r && hub_json_num(r, key, &v) ? (long)v : other; }
static void str(const char *r, const char *key, char *out, size_t n) { if (!r || !hub_json_str(r, key, out, n)) out[0] = 0; }
static void leave_hub(const char *rest)                     /* the last word: waits a moment, no longer */
{
    char *r; long st; int i;
    for (i = 0; s_busy && i < 60; i++) { if (answered(&r, &st)) free(r); else term_sleep(50); }
    if (!ask("leave", rest)) return;
    for (i = 0; i < 60; i++) { if (answered(&r, &st)) { free(r); return; } term_sleep(50); }
}

/* ------------------------------------------------------------------ */
/*  A match                                                            */
/* ------------------------------------------------------------------ */
static struct {
    char id[40], rival[40], bbs[70];
    int  side, turn, on;                                    /* turn: of the play now being picked */
    int  pick, sent, in, both[2], have_both, idle, won, counted, said, news;
    char state[12], yell[80];                               /* a line of ours on its way */
    char talk[3][90];
    int  want_play, result_due, result_sent, fails;
    char *play_out, *play_in;                               /* a tape to send; one that came */
    int  play_turn, score[2];
    uint64_t next;
} M;
static Tape s_tape;
static int  M_kind;                                         /* what's out: 1 pick, 2 play, 3 yell, 4 result, 0 poll */
static void heard(const char *line)
{
    int mine = line[0] == '*';
    memmove(M.talk[0], M.talk[1], 2 * sizeof M.talk[0]);
    snprintf(M.talk[2], sizeof M.talk[2], "%s: %.70s", mine ? "You" : M.rival, line + 1); M.news = 1;
    if (!mine) snd_sfx(SFX_TICK);
}
static void take(const char *r, long st)
{
    int i, was = M.in, k;
    char key[8], l[90];
    if (st == 410 || st == 409) { snprintf(M.state, sizeof M.state, "lost"); M.on = 0; return; }
    if (st != 200 || !r) { M.fails++; M.next = term_now() + 1500; M.news = 1; if (M.fails > 40) { snprintf(M.state, sizeof M.state, "lost"); M.on = 0; } return; }
    M.fails = 0;
    if (M_kind == 1) M.sent = 1; else if (M_kind == 2) { free(M.play_out); M.play_out = NULL; } else if (M_kind == 3) M.yell[0] = 0; else if (M_kind == 4) M.result_sent = 1;
    str(r, "state", M.state, sizeof M.state); M.idle = (int)num(r, "idle", 0); M.won = (int)num(r, "won", -1); M.counted = (int)num(r, "counted", 0);
    k = (int)num(r, "said", M.said);
    if (k > M.said) { for (i = 0; i < 6; i++) { snprintf(key, sizeof key, "say%d", i); str(r, key, l, sizeof l); if (l[0]) heard(l); } M.said = k; }
    if (M_kind != 2) {
        M.in = (int)num(r, "in", 0); if (M.in != was) M.news = 1;
        M.both[0] = (int)num(r, "pick0", -1); M.both[1] = (int)num(r, "pick1", -1); M.have_both = M.both[0] >= 0 && M.both[1] >= 0;
    }
    if (M.want_play && num(r, "playturn", -1) >= M.play_turn && !M.play_in) {
        size_t n = strlen(r) + 1; M.play_in = malloc(n);
        if (M.play_in && !hub_json_str(r, "play", M.play_in, n)) { free(M.play_in); M.play_in = NULL; }
        M.play_turn = (int)num(r, "playturn", M.play_turn);
    }
    if (strcmp(M.state, "on")) M.on = 0;
}
static void pump(void)                                      /* called often, all through the match */
{
    char *r, b[400], e[170];
    long st;
    if (answered(&r, &st)) { take(r, st); free(r); }
    if (s_busy || (!M.on && !M.result_due) || term_now() < M.next) return;
    if (M.play_out) {
        size_t n = strlen(M.play_out) + 200; char *big = malloc(n);
        if (!big) return;
        snprintf(big, n, ",\"match\":\"%s\",\"turn\":%d,\"score\":[%d,%d],\"data\":\"%s\"", M.id, M.turn, M.score[0], M.score[1], M.play_out); M_kind = 2; ask("play", big); free(big);
    } else if (M.pick >= 0 && !M.sent) { snprintf(b, sizeof b, ",\"match\":\"%s\",\"turn\":%d,\"said\":%d,\"pick\":%d", M.id, M.turn, M.said, M.pick); M_kind = 1; ask("pick", b); }
    else if (M.yell[0] && hub_json_escape(M.yell, e, sizeof e)) { snprintf(b, sizeof b, ",\"match\":\"%s\",\"turn\":%d,\"said\":%d,\"text\":\"%s\"", M.id, M.turn, M.said, e); M_kind = 3; ask("say", b); }
    else if (M.result_due && !M.result_sent) { snprintf(b, sizeof b, ",\"match\":\"%s\",\"turn\":%d,\"said\":%d,\"score\":[%d,%d]", M.id, M.turn, M.said, M.score[0], M.score[1]); M_kind = 4; ask("result", b); }
    else if (M.on) {
        snprintf(b, sizeof b, ",\"match\":\"%s\",\"turn\":%d,\"said\":%d,\"need\":\"%s\"", M.id, M.want_play ? M.play_turn : M.turn, M.said, M.want_play && !M.play_in ? "play" : M.sent && !M.side ? "picks" : "none"); M_kind = 0; ask("poll", b);
        M.next = term_now() + (M.pick >= 0 || M.want_play ? 150 : 600);
    }
}

/* ---- picking ---- */
static int s_over;
static void hover(void) { int k = hot_at(g_mouse_x, g_mouse_y); if (k >= 500 && k < 500 + OFFS) s_over = k - 500; }
static void card(int i, int on, int offense)
{
    char b[24];
    snprintf(b, sizeof b, " %-18.18s", (offense ? g_off_play[OFF_OF[i]] : g_def_play[DEF_OF[i]]).name);
    st_back(i % 4 * 160, i / 4 * 96 + 32, 156, 80);
    if (on) st_put(HD_CARD, i % 4 * 160 + 4 - (st_hd() ? 0 : 4), i / 4 * 96 + 32 + (st_hd() ? 1 : 0));
    ui_word(i % 4 * 20 + 1, 8 + i / 4 * 6, b, 19, 0, on);
}
static int nearest(int play, int offense) { int i; if (offense && play >= OFF_PLAYS) return play; for (i = 0; i < (offense ? OFFS : DEFS); i++) if ((offense ? OFF_OF : DEF_OF)[i] == play) return play; return !offense ? D_BASE : g_off_play[play].run ? P_DIVE : P_SLANTS; }
static const char *pick_name(int p, int offense) { return (offense ? g_off_play : g_def_play)[p & 63].name; }
static int certain(void)                                    /* leave in the middle? */
{
    int k;
    ui_page(" LEAVE "); scr_center(10, "If you leave now, the game goes to the other coach. Leave?", ATTR(WHITE, BLACK)); ui_footer(term_pad_here() ? "~A yes   ~B no" : "~Yes   ~No"); scr_flush();
    term_pad_ask(1); k = ui_key(15000); term_pad_ask(0);
    return k == 'Y';
}
/* Until both are in (home), or the tape is here (away).  0: it's over, or the caller is gone. */
static int pick(const Game *g, const char *last)
{
    static const struct { int key, play; const char *text; } X[] = { { 'F', P_FIELDGOAL, "~Field goal" }, { 'P', P_PUNT, "~Punt" }, { 'K', P_KNEEL, "~Kneel" }, { 'S', P_SPIKE, "~Spike" } };
    static int at[2] = { 3, 0 };
    int offense = g->poss == 0, n = offense ? OFFS : DEFS, sel = at[offense ? 0 : 1], fresh = 1, dirty = 1, was = -1, timeout = 0, typing = 0, shown = -1, i, k;
    char say[71] = "", b[120];
    uint64_t t0 = term_now();
    if (sel >= n) sel = 0;
    M.pick = -1; M.sent = M.in = M.have_both = 0; M.want_play = M.side; M.play_turn = M.turn; s_over = -1;
    if (g->state == G_KICKOFF) { t0 = 0; M.pick = 0; M.sent = 1; if (!M.side) return 1; }
    while (term_online() && M.on) {
        int left = PICK_SECS - (int)((term_now() - t0) / 1000);
        if (M.pick < 0 && left <= 0) { M.pick = nearest(game_advice(g), offense); if (offense && !game_legal(g, M.pick)) M.pick = P_DIVE; dirty = 1; typing = 0; snd_sfx(SFX_BAD); }
        if (M.side ? M.play_in != NULL : M.have_both) return 1;
        if (fresh) {
            ui_forget();
            if (g->state == G_KICKOFF) scr_clear(ATTR(GRAY, BLACK));
            else { st_picture_at(offense ? PIC_DUEL_OFFENSE : PIC_DUEL_DEFENSE, 3); for (i = 0; i < n; i++) { card(i, i == sel, offense); hot_area(i % 4 * 20 + 1, 3 + i / 4 * 6, 19, 6, 500 + i); } st_show(); }
            match_scoreboard(g); fresh = 0; dirty = 1; was = -1;
        }
        if (M.news || dirty || (M.pick < 0 && left != shown)) {
            shown = left; M.news = dirty = 0;
            scr_fill(1, 15, 80, 9, ' ', ATTR(GRAY, BLACK));
            if (last[0]) { snprintf(b, sizeof b, "%.78s", last); scr_center(15, b, ATTR(GRAY, BLACK)); }
            for (i = 0; i < 3; i++) if (M.talk[i][0]) scr_printf(3, 16 + i, ATTR(!strncmp(M.talk[i], "You: ", 5) ? CYAN : LCYAN, BLACK), "%.76s", M.talk[i]);
            if (M.fails > 2) snprintf(b, sizeof b, "The line to the match server is down. Trying again...");
            else if (M.idle > 20) snprintf(b, sizeof b, "%s may have lost the line: %d of 120 seconds.", M.rival, M.idle);
            else if (M.pick >= 0) snprintf(b, sizeof b, g->state == G_KICKOFF ? "The kickoff is coming up..." : "You called %s%s. Waiting for %s...", pick_name(M.pick, offense), M.pick & TIMEOUT_BIT ? ", after a time-out" : "", M.rival);
            else snprintf(b, sizeof b, "%s %s   You have %d second%s.", M.rival, M.in ? "is READY." : "is still thinking.", left, left == 1 ? "" : "s");
            scr_center(20, b, ATTR(M.pick >= 0 ? LGREEN : left <= 5 ? LRED : M.in ? YELLOW : WHITE, BLACK));
            if (M.pick < 0) {
                b[0] = 0;
                if (offense) for (i = 0; i < 4; i++) if (game_legal(g, X[i].play)) { strcat(b, X[i].text); strcat(b, "   "); }
                if (g->timeouts[0] && g->running && g->state == G_SCRIMMAGE) strcat(b, timeout ? "~Time-out: yes" : "~Time-out: no");
                ui_line(21, b); scr_center(22, (offense ? g_off_play[OFF_OF[sel]] : g_def_play[DEF_OF[sel]]).hint, ATTR(WHITE, BLACK));
            }
            if (typing) { scr_printf(3, 23, ATTR(YELLOW, BLACK), "Yell: %s_", say); ui_footer("~Enter send   ~Esc never mind"); }
            else ui_footer(M.pick >= 0 ? "~Yell something   ~Quit" : "~Arrows pick   ~Enter call it   ~Coach's tip   ~Yell something   ~Quit");
            (void)was;
        }
        st_show(); scr_flush(); g_ui_hover = hover;
        k = typing ? ui_key_typed(120) : ui_key(120);
        if (s_over >= 0) { if (s_over < n && s_over != sel && M.pick < 0 && !typing) { card(sel, 0, offense); sel = s_over; card(sel, 1, offense); dirty = 1; } s_over = -1; }
        if (k == KEY_NONE) continue;
        if (typing) {
            size_t l = strlen(say);
            dirty = 1;
            if (k == KEY_ESC) typing = 0;
            else if (k == KEY_ENTER) { if (say[0] && !M.yell[0]) snprintf(M.yell, sizeof M.yell, "%s", say); typing = 0; say[0] = 0; }
            else if (k == KEY_BKSP) { if (l) say[l - 1] = 0; }
            else if (k >= 32 && k < 127 && k != '`' && l < 60) { say[l] = (char)k; say[l + 1] = 0; }
            continue;
        }
        if (k == 'Y') { typing = 1; dirty = 1; continue; }
        if (k == 'Q' || k == KEY_ESC) { if (certain()) { snprintf(M.state, sizeof M.state, "left"); M.on = 0; return 0; } fresh = 1; continue; }
        if (M.pick >= 0) continue;
        i = sel;
        if (k == KEY_LEFT) i = sel ? sel - 1 : n - 1; else if (k == KEY_RIGHT) i = (sel + 1) % n;
        else if (k == KEY_UP) i = sel >= 4 ? sel - 4 : sel; else if (k == KEY_DOWN) i = sel + 4 < n ? sel + 4 : sel;
        else if (k == KEY_ENTER || k == ' ' || (k >= 500 && k < 500 + n)) { if (k >= 500) { card(sel, 0, offense); sel = k - 500; card(sel, 1, offense); } at[offense ? 0 : 1] = sel; M.pick = (offense ? OFF_OF : DEF_OF)[sel] | (timeout ? TIMEOUT_BIT : 0); snd_sfx(SFX_SELECT); dirty = 1; }
        else if (k == 'C') { int p = nearest(game_advice(g), offense), j; for (j = 0; j < n; j++) if ((offense ? OFF_OF : DEF_OF)[j] == p) i = j; if (p >= OFF_PLAYS) { M.pick = p; dirty = 1; } }
        else if (k == 'T' && g->timeouts[0] && g->running) { timeout = !timeout; dirty = 1; }
        else if (offense) { int j; for (j = 0; j < 4; j++) if (k == X[j].key && game_legal(g, X[j].play)) { M.pick = X[j].play | (timeout ? TIMEOUT_BIT : 0); snd_sfx(SFX_SELECT); dirty = 1; } }
        if (i != sel) { snd_sfx(SFX_TICK); card(sel, 0, offense); sel = i; card(sel, 1, offense); dirty = 1; }
    }
    return 0;
}
static void home_play(Game *g)                              /* both are in: play it out, and send it before anybody sees it */
{
    int o = g->poss, off, def;
    char h[9];
    chat_random_hex(h, 8, M.id); g->rng ^= (uint32_t)strtoul(h, NULL, 16) | 1u; if (!g->rng) g->rng = 1;
    if (g->state == G_KICKOFF) { off = game_cpu_offense(g); def = D_BASE; }
    else {
        int s;
        off = M.both[o] & 63; def = M.both[!o] & 63;
        for (s = 0; s < 2; s++) if (M.both[s] & TIMEOUT_BIT) game_timeout(g, s);
        if (off >= ALL_PLAYS || !game_legal(g, off)) off = nearest(game_cpu_offense(g), 1);
        if (def >= DEF_PLAYS) def = D_BASE;
        if (off == P_SPIKE && !g->running) off = P_DIVE;
        g->tempo = g->quarter == 4 && g->score[o] < g->score[!o] ? T_HURRY : (g->quarter == 2 || g->quarter == 4) && g->clock < 60 && g->score[o] <= g->score[!o] ? T_HURRY : g->quarter == 4 && g->score[o] > g->score[!o] ? T_MILK : T_NORMAL;
    }
    tape_play(&s_tape, g, off, def);
    s_tape.g.rng = s_tape.after.rng = 1; s_tape.g.seed = s_tape.after.seed = 1;        /* nobody looks ahead */
    M.score[0] = g->score[0]; M.score[1] = g->score[1];
    M.play_out = tape_pack(&s_tape);
}
static void the_end(const Game *g)
{
    char a[110], b[110] = "";
    int won = g->state == G_OVER ? g->score[0] > g->score[1] : !strcmp(M.state, "forfeit") && M.won == M.side;
    if (!term_online()) return;
    if (g->state == G_OVER) snprintf(a, sizeof a, "%s", won ? "YOU WIN!" : "They got you this time.");
    else if (!strcmp(M.state, "forfeit")) snprintf(a, sizeof a, won ? "%s left the game. You win!" : "You were away too long. %s wins.", M.rival);
    else if (!strcmp(M.state, "left")) snprintf(a, sizeof a, "You left the game. %s wins.", M.rival);
    else snprintf(a, sizeof a, "The match server lost this game. It doesn't count for anybody.");
    snprintf(b, sizeof b, "%s %d, %s %d%s", g_team[g->team[0]].name, g->score[0], g_team[g->team[1]].name, g->score[1], M.counted ? ".  It's in the books." : "");
    if (won) { ui_forget(); st_picture(PIC_TROPHY); st_show(); snd_music(MUS_BOWL); snd_sfx(SFX_FANFARE); scr_center(19, a, ATTR(YELLOW, BLACK)); scr_center(21, b, ATTR(WHITE, BLACK)); }
    else { ui_page(" FINAL "); snd_sfx(SFX_GROAN); scr_center(9, a, ATTR(YELLOW, BLACK)); scr_center(11, b, ATTR(WHITE, BLACK)); }
    ui_footer("~Enter"); scr_flush(); ui_key(IDLE_MS);
    if (g->state == G_OVER) match_stats(g);
}
static void play(const char *r)                             /* r: the hub's word on who it is */
{
    static Game g, view;                                    /* from the home side; from ours */
    char last[140] = "";
    int t0 = (int)num(r, "team0", 0), t1 = (int)num(r, "team1", 1), same, k;
    memset(&M, 0, sizeof M); M.pick = -1; M.won = -1; M.on = 1; snprintf(M.state, sizeof M.state, "on");
    str(r, "match", M.id, sizeof M.id); str(r, "player", M.rival, sizeof M.rival); str(r, "bbs", M.bbs, sizeof M.bbs); M.side = num(r, "side", 0) != 0; M.turn = (int)num(r, "turn", 0);
    if (t0 < 0 || t0 >= TEAMS) t0 = 0;
    if (t1 < 0 || t1 >= TEAMS) t1 = 1;
    same = t1 == t0;
    if (same) t1 = (t0 + 1) % TEAMS;                    /* two of the same would be a mess: the visitors change */
    game_new(&g, t0, t1, 1, 1, (uint32_t)num(r, "seed", 1)); g.even = 1; g.qsecs = g.clock = DUEL_QUARTER;
    g_ui_beat = pump; snd_music(MUS_GAME); snd_sfx(SFX_FANFARE);
    ui_page(" KICKOFF ");
    scr_center(8, M.side ? "You're the visitors" : "You're the home team", ATTR(GRAY, BLACK)); scr_printf(20, 10, ATTR(YELLOW, BLACK), "You, with the %s %s", g_team[M.side ? t1 : t0].city, g_team[M.side ? t1 : t0].name); scr_center(11, "against", ATTR(GRAY, BLACK));
    scr_printf(20, 12, ATTR(YELLOW, BLACK), "%.32s, with the %s %s", M.rival, g_team[M.side ? t0 : t1].city, g_team[M.side ? t0 : t1].name); scr_printf(20, 13, ATTR(CYAN, BLACK), "of %.50s", M.bbs);
    scr_center(16, "Both of you call a play. When both are in, it runs.", ATTR(WHITE, BLACK));
    if (same && !M.turn) scr_center(18, M.side ? "You both had the same team, so you take this one today." : "You both had the same team, so the visitors took another.", ATTR(GRAY, BLACK));
    if (M.turn > 0) {                                       /* back in the middle of it */
        scr_center(18, "Picking up where you left off...", ATTR(LGREEN, BLACK)); scr_flush(); M.want_play = 1; M.play_turn = M.turn - 1;
        for (k = 0; k < 100 && !M.play_in && M.on && term_online(); k++) ui_key(100);
        if (M.play_in && tape_unpack(&s_tape, M.play_in)) { g = s_tape.after; M.turn = M.play_turn + 1; }
        else if (M.on) { M.on = 0; snprintf(M.state, sizeof M.state, "lost"); }
        free(M.play_in); M.play_in = NULL; M.want_play = 0;
    }
    ui_footer("~Enter"); scr_flush(); ui_key(4000);
    while (term_online()) {
        s_tape.g = s_tape.after = g; view = g; if (M.side) { tape_flip(&s_tape); view = s_tape.after; }
        if (g.state == G_OVER || !M.on) break;
        if (!pick(&view, last)) break;
        if (!M.side) { home_play(&g); M.have_both = 0; for (k = 0; k < 400 && M.play_out && M.on && term_online(); k++) ui_key(50); if (!M.on) break; }      /* it counts once the hub has it */
        else {
            int ok = tape_unpack(&s_tape, M.play_in);
            free(M.play_in); M.play_in = NULL; M.want_play = 0;
            if (!ok || s_tape.g.team[0] != t0 || s_tape.g.team[1] != t1) { snprintf(M.state, sizeof M.state, "lost"); break; }
            g = s_tape.after; M.turn = M.play_turn; M.score[0] = g.score[0]; M.score[1] = g.score[1];
        }
        M.turn++; M.pick = -1; M.sent = 0; M.in = 0;
        if (M.side) tape_flip(&s_tape);
        snprintf(last, sizeof last, "%s%s%s", s_tape.r.flag, s_tape.r.flag[0] ? " " : "", s_tape.r.text);
        match_tape(&s_tape);
    }
    if (g.state == G_OVER) { M.result_due = 1; for (k = 0; k < 200 && term_online() && !(M.result_sent && !M.on); k++) ui_key(50); M.result_due = M.result_sent ? 0 : M.result_due; }
    if (term_online() && !strcmp(M.state, "left")) { char b[80]; g_ui_beat = NULL; snprintf(b, sizeof b, ",\"match\":\"%s\"", M.id); leave_hub(b); }
    M.on = M.result_due = 0; g_ui_beat = NULL; free(M.play_out); M.play_out = NULL; free(M.play_in); M.play_in = NULL;
    the_end(&view); snd_music(MUS_MENU);
}

/* ------------------------------------------------------------------ */
/*  Who's around                                                       */
/* ------------------------------------------------------------------ */
static char *fetch(const char *op, const char *rest, long *st)            /* and wait for it */
{
    char *r = NULL;
    int i;
    *st = 0;
    for (i = 0; s_busy && i < 250; i++) { if (answered(&r, st)) { free(r); r = NULL; } else ui_key(100); }
    if (!ask(op, rest)) return NULL;
    for (i = 0; i < 250 && term_online(); i++) { if (answered(&r, st)) return r; ui_key(100); }
    return NULL;
}
static void board(void)
{
    long st;
    char *r, k[12], p[40], b[70];
    int i, n;
    ui_page(" COACH AGAINST COACH "); scr_center(10, "One moment...", ATTR(GRAY, BLACK)); scr_flush();
    r = fetch("board", "", &st); n = (int)num(r, "board", 0);
    ui_page(" COACH AGAINST COACH "); scr_put(8, 4, "    Coach             BBS                               Won  Lost  Tied", ATTR(LCYAN, BLACK));
    for (i = 0; i < n && i < 13; i++) {
        snprintf(k, sizeof k, "b%dplayer", i); str(r, k, p, sizeof p); snprintf(k, sizeof k, "b%dbbs", i); str(r, k, b, sizeof b);
        scr_printf(8, 6 + i, ATTR(!strcmp(p, g_name) ? YELLOW : WHITE, BLACK), "%2d  %-17.17s %-32.32s", i + 1, p, b);
        snprintf(k, sizeof k, "b%dwon", i); scr_printf(64, 6 + i, ATTR(LGREEN, BLACK), "%3ld", num(r, k, 0)); snprintf(k, sizeof k, "b%dlost", i); scr_printf(69, 6 + i, ATTR(GRAY, BLACK), "%4ld", num(r, k, 0)); snprintf(k, sizeof k, "b%dtied", i); scr_printf(75, 6 + i, ATTR(GRAY, BLACK), "%4ld", num(r, k, 0));
    }
    if (!n) scr_center(9, st == 200 ? "Nobody has finished a game yet. Be the first!" : "The match server isn't answering.", ATTR(GRAY, BLACK));
    free(r); ui_footer("~Enter back"); scr_flush(); ui_key(IDLE_MS);
}
static int gone_wrong(long st)
{
    ui_page(" COACH AGAINST COACH ");
    scr_center(10, st == 403 ? "The match server doesn't know this BBS." : st == 404 ? "The hub has no match server yet." : "The match server isn't answering right now.", ATTR(WHITE, BLACK));
    scr_center(12, "The sysop can check hub/sync.json, or ask the hub's sysop.", ATTR(GRAY, BLACK)); ui_footer("~Enter"); scr_flush(); ui_key(IDLE_MS);
    return 0;
}
static int s_look = -1, s_look_mine;                         /* what the front page shows */
static uint64_t s_look_next;
int versus_look(char *who, size_t n, char *bbs, size_t m, int *mine)
{
    static int tried, open;
    static char s_who[40], s_bbs[70];
    char *r, rest[400], name[80], id[40];
    long st;
    if (!tried) { tried = 1; open = line_open() && hub_json_escape(g_name, name, sizeof name); }
    if (!open) return -1;
    if (answered(&r, &st)) {
        s_look_next = term_now() + (st == 200 ? 15000 : st ? 300000 : 60000);          /* refused: hardly ask again */
        if (st == 200 && r) {
            str(r, "match", id, sizeof id); s_look_mine = id[0] ? 2 : 0; s_look = id[0] ? 1 : (int)num(r, "waiting", 0);
            str(r, id[0] ? "player" : "w0player", s_who, sizeof s_who); str(r, id[0] ? "bbs" : "w0bbs", s_bbs, sizeof s_bbs);
        } else s_look = s_look_mine = 0;
        free(r);
    }
    if (!s_busy && term_now() >= s_look_next && hub_json_escape(g_name, name, sizeof name)) {
        snprintf(rest, sizeof rest, ",\"player\":\"%.64s\",\"caller\":\"%s\",\"team\":%d,\"ver\":%d", name, s_caller, g_coach.team < 0 ? 0 : g_coach.team, TAPE_VER);
        ask("enter", rest); s_look_next = term_now() + 15000;
    }
    snprintf(who, n, "%s", s_who); snprintf(bbs, m, "%s", s_bbs); *mine = s_look_mine;
    return s_look;
}
void versus_done(void) { char *r; long st; int i; for (i = 0; s_busy && i < 60; i++) { if (answered(&r, &st)) free(r); else term_sleep(50); } }
void office_versus(void)
{
    char rest[400], name[80], *r = NULL, id[12][20], who[12][40], from[12][70];
    int team = g_coach.team < 0 ? 0 : g_coach.team, teams[12], n = 0, sel = 0, on = 0, fresh = 1, dirty = 1, k, i, join = -1, taken = 0;
    long st = 0;
    uint64_t next = 0, since = term_now();
    if (!line_open()) { ui_page(" COACH AGAINST COACH "); scr_center(10, "Games against other callers need the A-Net hub.", ATTR(WHITE, BLACK)); scr_center(12, "The sysop can join it: anetgridiron -hub enroll \"Your BBS Name\"", ATTR(GRAY, BLACK)); ui_footer("~Enter"); scr_flush(); ui_key(IDLE_MS); return; }
    if (!hub_json_escape(g_name, name, sizeof name)) return;
    ui_page(" COACH AGAINST COACH "); scr_center(10, "Finding the other coaches...", ATTR(GRAY, BLACK)); scr_flush();
    snprintf(rest, sizeof rest, ",\"player\":\"%.64s\",\"caller\":\"%s\",\"team\":%d,\"ver\":%d", name, s_caller, team, TAPE_VER);
    r = fetch("enter", rest, &st);
    if (st != 200) { free(r); if (term_online()) gone_wrong(st); return; }
    while (term_online()) {
        if (r) {                                            /* news */
            char key[12], m[40];
            str(r, "match", m, sizeof m);
            if (m[0]) { play(r); free(r); r = NULL; on = 0; fresh = 1; next = 0; join = -1; since = term_now(); if (!term_online()) return; snprintf(rest, sizeof rest, ",\"player\":\"%.64s\",\"caller\":\"%s\",\"team\":%d,\"ver\":%d", name, s_caller, team, TAPE_VER); r = fetch("enter", rest, &st); if (r && st == 200) continue; free(r); gone_wrong(st); return; }
            taken = (int)num(r, "taken", 0); k = (int)num(r, "waiting", 0); if (k > 12) k = 12;
            if (k > n && n >= 0 && !fresh) snd_sfx(SFX_WHISTLE);
            for (n = k, i = 0; i < n; i++) {
                snprintf(key, sizeof key, "w%did", i); str(r, key, id[i], sizeof id[i]); snprintf(key, sizeof key, "w%dplayer", i); str(r, key, who[i], sizeof who[i]); snprintf(key, sizeof key, "w%dbbs", i); str(r, key, from[i], sizeof from[i]);
                snprintf(key, sizeof key, "w%dteam", i); teams[i] = (int)num(r, key, 0); if (teams[i] < 0 || teams[i] >= TEAMS) teams[i] = 0;
            }
            if (sel >= n) sel = n ? n - 1 : 0;
            free(r); r = NULL; dirty = 1;
        }
        if (!s_busy && term_now() >= next) {
            if (join >= 0) { snprintf(rest, sizeof rest, ",\"with\":\"%s\",\"team\":%d", id[join], team); ask("join", rest); join = -1; }
            else { snprintf(rest, sizeof rest, ",\"on\":%d,\"team\":%d", on, team); ask("offer", rest); }
            next = term_now() + (on ? 200 : 2000);
        }
        if (fresh) { ui_page(" COACH AGAINST COACH "); fresh = 0; dirty = 1; }
        if (dirty) {
            char b[90];
            hot_clear(); scr_fill(2, 2, 78, 21, ' ', ATTR(GRAY, BLACK));
            scr_center(3, "Play a caller on any A-Net BBS. You both call plays in secret,", ATTR(WHITE, BLACK)); scr_center(4, "and when both are in, the play runs on both screens.", ATTR(WHITE, BLACK));
            scr_put(6, 6, "Waiting for a game", ATTR(LCYAN, BLACK));
            for (i = 0; i < n; i++) { snprintf(b, sizeof b, " %-18.18s %-30.30s %-14s ", who[i], from[i], g_team[teams[i]].name); ui_word(6, 7 + i, b, 66, 0, i == sel); hot_area(6, 7 + i, 66, 1, 500 + i); }
            if (!n) scr_put(7, 7, "Nobody right now. Press W and wait: the others will see you.", ATTR(GRAY, BLACK));
            snprintf(b, sizeof b, "Your team: the %s %s", g_team[team].city, g_team[team].name); scr_center(20, b, ATTR(GRAY, BLACK));
            scr_center(21, on ? "You're on the list. The game starts when somebody takes you on." : taken ? "Somebody else was faster. Pick another coach." : "", ATTR(on ? LGREEN : YELLOW, BLACK));
            ui_footer(n ? on ? "~Up/~Down   ~Enter play them   ~Wait: on   ~Team   ~Board   ~Q back" : "~Up/~Down   ~Enter play them   ~Wait for a game   ~Team   ~Board   ~Q back" : on ? "~Wait: on   ~Team   ~Board   ~Q back" : "~Wait for a game   ~Team   ~Board   ~Q back"); dirty = 0;
        }
        scr_flush(); k = ui_key(100);
        if (answered(&r, &st) && st != 200) { free(r); r = NULL; if (st == 409) { snprintf(rest, sizeof rest, ",\"player\":\"%.64s\",\"caller\":\"%s\",\"team\":%d,\"ver\":%d", name, s_caller, team, TAPE_VER); r = fetch("enter", rest, &st); } if (st != 200) { gone_wrong(st); break; } }
        if (k == KEY_NONE) { if (term_now() - since > (uint64_t)IDLE_MS * 3) break; continue; }
        since = term_now();
        if (k == KEY_UP && n) { sel = (sel + n - 1) % n; dirty = 1; } else if (k == KEY_DOWN && n) { sel = (sel + 1) % n; dirty = 1; }
        else if (((k == KEY_ENTER || k == ' ') && n) || (k >= 500 && k < 500 + n)) { if (k >= 500) sel = k - 500; join = sel; next = 0; snd_sfx(SFX_SELECT); dirty = 1; }
        else if (k == 'W') { on = !on; next = 0; dirty = 1; snd_sfx(SFX_SELECT); }
        else if (k == 'T') { int t = office_pick_team(" YOUR TEAM ", team); if (t >= 0) team = t; fresh = 1; next = 0; }
        else if (k == 'B') { board(); fresh = 1; }
        else if (k == 'Q' || k == KEY_ESC) break;
    }
    free(r); leave_hub(""); s_look = -1; s_look_mine = 0; s_look_next = 0;
}
