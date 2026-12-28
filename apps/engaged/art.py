"""Engaged Tone's pictures (original): a desk with a modem on it, and what the
internet looked like, dot by dot. "python3 art.py FILE HEADER" writes the file
the program carries and its art.gen.h."""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
from pen import Pen, bundle, cv, font, rgb  # noqa: E402

INK = 0x201830
SW, SH = 384, 240
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
CAT, SHINE, EYE = 0x282434, 0x4a4660, 0xf0e050


def ramp(p, x0, y0, x1, y1, a, b, n=6):
    cols = [cv(a, b, i / (n - 1)) for i in range(n)]
    ys, xs = np.mgrid[y0:y1, x0:x1]
    v = np.clip(np.floor((ys - y0) / max(y1 - y0 - 1, 1) * (n - 1) + BAYER[ys % 4, xs % 4]), 0, n - 1).astype(int)
    p.a[y0:y1, x0:x1, :3] = np.array([rgb(c) for c in cols], np.uint8)[v]
    p.a[y0:y1, x0:x1, 3] = 255


def paste(p, q, x, y):
    h, w = q.a.shape[:2]
    m = q.a[:, :, 3] > 0
    p.a[y:y + h, x:x + w][m] = q.a[m]


def edwin_sits(k):
    p = Pen(56, 50)
    p.line(CAT, [(38, 45), (49, 44 - k * 2), (51, 34 - k * 4), (46, 28 - k * 6)] if k else [(38, 45), (49, 46), (53, 40), (50, 33)], 5, 3.4)
    p.ball(CAT, 27, 38, 13, 11)
    p.ball(CAT, 25, 29, 9, 11)
    p.poly(CAT, [(12, 15), (13, 3), (21, 9)]), p.poly(CAT, [(37, 15), (36, 3), (28, 9)])
    p.poly(0xe890a0, [(14, 11), (14.6, 6), (18, 9)]), p.poly(0xe890a0, [(35, 11), (34.4, 6), (31, 9)])
    p.ball(CAT, 24.5, 17, 12.4, 10)
    p.ball(SHINE, 20, 11, 5, 2, over=True)
    for q in (-1, 1):
        p.ball(EYE, 24.5 + q * 5.4, 16.6, 3.1, 3.3)
        p.ball(0x181020, 24.5 + q * 5.4 + (1 if k else 0), 16.8, 1.1, 2.7)
    p.ball(0xe890a0, 24.5, 21, 1.4, 1)
    p.line(0xd8d8e8, [(14, 21), (7, 19.6)], .9), p.line(0xd8d8e8, [(35, 21), (42, 19.6)], .9)
    p.ball(0xffffff, 24.5, 30, 3.6, 4.2)
    p.ball(0xffffff, 20, 47.6, 3.4, 2), p.ball(0xffffff, 29, 47.6, 3.4, 2)
    p.outline(0x100c20)
    p.a[-1:, :] = 0
    return p


def edwin():
    """the photograph he has of himself: rather close"""
    p = Pen(132, 92)
    ramp(p, 0, 0, 132, 92, 0x70b0e8, 0xe8d0f0, 7)
    p.box(0x68a050, 0, 74, 132, 18), p.box(0x88c060, 0, 74, 132, 2)
    for x, y in ((12, 82), (24, 87), (112, 84), (122, 80)):
        for a in range(5):
            p.ball(0xffffff, x + 3 * math.cos(a * 1.257), y + 3 * math.sin(a * 1.257), 1.7)
        p.ball(0xf8c030, x, y, 1.4)
    p.ball(CAT, 66, 92, 40, 30)
    p.poly(CAT, [(32, 40), (30, 6), (56, 20)]), p.poly(CAT, [(100, 40), (102, 6), (76, 20)])
    p.poly(0xe890a0, [(37, 30), (35, 13), (48, 21)]), p.poly(0xe890a0, [(95, 30), (97, 13), (84, 21)])
    p.ball(CAT, 66, 44, 36, 29)
    p.ball(SHINE, 54, 25, 15, 5, over=True), p.ball(SHINE, 34, 74, 6, 12, over=True)
    for q in (-1, 1):
        x = 66 + q * 15.5
        p.ball(EYE, x, 42, 9.4, 9.8), p.ball(0xfff8a0, x, 37, 6, 3, over=[EYE]), p.ball(0x181020, x - q * 2, 42.5, 3, 8.4), p.ball(0xffffff, x - q * 2 - 3, 37.4, 2)
        for k in (-1, 0, 1):
            p.line(0xe8e8f4, [(66 + q * 14, 57 + k * 3), (66 + q * 46, 55 + k * 8)], 1)
    p.poly(0xe890a0, [(61.6, 53), (70.4, 53), (66, 57.6)])
    p.line(0xe8e8f4, [(66, 58), (64.6, 62), (60, 62.6)], 1.2), p.line(0xe8e8f4, [(66, 58), (67.4, 62), (72, 62.6)], 1.2)
    p.ball(0xffffff, 66, 83, 11, 9), p.ball(0xd8d8ec, 69, 87, 7, 5, over=[0xffffff])
    return p


def lorry():
    p = Pen(140, 74)
    ramp(p, 0, 0, 140, 50, 0x90a8b8, 0xd8e0e0, 5)
    p.box(0x608050, 0, 42, 140, 10), p.box(0x505058, 0, 52, 140, 22), p.box(0x707078, 0, 52, 140, 2)
    for x in range(4, 140, 26):
        p.box(0xe8e8e0, x, 66, 14, 2)
    p.box(INK, 20, 13, 84, 42), p.box(0xd83830, 21, 14, 82, 38), p.box(0xf06858, 21, 14, 82, 3), p.box(0xf8e8c0, 21, 27, 82, 11)
    p.box(0x303040, 21, 52, 110, 4)
    p.poly(INK, [(104, 55), (104, 20), (120, 20), (130, 36), (131, 55)]), p.poly(0x3068c0, [(106, 53), (106, 22), (119, 22), (128, 37), (129, 53)])
    p.poly(0xb8e8f8, [(110, 36), (110, 25), (118, 25), (124, 36)])
    p.box(0xffffa0, 126, 44, 4, 4), p.box(0x1840a0, 106, 47, 24, 1)
    for x in (32, 46, 90, 118):
        p.ball(INK, x, 57, 7), p.ball(0x909098, x, 57, 3.4), p.ball(INK, x, 57, 1)
    a = p.a.astype(int)                         # a photograph out of a moving car
    p.a[:, 1:, :3] = ((a[:, 1:] * 2 + a[:, :-1]) // 3)[:, :, :3]
    return quiet(p, 60)


def quiet(p, n):
    im = Image.fromarray(p.a[:, :, :3], "RGB").quantize(n, method=Image.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    see = p.a[:, :, 3] > 0
    p.a[see, :3] = np.asarray(im)[see]
    return p


def saucer():
    p = Pen(140, 84)
    ramp(p, 0, 0, 140, 84, 0x101838, 0x384870, 7)
    rs = np.random.RandomState(5)
    for _ in range(40):
        p.put(0xc0c8e8, (rs.randint(140), rs.randint(60)))
    p.poly(0x101020, [(0, 84), (0, 66), (24, 58), (46, 68), (80, 64), (110, 70), (140, 60), (140, 84)])
    p.poly(0x181828, [(98, 84), (98, 60), (112, 50), (126, 60), (126, 84)]), p.box(0xf8d870, 108, 64, 7, 7)
    p.poly(0x687858, [(56, 36), (84, 36), (100, 70), (40, 70)])
    p.ball(0xb8c0d0, 70, 20, 12, 10), p.ball(0xe8f0ff, 66, 16, 5, 4)
    p.ball(0x7880a0, 70, 28, 34, 8), p.ball(0xa8b0c8, 70, 26, 32, 5)
    for k in range(-3, 4):
        p.ball((0xffe060, 0xff7060, 0x70ff90)[k % 3], 70 + k * 9, 30 - abs(k) * .7, 1.8)
    im = Image.fromarray(p.a[:, :, :3], "RGB").resize((70, 42), Image.BOX).resize((140, 84), Image.BILINEAR)
    b = np.asarray(im).astype(int) + rs.randint(-9, 10, (84, 140, 1))
    p.a[:, :, :3] = np.clip(b, 0, 255)
    return quiet(p, 40)


def shed():
    p = Pen(110, 78)
    ramp(p, 0, 0, 110, 60, 0x88c0f0, 0xe0f0f8, 5)
    p.box(0x58a048, 0, 60, 110, 18), p.box(0x78c058, 0, 60, 110, 2)
    p.box(INK, 25, 28, 60, 42), p.box(0xa87040, 26, 29, 58, 40)
    for x in range(32, 84, 7):
        p.box(0x885830, x, 29, 1, 40)
    p.poly(INK, [(18, 31), (55, 7), (92, 31), (88, 34), (55, 13), (22, 34)]), p.poly(0x707888, [(20, 30.5), (55, 8.6), (90, 30.5), (87.6, 32), (55, 11.6), (22.4, 32)])
    p.poly(0xb87c48, [(28, 30), (55, 13), (82, 30)])
    p.box(INK, 36, 40, 17, 29), p.box(0x704820, 37, 41, 15, 28), p.ball(0xf8d040, 49.5, 56, 1.3)
    p.box(INK, 60, 40, 18, 15), p.box(0xa8e0f0, 61, 41, 16, 13), p.box(0xffffff, 68, 41, 1, 13), p.box(0xffffff, 61, 47, 16, 1)
    p.ball(CAT, 73, 51, 3.4, 3.4), p.poly(CAT, [(70, 49.6), (70, 45.6), (72.6, 48)]), p.poly(CAT, [(76, 49.6), (76, 45.6), (73.4, 48)]), p.put(EYE, (72, 51), (74, 51))
    for x in (8, 14, 96, 102):
        p.line(0x387830, [(x, 66), (x, 56)], 1), p.ball((0xf05060, 0xf8d040)[x // 6 % 2], x, 54, 3), p.ball(0xffffff, x, 54, 1)
    return p


def gerbil(k):
    p = Pen(34, 40)
    F, L, D = 0xc88848, 0xf8e0b8, 0x704020
    p.line(D, [(22, 33), (30, 32 - 4 * k), (31, 22 + 4 * k)], 2)
    a = 6 if k else -2
    p.line(F, [(10, 23), (4, 20 - a), (3, 14 + a)], 3.4), p.line(F, [(24, 23), (30, 20 + a), (31, 16 - a)], 3.4)
    p.ball(F, 17, 27, 8.4, 9), p.ball(L, 17, 28.6, 5, 6.6)
    p.ball(F, 9.6, 6, 4, 4.6), p.ball(F, 24.4, 6, 4, 4.6), p.ball(0xf0a0a0, 9.6, 6.4, 2.1, 2.7), p.ball(0xf0a0a0, 24.4, 6.4, 2.1, 2.7)
    p.ball(F, 17, 12.6, 8.8, 7.8), p.ball(L, 17, 16.4, 5, 3.6)
    p.ball(0x201020, 13, 11.4, 1.7, 2), p.ball(0x201020, 21, 11.4, 1.7, 2), p.put(0xffffff, (12, 10), (20, 10))
    p.ball(0xe06880, 17, 14.6, 1.4, 1), p.box(0xffffff, 16, 18, 2, 2)
    p.ball(L, 12 - 2 * k, 36.6 - 2 * k, 4, 2.2), p.ball(L, 22 + 2 * (1 - k), 36.6 - 2 * (1 - k), 4, 2.2)
    p.outline(INK)
    return p


def dig(k):
    p = Pen(56, 50)
    p.poly(INK, [(28, 0), (56, 28), (28, 50), (0, 28)]), p.poly(0xf8c820, [(28, 2.4), (53, 28), (28, 47.6), (3, 28)])
    p.poly(INK, [(28, 5), (49, 28), (28, 44.6), (7, 28)]), p.poly(0xf8c820, [(28, 6.6), (47.2, 28), (28, 43), (8.8, 28)])
    p.ball(INK, 24, 15, 3.4), p.line(INK, [(24, 20), (21, 28), (16, 36)], 4), p.line(INK, [(21, 28), (27, 32), (27, 37)], 3.4)
    p.line(INK, [(24, 20), (30, 24 + 3 * k), (34, 25 + 4 * k)], 2.8), p.line(INK, [(27, 19 + 4 * k), (38, 32 + 3 * k)], 1.8), p.poly(INK, [(36, 32 + 3 * k), (41, 31 + 3 * k), (41, 36 + 3 * k)])
    p.poly(INK, [(33, 39), (39, 34), (44, 33)])
    return p


def globe(k):
    n = 44
    p = Pen(n, n)
    ys, xs = np.mgrid[0:n, 0:n]
    x, y = (xs - 21.5) / 20, (ys - 21.5) / 20
    r = np.hypot(x, y)
    z = np.sqrt(np.clip(1 - r * r, 0, 1))
    lon = np.arctan2(x, z) + k * math.tau / 18
    land = np.sin(lon * 3 + 1) + .7 * np.sin(y * 5 + lon * 3) + .5 * np.cos(y * 9) > .55
    v = np.clip((.35 + .75 * z - .3 * x - .2 * y) * 4 + BAYER[ys % 4, xs % 4] * .9, 0, 4).astype(int)
    sea, soil = [cv(0x102060, 0x60b8ff, i / 4) for i in range(5)], [cv(0x184020, 0x90e060, i / 4) for i in range(5)]
    for yy, xx in zip(*np.nonzero(r < 1)):
        p.put((soil if land[yy, xx] else sea)[v[yy, xx]], (xx, yy))
    p.outline(INK)
    return p


def post(big):
    w, h = (64, 44) if big else (20, 14)
    p = Pen(w, h)
    p.box(INK, 0, 0, w, h), p.box(0xfffff0, 1, 1, w - 2, h - 2)
    t = 2 if big else 1.2
    p.line(0x8080a0, [(1, h - 2), (w * .4, h * .48)], t * .8), p.line(0x8080a0, [(w - 1, h - 2), (w * .6, h * .48)], t * .8)
    p.poly(0xe0e0e8, [(1, 1), (w - 1, 1), (w / 2, h * .62)]), p.line(INK, [(1, 1), (w * .25, h * .32), (w / 2, h * .62)], t * .7), p.line(INK, [(w - 1, 1), (w * .75, h * .32), (w / 2, h * .62)], t * .7)
    p.ball(0xd83040, w / 2, h * .6, w * .1)
    return p


def pigeon(k):
    p = Pen(28, 22)
    G, L = 0xc0c8d8, 0x8890a8
    p.poly(L, [(2, 12), (0, 8), (9, 11)])
    p.ball(G, 13, 13, 8, 4.6, -8), p.ball(0x60a890, 20, 9.6, 3.2, 3.4), p.ball(0x7080a0, 21, 6.6, 3.2, 3)
    p.poly(0xf8b040, [(23.6, 6), (27.6, 7.4), (23.6, 8.6)]), p.put(0xff6030, (22, 6))
    tip = ((11, 0), (6, 4), (6, 18), (9, 21))[k]
    p.poly(0xf0f4ff, [(9, 12), (17, 12), tip]), p.poly(L, [(9, 12), (11, 12), tip])
    p.box(0xffffff, 18, 13, 6, 4), p.box(0xe04848, 20, 14, 2, 2)
    return p


def new(k):
    p = Pen(30, 13)
    c = 0xe82020 if k else 0xf8e020
    for x in range(1, 29, 4):
        p.ball(c, x + 1, 6.5, 3, 6.4)
    q = 0xffffff if k else 0xc01010
    for a, b in (((5, 9), (5, 3)), ((5, 3), (10, 9)), ((10, 9), (10, 3)), ((13, 3), (13, 9)), ((13, 3), (17, 3)), ((13, 6), (16, 6)), ((13, 9), (17, 9)), ((19, 3), (20.6, 9)), ((20.6, 9), (22, 5)), ((22, 5), (23.6, 9)), ((23.6, 9), (25, 3))):
        p.line(q, [a, b], 1.4)
    return p


def fire(k):
    p = Pen(16, 18)
    for x, h in ((3, (12, 7, 10)[k]), (8, (8, 14, 9)[k]), (13, (11, 9, 15)[k])):
        p.poly(0xe83010, [(x - 4, 18), (x, 17 - h), (x + 4, 18)]), p.poly(0xf89020, [(x - 2.8, 18), (x, 20 - h), (x + 2.8, 18)]), p.poly(0xfff070, [(x - 1.4, 18), (x, 18 - h * .4), (x + 1.4, 18)])
    return p


def tile(k):
    p = Pen(32, 32)
    if k == 0:                                  # space
        p.box(0x000008, 0, 0, 32, 32)
        p.put(0xffffff, (4, 5), (20, 11), (12, 25)), p.put(0x8890c8, (28, 3), (9, 15), (25, 22), (17, 29))
        p.put(0xffffa0, (26, 28), (25, 28), (27, 28), (26, 27), (26, 29))
    elif k == 1:                                # paws
        p.box(0x203070, 0, 0, 32, 32)
        for x, y in ((8, 9), (24, 25)):
            p.ball(0x304488, x, y + 2, 3.6, 3)
            for q in (-4, -1.4, 1.4, 4):
                p.ball(0x304488, x + q, y - 3 + abs(q) * .5, 1.5)
    elif k == 2:                                # teal, like everything was
        p.box(0x006868, 0, 0, 32, 32)
        for y in range(0, 32, 8):
            p.box(0x005858, 0, y, 32, 1), p.box(0x007878, 0, y + 1, 32, 1), p.box(0x005858, y % 16, y, 1, 8), p.box(0x005858, 16 + y % 16, y, 1, 8)
    else:                                       # metal, with bolts
        p.box(0xc0c0c0, 0, 0, 32, 32)
        for x, y in ((4, 4), (20, 4), (12, 20), (28, 20)):
            p.ball(0xb0b0b0, x, y, 3, 1.4, 40), p.ball(0xd0d0d0, x, y + 8, 3, 1.4, -40)
    return p


def phone():
    p = Pen(66, 60)
    p.poly(0xd84048, [(10, 58), (14, 32), (52, 32), (56, 58)]), p.poly(0xf07070, [(14, 34), (15, 32), (51, 32), (52, 34)])
    p.ball(0xfff4e0, 33, 46, 11, 9.4)
    for a in range(9):
        p.ball(0x703038, 33 + 8 * math.cos(a * .62 - .6), 46 + 6.8 * math.sin(a * .62 - .6), 1.5)
    p.ball(0xd84048, 33, 46, 3.4, 3)
    p.line(0x902830, [(14, 52), (4, 50), (4, 40), (8, 34), (3, 28), (8, 22)], 1.8)
    p.line(0xd84048, [(10, 20), (22, 7), (42, 4), (56, 10)], 6), p.ball(0xd84048, 10, 21, 7, 6, -40), p.ball(0xd84048, 57, 12, 7, 6, 40)
    p.line(0xf07070, [(14, 15), (24, 5.6), (42, 2.6)], 1.4, over=True)
    p.outline(INK)
    return p


def desk():
    p = Pen(SW, SH)
    ramp(p, 0, 0, SW, 180, 0x384878, 0x5870a0, 5)       # a bedroom, 1997
    for y in range(6, 180, 24):
        for x in range(4 + y // 24 % 2 * 14, SW, 28):
            p.ball(0x6880b0, x, y, 2), p.put(0xa0b4d8, (x, y))
    # a poster
    p.box(INK, 126, 38, 58, 78), p.box(0xf8d848, 128, 40, 54, 74)
    paste(p, gerbil(0), 138, 52)
    p.box(0xd03058, 128, 97, 54, 17), p.box(0xffffff, 136, 102, 38, 2), p.box(0xffffff, 142, 107, 26, 2)
    for x, y in ((128, 40), (178, 40)):
        p.box(0xe8e8d0, x - 2, y - 2, 7, 5)
    # the desk
    ramp(p, 0, 178, SW, SH, 0xb87c48, 0x885028, 5)
    p.box(0xe0a868, 0, 178, SW, 2), p.box(0x603818, 0, 214, SW, 2)
    for x, y, w in ((10, 208, 40), (120, 211, 60), (60, 224, 90), (0, 231, 30), (150, 234, 60)):
        p.box(0x9c6030, x, y, w, 1)
    # the computer
    B, Bl, Bd = 0xe0d4b0, 0xf8f0d8, 0xa89870
    p.box(INK, 17, 91, 98, 78), p.box(B, 18, 92, 96, 76), p.box(Bl, 18, 92, 96, 3), p.box(Bd, 111, 95, 3, 73), p.box(Bd, 18, 165, 96, 3)
    p.box(INK, 26, 99, 80, 56), p.box(0x103828, 27, 100, 78, 54)
    for y in range(101, 154, 2):
        p.box(0x184830, 27, y, 78, 1)
    p.poly(0x205838, [(27, 100), (52, 100), (34, 154), (27, 154)])
    p.box(0x50e080, 96, 159, 5, 3), p.box(Bd, 26, 159, 26, 3)
    p.poly(INK, [(42, 169), (90, 169), (98, 180), (34, 180)]), p.poly(Bd, [(43, 169), (89, 169), (96, 179), (36, 179)])
    # the modem
    p.box(INK, 39, 183, 78, 22), p.box(B, 40, 184, 76, 20), p.box(Bl, 40, 184, 76, 2), p.box(0x302828, 44, 190, 64, 9)
    p.box(Bd, 40, 202, 76, 2)
    p.line(0x303040, [(116, 196), (122, 202), (130, 200)], 1.8)
    # the telephone
    p.poly(INK, [(127, 207), (132, 187), (174, 187), (179, 207)]), p.poly(0xd84048, [(129, 206), (133, 188), (173, 188), (177, 206)])
    p.ball(0xfff4e0, 153, 197, 9, 7)
    for a in range(8):
        p.put(0x703038, (153 + 6.4 * math.cos(a * .7), 197 + 5 * math.sin(a * .7)))
    p.ball(0xd84048, 153, 197, 3, 2.4)
    p.line(INK, [(131, 186), (142, 180), (164, 180), (175, 186)], 8), p.line(0xd84048, [(131, 186), (142, 180), (164, 180), (175, 186)], 6), p.line(0xf07070, [(133, 183), (143, 178.4), (163, 178.4)], 1.4, over=[0xd84048])
    # tea
    p.box(INK, 11, 186, 19, 20), p.box(0x50a8e0, 12, 187, 17, 18), p.box(0x90d0f8, 13, 187, 2, 18), p.ball(0x704020, 20.5, 187.6, 7.6, 2), p.box(0xf8f8ff, 12, 194, 17, 3)
    p.line(INK, [(12, 190), (6, 191), (6, 200), (12, 201)], 2.4)
    return p


def every():
    return [("DESK", [desk().a]), ("EDSIT", [edwin_sits(k).a for k in (0, 1)]), ("EDWIN", [edwin().a]), ("LORRY", [lorry().a]), ("SAUCER", [saucer().a]), ("SHED", [shed().a]), ("GERBIL", [gerbil(k).a for k in (0, 1)]),
            ("DIG", [dig(k).a for k in (0, 1)]), ("GLOBE", [globe(k).a for k in range(6)]), ("POST", [post(True).a]), ("POSTBIT", [post(False).a]), ("PIGEON", [pigeon(k).a for k in range(4)]),
            ("NEW", [new(k).a for k in (0, 1)]), ("FIRE", [fire(k).a for k in range(3)]), ("TILE", [tile(k).a for k in range(4)]), ("PHONE", [phone().a]), ("FONT", font(True))]


def blob():
    return bundle(every())


if __name__ == "__main__":
    data, names = blob()
    open(sys.argv[1], "wb").write(data)
    if len(sys.argv) > 2:
        open(sys.argv[2], "w").write("/* Made by apps/engaged/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % n for n in names) + ", P_COUNT = %d };\n" % struct.unpack(">I", data[:4])[0])
    print("engaged art: %d KB" % (len(data) // 1024))
