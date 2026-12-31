"""The music of VECTOR: Beyond the Grid (original): one for each world, two for
what stands in the way, and a small tune of five notes - VECTOR's - that turns
up in all of them. Synthesisers, strings and bells, made note by note here.

    music.py DIR        write them as .wav files, to listen to
"""
import importlib.util
import os
import struct
import sys

import numpy as np

_p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tessel", "music.py")
_s = importlib.util.spec_from_file_location("tessel_music", _p)
band = importlib.util.module_from_spec(_s)
_s.loader.exec_module(band)
RATE, note, chord = band.RATE, band.note, band.chord
TAU = 2 * np.pi


def tone(kind, m, d, rs):                       # what the band does not have: things with a plug
    f = 440 * 2 ** ((m - 69) / 12)
    n = int(RATE * (d + dict(lead=.18, pluck=.9, deep=.08, glass=2.2, choir=.6, hit=.3).get(kind, .1)))
    t = np.arange(n) / RATE
    lim = [k for k in range(1, 24) if k * f < RATE * .45]
    end = np.clip((n / RATE - t) / .05, 0, 1)
    if kind == "lead":                          # two saws a little apart, with the top closing after each note
        v = .004 * np.sin(TAU * 5.2 * t) * np.clip((t - .25) / .3, 0, 1)
        o = sum(np.sin(TAU * f * det * k * t + v * k * 8) / k * np.exp(-np.maximum(0, k - 3) * (.12 + .5 * np.minimum(t, .5))) for det in (.997, 1.003) for k in lim)
        return .5 * o * np.clip(t / .015, 0, 1) * np.where(t < d, 1, np.exp(-(t - d) * 22)) * end
    if kind == "pluck":
        return sum(np.sin(TAU * f * k * t) / k * np.exp(-t * (3 + 2.2 * k)) for k in lim) * np.clip(t / .003, 0, 1) * end
    if kind == "deep":                          # a square bass
        o = sum(np.sin(TAU * f * k * t) / k * np.exp(-k * (.1 + .7 * np.minimum(t, .4))) for k in lim if k % 2 or k == 2)
        return 1.2 * o * np.clip(t / .006, 0, 1) * np.where(t < d, 1, np.exp(-(t - d) * 50)) * end
    if kind == "glass":
        return (np.sin(TAU * f * t + 1.4 * np.exp(-t * 5) * np.sin(TAU * f * 3.01 * t)) * np.exp(-t * 2.4) + .3 * np.sin(TAU * f * 2 * t) * np.exp(-t * 4)) * np.clip(t / .004, 0, 1) * end
    if kind == "choir":
        o = 0
        for det in (.996, 1.0, 1.0045):
            ph = rs.rand() * 6
            o = o + sum(np.sin((TAU * f * det * t + ph) * k + .02 * k * np.sin(TAU * 4.8 * t + ph)) * (np.exp(-((k * f - 640) / 260) ** 2) + .5 * np.exp(-((k * f - 1100) / 220) ** 2) + .25 / k) for k in lim)
        return .4 * o * np.clip(t / .35, 0, 1) * np.clip((d + .5 - t) / .5, 0, 1)
    if kind == "kick":
        t = np.arange(int(RATE * .3)) / RATE
        return 1.5 * np.sin(TAU * (46 * t + 2.2 * (1 - np.exp(-t * 34)))) * np.exp(-t * 9) * np.clip(t / .002, 0, 1)
    if kind == "snare":
        t = np.arange(int(RATE * .22)) / RATE
        return (np.convolve(rs.randn(len(t)), (.3, .5, .3), "same") * np.exp(-t * 20) * .7 + np.sin(TAU * 185 * t) * np.exp(-t * 26) * .6) * np.clip(t / .002, 0, 1)
    if kind == "metal":                         # something being hit, in a large shed
        t = np.arange(int(RATE * .7)) / RATE
        return sum(np.sin(TAU * f * q * t + q) * np.exp(-t * (6 + 2 * q)) for q in (1, 1.483, 1.932, 2.546, 2.63, 3.9) if q * f < RATE * .45) * .35 * np.clip(t / .002, 0, 1)
    if kind == "hiss":                          # steam, and soft
        t = np.arange(int(RATE * .3)) / RATE
        return np.convolve(rs.randn(len(t)), (.25, .5, .25), "same") * np.exp(-t * 14) * np.clip(t / .02, 0, 1) * .6
    raise KeyError(kind)


OURS = ("lead", "pluck", "deep", "glass", "choir", "kick", "snare", "metal", "hiss")


class Piece(band.Piece):
    def play(self, kind, m, beat, length, vol=1.0, wet=.35):
        if kind not in OURS:
            return super().play(kind, m, beat, length, vol, wet)
        a = tone(kind, m, length * self.spb, self.rs) * vol
        i = (int(self.at(beat) * RATE) + np.arange(len(a))) % self.n
        np.add.at(self.dry, i, a), np.add.at(self.wet, i, a * wet)

    def pad(self, cs, kind="strings", vol=.1, mid=60):
        for b, d, root, ks in cs:
            for m in self.near(root, ks, mid):
                self.play(kind, m, b, d, vol, .6)

    def arp(self, cs, kind="pluck", vol=.14, mid=69, step=.5, order=(0, 1, 2, 3, 2, 1), wet=.45, from_=0, to=1e9):
        for b, d, root, ks in cs:
            ns = self.near(root, ks[:3], mid)
            ns = ns + [ns[0] + 12]
            for k in range(int(round(d / step))):
                q = b + k * step
                if from_ <= q < to:
                    self.play(kind, ns[order[int(round(q / step)) % len(order)] % 4], q, step * .9, vol * (1.15 if k % 4 == 0 else .9), wet)

    def bass(self, cs, rhythm, kind="deep", vol=.3, low=36, wet=.08):      # rhythm: (where in the bar, how long, which of the chord)
        for b, d, root, ks in cs:
            lo = low + (root - low) % 12
            for at, ln, w in rhythm:
                if at < d:
                    self.play(kind, lo + (0, 12, ks[2], ks[1])[w], b + at, ln, vol, wet)

    def beat(self, bars, kicks=(), snares=(), hats=(), v=(.5, .3, .1), from_=0):
        for bar in range(from_, bars):
            for q in kicks:
                self.play("kick", 0, bar * self.beats + q, .3, v[0], .08)
            for q in snares:
                self.play("snare", 0, bar * self.beats + q, .2, v[1], .25)
            for q in hats:
                self.play("hiss", 0, bar * self.beats + q, .1, v[2] * (1 if q % 1 else .6), .1)


# VECTOR's five notes: d a b f# e - up, a bit further, and a curious look back
def title():
    p = Piece(16, 4, 96, 0, 11)
    cs = p.chords("D|A|Bm|G|D|A|G|A|Bm|G|D|A|Bm|G|Em A|D")
    p.pad(cs, "strings", .085, 60), p.pad(cs, "choir", .05, 67)
    p.arp(cs, "pluck", .11, 72)
    p.bass(cs, ((0, 1.4, 0), (1.5, .4, 0), (2, 1.4, 2), (3.5, .4, 1)), vol=.24)
    p.beat(16, (0, 2.5), (), (.5, 1.5, 2.5, 3.5), (.32, .2, .06), 8)
    p.tune("glass", "d5:1 a5:1 b5:1.5 f#5:.5 | e5:3 r:1 | d5:1 a5:1 b5:1 d6:1 | b5:3 r:1 | d5:1 a5:1 b5:1.5 f#5:.5 | e5:2 c#5:1 e5:1 | g5:2 b5:1 g5:1 | a5:3 r:1", .3)
    p.tune("lead", "f#5:2 b5:1 c#6:1 | d6:2 b5:1 g5:1 | a5:2 f#5:1 d5:1 | e5:3 r:1 | f#5:2 b5:1 c#6:1 | d6:1 c#6:1 b5:1 g5:1 | e5:1 g5:1 c#5:1 e5:1 | d5:3 r:1", .13, 32)
    p.tune("glass", "d5:1 a5:1 b5:1 f#5:1", .22, 60)
    return p.done()


def isles():                                    # morning, and nothing to be late for
    p = Piece(16, 4, 116, .08, 12)
    cs = p.chords("D|G|D|A|Bm|G|D A|D|G|A|F#m|Bm|G|D|Em|A7")
    p.pad(cs, "strings", .07, 60)
    p.arp(cs, "harp", .16, 69, order=(0, 2, 1, 3, 2, 1, 2, 3))
    p.bass(cs, ((0, .9, 0), (1.5, .4, 2), (2, .9, 1), (3, .8, 2)), "bass", .42)
    p.beat(16, (0, 2), (), (.5, 1, 1.5, 2.5, 3, 3.5), (.26, .2, .08))
    p.tune("clarinet", "a4:1 d5:1 f#5:1.5 e5:.5 | d5:1 b4:1 g4:2 | a4:1 d5:1 f#5:1 a5:1 | e5:3 r:1 | f#5:1.5 e5:.5 d5:1 b4:1 | g4:1 b4:1 d5:2 | f#5:1 d5:1 e5:1 c#5:1 | d5:3 r:1", .24)
    p.tune("glass", "b5:2 g5:1 d5:1 | c#6:2 a5:1 e5:1 | a5:1.5 f#5:.5 c#5:2 | d5:1 f#5:1 b5:2 | g5:1 a5:1 b5:1 d6:1 | a5:2 f#5:2 | g5:1 f#5:1 e5:1 b4:1 | c#5:1 e5:1 a5:2", .24, 32)
    return p.done()


def works():                                    # nine hundred thousand of them, and on the beat
    p = Piece(16, 4, 126, 0, 13)
    cs = p.chords("Em|Em|C|D|Em|Em|Am|B7|Em|G|Am|C|Em|D|C|B7")
    p.bass(cs, tuple((k * .5, .35, (0, 0, 1, 0, 0, 2, 0, 1)[k]) for k in range(8)), vol=.27)
    p.pad(cs, "strings", .055, 57)
    p.beat(16, (0, 1, 2, 3), (1, 3), (.5, 1.5, 2.5, 3.5), (.42, .2, .1))
    for bar in range(16):
        for q, m in ((.75, 52), (1.75, 59), (2.5, 52), (3.25, 64)):
            p.play("metal", m, bar * 4 + q, .2, .17, .5)
    p.tune("lead", "e4:.5 g4:.5 b4:1 a4:.5 g4:.5 e4:1 | e4:.5 g4:.5 b4:1 d5:1 b4:1 | c5:.5 b4:.5 g4:1 e4:1 g4:1 | a4:1.5 f#4:.5 d4:2 | e4:.5 g4:.5 b4:1 a4:.5 g4:.5 e4:1 | e4:.5 g4:.5 b4:1 e5:1 d5:1 | c5:1 a4:1 e4:1 a4:1 | b4:3 r:1", .15)
    p.tune("trumpet", "e5:2 b4:1 g4:1 | d5:2 b4:2 | c5:1 e5:1 a4:2 | g4:1 c5:1 e5:2 | e5:1.5 f#5:.5 g5:1 e5:1 | f#5:1.5 e5:.5 d5:2 | e5:1 c5:1 g4:1 c5:1 | b4:2 d#5:2", .2, 32)
    p.arp(cs, "pluck", .08, 76, .25, (0, 2, 1, 3), .4, 32)
    return p.done()


def kingdom():                                  # what the sea kept: slow, three in a bar, and all of it a long way off
    p = Piece(24, 3, 92, 0, 14)
    cs = p.chords("Bm|F#m|G|D|Em|Bm|G|F#|Bm|F#m|G|D|Em|G|A|D|G|D|Em|Bm|G|D|Em|F#")
    p.pad(cs, "choir", .085, 62), p.pad(cs, "strings", .05, 57)
    p.arp(cs, "glass", .1, 74, .5, (0, 1, 2, 3, 2, 1), .7)
    p.bass(cs, ((0, 2.6, 0), (2, .8, 2)), "bass", .34)
    p.tune("glass", "f#5:2 b5:1 | a5:2 f#5:1 | g5:1 d5:1 b4:1 | a4:3 | b4:1 e5:1 g5:1 | f#5:2 d5:1 | b4:1 d5:1 g5:1 | f#5:3 | f#5:2 b5:1 | c#6:2 a5:1 | b5:1 g5:1 d5:1 | f#5:3 | g5:1 e5:1 b4:1 | d5:1 g5:1 b5:1 | a5:1 c#6:1 e5:1 | d5:3", .26)
    p.tune("clarinet", "b4:2 d5:1 | f#5:2 d5:1 | e5:1 g5:1 e5:1 | d5:2 b4:1 | d5:1 g5:1 b5:1 | a5:1 f#5:1 d5:1 | e5:2 g5:1 | f#5:2 a#4:1", .2, 48)
    for bar in range(0, 24, 4):
        p.play("bell", 47, bar * 3, 3, .16, .8)
    return p.done()


def core():                                     # held up by one tired thing, for a very long time
    p = Piece(16, 4, 104, 0, 15)
    cs = p.chords("Bm|G|D|A|Bm|G|Em|F#|G|A|Bm|D|G|A|Bm|F#")
    p.pad(cs, "choir", .07, 62), p.pad(cs, "strings", .06, 57)
    p.arp(cs, "pluck", .13, 72, .25, (0, 1, 2, 3, 1, 2, 3, 2), .5)
    p.bass(cs, ((0, .7, 0), (.75, .5, 0), (1.5, .4, 1), (2, .7, 0), (2.75, .5, 0), (3.5, .4, 2)), vol=.25)
    p.beat(16, (0, .75, 2, 2.75), (1, 3), (.5, 1.5, 2.5, 3.5), (.38, .18, .07))
    p.tune("lead", "b4:1 f#5:1 g5:1.5 d5:.5 | b4:3 r:1 | a4:1 f#5:1 g5:1 f#5:1 | e5:3 r:1 | b4:1 f#5:1 g5:1.5 d5:.5 | b4:2 d5:1 g5:1 | e5:1 g5:1 b5:1 g5:1 | f#5:3 r:1", .13)
    p.tune("strings", "b5:2 g5:2 | c#6:2 a5:2 | d6:2 b5:1 f#5:1 | a5:3 r:1 | b5:1 d6:1 g5:2 | e6:1 c#6:1 a5:2 | d6:1 b5:1 f#5:1 b5:1 | a#5:3 r:1", .32, 32)
    return p.done()


def boss():                                     # something large would like a word
    p = Piece(16, 4, 148, 0, 16)
    cs = p.chords("Em|Em|F|F|Em|Em|C|B7|Am|Am|Em|Em|F|F|B7|B7")
    p.bass(cs, tuple((k * .5, .3, (0, 0, 0, 1, 0, 0, 2, 1)[k]) for k in range(8)), vol=.3)
    p.beat(16, (0, 1.5, 2, 3.5), (1, 3), (.5, 1.5, 2.5, 3.5), (.46, .3, .1))
    p.pad(cs, "strings", .07, 57)
    p.tune("trumpet", "e5:1.5 e5:.5 g5:1 e5:1 | b5:3 r:1 | f5:1.5 f5:.5 a5:1 f5:1 | c6:3 r:1 | e5:1.5 e5:.5 g5:1 e5:1 | b5:1 a5:1 g5:1 e5:1 | c5:1 e5:1 g5:1 e5:1 | d#5:2 b4:2", .22)
    p.tune("lead", "a4:.5 c5:.5 e5:.5 a5:.5 g5:1 e5:1 | a4:.5 c5:.5 e5:.5 a5:.5 c6:1 a5:1 | e4:.5 g4:.5 b4:.5 e5:.5 d5:1 b4:1 | e4:.5 g4:.5 b4:.5 e5:.5 g5:1 e5:1 | f4:.5 a4:.5 c5:.5 f5:.5 e5:1 c5:1 | f5:1 e5:1 c5:1 a4:1 | b4:.5 d#5:.5 f#5:.5 a5:.5 f#5:1 d#5:1 | b4:1 d#5:1 f#5:1 a5:1", .15, 32)
    for bar in range(0, 16, 2):
        p.play("metal", 45, bar * 4, .5, .3, .6)
    return p.done()


def null():                                     # his own tune, turned upside down by somebody who likes it
    p = Piece(20, 4, 138, 0, 17)
    cs = p.chords("Bm|Bm|G|G|Em|Em|F#|F#|Bm|Bm|C|C|G|A|F#|F#|Bm|G|Em|F#")
    p.bass(cs, tuple((k * .5, .32, (0, 1, 0, 0, 2, 0, 1, 0)[k]) for k in range(8)), vol=.27)
    p.beat(20, (0, .75, 2, 2.5), (1, 3), (.5, 1.5, 2.5, 3.5), (.44, .27, .09), 4)
    p.pad(cs, "choir", .1, 62), p.pad(cs, "strings", .06, 57)
    p.tune("glass", "f#5:1 b4:1 a4:1.5 d5:.5 | e5:3 r:1 | d5:1 g4:1 f#4:1 b4:1 | g4:3 r:1", .3)
    p.tune("strings", "b5:1 g5:1 e5:1 b5:1 | a5:1 g5:1 e5:2 | f#5:1 a#5:1 c#6:1 a#5:1 | f#5:3 r:1 | f#5:1 b5:1 d6:1.5 b5:.5 | c#6:1 b5:1 f#5:2 | g5:1 c6:1 e6:1.5 c6:.5 | d6:1 c6:1 g5:2 | b5:2 d6:1 g5:1 | c#6:2 e6:1 a5:1 | c#6:1 a#5:1 f#5:1 a#5:1 | c#6:3 r:1", .38, 16)
    p.tune("lead", "d5:1 a5:1 b5:1.5 f#5:.5 | g5:2 b5:1 g5:1 | e5:1 g5:1 b5:1 e6:1 | c#6:2 a#5:2", .16, 64)
    p.arp(cs, "pluck", .1, 76, .25, (0, 2, 1, 3), .5, 32)
    return p.done()


def ending():                                   # it goes out; and then
    p = Piece(16, 4, 76, 0, 18)
    cs = p.chords("G|D|Em|Bm|G|D|A|A|G|A|F#m|Bm|G|D A|D|D")
    p.pad(cs, "strings", .1, 60), p.pad(cs, "choir", .05, 67)
    p.arp(cs, "harp", .12, 67, .5, (0, 1, 2, 3, 2, 1, 2, 1))
    p.bass(cs, ((0, 1.8, 0), (2, 1.8, 2)), "bass", .32)
    p.tune("piano", "d5:1 a5:1 b5:1.5 f#5:.5 | e5:1 f#5:1 d5:2 | b4:1 e5:1 g5:1.5 e5:.5 | d5:3 r:1 | d5:1 b5:1 a5:1.5 g5:.5 | f#5:1 a5:1 d5:2 | e5:1 a5:1 c#6:1 b5:1 | a5:3 r:1", .32)
    p.tune("strings", "b5:2 d6:1 b5:1 | c#6:2 e6:1 c#6:1 | a5:1 c#6:1 f#5:2 | b5:1.5 c#6:.5 d6:2 | b5:1 g5:1 d5:1 g5:1 | f#5:1 a5:1 e5:1 c#5:1", .36, 32)
    p.tune("glass", "d5:1 a5:1 b5:1.5 f#5:.5 | d6:3 r:1", .3, 56)
    return p.done()


def quiet():                                    # for reading by
    p = Piece(12, 4, 66, 0, 19)
    cs = p.chords("Bm|G|Em|F#|Bm|G|D|A|G|D|Em|F#")
    p.pad(cs, "choir", .08, 60), p.pad(cs, "strings", .05, 55)
    p.tune("glass", "f#5:3 r:1 | d5:1 a5:1 b5:2 | r:2 g5:2 | f#5:3 r:1 | b5:3 r:1 | d5:1 g5:1 b5:2 | a5:2 f#5:2 | e5:3 r:1 | d5:1 a5:1 b5:1 f#5:1 | e5:3 r:1 | g5:2 e5:2 | c#5:3 r:1", .24)
    p.bass(cs, ((0, 3.5, 0),), "bass", .28)
    return p.done()


PIECES = (title, isles, works, kingdom, core, boss, null, ending, quiet)


def blob(k):
    a = band.eight(PIECES[k](), 50 + k)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 60) + a.tobytes()


def all_blobs():
    return [blob(k) for k in range(len(PIECES))]


if __name__ == "__main__":
    import wave
    for f, b in zip(PIECES, all_blobs()):
        a = np.frombuffer(b[22:], np.uint8)
        with wave.open("%s/%s.wav" % (sys.argv[1], f.__name__), "wb") as w:
            w.setparams((1, 1, RATE, 0, "NONE", ""))
            w.writeframes(a.tobytes())
        x = a.astype(float) - 128
        print("%-9s %5.1f s  rms %4.1f  seam %d" % (f.__name__, len(a) / RATE, np.sqrt((x ** 2).mean()), abs(x[0] - x[-1])))
