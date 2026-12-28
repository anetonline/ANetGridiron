/* ANetGridiron -- the field on the screen.  See field.h. */
#include "field.h"
#include "caps.h"
#include "stage.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define CROWD_Y ((FIELD_ROW - 1) * 16)
#define GRASS_Y (CROWD_Y + 32)
#define END_Y   (GRASS_Y + FIELD_TALL)
#define LONG    (120 * YARD_X)
#define WIDE    640
static float s_cam;                                         /* units: the left edge of the screen */
static int s_frames;

/* The caller's side always goes to the right, whoever has the ball. */
int field_right(const Game *g) { return g->poss == 0; }
static float sx(const Game *g, float x) { return (field_right(g) ? x : 120.f - x) * YARD_X; }
static float sy(const Game *g, float y) { return (float)(GRASS_Y + FIELD_TOP_GAP) + (field_right(g) ? y : FIELD_W - y) * YARD_Y; }
static int cam(void) { return st_hd() ? (int)s_cam : (int)(s_cam / 8) * 8; }

/* Without HD a man is a helmet, his number on his jersey, and legs: three rows of
 * text, more than the room he has.  Men in a crowd are shown a little apart, the
 * one with the ball where he is. */
#define LOW 8.f
static float s_ox[MEN], s_oy[MEN], s_px[MEN], s_py[MEN];     /* how far moved, and where shown, in units */
static void spread(const Game *g, const Sim *s, int settle)
{
    float X[MEN], Y[MEN];
    int i, j, n, star = s->carrier >= 0 ? s->carrier : s->target;
    for (i = 0; i < MEN; i++) { X[i] = sx(g, s->m[i].x); Y[i] = sy(g, s->m[i].y); if (settle) s_ox[i] = s_oy[i] = 0; s_ox[i] *= .9f; s_oy[i] *= .9f; }
    for (n = 0; n < (settle ? 120 : 14); n++) for (i = 0; i < MEN; i++) for (j = i + 1; j < MEN; j++) {
        int foes = (i >= 11) != (j >= 11), near = i == star || j == star;
        float w = near ? 3.f * LOW : foes ? 4.5f * LOW : 3.5f * LOW, h = near ? 2.f * LOW : 4.f * LOW, dx, dy, a, b, wi, wj;
        if (s->m[i].down > 0 || s->m[j].down > 0) continue;
        dx = X[j] + s_ox[j] - X[i] - s_ox[i]; dy = Y[j] + s_oy[j] - Y[i] - s_oy[i];
        a = w - fabsf(dx); b = h - fabsf(dy);
        if (a <= 0 || b <= 0) continue;
        wi = i == star ? 0.f : j == star ? 1.f : .5f; wj = 1.f - wi;
        if (foes ? a < b * 1.6f : a < b * .5f) { float k = (fabsf(dx) > 1 ? dx : field_right(g) ? 1.f : -1.f) > 0 ? a * .5f : -a * .5f; s_ox[i] -= k * wi; s_ox[j] += k * wj; }
        else { float k = (fabsf(dy) > 1 ? dy : (i + j) % 2 ? 1.f : -1.f) > 0 ? b * .5f : -b * .5f; s_oy[i] -= k * wi; s_oy[j] += k * wj; }
    }
    for (i = 0; i < MEN; i++) {
        float top = GRASS_Y + 44, low = END_Y - 2, y;
        if (s_ox[i] > 60) s_ox[i] = 60;
        if (s_ox[i] < -60) s_ox[i] = -60;
        y = Y[i] + s_oy[i]; if (y < top && Y[i] >= GRASS_Y + 12) y = top; if (y > low) y = low;
        s_oy[i] = y - Y[i];
        s_px[i] = X[i] + s_ox[i]; s_py[i] = y;
    }
}
static float aim(const Game *g, const Sim *s)
{
    float x = s->ball == B_KICK || s->ball == B_AIR ? s->bx : s->carrier >= 0 ? s->m[s->carrier].x + s->m[s->carrier].vx * .45f : s->bx, c;
    int out = s->res.returned ? -1 : 1;                     /* look ahead, the way he's going */
    c = sx(g, x + (float)out * 6.f) - WIDE / 2;
    return c < -24 ? -24 : c > LONG - WIDE + 24 ? LONG - WIDE + 24 : c;
}
void field_center(const Game *g, const Sim *s) { s_cam = aim(g, s); }
void field_enter(const Game *g)
{
    (void)g;
    st_blank(); st_hole(0, CROWD_Y, WIDE, END_Y - CROWD_Y); s_frames = 0;
}
static int pose_of(const Sim *s, int i);
/* which way he looks: blockers and rushers at each other, the passer downfield */
static int looks(const Sim *s, int i)
{
    const Man *m = &s->m[i];
    if (s->carrier == i && i != QB) return m->face > 0;
    if (i == QB && !s->thrown && s->carrier == QB && s->off < P_KNEEL && m->x < s->los) return 1;
    if (i < 11 && m->mode == M_BLOCK && s->off < P_FIELDGOAL && !s->res.picked) return 1;
    if (i >= 11 && (m->hold > 0 || s->t <= 0) && s->off < P_FIELDGOAL) return 0;
    return m->face > 0;
}
static int light(Color c) { int v[3]; term_rgb_of(c, v); return v[0] * 3 + v[1] * 6 + v[2] > 1500; }
/* the man whose feet are there, facing f; his helmet is dots, put before st_show() */
static void small_man(const Game *g, const Sim *s, int i, int side, int foe, int face, int c, int pass)
{
    int id = HD_PLAYER + (g->team[side] * 2 + foe) * POSES, pose = pose_of(s, i), x = ((int)floorf(s_px[i]) - c) / 8, y = (int)floorf(s_py[i] - 1) / 16, f = face ? 1 : -1, n = team_number(g->team[side], i), lead, k;
    Color hat0 = st_ink_of(id + POSE_STAND, 2, 0), skin0 = st_ink_of(id + POSE_STAND, 4, 1), hat = st_shade(hat0), skin = st_shade(skin0), shirt = st_shade(st_ink_of(id + POSE_STAND, 1, 2)), pants = st_shade(st_ink_of(id + POSE_STAND, 3, 4)), ink;
    static const unsigned char LEGS[4][2] = { { '/', '\\' }, { 222, 221 }, { 179, '\\' }, { 222, 221 } };
    if (s_px[i] - (float)c < 8 || x > 78) return;
    lead = face ? x + 1 : x;                                /* columns x and x+1, from 1 */
    ink = foe ? hat : light(shirt) ? st_shade(TC_RGB(10, 20, 50)) : st_shade(TC_RGB(255, 255, 255));
    if (foe && light(hat)) ink = st_shade(TC_RGB(20, 40, 90));
    if (pose == POSE_DOWN) {
        if (!pass) return;
        st_char(face ? x - 1 : x + 2, y + 1, '=', pants, ST_SEE); st_char(x, y + 1, '0' + n / 10 % 10, ink, shirt); st_char(x + 1, y + 1, '0' + n % 10, ink, shirt); st_char(face ? x + 2 : x - 1, y + 1, 254, hat, ST_SEE);
        return;
    }
    if (!pass) { st_paint((x - 1), y * 2 - 3, hat0); st_paint(x, y * 2 - 3, hat0); st_paint(lead - 1 + f, y * 2 - 3, skin0); return; }
    st_char(x, y, n > 9 ? '0' + n / 10 : ' ', ink, shirt); st_char(x + 1, y, '0' + n % 10, ink, shirt);
    if (pose >= POSE_RUN0 && pose <= POSE_RUN3) { k = pose - POSE_RUN0; st_char(x, y + 1, face || k != 2 ? LEGS[k][0] : '/', pants, ST_SEE); st_char(x + 1, y + 1, face || k != 2 ? LEGS[k][1] : 179, pants, ST_SEE); }
    else { st_char(x, y + 1, 221, pants, ST_SEE); st_char(x + 1, y + 1, 222, pants, ST_SEE); }
    if (pose == POSE_BLOCK) st_char(lead + f, y, '=', skin, ST_SEE);
    if (pose == POSE_THROW || pose == POSE_CATCH) st_char(lead + f, y, face ? '/' : '\\', skin, ST_SEE);
    if (pose == POSE_CHEER) { st_char(x - 1, y, '\\', skin, ST_SEE); st_char(x + 2, y, '/', skin, ST_SEE); }
}
static void number_at(int yards, int x, int y, int snow)
{
    int gap = st_hd() ? 24 : 32, id = HD_DIGIT + (snow ? 6 : 0);
    st_put(id + yards / 10, x - gap + 1, y); st_put(id, x + (st_hd() ? 1 : 8), y);
}
static int pose_of(const Sim *s, int i)
{
    const Man *m = &s->m[i];
    float v = hypotf(m->vx, m->vy);
    if (m->down > 0) return POSE_DOWN;
    if (s->t <= 0) return s->off >= P_PUNT || s->off == P_KNEEL ? POSE_STAND : (i >= LT && i <= DE2) ? POSE_STANCE : POSE_STAND;
    if (s->over && s->res.kind == R_TD && (i >= 11) == s->res.side) return (s_frames / 6 + i) % 2 ? POSE_CHEER : POSE_STAND;
    if (i == QB && s->ball == B_AIR && s->ft < .3f && s->thrown) return POSE_THROW;
    if (s->ball == B_AIR && s->fd - s->ft < .35f && hypotf(m->x - s->tx, m->y - s->ty) < 2.2f) return POSE_CATCH;
    if (m->hold > 0 || (m->foe >= 0 && m->mode == M_BLOCK && v < 3)) return POSE_BLOCK;
    if (v < .8f) return POSE_STAND;
    return POSE_RUN0 + ((int)floorf((m->x + m->y) * .55f + (float)(i * 3)) & 3);
}
void field_frame(const Game *g, const Sim *s, int hands, int tags, int cheer)
{
    int o = g->poss, w = g->weather, i, j, c, x, y, order[MEN], right = field_right(g), snow = w == W_SNOW;
    float to = aim(g, s), d = to - s_cam;
    int home = right ? 0 : 1;                               /* the end zone on the left belongs to side 0 */
    (void)home;
    s_frames++;
    if (st_hd()) s_cam += d * .16f; else if (fabsf(d) > 90 || (fabsf(d) > 20 && s->t <= 0)) s_cam += d * .5f;      /* half blocks: seldom, but well */
    if (!st_hd()) spread(g, s, s_frames == 1);
    c = cam();
    st_clip(CROWD_Y, END_Y);
    if (!st_hd()) st_fill(0, CROWD_Y, WIDE, END_Y - CROWD_Y, snow ? TC_RGB(170, 184, 198) : TC_RGB(28, 60, 34));
    x = -((c / 2 % 160 + 160) % 160);
    if (!st_hd()) x = x / 8 * 8;
    for (; x < WIDE; x += 160) st_tile(HD_CROWD + (cheer && s_frames / 4 % 2), x, CROWD_Y, CROWD_Y, GRASS_Y);
    for (i = -1; i <= 12; i++) {                            /* the grass */
        x = i * 120 - c;
        if (x >= WIDE || x + 120 <= 0) continue;
        st_tile(HD_FIELD + w, x, GRASS_Y, GRASS_Y, END_Y);
        if (i == 0 || i == 11) {
            int t = g->team[i == 0 ? 0 : 1];
            for (y = GRASS_Y + FIELD_TOP_GAP; y < GRASS_Y + FIELD_TOP_GAP + 267; y += 48) st_tile(HD_ZONE + t, x, y, GRASS_Y + (st_hd() ? FIELD_TOP_GAP : 16), GRASS_Y + (st_hd() ? FIELD_TOP_GAP + 266 : FIELD_TALL - 16));
            st_put(HD_LETTERS + t, x + 29, GRASS_Y + 26);
        }
    }
    for (i = 1; i <= 9; i++) { x = (i + 1) * 120 - c; if (x > -60 && x < WIDE + 60) { int n = (i <= 5 ? i : 10 - i) * 10; number_at(n, x, GRASS_Y + 38, snow); number_at(n, x, GRASS_Y + 214, snow); } }
    if (s->off < P_KICKOFF && g->state != G_TRY) {
        st_put(HD_LINE_LOS, (int)sx(g, s->los) - c - 1, GRASS_Y + FIELD_TOP_GAP);
        if (s->first < 109.5f && s->first > 0) { st_put(HD_LINE_TOGO, (int)sx(g, s->first) - c - 1, GRASS_Y + FIELD_TOP_GAP); st_put(HD_PYLON_TOGO, (int)sx(g, s->first) - c - 4, GRASS_Y - 4); }
    }
    for (i = 0; i < 4; i++) st_put(HD_PYLON, (i & 1 ? 110 : 10) * YARD_X - c - 4, i & 2 ? GRASS_Y + FIELD_TOP_GAP + 256 : GRASS_Y);
    st_put2(HD_POST, 0 - c - 20, GRASS_Y + FIELD_TALL / 2 - 104, 1); st_put(HD_POST, LONG - c - 20, GRASS_Y + FIELD_TALL / 2 - 104);
    if (s->ball == B_AIR && s->target >= 0) st_put(HD_SPOT, (int)sx(g, s->tx) - c - 15, (int)sy(g, s->ty) - 7);
    if (s->ball == B_KICK && s->off != P_FIELDGOAL) st_put(HD_SPOT, (int)sx(g, s->tx) - c - 15, (int)sy(g, s->ty) - 7);

    for (i = 0; i < MEN; i++) order[i] = i;                 /* the farther ones first */
    for (i = 1; i < MEN; i++) for (j = i; j > 0 && sy(g, s->m[order[j]].y) - (s->m[order[j]].down > 0 ? 12 : 0) < sy(g, s->m[order[j - 1]].y) - (s->m[order[j - 1]].down > 0 ? 12 : 0); j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
    if (st_hd()) for (i = 0; i < MEN; i++) { x = (int)sx(g, s->m[i].x) - c; if (x > -20 && x < WIDE + 20) st_put(HD_SHADE, x - 12, (int)sy(g, s->m[i].y) - 5); }
    for (j = 0; j < MEN; j++) {
        const Man *m;
        int side, face, foe;
        i = order[j]; m = &s->m[i]; x = (int)floorf(sx(g, m->x)) - c; y = (int)floorf(sy(g, m->y));
        if (!st_hd()) { x = (int)floorf(s_px[i]) - c; y = (int)floorf(s_py[i]); }
        if (x < -30 || x > WIDE + 30) continue;
        side = i >= 11 ? !o : o; foe = side == 1; face = looks(s, i) == right;
        if (st_hd() && (i == s->carrier || i == s->you)) st_put(i == s->you ? HD_RING : foe ? HD_RING_FOE : HD_RING, x - 15, y - (st_hd() ? 8 : 0));
        if (st_hd()) st_put2(HD_PLAYER + (g->team[side] * 2 + foe) * POSES + pose_of(s, i), x - MAN_W / 2, y - MAN_H + 2, !face);
        else { small_man(g, s, i, side, foe, face, c, 0); continue; }
        if (tags && i >= RB && i <= WRC && st_hd()) st_put(HD_TAG + i - 1, x - 7, y - MAN_H - 14);
        if (i == s->you && i != s->carrier && hands == 2) st_put(HD_ARROW, x - 7, y - MAN_H - (st_hd() ? 10 : 26));
        if (i == s->carrier && s->ball == B_HELD && m->down <= 0) { if (st_hd()) st_put(HD_BALL, x + (face ? 1 : -14), y - 17); else st_put(HD_BALL, x + (face ? 8 : -16), y - 16); }
    }
    if (s->ball == B_AIR || s->ball == B_KICK || (s->over && s->carrier < 0)) {
        x = (int)sx(g, s->bx) - c; y = (int)sy(g, s->by);
        st_put(HD_SHADE_BALL, x - 6, y - 3);
        st_put(HD_BALL + (s->ball == B_KICK ? s_frames & 3 : s->ft * 2 < s->fd ? right ? 0 : 1 : right ? 1 : 0), x - 7, y - 14 - (int)(s->bz * 8));
    }
    if (st_hd() && w >= W_RAIN) for (i = 0; i < 26; i++) {  /* it comes down */
        unsigned k = (unsigned)i * 2654435761u; int sp = w == W_RAIN ? 34 : 5;
        x = (int)((k >> 8) % 640u) + (w == W_SNOW ? (int)(6 * sinf((float)(s_frames + i * 9) * .1f)) : -(s_frames * 6 % 640)); x = (x - c / 3) % 640; if (x < 0) x += 640;
        y = CROWD_Y + (int)(((k >> 18) + (unsigned)(s_frames * sp)) % (unsigned)(END_Y - CROWD_Y)); st_put(w == W_RAIN ? HD_DROP : HD_FLAKE, x, y);
    }
    st_show();
    st_clip(0, SCR_H * 16);
    if (!st_hd()) {
        Color gold = st_shade(TC_RGB(255, 226, 60)), leather = st_shade(TC_RGB(150, 74, 26));
        st_clip(CROWD_Y, END_Y);
        for (j = 0; j < MEN; j++) {
            int side, face, foe;
            i = order[j]; side = i >= 11 ? !o : o; foe = side == 1; face = looks(s, i) == right;
            small_man(g, s, i, side, foe, face, c, 1);
            x = ((int)floorf(s_px[i]) - c) / 8; y = (int)floorf(s_py[i] - 1) / 16;
            if (s_px[i] - (float)c < 8 || x > 78 || s->m[i].down > 0) continue;
            if (i == s->carrier && s->ball == B_HELD) st_char(face ? x + 2 : x - 1, y, 254, leather, ST_SEE);
            if (i == s->you) st_char(face ? x - 1 : x + 2, y, face ? 16 : 17, gold, ST_SEE);          /* you */
        }
        if (tags) for (i = WRC; i >= RB; i--) {             /* whom to throw to, instead of his own number: last, so nobody covers it */
            x = ((int)floorf(s_px[i]) - c) / 8; y = (int)floorf(s_py[i] - 1) / 16;
            if (s_px[i] - (float)c < 8 || x > 78) continue;
            st_char(x - 1, y, ' ', FIELD_TAG_INK, FIELD_TAG); st_char(x, y, '0' + i, FIELD_TAG_INK, FIELD_TAG); st_char(x + 1, y, ' ', FIELD_TAG_INK, FIELD_TAG);
        }
        st_clip(0, SCR_H * 16);
    }
}
int field_man_at(const Game *g, const Sim *s, int col, int row)
{
    int i, best = 0;
    float d0 = 34;
    for (i = RB; i <= WRC; i++) { float d = hypotf((st_hd() ? sx(g, s->m[i].x) : s_px[i]) - (float)cam() - (float)(col * 8 - 4), (st_hd() ? sy(g, s->m[i].y) : s_py[i]) - 18 - (float)(row * 16 - 8)); if (d < d0) { d0 = d; best = i; } }
    return best;
}
void field_point(const Game *g, const Sim *s, int col, int row, float *x, float *y)
{
    float X = ((float)(col * 8 - 4) + (float)cam()) / YARD_X, Y = (float)(row * 16 - 8 - GRASS_Y - FIELD_TOP_GAP) / YARD_Y;
    (void)s;
    *x = field_right(g) ? X : 120 - X; *y = field_right(g) ? Y : FIELD_W - Y;
}
