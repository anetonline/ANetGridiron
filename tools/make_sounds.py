#!/usr/bin/env python3
"""ANetGridiron sound effects: writes src/sound_data.c and src/sound_ids.h.
Every sound is built here from noise, ringing modes and moving
filters -- no recordings.  Needs numpy, and ffmpeg to pack them.

  python3 tools/make_sounds.py [--wav DIR]     (--wav: also save them, to listen)

They are 32 kHz mono IMA ADPCM .wav files, which every libsndfile reads.
SyncTERM keeps them in its cache, so each is sent once per BBS."""
import sys, subprocess, hashlib, pathlib, tempfile
import numpy as np
SR = 32000; ROOT = pathlib.Path(__file__).resolve().parent.parent
rng = np.random.RandomState(1)
def T(d): return np.arange(int(d * SR)) / SR
def noise(d): return rng.randn(int(d * SR))
def curve(d, *pts):
    """straight lines through (second, value)"""
    return np.interp(T(d), [p[0] for p in pts], [p[1] for p in pts])
def decay(d, t, a=.002): x = T(d); return np.minimum(1, x / a) * np.exp(-x / t)
def shape(x, gain):
    """filter that changes with time: gain(freqs, seconds) -> amplitude"""
    n, h = 1024, 256; w = np.hanning(n + 1)[:n]; p = np.concatenate([np.zeros(n), x, np.zeros(2 * n)]); out = np.zeros(len(p)); f = np.fft.rfftfreq(n, 1 / SR)
    for i in range(0, len(p) - n, h): out[i:i + n] += np.fft.irfft(np.fft.rfft(p[i:i + n] * w) * gain(f, max(0, (i - n / 2) / SR)), n) * w
    return out[n:n + len(x)] / 1.5
def band(x, c, octs=.6):
    """keep around c Hz (a number, or (second, Hz) points)"""
    c = [(0, c), (9, c)] if np.isscalar(c) else c; a, b = [p[0] for p in c], np.log2([p[1] for p in c]); return shape(x, lambda f, t: np.exp(-((np.log2(np.maximum(f, 10)) - np.interp(t, a, b)) / octs) ** 2))
def low(x, c): return shape(x, lambda f, t: 1 / (1 + (f / c) ** 4))
def high(x, c): return shape(x, lambda f, t: 1 - 1 / (1 + (f / c) ** 4))
def ring(d, modes, a=.0008):
    """struck metal, wood, glass: (Hz, seconds to die, loudness)"""
    x = T(d); return sum(g * np.sin(2 * np.pi * f * x + i) * np.exp(-x / t) for i, (f, t, g) in enumerate(modes)) * np.minimum(1, x / a)
def thump(d, f0, f1, t): x = T(d); f = f1 + (f0 - f1) * np.exp(-x / .025); return np.sin(2 * np.pi * np.cumsum(f) / SR) * decay(d, t)
def mix(d, *parts):
    """(second, loudness, sound)"""
    o = np.zeros(int(d * SR))
    for at, g, s in parts: i = int(at * SR); n = min(len(s), len(o) - i); o[i:i + n] += s[:n] * g
    return o
def n1(x): return x / (np.abs(x).max() + 1e-9)
def drive(x, k): return np.tanh(n1(x) * k) / np.tanh(k)
def room(x, t=.25, wet=.2, bright=4000):
    n = int(t * 3 * SR); ir = low(noise(t * 3) * np.exp(-np.arange(n) / SR / t), bright); ir[:int(.008 * SR)] = 0; ir /= np.sqrt((ir ** 2).sum()); m = len(x) + n; f = np.fft.rfft(x, 2 ** int(np.ceil(np.log2(m)))) * np.fft.rfft(ir, 2 ** int(np.ceil(np.log2(m)))); return x + np.fft.irfft(f)[:len(x)] * wet
def sweep(d, *pts): return 2 * np.pi * np.cumsum(curve(d, *pts)) / SR
def saw(ph): return 2 * ((ph / (2 * np.pi)) % 1) - 1
def steel(d, f, t): return ring(d, [(f * r, t * q, g) for r, q, g in ((1, 1, .6), (1.483, .8, .9), (2.09, .75, .8), (2.756, .6, .9), (3.41, .5, .6), (4.27, .42, .6), (5.404, .3, .5), (6.61, .25, .35), (7.9, .18, .3))])

# ---- the sounds ----
def tone(d, f, t, a=.004): return ring(d, [(f, t, 1), (f * 2, t * .6, .4), (f * 3, t * .4, .22), (f * 1.004, t, .5)], a)
def notes(d, *n): return mix(d, *[(t, g, tone(min(d - t, .9), f, .18)) for t, g, f in n])
def chord(d, t, *f): return sum(tone(d, x, t, .012) for x in f) / len(f)
def brass(d, f): p = sweep(d, (0, f * .985), (.05, f), (d, f)); return low(sum(np.sin(k * p) / k ** 1.1 for k in range(1, 9)), 2600) * curve(d, (0, 0), (.04, 1), (d * .75, .8), (d, 0))
def bad(): return low(saw(sweep(.2, (0, 150), (.2, 120))), 900) * curve(.2, (0, 0), (.01, 1), (.13, .8), (.2, 0))
def select(): return ring(.1, [(980, .014, 1), (1570, .01, .6)]) + .25 * n1(high(noise(.1), 1500)) * decay(.1, .004)

def throat(d, f0, seed, vowel):
    """one voice in a crowd"""
    r = np.random.RandomState(seed); w = 1 + .03 * np.sin(2 * np.pi * (4 + 2 * r.rand()) * T(d) + r.rand() * 6); return saw(2 * np.pi * np.cumsum(f0 * w * vowel) / SR + r.rand() * 6)
def people(d, rise, seed, n=26, low_=False):
    """a stadium: many voices and a roar of noise; rise: (second, pitch) points"""
    v = curve(d, *rise); r = np.random.RandomState(seed); x = sum(throat(d, (110 if low_ else 150) * 2 ** (r.rand() * 1.4), seed + i, v) * (.5 + r.rand()) for i in range(n)); return n1(band(x, 780 if not low_ else 460, .75)) * .55 + n1(band(noise(d), [(0, 700), (d * .4, 1300 if not low_ else 600), (d, 700)], 1.1)) * .75
def cheer(k): d = 3.1; env = curve(d, (0, 0), (.25, .9), (.8, 1), (1.8, .7), (d, 0)); return room(people(d, [(0, .8), (.5, 1.25), (d, 1.)], 100 + k * 40) * env + n1(sum(high(noise(d), 2500) * (np.sin(2 * np.pi * (5.2 + i * .37) * T(d) + i) > .82) for i in range(5))) * env * .22, .5, .3, 3500)
def groan(): d = 1.9; return room(people(d, [(0, 1.05), (.5, 1.), (d, .72)], 300, 24, True) * curve(d, (0, 0), (.18, 1), (.8, .8), (d, 0)), .5, .3, 1800)
def whistle(): d = .62; p = sweep(d, (0, 2750), (.04, 3050), (d, 3000)); trill = .55 + .45 * np.sin(2 * np.pi * 34 * T(d)); return room((np.sin(p) + .3 * np.sin(2 * p) + .12 * n1(band(noise(d), 3000, .3))) * trill * curve(d, (0, 0), (.02, 1), (.5, 1), (d, 0)), .25, .18)
def hit(v): return room(mix(.5, (0, 1, thump(.3, 190 - 25 * v, 55, .06)), (0, .6, n1(low(noise(.12), 1500)) * decay(.12, .022)), (.004, .45, ring(.12, [(640 + 90 * v, .014, 1), (1130, .01, .7), (1900 + 120 * v, .006, .5)])), (.05, .35, n1(band(noise(.25), 500, .8)) * decay(.25, .07))), .15, .15, 2600)
def snap(): return mix(.4, (0, .5, thump(.1, 160, 90, .02)), (.09, .6, n1(band(noise(.05), 1500, .7)) * decay(.05, .01)), (.13, .7, hit(2)[:int(.25 * SR)]), (.17, .5, hit(1)[:int(.2 * SR)]))
def throw(): d = .34; return n1(band(noise(d), [(0, 500), (.12, 1500), (d, 700)], .5)) * curve(d, (0, 0), (.07, 1), (d, 0))
def catch(): return mix(.2, (0, 1, n1(band(noise(.06), 900, .8)) * decay(.06, .012)), (0, .7, thump(.12, 210, 110, .022)))
def kick(): return room(mix(.45, (0, 1, thump(.3, 260, 72, .06)), (0, .55, n1(low(noise(.05), 2500)) * decay(.05, .009)), (.02, .3, n1(band(noise(.3), [(0, 700), (.3, 1500)], .5)) * decay(.3, .09))), .2, .16, 3000)
def horn(): d = 1.3; return room(low(sum(saw(sweep(d, (0, f), (d, f * .985))) for f in (185, 233, 277, 370)), 1500) * curve(d, (0, 0), (.04, 1), (1.05, .95), (d, 0)), .5, .3, 2500)
def drums_(): return room(mix(1.5, *[(t, g, n1(high(noise(.12), 1300)) * decay(.12, .03) + thump(.12, 240, 170, .03) * .8) for t, g in ((0, 1), (.18, .5), (.27, .6), (.36, 1), (.54, .5), (.63, .6), (.72, 1), (.81, .6), (.9, .7), (.99, .8), (1.08, 1.2))], *[(t, 1., thump(.3, 95, 48, .1)) for t in (0, .36, .72, 1.08)]), .3, .2, 4000)
def fanfare(): return room(mix(2.6, *[(t, .5, brass(l, f)) for t, l, f in ((0, .17, 392), (.18, .17, 523), (.36, .17, 659), (.54, .4, 784), (.98, .17, 659), (1.16, 1.2, 784), (1.16, 1.2, 523), (1.16, 1.2, 1047))], (0, .5, drums_())), .4, .25)
two = lambda f: [lambda: f(0), lambda: f(1)]
# id: (loudness, [the versions of it])
S = {'SNAP': (-22, [snap]), 'THROW': (-29, [throw]), 'CATCH': (-24, [catch]), 'HIT': (-18, [lambda: hit(0), lambda: hit(1), lambda: hit(2)]), 'KICK': (-18, [kick]), 'WHISTLE': (-26, [whistle]), 'CHEER': (-18, two(cheer)), 'GROAN': (-20, [groan]), 'HORN': (-20, [horn]), 'FANFARE': (-17, [fanfare]), 'DRUMS': (-19, [drums_]),
     'BAD': (-26, [bad]), 'TICK': (-30, [select]), 'SELECT': (-27, [select])}
def finish(x, db):
    """trim the silence, set how loud the loudest quarter second is, and round off the peaks"""
    x = x - x.mean(); k = np.nonzero(np.abs(x) > np.abs(x).max() * .003)[0]; x = x[max(0, k[0] - 16):k[-1] + 1].copy(); n = min(len(x), 320); x[-n:] *= np.linspace(1, 0, n); w = SR // 4; p = np.convolve(high(x, 60) ** 2, np.ones(w) / w); x = x * 10 ** (db / 20) / np.sqrt(p.max()); a = np.abs(x); return np.where(a > .6, np.sign(x) * (.6 + .36 * np.tanh((a - .6) / .36)), x)
def pack(x):
    with tempfile.TemporaryDirectory() as t:
        p = subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', str(SR), '-ac', '1', '-i', '-', '-c:a', 'adpcm_ima_wav', '-block_size', '512', '-bitexact', '-map_metadata', '-1', '-y', t + '/a.wav'], input=(np.clip(x, -1, 1) * 32767).astype('<i2').tobytes(), check=True); return open(t + '/a.wav', 'rb').read()
def main():
    out = ['/* ANetGridiron -- the sound effects.  Generated by tools/make_sounds.py: do not edit. */', '#include "sound_ids.h"', '']; tab = []; first = []; total = 0
    for name, (db, vs) in S.items():
        first.append((len(tab), len(vs)))
        for i, f in enumerate(vs):
            rng.seed(sum(name.encode()) * 7 + i); x = finish(f(), db); z = pack(x); total += len(z); ident = '%s%d' % (name.lower(), i)
            if '--wav' in sys.argv: d = pathlib.Path(sys.argv[sys.argv.index('--wav') + 1]); d.mkdir(parents=True, exist_ok=True); (d / (ident + '.wav')).write_bytes(z)
            sp = np.abs(np.fft.rfft(x)) ** 2; fr = np.fft.rfftfreq(len(x), 1 / SR); print('%-9s %.2fs peak %.2f center %5d Hz %6d bytes' % (ident, len(x) / SR, np.abs(x).max(), (sp * fr).sum() / sp.sum(), len(z)))
            out.append('static const unsigned char %s[] = {' % ident); out += [','.join(map(str, z[j:j + 32])) + ',' for j in range(0, len(z), 32)]; out.append('};'); tab.append('    { "anetgrid-%s-%s.wav", %s, %d },' % (ident, hashlib.sha256(z).hexdigest()[:8], ident, len(z)))
    out += ['const SoundFile g_sound_files[SOUND_FILES] = {'] + tab + ['};', '/* first file, how many versions */', 'const unsigned char g_sound_of[SFX_COUNT][2] = { %s };' % ', '.join('{ %d, %d }' % f for f in first), '']; (ROOT / 'src/sound_data.c').write_text('\n'.join(out))
    (ROOT / 'src/sound_ids.h').write_text('\n'.join(['/* ANetGridiron -- the sound effects.  Generated by tools/make_sounds.py: do not edit. */', '#ifndef AG_SOUND_IDS_H', '#define AG_SOUND_IDS_H', 'enum {'] + ['    SFX_%s,' % n for n in S] + ['    SFX_COUNT', '};', '#define SOUND_FILES %d' % len(tab), 'typedef struct { const char *file; const unsigned char *data; unsigned size; } SoundFile;', 'extern const SoundFile g_sound_files[SOUND_FILES];', 'extern const unsigned char g_sound_of[SFX_COUNT][2];', '#endif', '']))
    print('%d sounds, %d files, %d KB' % (len(S), len(tab), total // 1024))
if __name__ == '__main__': main()
