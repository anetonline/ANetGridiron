"""ANetGridiron -- the big scenes: the title, the referee's signal, a kick, the trophy."""
from field import *
IMPACT = '/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf'
TALL = 256
def sky(a, w, h, top, bottom): a.im = shade_bg(w, h, top, bottom, a.s)
def stands(a, y0, y1, seed, k=1., step=7):
    """a bank of people, smaller and darker up the back"""
    r = np.random.RandomState(seed); C = [(226, 60, 50), (240, 240, 236), (60, 110, 214), (250, 200, 60), (90, 170, 90), (150, 90, 200), (240, 130, 50), (120, 126, 140), (40, 160, 170)]; d = ImageDraw.Draw(a.im); s = a.s; y = y0; row = 0
    while y < y1:
        f = (.28 + .6 * (y - y0) / (y1 - y0)) * k; z = 1.5 + 1.6 * (y - y0) / (y1 - y0); x = -z + (row % 2) * z
        while x < a.w + z:
            X = x + r.rand() * z * .6; c = darker(C[r.randint(len(C))], f); q = darker(SKIN[r.randint(4)], f); d.ellipse(((X - z) * s, (y + z * .4) * s, (X + z) * s, (y + z * 3) * s), fill=c + (255,)); d.ellipse(((X - z * .62) * s, (y - z * .8) * s, (X + z * .62) * s, (y + z * .6) * s), fill=q + (255,)); x += z * 2.2
        y += z * 1.5; row += 1
def tower(a, x, y, w=34):
    a.gloss(a.rect(x - 2, y, x + 2, y + 120), (90, 96, 112), (40, 44, 58), 1.4, INK, .6, .3); a.gloss(a.rect(x - w / 2, y - 12, x + w / 2, y + 8, 2), (70, 76, 92), (36, 40, 54), 1.6, INK, .8, .3); m = join(*[a.oval(x - w / 2 + 5 + i * (w - 10) / 3, y - 7 + j * 9, 3) for i in range(4) for j in range(2)])
    a.light(m, (214, 232, 255), 14, .9); a.light(m, (230, 240, 255), 5, 1.); a.flat(m, (255, 255, 244))
def beams(a, pts):
    l = Image.new('L', a.im.size); d = ImageDraw.Draw(l)
    for x, y, tx, w in pts: b = Image.new('L', a.im.size); ImageDraw.Draw(b).polygon(a.p((x - 8, y), (x + 8, y), (tx + w, 230), (tx - w, 230)), fill=26); l = ImageChops.add(l, b)
    l = l.filter(ImageFilter.GaussianBlur(5 * a.s)); a.im.alpha_composite(Image.merge('RGBA', [Image.new('L', l.size, v) for v in (200, 224, 255)] + [l]))
def grass(a, y0, y1, w=640):
    """the field running away from us"""
    s = a.s; H, W = a.im.height, a.im.width; ys = np.arange(int(y0 * s), int(y1 * s)); t = (ys - y0 * s) / ((y1 - y0) * s); r = np.random.RandomState(4); arr = np.asarray(a.im).copy(); xs = np.arange(W)
    depth = 1 / (t + .16); stripe = (np.floor(depth * 2.2) % 2)[:, None]; n = r.randn(len(ys), W) * 5; base = np.where(stripe[..., None] == 0, np.array((38, 128, 56)), np.array((30, 108, 48))) * (.55 + .55 * t)[:, None, None] + n[..., None]
    arr[ys[0]:ys[-1] + 1, :, :3] = np.clip(base, 0, 255); a.im = Image.fromarray(arr)
    for k in np.linspace(-3.4, 3.4, 9): a.flat(a.line(1.4, (w / 2 + k * 60, y0), (w / 2 + k * 260, y1)).point(lambda v: v // 2), (230, 244, 232))
def paste(a, im, x, y, h):
    w = im.width * h / im.height; q = im.resize((round(w * a.s), round(h * a.s)), Image.LANCZOS); a.im.alpha_composite(q, (round(x * a.s), round(y * a.s)))
def flipped(im): return im.transpose(Image.FLIP_LEFT_RIGHT)
def bigball(a, x, y, r, deg):
    b = Art(120, 80, 6); R = 71; m = both(b.oval(60, 40 + R - 28, R), b.oval(60, 40 - R + 28, R)); b.gloss(m, (190, 104, 50), (84, 38, 16), 16, (24, 10, 6), 1.8, .55); r_ = np.random.RandomState(2); dots = b.mask(lambda d: [d.ellipse((X, Y, X + 3, Y + 3), fill=70) for X, Y in r_.rand(2600, 2) * (720, 480)]); b.flat(both(dots, m), (60, 24, 10))
    for X in (-1, 1): b.flat(both(m, cut(b.oval(60 + X * 82, 40, 48, 60), b.oval(60 + X * 82, 40, 43, 54))), (244, 240, 230))
    b.gloss(b.curve(2.6, (42, 25), (60, 19), (78, 25)), (252, 250, 244), (200, 196, 188), 1, (60, 24, 10), .6, .3); [b.gloss(b.line(2.2, (X, 17.5), (X, 28.5)), (252, 250, 244), (200, 196, 188), 1, (60, 24, 10), .6, .3) for X in (46, 51.6, 57.2, 62.8, 68.4, 74)]
    im = b.im.rotate(deg, Image.BICUBIC, expand=True); k = r / 60; paste(a, im, x - im.width / 12 * k, y - im.height / 12 * k, im.height / 6 * k)
def chrome(a, t, x, y, size, top=(255, 250, 226), bottom=(255, 170, 30), edge=(70, 16, 10), ew=3.4, font=IMPACT):
    m = a.mask(lambda d: d.text((x * a.s, y * a.s), t, font=ImageFont.truetype(font, round(size * a.s)), anchor='mm', fill=255)); a.light(m, (0, 0, 0), 6, .9); a.gloss(m, top, bottom, 3.2, edge, ew, .5)
def confetti(a, n, seed, y1=250):
    r = np.random.RandomState(seed)
    for _ in range(n): x, y, t = r.rand() * 640, r.rand() * y1, r.rand() * 3.14; c = [(255, 80, 70), (255, 214, 70), (90, 200, 255), (120, 230, 120), (240, 130, 255), (255, 255, 255)][r.randint(6)]; a.flat(a.line(2.4 if r.rand() < .5 else 1.6, (x, y), (x + 4 * math.cos(t), y + 4 * math.sin(t))), c, .3)
def title():
    a = Art(640, TALL, 3); sky(a, 640, TALL, (8, 12, 40), (40, 44, 96)); r = np.random.RandomState(1); d = ImageDraw.Draw(a.im); [d.point((x * 1920, y * 200), fill=(200, 210, 255, 255)) for x, y in r.rand(240, 2)]
    a.gloss(a.poly((0, 92), (120, 104), (320, 108), (520, 104), (640, 92), (640, 180), (0, 180)), (44, 48, 70), (24, 26, 40), 3, INK, 1, .2); stands(a, 104, 176, 3); beams(a, [(60, 40, 220, 120), (580, 40, 420, 120), (190, 58, 320, 110), (450, 58, 320, 110)]); [tower(a, x, y, w) for x, y, w in ((60, 40, 44), (580, 40, 44), (190, 58, 32), (450, 58, 32))]
    a.gloss(a.rect(0, 174, 640, 182), (76, 84, 108), (40, 44, 60), 1.4, INK, .6, .2); grass(a, 182, TALL)
    paste(a, player(0, 0, 'RUN0', 26), 26, 104, 150); paste(a, flipped(player(3, 1, 'BLOCK', 26)), 492, 104, 150); bigball(a, 320, 194, 62, 16)
    chrome(a, 'GRIDIRON', 320, 82, 88); chrome(a, 'A-NET', 320, 24, 34, (236, 246, 255), (90, 160, 240), (10, 20, 60), 2.6); return a.im
def referee(a, x, y, h):
    """both arms up"""
    b = Art(100, 150, 6); W, K = (246, 246, 244), (26, 26, 32); sk, sk2 = (206, 154, 116), (150, 100, 70)
    for sx in (-1, 1):
        b.gloss(b.line(13, (50 + sx * 9, 92), (50 + sx * 13, 142)), (244, 244, 240), (176, 176, 180), 4, INK, 1.4, .2); b.gloss(b.line(8, (50 + sx * 13, 143), (50 + sx * 18, 144)), K, (10, 10, 12), 2, INK, 1.2, .4)
        m = b.line(11.5, (50 + sx * 17, 52), (50 + sx * 27, 24)); b.gloss(m, W, (190, 190, 194), 4, INK, 1.4, .2); [b.flat(both(m, b.line(3, (50 + sx * (14 + i * 3.6) - 8, 46 - i * 9.5), (50 + sx * (14 + i * 3.6) + 8, 46 - i * 9.5 + sx * 3))), K) for i in range(3)]
        b.gloss(b.line(7, (50 + sx * 27, 22), (50 + sx * 28, 8)), sk, sk2, 3, INK, 1.2, .2); b.gloss(b.line(6, (50 + sx * 28, 8), (50 + sx * 28, 3)), sk, sk2, 2, INK, 1, .2)
    m = b.poly((31, 46), (69, 46), (66, 94), (34, 94)); m = join(m, b.line(9, (35, 49), (65, 49))); b.gloss(m, W, (186, 186, 192), 6, INK, 1.4, .2); [b.flat(both(m, b.rect(33.5 + i * 8.6, 40, 37.4 + i * 8.6, 100)), K) for i in range(4)]; b.gloss(b.rect(33, 90, 67, 96), K, (8, 8, 10), 2, INK, 1, .5)
    b.gloss(b.oval(50, 32, 10.5, 12.5), sk, sk2, 7, INK, 1.4, .3); b.gloss(join(both(b.oval(50, 29, 12, 13), b.rect(30, 10, 70, 27)), b.line(4, (40, 27), (62, 28))), (240, 240, 240), (160, 160, 168), 4, INK, 1.2, .4); [b.flat(b.oval(50 + q * 4, 33, 1.5, 1.9), INK) for q in (-1, 1)]; b.gloss(b.oval(50, 40.5, 4.4, 3), (90, 20, 20), (60, 10, 10), 1, INK, .8, .1); b.gloss(b.line(2.6, (54, 41), (59, 42.6)), (230, 230, 236), (140, 140, 150), 1, INK, .8, .6)
    paste(a, b.im, x, y, h)
def touchdown():
    a = Art(640, TALL, 3); sky(a, 640, TALL, (20, 24, 60), (30, 34, 70)); stands(a, 4, 190, 21, .8); beams(a, [(90, 0, 250, 150), (550, 0, 390, 150)]); a.gloss(a.rect(0, 186, 640, 196), (76, 84, 108), (40, 44, 60), 1.4, INK, .6, .2); grass(a, 196, TALL); referee(a, 246, 28, 226)
    confetti(a, 170, 5); chrome(a, 'TOUCH', 126, 128, 64); chrome(a, 'DOWN!', 514, 128, 64); return a.im
def good():
    a = Art(640, TALL, 3); sky(a, 640, TALL, (10, 14, 48), (44, 52, 110)); stands(a, 96, 190, 33, .75); [tower(a, x, 36, 40) for x in (50, 590)]; a.gloss(a.rect(0, 186, 640, 196), (76, 84, 108), (40, 44, 60), 1.4, INK, .6, .2); grass(a, 196, TALL); y, d = (255, 222, 70), (190, 130, 10)
    a.gloss(a.line(9, (320, 230), (320, 140)), y, d, 4, INK, 1.4, .5); a.gloss(a.line(7, (222, 140), (418, 140)), y, d, 3, INK, 1.4, .5); [a.gloss(a.line(7, (x, 140), (x, 6)), y, d, 3, INK, 1.4, .5) for x in (222, 418)]
    bigball(a, 320, 66, 34, 28); chrome(a, "IT'S", 112, 90, 56); chrome(a, 'GOOD!', 530, 90, 56); return a.im
def trophy():
    a = Art(640, TALL, 3); sky(a, 640, TALL, (46, 20, 66), (16, 10, 34)); beams(a, [(120, 0, 300, 90), (520, 0, 340, 90), (320, 0, 320, 120)]); G, g = (255, 226, 110), (178, 104, 14)
    a.gloss(a.poly((262, 232), (378, 232), (362, 196), (278, 196)), (90, 56, 34), (44, 24, 14), 4, INK, 1.6, .4); a.gloss(a.rect(284, 204, 356, 224, 2), G, g, 2, INK, .8, .6); a.flat(a.text(320, 214.5, 'A-NET BOWL', 9.6), (70, 34, 8))
    a.gloss(a.poly((296, 196), (344, 196), (330, 160), (326, 118), (314, 118), (310, 160)), G, g, 6, INK, 1.6, .9); a.gloss(a.line(9, (298, 194), (342, 194)), G, g, 3, INK, 1.2, .7)
    b = Art(120, 80, 6); m = both(b.oval(60, 40 + 43, 71), b.oval(60, 40 - 43, 71)); b.gloss(m, (255, 236, 140), (190, 112, 20), 16, (60, 30, 6), 1.8, .95); b.gloss(b.curve(2.6, (42, 25), (60, 19), (78, 25)), (255, 250, 220), G, 1, (120, 70, 10), .6, .3); [b.gloss(b.line(2.2, (X, 17.5), (X, 28.5)), (255, 250, 220), G, 1, (120, 70, 10), .6, .3) for X in (46, 53, 60, 67, 74)]; im = b.im.rotate(24, Image.BICUBIC, expand=True); paste(a, im, 320 - 80, 20, 118)
    confetti(a, 220, 9); chrome(a, 'A-NET', 126, 118, 60, (236, 246, 255), (90, 160, 240), (10, 20, 60), 3); chrome(a, 'CHAMPS!', 514, 118, 52); return a.im
# ---- the same by dots, 80 by 32
class Dots:
    def __init__(self, COL, c, h=32): self.C = COL; self.a = np.zeros((h, 80, 3), np.uint8); self.a[:] = COL[c]
    def box(self, x0, y0, x1, y1, c): self.a[max(0, y0):y1 + 1, max(0, x0):x1 + 1] = self.C[c]
    def crowd(self, y0, y1, seed, keys='RsBYPgtE'):
        r = np.random.RandomState(seed)
        for y in range(y0, y1 + 1):
            for x in range(80): self.a[y, x] = self.C[keys[r.randint(len(keys))]] if (x + y) % 2 else self.C['V']
    def grass(self, y0): self.a[y0:] = self.C['g0']; [self.box(x, y0, x, 31, 'q0') for x in range(4, 80, 9)]
    def mask(self, m, c, edge=None, x=0, y=0):
        m = np.pad(m, 1) if edge else m; x -= bool(edge); y -= bool(edge); h, w = m.shape
        if edge:
            e = m.copy(); e[1:] |= m[:-1]; e[:-1] |= m[1:]; e[:, 1:] |= m[:, :-1]; e[:, :-1] |= m[:, 1:]; self.put(e, edge, x, y)
        self.put(m, c, x, y)
    def put(self, m, c, x, y):
        for j in range(m.shape[0]):
            for i in range(m.shape[1]):
                if m[j, i] and 0 <= y + j < self.a.shape[0] and 0 <= x + i < 80: self.a[y + j, x + i] = self.C[c[min(j * len(c) // m.shape[0], len(c) - 1)] if isinstance(c, (list, tuple)) else c]
    def word(self, t, cx, y, h, c, edge='k'):
        """thick letters, h tall"""
        g = [np.array([[q == '#' for q in r] for r in THICK[l]]) for l in t]; k = h // 7; g = [np.kron(m, np.ones((k, k), bool)) for m in g]; w = sum(m.shape[1] + 1 for m in g) - 1; x = cx - w // 2
        for m in g: self.mask(m, c, edge, x, y); x += m.shape[1] + 1
    def art(self, im, x, y, w, h, keys):
        q = im.resize((w, h), Image.BOX); a = np.asarray(q).astype(float); P = np.array([self.C[k] for k in keys], float)
        for j in range(h):
            for i in range(w):
                if a[j, i, 3] > 120 and 0 <= y + j < self.a.shape[0] and 0 <= x + i < 80: self.a[y + j, x + i] = P[np.argmin(((a[j, i, :3] - P) ** 2).sum(1))].astype(np.uint8)
def thick(s): return s.split('|')
THICK = {k: thick(v) for k, v in dict(G='.#####|##....|##....|##.###|##..##|##..##|.#####', R='#####.|##..##|##..##|#####.|##.##.|##..##|##..##', I='##|##|##|##|##|##|##', D='#####.|##..##|##..##|##..##|##..##|##..##|#####.', O='.####.|##..##|##..##|##..##|##..##|##..##|.####.', N='##..##|###.##|######|##.###|##..##|##..##|##..##', T='######|..##..|..##..|..##..|..##..|..##..|..##..', U='##..##|##..##|##..##|##..##|##..##|##..##|.####.', C='.#####|##....|##....|##....|##....|##....|.#####', H='##..##|##..##|##..##|######|##..##|##..##|##..##', W='##...##|##...##|##...##|##.#.##|#######|###.###|##...##', A='.####.|##..##|##..##|######|##..##|##..##|##..##', E='######|##....|##....|#####.|##....|##....|######', M='##...##|###.###|#######|##.#.##|##...##|##...##|##...##', P='#####.|##..##|##..##|#####.|##....|##....|##....', S='.#####|##....|##....|.####.|....##|....##|#####.').items()}
THICK.update({'!': thick('##|##|##|##|##|..|##'), "'": thick('##|##|.#|..|..|..|..'), '-': thick('....|....|....|####|....|....|....')})
def ball_dots(d, cx, cy, w, h, c=('o', 'leather', 'leather', 't'), lace='w'):
    m = np.array([[((x + .5 - w / 2) / (w / 2)) ** 2 * 1.0 + abs((y + .5 - h / 2) / (h / 2)) ** 1.6 <= 1 for x in range(w)] for y in range(h)]); d.mask(m, c, 'k', cx - w // 2, cy - h // 2); [d.put(np.ones((1, 1), bool), lace, x, cy - h // 4) for x in range(cx - w // 5, cx + w // 5 + 1, 2)]; d.box(cx - w // 5, cy - h // 4 + 1, cx + w // 5, cy - h // 4 + 1, lace) if h > 7 else None
def lamp(d, x, y): d.box(x - 3, y, x + 3, y + 2, 'g'); [d.box(x + i, y + j, x + i, y + j, 'w') for i in (-2, 0, 2) for j in (0, 2)]; d.box(x, y + 3, x, y + 8, 'g')
def small_title(COL):
    d = Dots(COL, 'x'); [d.box(x, y, x, y, 's') for x, y in ((22, 2), (33, 1), (48, 3), (60, 1), (15, 5), (70, 6), (28, 6))]; d.crowd(13, 21, 3); d.box(0, 22, 79, 22, 'g'); d.grass(23); lamp(d, 6, 2); lamp(d, 73, 2)
    d.word('GRIDIRON', 40, 10, 7, ('m', 'y', 'y', 'y', 'o', 'o', 'o')); d.word('A-NET', 40, 1, 7, ('w', 'c', 'c', 'c', 'b', 'b', 'b')); ball_dots(d, 40, 25, 19, 9)
    d.art(player(0, 0, 'RUN0', 10), 1, 19, 15, 13, ['k', 'w', 'gold', 'C', 'n', 'j0', 's']); d.art(flipped(player(3, 1, 'BLOCK', 10)), 64, 19, 15, 13, ['k', 'w', 'gold', 'r', 'n', 'j3', 's']); return d.a
REF = '...nn........nn...|...nn........nn...|...ww........ww...|...kk...ww...kk...|...ww..wwww..ww...|...kkk.nnnn.kkk...|....ww.nknk.ww....|....kk.nnnn.kk....|.....wwwrrwww.....|......wkwwkw......|......wkwwkw......|......wkwwkw......|......wkwwkw......|......wkwwkw......|......kkkkkk......|......wwwwww......|......ww..ww......|......ww..ww......|......ww..ww......|......ww..ww......|.....kkk..kkk.....'
def small_ref(d, x, y):
    m = np.array([[c != '.' for c in r] for r in REF.split('|')]); d.mask(m, 'k', 'k', x, y); [d.box(x + i, y + j, x + i, y + j, c) for j, r in enumerate(REF.split('|')) for i, c in enumerate(r) if c != '.']
def bits(d, n, seed): r = np.random.RandomState(seed); [d.box(x, y, x, y, k) for x, y, k in ((r.randint(80), r.randint(30), 'rycepw'[r.randint(6)]) for _ in range(n))]
def small_touchdown(COL): d = Dots(COL, 'x'); d.crowd(0, 21, 8); d.box(0, 22, 79, 22, 'g'); d.grass(23); bits(d, 46, 3); small_ref(d, 31, 10); d.word('TOUCHDOWN!', 40, 0, 7, ('m', 'y', 'y', 'y', 'o', 'o', 'o')); return d.a
def small_good(COL):
    d = Dots(COL, 'x'); d.crowd(13, 21, 9); d.box(0, 22, 79, 22, 'g'); d.grass(23); lamp(d, 5, 3); lamp(d, 74, 3); d.box(28, 1, 29, 17, 'gold'); d.box(50, 1, 51, 17, 'gold'); d.box(28, 17, 51, 18, 'gold'); d.box(39, 18, 40, 29, 'gold'); ball_dots(d, 40, 7, 12, 7); d.word("IT'S", 13, 21, 7, ('m', 'y', 'y', 'y', 'o', 'o', 'o')); d.word('GOOD!', 62, 21, 7, ('m', 'y', 'y', 'y', 'o', 'o', 'o')); return d.a
def small_trophy(COL):
    d = Dots(COL, 'u'); bits(d, 70, 4); d.box(24, 5, 55, 31, 'u'); d.box(33, 28, 46, 31, 'T'); d.box(35, 29, 44, 30, 'gold'); [d.box(36 + (3 if y < 22 else 2 if y < 25 else 0), y, 43 - (3 if y < 22 else 2 if y < 25 else 0), y, 'gold' if y % 2 else 'Y') for y in range(18, 28)]; ball_dots(d, 40, 14, 22, 11, ('m', 'gold', 'gold', 'Y'), 'w'); d.word('CHAMPIONS!', 40, 0, 7, ('m', 'y', 'y', 'y', 'o', 'o', 'o')); return d.a
def pictures(COL): return [(n, f(), TALL, g(COL), g(COL)) for n, f, g in (('TITLE', title, small_title), ('TOUCHDOWN', touchdown, small_touchdown), ('GOOD', good, small_good), ('TROPHY', trophy, small_trophy))]
