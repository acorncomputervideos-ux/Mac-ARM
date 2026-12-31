"""The studio that VECTOR's music is recorded in (original code): real players,
note by note, out of recordings that their makers gave to everybody (CC0):

    vcsl        github.com/sgossner/VCSL        drums, percussion, mallets, piano, saxophone
    VSCO-2-CE   github.com/sgossner/VSCO-2-CE   strings, brass, woodwinds, harp
    guitars     github.com/freepats             electric-bass-YR, electric-guitar-FSBS-clean,
                                                electric-guitar-FSBS-dist2, spanish-classical-guitar

and a few synthesisers made here. music.py has the notes. None of the
recordings are in this project, only the music made with them. Every piece
goes round without a seam: all that is done to the sound is done in a ring.
"""
import glob
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

import numpy as np

RATE = 44100
TAU = 2 * np.pi
SEMI = dict(c=0, d=2, e=4, f=5, g=7, a=9, b=11)
WHERE = os.environ.get("VECTOR_SAMPLES", ".")


def note(s):
    m = re.fullmatch(r"([a-gA-G])([#b]?)(-?\d)", s)
    return SEMI[m[1].lower()] + (m[2] == "#") - (m[2] == "b") + 12 * (int(m[3]) + 1)


def read(path):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "f32le", "-ac", "2", "-ar", str(RATE), "-"], capture_output=True, check=True)
    return np.frombuffer(r.stdout, np.float32).reshape(-1, 2).copy()


def readied(path):
    a = read(path)
    p = np.abs(a).max(1)
    a = a[max(int(np.argmax(p > p.max() * .03)) - 60, 0):]
    return a, pitch(a)


def readings(paths):
    with ThreadPoolExecutor(6) as t:
        return list(t.map(readied, paths))


def pitch(a):                                   # how high a recording is, in semitones (after YIN); None: can't tell
    x = a.mean(1)[int(.12 * RATE):int(.52 * RATE)]
    if len(x) < 8000:
        return None
    x = x - x.mean()
    n, top = len(x), 1400
    f = np.fft.rfft(x, 2 * n)
    r = np.fft.irfft(np.abs(f) ** 2)[:top]
    e = np.concatenate(([0], np.cumsum(x ** 2)))
    d = np.maximum(e[n] - e[:top] * 1 + e[n - np.arange(top)] - 2 * r, 0)
    q = d[1:] * np.arange(1, top) / np.maximum(np.cumsum(d[1:]), 1e-12)
    low = np.where(q[14:] < .2)[0]
    k = 14 + (low[0] if len(low) else int(np.argmin(q[14:])))
    while k + 1 < len(q) and q[k + 1] < q[k]:
        k += 1
    if q[k] > .45 or not 0 < k < len(q) - 1:
        return None
    den = q[k - 1] - 2 * q[k] + q[k + 1]
    k = k + 1 + (.5 * (q[k - 1] - q[k + 1]) / den if den else 0)
    return 69 + 12 * np.log2(RATE / k / 440)


class Sampled:
    """An instrument. `layers`: patterns, the softest first. kind: 'held' (it stops when it is let go) or 'struck' (it rings)."""
    def __init__(self, where, layers, kind="struck", rel=.12, octave=None, names=None, floor=0):
        self.kind, self.rel, self.floor, self.layers = kind, rel, floor, []
        self.turn, off = 0, []
        for pat in layers if isinstance(layers, (list, tuple)) else [layers]:
            got, find = {}, []
            for f in sorted(glob.glob(os.path.join(WHERE, glob.escape(where), "**", "*.flac"), recursive=True)):
                b = os.path.basename(f)[:-5]
                m = re.search(r"(?:^|_)([A-G]#?)(-?\d)(?=_|$)", b)
                n = names(b) if names else note(m[1] + m[2]) if m else None
                if re.search(pat, b) and n is not None:
                    find.append((f, n))
            for (f, n), (a, h) in zip(find, readings([f for f, _ in find])):
                if h is not None:
                    off.append(h - n)
                w = a[:int(RATE * (1.0 if kind == "held" else .35))]
                got.setdefault(n, []).append((a / max(np.sqrt((w ** 2).mean()) * 4, 1e-6), h))
            if not got:
                raise SystemExit("no recordings in %s like %s" % (where, pat))
            self.layers.append(got)
        up = octave if octave is not None else int(round(np.median(off) / 12)) if off else 0
        self.up = up * 12
        self.layers = [{n + self.up: [(a, float(np.clip(n + self.up - h, -.6, .6)) if h is not None and abs(n + self.up - h) < .7 else 0.0) for a, h in v] for n, v in g.items()} for g in self.layers]
        self.spread = [round(o - 12 * round(o / 12), 2) for o in off]

    def play(self, m, d, vel, rs, bend=None):
        g = self.layers[min(int(vel * len(self.layers)), len(self.layers) - 1)]
        while m < self.floor:
            m += 12
        n = min(g, key=lambda k: (abs(k - m), k))
        self.turn += 1
        a, cents = g[n][self.turn % len(g[n])]
        long = d + self.rel * 3 if self.kind == "held" else len(a) / RATE
        long = min(long, len(a) / RATE * 2 ** ((n - m) / 12) - .01)
        k = int(long * RATE)
        ratio = 2 ** ((m - n + cents) / 12)
        if bend is None:
            pos = np.arange(k) * ratio
        else:
            pos = np.cumsum(ratio * 2 ** (bend(np.arange(k) / RATE) / 12))
        pos = pos[pos < len(a) - 3]
        i = pos.astype(int)
        f = (pos - i).astype(np.float32)[:, None]
        p0, p1, p2, p3 = a[np.maximum(i - 1, 0)], a[i], a[i + 1], a[i + 2]
        o = p1 + .5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)))
        t = np.arange(len(o)) / RATE
        if self.kind == "held" or d < 0:
            o = o * np.where(t < d, 1, np.exp(-(t - d) / self.rel * 2.3)).astype(np.float32)[:, None]
        o[-400:] *= np.linspace(1, 0, min(400, len(o)), dtype=np.float32)[:, None] if len(o) >= 400 else 0
        return o


class Hits:
    """Things without a note: each has its own name."""
    def __init__(self, **what):
        self.g = {}
        for k, (where, pat) in what.items():
            fs = [f for f in sorted(glob.glob(os.path.join(WHERE, glob.escape(where), "**", "*.flac"), recursive=True)) if re.search(pat, os.path.basename(f))]
            if not fs:
                raise SystemExit("no recordings in %s like %s" % (where, pat))
            self.g[k] = []
            for f in fs:
                a = read(f)
                p = np.abs(a).max(1)
                a = a[max(int(np.argmax(p > p.max() * .05)) - 40, 0):]
                self.g[k].append(a / max(np.abs(a).max(), 1e-6))
        self.turn = 0

    def play(self, k, d, vel, rs, bend=None):
        self.turn += 1
        a = self.g[k][self.turn % len(self.g[k])]
        if d > 0:                               # damped
            t = np.arange(len(a)) / RATE
            a = a[t < d + .3] * np.where(t < d, 1, np.exp(-(t - d) * 24))[t < d + .3, None]
        return a * (.35 + .65 * vel)


class Synth:
    """Harmonics, with a filter that moves. shape(k) how loud each is; the filter opens to `hi` and closes to `lo` (in harmonics) at `rate`."""
    def __init__(self, shape, lo, hi, rate, a=.004, rel=.08, det=(0,), wide=0., sus=1., decay=0., sub=0., vib=0., fm=0.):
        self.__dict__.update(shape=shape, lo=lo, hi=hi, rate=rate, a=a, rel=rel, det=det, wide=wide, sus=sus, decay=decay, sub=sub, vib=vib, fm=fm)

    def play(self, m, d, vel, rs, bend=None):
        f = 440 * 2 ** ((m - 69) / 12)
        n = int(RATE * (d + self.rel * 3))
        t = np.arange(n, dtype=np.float32) / RATE
        w = np.zeros(n, np.float32)
        if bend is not None:
            w = np.cumsum(2 ** (bend(t) / 12) - 1).astype(np.float32) / RATE
        if self.vib:
            w = w + (self.vib * np.sin(TAU * 5.3 * t) * np.clip((t - .22) / .25, 0, 1) / 340).astype(np.float32)
        cut = self.lo + (self.hi * (.55 + .45 * vel) - self.lo) * np.exp(-t * self.rate)
        o = np.zeros((n, 2), np.float32)
        ks = [k for k in range(1, 60) if k * f < 15000 and self.shape(k)]
        for j, c in enumerate(self.det):
            side = 0 if len(self.det) == 1 else self.wide * (2 * j / (len(self.det) - 1) - 1)
            ph0, x = rs.rand() if len(self.det) > 1 else 0, np.zeros(n, np.float32)
            base = (t + w) * f * 2 ** (c / 1200) + ph0
            for k in ks:
                g = 1 / (1 + (k / cut) ** 4)
                if g.max() < .003:
                    break
                x += self.shape(k) * g * np.sin(TAU * ((base * k) % 1)).astype(np.float32)
            o[:, 0] += x * np.sqrt(.5 - .5 * side)
            o[:, 1] += x * np.sqrt(.5 + .5 * side)
        if self.sub:
            o += (self.sub * np.sin(TAU * ((t + w) * f % 1))).astype(np.float32)[:, None]
        e = np.clip(t / self.a, 0, 1) * (self.sus + (1 - self.sus) * np.exp(-t * self.decay)) * np.where(t < d, 1, np.exp(-(t - d) / self.rel * 2.3)) * np.clip((n / RATE - t) / .01, 0, 1)
        return o * e.astype(np.float32)[:, None] * .4 / np.sqrt(len(self.det))


class Drum:
    """A kick and a snare with some electricity in them, to go under the real ones."""
    def play(self, k, d, vel, rs, bend=None):
        if k in ("kick", "boom"):
            slow = 1 if k == "kick" else .45
            t = np.arange(int(RATE * .5 / slow)) / RATE
            f = 54 * t + 3.4 * (1 - np.exp(-t * 42 * slow)) / slow ** .5 + .5 * (1 - np.exp(-t * 300))
            x = np.sin(TAU * f) * np.exp(-t * 8.5 * slow) + .22 * np.exp(-t * 260) * np.sin(TAU * 1900 * t)
            x = np.tanh(x * 1.7) * .8
        elif k == "crack":
            t = np.arange(int(RATE * .3)) / RATE
            z = rs.randn(len(t))
            z = z - np.convolve(z, np.ones(24) / 24, "same")
            x = np.tanh(1.3 * (z * .5 * np.exp(-t * 19) + np.sin(TAU * (178 * t + .9 * (1 - np.exp(-t * 60)))) * np.exp(-t * 22))) * .8
        elif k == "swell":                      # air, rising
            t = np.arange(int(RATE * d)) / RATE
            z = np.fft.rfft(rs.randn(len(t)))
            q = np.fft.rfftfreq(len(t), 1 / RATE)
            hi = np.fft.irfft(z * np.exp(-((np.log2(np.maximum(q, 1) / 5200)) / .8) ** 2), len(t))
            lo = np.fft.irfft(z * np.exp(-((np.log2(np.maximum(q, 1) / 1300)) / .7) ** 2), len(t))
            r = t / d
            x = (lo / lo.std() * (1 - r) + hi / hi.std() * r) * .18 * r ** 2.4 * np.clip((d - t) / .02, 0, 1)
        else:
            raise KeyError(k)
        return np.repeat((x * (.3 + .7 * vel)).astype(np.float32)[:, None], 2, 1)


# ---- what is done to the sound, all of it in a ring ----
def shaped(a, f_gain):
    f = np.fft.rfftfreq(len(a), 1 / RATE)
    return np.fft.irfft(np.fft.rfft(a, axis=0) * f_gain(np.maximum(f, 1))[:, None], len(a), axis=0).astype(np.float32)


def eq(low=0, high=0, bells=()):                # low, high: where it starts and stops; bells: (hertz, dB, octaves)
    def g(f):
        o = np.ones_like(f)
        if low:
            o /= np.sqrt(1 + (low / f) ** 6)
        if high:
            o /= np.sqrt(1 + (f / high) ** 6)
        for at, db, wide in bells:
            o *= 10 ** (db / 20 * np.exp(-(np.log2(f / at) / wide) ** 2))
        return o
    return g


HOP = 64


def follow(a, up, down):                        # how loud it is just now, every HOP samples; round twice, so that the ends meet
    n = len(a) // HOP
    p = np.abs(a[:n * HOP]).reshape(n, HOP, -1).max((1, 2)).astype(float)
    ku, kd = np.exp(-HOP / RATE / up), np.exp(-HOP / RATE / down)
    out, e = np.empty(n), 0.
    for turn in range(2):
        for i, x in enumerate(p.tolist()):
            e = x + (e - x) * (ku if x > e else kd)
            out[i] = e
    return out


def ride(a, g):
    n = len(a)
    return a * np.interp(np.arange(n) / HOP, np.arange(len(g)) + .5, g, period=n / HOP)[:, None].astype(np.float32)


def squeeze(a, over, ratio, up=.008, down=.14, mix=1.):
    e = follow(a, up, down)
    ref = np.percentile(e, 95) * 10 ** (over / 20)
    g = np.minimum(1, (np.maximum(e, 1e-9) / max(ref, 1e-9)) ** (1 / ratio - 1))
    return ride(a, 1 - mix + mix * g)


def hall(long, bright, late=.018, seed=3):      # the sound of a room, for both ears
    n = int(RATE * long * 1.25)
    t = np.arange(n) / RATE
    rs, o = np.random.RandomState(seed), np.zeros((n, 2))
    f = np.maximum(np.fft.rfftfreq(n, 1 / RATE), 1)
    for c in range(2):
        for at, dies in ((180, 1.05), (500, 1.), (1300, .85), (3200, .6), (7500, .36)):
            z = np.fft.irfft(np.fft.rfft(rs.randn(n)) * np.exp(-(np.log2(f / at) / .75) ** 2), n)
            o[:, c] += z / z.std() * np.exp(-6.9 * t / (long * dies)) * min(1, (bright / at) ** .6)
        o[:, c] *= np.clip(t / .025, 0, 1)
        for _ in range(9):                      # the nearest walls
            k = int(RATE * (.007 + .05 * rs.rand()))
            o[k, c] += rs.choice((-1, 1)) * 9 * np.exp(-k / RATE * 25)
    o = np.roll(np.pad(o, ((0, int(late * RATE)), (0, 0))), int(late * RATE), 0)
    return (o / np.sqrt((o ** 2).sum(0))).astype(np.float32)


def ringing(a, h):
    n = len(a)
    k = np.zeros((n, 2), np.float32)
    for s in range(0, len(h), n):
        k[:len(h[s:s + n])] += h[s:s + n]
    return np.fft.irfft(np.fft.rfft(a, axis=0) * np.fft.rfft(k, axis=0), n, axis=0).astype(np.float32)


class Song:
    meters = None                               # {}: how loud each part is where the ear looks for a tune

    def __init__(self, bars, beats, bpm, swing=0., seed=1):
        self.beats, self.bars, self.spb, self.swing = beats, bars, 60 / bpm, swing
        self.n = int(round(bars * beats * self.spb * RATE / HOP)) * HOP
        self.spb = self.n / RATE / bars / beats
        self.rs, self.parts, self.order = np.random.RandomState(seed), {}, []

    def part(self, name, player, db=0., pan=0., hall=.15, room=0., stem=0, eq=None, squeeze=None, loose=.006, duck=0., drive=0., echo=0., early=0., wide=1.):
        self.parts[name] = dict(player=player, db=db, pan=pan, hall=hall, room=room, stem=stem, eq=eq, squeeze=squeeze, loose=loose, duck=duck, drive=drive, echo=echo, early=early, wide=wide, notes=[])

    def at(self, beat):                         # semiquavers lean when it swings
        q = beat % 1
        return (beat - q + q + self.swing * (1 - abs(2 * q - 1))) * self.spb

    def play(self, name, m, beat, length, vel=.7, bend=None):
        self.parts[name]["notes"].append((beat % (self.bars * self.beats), m, length, vel, bend))

    def tune(self, name, text, bar=0, vel=.7, up=0, legato=.96, scoop=0., shake=0.):
        """'e5:1.5 r:1 ...'; a bar line is only for the eye, and checked. '>' before a note leans on it. 'd5+f5:1' two at once."""
        b = start = bar * self.beats
        for w in text.replace("|", " | ").split():
            if w == "|":
                assert abs((b - start) % self.beats) < 1e-6, (text[:40], b - start)
                continue
            p, d = w.split(":")
            d, v = float(d), vel
            if p[0] == ">":
                p, v = p[1:], min(vel + .18, 1)
            if p != "r":
                lng = d * legato * self.spb
                bend = None
                if scoop or (shake and lng > .3):
                    def bend(t, s=scoop if lng > .2 else 0, q=shake if lng > .3 else 0):
                        return -s * np.exp(-t * 26) + q * np.sin(TAU * 5.4 * t) * np.clip((t - .2) / .3, 0, 1)
                for one in p.split("+"):
                    self.play(name, note(one) + up, b, d * legato, v * (1.06 if (b - start) % self.beats < .01 else 1 if b % 1 == 0 else .93), bend)
            b += d
        return b

    def pattern(self, name, what, bars, text, vel=1., length=0):
        """sixteen (or so) to a bar: X hard, x as usual, o hardly"""
        text = text.replace(" ", "")
        for bar in bars:
            for i, c in enumerate(text):
                if c in "Xxo":
                    self.play(name, what, (bar + i / len(text) * 1) * self.beats, length, vel * dict(X=1, x=.72, o=.3)[c])

    # ---- and then ----
    def mix(self, stems=1, loud=-14.5, glue=(-3, 2.2), tone=((180, -2.6, 1.1), (45, -1.5, .8), (3200, 2, 1.5), (9000, 3, 1.4)), big=2.1, small=.5):
        n, kick = self.n, None
        out = [np.zeros((n, 2), np.float32) for _ in range(stems)]
        halls, rooms = [np.zeros((n, 2), np.float32) for _ in range(stems)], [np.zeros((n, 2), np.float32) for _ in range(stems)]
        for name in sorted(self.parts, key=lambda k: k != "kick"):
            p = self.parts[name]
            a = np.zeros((n, 2), np.float32)
            for beat, m, length, vel, bend in p["notes"]:
                v = float(np.clip(vel * (1 + .07 * self.rs.randn()), .05, 1))
                x = p["player"].play(m, length * self.spb, v, self.rs, bend) * (.25 + .75 * v)
                i = int((self.at(beat) - p["early"] + p["loose"] * np.clip(self.rs.randn(), -1.6, 1.6)) * RATE) % n
                while len(x):
                    k = min(len(x), n - i)
                    a[i:i + k] += x[:k]
                    x, i = x[k:], 0
            if p["wide"] != 1:
                mid = a.mean(1, keepdims=True)
                a = mid + (a - mid) * p["wide"]
            if p["drive"]:
                q = max(np.percentile(np.abs(a), 99.5), 1e-6)
                a = (np.tanh(a / q * p["drive"]) * q / np.tanh(p["drive"])).astype(np.float32)
            if p["eq"]:
                a = shaped(a, p["eq"])
            if p["squeeze"]:
                a = squeeze(a, *p["squeeze"])
            rms = np.sqrt((follow(a, .02, .2) ** 2))       # every part is set by how loud it is while it plays
            on = rms[rms > rms.max() * .1] if rms.max() > 0 else rms
            a *= 10 ** ((p["db"] - 12) / 20) / max(np.sqrt((on ** 2).mean()), 1e-9)
            ang = (p["pan"] + 1) * np.pi / 4
            a = a * np.array([np.cos(ang), np.sin(ang)], np.float32) * 1.414
            if name == "kick":
                kick = follow(a, .002, .11)
                kick = kick / kick.max()
            elif p["duck"] and kick is not None:
                a = ride(a, 1 - p["duck"] * kick)
            if p["echo"]:                       # a dotted quaver later, on the other side, and again
                e = shaped(a, eq(350, 3600))
                for k in (1, 2, 3):
                    e = np.roll(e[:, ::-1], int(.75 * self.spb * RATE), 0) * (p["echo"] if k == 1 else .5)
                    a = a + e
            s = p["stem"]
            if self.meters is not None:
                self.meters[name] = follow(shaped(a, eq(700, 4000)), .02, .3)
            out[s] += a
            halls[s] += a * p["hall"]
            rooms[s] += a * p["room"]
        big, small = hall(big, 5200), hall(small, 6500, .004, 9)
        for s in range(stems):
            out[s] += shaped(ringing(halls[s], big), eq(210, 9000)) + shaped(ringing(rooms[s], small), eq(110, 11000))
            if tone:
                out[s] = shaped(out[s], eq(bells=tone))
            out[s] = shaped(out[s], eq(28, 17500))
        whole = sum(out)
        e = follow(whole, .012, .2)             # the whole band leans on one compressor
        ref = np.percentile(e, 90) * 10 ** (glue[0] / 20)
        g = np.minimum(1, (np.maximum(e, 1e-9) / ref) ** (1 / glue[1] - 1))
        out, whole = [ride(o, g) for o in out], ride(whole, g)
        level = 10 ** (loud / 20) / np.sqrt((shaped(whole, lambda f: 1.6 / np.sqrt(1 + (110 / f) ** 4) * (1 - .37 / (1 + (f / 1500) ** 2))) ** 2).mean())
        out, whole = [o * level for o in out], whole * level
        soft = np.abs(whole).max(1)             # what would go over the top is pressed down, looking ahead
        k = 220
        top = np.minimum(1, .89 / np.maximum(soft, 1e-9))
        n2 = len(top) // HOP
        low = top[:n2 * HOP].reshape(n2, HOP).min(1)
        for r in range(1, k // HOP + 2):
            low = np.minimum(low, np.minimum(np.roll(top[:n2 * HOP].reshape(n2, HOP).min(1), r), np.roll(top[:n2 * HOP].reshape(n2, HOP).min(1), -r)))
        w = np.hanning(9)[1:-1]
        low = np.convolve(np.concatenate((low[-9:], low, low[:9])), w / w.sum(), "same")[9:-9]
        return [np.clip(ride(o, np.minimum(low, 1)), -1, 1) for o in out]


def save(a, path, quality=6):
    r = subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-", "-map_metadata", "-1", "-fflags", "+bitexact", "-c:a", "libmp3lame", "-q:a", str(quality), "-id3v2_version", "0", "-write_id3v1", "0", path], input=a.astype("<f4").tobytes())
    assert not r.returncode
