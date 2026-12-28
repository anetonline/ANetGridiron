#!/usr/bin/env python3
"""ANetGridiron -- all the art: writes src/hd_data.c and src/hd.h.

  python3 tools/make_art.py [--png DIR]      (--png: only save pictures, to look at)

Needs numpy, Pillow, DejaVu fonts and cjxl (libjxl-tools).  Everything is drawn
here.  Units: 8 to a column, 16 to a row.
HD: one sheet of sprites and a few pictures for each size of character cell
SyncTERM's screen modes have, as JPEG XL (for SyncTERMs that decode it) and PPM
(for the rest), and a PBM mask: SyncTERM ignores a JXL's alpha.  PPM samples are
BT.709-encoded (SyncTERM decodes them so), the JXL is sRGB.
Half blocks: the same things an eighth the size, drawn dot by dot."""
from field import *
import scenes
# every color the half blocks use: the color, its twin in 256 colors, and in 16
DOS_J, DOS_T, DOS_P = [3, 1, 8, 4, 6, 1, 9, 0, 6, 5, 12, 11], [14, 10, 12, 14, 0, 7, 12, 13, 7, 14, 1, 1], [15, 1, 7, 15, 7, 7, 15, 8, 7, 14, 1, 15]
X_J, X_T, X_P = [30, 54, 60, 160, 130, 19, 32, 234, 94, 89, 202, 117], [221, 113, 202, 221, 234, 253, 209, 141, 223, 214, 17, 17], [231, 54, 252, 231, 223, 253, 231, 245, 223, 214, 17, 231]
LO = dict(PAL)
for i in range(12):
    for k, d, x, n in (('j', DOS_J, X_J, 0), ('t', DOS_T, X_T, 1), ('p', DOS_P, X_P, 2)): LO['%s%d' % (k, i)] = (rgb(TEAMS[i][n]), x[i], d[i])
for i, (a, b, xa, xb, d) in enumerate((((50, 132, 52), (44, 122, 47), 28, 28, 2), ((26, 88, 50), (22, 78, 45), 22, 22, 2), ((56, 112, 56), (50, 102, 50), 65, 65, 2), ((228, 236, 242), (208, 220, 232), 255, 254, 7))): LO['g%d' % i] = (a, xa, d); LO['h%d' % i] = (b, xb, d)
LO.update(l0=((240, 246, 236), 231, 15), l1=((200, 218, 214), 252, 15), l2=((206, 218, 200), 252, 15), l3=((120, 146, 176), 110, 9), n0=((96, 172, 94), 71, 10), n1=((64, 132, 88), 65, 10), n2=((98, 148, 94), 108, 10), n3=((168, 188, 208), 152, 9), q0=((84, 162, 84), 71, 10), q1=((54, 120, 78), 65, 10), q2=((88, 138, 86), 108, 10), q3=((160, 182, 204), 152, 9),
          o0=((28, 60, 34), 22, 0), o1=((18, 40, 30), 233, 0), o2=((46, 54, 42), 236, 0), o3=((170, 184, 198), 249, 8), los=((40, 110, 240), 27, 9), togo=((255, 224, 50), 226, 14), leather=((170, 88, 40), 130, 6), gold=((255, 216, 60), 220, 14), glove=((250, 250, 250), 231, 15), shade=((20, 52, 26), 22, 0))
for i in range(12): c = darker(rgb(TEAMS[i][0]), .82); LO['z%d' % i] = (c, X_J[i], DOS_J[i])
LO.update(scenes.COLORS)
COL = {k: v[0] for k, v in LO.items()}
def lo(rows, key):
    """rows of one-letter dots; key: letter -> a color of LO, anything else see-through"""
    g = rows.split('|'); a = np.zeros((len(g), len(g[0]), 3), np.uint8); m = np.zeros(a.shape[:2], bool)
    for y, r in enumerate(g):
        for x, c in enumerate(r):
            if c in key: a[y, x] = COL[key[c]]; m[y, x] = True
    return a, m
def box(w, h, c): return np.full((h, w, 3), COL[c], np.uint8), np.ones((h, w), bool)
# h helmet, f face, w its mask, j jersey, p pants, n hands, k shoes: 7 across, 6 down, the feet at the bottom
MEN = dict(
    STANCE='.......|....hh.|.jjhhfw|pjjjjf.|pp.jn..|k.k.n..',
    STAND ='..hhh..|..hhfw.|.jjjj..|.njjn..|..pp...|..kk...',
    RUN0  ='...hhh.|...hhfw|.njjjj.|..jjjn.|.ppp...|k...kk.',
    RUN1  ='...hhh.|...hhfw|..jjjj.|..jnj..|..ppp..|..k.k..',
    RUN2  ='...hhh.|...hhfw|.jjjjn.|.njjj..|..pppp.|.kk...k',
    RUN3  ='...hhh.|...hhfw|..jjjj.|..jjn..|..pp...|...kk..',
    BLOCK ='...hhh.|...hhfw|.jjjjnn|.jjjj..|.ppp...|k..k...',
    THROW ='.n.hhh.|.jjhhfw|..jjjj.|..jjj.n|..ppp..|.k..k..',
    CATCH ='...hhhn|...hhfn|.jjjjj.|.jjj...|..ppp..|.k..k..',
    DOWN  ='.......|.......|.......|.......|k.pjjhh|.kpjjhf',
    CHEER ='n.hhh.n|j.hhf.j|.jjjjj.|..jjj..|..ppp..|..k.k..')
def small_ten(w):
    a = np.zeros((36, 15, 3), np.uint8); a[:, :7] = COL['g%d' % w]; a[:, 7:] = COL['h%d' % w]; a[:, 0] = COL['q%d' % w]; a[:, 7] = COL['q%d' % w]
    for x in (2, 4, 9, 11, 13):
        for y in (14, 21): a[y, x] = COL['q%d' % w]
    a[0] = a[35] = COL['o%d' % w]; a[1] = a[34] = COL['l%d' % w]; return a, np.ones((36, 15), bool)
def small_crowd(kind):
    r = np.random.RandomState(5 + kind); a = np.zeros((4, 20, 3), np.uint8); keys = ['R', 's', 'B', 'Y', 'P', 'g', 't', 'E'] + ['w', 'y'] * kind; a[:] = COL['v']
    for y in range(3):
        for x in range(20):
            if (x + y) % 2 == 0 or kind and r.rand() < .5: a[y, x] = COL[keys[r.randint(len(keys))]]
    a[3] = COL['g']; return a, np.ones((4, 20), bool)
def digit(c, w): return lo('|'.join(FONT35D[c]), {'#': 'n%d' % w})
FONT35D = {'0': ('###', '#.#', '#.#', '#.#', '###'), '1': ('.#.', '##.', '.#.', '.#.', '###'), '2': ('###', '..#', '###', '#..', '###'), '3': ('###', '..#', '.##', '..#', '###'), '4': ('#.#', '#.#', '###', '..#', '..#'), '5': ('###', '#..', '###', '..#', '###')}
def main():
    png = pathlib.Path(sys.argv[sys.argv.index('--png') + 1]) if '--png' in sys.argv else None; names = []
    def add(n, im, w, h, small): names.append((n, im.convert('RGBA'), w, h, small))
    for t in range(12):
        for away in range(2):
            for pose in POSES:
                key = dict(h=('t%d' if not away else 'j%d') % t, j='j%d' % t if not away else 'w', p='p%d' % t if not away or t in (1, 7, 10) else 'j%d' % t, n='n', f='n', w='w', k='k')
                add('PLAYER' if (t, away, pose) == (0, 0, POSES[0]) else None, player(t, away, pose), PW, PH, lo(MEN[pose], key))
    for w in range(4): add('FIELD' if not w else None, ten(w), 120, FH, small_ten(w))
    for t in range(12): add('ZONE' if not t else None, zone(t), 120, 48, box(15, 6, 'z%d' % t))
    for t in range(12):
        big = (sum(COL['z%d' % t]) + 0) < 470; code = ['RAY', 'OWL', 'WLF', 'TBD', 'CPR', 'SEN', 'BAR', 'PHM', 'MAM', 'CYC', 'FHK', 'GLC'][t]; F = dict(FONT35, F='###|#..|##.|#..|#..', W='#.#|#.#|###|###|#.#')
        add('LETTERS' if not t else None, letters(t), 62, 236, lo('...|...|...|...|...|' + '|...|...|...|'.join(F[c] for c in code), {'#': 't%d' % t if abs(sum(COL['t%d' % t]) - sum(COL['z%d' % t])) > 180 else 'w'}))
    for w in (0, 3):
        for d in '012345': add('DIGIT' if (w, d) == (0, '0') else None, number(d, w), 22, 34, digit(d, 0 if not w else 3))
    add('POST', post(), 40, 116, lo('....y|....y|....y|y...y|y...y|y...y|y..yy|yyyy.|yyy..|..y..|..y..|..y..|..r..|..r..', dict(y='gold', r='r')))
    for i, d in enumerate((-25, 20, 65, 110)): add('BALL' if not i else None, football(d), 14, 14, lo('ll|..', dict(l='leather')) if i % 2 == 0 else lo('l.|l.', dict(l='leather')))
    add('SHADE', dither(24, 8, 0), 24, 8, lo('...', {})); add('SHADE_BALL', dither(12, 6, 0), 12, 6, lo('s', dict(s='shade')))
    add('RING', ringed((255, 230, 60)), 30, 14, lo('yyyy', dict(y='gold'))); add('RING_FOE', ringed((255, 120, 90)), 30, 14, lo('rrrr', dict(r='r'))); add('SPOT', ringed((255, 255, 255)), 30, 14, lo('w..w', dict(w='w')))
    for n in '12345': add('TAG' if n == '1' else None, tag(n), 15, 15, lo('.', {}))
    add('ARROW', arrow(), 14, 10, lo('yy', dict(y='gold')))
    for n, c, k in (('LINE_LOS', (40, 110, 240), 'los'), ('LINE_TOGO', (255, 220, 40), 'togo')): add(n, strip(c), 3, 267, box(1, 33, k))
    add('PYLON', pylon((255, 120, 30)), 8, 14, lo('o|o', dict(o='o'))); add('PYLON_TOGO', pylon((255, 220, 40)), 8, 14, lo('y|y', dict(y='gold')))
    for k in range(2): add('CROWD' if not k else None, crowd(0, k), 160, 32, small_crowd(k))
    add('FLAKE', flake(), 4, 4, lo('w', dict(w='w'))); add('DROP', drop(), 5, 12, lo('c', dict(c='c')))
    for n, im, w, h, s in scenes.sprites(COL, lo): add(n, im, w, h, s)
    PICS = scenes.pictures(COL)                                              # name, picture, height in units, small, small flat
    if png:
        png.mkdir(parents=True, exist_ok=True)
        for n, im, h, a, b in PICS:
            im.convert('RGB').save(png / (n.lower() + '.png')); o = Image.new('RGB', (640, h * 2 + 6)); o.paste(im.convert('RGB').resize((640, h), Image.LANCZOS)); o.paste(Image.fromarray(a).resize((640, h), Image.NEAREST), (0, h + 6)); o.save(png / (n.lower() + '-both.png'))
        return
    out = ['/* ANetGridiron -- the art.  Generated by tools/make_art.py: do not edit. */', '#include "hd.h"', '']; table = []; ptable = []; tag_ = lambda b: hashlib.sha256(b).hexdigest()[:10]
    for cell in CELLS:
        SHEET_W = 128 * cell[0]; L = []; info = []
        for n, im, w, h, s in names:
            a = np.asarray(crisp(im, max(1, round(w * cell[0] / 8)), max(1, round(h * cell[1] / 16)))); m = a[..., 3] >= 128; ys, xs = np.nonzero(m.any(1))[0], np.nonzero(m.any(0))[0]; y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1; info.append((x0, y0, a.shape[1])); L.append(a[y0:y1, x0:x1])
        order = sorted(range(len(L)), key=lambda i: (-L[i].shape[0], i)); rect = [None] * len(L); x = y = rh = 0; free = []
        for i in order:                                                       # shelves; what's left over a low sprite takes others
            h, w = L[i].shape[:2]
            for k, (fx, fy, fw, fh) in enumerate(free):
                if w <= fw and h <= fh:
                    rect[i] = (fx, fy, w, h); free.pop(k)
                    if fh - h > 3: free.append((fx, fy + h, w, fh - h))
                    if fw - w > 3: free.append((fx + w, fy, fw - w, fh))
                    break
            if rect[i]: continue
            if x + w > SHEET_W: free.append((x, y, SHEET_W - x, rh)); x = 0; y += rh; rh = 0
            rect[i] = (x, y, w, h); rh = max(rh, h)
            if rh - h > 3: free.append((x, y + h, w, rh - h))
            x += w
        H = y + rh; pic = np.zeros((H, SHEET_W, 3), np.uint8); mask = np.zeros((H, SHEET_W), bool)
        for i, a in enumerate(L):
            x, y, w, h = rect[i]; pic[y:y + h, x:x + w] = np.where(a[..., 3:] > 0, a[..., :3], 0); mask[y:y + h, x:x + w] = a[..., 3] >= 128
        k = '%dX%d' % cell; P = b'P6\n%d %d\n255\n' % (SHEET_W, H) + bt709(pic & 0xF8 | pic >> 5).tobytes(); z = deflate(P); J = cjxl(pic, .7); B = b'P4\n%d %d\n' % (SHEET_W, H) + np.packbits(mask, 1).tobytes(); out.append('static const HdRect RECT%s[HD_COUNT] = {\n%s\n};' % (k, ',\n'.join('    { %d, %d, %d, %d, %d, %d, %d }' % (r + i) for r, i in zip(rect, info))))
        for n, v in (('PPMZ', z), ('PBM', B), ('JXL', J)): out.append('static const unsigned char %s%s[] =\n%s;' % (n, k, cstr(v)))
        table.append('    { %d, %d, RECT%s, "anetgrid-%s.ppm", "anetgrid-%s.pbm", "anetgrid-%s.jxl", PPMZ%s, PBM%s, JXL%s, %d, %d, %d, %d }' % (*cell, k, tag_(P), tag_(B), tag_(J), k, k, k, len(z), len(P), len(B), len(J))); row = []
        for n, im, h, a, b in PICS:
            q = np.asarray(size(im.convert('RGB'), cell, 640, h)); j = cjxl(q, 1.0); p = ppm(q); z2 = deflate(p); out.append('static const unsigned char P%s%s[] =\n%s;\nstatic const unsigned char J%s%s[] =\n%s;' % (n, k, cstr(z2), n, k, cstr(j))); row.append('{ "anetgrid-%s.ppm", "anetgrid-%s.jxl", P%s%s, J%s%s, %d, %d, %d, %d, %d }' % (tag_(p), tag_(j), n, k, n, k, len(z2), len(p), len(j), q.shape[1], q.shape[0]))
        ptable.append('    { ' + ',\n      '.join(row) + ' }'); print('%s: sheet %dx%d PPM %d (packed %d) JXL %d; pictures %s' % (k, SHEET_W, H, len(P), len(z), len(J), [r.split(', ')[-3] for r in row]), flush=True)
    def dots(name, a, al=None): v = [0 if al is not None and not al[i // a.shape[1], i % a.shape[1]] else 0x1000000 | int(c[0]) << 16 | int(c[1]) << 8 | int(c[2]) for i, c in enumerate(a.reshape(-1, 3))]; out.extend(['static const unsigned %s[] = {' % name] + [','.join(map(str, v[i:i + 16])) + ',' for i in range(0, len(v), 16)] + ['};'])
    rows = []
    for i, (n, im, w, h, a) in enumerate(names): dots('LO%d' % i, *a); rows.append('    { %d, %d, LO%d, LO%d }' % (a[0].shape[1], a[0].shape[0], i, i))
    out += ['const LoArt g_lo[HD_COUNT] = {', ',\n'.join(rows), '};']; rows = []
    for n, im, h, a, b in PICS: dots('LO_' + n, a); dots('FLAT_' + n, b); rows.append('    { 80, %d, LO_%s, FLAT_%s }' % (a.shape[0], n, n))
    tw = {}
    for c, x, d in LO.values(): tw.setdefault(0x1000000 | c[0] << 16 | c[1] << 8 | c[2], (x, d))
    out += ['const LoArt g_lo_picture[PIC_COUNT] = {', ',\n'.join(rows), '};', 'const Twin g_twin[TWINS] = {', ',\n'.join('    { %d, %d, %d }' % (c, x, d) for c, (x, d) in tw.items()), '};', 'const HdSheet g_hd_sheets[HD_SHEETS] = {', ',\n'.join(table), '};', 'const HdPicture g_hd_picture[HD_SHEETS][PIC_COUNT] = {', ',\n'.join(ptable), '};', 'const HdSheet *g_hds = &g_hd_sheets[0];', '']; (ROOT / 'src/hd_data.c').write_text('\n'.join(out))
    (ROOT / 'src/hd.h').write_text('\n'.join(['/* ANetGridiron -- the art (src/hd_data.c).  Generated by tools/make_art.py: do not edit. */', '#ifndef AG_HD_H', '#define AG_HD_H', '', 'typedef struct { short x, y, w, h, ox, oy, fw; } HdRect;     /* ox, oy: where it was in the whole picture, fw wide, before its empty edges were cut off */', '',
        '/* Several in a row: PLAYER POSES for each team at home, then away, then the next team;', ' * FIELD four weathers; ZONE and LETTERS twelve teams; DIGIT 0-5, then 0-5 for snow; BALL', ' * four turns; TAG five; CROWD sitting, cheering. */', 'enum { ' + ', '.join('POSE_' + p for p in POSES) + ', POSES };', 'enum {'] + ['    HD_%s = %d,' % (n[0], i) for i, n in enumerate(names) if n[0]] + ['    HD_COUNT = %d' % len(names), '};', 'enum { %s, PIC_COUNT };' % ', '.join('PIC_' + p[0] for p in PICS),
        '#define FIELD_TOP_GAP %d                       /* units: 1/8 of a column, 1/16 of a row */' % TOP, '#define FIELD_TALL %d' % FH, '#define YARD_X %d' % YX, '#define YARD_Y %d' % YY, '#define MAN_W %d' % PW, '#define MAN_H %d' % PH, '',
        '/* one sheet for each size of SyncTERM character cell */', 'typedef struct {', '    int cw, ch;                                    /* the cell in pixels */', '    const HdRect *rect;                            /* [HD_COUNT] */', '    const char *ppm_file, *pbm_file, *jxl_file;    /* the names in the cache */', '    const unsigned char *ppmz, *pbm, *jxl;         /* ppmz: deflated */', '    unsigned ppmz_size, ppm_size, pbm_size, jxl_size;', '} HdSheet;',
        'typedef struct { const char *ppm_file, *jxl_file; const unsigned char *ppmz, *jxl; unsigned ppmz_size, ppm_size, jxl_size; int w, h; } HdPicture;', 'typedef struct { int w, h; const unsigned *px, *flat; } LoArt;       /* half-block pixels: a Color, 0 see-through; flat: for 256 and 16 colors */', 'typedef struct { unsigned rgb; unsigned char x256, dos; } Twin;       /* hand-picked colors */', '#define TWINS %d' % len(tw), 'extern const Twin g_twin[TWINS];', '#define HD_SHEETS %d' % len(CELLS), 'extern const HdSheet g_hd_sheets[HD_SHEETS];', 'extern const HdPicture g_hd_picture[HD_SHEETS][PIC_COUNT];', 'extern const HdSheet *g_hds;                           /* the one in use (caps.c) */', 'extern const LoArt g_lo[HD_COUNT], g_lo_picture[PIC_COUNT];', '#endif', '']))
if __name__ == '__main__': main()
