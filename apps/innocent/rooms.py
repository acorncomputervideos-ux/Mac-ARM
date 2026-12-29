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
    stand = [(120, 220, 74), (252, 372, 134), (414, 526, 128), (552, 630, 104), (562, 624, 62), (418, 526, 203), (560, 630, 188), (410, 534, 172)]
    return p, lamps, stand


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


ROOMS = [("sitting", sitting)]

if __name__ == "__main__":
    which = sys.argv[3] if len(sys.argv) > 3 else "sitting"
    p, lamps, stand = dict(ROOMS)[which]()
    a = np.vstack([p.night(lamps), p.day()]).astype(np.uint8)
    im = Image.fromarray(a)
    im.resize((im.width * 3, im.height * 3), 0).save(sys.argv[2])
