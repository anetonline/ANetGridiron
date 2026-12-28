/* Plays on tape: there and back, from both sides, and what rubbish can do.  Run with a sanitizer to be sure. */
#include "tape.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Tape a, b, c;
int main(void) {
    int i, k, plays = 0, bad = 0, longest = 0, over = 0, trimmed = 0; size_t big = 0, sum = 0; long pts = 0; int minp = 999, maxp = 0;
    srand(5);
    for (i = 0; i < 40; i++) {
        Game g; int n = 0;
        game_new(&g, i % TEAMS, (i + 3) % TEAMS, 1, 1, 77 + i); g.even = 1; g.qsecs = g.clock = 90;
        while (g.state != G_OVER && n < 400) {
            char *t; int o = game_cpu_offense(&g), d = game_cpu_defense(&g); Sim s;
            tape_play(&a, &g, o, d); n++; plays++;
            t = tape_pack(&a); if (strlen(t) > big) big = strlen(t); sum += strlen(t); if (a.frames > longest) longest = a.frames; if (a.frames == TAPE_FRAMES) trimmed++;
            if (!tape_unpack(&b, t) || memcmp(&a, &b, sizeof a)) { bad++; printf("bad: %d frames state %d->%d ball %d->%d need %d down %d clock %d q %d r %d %d %d [%s] yds %d\n", a.frames, a.g.state, a.after.state, a.g.ball, a.after.ball, a.after.need, a.after.down, a.after.clock, a.after.quarter, a.r.side, a.r.was, a.r.points, a.r.text, a.after.lines); }
            c = b; tape_flip(&c); tape_flip(&c); if (memcmp(&b, &c, sizeof b)) { bad++; puts("flip"); }
            for (k = 0; k < a.frames; k++) tape_show(&a, k + .5f, &s);
            for (k = 0; k < 3; k++) { size_t l = strlen(t); char was; size_t at = rand() % (l < 4000 ? l : 4000); was = t[at]; t[at] = "AZaz09+/=!"[rand() % 10]; if (tape_unpack(&b, t)) { int q; tape_flip(&b); for (q = 0; q < b.frames; q += 7) tape_show(&b, q + .3f, &s); } t[at] = was; }
            free(t);
        }
        if (g.state == G_OVER) over++;
        if (n < minp) minp = n; if (n > maxp) maxp = n; pts += g.score[0] + g.score[1];
    }
    printf("games over %d/40, plays %d (per game %d..%d), points/game %.1f, bad %d, longest %d frames (%d trimmed), text avg %zu max %zu\n", over, plays, minp, maxp, pts / 40., bad, longest, trimmed, sum / plays, big);
    return bad != 0;
}
