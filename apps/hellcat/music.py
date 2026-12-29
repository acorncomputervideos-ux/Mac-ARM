#!/usr/bin/env python3
"""Hellcat's band (original tunes, made here from arithmetic): a guitar, a
bass, a big drum kit and one large synthesizer, who like to count to seven.
Each piece goes round without a seam.    music.py DIR    writes .wav files."""
import struct
import sys

import numpy as np

RATE = 16000
SEMI = dict(c=0, d=2, e=4, f=5, g=7, a=9, b=11)


def note(s):
    return SEMI[s[0]] + ("#" in s) - ("b" in s[1:]) + 12 * (int(s[-1]) + 1)


def hz(m):
    return 440 * 2 ** ((m - 69) / 12)


def shape(x, low, high, soft=2.0):              # what a box with a loudspeaker in it does
    q, f = np.fft.rfft(x), np.fft.rfftfreq(len(x), 1 / RATE)
    q *= 1 / (1 + (f / high) ** (2 * soft)) * (f / low) ** 2 / (1 + (f / low) ** 2)
    return np.fft.irfft(q, len(x))


def saw(f, t, most=6500):
    return sum(np.sin(2 * np.pi * f * k * t) / k for k in range(1, max(2, int(most / f)) + 1) if k < 60)


class Band:
    def __init__(self, bars, beats, bpm, seed):
        self.beats, self.spb = beats, 60 / bpm
        self.n = int(round(bars * beats * self.spb * RATE))
        self.tr = {k: np.zeros(self.n) for k in ("gtr", "bass", "kit", "syn", "bell")}
        self.rs, self.made = np.random.RandomState(seed), {}

    def put(self, track, a, beat, vol):
        i = (int(beat * self.spb * RATE) + np.arange(len(a))) % self.n
        np.add.at(self.tr[track], i, a * vol)

    def once(self, key, make):
        if key not in self.made:
            self.made[key] = make()
        return self.made[key]

    def gtr(self, m, beat, d, vol=1.0, mute=False, chord=(0, 7, 12)):
        def make():
            s = (min(d * self.spb, .12) if mute else d * self.spb)
            t = np.arange(int((s + .06) * RATE)) / RATE
            x = sum(saw(hz(m + c) * (1 + e), t, 3500) for c in chord for e in (-.0016, .0019))
            x *= np.exp(-t * (16 if mute else 1.1)) * np.clip(t / .003, 0, 1)
            return np.tanh(x * (1.1 if mute else 1.7)) * np.clip((s + .06 - t) / .05, 0, 1)
        self.put("gtr", self.once(("g", m, d, mute, chord), make), beat, vol)

    def bass(self, m, beat, d, vol=1.0):
        def make():
            s = d * self.spb
            t = np.arange(int((s + .04) * RATE)) / RATE
            x = saw(hz(m), t, 1800) * np.exp(-t * 2.2) + .5 * np.sin(2 * np.pi * hz(m) * t)
            return np.tanh(x * 1.1) * np.clip(t / .004, 0, 1) * np.clip((s + .04 - t) / .035, 0, 1)
        self.put("bass", self.once(("b", m, d), make), beat, vol)

    def syn(self, m, beat, d, vol=1.0, slow=.05, bright=2200):
        def make():
            s = d * self.spb
            t = np.arange(int((s + .3) * RATE)) / RATE
            x = sum(saw(hz(m) * (1 + e), t + p, bright) for e, p in ((-.004, .01), (.0003, .02), (.0046, .003)))
            return x * np.clip(t / slow, 0, 1) * np.clip((s + .3 - t) / .3, 0, 1) * .33
        self.put("syn", self.once(("s", m, d, slow, bright), make), beat, vol)

    def bell(self, m, beat, vol=1.0):
        def make():
            t = np.arange(int(2.4 * RATE)) / RATE
            w = 2 * np.pi * hz(m) * t
            return (np.sin(w) * np.exp(-t * 2.2) + .4 * np.sin(w * 2.0 + .3) * np.exp(-t * 3.5) + .22 * np.sin(w * 4.07) * np.exp(-t * 8)) * np.clip(t / .003, 0, 1) * np.clip((2.4 - t) / .3, 0, 1)
        self.put("bell", self.once(("l", m), make), beat, vol)

    def hit(self, what, beat, vol=1.0):
        def make():
            n = int(dict(k=.28, s=.24, h=.05, o=.28, c=1.6, t=.34, T=.42)[what] * RATE)
            t, x = np.arange(n) / RATE, self.rs.randn(n)
            up = np.diff(x, prepend=0)
            if what == "k":
                return np.sin(2 * np.pi * (46 * t + 2.6 * (1 - np.exp(-t * 34)))) * np.exp(-t * 11) * 1.5 + up * np.exp(-t * 300) * .2
            if what == "s":
                return x * np.exp(-t * 19) * .55 + np.sin(2 * np.pi * (185 * t + .5 * (1 - np.exp(-t * 60)))) * np.exp(-t * 22) * .8
            if what in "ho":
                return up * np.exp(-t * (75 if what == "h" else 12)) * .3
            if what == "c":
                return up * np.exp(-t * 2.8) * .42 * np.clip(t / .002, 0, 1)
            f = 120 if what == "t" else 82
            return (np.sin(2 * np.pi * (f * t + 1.2 * (1 - np.exp(-t * 20)))) * np.exp(-t * 9) + x * np.exp(-t * 40) * .15) * 1.1
        a = self.once(("d", what), make)
        self.put("kit", np.concatenate([a, np.zeros(1)]) * np.clip((len(a) - np.arange(len(a) + 1)) / 120, 0, 1), beat, vol)

    def kit(self, bar, pattern, step=.5):       # 'k...s...|h.h.h.h.': one line for each pair of hands
        for line in pattern.split("|"):
            for i, c in enumerate(line.replace(" ", "")):
                if c != ".":
                    self.hit(c, bar * self.beats + i * step, 1.0 if c != "h" else .8 + .3 * (i % 2 == 0))

    def riff(self, bar, text, vol=1.0, step=.5, both=True):     # notes and how long; m: held down with the palm
        b = bar * self.beats
        for w in text.split():
            p, d = w.rstrip("m").split(":")
            d = float(d) * step
            if p != "r":
                self.gtr(note(p), b, d * .96, vol, w.endswith("m"))
                if both:
                    self.bass(note(p) - 12 if note(p) >= 40 else note(p), b, d * .94, .9)
            b += d
        return b

    def lead(self, bar, text, vol=.6, step=.5, **kw):
        b = bar * self.beats
        for w in text.split():
            p, d = w.split(":")
            if p != "r":
                self.syn(note(p), b, float(d) * step * .97, vol, **kw)
            b += float(d) * step
        return b

    def done(self, gtr=.5, bass=.62, kit=.8, syn=.42, bell=.5):
        g, y = shape(self.tr["gtr"], 90, 2600), shape(self.tr["syn"], 120, 4200)
        for d, v in ((.31, .3), (.47, .2)):     # a very large room
            y = y + np.roll(y, int(d * RATE)) * v
        l = self.tr["bell"]
        l = l + np.roll(l, int(.36 * RATE)) * .35 + np.roll(l, int(.72 * RATE)) * .15
        k = self.tr["kit"]
        k = k + np.roll(shape(k, 200, 3000), int(.05 * RATE)) * .22
        x = g * gtr + shape(self.tr["bass"], 40, 1500) * bass + k * kit + y * syn + l * bell
        return np.tanh(x * .8)


def title():                                    # three in the morning: seven to the bar, and somebody else is awake
    p = Band(16, 3.5, 132, 1)
    arp = ("e4 b4 e5 g5 f#5 b4 d5", "c4 g4 e5 g5 f#5 d5 b4", "a3 e4 c5 e5 d5 c5 b4", "b3 f#4 b4 d5 e5 f#5 d#5")
    for b in range(16):
        for i, n in enumerate(arp[b // 2 % 4].split()):
            p.bell(note(n), b * 3.5 + i * .5, .5 if b < 8 else .4)
        root = ("e2", "c2", "a1", "b1")[b // 2 % 4]
        for i in (0, 1.5, 2.5) if b % 2 == 0 else (0, 1.5, 2.5, 3):
            p.bass(note(root), b * 3.5 + i, .9, .8)
        for n in (("b3", "e4"), ("c4", "e4"), ("a3", "c4"), ("b3", "d#4"))[b // 2 % 4]:
            p.syn(note(n), b * 3.5, 3.4, .32, slow=.5, bright=1400)
        if b >= 4:
            p.kit(b, "k..s.k.|h.h.h.h" if b < 8 else "k..sk.s|o.h.h.h")
        if b >= 8:
            p.riff(b, {0: "e2:3 e2:2m e2:2m", 1: "c2:3 c2:2m d2:2", 2: "a2:3 a2:2m a2:2m", 3: "b2:3 b2:2m d#3:2"}[b // 2 % 4], .8, both=False)
    p.hit("c", 28), p.hit("c", 0, .5)
    p.lead(8, "b4:4 e5:3 g5:5 f#5:2 e5:4 g5:3 b5:7 a5:4 e5:3 c5:4 d5:3 d#5:4 f#5:3 b5:7", .62)
    return p.done(gtr=.42)


def cellar():                                   # seven again, and in a hurry
    p = Band(16, 3.5, 152, 2)
    a, b_ = "e2:1m e2:1m g2:1 e2:1m a2:1 b2:1 a2:1", "e2:1m e2:1m d2:1 e2:1m g2:1 f#2:2"
    for b in range(16):
        if b < 12:
            p.riff(b, b_ if b % 4 == 3 else a)
        else:
            p.riff(b, ("c2:3 c2:1m d2:3", "e2:3 e2:1m e2:3", "c2:3 c2:1m d2:3", "b2:2 a2:2 g2:1 f#2:2")[b % 4])
        p.kit(b, "k.sk.s.|h.h.h.h" if b % 4 < 3 else "k.sk.ss|h.h.hTT")
    p.hit("c", 0), p.hit("c", 14), p.hit("c", 42)
    p.lead(4, "e5:3 d5:2 b4:2 g4:5 a4:2 b4:3 d5:2 e5:2 b4:7", .5), p.lead(12, "g5:4 f#5:3 e5:4 b4:3 g5:4 a5:3 b5:2 a5:2 g5:1 f#5:2", .6)
    return p.done()


def drains():                                   # five, dripping
    p = Band(12, 5, 126, 3)
    for b in range(12):
        t = b // 2 % 3 if b < 6 else (b // 2 + 1) % 3
        r = ("a1", "f1", "g1")[t]
        for i, (n, d) in enumerate(((0, 1), (12, 1), (0, 1), (10, 1), (12, 1), (0, 2), (7, 1), (10, 2))):
            p.bass(note(r) + n, b * 5 + sum((1, 1, 1, 1, 1, 2, 1, 2)[:i]) * .5, d * .47, .95)
        p.kit(b, "k..k.s..k.|h.h.h.h.o." if b % 2 == 0 else "k..k.s.k.s|h.h.h.h.o.")
        if b >= 4:
            p.riff(b, ("a2:3 a2:1m a2:1m c3:2 g2:3", "f2:3 f2:1m f2:1m a2:2 e2:3", "g2:3 g2:1m g2:1m b2:2 d3:3")[t], .75, both=False)
        for i in (1.5, 4.25):
            p.bell(note(("e5", "c5", "d5")[t]) + 12 * (b % 2), b * 5 + i, .3)
    p.hit("c", 20), p.hit("c", 0, .6)
    p.lead(6, "e5:4 c5:2 a4:4 b4:4 g4:2 d5:4 e5:3 g5:3 a5:4 g5:4 e5:2 c5:4 d5:6 b4:4 c5:10", .5)
    return p.done()


def crypt():                                    # heavy, slow, in six
    p = Band(12, 3, 84, 4)
    for b in range(12):
        p.riff(b, ("d2:3 f2:1 e2:1 d2:1", "bb1:3 c2:2 c#2:1", "d2:3 g#2:2 g2:1", "f2:2 e2:2 c#2:2")[b % 4])
        p.kit(b, "k.k s.k|h.h h.h" if b % 4 < 3 else "k.k sTt|h.h h..")
        for n in (("d4", "a4"), ("bb3", "f4"), ("d4", "g#4"), ("c#4", "e4"))[b % 4]:
            p.syn(note(n), b * 3, 2.9, .4, slow=.3, bright=1100)
        if b >= 4:
            p.bell(note(("a5", "f5", "g#5", "e5")[b % 4]), b * 3 + 1.5, .5)
    p.hit("c", 0), p.hit("c", 12), p.hit("c", 24, .8)
    p.lead(8, "d5:3 f5:3 e5:2 d5:2 bb4:2 g#4:3 b4:3 a4:4 c#5:2", .6)
    return p.done()


def dogs():                                     # a gallop
    p = Band(16, 4, 168, 5)
    prog = ("a2", "a2", "f2", "g2") * 2 + ("a2", "c3", "f2", "e2") * 2
    for b in range(16):
        r = prog[b]
        p.riff(b, " ".join("%s:2m %s:1m %s:1m" % (r, r, r) for _ in range(3)) + " %s:4" % r, step=.25)
        p.kit(b, "k.kkk.kkk.kkk.ss|....s.......s...|h.h.h.h.h.h.h.h." if b % 4 == 3 else "k.kkk.kkk.kkk.kk|....s.......s...|h.h.h.h.h.h.h.h.", .25)
    for b in (0, 8):
        p.hit("c", b * 4)
    p.lead(4, "a4:2 c5:2 e5:4 f5:2 e5:2 c5:4 a4:2 b4:2 c5:4 d5:3 b4:5", .5), p.lead(8, "e5:4 a5:4 g5:4 e5:4 f5:4 a5:2 g5:2 e5:8 a5:4 e5:4 g5:4 c6:4 a5:4 f5:4 g#5:4 b5:4", .62)
    return p.done()


def boss():                                     # seven, and seven more, all of it at once
    p = Band(12, 7, 176, 6)
    for b in range(12):
        r = "e2:1m e2:1m f2:1 e2:1m e2:1m g2:1 e2:1m e2:1m a#2:2 a2:1 g2:1 f2:2" if b % 3 < 2 else "c2:2 c2:1m c2:1m d2:2 d2:1m d2:1m d#2:2 e2:1 f2:1 f#2:2"
        p.riff(b, r)
        p.kit(b, "k.sk.sk.sk.sss|h.h.h.h.h.h.h." if b % 3 == 2 else "k.sk.sk.sk.s.k|h.h.h.h.h.h.h.")
        if b % 3 == 0:
            p.hit("c", b * 7)
    p.lead(3, "e5:3 f5:3 g5:4 f5:4 e5:3 b4:3 a#4:8 c5:4 d5:4 d#5:6", .55), p.lead(9, "b5:3 a#5:3 g5:4 f5:4 e5:3 g5:3 a#5:8 c6:4 d6:4 d#6:6", .6)
    return p.done()


def house():                                    # a music box that used to be on the sideboard
    p = Band(16, 3, 78, 7)
    low = ("c3 g3 e4", "a2 e3 c4", "f2 c3 a3", "g2 d3 b3", "e3 b3 g4", "a2 e3 c4", "d3 a3 f4", "g2 f3 b3") * 2
    for b in range(16):
        for i, n in enumerate(low[b].split()):
            p.bell(note(n), b * 3 + i, .34)
        for n in low[b].split()[1:]:
            p.syn(note(n), b * 3, 2.9, .22, slow=.6, bright=800)
    b = 0
    for w in ("g5:2 e5:1 a5:2 e5:1 f5:1 e5:1 c5:1 d5:3 g5:2 b5:1 a5:2 c6:1 a5:1 g5:1 f5:1 d5:3 "
              "e5:1 g5:1 c6:1 b5:2 a5:1 a5:1 g5:1 f5:1 g5:3 b5:1.5 c6:.5 b5:1 a5:2 e5:1 f5:1 d5:1 b4:1 c5:3").split():
        n, d = w.split(":")
        p.bell(note(n), b, .62)
        b += float(d)
    return p.done(bell=.62, syn=.5)


PIECES = (title, cellar, drains, crypt, dogs, boss, house)


def eight(a, seed):
    a = a - a.mean()
    a = a / np.abs(a).max() * 122
    return np.clip(np.round(a + np.random.RandomState(seed).rand(len(a)) - .5) + 128, 0, 255).astype(np.uint8)


def blob(k):
    a = eight(PIECES[k](), 60 + k)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 60) + a.tobytes()


def all_blobs():
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(3) as ex:
        return list(ex.map(blob, range(len(PIECES))))


if __name__ == "__main__":
    import wave
    for f, b in zip(PIECES, all_blobs()):
        with wave.open("%s/%s.wav" % (sys.argv[1], f.__name__), "wb") as w:
            w.setnchannels(1), w.setsampwidth(1), w.setframerate(RATE), w.writeframes(b[22:])
        a = np.frombuffer(b[22:], np.uint8) / 128. - 1
        print("%-8s %.1f s, loud %.3f, seam %.3f" % (f.__name__, len(a) / RATE, a.std(), abs(a[0] - a[-1])))
