/* ANetGridiron -- a play on tape.  See tape.h. */
#include "tape.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
static float lim(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int whole(float v, float unit, float base, int top) { return (int)lim((v - base) / unit + .5f, 0, (float)top); }

/* ---- a frame: carrier, target, ball+bits, spare, ball x y z, going to x y, flown; then each man: x y as 12 bits, and bits */
static void put(unsigned char *p, const Sim *s)
{
    int i, bx = whole(s->bx, .05f, -4, 65535), by = whole(s->by, .05f, -10, 65535), tx = whole(s->tx, .05f, -4, 65535), ty = whole(s->ty, .05f, -10, 65535);
    p[0] = (unsigned char)(s->carrier + 1); p[1] = (unsigned char)(s->target + 1);
    p[2] = (unsigned char)(s->ball | (s->thrown ? 4 : 0) | (s->over ? 8 : 0) | (s->res.returned ? 16 : 0) | (s->res.picked ? 32 : 0) | (s->t > 0 ? 64 : 0) | (s->res.side ? 128 : 0));
    p[3] = (unsigned char)s->res.kind;
    p[4] = (unsigned char)bx; p[5] = (unsigned char)(bx >> 8); p[6] = (unsigned char)by; p[7] = (unsigned char)(by >> 8); p[8] = (unsigned char)whole(s->bz, .1f, 0, 255);
    p[9] = (unsigned char)tx; p[10] = (unsigned char)(tx >> 8); p[11] = (unsigned char)ty; p[12] = (unsigned char)(ty >> 8); p[13] = (unsigned char)whole(s->ft, .02f, 0, 255); p[14] = (unsigned char)whole(s->fd, .02f, 0, 255); p[15] = 0;
    for (i = 0, p += 16; i < MEN; i++, p += TAPE_MAN) {
        const Man *m = &s->m[i];
        int x = whole(m->x, .04f, -10, 4095), y = whole(m->y, .04f, -20, 4095);
        p[0] = (unsigned char)x; p[1] = (unsigned char)(x >> 8 | (y & 15) << 4); p[2] = (unsigned char)(y >> 4);
        p[3] = (unsigned char)((m->down > 0) | (m->face > 0) << 1 | (m->hold > 0) << 2 | (m->foe >= 0) << 3 | m->mode << 4);
        p[4] = (unsigned char)whole(hypotf(m->vx, m->vy), .1f, 0, 255);
    }
}
static float at(const unsigned char *a, const unsigned char *b, int k, float f, float unit, float base) { float x = (float)(a[k] | a[k + 1] << 8), y = (float)(b[k] | b[k + 1] << 8); return base + unit * (x + (y - x) * f); }
void tape_show(const Tape *t, float frame, Sim *s)
{
    int n = (int)frame, i;
    float f = frame - (float)n;
    const unsigned char *a, *b;
    memset(s, 0, sizeof *s); s->you = -1; s->off = t->g.off; s->def = t->g.def;
    if (t->frames < 1) return;
    if (n >= t->frames - 1) { n = t->frames - 1; f = 0; }
    a = t->f[n]; b = t->f[n + 1 < t->frames ? n + 1 : n];
    s->los = game_x(&t->g); if (t->g.state == G_TRY) s->los = s->off == P_FIELDGOAL ? 95.f : 108.f;
    s->first = t->g.state == G_SCRIMMAGE ? s->los + (float)t->g.need : 110.f;
    s->carrier = a[0] - 1; s->target = a[1] - 1; s->ball = a[2] & 3; s->thrown = a[2] >> 2 & 1; s->over = a[2] >> 3 & 1; s->res.returned = a[2] >> 4 & 1; s->res.picked = a[2] >> 5 & 1; s->t = a[2] & 64 ? .1f + frame * .1f : 0; s->res.side = a[2] >> 7; s->res.kind = a[3];
    s->bx = at(a, b, 4, f, .05f, -4); s->by = at(a, b, 6, f, .05f, -10); s->bz = .1f * ((float)a[8] + (float)(b[8] - a[8]) * f);
    s->tx = at(a, a, 9, 0, .05f, -4); s->ty = at(a, a, 11, 0, .05f, -10); s->ft = a[13] * .02f; s->fd = a[14] * .02f;
    for (i = 0, a += 16, b += 16; i < MEN; i++, a += TAPE_MAN, b += TAPE_MAN) {
        Man *m = &s->m[i];
        float x0 = (float)(a[0] | (a[1] & 15) << 8), x1 = (float)(b[0] | (b[1] & 15) << 8), y0 = (float)(a[1] >> 4 | a[2] << 4), y1 = (float)(b[1] >> 4 | b[2] << 4), d = hypotf(x1 - x0, y1 - y0), v = a[4] * .1f;
        m->x = -10 + .04f * (x0 + (x1 - x0) * f); m->y = -20 + .04f * (y0 + (y1 - y0) * f);
        if (d > 0) { m->vx = v * (x1 - x0) / d; m->vy = v * (y1 - y0) / d; }
        m->down = a[3] & 1 ? 1.f : 0; m->face = a[3] & 2 ? 1.f : -1.f; m->hold = a[3] & 4 ? 1.f : 0; m->foe = a[3] & 8 ? 0 : -1; m->mode = a[3] >> 4;
    }
}
void tape_play(Tape *t, Game *g, int off, int def)
{
    Sim s;
    int k, rest = 0;
    memset(t, 0, sizeof *t); t->g = *g;
    if (!game_snap(g, &s, off, def, 0, &t->r)) { t->after = *g; return; }
    t->g = *g;                                              /* the clock as it is at the snap */
    for (k = 0; rest < 14; k++) {                           /* and a moment after the whistle */
        if (k % 2 == 0 && t->frames < TAPE_FRAMES) put(t->f[t->frames++], &s);
        if (s.over) rest++;
        sim_step(&s, NULL);
        if (k > 4000) break;
    }
    if (t->frames == TAPE_FRAMES) put(t->f[TAPE_FRAMES - 1], &s);        /* it never ends in the middle */
    game_result(g, &s, &t->r); t->after = *g;
}

/* ---- the other side's view ---- */
#define SWAP(a) do { int t_ = (a)[0]; (a)[0] = (a)[1]; (a)[1] = t_; } while (0)
static void swap(void *a, void *b, size_t n) { unsigned char *x = a, *y = b; while (n--) { unsigned char c = *x; *x++ = *y; *y++ = c; } }
static void flip(Game *g)
{
    int i;
    SWAP(g->team); SWAP(g->score); SWAP(g->timeouts); SWAP(g->ot_had);
    swap(g->q[0], g->q[1], sizeof g->q[0]); swap(g->calls[0], g->calls[1], sizeof g->calls[0]); swap(g->recent[0], g->recent[1], sizeof g->recent[0]);
    swap(g->def_calls[0], g->def_calls[1], sizeof g->def_calls[0]); swap(g->def_recent[0], g->def_recent[1], sizeof g->def_recent[0]);
    swap(&g->st[0], &g->st[1], sizeof g->st[0]); swap(g->man[0], g->man[1], sizeof g->man[0]);
    g->poss = !g->poss; g->opening = !g->opening;
    for (i = 0; i < g->lines; i++) g->line[i].side = !g->line[i].side;
}
void tape_flip(Tape *t) { flip(&t->g); flip(&t->after); if (t->r.side >= 0) t->r.side = !t->r.side; t->r.was = !t->r.was; }

/* ---- as text; all the doors are little-endian with 4-byte ints ---- */
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
#define HEAD (offsetof(Tape, f))
char *tape_pack(const Tape *t)
{
    size_t n = HEAD + (size_t)t->frames * TAPE_FRAME, i, o = 0;
    unsigned char *raw = malloc(n + 3);
    char *out = malloc((n + 2) / 3 * 4 + 1);
    if (!raw || !out) { free(raw); free(out); return NULL; }
    memcpy(raw, t, n); raw[n] = raw[n + 1] = 0;
    for (i = 0; i < n; i += 3) {
        unsigned v = (unsigned)raw[i] << 16 | (unsigned)raw[i + 1] << 8 | raw[i + 2];
        out[o++] = B64[v >> 18]; out[o++] = B64[v >> 12 & 63]; out[o++] = i + 1 < n ? B64[v >> 6 & 63] : '='; out[o++] = i + 2 < n ? B64[v & 63] : '=';
    }
    out[o] = 0; free(raw);
    return out;
}
static int in(int v, int a, int b) { return v >= a && v <= b; }
static void words(char *s, size_t n) { size_t i; s[n - 1] = 0; for (i = 0; s[i]; i++) if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126) s[i] = '?'; }
static int sound(Game *g)                                   /* nothing in it can hurt this door */
{
    int s, i;
    if (!in(g->team[0], 0, TEAMS - 1) || !in(g->team[1], 0, TEAMS - 1) || !in(g->state, G_KICKOFF, G_OVER) || !in(g->quarter, 1, 60) || !in(g->clock, 0, 3600) || !in(g->poss, 0, 1) || !in(g->opening, 0, 1)
        || !in(g->ball, 1, 99) || !in(g->down, 0, 5) || !in(g->need, 0, 99) || !in(g->weather, 0, WEATHERS - 1) || !in(g->tempo, 0, 2) || !in(g->lines, 0, SCORES) || !in(g->off, 0, ALL_PLAYS - 1) || !in(g->def, 0, DEF_PLAYS - 1) || !in(g->wind, -99, 99) || !in(g->qsecs, 30, 900)) return 0;
    for (s = 0; s < 2; s++) {
        if (!in(g->score[s], 0, 999) || !in(g->timeouts[s], 0, 3) || !in(g->ot_had[s], 0, 60)) return 0;
        for (i = 0; i < 6; i++) if (!in(g->recent[s][i], 0, OFF_PLAYS) || !in(g->def_recent[s][i], 0, DEF_PLAYS)) return 0;
        for (i = 0; i < ALL_PLAYS; i++) if (!in(g->calls[s][i], 0, 9999)) return 0;
        for (i = 0; i < DEF_PLAYS; i++) if (!in(g->def_calls[s][i], 0, 9999)) return 0;
    }
    for (i = 0; i < SCORES; i++) { ScoreLine *l = &g->line[i]; if (!in(l->side, 0, 1) || !in(l->clock, 0, 3600) || !in(l->quarter, 0, 60)) return 0; words(l->how, sizeof l->how); }
    { const int *v = (const int *)g->st; for (i = 0; i < (int)(sizeof g->st / sizeof(v[0])); i++) if (!in(v[i], -99999, 99999)) return 0; }
    return 1;
}
int tape_unpack(Tape *t, const char *text)
{
    size_t n = strlen(text), i, o = 0, top = sizeof *t;
    unsigned char *p = (unsigned char *)t;
    int k;
    memset(t, 0, sizeof *t);
    if (n % 4 || n < 8) return 0;
    for (i = 0; i < n; i += 4) {
        unsigned v = 0;
        int pad = 0;
        for (k = 0; k < 4; k++) { const char *q = text[i + (size_t)k] == '=' ? NULL : strchr(B64, text[i + (size_t)k]); if (!q) { if (text[i + (size_t)k] != '=' || i + 4 < n || k < 2) return 0; pad++; v <<= 6; } else { if (pad) return 0; v = v << 6 | (unsigned)(q - B64); } }
        for (k = 0; k < 3 - pad; k++) { if (o >= top) return 0; p[o++] = (unsigned char)(v >> (16 - 8 * k)); }
    }
    if (o < HEAD || !in(t->frames, 0, TAPE_FRAMES) || o != HEAD + (size_t)t->frames * TAPE_FRAME || !sound(&t->g) || !sound(&t->after)) return 0;
    if (!in(t->r.side, -1, 1) || !in(t->r.was, 0, 1) || !in(t->r.points, 0, 8)) return 0;
    words(t->r.text, sizeof t->r.text); words(t->r.flag, sizeof t->r.flag);
    for (k = 0; k < t->frames; k++) if (t->f[k][0] > MEN || t->f[k][1] > TARGETS + 1 || t->f[k][3] > R_DOWNED) return 0;
    return 1;
}
