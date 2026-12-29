#!/usr/bin/env python3
"""The rooms of It Was Like That (original): what they look like, and where a
cat can stand. rooms.py --look OUT.png [ROOM]"""
import math
import random
import sys

import numpy as np
from PIL import Image

from scene import Scene, rgb

W, H, FLOOR = 640, 272, 246              # FLOOR: where his feet are
OAK, PINE, WALNUT, CREAM, BRASS = 0x9a5f38, 0xc48a50, 0x6b3f2c, 0xf0e2c4, 0xd8a43c
INK = 0x1c1226


def skyline(p, x, y, w, h):                     # out of a window, at three in the morning
    p.box(x, y, w, h, 0x26346e, 0, .85)
    for j in range(h):
        if j > h * .35:
            for i in range(w):
                if (i * 7 + j * 5) % 11 < (j - h * .35) / h * 12:
                    p.box(x + i, y + j, 1, 1, 0x3c4e94, 0, .85)
    r = random.Random(x)
    for _ in range(w * h // 170):
        p.dot(0xdfe8ff, (x + r.randrange(w), y + r.randrange(int(h * .6))), glow=1)
    i = 0
    while i < w:
        bw, bh = r.randint(9, 17), r.randint(int(h * .12), int(h * .3))
        bw = min(bw, w - i)
        p.box(x + i, y + h - bh, bw, bh, 0x182044, 0, .85)
        p.box(x + i, y + h - bh, bw, 1, 0x33427e, 0, .85)
        if bw > 8:
            p.box(x + i + 2, y + h - bh - 4, 3, 4, 0x182044, 0, .85)
            for k in range(2):
                if r.random() < .5:
                    p.box(x + i + 2 + 4 * k, y + h - bh + 4, 2, 3, 0xffc860, 0, 1)
        i += bw


def moon(p, x, y, r):
    p.oval(x - r - 2, y - r - 2, 2 * r + 5, 2 * r + 5, 0x5468ac, 0, .9)
    p.oval(x - r, y - r, 2 * r + 1, 2 * r + 1, 0xfdf6d8, 0, 1)
    p.oval(x - r // 2, y - r // 3, r // 2 + 1, r // 2, 0xe2d8b8, 0, 1)
    p.oval(x + r // 4, y + r // 4, r // 3 + 1, r // 3 + 1, 0xe2d8b8, 0, 1)


def window(p, x, y, w, h, frame=0xe8dcc8, cross=2):
    p.panel(x - 6, y - 6, w + 12, h + 12, frame, 0, 2)
    skyline(p, x, y, w, h)
    for k in range(1, cross):
        p.box(x + w * k // cross - 2, y, 4, h, frame, 0)
        p.lit(x + w * k // cross + 1, y, 1, h, -2)
    p.box(x, y + h // 2 - 2, w, 4, frame, 0)
    p.lit(x, y + h // 2 + 1, w, 1, -2)
    p.lit(x, y, w, 2, -1), p.lit(x, y, 2, h, -1)


def curtain(p, x, y, w, h, c, left):             # gathered to one side by a tie
    for i in range(w):
        t = i / (w - 1) if left else 1 - i / (w - 1)
        for j in range(h):
            d = j / h
            pull = .42 * math.exp(-((d - .66) / .2) ** 2) + .12 * max(0, d - .66)
            if t > 1 - pull:
                continue
            u = t / (1 - pull)
            s = 1.8 * math.sin(u * 19 + d * 1.2) - .4 - (1 if d < .03 else 0)
            p.box(x + i, y + j, 1, 1, c, round(s))
    ty = y + int(h * .66)
    p.box(x if left else x + int(w * .42), ty, int(w * .58), 4, BRASS, 0)
    p.lit(x if left else x + int(w * .42), ty + 3, int(w * .58), 1, -2)


def skirting(p, y, c=0xe6d8c0):
    p.box(0, y - 13, W, 13, c, -.4)
    p.lit(0, y - 13, W, 1, 1.5), p.lit(0, y - 10, W, 1, -1.4), p.lit(0, y - 9, W, 1, .8), p.lit(0, y - 1, W, 1, -3)


def boards(p, y, c):                             # a floor going away from us
    rows, j, k = [5, 7, 9, 12, 15], y, 0
    r = random.Random(3)
    for h in rows:
        p.box(0, j, W, h, c, -.9 + k * .22)
        for _ in range(26):
            L = r.randint(8, 46)
            p.lit(r.randrange(W), j + r.randrange(1, max(2, h)), L, 1, r.choice((-.7, .6, -.7)))
        p.lit(0, j, W, 1, 1), p.lit(0, j + h - 1, W, 1, -2.4)
        x = r.randrange(40, 110)
        while x < W:
            p.lit(x, j + 1, 1, h - 2, -2.2), p.lit(x + 1, j + 1, 1, h - 2, .8)
            x += r.randint(70, 150)
        j, k = j + h, k + 1


def books(p, x, y, w, h, seed):                  # on a shelf; y: what they stand on
    r = random.Random(seed)
    cols = [0xa83a34, 0x2f6a5c, 0x37508e, 0xc48a34, 0x6c3a6e, 0xd8c8a0, 0x7a4a2c, 0x2c3e58, 0xb8603c, 0x54803c]
    i = 0
    while i < w - 3:
        if r.random() < .09 and i + 13 < w:     # a gap, with one leaning in it
            t = r.randint(h - 9, h - 5)
            c = r.choice(cols)
            p.poly([(x + i + 7, y - t + 2), (x + i + 11, y - t), (x + i + 5, y - 1), (x + i + 1, y - 1)], c, -.5)
            i += 13
            continue
        bw, t = r.choice((3, 4, 4, 5, 6)), r.randint(h - 9, h - 3)
        bw = min(bw, w - i)
        c = r.choice(cols)
        p.box(x + i, y - t, bw, t, c, 0)
        p.lit(x + i, y - t, 1, t, 1), p.lit(x + i + bw - 1, y - t, 1, t, -1.8), p.lit(x + i, y - t, bw, 1, 1)
        if bw > 3:
            for q in ((3, 4) if r.random() < .5 else (4, t - 5)):
                p.box(x + i + 1, y - t + q, bw - 2, 1, 0xf0d890, 0)
        i += bw


def door(p, x, y, w, h, c=0xe4d4b8):
    p.panel(x - 7, y - 7, w + 14, h + 7, 0xf0e4d0, -.3, 2)
    p.box(x - 1, y - 1, w + 2, h + 1, INK, 0)
    p.panel(x, y, w, h, c, -.6)
    for j, ph in ((10, 52), (74, h - 84)):
        for i in (9, w // 2 + 4):
            p.sunk(x + i, y + j, w // 2 - 13, ph, c, -.8)
            p.panel(x + i + 3, y + j + 3, w // 2 - 19, ph - 6, c, -.3)
    p.oval(x + w - 11, y + h // 2 - 4, 7, 7, BRASS, 0), p.dot(0xfff4c0, (x + w - 9, y + h // 2 - 3))
    p.box(x + w - 9, y + h // 2 + 7, 2, 4, INK, 0)


def frame(p, x, y, w, h, c=BRASS):
    p.cast(x + 3, y + 3, w, h, -1.4)
    p.panel(x, y, w, h, c, -.5, 1)
    p.sunk(x + 3, y + 3, w - 6, h - 6, c, -1.5)


# ---- the sitting room ----
def sitting():
    p = Scene(W, H)
    wall = 0x2f7a74
    p.box(0, 0, W, H, wall, 0)
    for x in range(-8, W, 24):                  # paper with a leaf on it, in half-steps
        for k, y in enumerate(range(4, 236, 26)):
            q = x + (12 if k & 1 else 0)
            for a, b in ((0, 0), (0, 1), (0, 2), (0, 3), (0, 4), (0, 5), (-1, 1), (-2, 0), (-3, -1), (1, 1), (2, 0), (3, -1), (-1, 3), (-2, 2), (1, 3), (2, 2), (0, -1), (0, -2)):
                if 0 <= q + a < W:
                    p.s[y + b, q + a] += .9
    p.slope(0, 0, W, 40, -2.4, 0)
    p.box(0, 14, W, 9, 0xf0e2c8, -.6), p.lit(0, 14, W, 1, 1.4), p.lit(0, 17, W, 1, -1.5), p.lit(0, 22, W, 1, -2.2)      # the picture rail
    p.box(0, 0, W, 14, 0xe8dcc4, -1.8)
    p.cast(0, 23, W, 3, -1.2)
    boards(p, 222, 0xa8683c)
    skirting(p, 222)
    door(p, 26, 64, 68, 158)
    # the bookcase
    x, y, w = 124, 78, 92
    p.cast(x + w, y + 4, 7, 142, -1.4)
    p.wood(x, y, w, 146, WALNUT, -1.4, False, 2)
    for k, top in enumerate((88, 122, 156, 190)):
        p.box(x + 5, top, w - 10, 30, WALNUT, -4.4)
        p.lit(x + 5, top, w - 10, 3, -1)
        books(p, x + 6, top + 30, w - 12, 30, 40 + k * 3)
        p.wood(x + 3, top + 30, w - 6, 4, WALNUT, .4)
    p.wood(x - 4, y - 4, w + 8, 7, WALNUT, .6, True, 1)
    p.cast(x, y + 3, w, 2, -1.6)
    p.wood(x - 3, 222, w + 6, 6, WALNUT, -.6)
    # his portrait, over the fire
    frame(p, 282, 34, 60, 66)
    p.box(286, 38, 52, 58, 0x8c3040, -1)
    p.slope(286, 38, 52, 58, 1.2, -1.6)
    p.poly([(294, 95), (296, 82), (302, 76), (322, 76), (328, 82), (330, 95)], 0x201c2c, 0)
    p.box(282, 97, 60, 3, BRASS, -.9), p.box(285, 97, 54, 1, BRASS, -2.2)
    p.poly([(299, 66), (300, 50), (309, 58)], 0x201c2c), p.poly([(325, 66), (324, 50), (315, 58)], 0x201c2c)
    p.poly([(302, 60), (302, 54), (306, 58)], 0x8a5260), p.poly([(322, 60), (322, 54), (318, 58)], 0x8a5260)
    p.oval(298, 55, 28, 24, 0x201c2c, 0)
    for ex in (304, 315):
        p.oval(ex, 63, 6, 6, 0xf0e048), p.box(ex + 2, 63, 2, 6, 0x100c14)
    p.box(311, 71, 3, 2, 0xc87c88), p.box(309, 81, 7, 6, 0xf8f4ec), p.box(310, 87, 5, 2, 0xf8f4ec), p.box(311, 80, 3, 1, 0xf8f4ec)
    p.line([(300, 71), (292, 69)], 0xd8d4e4), p.line([(300, 73), (293, 74)], 0xd8d4e4), p.line([(324, 71), (332, 69)], 0xd8d4e4), p.line([(324, 73), (331, 74)], 0xd8d4e4)
    # the fireplace
    M = 0xd9cdbb
    p.cast(258, 142, 108, 5, -1.6)
    p.panel(262, 142, 100, 82, M, -.6, 2)
    p.panel(252, 134, 120, 9, M, .8, 1), p.lit(252, 141, 120, 2, -1.2)
    for a in (264, 342):
        p.panel(a, 146, 18, 76, M, -.2)
        for k in range(4):
            p.lit(a + 3 + k * 4, 152, 1, 62, -1.6), p.lit(a + 4 + k * 4, 152, 1, 62, .8)
    p.panel(284, 146, 56, 12, M, -.2)
    p.poly([(312, 149), (316, 152), (312, 155), (308, 152)], M, 1)
    p.box(284, 160, 56, 64, 0x4a2c2c, -2)
    for j in range(160, 222, 6):                # brick
        p.lit(284, j, 56, 1, -1.6)
        for i in range(284 + (j // 6 % 2) * 6, 340, 12):
            p.lit(i, j, 1, 6, -1.6)
    p.poly([(290, 224), (290, 180), (298, 168), (326, 168), (334, 180), (334, 224)], 0x140c14, -1)
    for a, b, c in ((294, 211, 34), (300, 205, 24)):
        p.box(a, b, c, 7, 0x5a3420, -2), p.lit(a, b, c, 1, 1.4), p.oval(a - 2, b, 5, 7, 0xa87048, -1.4)
    for i in range(296, 328):                   # embers
        t = p.r.random()
        p.box(i, 217 + int(3 * p.r.random()), 1, 3, 0xff5a1c if t < .6 else 0xffb43c, 0, 1)
        if t > .7:
            p.box(i, 211 + p.r.randrange(4), 1, 2, 0xff7a24, 0, 1)
    p.box(288, 219, 48, 2, INK, 1)
    for i in range(290, 335, 5):
        p.box(i, 213, 1, 8, INK, 1.2)
    p.panel(250, 224, 124, 7, 0x8c8490, -.8)
    # the window, and its curtains
    window(p, 424, 46, 92, 76)
    moon(p, 450, 66, 8)
    p.box(424 + 44, 46, 4, 76, 0xe8dcc8, 0), p.lit(424 + 47, 46, 1, 76, -2)
    p.box(402, 34, 136, 3, BRASS, 0), p.lit(402, 36, 136, 1, -2), p.oval(398, 32, 7, 7, BRASS), p.oval(535, 32, 7, 7, BRASS)
    curtain(p, 404, 37, 34, 118, 0xb8443c, True), curtain(p, 502, 37, 34, 118, 0xb8443c, False)
    p.panel(414, 128, 112, 6, 0xf0e4d0, .6), p.cast(418, 134, 104, 3, -1.6)
    # shelves
    for a, b, c in ((552, 104, 78), (562, 62, 62)):
        p.cast(a + 2, b + 5, c - 2, 5, -1.3)
        p.wood(a, b, c, 5, PINE, .3)
        for q in (a + 8, a + c - 12):
            p.poly([(q, b + 5), (q + 4, b + 5), (q + 4, b + 7), (q, b + 13)], WALNUT, -.4)
    # the sofa
    G, x = 0xc87838, 404
    p.cast(x - 4, 226, 146, 5, -2.6)
    p.round(x + 6, 172, 124, 50, 7, G, -.4)
    p.lit(x + 8, 172, 120, 2, 1.3), p.lit(x + 12, 176, 112, 1, -.9)
    for q in range(x + 28, x + 120, 20):
        for j in (184, 194):
            p.dot(G, (q + (10 if j == 194 else 0), j), s=-3), p.dot(G, (q + (10 if j == 194 else 0), j + 1), s=1)
    p.lit(x + 14, 200, 108, 4, -1.6)
    for k in range(2):                          # cushions to sit on
        p.round(x + 14 + k * 54, 203, 54, 14, 3, G, .5), p.lit(x + 16 + k * 54, 203, 50, 1, 1.2), p.lit(x + 14 + k * 54, 214, 54, 3, -1.2)
        p.lit(x + 14 + k * 54, 204, 1, 12, -1.6)
    p.box(x + 8, 217, 120, 10, G, -1.4), p.lit(x + 8, 217, 120, 1, -1.4)
    for q in (x - 2, x + 118):
        p.round(q, 188, 20, 40, 7, G, .1), p.lit(q + 4, 188, 12, 1, 1.3), p.lit(q + 17, 194, 3, 32, -1.2), p.lit(q, 195, 1, 30, .9), p.oval(q + 4, 192, 12, 11, G, -.8), p.oval(q + 6, 194, 8, 7, G, .3)
    for q in (x + 2, x + 128):
        p.box(q, 228, 6, 4, WALNUT, -1)
    p.poly([(x + 24, 190), (x + 40, 186), (x + 44, 201), (x + 28, 204)], 0x3a6a9c, .3), p.line([(x + 24, 190), (x + 40, 186)], 0x3a6a9c, 2), p.line([(x + 30, 188), (x + 34, 203)], 0xf0e2c4, 0), p.line([(x + 26, 197), (x + 42, 193)], 0xf0e2c4, 0)
    # a side table and its lamp
    p.cast(562, 230, 66, 4, -2)
    for q in (570, 616):
        p.wood(q, 196, 4, 34, OAK, -1, False)
    p.wood(566, 214, 58, 4, OAK, -.8), p.wood(560, 188, 70, 7, OAK, .4), p.cast(566, 195, 58, 3, -1.6)
    p.box(570, 209, 26, 5, 0x37508e), p.lit(570, 209, 26, 1, 1), p.box(573, 205, 20, 4, 0xa83a34), p.lit(573, 205, 20, 1, 1)
    # a rug
    p.poly([(222, 238), (404, 238), (430, 262), (196, 262)], 0x8c2c3c, -.2)
    p.poly([(232, 241), (394, 241), (412, 259), (214, 259)], 0xe0b060, -.4)
    p.poly([(238, 243), (388, 243), (402, 257), (224, 257)], 0x2c3e6c, 0)
    for k in range(7):
        q = 246 + k * 22
        p.poly([(q, 250), (q + 8, 246), (q + 16, 250), (q + 8, 254)], 0xe0b060 if k & 1 else 0xb8443c, .2)
    for q in range(200, 428, 4):
        p.dot(0xf0dcb0, (q - 2, 263), (q - 2, 264), s=-.6)
    # light
    moonlit = p.beam([(430, 128), (512, 128), (420, 272), (300, 272)], .32) * 1.0
    lamps = [(p.field(312, 206, 130, 1.0, 1.2), 0xff8a3c), (p.field(595, 160, 120, 1.0, 1.1), 0xffc070), (moonlit, 0x8ca8ff), (p.field(468, 90, 120, 1, 1.6) * .55, 0x7088e8)]
    return p, lamps, dict(
        name="The Sitting Room", door=60, box=226, bowl=100, crisps=(576, 246),
        ledges=[(120, 220, 74), (252, 372, 134), (414, 526, 128), (552, 630, 104), (562, 624, 62), (424, 520, 203), (560, 630, 188), (410, 534, 172)],
        nap=(424, 520, 203), special=("SCRATCH", 400, 424, 246), rail=[(410, 534, 172)],
        things=[("CLOCK", 140, 74), ("WORLD", 184, 74), ("CANDLE", 256, 134), ("VASE", 290, 134), ("PHOTO", 320, 134), ("DOG", 348, 134), ("PLANT", 566, 62), ("MUG", 602, 62),
                ("TEAPOT", 556, 104), ("TROPHY", 604, 104), ("LAMP", 588, 188), ("RADIO", 424, 128), ("GLOBE", 486, 128)],
        tasks=[("BREAK", 8, "Break eight things"), ("SPECIAL", 1, "Ruin the sofa"), ("INNOCENT", 2, "Look innocent, twice"), ("THING", "DOG", "The china dog. It knows why."), ("FED", 1, "Be fed. Take one bite.")])


# ---- the kitchen ----
def kitchen():
    p = Scene(W, H)
    p.box(0, 0, W, H, 0xe8b84c, 0)
    for x in range(0, W, 20):                   # paper with little oranges
        for k, y in enumerate(range(26, 110, 20)):
            q = x + (10 if k & 1 else 0)
            if q + 5 < W:
                p.oval(q, y, 5, 5, 0xe87c38, .4), p.dot(0x5a9a48, (q + 2, y - 1), (q + 3, y - 1))
    p.slope(0, 0, W, 34, -2.2, 0)
    p.box(0, 0, W, 14, 0xf4ecd8, -1.6), p.lit(0, 13, W, 1, -2)
    for y in range(110, 222, 14):               # tiles
        for x in range(0, W, 14):
            p.box(x, y, 14, 14, 0xf0f0e8, -.2 - .4 * ((x // 14 + y // 14) % 2)), p.lit(x, y, 13, 1, .8), p.lit(x, y + 13, 14, 1, -1.4), p.lit(x + 13, y, 1, 14, -1.4)
    p.box(0, 107, W, 4, 0x3c7c98, 0), p.lit(0, 107, W, 1, 1.4)
    y, k = 222, 0
    for h in (6, 8, 10, 12, 14):                # a floor in squares, going away
        n = 26 + k * 5
        for i in range(-14, 15):
            a, b = 320 + i * n, 320 + (i + 1) * n
            p.poly([(a - (i * 2.5), y), (b - (i + 1) * 2.5, y), (b, y + h), (a, y + h)], 0x9c4a40 if (i + k) & 1 else 0xf0e4cc, -.8 + k * .15)
        p.lit(0, y + h - 1, W, 1, -1)
        y, k = y + h, k + 1
    skirting(p, 222, 0xf0e8d8)
    door(p, 26, 64, 68, 158, 0x88b8a8)
    # a fridge, humming
    p.cast(196, 82, 6, 142, -1.5)
    p.round(122, 74, 74, 150, 6, 0xdce8ec, 0), p.lit(124, 80, 3, 138, 1.4), p.lit(189, 78, 6, 144, -1.3), p.lit(122, 122, 74, 2, -3), p.lit(122, 124, 74, 1, 1.2), p.lit(126, 74, 66, 2, 1.4)
    for a, b in ((92, 22), (132, 34)):
        p.panel(178, a, 5, b, 0xa8b4bc, .6)
    p.box(134, 134, 20, 24, 0xfdfdf4), p.line([(138, 150), (144, 140), (149, 151)], 0x181020), p.dot(0xf0d838, (142, 146), (146, 146)), p.box(142, 133, 4, 3, 0xe04040)       # his picture of himself
    p.box(138, 98, 12, 9, 0xf8a0b8), p.box(142, 96, 4, 3, 0x4080d0), p.lit(120, 220, 78, 4, -3)
    # cupboards on the wall
    for x, w in ((222, 96), (548, 84)):
        p.cast(x + 2, 96, w - 2, 5, -1.4)
        p.panel(x, 52, w, 44, 0x4c98a8, 0, 2)
        for q in range(2):
            p.panel(x + 3 + q * (w // 2 - 1), 55, w // 2 - 5, 38, 0x4c98a8, .5), p.sunk(x + 8 + q * (w // 2 - 1), 60, w // 2 - 15, 28, 0x4c98a8, .1), p.oval(x + (w // 2 - 9 if q == 0 else w // 2 + 4), 84, 4, 4, BRASS)
        p.panel(x - 2, 49, w + 4, 5, 0xf0e8d8, .4)
    # the worktop, the cooker and the sink
    p.box(214, 160, 330, 62, 0x4c98a8, -.6)
    for q in range(214, 540, 47):
        if 306 < q + 24 < 380:
            continue
        p.panel(q + 2, 166, 43, 50, 0x4c98a8, .2), p.sunk(q + 8, 172, 31, 38, 0x4c98a8, -.2), p.oval(q + 36, 188, 4, 4, BRASS)
    p.box(214, 216, 330, 8, 0x2c5862, -2), p.panel(208, 153, 342, 8, 0xc48a50, .5, 1), p.cast(214, 161, 330, 3, -1.5)
    p.panel(308, 152, 74, 72, 0xeceef2, -.2, 2), p.sunk(316, 174, 58, 34, 0x282030, 0), p.lit(320, 178, 14, 26, 1), p.panel(320, 168, 50, 3, 0xb8bcc8, .4), p.box(308, 150, 74, 4, 0x383040, 0)
    for q in range(5):
        p.oval(316 + q * 13, 157, 6, 6, 0x383040), p.dot(0xffffff, (319 + q * 13, 158))
    window(p, 428, 52, 78, 58, 0xf4ecd8)
    p.panel(420, 116, 94, 5, 0xf4ecd8, .5)
    p.box(424, 40, 86, 12, 0xe05048, 0), p.lit(424, 40, 86, 2, 1)
    for q in range(424, 510, 12):
        p.box(q, 42, 6, 9, 0xf8f0e4, -.2), p.oval(q, 48, 7, 6, 0xf8f0e4, -.4), p.oval(q + 6, 48, 7, 6, 0xe05048, -.4)
    p.line([(466, 152), (466, 134), (471, 130), (477, 130), (480, 134), (480, 140)], 0xd0d4dc, .3, 3), p.box(452, 151, 40, 3, 0xd0d4dc, .8)
    # a table, and a cloth
    p.cast(562, 234, 72, 4, -2)
    for q in (568, 622):
        p.wood(q, 180, 5, 56, PINE, -.6, False)
    p.wood(556, 176, 80, 7, PINE, .6)
    for q in range(566, 624, 8):
        p.box(q, 176, 8, 14, 0xe05048 if (q // 8) & 1 else 0xf8f0e4, -.2), p.box(q, 183, 8, 7, 0xf8f0e4 if (q // 8) & 1 else 0xe05048, -.8)
    p.poly([(232, 240), (330, 240), (340, 254), (222, 254)], 0x3c7c98, 0), p.poly([(238, 242), (324, 242), (331, 252), (231, 252)], 0xf0e4cc, -.4), p.poly([(244, 244), (318, 244), (323, 250), (239, 250)], 0x3c7c98, .5)
    lamps = [(p.field(345, 140, 100, 1, 1.2) * .5, 0xffb060), (p.field(160, 110, 90, 1, 1.6) * .35, 0xa0d8ff), (p.beam([(432, 116), (504, 116), (440, 272), (320, 272)], .34) + p.field(468, 84, 110, 1, 1.6) * .5, 0x8098f0)]
    return p, lamps, dict(
        name="The Kitchen", door=60, box=380, bowl=206, crisps=(152, 74),
        ledges=[(122, 196, 74), (222, 318, 48), (210, 548, 152), (420, 514, 116), (548, 632, 48), (556, 636, 175)],
        nap=(222, 340, 246), special=("STEAL", 330, 366, 152),
        things=[("HONEY", 230, 48), ("JAR", 258, 48), ("PLATE", 288, 48), ("BOTTLE", 220, 152), ("GLASS", 250, 152), ("MUG", 276, 152), ("TEAPOT", 392, 152), ("CACTUS", 428, 116), ("PLANT", 482, 116),
                ("RADIO", 510, 152), ("JAR", 556, 48), ("PLATE", 580, 48), ("VASE", 610, 48), ("GLASS", 604, 175), ("BOTTLE", 570, 175)],
        tasks=[("SPECIAL", 1, "Steal the chicken"), ("BREAK", 9, "Break nine things"), ("CHAIN", 3, "Break three, quick as that"), ("CRISPS", 1, "Cheese and onion crisps"), ("FED", 2, "Be fed. Twice. You were starving.")])


# ---- the bathroom ----
def bathroom():
    p = Scene(W, H)
    p.box(0, 0, W, H, 0xe89cb0, 0)
    for x in range(0, W, 20):
        p.lit(x, 0, 10, 130, .7)
    p.slope(0, 0, W, 34, -2.2, 0)
    p.box(0, 0, W, 14, 0xf4ecf0, -1.6), p.lit(0, 13, W, 1, -2)
    for y in range(118, 222, 12):
        for x in range(0, W, 12):
            p.box(x, y, 12, 12, 0x6cc0c0 if (x // 12 + y // 12) % 5 else 0xf4f8f4, -.2), p.lit(x, y, 11, 1, 1), p.lit(x, y + 11, 12, 1, -1.3), p.lit(x + 11, y, 1, 12, -1.3)
    p.box(0, 114, W, 5, 0xf4f8f4, 0), p.lit(0, 118, W, 1, -1.4)
    y = 222
    for k, h in enumerate((6, 8, 10, 12, 14)):
        n = 15 + k * 3
        for i in range(-24, 25):
            p.box(320 + i * n + (n // 2 if k & 1 else 0), y, n, h, 0xf0f4f4 if (i + k) % 3 else 0x4c88a8, -.7 + k * .12)
            p.lit(320 + i * n + (n // 2 if k & 1 else 0), y, 1, h, -1.4)
        p.lit(0, y + h - 1, W, 1, -1.4)
        y += h
    skirting(p, 222, 0xf4f8f4)
    door(p, 26, 64, 68, 158, 0xf4ece0)
    # the loo, and its roll
    c = 0xfafaff
    p.panel(150, 118, 48, 40, c, 0, 2), p.panel(146, 113, 56, 7, c, .6), p.oval(170, 109, 8, 5, BRASS)
    p.cast(148, 158, 56, 3, -1.2)
    p.round(146, 176, 58, 14, 6, c, .2), p.lit(150, 188, 50, 2, -2), p.poly([(152, 190), (198, 190), (190, 212), (194, 228), (156, 228), (160, 212)], c, -.4), p.lit(188, 192, 8, 34, -1.2)
    p.round(150, 158, 50, 20, 5, 0xd8a068, 0), p.lit(152, 160, 46, 1, 1.2), p.cast(150, 228, 52, 3, -1.8)
    p.panel(226, 158, 5, 14, 0xd0d4dc, 0), p.box(226, 162, 24, 3, 0xd0d4dc, .5)
    # the basin, its cupboard, and somebody handsome
    p.panel(282, 40, 64, 72, 0xf4ecf0, .4, 2), p.box(287, 45, 54, 62, 0xa8d4e4, .2)
    for q in range(4):
        p.poly([(290 + q * 11, 80 - q * 3), (296 + q * 11, 70 - q * 3), (298 + q * 11, 70 - q * 3), (292 + q * 11, 80 - q * 3)], 0xf0fcff, 1)
    p.panel(264, 114, 100, 5, 0xf4f8fc, .8), p.cast(266, 119, 96, 3, -1.5)
    p.poly([(270, 160), (358, 160), (346, 184), (282, 184)], c, 0), p.panel(264, 154, 100, 8, c, .5), p.lit(336, 162, 8, 20, -1), p.poly([(304, 184), (324, 184), (328, 228), (300, 228)], c, -.6), p.lit(318, 186, 8, 42, -1)
    p.line([(314, 154), (314, 142), (318, 138), (324, 138), (326, 142)], 0xd0d4dc, .4, 3), p.oval(300, 146, 8, 7, 0xd0d4dc), p.oval(332, 146, 8, 7, 0xd0d4dc)
    # a window over the bath
    window(p, 452, 44, 74, 54, 0xf4f8f4)
    moon(p, 470, 60, 6)
    p.panel(444, 104, 90, 5, 0xf4f8f4, .6), p.cast(446, 109, 86, 3, -1.4)
    # the bath
    x = 412
    p.cast(x, 230, 178, 4, -2)
    p.round(x, 170, 178, 56, 14, c, 0), p.box(x, 166, 178, 10, c, .7), p.lit(x, 175, 178, 2, -1.8), p.lit(x + 4, 178, 3, 34, 1.4), p.lit(x + 164, 178, 12, 40, -1.2)
    p.box(x + 6, 162, 166, 5, 0xbfe8f8, .4)
    for q in range(x + 10, x + 170, 9):         # bubbles, gone cold
        p.oval(q, 156 + (q * 7) % 5, 10, 9, 0xf4fcff, .3), p.lit(q + 6, 160 + (q * 7) % 5, 3, 4, -.8)
    for q in (x + 18, x + 148):
        p.poly([(q, 224), (q + 14, 224), (q + 10, 234), (q + 2, 234)], BRASS, 0)
    p.line([(x + 168, 168), (x + 168, 150), (x + 160, 148), (x + 158, 154)], BRASS, .3, 3)
    # a shelf, a towel, a mat
    p.cast(558, 87, 70, 4, -1.3), p.wood(556, 82, 74, 5, PINE, .4)
    p.box(596, 124, 38, 3, 0xd0d4dc, 0), p.box(600, 126, 30, 60, 0xf0c048, 0), p.lit(600, 126, 4, 60, 1), p.lit(624, 126, 6, 60, -1), p.lit(600, 126, 30, 2, 1.2)
    for q in (164, 170):
        p.box(600, q, 30, 3, 0xf8f0e4, 0)
    p.round(222, 238, 140, 17, 7, 0x4c88a8, .2), p.lit(230, 239, 124, 1, 1.4)
    for q in range(230, 354, 6):
        for j in (243, 247, 251):
            p.dot(0x4c88a8, (q + (j // 4 % 2) * 3, j), s=1.6)
    lamps = [(p.field(314, 40, 120, 1, 1.4) * .4, 0xffe0b0), (p.field(-90, -90, 10), 0), (p.beam([(456, 104), (522, 104), (450, 272), (320, 272)], .34) + p.field(490, 74, 120, 1, 1.6) * .6, 0x88a0f8)]
    return p, lamps, dict(
        name="The Bathroom", door=60, box=386, bowl=114, crisps=(612, 246),
        ledges=[(146, 202, 113), (150, 200, 158), (264, 364, 113), (264, 364, 154), (444, 534, 103), (412, 590, 165), (556, 630, 81), (282, 346, 40)],
        nap=(222, 362, 246), special=("UNROLL", 226, 254, 246),
        things=[("LOO", 154, 113), ("LOO", 178, 113), ("BRUSH", 268, 113), ("SCENT", 290, 113), ("GLASS", 318, 113), ("SCENT", 342, 113), ("SHAMPOO", 448, 103), ("SOAP", 468, 103), ("CACTUS", 506, 103),
                ("DUCK", 424, 165), ("DUCK", 548, 165), ("SHAMPOO", 562, 81), ("PLANT", 582, 81), ("LOO", 612, 81), ("PHOTO", 288, 40), ("VASE", 318, 40)],
        tasks=[("SPECIAL", 1, "Unroll the whole loo roll"), ("BREAK", 9, "Nine things on the floor"), ("DOT", 3, "Catch the red dot three times"), ("INNOCENT", 3, "Look innocent, three times"), ("HAIR", 1, "A hairball, underfoot")])


# ---- the study ----
def study():
    p = Scene(W, H)
    p.box(0, 0, W, H, 0x6a8c54, 0)
    for x in range(0, W, 32):
        p.lit(x, 0, 2, 222, 1.2), p.lit(x + 6, 0, 1, 222, .8), p.lit(x + 16, 0, 10, 222, -.6)
    p.slope(0, 0, W, 34, -2.4, 0)
    p.box(0, 0, W, 14, 0xe8dcc4, -1.8), p.lit(0, 13, W, 1, -2)
    for x in range(0, W, 40):                   # panelling
        p.panel(x, 150, 40, 72, 0x8a5434, -.6), p.sunk(x + 6, 158, 28, 50, 0x8a5434, -.9)
    p.wood(0, 144, W, 7, 0x8a5434, .4)
    boards(p, 222, 0x8c5636)
    skirting(p, 222, 0x8a5434)
    door(p, 26, 64, 68, 158, 0xa86c40)
    # filing cabinets
    x = 122
    p.cast(x + 58, 104, 6, 120, -1.4), p.panel(x, 100, 58, 124, 0x8898a4, 0, 2)
    for q in (106, 145, 184):
        p.panel(x + 4, q, 50, 35, 0x8898a4, .5), p.box(x + 18, q + 6, 22, 8, 0xf8f0dc), p.box(x + 21, q + 9, 14, 1, 0x181020), p.panel(x + 20, q + 20, 18, 4, 0xd0d4dc, .4)
    # a map of somewhere
    frame(p, 206, 36, 74, 50), p.box(210, 40, 66, 42, 0x88c0d8, 0)
    p.poly([(214, 50), (226, 44), (236, 50), (232, 62), (222, 66), (216, 60)], 0xd8c078), p.poly([(242, 46), (262, 44), (270, 56), (258, 72), (246, 66), (248, 56)], 0xd8c078), p.poly([(224, 70), (234, 68), (236, 78), (228, 79)], 0xd8c078)
    p.line([(222, 54), (238, 58), (254, 56)], 0xc83838), p.dot(0xc83838, (253, 55), (255, 57), (255, 55), (253, 57))
    # shelves of books
    for a, b, c in ((204, 106, 82), (548, 74, 82), (548, 116, 82)):
        p.cast(a + 2, b + 5, c - 2, 5, -1.3), p.wood(a, b, c, 5, WALNUT, .5)
    books(p, 552, 74, 26, 28, 4), books(p, 596, 116, 32, 28, 9)
    # the desk
    x, w = 306, 190
    p.cast(x + 2, 230, w - 4, 4, -2.2)
    for q in (x + 4, x + w - 50):
        p.wood(q, 172, 46, 56, OAK, -.4, False)
        for j in (176, 194, 212):
            p.wood(q + 4, j, 38, 14, OAK, .4), p.oval(q + 21, j + 5, 5, 4, BRASS)
    p.box(x + 50, 172, w - 100, 50, 0x241420, 0), p.wood(x - 6, 164, w + 12, 9, OAK, .6), p.cast(x, 173, w, 3, -1.6), p.box(x + 34, 162, 122, 2, 0x2c6c50, .3)
    p.round(x + 72, 156, 60, 8, 2, 0xe8dcc4, .2)            # the keyboard: it is warm
    for q in range(x + 75, x + 129, 4):
        p.box(q, 157, 3, 2, 0xfdf8ec, 0), p.box(q, 160, 3, 2, 0xfdf8ec, -.4)
    # a chair with a cushion
    p.cast(520, 234, 56, 3, -2), p.wood(524, 150, 5, 84, WALNUT, 0, False), p.wood(566, 196, 5, 38, WALNUT, 0, False), p.wood(526, 194, 46, 6, WALNUT, .5), p.wood(522, 146, 9, 6, WALNUT, .8), p.round(530, 187, 42, 8, 3, 0xb8443c, .4)
    window(p, 394, 44, 80, 58)
    p.panel(386, 108, 96, 5, 0xe8dcc8, .6), p.cast(388, 113, 92, 3, -1.4)
    p.poly([(214, 238), (300, 238), (312, 260), (200, 260)], 0x35506c, 0), p.poly([(220, 241), (294, 241), (303, 257), (210, 257)], 0xb8443c, -.2), p.poly([(228, 244), (286, 244), (292, 254), (221, 254)], 0xe0b060, 0)
    lamps = [(p.field(350, 140, 110, 1, 1.2) * .7, 0x70b0ff), (p.field(-90, -90, 10), 0), (p.beam([(398, 108), (470, 108), (380, 272), (260, 272)], .34) + p.field(434, 78, 120, 1, 1.6) * .6, 0x88a0f8)]
    return p, lamps, dict(
        name="The Study", door=60, box=590, bowl=200, crisps=(214, 105),
        ledges=[(122, 180, 99), (204, 286, 105), (386, 482, 107), (300, 502, 163), (530, 572, 186), (548, 630, 73), (548, 630, 115), (206, 280, 35)],
        nap=(200, 312, 246), special=("KEYS", 372, 440, 163),
        things=[("PLANT", 126, 99), ("TROPHY", 156, 99), ("RADIO", 254, 105), ("GLOBE", 392, 107), ("CACTUS", 418, 107), ("PHOTO", 456, 107), ("SCREEN", 322, 163), ("PENS", 450, 163), ("MUG", 474, 163),
                ("WORLD", 582, 73), ("CLOCK", 606, 73), ("BOTTLE", 552, 115), ("GLASS", 574, 115), ("DOG", 214, 35), ("VASE", 250, 35)],
        tasks=[("SPECIAL", 1, "Send a very important e-mail"), ("THING", "SCREEN", "Off with the computer"), ("BREAK", 10, "Break ten things"), ("ZOOM", 4, "Four in one zoomies"), ("FED", 2, "Be fed. It's been minutes.")])


# ---- the sitting room again, in December ----
def tree():
    p, lamps, d = sitting()
    m, _ = p, 0
    p.box(204, 60, 14, 0, 0, 0)
    for x in range(8, W, 16):                   # paper chains along the rail
        y = 24 + int(9 * abs(math.sin(x / 52 * math.pi / 1.6)))
        c = (0xd83c44, 0x3c9c58, 0xf0c040)[x // 16 % 3]
        p.oval(x - 8, y, 13, 9, c), p.oval(x - 5, y + 2, 7, 5, 0x2f7a74, -1.5)
    for q in (268, 300, 330, 352):              # stockings
        p.box(q, 146, 8, 13, 0xd83c44, 0), p.oval(q, 154, 13, 8, 0xd83c44, -.3), p.box(q - 1, 144, 10, 4, 0xfdfdf8, 0), p.lit(q + 6, 148, 2, 8, -1.2)
    lamps.append((p.field(166, 150, 130, 1, 1.1), 0xffc070))
    # the tree, where the bookcase was
    q = Scene(W, H)
    q.box(0, 0, W, H, 0x2f7a74, 0)
    for x in range(-8, W, 24):
        for k, y in enumerate(range(4, 236, 26)):
            a = x + (12 if k & 1 else 0)
            for i, j in ((0, 0), (0, 1), (0, 2), (0, 3), (0, 4), (0, 5), (-1, 1), (-2, 0), (-3, -1), (1, 1), (2, 0), (3, -1), (-1, 3), (-2, 2), (1, 3), (2, 2), (0, -1), (0, -2)):
                if 0 <= a + i < W:
                    q.s[y + j, a + i] += .9
    skirting(q, 222)
    for z in ("c", "s", "g"):
        getattr(p, z)[46:222, 112:230] = getattr(q, z)[46:222, 112:230]
    boards(q, 222, 0xa8683c)
    for z in ("c", "s", "g"):
        getattr(p, z)[222:234, 112:230] = getattr(q, z)[222:234, 112:230]
    p.cast(130, 232, 84, 5, -2.4)
    p.wood(164, 200, 14, 24, WALNUT, -.6, False), p.poly([(148, 212), (194, 212), (188, 236), (154, 236)], 0xc84048, 0), p.box(146, 210, 50, 5, BRASS, .4), p.lit(180, 216, 10, 20, -1.2)
    r = random.Random(5)
    for k, (y, h, w) in enumerate(((158, 50, 104), (116, 54, 84), (78, 50, 62), (48, 40, 38))):
        pts = [(171, y - 12)]
        for i in range(9):
            a = 171 + w / 2 * (1 - i / 4)
            pts.append((a, y + h - 8 + (4 if i & 1 else 0) - abs(i - 4) * 1.4)), pts.append((a - w / 18, y + h - 2 - abs(i - 4) * 1.4))
        p.poly(pts, 0x2c8048, -.5 + k * .25)
        for _ in range(60):
            t = r.random()
            j, u = y + h * t, (r.random() - .5) * w * .8 * t
            p.line([(171 + u, j), (171 + u + (2 if u > 0 else -2), j + 4)], 0x2c8048, r.choice((-1.4, 1, 1.4, -.8)))
        p.lit(171 - w // 2, y + h - 8, w, 0, 0)
    for k in range(34):                         # lights
        t = k / 34
        y = 66 + 138 * t
        x = 171 + math.sin(k * 1.35) * (10 + 38 * t)
        p.box(round(x), round(y), 2, 3, (0xffd860, 0xff6858, 0x70d8ff, 0x90f080)[k % 4], 0, 1)
    for a, b, c, w, h in ((112, 226, 0x4878d0, 26, 16), (204, 222, 0xf0c040, 22, 20), (186, 232, 0xd83c78, 20, 11)):
        p.panel(a, b, w, h, c, 0), p.box(a + w // 2 - 1, b, 3, h, 0xfdf6e8), p.box(a, b + h // 2 - 1, w, 2, 0xfdf6e8), p.oval(a + w // 2 - 5, b - 4, 5, 4, 0xfdf6e8), p.oval(a + w // 2 + 1, b - 4, 5, 4, 0xfdf6e8)
    d.update(name="The Tree", crisps=(612, 246), box=236, special=("SHAKE", 120, 222, 246), nap=(424, 520, 203),
             ledges=[(146, 196, 90), (136, 206, 128), (124, 218, 168)] + d["ledges"][1:],
             things=[("STAR", 161, 47), ("BAUBLE", 148, 90), ("BLUE", 178, 90), ("BLUE", 138, 128), ("BAUBLE", 164, 128), ("BLUE", 190, 128), ("BAUBLE", 126, 168), ("BLUE", 152, 168), ("BAUBLE", 202, 168)] + d["things"][2:],
             tasks=[("THING", "STAR", "The star. You know you want to."), ("SPECIAL", 1, "Shake the tree till it stops"), ("BREAK", 14, "Break fourteen things"), ("CHAIN", 4, "Four in a row, festively"), ("DOT", 3, "Catch the red dot three times")])
    d["ledges"].append((161, 181, 47))
    return p, lamps, d


# ---- upstairs: a slice of the bedroom, where all this is not being heard ----
UH = 92


def upstairs():
    p = Scene(W, UH)
    wall = 0x54588c
    p.box(0, 0, W, UH, wall, 0)
    for x in range(0, W, 16):
        p.lit(x, 0, 8, 80, .6)
    p.slope(0, 0, W, 18, -2, 0)
    p.box(0, 70, W, 9, 0xe6d8c0, -.4), p.lit(0, 70, W, 1, 1.4), p.lit(0, 73, W, 1, -1.2)
    p.box(0, 79, W, 5, 0xa8683c, 0), p.lit(0, 79, W, 1, 1.2)
    p.box(0, 84, W, 8, 0x5a4438, -1), p.lit(0, 84, W, 1, -2), p.lit(0, 91, W, 1, -3)     # the joists
    for x in range(10, W, 46):
        p.box(x, 85, 14, 6, 0xb08050, -1), p.lit(x, 85, 14, 1, 1)
    door(p, 26, 14, 44, 65)
    p.wood(118, 42, 34, 37, WALNUT, 0), p.wood(114, 38, 42, 5, WALNUT, 1)       # by the bed
    for y in (46, 62):
        p.wood(121, y, 28, 14, WALNUT, .6), p.oval(133, y + 5, 4, 4, BRASS)
    p.wood(160, 22, 9, 57, WALNUT, .3, False), p.wood(300, 44, 8, 35, WALNUT, .3, False), p.oval(159, 17, 11, 9, BRASS, 0)     # the bed
    p.box(169, 60, 131, 12, 0xf4ecdc, -.6), p.box(166, 70, 138, 5, WALNUT, -.4)
    p.round(170, 46, 40, 15, 6, 0xffffff, 0), p.lit(174, 58, 32, 2, -1.2), p.lit(174, 47, 30, 1, 1)
    p.oval(320, 72, 20, 8, 0xe07898), p.oval(334, 72, 20, 8, 0xe07898, -.6), p.oval(334, 71, 7, 5, 0xfff0f4), p.oval(347, 71, 7, 5, 0xfff0f4)    # slippers, ready
    window(p, 384, 14, 56, 40)
    moon(p, 398, 24, 5)
    p.box(410, 14, 4, 40, 0xe8dcc8, 0), p.lit(413, 14, 1, 40, -2)
    frame(p, 222, 12, 34, 24), p.box(226, 16, 26, 16, 0x6aa8d0), p.box(226, 26, 26, 6, 0x4c8c58), p.poly([(230, 26), (238, 19), (246, 26)], 0xd8d4e4)
    p.wood(470, 30, 60, 49, OAK, 0, False)       # drawers
    for y in (34, 49, 64):
        p.wood(473, y, 54, 13, OAK, .7), p.oval(484, y + 5, 4, 4, BRASS), p.oval(512, y + 5, 4, 4, BRASS)
    lamps = [(p.field(134, 30, 190, 1.2, .8), 0xffd890), (p.beam([(386, 56), (440, 56), (400, 84), (330, 84)], .3) + p.field(412, 34, 110, 1, 1.6) * .4, 0x7c90e8)]
    return p, lamps


ROOMS = [("sitting", sitting), ("kitchen", kitchen), ("bathroom", bathroom), ("study", study), ("tree", tree)]

if __name__ == "__main__":
    import things
    size = {n: (w, h, d) for n, w, h, d, *_ in things.THINGS}
    out = []
    for n, f in ROOMS:
        if len(sys.argv) < 4 or n in sys.argv[3:]:
            p, lamps, d = f()
            a = p.night(lamps)
            for t, x, y in d["things"]:
                w, h, draw = size[t]
                q = things.thing(w, h, draw)
                a[y - h - 1:y + 1, x - 1:x + w + 1][q.a] = q.day()[q.a] * .8
            for x0, x1, y in d["ledges"] if "--ledges" in sys.argv else []:
                a[y, x0:x1] = (255, 0, 255)
            out.append(a)
    im = Image.fromarray(np.vstack(out).clip(0, 255).astype(np.uint8))
    im.resize((im.width * 2, im.height * 2), 0).save(sys.argv[2])
