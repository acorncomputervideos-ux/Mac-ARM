"""The cars of Skirting Board Grand Prix, and all that gets in their way
(original). The tracks are tracks.py's.

    art.py OUT.bin OUT.h DIR        DIR: where tracks.py has been
    art.py --sheet DIR OUT          pictures, to look at
"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "common"), HERE]
from pen import Pen, bundle, cv, font  # noqa: E402
import tracks  # noqa: E402

INK = 0x181420


class Turned:
    """A pen for something seen from above, facing east, 24 dots to a side; it
    is drawn already turned and as large as it will be, so the dots stay sharp."""

    def __init__(self, size, turn, k):
        self.p, self.m, self.k = Pen(size, size), size / 2, k
        self.s, self.c, self.turn = math.sin(turn), math.cos(turn), math.degrees(turn)

    def at(self, x, y):
        x, y = x * self.k, y * self.k
        return self.m + x * self.c - y * self.s, self.m + x * self.s + y * self.c

    def poly(self, c, *pts):
        self.p.poly(c, [self.at(x, y) for x, y in pts])

    def box(self, c, x0, y0, x1, y1):
        self.poly(c, (x0, y0), (x1, y0), (x1, y1), (x0, y1))

    def ball(self, c, x, y, a, b=None):
        self.p.ball(c, *self.at(x, y), a * self.k, (b or a) * self.k, turn=self.turn)

    def line(self, c, pts, w):
        self.p.line(c, [self.at(x, y) for x, y in pts], w * self.k)

    def wheels(self, *at):
        for x, y in at:
            self.box(0x201c28, x - 2, y - 1.3, x + 2, y + 1.3)

    def round(self, c, x0, y0, x1, y1, r=1.5):
        self.poly(c, (x0 + r, y0), (x1 - r, y0), (x1, y0 + r), (x1, y1 - r), (x1 - r, y1), (x0 + r, y1), (x0, y1 - r), (x0, y0 + r))

    def done(self):
        self.p.outline(INK)
        return self.p


def racer(t):                                               # Penny Farthing's
    R, D, L = 0xe83038, 0x9c1828, 0xff8078
    t.wheels((-6, -5), (-6, 5), (6, -4.6), (6, 4.6))
    t.box(D, 7, -5, 9.4, 5), t.box(D, -10, -5, -8, 5)
    t.poly(R, (-8, -3), (0, -3.6), (9, -1.4), (9, 1.4), (0, 3.6), (-8, 3)), t.poly(L, (-6, -2.6), (0, -3), (8, -1.2), (8, -.4), (-6, -1))
    t.ball(0x201c28, -1, 0, 2.6, 2), t.ball(0xf8f8f8, -1.4, 0, 1.7), t.ball(0xf8d040, 4.4, 0, 1.3)


def icecream(t):                                            # Al Fresco's
    t.wheels((-6, -5), (-6, 5), (6, -5), (6, 5))
    t.round(0xf0a8c8, -9.6, -5, 9, 5), t.box(0xfff4e4, -9, -4.4, 4, 4.4), t.box(0xf0a8c8, -9, -.7, 4, .7), t.box(0x5c8cc8, 5, -4, 7.4, 4), t.box(0xa8d4f4, 5, -4, 7.4, -1)
    t.poly(0xd89038, (-7.4, -1.8), (-7.4, 1.8), (-1.6, 0)), t.ball(0xf87898, -6.6, 0, 2.6, 2.6), t.ball(0xfff0f4, -6, -.7, 1.4)


def bus(t):                                                 # Miles Behind's
    t.wheels((-7, -4.8), (-7, 4.8), (6.4, -4.8), (6.4, 4.8))
    t.round(0xc02028, -11, -4.8, 10.6, 4.8), t.round(0xe84048, -10, -4, 8, 4), t.box(0xf8f0e0, -9, -3, -2, 3), t.box(0xf8f0e0, 0, -3, 6, 3), t.box(0x90c0e8, 8.6, -4, 10, 4), t.box(0xf8d048, 7, -2.6, 8, 2.6)


def rod(t):                                                 # Rhoda Carr's
    Y, D = 0xf8c020, 0xa86c10
    t.wheels((-6.6, -5.2), (-6.6, 5.2), (6, -4.4), (6, 4.4)), t.box(0x201c28, -9, -6, -4, -4), t.box(0x201c28, -9, 4, -4, 6)
    t.round(D, -10, -4, 9.6, 4), t.round(Y, -9.4, -3.4, 9, 3.4), t.poly(0xf05020, (9, -3), (2, -3), (5, -1.6), (0, -1), (4, 0), (0, 1), (5, 1.6), (2, 3), (9, 3)), t.box(0x5c8cc8, -2, -3, 0, 3)
    t.box(0x303040, -6.4, -2.6, -2, 2.6), t.box(0xc8d0e0, 4.6, -1.4, 7.4, 1.4)


def dino(t):                                                # Terry Dactyl's
    G, D, L = 0x48a848, 0x1c5c2c, 0x98e070
    t.wheels((-6, -5), (-6, 5), (5.4, -5), (5.4, 5))
    t.round(D, -9, -4.6, 9, 4.6), t.round(G, -8.4, -4, 8.4, 4), t.poly(G, (-8, -2), (-12, 0), (-8, 2)), t.box(0x5c8cc8, 3.4, -3.4, 5, 3.4), t.box(0x303040, -4, -3, 2, 3)
    for x in (-10, -7, -4, -1, 2):
        t.poly(0xf8a028, (x - 1.2, 0), (x + .8, -1.7), (x + 1.8, 0), (x + .8, 1.7))
    t.ball(0xffffff, 7, -2.6, 1.3), t.ball(0xffffff, 7, 2.6, 1.3), t.ball(INK, 7.5, -2.6, .6), t.ball(INK, 7.5, 2.6, .6), t.box(L, -8, -3.8, 3, -3.2)


def tractor(t):                                             # Barb Dwyer's
    B, D = 0x3878d0, 0x1c3c78
    t.box(0x201c28, -9.4, -6.6, -1.4, -3.2), t.box(0x201c28, -9.4, 3.2, -1.4, 6.6), t.wheels((6.4, -4), (6.4, 4))
    for x in (-8, -6, -4, -2.4):
        t.box(0x50485c, x, -6.6, x + .8, -3.4), t.box(0x50485c, x, 3.4, x + .8, 6.6)
    t.round(D, -7.6, -3.2, 9.4, 3.2), t.round(B, -1, -2.6, 9, 2.6), t.box(0x80b4f4, 0, -2.4, 8.4, -1.4), t.ball(0xe8a878, -4, 0, 2.6), t.ball(0xd8b048, -4, 0, 2.1), t.ball(0xf0d078, -4.4, -.4, 1.2), t.ball(0x303040, 5, 1, 1.1)


def van(t):                                                 # Cliff Hanger's
    t.wheels((-6, -5), (-6, 5), (6, -5), (6, 5))
    t.round(0xa8b0c4, -9.6, -4.8, 9.4, 4.8), t.round(0xf4f6fc, -9, -4.2, 8.6, 4.2), t.box(0x5c8cc8, 4.6, -3.8, 7, 3.8), t.box(0x38a0a8, -9, -4.2, -7, 4.2)
    for y in (-2, 1.4):
        t.box(0xc87830, -10.6, y, 6, y + .9)
    for x in range(-9, 6, 3):
        t.box(0xe8a860, x, -2, x + .9, 2.2)


def skate(t):                                               # Edwin's: one roller skate, and Edwin
    t.wheels((-6, -4.4), (-6, 4.4), (6, -4.4), (6, 4.4)), t.round(0x6838a0, -9, -4, 9.6, 4), t.round(0x9858d8, -8.4, -3.4, 9, 3.4), t.ball(0xf0c840, 7.4, 0, 1.4)
    t.line(0x14121c, [(-6, 0), (-10, 1), (-11, -2.4)], 1.7), t.ball(0x14121c, -2.4, 0, 5, 3.7), t.ball(0x363048, -3, -1, 3, 1.4), t.ball(0x14121c, 3.4, 0, 3.4, 3.5)
    for s in (-1, 1):
        t.poly(0x14121c, (2.4, 1.6 * s), (1, 4.4 * s), (4.4, 3 * s)), t.ball(0xd8e048, 5.4, 1.4 * s, .8, .7)
    t.ball(0xffffff, .4, 0, 1.2, 1.5)


CARS = (racer, icecream, bus, rod, dino, tractor, van, skate)


def turned(fn, n, size, k):
    out = []
    for i in range(n):
        t = Turned(size, i * math.tau / n, k)
        fn(t)
        out.append(t.done().a)
    return out


def snail(t):
    t.ball(0xb89060, 0, 0, 12, 4), t.ball(0xe0c090, 0, -.4, 11, 2.6), t.line(0xe0c090, [(9, -1), (13, -4)], 1.4), t.line(0xe0c090, [(9, 1), (13, 4)], 1.4), t.ball(INK, 13, -4, 1.2), t.ball(INK, 13, 4, 1.2)
    t.ball(0x7a3c1c, -2, 0, 7.6), t.ball(0xc87838, -2, 0, 6.8), t.ball(0x7a3c1c, -2, 0, 4.6), t.ball(0xe8a860, -2, 0, 3.8), t.ball(0x7a3c1c, -2, 0, 1.6), t.ball(0xf8d8a0, -4, -3, 1.5)


def mouse(t):                                               # clockwork
    t.line(0xf0a0b0, [(-8, 0), (-13, 2), (-16, -2)], 1.4), t.ball(0x58586c, 0, 0, 10, 6), t.ball(0x9898b0, 0, -.4, 9, 5), t.ball(0xc8c8dc, 1, -2, 5, 1.6)
    for s in (-1, 1):
        t.ball(0x58586c, 4, 4.6 * s, 3), t.ball(0xf0a0b0, 4, 4.6 * s, 1.9), t.ball(INK, 7.4, 1.8 * s, .9)
    t.ball(0xe85868, 10, 0, 1.4), t.box(0xd8a828, -4, -.7, -1, .7), t.box(0xf8d860, -4.6, -3, -3, 3)


def train():                                                # it only goes one way
    p = Pen(64, 32)
    p.box(0x201c28, 6, 1, 14, 4), p.box(0x201c28, 6, 27, 14, 4), p.box(0x201c28, 34, 1, 14, 4), p.box(0x201c28, 34, 27, 14, 4)
    p.box(0x1c5c38, 1, 4, 22, 24), p.box(0x48a868, 2, 5, 20, 21), p.box(0xf0c840, 4, 8, 16, 2), p.box(0xf0c840, 4, 21, 16, 2), p.box(0x1c5c38, 6, 12, 12, 7)
    p.poly(0x8c1c24, [(23, 7), (56, 7), (61, 11), (61, 21), (56, 25), (23, 25)]), p.poly(0xe04048, [(23, 8), (55, 8), (60, 12), (60, 19), (55, 23), (23, 23)]), p.box(0xf88880, 24, 9, 30, 2)
    p.ball(0x3c0c14, 48, 16, 5), p.ball(0xf0c840, 48, 16, 4), p.ball(0x201c28, 48, 16, 2.6), p.ball(0xf8e088, 34, 16, 3), p.outline(INK)
    return p


def paw(way):                                               # 0 from the left, 1 from the right, 2 from above, 3 from below
    p = Pen(240, 72)
    K, H = 0x14121c, 0x363048
    p.line(K, [(0, 36), (200, 36)], 44, 40), p.line(H, [(0, 20), (190, 22)], 5, 3), p.ball(K, 204, 36, 32, 33)
    for y in (15, 29, 43, 57):
        p.ball(K, 225, y, 12, 8.4), p.ball(H, 224, y - 3, 7, 2), p.line(H, [(214, y + 7), (232, y + 7)], 1.4)
        p.poly(0xf0ece0, [(234, y - 1.6), (239, y), (234, y + 1.6)])
    a = p.a
    p = Pen(1, 1)
    a = (a, a[:, ::-1], np.rot90(a[:, ::-1]).copy(), np.rot90(a).copy())[way]
    if way == 2:
        a = a if a[-20:, :, 3].any() and not (a[:3, :, :3] == (240, 236, 224)).all(2).any() else a[::-1]
    p.w, p.h, p.a = a.shape[1], a.shape[0], a.copy()
    return p


def toast():
    p = Pen(56, 56)
    for c, k in ((0x5c3414, 0), (0x8a5020, 1.2), (0xc07c34, 2.8), (0xeab868, 6)):
        p.poly(c, [(3 + k, 18), (3 + k, 53 - k), (53 - k, 53 - k), (53 - k, 18)]), p.ball(c, 15, 15, 13 - k), p.ball(c, 41, 15, 13 - k), p.ball(c, 28, 13, 13, 11 - k)
    for x, y in ((14, 36), (42, 40), (28, 46), (40, 14), (15, 16), (30, 26), (22, 30)):
        p.ball(0xc8883c, x, y, 2, 1.4)
    return p


def marble(n):
    p = Pen(26, 26)
    a = n * math.tau / 6
    p.ball(0x1c4870, 13, 13, 12), p.ball(0x58b0d8, 13, 12.6, 11), p.line(0xf87838, [(13 - 8 * math.cos(a), 13 - 8 * math.sin(a)), (13 + 3 * math.sin(a), 13 - 3 * math.cos(a)), (13 + 8 * math.cos(a), 13 + 8 * math.sin(a))], 4)
    p.line(0xf8e060, [(13 - 6 * math.cos(a), 13 - 6 * math.sin(a)), (13 + 2 * math.sin(a), 13 - 2 * math.cos(a)), (13 + 6 * math.cos(a), 13 + 6 * math.sin(a))], 1.6), p.ball(0xffffff, 8.6, 7.6, 2.6, 1.8, turn=-40)
    return p


def parcel(n):
    p = Pen(20, 20)
    k = (0, 1, 0, -1)[n] * .5
    p.box(0x7a4a1c, 3, 4, 14, 14), p.box(0xd8a058, 4, 4 + k, 12, 11), p.box(0xf0c888, 4, 4 + k, 12, 2), p.box(0xe03848, 9, 4 + k, 3, 11), p.box(0xe03848, 4, 8 + k, 12, 3), p.ball(0xf87080, 7.6, 4 + k, 2.4, 1.6, turn=30), p.ball(0xf87080, 13, 4 + k, 2.4, 1.6, turn=-30)
    return p


def things():                                               # nothing, sugar, marbles, a rubber band, a spring
    out = [Pen(18, 18) for _ in range(5)]
    p = out[1]
    p.poly(0x98a4c0, [(3, 6), (9, 9), (9, 16), (3, 13)]), p.poly(0xc8d0e4, [(9, 9), (15, 6), (15, 13), (9, 16)]), p.poly(0xffffff, [(3, 6), (9, 3), (15, 6), (9, 9)])
    p = out[2]
    for x, y, c in ((6, 11, 0x58b0d8), (12, 12, 0xe85848), (9, 6, 0x68c860)):
        p.ball(cv(c, 0, .5), x, y, 4), p.ball(c, x, y - .4, 3.4), p.put(0xffffff, (x - 2, y - 2))
    p = out[3]
    p.ball(0x7a3c1c, 9, 9, 7.6, 5.6, turn=-25), p.ball(0xe8a050, 9, 9, 6.8, 4.8, turn=-25)
    p.a[np.all(p.a[:, :, :3] == (0xe8, 0xa0, 0x50), 2)] = p.a[9, 9]
    m = Pen(18, 18)
    m.ball(1, 9, 9, 5, 3, turn=-25)
    p.a[m.a[:, :, 3] > 0] = 0
    p = out[4]
    for k in range(4):
        p.line(0x5c6880, [(4, 14 - 3 * k), (14, 12.4 - 3 * k)], 2.4), p.line(0xe8eef8, [(4, 13.6 - 3 * k), (14, 12 - 3 * k)], 1)
    p.box(0xe03848, 3, 1, 12, 2)
    return out


def drop():                                                 # one marble in the road
    p = Pen(9, 9)
    p.ball(0x7a1c1c, 4.5, 4.7, 4), p.ball(0xe85848, 4.5, 4.2, 3.4), p.put(0xffffff, (3, 2), (2, 3))
    return p


def band(n):
    t = Turned(20, n * math.tau / 8, 1)
    t.ball(0x7a3c1c, 0, 0, 8, 3.6), t.ball(0xe8a050, 0, 0, 7, 2.8)
    m = Turned(20, n * math.tau / 8, 1)
    m.ball(1, 0, 0, 5.2, 1.4)
    t.p.a[m.p.a[:, :, 3] > 0] = 0
    return t.p


def puff(n):
    p = Pen(16, 16)
    for x, y, r in (((8, 8, 3),), ((6, 8, 3.4), (10, 7, 3.4)), ((4, 9, 3), (11, 6, 3), (9, 11, 2.4)), ((3, 10, 1.6), (12, 5, 1.6), (10, 12, 1.4)))[n]:
        p.ball(0xe8e4ec, x, y, r), p.ball(0xffffff, x - .6, y - .8, r * .6)
    return p


def star(n):
    p = Pen(11, 11)
    r = (1.5, 3, 5, 3)[n]
    p.poly(0xf8e060, [(5.5 + (r if k % 2 == 0 else r * .35) * math.cos(k * math.tau / 8), 5.5 + (r if k % 2 == 0 else r * .35) * math.sin(k * math.tau / 8)) for k in range(8)]), p.put(0xffffff, (5, 5))
    return p


def cup(k):
    p = Pen(60, 72)
    c = (0xf0b828, 0xc0c8d8, 0xc87840)[k]
    D, L = cv(c, 0, .45), cv(c, 0xffffff, .55)
    for x in (12, 48):
        p.ball(D, x, 20, 11, 12), p.ball(c, x, 20, 9.4, 10.4)
    m = Pen(60, 72)
    m.ball(1, 12, 20, 6, 7), m.ball(1, 48, 20, 6, 7)
    p.a[m.a[:, :, 3] > 0] = 0
    p.poly(D, [(12, 5), (48, 5), (45, 28), (36, 42), (24, 42), (15, 28)]), p.poly(c, [(14, 6), (46, 6), (43, 27), (35, 40), (25, 40), (17, 27)]), p.ball(L, 30, 6, 17, 3), p.ball(D, 30, 6, 14, 2), p.poly(L, [(18, 10), (23, 10), (26, 34), (21, 27)])
    p.box(D, 27, 41, 6, 11), p.box(c, 28, 41, 3, 11), p.box(0x3c2010, 14, 52, 32, 16), p.box(0x7a4a24, 15, 53, 30, 12), p.box(0xb07840, 15, 53, 30, 2), p.box(L, 22, 57, 16, 5)
    p.poly(0xffffff, [(30 + (7 if j % 2 == 0 else 3) * math.sin(j * math.pi / 5), 21 - (7 if j % 2 == 0 else 3) * math.cos(j * math.pi / 5)) for j in range(10)])
    return p


# ---- the name of it, in fat rounded letters with a chequered shadow ----
STROKES = {
    "S": (((9, 2.6), (6, 1), (2.6, 2.4), (2.6, 5), (6, 6.8), (9, 8.6), (8.6, 12), (5, 13), (1.6, 11.6)),), "K": (((2, 1), (2, 13)), ((9, 1), (2.6, 7.4), (9, 13))), "I": (((2, 1), (2, 13)),), "R": (((2, 13), (2, 1), (6, 1), (9, 3), (8.4, 6), (5.6, 7), (2, 7)), ((5.6, 7), (9.4, 13))),
    "T": (((1, 1), (10, 1)), ((5.5, 1), (5.5, 13))), "N": (((2, 13), (2, 1), (9, 13), (9, 1)),), "G": (((9.4, 3), (6, 1), (2, 3), (1.6, 8), (4, 12.6), (8, 12.6), (9.6, 10), (9.6, 7.4), (6.4, 7.4)),), "B": (((2, 7), (6, 7), (8.6, 4.4), (6.4, 1), (2, 1), (2, 13), (7, 13), (9.6, 10), (7, 7)),),
    "O": (((5.6, 1), (2, 3), (1.4, 7), (2.4, 11), (5.6, 13), (9, 11), (10, 7), (9, 3), (5.6, 1)),), "A": (((1, 13), (5.4, 1), (10, 13)), ((3, 9), (8, 9))), "D": (((2, 13), (2, 1), (6, 1), (9.6, 5), (9.6, 9), (6, 13), (2, 13)),), "P": (((2, 13), (2, 1), (6, 1), (9.4, 3), (9, 6), (6, 7.4), (2, 7.4)),),
    "X": (((1, 1), (10, 13)), ((10, 1), (1, 13))), " ": ()}


def logo():
    p = Pen(312, 92)

    def words(s, x, y, k, w, c, dx=0, dy=0):
        for ch in s:
            for st in STROKES[ch]:
                q = [(x + dx + a * k, y + dy + b * k) for a, b in st]
                for a, b in zip(q, q[1:]):
                    p.line(c, [a, b], w)
            x += ((4 if ch == "I" else 7 if ch == " " else 11) + 2.4) * k
        return x
    for s, x, y, k, col in (("SKIRTING BOARD", 13, 10, 1.72, (0xf87020, 0xffb020, 0xffe470)), ("GRAND PRIX", 52, 50, 1.86, (0xc8d4ec, 0xf0f4ff, 0xffffff))):
        words(s, x, y, k, 11, INK), words(s, x, y, k, 11, INK, 2, 3), words(s, x, y, k, 11, INK, 1, 5)
        words(s, x, y, k, 5.6, col[0], 0, .6), words(s, x, y, k, 4.6, col[1], 0, -.2), words(s, x, y, k, 1.6, col[2], -.8, -1)
    for i in range(312 // 6):                               # the chequers underneath
        for j in range(2):
            p.box((0x181420, 0xf8f8f8)[(i + j) & 1], i * 6, 82 + j * 5, 6, 5)
    return p


def every(d):
    cars, big = [], []
    for fn in CARS:
        cars += turned(fn, 32, 28, 1)
        big += turned(fn, 24, 68, 2.7)
    small = []
    for i in range(8):
        im = np.array(Image.open("%s/small%d.png" % (d, i + 1)).convert("RGB"))
        small.append(np.dstack([im, np.full(im.shape[:2], 255, np.uint8)]))
    return [("CAR", cars), ("BIG", big), ("SNAIL", turned(snail, 16, 34, 1)), ("MOUSE", turned(mouse, 16, 36, 1)), ("TRAIN", [train().a]), ("PAW", [paw(k).a for k in range(4)]), ("TOAST", [toast().a]), ("MARBLE", [marble(k).a for k in range(6)]),
            ("PARCEL", [parcel(k).a for k in range(4)]), ("THING", [p.a for p in things()]), ("DROP", [drop().a]), ("BAND", [band(k).a for k in range(8)]), ("PUFF", [puff(k).a for k in range(4)]), ("STAR", [star(k).a for k in range(4)]),
            ("CUP", [cup(k).a for k in range(3)]), ("LOGO", [logo().a]), ("SMALL", small), ("FONT", font())]


def blob(d):
    return bundle(every(d))


def header(names, total):
    return "/* Made by apps/skirting/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % n for n in names) + ", P_COUNT = %d };\n" % total \
        + "static const char *const track_name[8] = { " + ", ".join('"%s"' % t["name"] for t in tracks.TRACKS) + " };\n"


if __name__ == "__main__":
    if sys.argv[1] == "--sheet":
        for name, ps in every(sys.argv[2]):
            cols = 16 if len(ps) > 6 else len(ps)
            w, h = max(p.shape[1] for p in ps) + 2, max(p.shape[0] for p in ps) + 2
            im = Image.new("RGB", (cols * w, -(-len(ps) // cols) * h), (120, 150, 110))
            for i, p in enumerate(ps):
                q = Image.fromarray(p, "RGBA")
                im.paste(q, (i % cols * w, i // cols * h), q)
            im.save("%s/%s.png" % (sys.argv[3], name))
    else:
        data, names = blob(sys.argv[3])
        open(sys.argv[1], "wb").write(data)
        open(sys.argv[2], "w").write(header(names, struct.unpack(">I", data[:4])[0]))
        print("skirting art: %d KB" % (len(data) // 1024))
