"""ANetGridiron -- drawing tools for make_art.py: shapes with light on them, small
pictures in hand-picked colors, and packing.  Needs numpy, Pillow, DejaVu fonts and cjxl."""
import hashlib, math, pathlib, subprocess, sys, tempfile, zlib
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
ROOT = pathlib.Path(__file__).resolve().parent.parent
CELLS = [(8, 16), (9, 16), (8, 14), (8, 8)]; SW, SH = 72, 64; S = 6
SANS = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'; SERIF = '/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf'
# ---------------------------------------------------------------- shapes with light on them
class Art:
    """a canvas in units; every shape is lit from the upper left, with a dark edge"""
    def __init__(self, w=SW, h=SH, s=S): self.w, self.h, self.s = w, h, s; self.im = Image.new('RGBA', (w * s, h * s), (0, 0, 0, 0))
    def mask(self, f):
        m = Image.new('L', self.im.size); f(ImageDraw.Draw(m)); return m
    def p(self, *xy): return [(x * self.s, y * self.s) for x, y in xy]
    def poly(self, *xy): return self.mask(lambda d: d.polygon(self.p(*xy), fill=255))
    def oval(self, x, y, rx, ry=None): ry = ry or rx; s = self.s; return self.mask(lambda d: d.ellipse(((x - rx) * s, (y - ry) * s, (x + rx) * s, (y + ry) * s), fill=255))
    def rect(self, x0, y0, x1, y1, r=0): s = self.s; return self.mask(lambda d: d.rounded_rectangle((x0 * s, y0 * s, x1 * s - 1, y1 * s - 1), r * s, fill=255))
    def line(self, w, *xy):
        def f(d):
            q = self.p(*xy); r = w * self.s / 2; d.line(q, fill=255, width=round(w * self.s), joint='curve')
            for x, y in q: d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return self.mask(f)
    def curve(self, w, *c, n=40):
        """a stroke along a Bezier curve"""
        pts = []
        for i in range(n + 1):
            t = i / n; q = list(c)
            while len(q) > 1: q = [((1 - t) * a[0] + t * b[0], (1 - t) * a[1] + t * b[1]) for a, b in zip(q, q[1:])]
            pts.append(q[0])
        return self.line(w, *pts)
    def text(self, x, y, t, size, font=SANS): return self.mask(lambda d: d.text((x * self.s, y * self.s), t, font=ImageFont.truetype(font, round(size * self.s)), anchor='mm', fill=255))
    def gloss(self, m, top, bottom=None, bevel=3., edge=(20, 8, 6), ew=1., shine=.8, flat=False):
        """fill the mask: top to bottom color, rounded over `bevel` units"""
        s = self.s; box = m.getbbox()
        if not box: return self
        pad = int(4 * s); box = (max(0, box[0] - pad), max(0, box[1] - pad), min(m.width, box[2] + pad), min(m.height, box[3] + pad)); c = m.crop(box); a = np.asarray(c).astype(np.float32) / 255; h, w = a.shape
        ys = np.nonzero(a.max(1) > .5)[0]; y0, y1 = (ys[0], ys[-1] + 1) if len(ys) else (0, h); t = np.clip((np.arange(h) - y0) / max(1, y1 - y0), 0, 1)[:, None, None]; bottom = bottom or tuple(int(v * .55) for v in top)
        col = np.array(top, np.float32) * (1 - t) + np.array(bottom, np.float32) * t; col = np.broadcast_to(col, (h, w, 3)).copy()
        if not flat:
            z = sum(np.asarray(c.filter(ImageFilter.GaussianBlur(bevel * s * k))).astype(np.float32) / 255 * g for k, g in ((.25, .22), (.55, .33), (1., .45))); gy, gx = np.gradient(z * a); k = bevel * s * 1.5; n = 1 / np.sqrt(gx * gx * k * k + gy * gy * k * k + 1); lx, ly, lz = -.46, -.62, .64
            dot = (-gx * k * lx - gy * k * ly + lz) * n; col = col * np.clip(.52 + .78 * dot, .3, 1.5)[..., None]; hx, hy, hz = -.25, -.36, .9; sp = np.clip((-gx * k * hx - gy * k * hy + hz) * n, 0, 1) ** 36; rim = np.clip(1 - n * 1.02, 0, 1)
            sp = sp * (z < .93) + 0; col = col + 255 * shine * np.clip(sp - .35, 0, 1)[..., None] * 1.1 + 40 * rim[..., None] * (dot > .7)[..., None]
        if ew > 0:
            e = c.filter(ImageFilter.MaxFilter(max(1, int(ew * s)) * 2 + 1)); el = Image.new('RGBA', c.size, edge + (0,)); el.putalpha(e); self.im.alpha_composite(el, box[:2])
        out = Image.fromarray(np.clip(col, 0, 255).astype(np.uint8)).convert('RGBA'); out.putalpha(c); self.im.alpha_composite(out, box[:2]); return self
    def flat(self, m, c, ew=0): return self.gloss(m, c, c, flat=True, ew=ew)
    def glow(self, m, c, r=5., g=1.): b = m.filter(ImageFilter.GaussianBlur(r * self.s)); b = b.point(lambda v: min(255, int(v * g))); l = Image.new('RGBA', self.im.size, c + (0,)); l.putalpha(b); l.alpha_composite(self.im); self.im = l; return self
    def light(self, m, c, r=1.5, g=1.): b = m.filter(ImageFilter.GaussianBlur(r * self.s)).point(lambda v: min(255, int(v * g))); l = Image.new('RGBA', self.im.size, c + (0,)); l.putalpha(b); self.im.alpha_composite(l); return self
    def turn(self, deg, x=None, y=None): self.im = self.im.rotate(deg, Image.BICUBIC, center=((x if x is not None else self.w / 2) * self.s, (y if y is not None else self.h / 2) * self.s)); return self
def cut(a, b): return ImageChops.subtract(a, b)
def both(a, b): return ImageChops.darker(a, b)
def join(*m):
    o = m[0]
    for q in m[1:]: o = ImageChops.lighter(o, q)
    return o
def star(x, y, r, r2, n=5, a0=-90): return [(x + (r if i % 2 == 0 else r2) * math.cos(math.radians(a0 + i * 180 / n)), y + (r if i % 2 == 0 else r2) * math.sin(math.radians(a0 + i * 180 / n))) for i in range(2 * n)]
GOLD, GOLD2 = (255, 214, 92), (176, 100, 20)
def word(a, t, y, size, top=(255, 250, 220), bottom=(255, 200, 60), edge=(120, 16, 10), ew=1.8): return a.gloss(a.text(a.w / 2, y, t, size), top, bottom, bevel=1.2, edge=edge, ew=ew, shine=.4)
def shade_bg(w, h, top, bottom, s=2): t = np.linspace(0, 1, h * s)[:, None, None]; return Image.fromarray(np.broadcast_to(np.array(top) * (1 - t) + np.array(bottom) * t, (h * s, w * s, 3)).astype(np.uint8)).convert('RGBA')
def big(w, h, top, bottom): a = Art(w, h, 2); a.im = shade_bg(w, h, top, bottom); return a
def put(a, im, x, y, w=None, h=None):
    if w: im = im.resize((round(w * a.s), round(h * a.s)), Image.LANCZOS)
    a.im.alpha_composite(im, (max(0, round(x * a.s)), max(0, round(y * a.s)))) if x >= 0 and y >= 0 else a.im.paste(im, (round(x * a.s), round(y * a.s)), im)
def sym(m, i): a = Art(); SYM[m][i](a); return a.im
PAL = dict(k=((0, 0, 0), 16, 0), w=((255, 255, 255), 231, 15), s=((190, 192, 206), 251, 7), g=((104, 108, 126), 242, 8), r=((232, 40, 44), 196, 12), R=((140, 10, 30), 88, 4), o=((255, 140, 40), 208, 12), y=((255, 218, 84), 221, 14), Y=((196, 122, 24), 172, 6),
    e=((84, 214, 80), 77, 10), E=((24, 116, 44), 28, 2), c=((112, 222, 255), 117, 11), C=((20, 110, 140), 30, 3), b=((60, 124, 244), 33, 9), B=((22, 44, 136), 19, 1), p=((184, 96, 244), 135, 13), P=((84, 26, 144), 54, 5), n=((240, 190, 146), 223, 7), t=((136, 78, 36), 130, 6), T=((66, 38, 22), 235, 0),
    u=((60, 10, 34), 52, 0), U=((34, 6, 22), 233, 0), v=((40, 44, 62), 237, 8), V=((18, 20, 36), 234, 0), i=((30, 24, 74), 17, 1), m=((252, 246, 230), 230, 7), q=((82, 55, 33), 236, 0), x=((24, 27, 72), 17, 1), z=((22, 70, 90), 23, 1))
def pixels(g, bg): return np.array([[PAL[bg if c in '. ' else c][0] for c in r] for r in g.split('|')], np.uint8)
def nearest(a, keys=None):
    """a small picture in the hand-picked colors"""
    P = np.array([v[0] for v in PAL.values()], float); q = a.reshape(-1, 3).astype(float); l = lambda c: np.stack([c.mean(-1) * 1.4, (c[..., 0] - c[..., 2]) * .8, (c[..., 1] - (c[..., 0] + c[..., 2]) / 2) * .8], -1); return P[np.argmin(((l(q)[:, None] - l(P)[None]) ** 2).sum(-1), 1)].astype(np.uint8).reshape(a.shape)
def shrink(im, w, h): return np.array(im.convert('RGB').resize((w, h), Image.BOX))
FONT35 = dict(A='###|#.#|###|#.#|#.#', B='##.|#.#|##.|#.#|##.', C='###|#..|#..|#..|###', D='##.|#.#|#.#|#.#|##.', E='###|#..|##.|#..|###', G='###|#..|#.#|#.#|###', H='#.#|#.#|###|#.#|#.#', I='###|.#.|.#.|.#.|###', K='#.#|#.#|##.|#.#|#.#', L='#..|#..|#..|#..|###', M='#.#|###|###|#.#|#.#', N='##.|#.#|#.#|#.#|#.#', O='###|#.#|#.#|#.#|###', P='###|#.#|###|#..|#..', R='###|#.#|##.|#.#|#.#', S='###|#..|###|..#|###', T='###|.#.|.#.|.#.|.#.', U='#.#|#.#|#.#|#.#|###', V='#.#|#.#|#.#|#.#|.#.', Y='#.#|#.#|.#.|.#.|.#.')
FONT35["'"] = '#|#|.|.|.'; FONT35[' '] = '..|..|..|..|..'
class Px:
    """letters of PAL on a grid of half blocks"""
    def __init__(self, w, h, c='k'): self.g = [[c] * w for _ in range(h)]; self.w, self.h = w, h
    def box(self, x0, y0, x1, y1, c):
        for y in range(max(0, y0), min(self.h, y1 + 1)):
            for x in range(max(0, x0), min(self.w, x1 + 1)): self.g[y][x] = c
    def frame(self, x0, y0, x1, y1, c, d): self.box(x0, y0, x1, y0, c); self.box(x0, y0, x0, y1, c); self.box(x0, y1, x1, y1, d); self.box(x1, y0 + 1, x1, y1, d)
    def put(self, x, y, g):
        for j, r in enumerate(g.split('|')):
            for i, c in enumerate(r):
                if c not in '. ' and 0 <= x + i < self.w and 0 <= y + j < self.h: self.g[y + j][x + i] = c
    def word(self, t, y, ink):
        x = (self.w - sum(len(FONT35[q].split('|')[0]) + 1 for q in t) + 1) // 2
        for q in t: g = FONT35[q].split('|'); self.put(x, y, '|'.join(''.join(ink[j] if v == '#' else '.' for v in r) for j, r in enumerate(g))); x += len(g[0]) + 1
    def flat(self): return np.array([[PAL[c][0] for c in r] for r in self.g], np.uint8)
    def lit(self, keep='kwyrecbog'):
        """24-bit: the same with some light from above, on the big surfaces"""
        a = self.flat().astype(float); y = np.linspace(1.18, .8, self.h)[:, None]; k = np.array([[c in keep for c in r] for r in self.g]); return np.clip(np.where(k[..., None], a, a * y[..., None]), 0, 255).astype(np.uint8)
def size(im, cell, w, h): return im.resize((max(1, round(w * cell[0] / 8)), max(1, round(h * cell[1] / 16))), Image.LANCZOS)
def bt709(a): v = a.astype(np.float32) / 255; l = np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4); return np.clip(np.where(l < .018, 4.5 * l, 1.099 * np.power(np.maximum(l, 1e-6), .45) - .099) * 255 + .5, 0, 255).astype(np.uint8)
def few(rgb): return np.asarray(Image.fromarray(rgb).quantize(256, Image.MEDIANCUT, dither=Image.NONE).convert('RGB'))         # an uncompressed picture in 256 colors: a third of the size here
def ppm(rgb): return b'P6\n%d %d\n255\n' % (rgb.shape[1], rgb.shape[0]) + bt709(few(rgb)).tobytes()
def cjxl(rgb, d):
    with tempfile.TemporaryDirectory() as t: p = pathlib.Path(t); Image.fromarray(rgb).save(p / 'a.png'); subprocess.run(['cjxl', str(p / 'a.png'), str(p / 'a.jxl'), '-d', str(d), '-e', '7', '--num_threads=2'], check=True, capture_output=True); return (p / 'a.jxl').read_bytes()
def deflate(b): c = zlib.compressobj(9, zlib.DEFLATED, -15, 9); return c.compress(b) + c.flush()
def cstr(b):
    out = []
    for i in range(0, len(b), 100):
        t = []; r = b[i:i + 100]
        for j, c in enumerate(r): digit = j + 1 < len(r) and 48 <= r[j + 1] < 56; t.append(chr(c) if 32 <= c < 127 and c not in (34, 92, 63) else '\\%03o' % c if digit else '\\%o' % c)
        out.append('"' + ''.join(t) + '"')
    return '\n'.join(out)
