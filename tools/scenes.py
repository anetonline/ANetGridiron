"""ANetGridiron -- whole pictures: the play sheets, and more scenes."""
from field import *
import bigscenes
COLORS = dict(board=((26, 58, 46), 236, 0), board2=((14, 32, 26), 233, 0), wood=((122, 78, 40), 94, 6), route=((255, 226, 110), 228, 14), chalk=((226, 236, 226), 254, 15), foe=((255, 128, 104), 209, 12), zone=((96, 160, 220), 74, 3), rush=((255, 90, 70), 203, 12))
# as in src/sim.c: (yards past the line, yards toward the middle), RB TE WRA WRB WRC
ROUTE = {5: [((1, -8), (3, -14)), ((5, 0), (6, 5)), ((3, 0), (9, 9), (16, 20)), ((3, 0), (9, 9), (16, 20)), ((2, 0), (4, -8), (6, -11))], 6: [((-5, -7), (-4, -10)), ((9, 2), (18, 4)), ((12, 0), (20, 0)), ((12, 0), (20, 0)), ((8, 5), (14, 12))], 7: [((1, -5), (4, -6)), ((8, 0), (6, 2)), ((12, 0), (9, 2)), ((12, 0), (9, 2)), ((7, 0), (5, 1))],
         8: [((1, -10), (3, -17)), ((7, 0), (10, 8), (11, 16)), ((10, 0), (16, 10), (18, 24)), ((14, 0), (21, -1)), ((9, 0), (12, -8), (12, -11))], 9: [((0, -6), (3, -9)), ((5, 3), (7, 14), (8, 26)), ((12, 0), (14, 12), (15, 28)), ((14, 0), (20, 6)), ((4, 3), (5, 14), (6, 30))], 10: [((1, -5), (4, -7)), ((12, 0), (21, 2)), ((12, 0), (21, 0)), ((12, 0), (21, 0)), ((12, 0), (21, 3))], 11: [((0, 1), (3, -4), (5, -8)), ((2, 1), (9, 8), (12, 18)), ((13, 0), (21, 6)), ((14, 0), (17, -4)), ((6, 0), (11, 8), (12, 20))]}
RUN = {0: ((-3, 0), (6, 1)), 1: ((-3, 1), (0, 4), (7, 5)), 2: ((-4, 6), (-2, 13), (7, 16)), 3: ((-4, 0), (6, -1)), 4: ()}
CX, CY, CW_, CH_ = 160, 96, 152, 78
SLOT = {}                                                # where a play's card is, when not all are there
def spot(i): i = SLOT.get(i, i); return (i % 4) * CX + 4, (i // 4) * CY + 1
def board(n):
    H = (n + 3) // 4 * 96 if SLOT else 288; a = Art(640, H, 3); a.im = turf(640, H, 0, 3, (28, 62, 48), (25, 56, 44), 3)
    for i in range(n):
        x, y = (i % 4) * CX + 4, (i // 4) * CY + 1; a.gloss(a.rect(x, y, x + CW_, y + CH_, 3), (34, 78, 58), (24, 58, 44), 2, (8, 20, 16), 1.2, .1); a.flat(cut(a.rect(x + 2, y + 2, x + CW_ - 2, y + CH_ - 2, 2), a.rect(x + 3, y + 3, x + CW_ - 3, y + CH_ - 3, 2)), (70, 118, 92))
    return a
def at(i, d, y): x0, y0 = spot(i); return x0 + 44 + d * 4.4, y0 + 7 + y * 1.2                       # yards past the line, yards across
def head(a, p, q, c):
    t = math.atan2(q[1] - p[1], q[0] - p[0]); a.flat(a.poly(*[(q[0] + 5 * math.cos(t + k), q[1] + 5 * math.sin(t + k)) for k in (0, 2.4, -2.4)]), c)
def dot(a, p, c, x=False):
    if x: a.flat(join(a.line(1.2, (p[0] - 2.4, p[1] - 2.4), (p[0] + 2.4, p[1] + 2.4)), a.line(1.2, (p[0] - 2.4, p[1] + 2.4), (p[0] + 2.4, p[1] - 2.4))), c)
    else: a.flat(cut(a.oval(p[0], p[1], 3), a.oval(p[0], p[1], 1.9)), c)
MID = 26.65
def offense(COL):
    a = board(len(SLOT) or 12); CH, Y = (232, 240, 230), (255, 224, 96)
    for i in SLOT or range(12):
        run = i < 5; x0, y0 = spot(i); a.flat(a.line(.8, (at(i, 0, 0)[0], y0 + 6), (at(i, 0, 0)[0], y0 + 73)), (90, 150, 220))
        for k in range(5): dot(a, at(i, -.9, MID + (k - 2) * 5), CH)
        close = i in (0, 4); men = [(-6, MID + (0 if run or i == 11 else 4)), (-.7, MID + 13), (-.7, 5), (-.7, 51), (-1.5, MID - 13 if close else 45.5)]; dot(a, at(i, -3 if run or i == 11 else -5, MID), CH)
        for k, m in enumerate(men): dot(a, at(i, *m), CH)
        if run:
            pts = [at(i, *men[0])] + [at(i, d, MID + y) for d, y in RUN[i]] if i != 4 else [at(i, -3, MID), at(i, 3, MID + 1)]; a.flat(a.curve(2.2, *pts), Y); head(a, pts[-2], pts[-1], Y)
        else:
            for k, r in enumerate(ROUTE[i]):
                d0, w0 = men[k]; inn = 1 if (w0 < MID) else -1; pts = [at(i, d0, w0)] + [at(i, min(d, 22), max(1, min(52, w0 + inn * y))) for d, y in r]; c = Y if k else (170, 220, 150); a.flat(a.line(1.7, *pts), c); head(a, pts[-2], pts[-1], c)
    return a.im
DEF = [('Z', 'Z', 'Z', 'Z', 'Z', 'DD'), ('T',)]
def defense(COL):
    a = board(len(SLOT) or 7); C, R, Z = (255, 150, 124), (255, 84, 64), (96, 170, 236)
    P = [dict(zones=[(6, 5, 6), (6, 48, 6), (8, MID - 11, 6), (9, MID, 6), (8, MID + 11, 6), (17, MID - 13, 11), (17, MID + 13, 11)]), dict(zones=[(17, 8, 9), (17, 45, 9), (18, MID, 9), (7, MID + 16, 6), (7, MID - 15, 6), (7, MID - 5, 5), (7, MID + 6, 5)]), dict(man=[(4, 6), (4, 47), (5, 38), (4, MID + 12), (4, MID - 8)], zones=[(8, MID, 6), (18, MID, 11)]),
         dict(man=[(4, 6), (4, 47), (5, 38), (4, MID + 13)], rush=[(3.4, MID - 7), (3.4, MID + 1)], zones=[(16, MID, 11)]), dict(man=[(4, 6), (4, 47), (5, 38), (7, MID + 6)], rush=[(3, MID - 10), (3, MID), (3, MID + 9)]), dict(man=[(4, 6), (4, 47), (5, 38)], rush=[(2.8, MID - 7), (2.8, MID + 7)], zones=[(4, MID, 6), (11, MID, 9)]), dict(zones=[(19, 8, 9), (19, 45, 9), (20, MID - 7, 9), (20, MID + 7, 9), (11, MID - 15, 7), (11, MID, 7), (11, MID + 15, 7)])]
    for i, p in enumerate(P):
        if SLOT and i not in SLOT: continue
        x0, y0 = spot(i); a.flat(a.line(.8, (at(i, 0, 0)[0], y0 + 6), (at(i, 0, 0)[0], y0 + 73)), (90, 150, 220))
        for d, y, r in p.get('zones', []): c = at(i, d, y); m = a.oval(c[0], c[1], r * 1.9, r * 1.15); a.im.alpha_composite(Image.merge('RGBA', [Image.new('L', m.size, v) for v in Z] + [m.point(lambda v: v // 4)])); a.flat(cut(m, a.oval(c[0], c[1], r * 1.9 - 1, r * 1.15 - 1)), Z)
        for d, y, r in p.get('zones', []): dot(a, at(i, d, y), C, True)
        for k in range(4):
            q = at(i, 1, MID + (k - 1.5) * 6.5); a.flat(a.line(1.5, q, (q[0] - 16, q[1])), R); head(a, q, (q[0] - 16, q[1]), R); dot(a, q, C, True)
        for d, y in p.get('rush', []): q = at(i, d, y); a.flat(a.line(1.8, q, (q[0] - 27, q[1])), R); head(a, q, (q[0] - 27, q[1]), R); dot(a, q, C, True)
        for d, y in p.get('man', []): q = at(i, d, y); dot(a, q, C, True); dot(a, at(i, -.7, y), (232, 240, 230)); a.flat(a.line(1., (q[0] - 4, q[1]), at(i, .3, y)), C)
        for k in range(5): dot(a, at(i, -.9, MID + (k - 2) * 5), (150, 176, 160))
    return a.im
def small_board(COL, n, kind):
    """cards 19 by 10 dots"""
    H = (n + 3) // 4 * 12 if SLOT else 36; a = np.zeros((H, 80, 3), np.uint8); a[:] = COL['board2']
    for i in SLOT or range(n):
        x, y = SLOT.get(i, i) % 4 * 20, SLOT.get(i, i) // 4 * 12; a[y:y + 10, x:x + 19] = COL['board']; put = lambda px, py, c: a.__setitem__((min(H - 1, y + max(0, min(9, int(py)))), x + max(0, min(18, int(px)))), COL[c])
        L = 5
        def path(pts, c):
            for (ax, ay), (bx, by) in zip(pts, pts[1:]):
                for t in np.linspace(0, 1, 40): put(ax + (bx - ax) * t + .5, ay + (by - ay) * t + .5, c)
        P = lambda d, w: (L + d * .55, w * 9 / 53.3)
        if kind == 0:
            run = i < 5
            if run: path([P(-6, MID)] + [P(d * 1.4, MID + w * 1.3) for d, w in RUN[i]] if i != 4 else [P(-2, MID), P(4, MID)], 'route')
            else:
                men = [(-6, MID + 4), (-.7, MID + 13), (-.7, 4), (-.7, 50), (-1.5, 43)]
                for k, r in enumerate(ROUTE[i]): inn = 1 if men[k][1] < MID else -1; path([P(*men[k])] + [P(d, men[k][1] + inn * w) for d, w in r], ('e', 'o', 'route', 'c', 'p')[k])
            for w in (3, 4, 5, 6): put(L - 1, w - .4, 'chalk')
            put(L - 1, 0, 'chalk'); put(L - 1, 9, 'chalk'); put(1 if not run else 2, 4.5, 'chalk')
        else:
            for w in (3, 4, 5, 6): put(L - 1, w, 'chalk')
            for w in (2, 4, 5, 7): put(L + 1, w, 'foe')
            for d, w in [[(5, 1), (5, 8), (6, 3), (6, 5), (6, 7), (11, 2), (11, 7)], [(11, 1), (11, 8), (12, 4), (5, 7), (5, 2), (5, 4), (5, 5)], [(3, 1), (3, 8), (3, 6), (3, 7), (3, 3), (6, 4), (12, 4)], [(3, 1), (3, 8), (3, 6), (3, 7), (11, 4)], [(3, 1), (3, 8), (3, 6), (5, 5)], [(3, 1), (3, 8), (3, 6), (3, 4), (8, 4)], [(12, 1), (12, 8), (13, 3), (13, 6), (7, 2), (7, 4), (7, 7)]][i]: put(L + d, w, 'foe')
            for w in {3: (3, 5), 4: (2, 4, 6), 5: (3, 6)}.get(i, ()): put(L + 2, w, 'rush'); put(L, w, 'rush'); put(L - 1, w, 'rush'); put(L - 2, w, 'rush')
    return a
def sprites(COL, lo):
    a = Art(CW_, CH_, 3); a.gloss(cut(a.rect(0, 0, CW_, CH_, 4), a.rect(4, 4, CW_ - 4, CH_ - 4, 2)), (255, 236, 110), (255, 160, 30), 1.6, INK, .4, .4); g = 'yyyyyyyyyyyyyyyyyyy|' + 'y.................y|' * 8 + 'yyyyyyyyyyyyyyyyyyy'
    return [('CARD', a.im, CW_, CH_, lo(g, dict(y='gold')))]
def sheet(COL, kind, plays):
    """a few of them, for games against another caller: as in src/versus.c"""
    SLOT.update({p: k for k, p in enumerate(plays)}); s = small_board(COL, len(plays), kind); r = ((offense, defense)[kind](COL), (len(plays) + 3) // 4 * 96, s, s); SLOT.clear(); return r
def pictures(COL): return bigscenes.pictures(COL) + [('OFFENSE', offense(COL), 288, small_board(COL, 12, 0), small_board(COL, 12, 0)), ('DEFENSE', defense(COL), 288, small_board(COL, 7, 1), small_board(COL, 7, 1)), ('DUEL_OFFENSE', *sheet(COL, 0, (0, 2, 3, 5, 6, 9, 10, 11))), ('DUEL_DEFENSE', *sheet(COL, 1, (0, 1, 2, 3, 5)))]
