"""ANetGridiron -- the players: twelve teams, two uniforms, ten poses, facing both ways."""
import sys
from art_core import *
PW, PH = 26, 30                                       # units: 1/8 column, 1/16 row
POSES = ['STANCE', 'STAND', 'RUN0', 'RUN1', 'RUN2', 'RUN3', 'BLOCK', 'THROW', 'CATCH', 'DOWN', 'CHEER']
def rgb(h): return (h >> 16 & 255, h >> 8 & 255, h & 255)
# as in src/game.c: jersey, trim, pants; helmet
TEAMS = [(0x0E8C94, 0xF2C230, 0xF4F4F0), (0x35307C, 0x9CD63C, 0x35307C), (0x5A6470, 0xE2572B, 0xC9CED6), (0xC62F2F, 0xFFD24A, 0xFFFFFF), (0xB4591E, 0x1E1E24, 0xEAD7B0), (0x1D3F8C, 0xD9DDE4, 0xD9DDE4),
         (0x1583C4, 0xFF8A3C, 0xFFFFFF), (0x23232B, 0xB9A2FF, 0x8C8C98), (0x6B4326, 0xE8DCC0, 0xE8DCC0), (0x8E1F45, 0xF3B72E, 0xF3B72E), (0xE2541B, 0x25324F, 0x25324F), (0x7FC4E8, 0x17375E, 0xFFFFFF)]
SKIN = [(150, 98, 66), (222, 172, 134), (104, 66, 44), (196, 142, 102)]
INK = (14, 14, 18)
def darker(c, f=.6): return tuple(int(v * f) for v in c)
def lighter(c, f=.35): return tuple(int(v + (255 - v) * f) for v in c)
def player(team, away, pose, s=10):
    """facing right"""
    j, t, p = map(rgb, TEAMS[team]); helm = j; shirt = (246, 246, 242) if away else j; stripe = j if away else t; pants = p if not away else (j if p == (255, 255, 255) or team in (0,) else p); sk = SKIN[(team + 1) % 4]
    a = Art(PW, PH, s); E = 1.0
    # joints: hip, two feet, two knees, shoulder, two elbows, two hands, head
    P = dict(STANCE=((10, 19), (6, 27), (6.5, 22.5), (12, 27), (13.5, 22), (16, 14.5), (17.5, 19), (19, 25), (13, 18), (12, 20), (20.5, 11)),
             STAND=((12, 18), (9.5, 27), (10, 22.5), (15.5, 27), (15, 22.5), (13, 11), (17, 14.5), (19.5, 12.5), (9.5, 15), (11, 18), (14.5, 6.2)),
             RUN0=((11, 18), (3, 24), (8.5, 22.5), (18.5, 26), (16.5, 21), (14, 11), (18, 14.5), (21.5, 11.5), (8.5, 13.5), (6, 17), (16.8, 6.4)),
             RUN1=((11.5, 17.5), (6, 21.5), (11, 22.5), (12.5, 27), (13.5, 22), (14.3, 10.5), (16.5, 14.5), (20, 14), (10, 14), (8, 17.5), (17, 6)),
             RUN2=((11, 18), (18.5, 26), (16.5, 21), (3, 24), (8.5, 22.5), (14, 11), (9.5, 14.5), (6.5, 17.5), (18, 13.5), (21.5, 11.5), (16.8, 6.4)),
             RUN3=((11.5, 17.5), (12.5, 27), (13.5, 22), (6, 21.5), (11, 22.5), (14.3, 10.5), (11.5, 14.8), (9.5, 18), (17, 13.8), (20, 14.5), (17, 6)),
             BLOCK=((9.5, 18), (4, 27), (6.5, 22.5), (14, 27), (14.5, 22), (13, 11.8), (17, 13.5), (22, 11.5), (17, 11), (22.5, 9), (16, 7.4)),
             THROW=((11.5, 18), (6.5, 27), (8, 22.5), (17.5, 27), (16, 22.5), (12.5, 11), (17, 12.5), (20.5, 10), (8, 8.5), (7, 3.5), (14.5, 6.2)),
             CATCH=((11.5, 18), (6, 26.5), (8.5, 22.5), (16.5, 27), (15.5, 22.5), (13, 11), (16.5, 7.5), (20.5, 3.5), (15.5, 7), (18.5, 2.5), (13.8, 6.4)),
             DOWN=((9, 25), (1.5, 27), (5, 26.5), (2.5, 24), (6, 23.5), (16, 24.5), (19.5, 26.5), (23, 27), (18, 22), (21.5, 22.5), (20.5, 23.5)),
             CHEER=((12.5, 18), (8, 27), (9.5, 22.5), (17, 27), (16, 22.5), (12.8, 11), (18, 8), (19.5, 2.5), (7.8, 8), (6.5, 2.5), (13.4, 6.4)))[pose]
    hip, f1, k1, f2, k2, sh, e1, h1, e2, h2, hd = P
    def leg(f, k, dim):
        q = darker(pants, .72) if dim else pants; c = darker(stripe, .75) if dim else stripe
        a.gloss(a.line(4.6, hip, k), q, darker(q, .72), 1.6, INK, E, .25); m = ((k[0] + f[0]) / 2, (k[1] + f[1]) / 2); a.gloss(a.line(3.3, k, f), c, darker(c, .7), 1.3, INK, E, .2)
        a.gloss(a.line(2.6, (f[0] - .4, f[1]), (f[0] + 1.8, f[1] + .3)), (238, 238, 238) if not dim else (160, 160, 165), (150, 150, 155), 1, INK, E, .2)
    def arm(e, h, dim):
        q = darker(shirt, .74) if dim else shirt; c = darker(sk, .75) if dim else sk; b = (sh[0] - 1.2 if dim else sh[0] + .3, sh[1] + 1)
        a.gloss(a.line(2.7, e, h), c, darker(c, .75), 1.1, INK, E, .2); a.gloss(a.oval(h[0], h[1], 1.7), (240, 240, 240) if not dim else (175, 175, 180), (170, 170, 175), 1, INK, .6, .2); a.gloss(a.line(3.8, b, e), q, darker(q, .72), 1.4, INK, E, .25)
    arm(e2, h2, True) if pose != 'THROW' else None
    leg(f1, k1, True); leg(f2, k2, False)
    a.gloss(join(a.line(7.6, (sh[0] - .3, sh[1] + 1.6), (hip[0] + .2, hip[1] - 2.6)), a.line(6.6, (sh[0] - 2.8, sh[1] + .8), (sh[0] + 2, sh[1] + .8))), shirt, darker(shirt, .66), 3, INK, E, .3)
    dx, dy = hip[0] - sh[0], hip[1] - sh[1]; n = math.hypot(dx, dy); at = lambda u, v=0: (sh[0] + dx * u - dy / n * v, sh[1] + dy * u + dx / n * v)
    a.flat(both(a.line(1.5, at(.62, -4), at(.62, 4)), a.line(7.4, at(0), at(1))), stripe) if pose != 'DOWN' else None
    a.gloss(a.line(6.6, (hip[0] - .8, hip[1] - .6), (hip[0] + 1, hip[1] - .3)), pants, darker(pants, .75), 1.6, INK, .5, .2)
    arm(e1, h1, False)
    if pose == 'THROW': arm(e2, h2, False)
    # the helmet: shell, stripe, face, bars
    x, y = hd; a.gloss(a.oval(x + 1.7, y + 1.3, 3), darker(sk, .9), darker(sk, .6), 1.4, INK, E, .1)
    shell = cut(a.oval(x, y, 5.1, 4.9), a.poly((x + 1.9, y - .2), (x + 7, y - .8), (x + 7, y + 6), (x + 1, y + 6))); a.gloss(shell, lighter(helm, .12), darker(helm, .55), 2.6, INK, E, .95)
    a.flat(both(a.curve(1.6, (x - 4.9, y + .5), (x - 3.4, y - 5.6), (x + 3.6, y - 3.4)), shell), t if t != helm else (255, 255, 255)); g = (225, 225, 228) if sum(helm) < 330 else (70, 70, 78)
    a.flat(join(a.line(.8, (x + 2.2, y + .9), (x + 5.8, y + 1.3)), a.line(.8, (x + 1.8, y + 2.9), (x + 5.3, y + 3.3)), a.line(.8, (x + 5.8, y + 1.3), (x + 5.3, y + 3.3)), a.line(.7, (x + 4, y + 1.1), (x + 3.7, y + 3.1))), g, .35)
    return a.im
def crisp(im, w, h):
    o = im.resize((w, h), Image.LANCZOS); r = o.convert('RGB').filter(ImageFilter.UnsharpMask(.6, 70, 0)); r.putalpha(o.getchannel('A')); return r
