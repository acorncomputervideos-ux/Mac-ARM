"""No Fault Found's two tunes (original), made the way a sound card of 1988
made them: every note is one wave bending another, and nothing is recorded.
    music.py OUTDIR [NAME...]"""
import math
import os
import re
import subprocess
import sys

import numpy as np

RATE = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ("front", "shop")
TAU = 2 * math.pi
RNG = np.random.RandomState(1985)


def hz(n):
    m = re.match(r"([a-g])([#b]?)(\d)", n)
    return 440 * 2 ** (({"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}[m[1]] + (m[2] == "#") - (m[2] == "b") + 12 * int(m[3]) - 57) / 12)


def fm(f, d, ratio=1, bend=2, fall=.3, last=.4, attack=.004, hold=0., fade=.06, own=.0, vib=0., extra=()):
    """One note: bend falls away over `fall` seconds to `hold` of itself; the note itself dies over `last` (0: it is held)."""
    t = np.arange(int((d + fade * 3) * RATE)) / RATE
    v = 1 + vib * .006 * np.sin(TAU * 5.6 * t) * np.clip((t - .18) / .2, 0, 1)
    p = TAU * f * np.cumsum(v) / RATE
    i = bend * (hold + (1 - hold) * np.exp(-t / fall))
    m = np.sin(ratio * p + own * np.sin(ratio * p))
    y = np.sin(p + i * m)
    for r, a, l in extra:
        y = y + a * np.sin(p * r) * np.exp(-t / l)
    e = np.clip(t / attack, 0, 1) * (np.exp(-t / last) if last else 1)
    return y * e * np.clip((d + fade * 2 - t) / (fade * 2), 0, 1) ** 1.5


def both(a, b):
    n = max(len(a), len(b))
    return np.pad(a, (0, n - len(a))) + np.pad(b, (0, n - len(b)))


VOICE = {
    "bass": lambda f, d: both(fm(f, d, 1, 3.2, .09, .5, .002, .25, .02, .8) * .9, .3 * fm(f / 2, d, 1, .4, .1, .6, .002)),
    "piano": lambda f, d: fm(f, d, 1, 1.4, .35, .9, .002, .2, .08, 0, 0, ((14, .12, .05),)) * .5,
    "lead": lambda f, d: fm(f, d, 1, 2.4, .25, 0, .012, .62, .05, .5, 1) * .42 + .2 * fm(f * 1.004, d, 2, 1.2, .3, 0, .02, .5, .05, 0, 1),
    "flute": lambda f, d: fm(f, d, 2, .5, .08, 0, .03, .35, .05, 0, 1.2) * .55,
    "brass": lambda f, d: fm(f, d, 1, 3.4, .12, 0, .02, .55, .04, .7) * .3,
    "pluck": lambda f, d: fm(f, d, 3, 1.8, .05, .22, .001, .1, .03) * .45,
    "bell": lambda f, d: fm(f, d, 3.5, 1.6, .5, .9, .001, .1, .2) * .3,
    "pad": lambda f, d: (fm(f * .997, d, 1, .9, 1, 0, .12, .8, .2) + fm(f * 1.003, d, 2, .5, 1, 0, .16, .8, .2)) * .16,
}


def kick():
    t = np.arange(int(.22 * RATE)) / RATE
    return np.sin(TAU * (48 * t + 9 * (1 - np.exp(-t / .03)))) * np.exp(-t / .09) * 1.1 + .25 * np.exp(-t / .002) * RNG.randn(len(t)) * .3


def snare():
    t = np.arange(int(.2 * RATE)) / RATE
    return np.diff(RNG.randn(len(t) + 1)) * .32 * np.exp(-t / .05) + .5 * np.sin(TAU * 190 * t + 2 * np.sin(TAU * 331 * t)) * np.exp(-t / .045)


def hat(open_):
    t = np.arange(int((.22 if open_ else .05) * RATE)) / RATE
    return np.diff(np.diff(RNG.randn(len(t) + 2))) * .09 * np.exp(-t / (.07 if open_ else .012))


def rim():
    t = np.arange(int(.05 * RATE)) / RATE
    return .5 * np.sin(TAU * 1700 * t + 3 * np.sin(TAU * 2450 * t)) * np.exp(-t / .009)


CHORDS = {"": (0, 4, 7), "m": (0, 3, 7), "m7": (0, 3, 7, 10), "7": (0, 4, 7, 10), "M7": (0, 4, 7, 11), "9": (0, 4, 10, 14), "6": (0, 4, 7, 9), "m9": (0, 3, 10, 14), "sus": (0, 5, 7, 10)}


def chord(s):
    m = re.match(r"([A-G][#b]?)(.*)", s)
    return hz(m[1].lower() + "3"), CHORDS[m[2]]


class Song:
    def __init__(self, bars, bpm, swing=0.):
        self.beat, self.bars, self.swing = 60 / bpm, bars, swing
        self.n = int(bars * 4 * self.beat * RATE)
        self.a = np.zeros((self.n + RATE * 3, 2))

    def at(self, b):
        u = b % 1                               # the second half of a beat comes a little late
        return (math.floor(b) + (u * (1 + self.swing) if u <= .5 else .5 * (1 + self.swing) + (u - .5) * (1 - self.swing))) * self.beat

    def put(self, y, b, loud=1., pan=0.):
        k = int(self.at(b) * RATE)
        e = min(len(self.a), k + len(y))
        self.a[k:e, 0] += y[:e - k] * loud * math.cos((pan + 1) * math.pi / 4) * 1.3
        self.a[k:e, 1] += y[:e - k] * loud * math.sin((pan + 1) * math.pi / 4) * 1.3

    def tune(self, voice, bar, s, loud=1., pan=0., up=1., echo=True):
        b = bar * 4
        for w in s.replace("|", " ").split():
            n, d = w.split(":")
            d = float(d)
            if n != "r":
                y = VOICE[voice](hz(n) * up, d * self.beat * .92)
                self.put(y, b, loud, pan)
                if echo:
                    self.put(y, b + .75, loud * .22, -.6), self.put(y, b + 1.5, loud * .1, .6)
            b += d
        return b / 4

    def chords(self, voice, bar, cs, how, loud=1., pan=0., d=.2, up=1.):
        for k, c in enumerate(cs):
            f, iv = chord(c)
            for q, h in enumerate(how):
                if h != ".":
                    for j, i in enumerate(iv):
                        g = f * 2 ** (i / 12) * up
                        self.put(VOICE[voice](g / 2 if g > 420 * up else g, d * (4 if h == "X" else 1) * self.beat), (bar + k) * 4 + q / 4 + j * .012, loud * (1 if h in "xX" else .6), pan + .12 * (j - 1))

    def bass(self, bar, cs, how, loud=1.):      # 1 root, 8 octave, 5 fifth, 7 what is a step under the next
        for k, c in enumerate(cs):
            f = chord(c)[0] / 2
            f = f / 2 if f > 82 else f
            nxt = chord(cs[(k + 1) % len(cs)])[0] / 2
            nxt = nxt / 2 if nxt > 82 else nxt
            for q, h in enumerate(how):
                if h in "1857":
                    l = 1
                    while q + l < 16 and how[q + l] == "-":
                        l += 1
                    self.put(VOICE["bass"]({"1": f, "8": f * 2, "5": f * 1.4983, "7": nxt * .9439}[h], l * .25 * self.beat * .9), (bar + k) * 4 + q / 4, loud)

    def drums(self, bars, k, s, h, soft=1.):
        for b in bars:
            for q in range(16):
                if k[q] != ".": self.put(kick(), b * 4 + q / 4, .9 * soft)
                if s[q] == "x": self.put(snare(), b * 4 + q / 4, .8 * soft)
                elif s[q] == "r": self.put(rim(), b * 4 + q / 4, .5 * soft, .3)
                elif s[q] == "o": self.put(snare(), b * 4 + q / 4, .22 * soft)
                if h[q] != ".": self.put(hat(h[q] == "O"), b * 4 + q / 4, (.9 if q % 4 == 0 else .6) * soft, -.25)

    def done(self):                             # round again without a seam: what rings on past the end is put at the start
        a = self.a[:self.n].copy()
        tail = self.a[self.n:]
        a[:len(tail)] += tail
        d = int(.031 * RATE)                    # a small room
        for k, g in ((d, .16), (int(d * 1.7), .11), (int(d * 2.9), .07)):
            a += np.roll(a[:, ::-1], k, 0) * g
        a = np.tanh(a / np.abs(a).max() * 1.7)
        return a / np.abs(a).max() * .86


def front():                                    # a shop with the lights on
    s = Song(40, 126, .1)
    A = ["Am9", "D9", "Am9", "D9", "FM7", "G6", "Em7", "Am7"]
    B = ["FM7", "G6", "Em7", "Am7", "Dm7", "G7", "CM7", "E7"]
    A, B = ([c if re.match(r"[A-G][#b]?(M7|m7|m9|9|7|6)?$", c) else c for c in x] for x in (A, B))
    form = [(0, A[:4]), (4, A), (12, A), (20, B), (28, A), (36, A[:4])]
    for b, c in form:
        s.bass(b, c, "1-.1..8.1.5-8.7-" if c is not B else "1--1..5-1--8..7-", .75)
        s.chords("pluck", b, c, "..x...x...x..x..", .32, -.55, .2)
        if b:
            s.chords("pad", b, c, "X...............", .5, .2, 1.)
        if b >= 12:
            s.chords("brass", b, c, "x..x............" if c is not B else "........x..x....", .3, .5, .22)
    s.drums(range(2, 4), "x...x...x...x...", "................", "..x...x...x...x.")
    s.drums(range(4, 40), "x.....x.x..x....", "....x..o.o..x...", "x.x.x.x.x.x.x.O.")
    s.drums((3, 11, 19, 27, 35, 39), "................", "..........x.xxxx", "................")
    one = "r:.5 a4:.5 c5:.5 e5:1 d5:.5 c5:.5 d5:.5 | f#5:1 e5:.5 d5:1 c5:.5 a4:1 | r:.5 a4:.5 c5:.5 e5:1 g5:.5 e5:.5 d5:.5 | f#5:.5 g5:.5 a5:1 f#5:1 d5:1 | a5:1 g5:.5 f5:1 e5:.5 c5:1 | b4:.5 d5:.5 g5:1 f5:.5 e5:.5 d5:1 | e5:1.5 g5:.5 b5:1 a5:.5 g5:.5 |"
    s.tune("lead", 4, one + " a5:3 r:1", .55), s.tune("lead", 12, one + " a5:2 e5:.5 g5:.5 a5:.5 c6:.5", .55)
    s.tune("flute", 12, one + " a5:3 r:1", .22, .4, 2)
    s.tune("bell", 20, "c6:1.5 a5:.5 f5:1 a5:1 | b5:1.5 g5:.5 d5:2 | g5:1 b5:1 e6:1 d6:1 | c6:3 b5:.5 a5:.5 | f5:1 a5:1 d6:1.5 c6:.5 | b5:1 d6:1 g6:1 f6:1 | e6:2 g6:1 e6:1 | d6:1 b5:1 g#5:2", .5)
    s.tune("lead", 20, "r:2 f4:.5 a4:.5 c5:1 | r:2 g4:.5 b4:.5 d5:1 | r:2 e4:.5 g4:.5 b4:1 | r:2 a4:.5 c5:.5 e5:1 | r:2 d4:.5 f4:.5 a4:1 | r:2 g4:.5 b4:.5 d5:1 | r:2 c5:.5 e5:.5 g5:1 | e5:.5 f5:.5 e5:.5 d5:.5 c5:.5 b4:.5 g#4:1", .34, -.3)
    s.tune("lead", 28, one + " a5:3 r:1", .58), s.tune("brass", 28, one + " a5:3 r:1", .3, -.3, .5)
    s.tune("pluck", 36, "a5:.5 e5:.5 c5:.5 e5:.5 a5:.5 e5:.5 c5:.5 e5:.5 | a5:.5 f#5:.5 d5:.5 f#5:.5 a5:.5 f#5:.5 d5:.5 f#5:.5 | a5:.5 e5:.5 c5:.5 e5:.5 g5:.5 e5:.5 c5:.5 e5:.5 | f#5:.5 d5:.5 a4:.5 d5:.5 f#5:1 g#5:1", .5, .3)
    return s.done()


def shop():                                     # raining a little, and the kettle on
    s = Song(48, 104, .28)
    A = ["FM7", "Dm7", "Gm7", "C7", "Am7", "D7", "Gm7", "C7"]
    B = ["BbM7", "C7", "Am7", "Dm7", "Gm7", "C7", "FM7", "F7"]
    for b, c, n in ((0, A, 0), (8, A, 1), (16, B, 2), (24, A, 3), (32, B, 4), (40, A, 5)):
        s.bass(b, c, "1---..5-1---8-7-", .62)
        s.chords("piano", b, c, "x..x......x...o." if n % 2 else "x.....x...x.....", .42, -.25, .45)
        if n in (2, 3, 4):
            s.chords("pad", b, c, "X...............", .42, .3, 1.)
        s.drums(range(b, b + 8), "x.....x.x.......", "....r.......r..." if n < 3 else "....o..r....o...", "x.o.x.o.x.o.x.o.".replace("o", "x"), .55)
    a1 = "a4:1.5 c5:.5 e5:1 c5:1 | d5:1.5 c5:.5 a4:2 | bb4:1 d5:.5 f5:1 e5:.5 d5:1 | c5:2.5 r:1.5 | c5:1 e5:.5 g5:1 e5:.5 c5:1 | d5:.5 f#5:.5 a5:1.5 r:1.5 | g5:1 f5:.5 d5:1 bb4:.5 g4:1 | c5:1 bb4:1 g4:2"
    b1 = "d5:1.5 f5:.5 a5:2 | g5:1.5 e5:.5 c5:2 | e5:1 g5:.5 b5:1 a5:.5 g5:1 | f5:3 r:1 | bb4:.5 d5:.5 f5:1 a5:1 g5:1 | e5:1 g5:1 bb5:1 a5:1 | a5:1.5 g5:.5 f5:1 e5:1 | eb5:3 r:1"
    s.tune("flute", 8, a1, .6, .15), s.tune("lead", 16, b1, .3, -.1), s.tune("flute", 24, a1, .55, .15), s.tune("pluck", 24, a1, .3, -.5, 2)
    s.tune("flute", 32, b1, .6, .15), s.tune("bell", 32, "r:2 a5:.5 c6:.5 d6:1 | r:2 g5:.5 bb5:.5 c6:1 | r:2 e5:.5 g5:.5 c6:1 | r:2 a5:.5 f5:.5 d5:1 | r:2 d6:.5 bb5:.5 g5:1 | r:2 c6:.5 bb5:.5 g5:1 | r:2 c6:.5 a5:.5 f5:1 | r:4", .4, -.4)
    s.tune("bell", 40, "r:4 | r:2 a5:.5 f5:.5 d5:1 | r:4 | r:2 e5:.5 g5:.5 bb5:1 | r:4 | r:2 f#5:.5 a5:.5 c6:1 | r:4 | bb5:.5 g5:.5 e5:.5 c5:.5 bb4:2", .4, .3)
    s.tune("bell", 0, "r:4 | r:3 a5:1 | r:4 | r:2 g5:1 bb5:1 | r:4 | r:3 f#5:1 | r:4 | e5:1 g5:1 bb5:1 c6:1", .32, .3)
    return s.done()


if __name__ == "__main__":
    for n in sys.argv[2:] or NAMES:
        a = globals()[n]()
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-", "-map_metadata", "-1", "-fflags", "+bitexact", "-c:a", "libmp3lame", "-q:a", "3", "-id3v2_version", "0", "-write_id3v1", "0", os.path.join(sys.argv[1], n + ".mp3")],
                       input=a.astype("<f4").tobytes(), check=True)
        m = np.abs(a).max(1)
        lo, hi = (float(np.sqrt((np.abs(np.fft.rfft(a[:RATE * 20, 0]))[int(x * 20):int(y * 20)] ** 2).sum())) for x, y in ((30, 250), (2500, 9000)))
        print("%s: %.0f s, loud %.2f, quiet parts %.2f, low to high %.1f" % (n, len(a) / RATE, float(np.sqrt((a ** 2).mean())), float(np.percentile(m, 10)), lo / hi))
