#!/usr/bin/env python3
"""The band of Death Keeps Time (original tunes; docs/TESSEL.md). Each
piece goes round without a seam: what rings on past the last bar is heard
under the first.    python3 apps/tessel/music.py OUTDIR    writes .wav files"""
import re
import struct
import sys
import zlib

import numpy as np

RATE = 11025
SEMI = dict(c=0, d=2, e=4, f=5, g=7, a=9, b=11)
KINDS = {"": (0, 4, 7), "6": (0, 4, 7, 9), "7": (0, 4, 7, 10), "9": (0, 4, 10, 14), "M7": (0, 4, 7, 11), "m": (0, 3, 7), "m7": (0, 3, 7, 10), "m6": (0, 3, 7, 9), "o": (0, 3, 6, 9), "h": (0, 3, 6, 10), "+": (0, 4, 8, 10), "mM": (0, 3, 7, 11)}


def note(s):
    m = re.fullmatch(r"([a-g])([#b]?)(\d)", s)
    return SEMI[m[1]] + (m[2] == "#") - (m[2] == "b") + 12 * (int(m[3]) + 1)


def chord(s):
    m = re.fullmatch(r"([A-G])([#b]?)(.*)", s)
    return (SEMI[m[1].lower()] + (m[2] == "#") - (m[2] == "b")) % 12, KINDS[m[3]]


def env(t, d, a, r):
    return np.clip(t / a, 0, 1) * np.clip((d - t) / r, 0, 1)


def voice(kind, m, d, rs):
    """One note: `d` seconds long, though some of them ring for longer."""
    f = 440 * 2 ** ((m - 69) / 12)
    n = int(RATE * {"piano": min(2.6, d + .5), "celesta": 2.2, "vibes": 2.6, "bass": min(1.1, d + .15), "pizz": .5, "bell": 6.0, "harp": 2.0}.get(kind, d + .12))
    t = np.arange(n) / RATE
    w = 2 * np.pi * f * t
    lim = lambda k: k * f < RATE * .46      # noqa: E731  (nothing that would fold over)
    if kind == "piano":
        o = sum(np.sin(w * k * (1 + .0003 * k * k)) * .62 ** (k - 1) * np.exp(-t * (1.1 + .7 * k)) for k in range(1, 9) if lim(k))
        return o * np.clip(t / .004, 0, 1) * np.clip((n / RATE - t) / .12, 0, 1)
    if kind in ("celesta", "vibes"):
        o = np.sin(w) * np.exp(-t * (2.2 if kind == "celesta" else 1.5)) + (.32 * np.sin(4 * w) * np.exp(-t * 7) if lim(4) else 0) + (.1 * np.sin(3 * w) * np.exp(-t * 5) if lim(3) else 0)
        return o * (1 + (.22 * np.sin(2 * np.pi * 5 * t) if kind == "vibes" else 0)) * np.clip(t / .003, 0, 1) * np.clip((n / RATE - t) / .2, 0, 1)
    if kind == "harp":
        return sum(np.sin(w * k) * .5 ** (k - 1) * np.exp(-t * (1.8 + k)) for k in range(1, 6) if lim(k)) * np.clip(t / .004, 0, 1) * np.clip((n / RATE - t) / .2, 0, 1)
    if kind == "bass":
        return sum(np.sin(w * k) * (1, .7, .4, .2, .1)[k - 1] * np.exp(-t * (2.4 + 1.6 * k)) for k in range(1, 6)) * np.clip(t / .008, 0, 1) * np.clip((n / RATE - t) / .06, 0, 1) * 1.25
    if kind == "pizz":
        return sum(np.sin(w * k) * .55 ** (k - 1) * np.exp(-t * (8 + 3 * k)) for k in range(1, 7) if lim(k)) * np.clip(t / .004, 0, 1)
    if kind == "bell":
        return sum(a * np.sin(w * q + q) * np.exp(-t * e) for q, a, e in ((.5, .5, .5), (1, .9, .9), (1.19, .5, 1.3), (1.5, .35, 1.7), (2, .7, 1.6), (2.51, .22, 2.6), (3.01, .15, 3.4)) if q * f < RATE * .46) * np.clip(t / .004, 0, 1) * np.clip((n / RATE - t) / .5, 0, 1)
    vib = np.clip((t - .22) / .3, 0, 1) * np.sin(2 * np.pi * 5.4 * t + rs.rand() * 3)
    if kind == "clarinet":
        p = w + .035 * vib * f / 60
        return sum(np.sin(p * k) * a for k, a in ((1, 1), (3, .38), (5, .2), (7, .09), (2, .05), (4, .04)) if lim(k)) * env(t, d + .08, .035, .08)
    if kind == "trumpet":           # with a mute in it: thin below and bright about 1500
        p = w + .05 * vib * f / 60
        o = sum(np.sin(p * k) * (.14 + np.exp(-((k * f - 1500) / 620) ** 2)) / k ** .35 for k in range(1, 14) if lim(k))
        return o * env(t, d + .06, .03, .07) * (1 + .1 * vib)
    if kind == "strings":
        o = 0
        for det in (-.0035, .0005, .0042):
            ph = rs.rand() * 6.28
            o = o + sum(np.sin((w * (1 + det) + ph + .05 * vib * f / 80) * k) / k ** 1.45 for k in range(1, 9) if lim(k))
        n2 = np.clip(t / min(.28, d * .4), 0, 1) * np.clip((d + .12 - t) / .24, 0, 1)
        return o * n2 * .5
    if kind == "brush":
        x = rs.randn(n)
        return np.diff(x, prepend=0) * np.exp(-t * m) * np.clip(t / .012, 0, 1) * .4
    if kind == "tick":
        return np.sin(2 * np.pi * (2300 if m else 1700) * t) * np.exp(-t * 160) + np.sin(2 * np.pi * (820 if m else 610) * t) * np.exp(-t * 90) * .7
    if kind == "drum":
        return np.sin(2 * np.pi * (52 * t + 1.1 * (1 - np.exp(-t * 28)))) * np.exp(-t * 7) * np.clip(t / .003, 0, 1) * 1.4
    raise KeyError(kind)


class Piece:
    def __init__(self, bars, beats, bpm, swing=0.0, seed=1):
        self.beats, self.spb, self.swing = beats, 60 / bpm, swing
        self.n = int(round(bars * beats * self.spb * RATE))
        self.dry, self.wet = np.zeros(self.n), np.zeros(self.n)
        self.rs = np.random.RandomState(seed)

    def at(self, beat):             # the second quaver of a pair is late
        q = beat % 1
        return (beat - q + (q + self.swing * (1 - abs(2 * q - 1)))) * self.spb

    def play(self, kind, m, beat, length, vol=1.0, wet=.35):
        a = voice(kind, m, length * self.spb, self.rs) * vol
        i = (int(self.at(beat) * RATE) + np.arange(len(a))) % self.n
        np.add.at(self.dry, i, a), np.add.at(self.wet, i, a * wet)

    def tune(self, kind, text, vol, start=0.0, up=0, legato=.94, wet=.4):
        """'e5:1.5 r:1 ...'; a bar line is only for the eye, and checked."""
        b = start
        for w in text.replace("|", " | ").split():
            if w == "|":
                assert abs((b - start) % self.beats) < 1e-6, (text[:30], b)
                continue
            p, d = w.split(":")
            d = float(d)
            if p != "r":
                self.play(kind, note(p) + up, b, d * legato, vol * (1.08 if b % self.beats < .01 else 1), wet)
            b += d
        return b

    def chords(self, text):
        out, b = [], 0.0
        for bar in text.split("|"):
            cs = bar.split()
            for c in cs:
                out.append((b, self.beats / len(cs)) + chord(c))
                b += self.beats / len(cs)
        return out

    def near(self, root, ks, mid):      # the notes of a chord, close about `mid`
        return sorted(mid - 6 + (root + k - mid + 6) % 12 for k in ks)

    def done(self):
        k = int(RATE * 1.9)
        r = np.random.RandomState(5).randn(k) * np.exp(-np.arange(k) / RATE * 3.6)
        r = np.convolve(r, np.ones(3) / 3, "same")
        r /= np.sqrt((r ** 2).sum())
        h = np.zeros(self.n)
        np.add.at(h, (np.arange(k) + 180) % self.n, r)
        a = self.dry + np.fft.irfft(np.fft.rfft(self.wet) * np.fft.rfft(h), self.n) * .8
        s = np.fft.rfft(a)
        f = np.fft.rfftfreq(self.n, 1 / RATE)
        a = np.fft.irfft(s / (1 + (f / 4300) ** 6) * (f > 35), self.n)
        a /= np.percentile(np.abs(a), 99.7) * 1.12
        a = np.tanh(a * 1.05) / np.tanh(1.05)
        return a / np.abs(a).max()


def foxtrot(p, cs, bass=.5, comp=.16, brush=.2, mid=62, walk=False):
    for b, d, root, ks in cs:
        for k in range(int(d)):
            on = int(b + k) % 2 == 0
            lo = 36 + (root - 4) % 12 + 4
            if walk:
                p.play("bass", lo + (0, ks[1], ks[2], ks[-1] if ks[-1] < 12 else ks[2])[k % 4], b + k, .9, bass, .12)
            elif on:
                p.play("bass", lo + (0 if k % 4 == 0 else ks[2] - 12 if lo + ks[2] > 50 else ks[2]), b + k, 1.2, bass, .12)
            if not on:
                for m in p.near(root, ks, mid):
                    p.play("piano", m, b + k, .35, comp, .3)
                if brush:
                    p.play("brush", 14, b + k, .3, brush, .2)
            elif brush:
                p.play("brush", 26, b + k, .15, brush * .5, .2)
                p.play("brush", 34, b + k + .5, .1, brush * .35, .2)


def pad(p, cs, vol=.12, mid=60, kind="strings"):
    for b, d, root, ks in cs:
        for m in p.near(root, ks, mid):
            p.play(kind, m, b, d, vol, .6)


def title():
    p = Piece(16, 4, 138, .14, 1)
    cs = p.chords("C6|A7|D7|G7|C6|C7 E7|F6 Fm6|C6 G+|E7|E7|A7|A7|D7|Ab7|G7|G+")
    foxtrot(p, cs, .5, .13, .16)
    pad(p, cs, .07, 67)
    p.tune("trumpet", "g4:1 e5:2 d#5:1 | e5:1 c#5:3 | d5:1 f#5:2 e5:1 | f5:1 d5:3 | e5:1 g5:2 f#5:1 | g5:1 bb5:1 g#5:2 | a5:1.5 c6:.5 ab5:2 | g5:3 r:1 |"
           "b5:2 g#5:2 | e5:1 f5:1 f#5:1 g#5:1 | a5:2 g5:2 | e5:1 c#5:1 a4:2 | d5:1 e5:1 f#5:1 a5:1 | ab5:1.5 gb5:.5 eb5:2 | g5:4 | d#5:2 r:2", .3)
    for b, s in ((14, "c6:.5 d6:.5 e6:.5 g6:.5"), (30, "g6:.5 e6:.5 c6:.5 g5:.5"), (46, "c#6:.5 e6:.5 g6:.5 a6:.5"), (57, "b5:.5 d6:.5 f6:.5 g6:.5 b6:1"), (62, "d#6:.5 b5:.5 g5:.5 d#5:.5")):
        p.tune("celesta", s, .2, b)
    return p.done()


def home():
    p = Piece(16, 4, 92, .16, 2)
    cs = p.chords("F6|D7|Gm7|C9|F6|F7|Bb6 Bbm6|F6 C7|Am7|D7|Gm7|Bbm6|F6 D7|Gm7 C7|F6 Fo|Gm7 C+")
    for b, d, root, ks in cs:
        p.play("bass", 36 + (root - 4) % 12 + 4, b, d * .8, .36, .2)
        ms = p.near(root, ks, 60)
        for k in range(int(d * 2)):
            p.play("piano", ms[(0, 2, 1, 3, 2, 1, 3, 2)[k % 8] % len(ms)], b + k * .5, .8, .13, .4)
    p.tune("clarinet", "r:1 c5:1 d5:1 f5:1 | a5:2.5 g5:.5 f#5:1 | g5:1.5 bb5:.5 a5:1 g5:1 | e5:3 r:1 | r:1 c5:1 d5:1 f5:1 | a5:2 eb5:2 | d5:1.5 f5:.5 db5:2 | c5:3 r:1 |"
           "r:1 e5:1 g5:1 c6:1 | b5:1 a5:1 f#5:2 | bb5:1.5 a5:.5 g5:1 d5:1 | db5:2 f5:1 g5:1 | a5:1.5 f5:.5 f#5:1 a5:1 | g5:1 d5:1 e5:2 | f5:3 r:1 | r:4", .23, wet=.5)
    p.tune("celesta", "a5:.5 c6:.5 f6:.5 a6:1.5 r:1 | g6:.5 f6:.5 d6:.5 bb5:.5 g#5:2", .13, 56)
    return p.done()


def street():
    p = Piece(16, 4, 126, .2, 3)
    cs = p.chords("Dm6|Dm6|Gm6|A7|Dm6|Bb7|Eh A7|Dm6 A+|Gm7|C7|FM7|Bb6|Eh|A7|Dm6 Bb7|A7")
    foxtrot(p, cs, .46, .1, .2, 60, True)
    p.tune("trumpet", "r:1 a4:.5 d5:.5 f5:1 e5:.5 d5:.5 | b4:1 r:3 | r:1 bb4:.5 d5:.5 g5:1 f5:.5 d5:.5 | c#5:1 r:3 | r:1 a4:.5 d5:.5 f5:1 a5:1 | ab5:1.5 f5:.5 d5:2 | bb4:1 d5:1 c#5:1 e5:1 | d5:2 r:2 |"
           "bb5:1.5 a5:.5 g5:1 d5:1 | e5:1 g5:1 bb4:2 | a5:1.5 g5:.5 e5:1 c5:1 | d5:3 r:1 | g5:1 e5:1 bb4:1 d5:1 | c#5:1 e5:1 g5:1 bb5:1 | a5:1.5 f5:.5 ab5:1 f5:1 | e5:2 r:2", .22)
    p.tune("clarinet", "r:4 | r:1 d6:.5 b5:.5 a5:.5 f5:.5 r:1 | r:4 | r:1 c#6:.5 a5:.5 g5:.5 e5:.5 r:1", .13)
    return p.done()


def house():
    p = Piece(24, 3, 100, 0, 4)
    cs = p.chords("Cm|Cm|Fm6|Fm6|Dh|G7|Cm|Co|Ab|Ab|Fm7|Bb7|EbM7|Co|Dh|G+|Cm|CmM|Cm7|Fm6|Ab7|G7|Cm|G7")
    pad(p, cs, .15, 58)
    for b, d, root, ks in cs:
        p.play("pizz", 36 + (root - 4) % 12 + 4, b, 1, .55, .5)
        for k in (1, 2):
            for m in p.near(root, ks[:3], 62):
                p.play("harp", m, b + k, .5, .06, .6)
    p.tune("celesta", "g5:1 c6:1 eb6:1 | d6:2 c6:1 | ab5:1 c6:1 f6:1 | d6:3 | f6:1 d6:1 ab5:1 | g5:2 b5:1 | c6:3 | r:3 | eb6:1 c6:1 ab5:1 | g5:2 ab5:1 | c6:1 ab5:1 f5:1 | d6:3 | bb5:1 d6:1 g6:1 | gb6:2 eb6:1 | f6:1 d6:1 c6:1 | b5:3 |"
           "g5:1 c6:1 eb6:1 | b5:3 | bb5:1 eb6:1 g6:1 | f6:2 d6:1 | gb6:1 eb6:1 c6:1 | b5:1 d6:1 f6:1 | eb6:3 | r:3", .24, wet=.7)
    return p.done()


def club():
    p = Piece(16, 4, 100, .24, 5)
    cs = p.chords("Eb6|G7|Cm7|Gb7 F7|Bb7|Bb+|Eb6 C7|Fm7 Bb7|Eb6|G7|Cm7|F9|Ab6 Abm6|Eb6 C7|Fm7 Bb7|Eb6 Bb+")
    foxtrot(p, cs, .5, .12, .28, 62)
    p.tune("trumpet", "r:1 bb4:1 c5:1 eb5:1 | f5:2.5 d5:.5 b4:1 | eb5:1.5 g5:.5 bb5:2 | bb5:1 gb5:1 a5:1 f5:1 | ab5:2.5 g5:.5 f5:1 | gb5:2 d5:2 | g5:1.5 bb5:.5 g5:1 e5:1 | f5:3 r:1 |"
           "r:1 bb4:1 c5:1 eb5:1 | f5:2 g5:.5 f5:.5 d5:1 | eb5:1 g5:1 c6:2 | a5:1.5 g5:.5 f5:1 eb5:1 | c6:2 b5:2 | bb5:1.5 g5:.5 e5:1 g5:1 | f5:1 ab5:1 g5:.5 f5:.5 d5:1 | eb5:3 r:1", .22, wet=.5)
    p.tune("vibes", "g5:4 | r:2 d6:1 f6:1 | g6:4 | r:4 | d6:4 | r:2 gb6:1 d6:1 | bb5:4 | r:2 ab5:1 d6:1 | g6:4 | r:2 f6:1 b5:1 | bb5:4 | r:2 g6:1 eb6:1 | c6:2 eb6:2 | g6:4 | r:4 | bb5:1 eb6:1 gb6:2", .15, wet=.6)
    return p.done()


def shop():
    p = Piece(16, 4, 120, 0, 6)
    cs = p.chords("G6|G6|Am7|D7|G6|E7|Am7|D7|Cm6|G6|A7|D7|G6 E7|Am7 D7|G6 Go|Am7 D7")
    for b, d, root, ks in cs:
        ms = p.near(root, ks, 64)
        for k in range(int(d)):
            p.play("tick", int(b + k) % 2, b + k, .05, .11, .25)
            p.play("pizz", (36 + (root - 4) % 12 + 4) + (0 if k % 2 == 0 else 7 if ks[2] == 7 else 6), b + k, .5, .42 if k % 2 == 0 else .3, .3)
            for m in ms[1:3]:
                p.play("pizz", m, b + k + .5, .3, .14, .4)
    p.tune("celesta", "d6:.5 b5:.5 g5:.5 b5:.5 d6:1 e6:1 | d6:1 b5:1 g5:2 | c6:.5 a5:.5 e5:.5 a5:.5 c6:1 e6:1 | d6:1 c6:1 f#5:2 | b5:.5 d6:.5 g6:.5 d6:.5 b5:1 a5:1 | g#5:1 b5:1 e6:2 | c6:1 e6:1 a5:1 c6:1 | f#5:1 a5:1 d6:2 |"
           "eb6:.5 c6:.5 g5:.5 c6:.5 eb6:2 | d6:.5 b5:.5 g5:.5 b5:.5 d6:2 | c#6:1 e6:1 g6:1 e6:1 | f#6:1 d6:1 a5:2 | b5:1 d6:1 g#5:1 b5:1 | c6:1 a5:1 f#5:1 c6:1 | b5:1 g5:1 bb5:1 db6:1 | c6:1 a5:1 d6:2", .24, wet=.5)
    return p.done()


def finale():
    p = Piece(12, 4, 66, 0, 7)
    cs = p.chords("Am|Am|F7|F7|Dm6|Dm6|E7|E7|Am|Eb7|Dh|E+")
    pad(p, cs, .17, 53)
    for b, d, root, ks in cs:
        p.play("drum", 0, b, .5, .5, .4), p.play("drum", 0, b + .5, .5, .3, .4)
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 3, .4, .3)
    for k in range(48):
        p.play("tick", k % 2, k, .05, .09, .5)
    p.tune("piano", "r:2 e5:1 a5:1 | g#5:2 r:2 | r:2 eb5:1 a5:1 | g5:3 r:1 | r:2 f5:1 b5:1 | a5:2 r:2 | r:2 d5:1 g#5:1 | b5:3 r:1 | r:1 c6:1 b5:1 a5:1 | bb5:3 r:1 | r:1 ab5:1 f5:1 d5:1 | c5:2 g#4:2", .26, wet=.7)
    return p.done()


def bells():
    p = Piece(10, 4, 60, 0, 8)
    for b, m, v in ((0, 50, .5), (6, 57, .3), (12, 48, .45), (18, 55, .3), (24, 46, .5), (30, 53, .3), (35, 45, .45)):
        p.play("bell", m, b, 4, v, .9)
    pad(p, [(0, 12, 2, (0, 3, 7)), (12, 12, 0, (0, 5, 7)), (24, 10, 10, (0, 4, 7)), (34, 6, 9, (0, 5, 7))], .1, 50)
    p.tune("celesta", "r:3 a5:1 d6:1 f6:3 | r:3 g5:1 c6:1 f6:1 e6:2 | r:3 f5:1 bb5:1 d6:3 | r:2 e5:1 a5:1 d6:2 c#6:2", .12, 4, wet=.9)
    return p.done()


def hunt():
    p = Piece(16, 4, 168, .1, 9)
    cs = p.chords("Em6|Em6|C7|B7|Em6|Em6|F#h|B7|Am6|Am6|Em6|C7|F#h|B7|Em6 C7|B+")
    foxtrot(p, cs, .5, .11, .2, 60, True)
    for b, d, root, ks in cs:           # and somebody running
        ms = p.near(root, ks[:3], 57)
        for k in range(int(d * 2)):
            p.play("pizz", ms[k % 3], b + k * .5, .3, .17, .3)
    p.tune("clarinet", "e5:.5 f#5:.5 g5:.5 b5:.5 c#6:1 b5:1 | g5:2 r:2 | e5:.5 g5:.5 bb5:.5 c6:.5 bb5:1 g5:1 | f#5:1 d#5:1 b4:2 | e5:.5 f#5:.5 g5:.5 b5:.5 e6:1 c#6:1 | b5:2 r:2 | a5:1 c6:1 e6:1 c6:1 | b5:1 a5:1 f#5:2 |"
           "c6:1.5 b5:.5 a5:1 f#5:1 | e5:2 r:2 | b5:1.5 a5:.5 g5:1 e5:1 | c5:1 e5:1 bb5:2 | a5:.5 g5:.5 f#5:.5 e5:.5 c5:1 a5:1 | f#5:1 a5:1 d#6:2 | e6:1 b5:1 bb5:1 g5:1 | g5:2 d#5:2", .2)
    p.tune("trumpet", "r:4 | r:1 e5:.5 e5:.5 g5:1 r:1 | r:8 | r:4 | r:1 e5:.5 e5:.5 b5:1 r:1", .16)
    return p.done()


def tower():
    p = Piece(16, 4, 112, 0, 10)
    cs = p.chords("Dm|Dm|Bb|Bb|Gm|Gm|A7|A7|Dm|F7|Bb|Bbm6|Eh|A7|Dm|A+")
    pad(p, cs, .13, 57), pad(p, cs, .08, 69)
    for b, d, root, ks in cs:
        ms = p.near(root, ks[:3], 50)
        for k in range(int(d * 2)):     # round and round, like a wheel
            p.play("pizz", ms[(0, 1, 2, 1)[k % 4]] + (12 if k % 8 == 6 else 0), b + k * .5, .3, .34, .4)
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 2, .4, .2), p.play("drum", 0, b, .5, .35, .4)
    for k in range(64):
        p.play("tick", k % 2, k, .05, .13, .4)
    p.tune("strings", "a4:4 | d5:2 e5:2 | f5:4 | d5:2 f5:2 | g5:4 | bb5:2 a5:2 | g5:2 e5:2 | c#5:4 | a5:4 | c6:2 a5:2 | bb5:4 | db6:2 bb5:2 | g5:2 bb5:2 | a5:2 e5:2 | f5:2 d5:2 | c#5:4", .3, wet=.7)
    p.tune("celesta", "r:4 | r:4 | bb5:1 f5:1 d5:1 f5:1 | r:4 | bb5:1 g5:1 d5:1 g5:1 | r:4 | r:4 | e6:1 c#6:1 a5:1 g5:1", .13)
    return p.done()


PIECES = (home, street, house, club, shop, finale, title, bells, hunt, tower)      # as story.py's MUSIC, from 1


def eight(a, seed):
    """Eight bits, with a little noise so that the quiet parts stay smooth."""
    r = np.random.RandomState(seed)
    return np.clip(np.round(128 + a * 126 + r.rand(len(a)) - r.rand(len(a))), 0, 255).astype(np.uint8)


def blob(k):
    """One piece: the Sound Manager's standard header, its loop the whole
    of it."""
    a = eight(PIECES[k](), k)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 60) + a.tobytes()


def all_blobs():
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(4) as ex:
        return list(ex.map(blob, range(len(PIECES))))


if __name__ == "__main__":
    import wave
    for f, b in zip(PIECES, all_blobs()):
        a = np.frombuffer(b[22:], np.uint8)
        with wave.open("%s/%s.wav" % (sys.argv[1], f.__name__), "wb") as w:
            w.setparams((1, 1, RATE, 0, "NONE", ""))
            w.writeframes(a.tobytes())
        x = a.astype(float) - 128
        print("%-7s %5.1f s  rms %4.1f  seam %d  %08x" % (f.__name__, len(a) / RATE, np.sqrt((x ** 2).mean()), abs(x[0] - x[-1]), zlib.crc32(b)))
