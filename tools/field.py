"""ANetGridiron -- the field and everything on it that isn't a player."""
from players import *
YX, YY, TOP, FH = 12, 5, 11, 288                       # units to a yard across and down; the far sideline; the field's height on the screen
CONDENSED = '/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf'
NAMES = ['STINGRAYS', 'NIGHT OWLS', 'IRON WOLVES', 'THUNDERBIRDS', 'COPPERHEADS', 'SENTINELS', 'BARRACUDAS', 'PHANTOMS', 'MAMMOTHS', 'CYCLONES', 'FIREHAWKS', 'GLACIERS']
GRASS = [((62, 148, 62), (52, 132, 54)), ((36, 104, 62), (29, 90, 55)), ((58, 118, 58), (48, 104, 52)), ((226, 234, 240), (212, 222, 232))]     # clear, night, rain, snow: two mowings
CHALK = [(244, 248, 240), (214, 228, 226), (206, 216, 200), (150, 172, 192)]
def turf(w, h, weather, seed, a=None, b=None, s=2):
    """grass, mown in stripes five yards wide; w wraps around"""
    r = np.random.RandomState(seed); H, W = h * s, w * s; c1, c2 = (np.array(c, float) for c in GRASS[weather]) if a is None else (np.array(a, float), np.array(b, float))
    n = r.randn(H, W); f = np.fft.fft2(n); ky = np.fft.fftfreq(H)[:, None]; kx = np.fft.fftfreq(W)[None]
    lump = np.real(np.fft.ifft2(f * np.exp(-(kx ** 2 + ky ** 2) * 900 * s * s))); lump /= lump.std(); blade = np.real(np.fft.ifft2(f * np.exp(-(kx ** 2 * 60 + ky ** 2 * 6)))); blade /= blade.std()
    x = np.arange(W) // (5 * YX * s) % 2; o = np.where(x[None, :, None] == 0, c1, c2) + (lump * (5 if weather != 2 else 9) + blade * 4.5)[..., None]
    if weather == 2: o = np.where((lump > 1.1)[..., None], o * .55 + np.array((104, 82, 54)) * .45, o)      # mud
    if weather == 3: o = o + np.clip(-lump - .6, 0, 1)[..., None] * np.array((-26, -12, -20))          # thin snow, the grass just showing
    return Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).convert('RGBA')
def yy(y): return TOP + y * YY
def chalk(a, m, weather, k=1.): a.flat(m.point(lambda v: int(v * k)), CHALK[weather])
def edges(a, weather):
    """the sidelines: a white border, and dark ground outside it"""
    w = a.w; out = (28, 60, 34) if weather == 0 else (18, 46, 34) if weather == 1 else (54, 62, 46) if weather == 2 else (186, 198, 210)
    a.flat(join(a.rect(0, 0, w, TOP - 4), a.rect(0, yy(FIELD) + 4, w, FH)), out); chalk(a, join(a.rect(0, TOP - 4, w, TOP), a.rect(0, yy(FIELD), w, yy(FIELD) + 4)), weather, .95)
FIELD = 53.3
def ten(weather):
    """ten yards: lines every five, ticks every one"""
    a = Art(120, FH, 2); a.im = turf(120, FH, weather, 7 + weather); edges(a, weather)
    chalk(a, join(a.rect(0, TOP, 1, yy(FIELD)), a.rect(119, TOP, 120, yy(FIELD)), a.rect(59, TOP, 61, yy(FIELD))), weather, .85)
    chalk(a, join(*[a.rect(x * YX - .6, y - 2.4, x * YX + .6, y + 2.4) for x in range(1, 10) if x != 5 for y in (TOP + 4, yy(20.5), yy(FIELD - 20.5), yy(FIELD) - 4)]), weather, .8); return a.im
def number(d, weather=0):
    a = Art(22, 34, 4); m = a.text(11, 18, d, 34, CONDENSED); a.flat(m, (92, 122, 156) if weather == 3 else CHALK[0]); a.im.putalpha(a.im.getchannel('A').point(lambda v: 255 if v > 110 else 0)); return a.im
def zone(t):
    """a patch of end zone, 120 by 48"""
    j, tr, p = map(rgb, TEAMS[t]); c = darker(j, .82); return turf(120, 48, 0, 40 + t, lighter(c, .06), c)
def letters(t):
    j, tr, p = map(rgb, TEAMS[t]); a = Art(236, 62, 4); n = NAMES[t]; size = 50
    while ImageFont.truetype(CONDENSED, size * 4).getlength(n) > 228 * 4: size -= 1
    k = tr if abs(sum(tr) - sum(darker(j, .82))) > 180 else (250, 250, 246); m = a.text(118, 31, n, size, CONDENSED); a.gloss(m, k, k, flat=True, edge=darker(j, .3), ew=1.4); return a.im.rotate(90, expand=True)
def post():
    """goalposts, seen at an angle from the side of the field: the far upright up and to the right"""
    a = Art(40, 116, 6); y, d = (255, 222, 64), (200, 140, 10); g = lambda w, *q: a.gloss(a.line(w, *q), y, d, 1.4, INK, .9, .5)
    g(2.6, (33, 58), (33, 4)); g(3.8, (20, 112), (20, 70)); g(3.2, (7, 82), (33, 58)); g(3.0, (7, 82), (7, 24))
    a.gloss(a.rect(15.5, 90, 24.5, 113, 2.5), (230, 60, 50), (150, 20, 24), 2, INK, .9, .3); return a.im
def football(deg):
    a = Art(14, 14, 12); a.gloss(both(a.oval(7, 10.6, 8.6), a.oval(7, 3.4, 8.6)), (176, 96, 46), (92, 42, 18), 2.4, INK, .9, .9); a.flat(a.line(.9, (5, 6), (9, 6)), (255, 255, 255)); [a.flat(a.line(.6, (x, 5), (x, 7)), (255, 255, 255)) for x in (5.6, 7, 8.4)]
    a.turn(deg); return a.im
def dither(w, h, k):
    """a see-through dark oval: every other dot"""
    im = Image.new('RGBA', (w, h)); p = im.load()
    for y in range(h):
        for x in range(w):
            if ((x + .5 - w / 2) / (w / 2)) ** 2 + ((y + .5 - h / 2) / (h / 2)) ** 2 <= 1 and (x + y) % 2 == 0: p[x, y] = (8, 22, 12, 255)
    return im
def ringed(c): a = Art(30, 14, 10); a.gloss(cut(a.oval(15, 7, 14, 6), a.oval(15, 7, 11.6, 4.2)), c, darker(c, .7), 1, INK, .6, .4); return a.im
def tag(n, c=(255, 226, 70)):
    a = Art(15, 15, 12); a.gloss(a.oval(7.5, 7.5, 6.4), c, darker(c, .72), 2, INK, .9, .5); a.flat(a.text(7.5, 7.7, n, 10.5), INK); return a.im
def arrow(): a = Art(14, 10, 12); a.gloss(a.poly((1.5, 1.5), (12.5, 1.5), (7, 8.8)), (255, 240, 90), (240, 160, 20), 2, INK, .9, .5); return a.im
def pylon(c): a = Art(8, 14, 12); a.gloss(a.rect(2, 1.5, 6, 12.5, 1), c, darker(c, .6), 1.4, INK, .8, .4); return a.im
def crowd(weather, kind):
    """the stands behind the far sideline: 160 by 32"""
    a = Art(160, 32, 4); r = np.random.RandomState(90 + kind); a.im = shade_bg(160, 32, (34, 38, 52), (22, 24, 34), 4); C = [(226, 60, 50), (240, 240, 236), (60, 110, 214), (250, 200, 60), (90, 170, 90), (150, 90, 200), (240, 130, 50), (120, 126, 140)]
    for row in range(4):
        for i in range(20 + 1):
            x = i * 8 + (row % 2) * 4 + r.rand() * 1.6 - .8; y = 7 + row * 7; c = C[r.randint(len(C))]; s = SKIN[r.randint(4)]; up = r.rand() < (.18, .75)[kind]; f = .55 + row * .13
            for xx in (x, x - 160) if x > 155 else (x,):
                if up: a.gloss(a.line(1.4, (xx - 2, y + 2), (xx - 3, y - 4), ), darker(s, f), ew=.3, bevel=.6, shine=.1); a.gloss(a.line(1.4, (xx + 2, y + 2), (xx + 3, y - 4)), darker(s, f), ew=.3, bevel=.6, shine=.1)
                a.gloss(a.oval(xx, y + 5, 3.4, 4), darker(c, f), darker(c, f * .7), 1.4, INK, .4, .15); a.gloss(a.oval(xx, y - .4, 2.2, 2.4), darker(s, f), darker(s, f * .75), 1.2, INK, .4, .2)
    a.gloss(a.rect(0, 28.5, 160, 32), (70, 80, 100), (40, 46, 62), 1, INK, .5, .2); return a.im
def flake(): a = Art(4, 4, 12); a.flat(a.oval(2, 2, 1.5), (250, 252, 255)); return a.im
def drop(): a = Art(5, 12, 10); a.flat(a.line(.9, (4, 1), (1.2, 11)), (170, 196, 224)); return a.im
def strip(c, w=3): return Image.new('RGBA', (w, 267), c + (255,))
