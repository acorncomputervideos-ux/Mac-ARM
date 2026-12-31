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


def clap(p, bars, at=(1, 3), v=.22, from_=0):    # a snare with company
    for bar in range(from_, bars):
        for q in at:
            p.play("snare", 0, bar * p.beats + q, .2, v, .4)
            p.play("hiss", 0, bar * p.beats + q + .02, .2, v * .5, .5)


def stabs(p, cs, at, kind="pluck", v=.12, mid=67, wet=.3):      # the chord, short, off the beat
    for b, d, root, ks in cs:
        for q in at:
            if q < d:
                for m in p.near(root, ks[:3], mid):
                    p.play(kind, m, b + q, .25, v, wet)


# VECTOR's own tune: up a fifth, a skip, and straight back for another go
HOOK = "d5:.5 a5:.75 f#5:.75 a5:.5 b5:.5 a5:1"
ON = tuple((k * .5, .3, (0, 1)[k % 2]) for k in range(8))               # the bass bounces in octaves
FUNK = ((0, .4, 0), (.75, .2, 0), (1.5, .4, 1), (2, .3, 0), (2.5, .2, 0), (3, .3, 2), (3.5, .4, 1))


def title():                                    # it has been asleep for two hundred and fifty years, and would like to dance
    p = Piece(24, 4, 128, 0, 11)
    cs = p.chords("D|A|Bm|G|" * 2 + "D|A|Bm|G|D|A|G|A|" + "G|A|F#m|Bm|G|A|D|A")
    p.bass(cs, FUNK, vol=.27)
    p.pad(cs, "strings", .055, 62)
    stabs(p, cs, (.5, 1.5, 2.5, 3.5), v=.075)
    p.beat(24, (0, 1, 2, 3), (), (.5, 1.5, 2.5, 3.5), (.36, .2, .08)), clap(p, 24, v=.17)
    p.tune("lead", (HOOK + " | e5:.5 a5:.75 e5:.75 c#5:.5 e5:.5 a4:1 | " + "d5:.5 b5:.75 f#5:.75 b5:.5 c#6:.5 d6:1 | b5:.5 a5:.5 g5:.5 f#5:.5 g5:1 r:1 | ") * 1
           + HOOK + " | e5:.5 a5:.75 e5:.75 c#5:.5 e5:.5 a5:1 | d6:.5 c#6:.5 b5:.5 a5:.5 b5:.5 f#5:1.5 | g5:.5 f#5:.5 e5:.5 d5:.5 e5:1 r:1", .17, 0, legato=.8)
    p.tune("glass", HOOK + " | e5:.5 a5:.75 e5:.75 c#5:.5 e5:.5 a4:1 | d5:.5 b5:.75 f#5:.75 b5:.5 c#6:.5 d6:1 | b5:.5 a5:.5 g5:.5 f#5:.5 g5:1 r:1 |" + HOOK
           + " | e5:.5 a5:.75 e5:.75 c#5:.5 e5:.5 a5:1 | b5:.5 d6:.5 b5:.5 a5:.5 g5:.5 b5:1.5 | a5:.5 c#6:.5 e6:.5 c#6:.5 a5:1 r:1", .24, 32, legato=.8)
    p.tune("strings", "f#5:2 d5:2 | e5:2 c#5:2 | f#5:2 b4:2 | d5:4 | f#5:2 d5:2 | e5:2 c#5:2 | g5:4 | e5:4", .2, 32)
    p.tune("lead", "b5:1.5 g5:.5 d5:1 g5:1 | c#6:1.5 a5:.5 e5:1 a5:1 | a5:.5 c#6:.5 a5:.5 f#5:.5 c#5:1 f#5:1 | d6:1.5 c#6:.5 b5:1 f#5:1 | b5:.5 d6:1 b5:.5 g5:1 d5:1 | c#6:.5 e6:1 c#6:.5 a5:1 e5:1 | " + HOOK + " | e5:.5 c#5:.5 e5:.5 a5:.5 c#6:1 r:1", .17, 64, legato=.8)
    return p.done()


def isles():                                    # a tune to whistle, on something like a steel pan
    p = Piece(24, 4, 122, .1, 12)
    a = "G|C|D|G|G|C|D|G|"
    cs = p.chords(a + a + "Em|C|G|D|Em|C|Am|D")
    p.bass(cs, ((0, .7, 0), (1.5, .4, 0), (2, .6, 2), (3, .4, 1), (3.5, .4, 2)), "bass", .46)
    stabs(p, cs, (.5, 1.5, 2.5, 3.5), "pizz", .15, 67)
    p.beat(24, (0, 2.5), (), (0, .5, 1, 1.5, 2, 2.5, 3, 3.5), (.28, .2, .06)), clap(p, 24, v=.12)
    one = "b4:.5 d5:.5 g5:1 d5:.5 e5:.5 d5:1 | c5:.5 e5:.5 g5:1 e5:.5 d5:.5 c5:1 | d5:.5 f#5:.5 a5:1 f#5:.5 e5:.5 d5:1 | "
    p.tune("glass", one + "b4:.5 c5:.5 d5:1 r:2 | " + one + "g5:1 g5:.5 f#5:.5 g5:1 r:1", .34, 0, legato=.7)
    p.tune("glass", one + "b4:.5 c5:.5 d5:1 r:2 | " + one + "g5:1 g5:.5 f#5:.5 g5:1 r:1", .27, 32, legato=.7)
    p.tune("clarinet", "r:3 g5:.5 a5:.5 | b5:1 g5:1 e5:1 g5:1 | a5:1.5 b5:.5 a5:1 f#5:1 | g5:1 b5:.5 a5:.5 g5:2 | r:3 g5:.5 a5:.5 | b5:1 c6:1 b5:1 g5:1 | a5:1 f#5:1 d5:1 f#5:1 | g5:3 r:1", .16, 32)
    p.tune("clarinet", "e5:.5 g5:.5 b5:1 a5:.5 g5:.5 e5:1 | e5:.5 g5:.5 c6:1 b5:.5 a5:.5 g5:1 | d5:.5 g5:.5 b5:1 a5:.5 g5:.5 d5:1 | a5:1 f#5:.5 a5:.5 d5:2 | e5:.5 g5:.5 b5:1 a5:.5 g5:.5 e5:1 | e5:.5 g5:.5 c6:1 b5:.5 a5:.5 g5:1 | a5:.5 b5:.5 c6:1 b5:.5 a5:.5 e5:1 | f#5:.5 g5:.5 a5:1 d6:1 r:1", .27, 64)
    p.arp(cs, "harp", .1, 76, .5, (0, 2, 1, 3), .5, 64)
    return p.done()


def works():                                    # a production line with a good left foot
    p = Piece(24, 4, 124, 0, 13)
    a = "Am|Am|F|G|Am|Am|F|E7|"
    cs = p.chords(a + a + "Dm|Am|F|E7|Dm|Am|E7|E7")
    p.bass(cs, ((0, .3, 0), (.5, .2, 0), (.75, .2, 1), (1.5, .3, 0), (2, .3, 0), (2.5, .2, 1), (3.25, .2, 2), (3.5, .3, 1)), vol=.32)
    p.beat(24, (0, 1, 2, 3), (), (.5, 1.5, 2.5, 3.5), (.44, .2, .1)), clap(p, 24, v=.2)
    for bar in range(24):
        for q, m in ((.5, 57), (1.75, 64), (2.5, 57), (3.75, 69)):
            p.play("metal", m, bar * 4 + q, .2, .15, .4)
    riff = "a4:.5 c5:.5 e5:.5 d5:.5 r:.5 c5:.5 a4:.5 g4:.5 | a4:.5 c5:.5 e5:.5 g5:.5 r:.5 e5:1 r:.5 | "
    p.tune("lead", riff + "f5:.5 e5:.5 c5:.5 a4:.5 r:.5 c5:.5 f5:.5 e5:.5 | d5:1 b4:1 g4:1 r:1 | " + riff + "f5:.5 e5:.5 c5:.5 a4:.5 r:.5 c5:.5 f5:.5 a5:.5 | g#5:1 e5:1 b4:1 r:1", .19, 0, legato=.7)
    p.tune("lead", riff + "f5:.5 e5:.5 c5:.5 a4:.5 r:.5 c5:.5 f5:.5 e5:.5 | d5:1 b4:1 g4:1 r:1 | " + riff + "f5:.5 e5:.5 c5:.5 a4:.5 r:.5 c5:.5 f5:.5 a5:.5 | g#5:1 e5:1 b4:1 r:1", .15, 32, legato=.7)
    p.tune("trumpet", "r:2.5 e5:.5 a5:1 | r:2.5 e5:.5 c6:1 | r:2.5 c5:.5 f5:1 | r:1 b5:.5 g5:.5 d5:1 r:1 | r:2.5 e5:.5 a5:1 | r:2.5 e5:.5 c6:1 | a5:1 f5:1 c5:1 r:1 | b5:1 g#5:1 e5:1 r:1", .24, 32)
    p.tune("trumpet", "f5:1.5 a5:.5 d5:1 f5:1 | e5:1.5 a5:.5 c5:1 e5:1 | f5:.5 g5:.5 a5:1 c6:1 a5:1 | g#5:2 e5:2 | f5:1.5 a5:.5 d5:1 f5:1 | e5:1.5 a5:.5 c6:1 a5:1 | b5:1 g#5:1 e5:1 g#5:1 | b5:1 d6:1 e5:1 r:1", .24, 64)
    stabs(p, cs, (1, 3), "pluck", .1, 64)
    return p.done()


def kingdom():                                  # it sways: a slow one, but you will be humming it
    p = Piece(24, 3, 108, 0, 14)
    cs = p.chords("Bm|G|D|A|Bm|G|A|A|" * 2 + "G|D|Em|Bm|G|D|A|A")
    p.pad(cs, "choir", .07, 62)
    p.arp(cs, "glass", .1, 74, .5, (0, 1, 2, 3, 2, 1), .7)
    p.bass(cs, ((0, 1.6, 0), (1.5, .4, 0), (2, .8, 2)), "bass", .42)
    for bar in range(24):
        p.play("kick", 0, bar * 3, .3, .24, .1), p.play("hiss", 0, bar * 3 + 1, .1, .09, .4), p.play("hiss", 0, bar * 3 + 2, .1, .07, .4)
    one = "f#5:1 b5:1 f#5:.5 e5:.5 | d5:1 g5:1 d5:1 | f#5:1 a5:1 f#5:.5 d5:.5 | e5:2 c#5:1 | f#5:1 b5:1 f#5:.5 e5:.5 | d5:1 g5:1 b5:1 | "
    p.tune("glass", one + "a5:1 g5:.5 f#5:.5 e5:1 | c#5:2 r:1", .32)
    p.tune("clarinet", one + "a5:1 b5:.5 c#6:.5 a5:1 | e5:2 r:1", .27, 24)
    p.tune("strings", "b5:1.5 a5:.5 g5:1 | a5:1.5 f#5:.5 d5:1 | g5:1 f#5:1 e5:1 | f#5:2 b4:1 | b5:1.5 a5:.5 g5:1 | a5:1.5 b5:.5 d6:1 | c#6:1 b5:1 a5:1 | e5:2 c#5:1", .4, 48)
    return p.done()


def core():                                     # the same five notes with the lights off, and running
    p = Piece(24, 4, 132, 0, 15)
    a = "Bm|G|D|A|Bm|G|Em|F#|"
    cs = p.chords(a + a + "G|A|Bm|D|G|A|F#|F#")
    p.arp(cs, "pluck", .12, 72, .25, (0, 1, 2, 3, 1, 2, 3, 2), .4)
    p.bass(cs, tuple((k * .5, .28, (0, 0, 1, 0, 0, 1, 0, 2)[k]) for k in range(8)), vol=.29)
    p.beat(24, (0, 1, 2, 3), (), (.5, 1.5, 2.5, 3.5), (.42, .2, .09)), clap(p, 24, v=.18)
    p.pad(cs, "strings", .055, 59)
    one = "b4:.5 f#5:.75 d5:.75 f#5:.5 g5:.5 f#5:1 | b4:.5 g5:.75 d5:.75 g5:.5 a5:.5 b5:1 | a5:.5 f#5:.75 d5:.75 f#5:.5 a5:.5 d6:1 | c#6:.5 b5:.5 a5:.5 e5:.5 a5:1 r:1 | b4:.5 f#5:.75 d5:.75 f#5:.5 g5:.5 f#5:1 | b4:.5 g5:.75 d5:.75 g5:.5 b5:.5 d6:1 | "
    p.tune("lead", one + "e5:.5 g5:.5 b5:.5 e6:.5 d6:.5 b5:1 r:.5 | c#6:.5 a#5:.5 f#5:.5 a#5:.5 c#6:1 r:1", .18, 0, legato=.8)
    p.tune("glass", one + "e5:.5 g5:.5 b5:.5 e6:.5 d6:.5 b5:1 r:.5 | c#6:.5 a#5:.5 f#5:.5 a#5:.5 c#6:1 r:1", .24, 32, legato=.8)
    p.tune("strings", "d6:2 b5:1 g5:1 | e6:2 c#6:1 a5:1 | d6:1.5 c#6:.5 b5:1 f#5:1 | a5:3 r:1 | b5:1 d6:1 g5:1 b5:1 | c#6:1 e6:1 a5:1 c#6:1 | a#5:1 c#6:1 f#5:2 | a#5:1 c#6:1 e6:1 r:1", .42, 64)
    return p.done()


def boss():                                     # stamp, stamp, and look out
    p = Piece(16, 4, 152, 0, 16)
    cs = p.chords("Em|Em|G|A|Em|Em|C|B7|" + "Am|Am|Em|Em|F|F|B7|B7")
    p.bass(cs, ((0, .3, 0), (.5, .3, 0), (1, .3, 1), (1.5, .3, 0), (2.5, .3, 0), (3, .3, 2), (3.5, .3, 1)), vol=.33)
    p.beat(16, (0, .5, 2, 2.5), (), (.5, 1.5, 2.5, 3.5), (.48, .3, .1)), clap(p, 16, v=.26)
    stabs(p, cs, (0, 1.5, 3), "trumpet", .1, 64, .2)
    p.tune("lead", "e5:.5 e5:.5 g5:.5 e5:.5 bb5:.5 a5:.5 g5:.5 e5:.5 | e5:.5 e5:.5 g5:.5 e5:.5 d5:.5 e5:1 r:.5 | g5:.5 g5:.5 b5:.5 g5:.5 d6:.5 b5:.5 g5:1 | a5:.5 c#6:.5 e6:.5 c#6:.5 a5:1 r:1 | e5:.5 e5:.5 g5:.5 e5:.5 bb5:.5 a5:.5 g5:.5 e5:.5 | e5:.5 g5:.5 b5:.5 e6:.5 d6:.5 b5:1 r:.5 | c6:.5 b5:.5 g5:.5 e5:.5 g5:1 e5:1 | d#5:.5 f#5:.5 a5:.5 f#5:.5 b5:1 r:1", .2, legato=.7)
    p.tune("trumpet", "a5:1.5 e5:.5 c6:1 a5:1 | b5:.5 a5:.5 e5:1 r:2 | g5:1.5 e5:.5 b5:1 g5:1 | a5:.5 g5:.5 e5:1 r:2 | f5:1.5 c5:.5 a5:1 f5:1 | c6:.5 a5:.5 f5:1 r:2 | b5:1 a5:1 f#5:1 d#5:1 | b4:.5 d#5:.5 f#5:.5 a5:.5 b5:1 r:1", .27, 32)
    for bar in range(0, 16, 2):
        p.play("metal", 45, bar * 4, .5, .25, .6)
    return p.done()


def null():                                     # VECTOR's tune, turned upside down by somebody who likes it
    p = Piece(24, 4, 144, 0, 17)
    cs = p.chords("Bm|Bm|G|F#|Bm|Bm|G|F#|" * 2 + "Em|A|D|G|Em|A|F#|F#")
    p.bass(cs, tuple((k * .5, .3, (0, 1, 0, 0, 2, 0, 1, 0)[k]) for k in range(8)), vol=.3)
    p.beat(24, (0, .75, 2, 2.5), (), (.5, 1.5, 2.5, 3.5), (.46, .27, .09)), clap(p, 24, v=.22)
    p.pad(cs, "choir", .1, 62)
    up = "b5:.5 f#5:.75 a5:.75 f#5:.5 e5:.5 f#5:1 | b5:.5 f#5:.75 a5:.75 f#5:.5 d5:.5 b4:1 | b5:.5 g5:.75 b5:.75 g5:.5 d5:.5 g5:1 | a#5:.5 f#5:.5 c#5:.5 f#5:.5 a#5:1 r:1 | "
    p.tune("glass", up + up.rstrip(" |"), .3, 0, legato=.8)
    p.tune("strings", up + up.rstrip(" |"), .42, 32, legato=.9)
    p.arp(cs, "pluck", .1, 76, .25, (0, 2, 1, 3), .4, 32)
    p.tune("lead", "g5:.5 b5:1 g5:.5 e5:1 g5:1 | a5:.5 c#6:1 a5:.5 e5:1 a5:1 | " + HOOK + " | b5:.5 a5:.5 g5:.5 d5:.5 g5:1 r:1 | g5:.5 b5:1 g5:.5 e5:1 g5:1 | a5:.5 c#6:1 a5:.5 e6:1 c#6:1 | a#5:.5 c#6:.5 f#5:.5 a#5:.5 c#6:1 a#5:1 | f#5:1 a#5:1 c#6:1 r:1", .2, 64, legato=.8)
    return p.done()


def ending():                                   # it goes out; and then
    p = Piece(16, 4, 84, 0, 18)
    cs = p.chords("D|A|Bm|G|D|A|G|A|D|A|Bm|G|G|A|D|D")
    p.pad(cs, "strings", .1, 60), p.pad(cs, "choir", .05, 67)
    p.arp(cs, "harp", .12, 67, .5, (0, 1, 2, 3, 2, 1, 2, 1))
    p.bass(cs, ((0, 1.8, 0), (2, 1.8, 2)), "bass", .34)
    p.tune("piano", "d5:1 a5:1 f#5:.5 a5:.5 b5:1 | a5:2 e5:1 c#5:1 | d5:1 b5:1 f#5:.5 b5:.5 c#6:1 | d6:2 b5:2 | d5:1 a5:1 f#5:.5 a5:.5 b5:1 | a5:1.5 e5:.5 c#5:2 | b4:1 d5:1 g5:1 b5:1 | a5:3 r:1", .34)
    p.tune("strings", "d5:1 a5:1 f#5:.5 a5:.5 b5:1 | a5:2 e5:1 c#5:1 | d5:1 b5:1 f#5:.5 b5:.5 c#6:1 | d6:2 b5:2 | b5:1 d6:1 g5:.5 b5:.5 d6:1 | c#6:2 e6:1 a5:1 | d6:4 | r:4", .42, 32)
    p.tune("glass", HOOK, .32, 60)
    return p.done()


def quiet():                                    # for reading by: the tune, half asleep
    p = Piece(12, 4, 72, 0, 19)
    cs = p.chords("D|A|Bm|G|D|A|G|A|Bm|G|Em|A")
    p.pad(cs, "choir", .07, 60), p.pad(cs, "strings", .05, 55)
    p.tune("celesta", "d5:1 a5:1.5 f#5:.5 a5:1 | b5:1 a5:2 r:1 | d5:1 b5:1.5 f#5:.5 b5:1 | d6:1 b5:2 r:1 | d5:1 a5:1.5 f#5:.5 a5:1 | b5:1 a5:2 r:1 | g5:1 f#5:1 e5:1 d5:1 | e5:3 r:1 | f#5:1 b5:1.5 a5:.5 f#5:1 | g5:1 d5:2 r:1 | e5:1 g5:1 b5:1 g5:1 | a5:3 r:1", .3)
    p.bass(cs, ((0, 3.5, 0),), "bass", .3)
    return p.done()


def film():                                     # sixteen bars, two seconds each: film.h is cut to them
    p = Piece(16, 4, 120, 0, 20)
    cs = p.chords("D|D|G|Gm|Dm|A#|Dm|D|D|A|Bm|G|D|A|G|D")
    p.pad(cs[:4], "choir", .13, 60), p.pad(cs[1:4], "strings", .09, 62)
    p.tune("glass", "a4:2 d5:2 | " + HOOK + " | b5:1.5 a5:.5 g5:1 b5:1 | bb5:2 g5:1 d5:1", .3, 0)
    for k in range(8):                          # it opens its eye
        p.play("metal", 38 + k, 12 + k * .5, .4, .05 + .02 * k, .6)
    for q in (16, 16.02, 18.5, 20, 22, 23):     # and that was that
        p.play("kick", 0, q, .3, .9, .5)
    p.play("metal", 33, 16, 2, .5, .8), p.play("metal", 38, 20, 2, .4, .8)
    p.pad(cs[4:6], "choir", .17, 55), p.pad(cs[4:6], "trumpet", .1, 50)
    p.tune("strings", "d6:.5 c#6:.5 d6:.5 a5:.5 bb5:.5 a5:.5 f5:1 | d5:.5 f5:.5 bb5:.5 a5:.5 f5:.5 e5:.5 d5:1", .4, 16)
    for q in (25, 27):
        p.play("glass", 86, q, .3, .1, .9)
    p.tune("celesta", HOOK, .4, 28)             # something small
    for k in range(16):
        p.play("snare", 0, 30 + k / 8, .1, .03 + .012 * k, .3)
    on = cs[8:15]
    p.play("metal", 50, 32, 1, .3, .7)
    p.bass(on, FUNK, vol=.3), p.pad(on, "strings", .07, 62), stabs(p, on, (.5, 1.5, 2.5, 3.5), "trumpet", .07, 66)
    p.beat(15, (0, 1, 2, 3), (), (.5, 1.5, 2.5, 3.5), (.42, .2, .1), from_=8), clap(p, 15, v=.22, from_=8)
    p.tune("lead", HOOK + " | e5:.5 a5:.75 e5:.75 c#5:.5 e5:.5 a5:1 | d5:.5 b5:.75 f#5:.75 b5:.5 c#6:.5 d6:1 | b5:.5 a5:.5 g5:.5 f#5:.5 g5:1 b5:1 | " + HOOK + " | c#6:.5 a5:.75 e5:.75 a5:.5 c#6:.5 e6:1 | d6:.5 b5:.5 g5:.5 b5:.5 d6:.5 e6:.5 f#6:.5 g6:.5", .2, 32, legato=.8)
    p.tune("glass", "f#5:2 a5:2 | e5:2 a5:2 | f#5:2 d6:2 | d6:2 b5:2 | f#5:2 a5:2 | a5:2 c#6:2 | b5:2 d6:2", .2, 32)
    for k in range(16):
        p.play("snare", 0, 58 + k / 8, .1, .05 + .016 * k, .3)
    for m in (50, 57, 62, 66, 69, 74):          # and there it is
        p.play("trumpet", m, 60, 1.6, .16, .7)
    p.play("kick", 0, 60, .3, .8, .4), p.play("metal", 50, 60, 1, .4, .8)
    return p.done()


PIECES = (title, isles, works, kingdom, core, boss, null, ending, quiet, film)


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
