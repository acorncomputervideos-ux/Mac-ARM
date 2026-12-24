#!/usr/bin/env python3
"""The pictures of Edwin's Night Out (original): Edwin and everyone he meets,
the tiles of the rooftops and the skies behind them, all drawn from shapes.

    art.py OUT.bin        write them (needs Pillow and numpy)
    art.py --sheet DIR    look at them
"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import edwin  # noqa: E402

Z = 8


def rgb(v):
    return (v >> 16, v >> 8 & 255, v & 255)


# ---- a pen that leaves pixels, not smudges ----
class Pen:
    def __init__(self, w, h, scale=1.0):
        self.w, self.h, self.s = w, h, scale
        self.a = np.zeros((h, w, 4), np.uint8)

    def shape(self, col, draw, over=None, need=0.5):
        im = Image.new("L", (self.w * Z, self.h * Z), 0)
        draw(ImageDraw.Draw(im))
        m = np.asarray(im.resize((self.w, self.h), Image.BOX)) >= 255 * need
        if over is True:
            m &= self.a[:, :, 3] > 0
        elif over is not None:
            m &= np.any([np.all(self.a[:, :, :3] == rgb(c), 2) & (self.a[:, :, 3] > 0) for c in over], 0)
        self.a[m] = rgb(col) + (255,)

    def ball(self, c, x, y, rx, ry=None, turn=0, **k):
        ry = ry or rx
        s, t, q = math.sin(math.radians(turn)), math.cos(math.radians(turn)), Z * self.s
        pts = [((x + rx * math.cos(a) * t - ry * math.sin(a) * s) * q, (y + rx * math.cos(a) * s + ry * math.sin(a) * t) * q)
               for a in (i * math.tau / 60 for i in range(60))]
        self.shape(c, lambda d: d.polygon(pts, fill=255), **k)

    def line(self, c, pts, w0, w1=None, **k):
        w1 = w1 or w0
        n, p, z = len(pts), [pts[0]] + list(pts) + [pts[-1]], Z * self.s

        def paint(d):
            for i in range(1, n):
                for j in range(25):
                    t = j / 24
                    q = [0.5 * (2 * p[i][a] + (p[i + 1][a] - p[i - 1][a]) * t + (2 * p[i - 1][a] - 5 * p[i][a] + 4 * p[i + 1][a] - p[i + 2][a]) * t * t
                                + (3 * p[i][a] - p[i - 1][a] - 3 * p[i + 1][a] + p[i + 2][a]) * t ** 3) for a in (0, 1)]
                    r = (w0 + (w1 - w0) * (i - 1 + t) / (n - 1)) / 2 * z
                    d.ellipse([q[0] * z - r, q[1] * z - r, q[0] * z + r, q[1] * z + r], fill=255)
        self.shape(c, paint, **k)

    def poly(self, c, pts, **k):
        q = Z * self.s
        self.shape(c, lambda d: d.polygon([(x * q, y * q) for x, y in pts], fill=255), **k)

    def box(self, c, x, y, w, h):
        x0, y0, x1, y1 = max(int(x), 0), max(int(y), 0), min(int(x + w), self.w), min(int(y + h), self.h)
        if x1 > x0 and y1 > y0:
            self.a[y0:y1, x0:x1] = rgb(c) + (255,)

    def put(self, c, *dots):
        for x, y in dots:
            if 0 <= x < self.w and 0 <= y < self.h:
                self.a[int(y), int(x)] = rgb(c) + (255,)

    def rim(self, top, side=None, of=None):     # light along the upper edge, so that a dark thing shows at night
        m = self.a[:, :, 3] > 0
        up = m & ~np.vstack([np.zeros((1, self.w), bool), m[:-1]])
        lr = m & ~up & (~np.hstack([np.zeros((self.h, 1), bool), m[:, :-1]]) | ~np.hstack([m[:, 1:], np.zeros((self.h, 1), bool)]))
        if of is not None:
            is_ = np.any([np.all(self.a[:, :, :3] == rgb(c), 2) for c in of], 0)
            up, lr = up & is_, lr & is_
        self.a[up] = rgb(top) + (255,)
        if side is not None:
            self.a[lr] = rgb(side) + (255,)

    def outline(self, c):                       # a line round the outside
        m = self.a[:, :, 3] > 0
        o = np.zeros_like(m)
        o[1:] |= m[:-1]
        o[:-1] |= m[1:]
        o[:, 1:] |= m[:, :-1]
        o[:, :-1] |= m[:, 1:]
        self.a[o & ~m] = rgb(c) + (255,)

    def flip(self):
        p = Pen(self.w, self.h)
        p.a = self.a[:, ::-1].copy()
        return p


# ---- Edwin, half as big as on the desktop: the same poses, with a face to suit ----
class Small(Pen):
    KEY = {"k": 0x1b1b26, "d": 0x2c2c3e, "r": 0x7878a8, "w": 0xf8f8f4, "y": 0xe8e850, "p": 0x101014, "n": 0xb07880, "i": 0x6a5060, "g": 0xc9c9d2, "m": 0xe89098, "s": 0xd4dce8, "b": 0x5f8fc4}

    def __init__(self):
        super().__init__(36, 26, 0.5)
        self.head = (0, 0)
        self.dx, self.dy = 2, 4                 # room round him, for his tail and his hat

    def shape(self, letter, draw, over=None, need=0.5):
        class Moved:                            # everything a little to the right and down
            def __init__(s, d):
                s.d = d

            def polygon(s, pts, fill):
                s.d.polygon([(x + self.dx * Z, y + self.dy * Z) for x, y in pts], fill=fill)

            def ellipse(s, b, fill):
                s.d.ellipse([b[0] + self.dx * Z, b[1] + self.dy * Z, b[2] + self.dx * Z, b[3] + self.dy * Z], fill=fill)
        ov = None
        if over is not None:
            if "." in over:
                ov = None
            else:
                ov = [self.KEY[c] for c in over]
        Pen.shape(self, self.KEY[letter], lambda d: draw(Moved(d)), ov, need)

    def put(self, c, *dots):
        pass

    def light(self):
        self.rim(self.KEY["r"], None, [self.KEY["k"], self.KEY["d"]])


def small_head(p, x, y, eye="open", tilt=0):
    p.poly("k", [(x - 8, y - 2), (x - 7, y - 14), (x + 0, y - 6)])
    p.poly("k", [(x + 1, y - 6), (x + 7, y - 14), (x + 8, y - 2)])
    p.ball("k", x, y, 8.6, 7.4)
    p.ball("k", x + 4, y + 2.4, 5.6, 4.4)
    p.light()
    ix, iy = int(x / 2) + p.dx, int(y / 2) + p.dy
    p.head = (ix, iy)
    dot = lambda c, *d: Pen.put(p, p.KEY[c], *d)        # noqa: E731
    for ex in (ix - 1, ix + 2):
        if eye in ("open", "wide"):
            dot("y", (ex, iy - 1), (ex, iy))
            dot("p", (ex + 1, iy))
            dot("y", (ex + 1, iy - 1))
        elif eye == "happy":
            dot("y", (ex, iy))
        else:
            dot("r", (ex, iy), (ex + 1, iy))
    dot("n", (ix + 2, iy + 1))
    dot("g", (ix + 5, iy + 1), (ix - 4, iy + 1))


def cat(fn, *a):
    was = edwin.Pose, edwin.side_head
    edwin.Pose, edwin.side_head = Small, small_head
    try:
        return fn(*a)
    finally:
        edwin.Pose, edwin.side_head = was


def climb(n):                                   # up a pipe, seen from behind
    p = Pen(36, 26)
    k, d, r = Small.KEY["k"], Small.KEY["d"], Small.KEY["r"]
    s = 1 if n else -1
    p.line(k, [(18, 21), (15, 24), (12, 23), (11, 20)], 2.2, 1.6)
    p.ball(k, 18, 15, 5, 7.4)
    for sx in (-1, 1):
        p.line(d, [(18 + sx * 3, 11), (18 + sx * 6.5, 8 + sx * s * 2)], 2.8, 2.2)
        p.line(d, [(18 + sx * 3, 19), (18 + sx * 6, 21 - sx * s * 2)], 2.8, 2.2)
    p.ball(k, 18, 7, 4.6, 4)
    p.poly(k, [(13.4, 6), (13.8, 0.5), (17.4, 4)])
    p.poly(k, [(18.6, 4), (22.2, 0.5), (22.6, 6)])
    p.rim(r, None, [k, d])
    p.head = (18, 7)
    return p


def pounce(n):
    p = Small()
    p.line("k", [(14, 27), (7, 26), (1, 24 + n * 2)], 4, 3)
    p.line("k", [(16, 26), (30, 25), (42, 23)], 13, 11)
    p.line("d", [(17, 30), (9, 34), (4, 33)], 5, 3.4)
    p.line("k", [(18, 30), (11, 36), (6, 36)], 5, 3.4)
    p.line("d", [(42, 26), (52, 28), (60, 25)], 5, 3.6)
    p.line("k", [(41, 27), (51, 31), (59, 29)], 5, 3.6)
    p.light()
    small_head(p, 47, 17, "wide")
    p.ball("w", 42, 26, 3, 3, over="kdr")
    return p


def hatted(p):
    q = Pen(36, 26)
    q.a = p.a.copy()
    x, y = p.head
    for j, row in enumerate(("...rr...", "..rRRr..", "wwrRRRr.", "ww.rRRRr", ".wwwwwww", ".gwwwwww")):
        for i, c in enumerate(row):
            if c != ".":
                q.put({"r": 0xa81828, "R": 0xe0303c, "w": 0xfbfbff, "g": 0xc4cce0}[c], (x - 5 + i, y - 9 + j))
    return q


def edwins():
    e = [cat(edwin.sit, 0), cat(edwin.sit, 2), cat(edwin.sit, 0, "shut")] + [cat(edwin.walk, n) for n in range(8)] + [cat(edwin.walk, n, True) for n in range(8)]
    e += [cat(edwin.leap), cat(edwin.leap, True), pounce(0), pounce(1), climb(0), climb(1), cat(edwin.flop, 0), cat(edwin.flop, 1), cat(edwin.nap, 0), cat(edwin.nap, 1),
          cat(edwin.sit, 0, "shut", 1), cat(edwin.sit, 0, "shut", 2)]
    return e + [hatted(p) for p in e]


# ---- who and what he meets ----
def fish(n):
    p = Pen(16, 12)
    y = 6 + (n == 1) - (n == 3)
    p.ball(0x7fb0e0, 6.5, y, 5, 3.1)
    p.poly(0x5f8fc4, [(10, y), (15, y - 3.4), (14, y), (15, y + 3.6)])
    p.ball(0xd8ecff, 6, y + 1.4, 3.6, 1.2, over=True)
    p.put(0x141c30, (4, y - 1))
    p.put(0xffffff, (6, y - 2), (7, y - 2), (8, y - 2))
    p.outline(0x142040)
    return p


def bell(n):
    p = Pen(16, 16)
    w = (5.4, 4, 1.6, 4)[n]
    p.ball(0xffd048, 8, 7, w, 5)
    p.poly(0xffd048, [(8 - w, 7), (8 + w, 7), (8 + w + 1, 12), (8 - w - 1, 12)])
    p.poly(0xd89020, [(8 + w * .3, 3), (8 + w, 7), (8 + w + 1, 12), (8 + w * .3, 12)], over=[0xffd048])
    p.box(0xfff4b0, 8 - int(w * .6), 5, 1, 5)
    p.ball(0x9a5c10, 8, 13, 1.6)
    p.box(0xb87818, 7, 1, 2, 1)
    p.outline(0x402408)
    return p


def milk():
    p = Pen(16, 18)
    p.poly(0xf4f8ff, [(4, 8), (6, 5), (6, 2), (10, 2), (10, 5), (12, 8), (12, 17), (4, 17)])
    p.poly(0xb8cce8, [(9.5, 2), (10, 5), (12, 8), (12, 17), (10, 17), (10, 8)], over=True)
    p.box(0xd8303c, 5, 1, 6, 2)
    p.outline(0x203050)
    return p


def catnip():
    p = Pen(16, 16)
    p.line(0x2c7c3c, [(8, 15), (8, 8), (7, 3)], 1.6)
    for x, y, t in ((4.5, 10, 30), (11.5, 9, -30), (5, 5.5, 40), (10, 4.5, -40)):
        p.ball(0x58d060, x, y, 3.4, 1.7, t)
        p.ball(0xb0ff90, x, y - .6, 1.8, .7, t, over=True)
    p.ball(0xd890ff, 7.4, 2.4, 1.6)
    p.outline(0x103c24)
    return p


def pigeon(n):                                  # 0-1 walking, 2-3 flying
    p = Pen(20, 16)
    if n < 2:
        p.poly(0x5a6484, [(1, 9), (7, 6), (8, 10)])
        p.ball(0x8a94b4, 9.5, 8.5, 5.4, 4)
        p.ball(0x6c7698, 8.5, 8.6, 4, 2.4)
        p.line(0x5a6484, [(5, 9), (10, 10)], 1)
        hx = 14 + n
        p.line(0x4c9c88, [(12.6, 7), (hx, 4)], 3.6, 3)
        p.ball(0x74809f, hx, 3.6, 2.1)
        p.put(0xff9040, (hx, 3))
        p.box(0xf0c070, hx + 2, 4, 2, 1)
        p.box(0xe07858, 8 - n, 12, 1, 3)
        p.box(0xe07858, 11 + n, 12, 1, 3)
        p.box(0xe07858, 8 - n, 14, 2, 1)
        p.box(0xe07858, 11 + n, 14, 2, 1)
    else:
        p.ball(0x8a94b4, 10, 9, 5.4, 3)
        p.poly(0x5a6484, [(1, 9), (6, 7), (6, 10)])
        p.ball(0x74809f, 15.4, 7, 2.1)
        p.put(0xff9040, (16, 6))
        p.box(0xf0c070, 17, 7, 2, 1)
        p.poly(0xa4aecc, [(6, 8), (13, 8), (8, 1 if n == 2 else 15), (4, 2 if n == 2 else 14)])
        p.poly(0x5a6484, [(5, 3 if n == 2 else 13), (8, 1 if n == 2 else 15), (9, 4 if n == 2 else 12)])
    p.outline(0x1c2036)
    return p


def hedgehog(n):
    p = Pen(22, 15)
    for i in range(9):
        a = math.pi * (0.98 - i * .105)
        x, y = 9 + math.cos(a) * 7, 10 - math.sin(a) * 6
        p.poly(0x8a6844, [(x - 1.6, y + 2), (x + 1.8, y + 2), (x + math.cos(a) * 3.4, y - math.sin(a) * 3.8)])
    p.ball(0x5c4028, 9, 9.6, 7.4, 4.6)
    p.poly(0xd8b088, [(13, 6.6), (20.4, 10.4), (14, 13)])
    p.put(0x18100c, (15, 9), (20, 10))
    for i in range(4):
        p.put(0xb08c60, (5 + i * 3, 7 + i % 2 * 2))
    p.box(0xd8b088, 5 + n, 13, 2, 1)
    p.box(0xd8b088, 12 - n, 13, 2, 1)
    p.outline(0x1c120c)
    return p


def dog(n):                                     # a terrier with opinions
    p = Pen(32, 22)
    t = n / 4 * math.tau
    w, b, o = 0xf0e8d8, 0xb87844, 0xc8bca8
    for x, f in ((8, 0), (21, 2.2)):
        p.line(o, [(x, 13), (x + 3 * math.sin(t + f + 1), 19.6 - max(0, math.cos(t + f + 1)) * 2)], 2.8, 2.2)
    p.line(w, [(5, 10), (2.6, 6), (3.4, 3)], 2.4, 1.6)
    p.line(w, [(7, 12), (20, 11)], 8, 8.6)
    p.ball(b, 11, 9.6, 4.6, 3)
    for x, f in ((7, 3.1), (20, 5.3)):
        p.line(w, [(x, 13), (x + 3 * math.sin(t + f), 19.8 - max(0, math.cos(t + f)) * 2)], 3, 2.4)
    p.ball(w, 24, 7, 4.6, 4.2)
    p.poly(w, [(25, 5), (31, 7), (30.6, 10), (25, 11)])
    if n % 2:
        p.poly(0x7c2430, [(26, 9), (30, 9.6), (27, 11.4)])
    p.poly(b, [(20, 2), (23.6, 3), (21.6, 8.6), (18.6, 6.6)])
    p.put(0x18100c, (26, 5), (30, 7), (30, 6), (31, 7))
    p.box(0xd02838, 20, 11, 4, 2)
    p.outline(0x2a1c14)
    return p


def owl(n):
    p = Pen(28, 20)
    up = (-1, 0, 1)[n]
    for s in (-1, 1):
        p.poly(0x8c6844, [(14, 8), (14 + s * 13, 8 - up * 6), (14 + s * 11, 12 - up * 3), (14 + s * 4, 14)])
        p.poly(0x5c4028, [(14 + s * 8, 9 - up * 4), (14 + s * 13, 8 - up * 6), (14 + s * 11, 12 - up * 3), (14 + s * 7, 12 - up * 2)])
    p.ball(0xa88458, 14, 11, 4.8, 6.4)
    p.ball(0xe8d4b0, 14, 13, 2.8, 4)
    p.ball(0xe8d4b0, 14, 6.6, 4.2, 3.2)
    for s in (-1, 1):
        p.poly(0x8c6844, [(14 + s * 2, 4), (14 + s * 5, 1), (14 + s * 4.6, 6)])
        p.ball(0xffd040, 14 + s * 2.2, 6.6, 1.5)
        p.put(0x101014, (13 + (s > 0) * 3 - (s < 0) * 2, 6))
    p.poly(0xf09030, [(13, 8), (15, 8), (14, 10)])
    p.outline(0x24180e)
    return p


def magpie(n):                                  # 0-3 flying, 4 sitting, 5 dizzy
    p = Pen(48, 34)
    k, b, w = 0x181a28, 0x3c60b0, 0xf4f6fc
    if n < 4:
        up = (1, .3, -.8, .2)[n]
        p.line(k, [(14, 18), (5, 19), (0, 21)], 5, 3)
        p.line(0x2c8c7c, [(12, 17), (3, 18)], 1.6)
        p.poly(k, [(16, 15), (28, 15), (20, 15 - 14 * up), (8, 15 - 12 * up)])
        p.poly(w, [(12, 15 - 9 * up), (20, 15 - 12 * up), (22, 15 - 6 * up), (16, 15 - 4 * up)])
        p.ball(k, 24, 17, 10, 6)
        p.ball(w, 24, 21, 7, 3, over=[k])
        p.poly(b, [(18, 15), (29, 15), (24, 15 - 7 * up)], over=[k])
        hx, hy = 34, 13
    else:
        p.line(k, [(18, 26), (9, 31), (4, 33)], 5, 3)
        p.ball(k, 23, 20, 7.4, 9, 20)
        p.ball(w, 25, 24, 4.6, 5, over=[k])
        p.poly(b, [(15, 16), (20, 15), (18, 28), (13, 27)])
        p.box(0x30303c, 22, 28, 1, 5)
        p.box(0x30303c, 26, 28, 1, 5)
        hx, hy = 28, 10
    p.ball(k, hx, hy, 6, 5.4)
    p.poly(0x4c4c5c, [(hx + 4, hy - 2), (hx + 13, hy + 1), (hx + 4, hy + 3)])
    if n == 5:
        for a in (-1, 0, 1):
            p.put(0xffffff, (hx + 1 + a, hy - 1 + a), (hx + 1 - a, hy - 1 + a))
            p.ball(0xffe060, hx + a * 7, hy - 8 + abs(a) * 2, 1.4)
    else:
        p.ball(0xffffff, hx + 1.6, hy - 1.4, 1.9)
        p.put(0x101014, (hx + 2, hy - 2))
        p.ball(0xffd048, hx + 11, hy + 4.6, 2.4)            # what it stole
        p.put(0xfff4b0, (hx + 10, hy + 3))
    p.rim(0x6878b0, None, [k])
    p.outline(0x0c0c18)
    return p


def puff(n):
    p = Pen(24, 24)
    r = 4 + n * 2
    for c, o, q in ((0x8c88a4, 0, 1), (0xb8b4cc, -1, .8), (0xdcd8ea, -2, .5)):
        for i in range(4):
            p.ball(c, 12 + math.cos(i * 1.57 + n * .5) * r * .55 + o * .4, 12 + math.sin(i * 1.57 + n * .5) * r * .5 + o * .6, r * .62 * q)
    return p


def spark(n):
    p = Pen(11, 11)
    for r, c in ((5 - n, 0xffe890), (3 - n, 0xffffff)):
        if r > 0:
            for d in range(-r, r + 1):
                p.put(c, (5 + d, 5), (5, 5 + d))
    return p


def lamp(lit):
    p = Pen(24, 48)
    if lit:
        p.ball(0xffe8a0, 12, 9, 6)
    p.box(0x20242c, 11, 14, 3, 32)
    p.box(0x3c4454, 11, 14, 1, 32)
    p.box(0x20242c, 9, 44, 7, 4)
    p.box(0x20242c, 7, 19, 11, 2)
    p.poly(0xfff0a0 if lit else 0x54607c, [(8, 5), (17, 5), (15, 14), (10, 14)])
    p.box(0xffffff if lit else 0x8c98b4, 12, 7, 2, 5)
    p.poly(0x20242c, [(6, 5), (12, 0), (13, 0), (19, 5)])
    p.box(0x20242c, 9, 13, 7, 2)
    return p


def way_out():                                  # an open window, and a warm room: home
    p = Pen(48, 48)
    p.box(0xe8e0d0, 4, 2, 40, 44)
    p.box(0xa89c8c, 40, 2, 4, 44)
    p.box(0xffc860, 8, 6, 32, 36)
    for i in range(6):
        p.box((0xffe8a0, 0xffdc88, 0xffd070, 0xffc058, 0xf8ac48, 0xf09840)[i], 8, 6 + i * 6, 32, 6)
    p.box(0xa85030, 26, 28, 12, 10)
    p.box(0xd07848, 26, 26, 12, 3)
    p.ball(0xf8f0e0, 18, 16, 5, 6)
    p.box(0x7c4424, 17, 21, 2, 16)
    p.box(0x604028, 12, 36, 13, 2)
    for s in (0, 1):
        x = 8 if not s else 33
        p.poly(0xc83848, [(x, 6), (x + 7, 6), (x + (3 if not s else 4), 26), (x + (0 if not s else 7), 40)] if not s else [(x, 6), (x + 7, 6), (x + 7, 40), (x + 4, 26)])
    p.box(0xf4ece0, 2, 42, 44, 4)
    p.box(0x8c8070, 2, 46, 44, 2)
    p.box(0xf4ece0, 2, 0, 44, 3)
    return p


def bucket(kind):                               # what moves: a crane's plank, a barge, a cog's tooth
    if kind == 1:
        p = Pen(80, 26)
        p.poly(0x5c3424, [(0, 4), (80, 4), (72, 26), (8, 26)])
        p.box(0x8c5434, 0, 3, 80, 4)
        p.box(0xd8a060, 0, 3, 80, 1)
        p.box(0xb83838, 3, 10, 74, 2)
        for x in range(10, 72, 12):
            p.box(0x3c2018, x, 14, 1, 10)
        return p
    p = Pen(48, 12)
    p.box(0xa87848, 0, 0, 48, 6)
    p.box(0xe0b078, 0, 0, 48, 1)
    p.box(0x5c3c20, 0, 5, 48, 2)
    for x in (12, 24, 36):
        p.box(0x5c3c20, x, 0, 1, 6)
    p.box(0x8088a0, 4, 0, 2, 9)
    p.box(0x8088a0, 42, 0, 2, 9)
    return p


# ---- the tiles: 16 x 16, a set for each part of the town ----
TILES = ["none", "wall", "wall_l", "wall_r", "wall2", "cap", "cap_l", "cap_r", "slate", "slate2", "ridge", "ridge_l", "ridge_r", "gutter",
         "win_a", "win_b", "win_c", "win_d", "dark_a", "dark_b", "dark_c", "dark_d", "stack", "stack_top", "pot", "plank", "plank_l", "plank_r", "line", "line_l", "line_r",
         "sock", "shirt", "sheet", "sheet2", "awn", "awn_l", "awn_r", "pipe", "ivy", "water", "deep", "rail", "crumble", "crate", "barrel", "cog", "stone", "stone_top",
         "pole", "sign", "door_a", "door_b", "light", "deep2", "ladder", "bush"]
SOLID, LEDGE, SPRING, CLIMB, WET, SHARP, CRUMB = 1, 2, 3, 4, 5, 6, 7
KIND = {**{t: SOLID for t in ("wall wall_l wall_r wall2 cap cap_l cap_r slate slate2 ridge ridge_l ridge_r gutter win_a win_b win_c win_d dark_a dark_b dark_c dark_d "
                              "stack stack_top pot crate barrel stone stone_top door_a door_b").split()},
        **{t: LEDGE for t in "plank plank_l plank_r".split()}, **{t: SPRING for t in "line line_l line_r awn awn_l awn_r".split()},
        "pipe": CLIMB, "ivy": CLIMB, "ladder": CLIMB, "water": WET, "deep": WET, "deep2": WET, "rail": SHARP, "crumble": CRUMB}

ZONES = [                                       # brick (three), mortar, slate (three), stone (three), what is laid over all
    dict(brick=(0x8c4438, 0xa45444, 0x743430), mortar=0x542430, slate=(0x4c5478, 0x646e98, 0x343a58), stone=(0xb09c94, 0xd8c4b4, 0x746470), snow=False),
    dict(brick=(0x5c5444, 0x746a54, 0x443e38), mortar=0x2c2a30, slate=(0x34586c, 0x4c7c90, 0x203c50), stone=(0x8c9c98, 0xb8ccc0, 0x50646c), snow=False),
    dict(brick=(0x4c4c64, 0x606480, 0x383850), mortar=0x242438, slate=(0x3c4870, 0x566698, 0x283050), stone=(0x7c88a8, 0xa8b8d4, 0x4c5474), snow=False),
    dict(brick=(0x6c4458, 0x84546a, 0x543448), mortar=0x3c2438, slate=(0x445890, 0x6078b0, 0x303c68), stone=(0x90a0c8, 0xc4d4f0, 0x586490), snow=True),
    dict(brick=(0x6c5034, 0x886844, 0x503a28), mortar=0x34241c, slate=(0x5c4c38, 0x7c6848, 0x40342a), stone=(0xa88c5c, 0xd8bc80, 0x6c5438), snow=False),
]


def tiles(z):
    c, rs = ZONES[z], np.random.RandomState(4 + z)
    b0, b1, b2 = c["brick"]
    s0, s1, s2 = c["slate"]
    t0, t1, t2 = c["stone"]
    out = {}

    def bricks(seed=0):
        p = Pen(16, 16)
        p.box(c["mortar"], 0, 0, 16, 16)
        r = np.random.RandomState(seed + z * 50)
        for row in range(4):
            for i in range(-1, 3):
                x = i * 8 + (row % 2) * 4
                k = (b0, b0, b0, b1, b2)[r.randint(5)]
                if seed == 0:                   # the same at both ends, so that they join
                    k = (b0, b1, b0, b2, b0, b0, b1, b0)[(row * 3 + i % 2) % 8]
                p.box(k, x, row * 4, 7, 3)
        return p

    def new(name, p=None):
        out[name] = p or Pen(16, 16)
        return out[name]
    new("none")
    new("wall", bricks())
    new("wall2", bricks(3))
    p = new("wall_l", bricks())
    p.box(b1, 0, 0, 1, 16)
    p = new("wall_r", bricks())
    p.box(c["mortar"], 14, 0, 2, 16)

    def stone(name, l, r, y=0, h=7, under=None):
        p = new(name, under or bricks())
        p.box(t0, 0, y, 16, h)
        p.box(t1, 0, y, 16, 2)
        p.box(t2, 0, y + h - 2, 16, 2)
        p.box(c["mortar"], 0, y + h, 16, 1)
        if l:
            p.box(t1, 0, y, 1, h - 1)
        if r:
            p.box(t2, 15, y + 1, 1, h - 1)
        if not l and not r:
            p.box(t2, 8, y + 2, 1, h - 3)
    stone("cap", 0, 0), stone("cap_l", 1, 0), stone("cap_r", 0, 1)

    def slates(name, seed):
        p = new(name)
        p.box(s0, 0, 0, 16, 16)
        r = np.random.RandomState(seed + 9)
        for row in range(4):
            for i in range(-1, 5):
                x = i * 4 + (row % 2) * 2
                k = (s0, s0, s1, s0, s2)[(row * 5 + (i % 4) * 3 + seed + r.randint(2)) % 5] if 0 <= i < 4 else s0
                p.box(k, x, row * 4, 4, 4)
                p.box(s2, x, row * 4 + 3, 4, 1)
                p.box(s2, x + 3, row * 4 + 1, 1, 3)
                p.box(s1, x, row * 4, 2, 1)
        return p
    slates("slate", 0), slates("slate2", 2)
    for nme, l, r in (("ridge", 0, 0), ("ridge_l", 1, 0), ("ridge_r", 0, 1)):
        p = slates(nme, 1)
        p.box(s1, 0, 0, 16, 3)
        p.box(t1 if c["snow"] else cv(s1, 0xffffff, .3), 0, 0, 16, 1)
        p.box(s2, 0, 3, 16, 1)
        for x in (0, 8):
            p.box(s2, x + 7, 0, 1, 3)
        if l:
            p.box(s1, 0, 0, 2, 16)
        if r:
            p.box(s2, 14, 0, 2, 16)
    p = new("gutter", bricks())
    p.box(0x2c3040, 0, 0, 16, 4)
    p.box(0x5c6480, 0, 0, 16, 1)

    def window(names, lit, seed):
        q = Pen(32, 32)
        for i in range(4):
            q.a[i // 2 * 16:i // 2 * 16 + 16, i % 2 * 16:i % 2 * 16 + 16] = bricks().a
        q.box(t0, 5, 3, 22, 27)
        q.box(t1, 5, 3, 22, 1)
        q.box(t2, 5, 28, 22, 2)
        for j in range(22):
            k = cv(0xffe890, 0xf09038, j / 22) if lit else cv(0x2c3c64, 0x18203c, j / 22)
            q.box(k, 8, 6 + j, 16, 1)
        if lit:
            q.poly(0xc85850 if z % 2 == 0 else 0x4c9890, [(8, 6), (14, 6), (10, 20), (8, 24)])
            q.poly(0xc85850 if z % 2 == 0 else 0x4c9890, [(24, 6), (18, 6), (22, 20), (24, 24)])
        else:
            q.line(0x50689c, [(10, 14), (15, 8)], 1.2)
        q.box(t1, 15, 6, 2, 22)
        q.box(t1, 8, 16, 16, 2)
        q.box(t1, 3, 28, 26, 2)
        q.box(t2, 3, 30, 26, 1)
        for i, n in enumerate(names):
            new(n).a = q.a[i // 2 * 16:i // 2 * 16 + 16, i % 2 * 16:i % 2 * 16 + 16].copy()
    window(("win_a", "win_b", "win_c", "win_d"), True, 1)
    window(("dark_a", "dark_b", "dark_c", "dark_d"), False, 1)
    p = new("stack", bricks(5))
    p.box(b1, 0, 0, 1, 16)
    p.box(c["mortar"], 15, 0, 1, 16)
    stone("stack_top", 1, 1, 0, 6, bricks(5))
    p = new("pot")
    p.poly(0xc07048, [(3, 2), (13, 2), (12, 16), (4, 16)])
    p.poly(0x8c4830, [(9, 2), (13, 2), (12, 16), (9, 16)])
    p.box(0xe09868, 1, 0, 14, 3)
    p.box(0x8c4830, 1, 3, 14, 1)
    p.box(0xe8a880, 4, 5, 1, 9)
    for nme, l, r in (("plank", 0, 0), ("plank_l", 1, 0), ("plank_r", 0, 1)):
        p = new(nme)
        p.box(0xa87848, 0, 0, 16, 5)
        p.box(0xe0b078, 0, 0, 16, 1)
        p.box(0x5c3c20, 0, 4, 16, 2)
        p.box(0x5c3c20, 7, 0, 1, 5)
        if l or r:
            p.poly(0x5c3c20, [(10, 5), (15, 5), (15, 15)] if r else [(1, 5), (6, 5), (1, 15)])
    for nme in ("line", "line_l", "line_r"):
        p = new(nme)
        p.box(0xf0ead8, 0, 1, 16, 1)
        p.box(0x9c9484, 0, 2, 16, 1)
        p.box(0xd8a050, 4, 0, 2, 4)
        p.box(0xd8a050, 11, 0, 2, 4)
        if nme != "line":
            p.box(0x5c6480, 0 if nme == "line_l" else 13, 0, 3, 16)
            p.box(0x9098b8, 0 if nme == "line_l" else 13, 0, 1, 16)
    p = new("sock")
    for x, k in ((3, 0xe04858), (10, 0x48a0e0)):
        p.poly(k, [(x, 0), (x + 4, 0), (x + 4, 9), (x + 7, 12), (x + 5, 14), (x, 10)])
        p.box(0xffffff, x, 2, 4, 1)
        p.box(0xffffff, x, 5, 4, 1)
    p = new("shirt")
    p.poly(0xf4f0e4, [(1, 1), (5, 0), (11, 0), (15, 1), (15, 6), (12, 6), (12, 15), (4, 15), (4, 6), (1, 6)])
    p.poly(0xc4c4d8, [(9, 0), (11, 0), (15, 1), (15, 6), (12, 6), (12, 15), (10, 15)])
    for x in (5, 8, 11):
        p.box(0x181820, x, 1, 1, 14)            # black and white, naturally
    for nme, k, d in (("sheet", 0x88c8a0, 0x5c9c7c), ("sheet2", 0xf0b0c0, 0xc88098)):
        p = new(nme)
        p.box(k, 0, 0, 16, 14)
        for x in (3, 9, 14):
            p.box(d, x, 1, 1, 13)
        for i in range(16):
            if i % 5 < 3:
                p.box(k, i, 14, 1, 1)
    for nme, l, r in (("awn", 0, 0), ("awn_l", 1, 0), ("awn_r", 0, 1)):
        p = new(nme)
        for i in range(2):
            p.box((0xd83848, 0xf8f0e0)[i], i * 8, 0, 8, 10)
            p.box((0xa82038, 0xd0c4b4)[i], i * 8, 7, 8, 2)
            p.ball((0xd83848, 0xf8f0e0)[i], i * 8 + 4, 10, 4, 3.4)
        p.box(0xffffff, 0, 0, 16, 1)
        if l:
            p.a[:, :1] = 0
        if r:
            p.a[:, 15:] = 0
    p = new("pipe")
    p.box(0x4c5468, 5, 0, 6, 16)
    p.box(0x8c98b4, 6, 0, 2, 16)
    p.box(0x2c3040, 10, 0, 1, 16)
    p.box(0x6c7890, 3, 3, 10, 3)
    p.box(0x2c3040, 3, 6, 10, 1)
    p = new("ladder")
    for x in (2, 12):
        p.box(0xa87848, x, 0, 2, 16)
        p.box(0xe0b078, x, 0, 1, 16)
    for y in (2, 7, 12):
        p.box(0xc09058, 4, y, 8, 2)
        p.box(0x5c3c20, 4, y + 2, 8, 1)
    p = new("ivy", bricks())
    for i in range(16):
        x, y = rs.randint(1, 15), i
        p.ball((0x2c6c44, 0x3c8c50, 0x1c5038)[i % 3], x, y, 2.4, 1.8)
        p.put(0x70c468, (min(x, 15), max(y - 1, 0)))
    p.a[:, :, 3] = 255
    p = new("water")
    w0, w1, w2 = (0x284c84, 0x3c70ac, 0xa8d0f0)
    p.box(w0, 0, 4, 16, 12)
    for x in range(16):
        y = 3 + round(1.4 * math.sin(x / 16 * math.tau))
        p.box(w1, x, y, 1, 4)
        p.box(w2, x, y, 1, 1)
    p.box(w1, 3, 11, 6, 1)
    p.box(w1, 11, 14, 4, 1)
    for nme, s in (("deep", 0), ("deep2", 7)):
        p = new(nme)
        p.box(0x203c70, 0, 0, 16, 16)
        p.box(w0, (3 + s) % 12, 4, 5, 1)
        p.box(w0, (10 + s) % 12, 11, 4, 1)
    p = new("rail")
    for x in (1, 6, 11):
        p.box(0x2c3448, x + 1, 5, 2, 11)
        p.box(0x7c8cb0, x + 1, 5, 1, 11)
        p.poly(0x9cacd0, [(x, 6), (x + 2, 0), (x + 4, 6)])
    p.box(0x2c3448, 0, 10, 16, 2)
    p.box(0x7c8cb0, 0, 10, 16, 1)
    p = new("crumble")
    p.box(s0, 0, 0, 16, 9)
    p.box(s1, 0, 0, 16, 1)
    p.box(s2, 0, 7, 16, 2)
    p.line(0x101420, [(3, 0), (5, 4), (3, 9)], 1.1)
    p.line(0x101420, [(11, 0), (10, 3), (13, 9)], 1.1)
    p = new("crate")
    p.box(0x8c5c30, 0, 0, 16, 16)
    p.box(0xc08c50, 1, 1, 14, 14)
    p.line(0x8c5c30, [(2, 13), (13, 2)], 2)
    for x, y, w, h in ((0, 0, 16, 1), (0, 15, 16, 1), (0, 0, 1, 16), (15, 0, 1, 16)):
        p.box(0x4c2c18, x, y, w, h)
    p.box(0xe8bc78, 1, 1, 14, 1)
    p = new("barrel")
    p.poly(0x9c6030, [(3, 0), (13, 0), (15, 8), (13, 16), (3, 16), (1, 8)])
    p.poly(0x6c3c1c, [(10, 0), (13, 0), (15, 8), (13, 16), (10, 16)])
    p.box(0xc88c50, 4, 0, 2, 16)
    p.box(0x4c5468, 2, 3, 12, 2)
    p.box(0x4c5468, 2, 11, 12, 2)
    p.box(0xe0a868, 3, 0, 10, 1)
    p = new("cog", bricks())
    p.ball(0xd8a848, 8, 8, 6.6)
    p.ball(0x8c6420, 8, 8, 4.4)
    p.ball(0xf0cc70, 8, 8, 2)
    p = new("stone", None)
    p.box(t0, 0, 0, 16, 16)
    p.box(t2, 0, 7, 16, 1), p.box(t2, 0, 15, 16, 1), p.box(t2, 7, 0, 1, 7), p.box(t2, 15, 8, 1, 7)
    p.box(t1, 0, 0, 7, 1), p.box(t1, 8, 0, 8, 1), p.box(t1, 0, 8, 15, 1)
    p.a = (p.a * np.array([.72, .72, .76, 1])).astype(np.uint8)
    p2 = new("stone_top")
    p2.a = p.a.copy()
    p2.box(t0, 0, 0, 16, 6)
    p2.box(t1, 0, 0, 16, 2)
    p2.box(t2, 0, 5, 16, 1)
    p = new("pole")
    p.box(0x5c6480, 6, 0, 3, 16)
    p.box(0x9098b8, 6, 0, 1, 16)
    p = new("sign")
    p.box(0x2c5c44, 0, 2, 16, 12)
    p.box(0xe8c860, 0, 2, 16, 1), p.box(0xe8c860, 0, 13, 16, 1)
    p.box(0xe8c860, 3, 6, 3, 4), p.box(0xe8c860, 8, 6, 5, 1), p.box(0xe8c860, 8, 9, 5, 1)
    q = Pen(16, 32)
    q.a[:16], q.a[16:] = bricks().a, bricks().a
    q.box(t0, 1, 4, 14, 28)
    q.box(0x2c6058, 3, 6, 10, 26)
    q.box(0x4c8c7c, 4, 14, 8, 1), q.box(0x1c443c, 4, 22, 8, 1), q.box(0xffd878, 4, 8, 8, 4), q.box(0xf0c850, 11, 20, 1, 2)
    new("door_a").a, new("door_b").a = q.a[:16].copy(), q.a[16:].copy()
    p = new("light")
    p.line(0xf0ead8, [(0, 1), (8, 4), (16, 1)], 1)
    for x, y, k in ((3, 4, 0xffc84c), (8, 6, 0xff6a6a), (13, 4, 0x6ac8ff)):
        p.ball(k, x, y + .5, 2, 2.4)
        p.put(0xffffff, (x - 1, y))
    p = new("bush")
    for x, y, r in ((4, 11, 4.4), (11, 11, 4.6), (8, 7, 4.6)):
        p.ball(0x2c6c44, x, y, r)
        p.ball(0x3c8c50, x - 1, y - 1.4, r * .6)
    if c["snow"]:                               # it has settled on everything
        for n_ in ("cap cap_l cap_r ridge ridge_l ridge_r stack_top pot plank plank_l plank_r crate barrel stone_top awn awn_l awn_r bush".split()):
            p = out[n_]
            top = np.argmax(p.a[:, :, 3] > 0, 0)
            has = (p.a[:, :, 3] > 0).any(0)
            for x in range(16):
                if has[x]:
                    d = 3 + (x * 5 % 7 < 3) + (x % 8 == 3)
                    p.box(0xf8fbff, x, top[x], 1, d)
                    p.box(0xb4c8ec, x, top[x] + d, 1, 1)
    return [out[n].a for n in TILES]


def cv(a, b, t):
    a, b = rgb(a), rgb(b)
    v = [int(a[i] + (b[i] - a[i]) * t) for i in range(3)]
    return v[0] << 16 | v[1] << 8 | v[2]


# ---- the skies: one that stands still, one far off, one nearer ----
SW, SH = 384, 240
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .47
SKIES = [
    dict(sky=(0x1c1648, 0x342460, 0x5c3474, 0x944c80, 0xcc6c7c, 0xf09c78, 0xffcc88), far=0x5c3a70, far2=0x74487a, near=0x2c2050, lit=0xffc860, moon=(300, 46, 0xfff0d0)),
    dict(sky=(0x081c34, 0x0c2c48, 0x144460, 0x205c74, 0x347c84, 0x589c8c), far=0x1c4c60, far2=0x285c6c, near=0x0c2438, lit=0xffd870, moon=(80, 50, 0xe8ffe8)),
    dict(sky=(0x060c28, 0x0c1840, 0x142858, 0x204074, 0x345c90, 0x5480a8), far=0x1c3460, far2=0x284474, near=0x0c1838, lit=0xffe090, moon=(190, 56, 0xf0f8ff)),
    dict(sky=(0x18204c, 0x243468, 0x3c5088, 0x5c74a8, 0x88a0c8, 0xb8c8e4), far=0x4c6498, far2=0x6078ac, near=0x283868, lit=0xffd880, moon=(270, 40, 0xffffff)),
    dict(sky=(0x1c100c, 0x2c1a12, 0x40281a, 0x543622, 0x68442a, 0x785234), far=0x3c2618, far2=0x4c321e, near=0x281810, lit=0xffc050, moon=None),
]


def skyline(z, w, h, col, col2, lit, seed, near):
    rs = np.random.RandomState(seed)
    p = Pen(w, h)
    x = 0
    spots = []
    while x < w:
        bw = min(int(rs.randint(26, 52) * (1.3 if near else 1)), w - x)
        if w - x - bw < 18:
            bw = w - x
        bh = int(h * (.30 + .34 * rs.rand()) if not near else h * (.34 + .3 * rs.rand()))
        k = (col, col2)[rs.randint(2)] if not near else col
        top = h - bh
        p.box(k, x, top, bw, bh)
        style = rs.randint(4)
        if style == 0:
            p.poly(k, [(x, top + 1), (x + bw / 2, top - bw * .32), (x + bw, top + 1)])
        elif style == 1:
            p.box(k, x + 3, top - 5, bw - 6, 6)
        cx = x + rs.randint(3, max(4, bw - 9))
        p.box(k, cx, top - 12 - rs.randint(8), 6, 22)
        for i in range(2):
            p.box(k, cx + i * 3, top - 15 - rs.randint(6), 2, 8)
        for wy in range(top + 8, h - 6, 12):
            for wx in range(x + 5, x + bw - 6, 10):
                if rs.rand() < (.22 if near else .16):
                    spots.append((wx, wy))
        x += bw
    for wx, wy in spots:
        k = cv(lit, col, 0 if near else .35)
        p.box(k, wx, wy, 4 if near else 3, 6 if near else 4)
        if near:
            p.box(col, wx, wy + 3, 4, 1)
    return p


def far_things(z, p, h, col):                   # what tells you that it is London
    if z in (0, 3):                             # a great dome
        x = 380
        for r, y, hh in ((34, h - 74, 90), (24, h - 88, 20)):
            p.box(col, x - r, y, 2 * r, hh)
        p.ball(col, x, h - 88, 23, 24)
        p.box(col, x - 5, h - 124, 10, 16)
        p.box(col, x - 1, h - 136, 2, 14)
        p.box(col, x - 4, h - 131, 8, 2)
        for i in range(-3, 4):
            p.box(cv(col, 0, .25), x + i * 6, h - 84, 2, 14)
        for s in (-1, 1):
            p.box(col, x + s * 52 - 7, h - 92, 14, 90)
            p.poly(col, [(x + s * 52 - 7, h - 92), (x + s * 52, h - 112), (x + s * 52 + 7, h - 92)])
    if z in (1, 2, 0):                          # a clock on a tower
        x = 120
        p.box(col, x - 11, h - 118, 22, 120)
        p.box(col, x - 13, h - 122, 26, 26)
        p.poly(col, [(x - 13, h - 122), (x, h - 154), (x + 13, h - 122)])
        p.ball(0xffe8a8, x, h - 109, 8.4)
        p.box(0x40304c, x, h - 115, 1, 7), p.box(0x40304c, x, h - 109, 5, 1)
        for i in range(-2, 3):
            p.box(cv(col, 0, .2), x + i * 4, h - 92, 1, 90)
    if z == 2:                                  # a bridge that opens
        for x in (300, 392):
            p.box(col, x - 12, h - 106, 24, 110)
            for s in (-1, 1):
                p.poly(col, [(x + s * 10 - 4, h - 104), (x + s * 10, h - 122), (x + s * 10 + 4, h - 104)])
            p.poly(col, [(x - 9, h - 104), (x, h - 130), (x + 9, h - 104)])
            p.box(cv(0xffe090, col, .2), x - 2, h - 92, 4, 8)
        p.box(col, 300, h - 84, 92, 6), p.box(col, 300, h - 74, 92, 2)
        for x in range(312, 392, 10):
            p.box(col, x, h - 84, 1, 10)
        p.box(col, 180, h - 40, 340, 7)
        p.line(col, [(300, h - 88), (250, h - 52), (190, h - 40)], 2.4)
        p.line(col, [(392, h - 88), (442, h - 52), (510, h - 40)], 2.4)


def clockwork(w, h, k, k2, seed, near):         # inside the tower
    rs = np.random.RandomState(seed)
    p = Pen(w, h)
    for i in range(9 if near else 14):
        x, y, r = rs.randint(w), rs.randint(h), rs.randint(18, 46) if near else rs.randint(12, 34)
        c = (k, k2)[i % 2]
        for ox in (-w, 0, w):
            n = max(8, r // 3)
            for t in range(n):
                a = t / n * math.tau
                p.poly(c, [(x + ox + math.cos(a + d) * q, y + math.sin(a + d) * q) for d, q in ((-.12, r), (.12, r), (.08, r + 5), (-.08, r + 5))])
            p.ball(c, x + ox, y, r)
        q = Pen(w, h)
        for ox in (-w, 0, w):
            q.ball(0xffffff, x + ox, y, r * .72)
            for t in range(5):
                a = t / 5 * math.tau
                q2 = Pen(w, h)
                q2.line(0xffffff, [(x + ox, y), (x + ox + math.cos(a) * r * .8, y + math.sin(a) * r * .8)], max(3, r * .16))
                q.a[q2.a[:, :, 3] > 0] = 0
        p.a[q.a[:, :, 3] > 0] = 0
        for ox in (-w, 0, w):
            p.ball(c, x + ox, y, r * .24)
    return p


def sky(z):
    s = SKIES[z]
    n = len(s["sky"])
    a = np.zeros((SH, SW, 4), np.uint8)
    cols = [rgb(c) for c in s["sky"]]
    yy, xx = np.mgrid[0:SH, 0:SW]
    v = np.clip((yy / (SH * .92)) ** 1.15 * (n - 1) + BAYER[yy % 4, xx % 4] * .9, 0, n - 1).round().astype(int)
    a[:, :, :3] = np.array(cols, np.uint8)[v]
    a[:, :, 3] = 255
    p = Pen(SW, SH)
    p.a = a
    rs = np.random.RandomState(z)
    if z < 4:
        for i in range(70):
            x, y = rs.randint(SW), int(rs.rand() ** 1.6 * 130)
            p.put((0xffffff, 0xc8c8f0, 0xf0e0c0)[i % 3], (x, y))
            if i % 11 == 0:
                p.put(0x9c9cd0, (x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))
        mx, my, mc = s["moon"]
        d = np.sqrt((xx - mx) ** 2 + (yy - my) ** 2)
        for r, t in ((44, .10), (32, .16)):
            m = d + BAYER[yy % 4, xx % 4] * 8 < r
            p.a[m, :3] = (p.a[m, :3] * (1 - t) + np.array(rgb(mc)) * t).astype(np.uint8)
        p.ball(mc, mx, my, 19)
        for x, y, r in ((-6, -4, 4), (5, 3, 5), (-2, 9, 3), (8, -8, 2.4)):
            p.ball(cv(mc, s["sky"][2], .18), mx + x, my + y, r)
        for i in range(5):                      # thin cloud
            x, y, w = rs.randint(SW), rs.randint(60, 150), rs.randint(40, 90)
            c = cv(s["sky"][min(n - 1, 2 + i % 3)], 0xffffff, .12)
            for k in range(3):
                p.ball(c, x + k * w / 4, y + k % 2 * 2, w / 3, 2.4)
    else:                                       # the back of a clock's great face
        d = np.sqrt((xx - 192) ** 2 + (yy - 118) ** 2)
        p.a[d < 112, :3] = rgb(0xf0c878)
        m = (d < 112) & (d + BAYER[yy % 4, xx % 4] * 40 > 78)
        p.a[m, :3] = rgb(0xe0ac58)
        p.a[(d < 112) & (d > 107), :3] = rgb(0x6c4420)
        for i in range(12):
            t = i / 12 * math.tau
            p.line(0x8c5c2c, [(192 + math.cos(t) * 88, 118 + math.sin(t) * 88), (192 + math.cos(t) * 102, 118 + math.sin(t) * 102)], 5 if i % 3 == 0 else 3)
        p.line(0x5c3818, [(192, 118), (192, 40)], 5, 3)
        p.line(0x5c3818, [(192, 118), (236, 150)], 7, 4)
        p.ball(0x5c3818, 192, 118, 7)
        for t in range(6):
            a_ = t / 6 * math.pi
            p.line(0xb07c3c, [(192 - math.cos(a_) * 107, 118 - math.sin(a_) * 107), (192 + math.cos(a_) * 107, 118 + math.sin(a_) * 107)], 1.2)
    if z == 4:
        far, near = clockwork(512, 200, s["far2"], s["far"], 3, False), clockwork(640, 200, s["near"], cv(s["near"], 0, .2), 8, True)
    else:
        far = skyline(z, 512, 170, s["far"], s["far2"], s["lit"], 11 + z, False)
        far_things(z, far, 170, s["far"])
        near = skyline(z, 640, 150, s["near"], s["near"], s["lit"], 31 + z, True)
        if s and ZONES[z]["snow"]:
            for q, c in ((far, 0xa8bce0), (near, 0xd0dcf4)):
                m = q.a[:, :, 3] > 0
                for k in range(2):
                    up = m & ~np.vstack([np.zeros((k + 1, q.w), bool), m[:-k - 1]])
                    q.a[up] = rgb(c) + (255,)
    return p, far, near


def gear():                                     # six pictures, a twelfth of a turn between a tooth and the next
    out = []
    for n in range(6):
        p, a0 = Pen(96, 96), n / 6 * math.tau / 12
        for t in range(12):
            a = a0 + t / 12 * math.tau
            p.poly(0x9c7430, [(48 + math.cos(a + d) * r, 48 + math.sin(a + d) * r) for d, r in ((-.13, 38), (.13, 38), (.09, 46), (-.09, 46))])
        p.ball(0x9c7430, 48, 48, 40)
        p.ball(0xc89848, 48, 48, 37)
        p.ball(0x9c7430, 48, 48, 30)
        q = Pen(96, 96)
        q.ball(0xffffff, 48, 48, 28)
        for t in range(6):
            a = a0 + t / 6 * math.tau
            r = Pen(96, 96)
            r.line(0xffffff, [(48, 48), (48 + math.cos(a) * 30, 48 + math.sin(a) * 30)], 6)
            q.a[r.a[:, :, 3] > 0] = 0
        p.a[q.a[:, :, 3] > 0] = 0
        p.ball(0xc89848, 48, 48, 11)
        p.ball(0x5c3c18, 48, 48, 5)
        p.ball(0xf0cc80, 46, 46, 1.6)
        p.outline(0x24140c)
        out.append(p)
    return out


def logo():
    """The name of the game, in strokes: a night's sky inside, a gold edge."""
    glyphs = {                                  # on a square of 10 wide, 14 high
        "E": [[(9, 1), (1, 1), (1, 13), (9, 13)], [(1, 7), (7, 7)]], "D": [[(1, 1), (5, 1), (9, 4.5), (9, 9.5), (5, 13), (1, 13), (1, 1)]],
        "W": [[(0, 1), (3, 13), (6, 4), (9, 13), (12, 1)]], "I": [[(1, 1), (1, 13)]], "N": [[(1, 13), (1, 1), (9, 13), (9, 1)]], "'": [[(1, 1), (0.4, 4)]],
        "S": [[(9, 2.6), (6, 1), (3, 1), (1, 3.6), (3, 6.4), (7, 7.6), (9, 10.4), (7, 13), (3.6, 13), (1, 11.4)]], "G": [[(9, 3), (6, 1), (3.6, 1), (1, 4), (1, 10), (3.6, 13), (6.4, 13), (9, 11), (9, 7.6), (6, 7.6)]],
        "H": [[(1, 1), (1, 13)], [(9, 1), (9, 13)], [(1, 7), (9, 7)]], "T": [[(0, 1), (10, 1)], [(5, 1), (5, 13)]], "O": [[(5, 1), (1.4, 3.6), (1, 7), (1.4, 10.4), (5, 13), (8.6, 10.4), (9, 7), (8.6, 3.6), (5, 1)]],
        "U": [[(1, 1), (1, 9.6), (3, 13), (7, 13), (9, 9.6), (9, 1)]]}
    wide = {"W": 12, "I": 2, "'": 1.5}

    def word(text, k, y0, w):
        total = sum(wide.get(c, 10) + 4.4 for c in text) - 4.4
        x, out = (w / k - total) / 2, []
        for i, c in enumerate(text):
            for st in glyphs[c]:
                out.append(([((x + a) * k, y0 + b * k + (i % 2) * 1.5) for a, b in st], k))
            x += wide.get(c, 10) + 4.4
        return out
    w, h = 300, 96
    lines = word("EDWIN'S", 2.3, 8, w) + word("NIGHT OUT".replace(" ", ""), 2.3, 52, w)
    # a space between the two last words
    cut = sum(len(glyphs[c]) for c in "EDWIN'S") + sum(len(glyphs[c]) for c in "NIGHT")
    lines = [([(x + (-9 if i >= cut - sum(len(glyphs[c]) for c in "NIGHT") and i < cut else 9 if i >= cut else 0), y) for x, y in pts], k) for i, (pts, k) in enumerate(lines)]
    p = Pen(w, h)

    def strokes(q, c, t, dx=0, dy=0, **k):
        for pts, _ in lines:
            def paint(d, pts=pts):
                z = [((x + dx) * Z, (y + dy) * Z) for x, y in pts]
                d.line(z, fill=255, width=int(t * Z), joint="curve")
                for x, y in z:
                    d.ellipse([x - t * Z / 2, y - t * Z / 2, x + t * Z / 2, y + t * Z / 2], fill=255)
            q.shape(c, paint, **k)
    strokes(p, 0x120c2c, 12, 1, 3)
    strokes(p, 0x120c2c, 11)
    strokes(p, 0xa85c20, 8.4, 0, 1)
    strokes(p, 0xffd060, 8.4)
    inner = Pen(w, h)
    strokes(inner, 0xffffff, 5)
    rs = np.random.RandomState(2)
    m = inner.a[:, :, 3] > 0
    for y in range(h):
        c = cv(0xfff8e0, 0xffa848, ((y - 6) % 44) / 36)
        p.a[y, m[y]] = rgb(c) + (255,)
    for i in range(90):
        x, y = rs.randint(w), rs.randint(h)
        if m[y, x]:
            p.put(0xffffff, (x, y))
    return p


def font():
    import re
    out = []
    text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "third_party", "fonts", "ninefold-pixel-12.bdf"), encoding="latin-1").read()
    for g in text.split("STARTCHAR")[1:]:
        c = int(re.search(r"ENCODING (-?\d+)", g)[1])
        if 32 <= c < 127:
            w, h, x, y = map(int, re.search(r"BBX (-?\d+) (-?\d+) (-?\d+) (-?\d+)", g).groups())
            p = Pen(max(int(re.search(r"DWIDTH (\d+)", g)[1]), 1), 14)
            for k, line in enumerate(g.split("BITMAP\n")[1].split("\n")[:h]):
                p.put(0xffffff, *[(q + x, 10 - (y + h) + k) for q in range(w) if int(line[q], 16) > 7])
            out.append((c, p.a))
    assert [c for c, _ in out] == list(range(32, 127))
    return [a for _, a in out]


# ---- the file ----
def every():
    """[(name, [RGBA arrays])]: the pictures, in the order the game has them."""
    out = [("EDWIN", [p.a for p in edwins()]), ("FISH", [fish(n).a for n in range(4)]), ("BELL", [bell(n).a for n in range(4)]), ("MILK", [milk().a]), ("CATNIP", [catnip().a]),
           ("PIGEON", [pigeon(n).a for n in range(4)]), ("HEDGEHOG", [hedgehog(n).a for n in range(2)]), ("DOG", [dog(n).a for n in range(4)]), ("OWL", [owl(n).a for n in range(3)]),
           ("MAGPIE", [magpie(n).a for n in range(6)]), ("PUFF", [puff(n).a for n in range(4)]), ("SPARK", [spark(n).a for n in range(4)]), ("LAMP", [lamp(0).a, lamp(1).a]),
           ("HOME", [way_out().a]), ("PLANK", [bucket(0).a, bucket(1).a]), ("GEAR", [p.a for p in gear()]), ("LOGO", [logo().a]), ("FONT", font())]
    for z in range(5):
        out.append(("TILES%d" % z, tiles(z)))
    for z in range(5):
        out.append(("SKY%d" % z, [p.a for p in sky(z)]))
    return out


def pack(a):
    """w, h, how many colours; the colours, 0RGB; then a byte a pixel, 0 being none."""
    h, w = a.shape[:2]
    v = (a[:, :, 0].astype(np.uint32) << 16 | a[:, :, 1].astype(np.uint32) << 8 | a[:, :, 2])
    see = a[:, :, 3] > 0
    cols, at = np.unique(v[see], return_inverse=True)
    assert len(cols) < 255, len(cols)
    px = np.zeros((h, w), np.uint8)
    px[see] = at + 1
    data = struct.pack(">HHHH", w, h, len(cols) + 1, 0) + struct.pack(">I", 0) + b"".join(struct.pack(">I", int(c)) for c in cols) + px.tobytes()
    return data + b"\0" * (-len(data) % 4)


def blob():
    pics, first, names = [], 0, []
    for name, ps in every():
        names.append((name, first))
        first += len(ps)
        pics += [pack(p) for p in ps]
    head, at = struct.pack(">I", len(pics)), 4 + 4 * len(pics)
    for p in pics:
        head += struct.pack(">I", at)
        at += len(p)
    return head + b"".join(pics), names


def header(names, total):
    ks = "/* Made by apps/nightout/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % n for n in names) + ", P_COUNT = %d };\n" % total
    ks += "enum { " + ", ".join("T_%s" % t.upper() for t in TILES) + ", TILES };\n"
    ks += "enum { K_AIR, K_SOLID, K_LEDGE, K_SPRING, K_CLIMB, K_WET, K_SHARP, K_CRUMB };\n"
    ks += "static const unsigned char tile_kind[TILES] = { " + ", ".join(str(KIND.get(t, 0)) for t in TILES) + " };\n"
    return ks


if __name__ == "__main__":
    if sys.argv[1] == "--sheet":
        d = sys.argv[2]
        os.makedirs(d, exist_ok=True)
        for name, ps in every():
            cols = 12 if len(ps) > 3 else 1
            w, h = max(p.shape[1] for p in ps) + 2, max(p.shape[0] for p in ps) + 2
            im = Image.new("RGB", (cols * w, -(-len(ps) // cols) * h), (96, 84, 140))
            for i, p in enumerate(ps):
                q = Image.fromarray(p, "RGBA")
                im.paste(q, (i % cols * w, i // cols * h), q)
            k = 3 if w < 100 else 1
            im.resize((im.width * k, im.height * k), Image.NEAREST).save("%s/%s.png" % (d, name))
    else:
        data, names = blob()
        open(sys.argv[1], "wb").write(data)
        if len(sys.argv) > 2:
            open(sys.argv[2], "w").write(header(names, struct.unpack(">I", data[:4])[0]))
        print("nightout art: %d KB" % (len(data) // 1024))
