"""Where Square Go is settled (original): eight back walls, 442 x 190, and the
eight floors under them, 516 x 56, which game.h slides row by row."""
import math

import numpy as np
from PIL import Image

from fighters import INK, Fast, limb, shades
from pen import cv, font, rgb

BW, BH, FLW, FLH = 442, 190, 516, 56
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
FONT = font(True)


def ramp(p, x0, y0, x1, y1, cols):
    ys, xs = np.mgrid[y0:y1, x0:x1]
    t = (ys - y0) / max(y1 - y0 - 1, 1) * (len(cols) - 1)
    v = np.clip(np.floor(t + BAYER[ys % 4, xs % 4]), 0, len(cols) - 1).astype(int)
    p.a[y0:y1, x0:x1, :3] = np.array([rgb(c) for c in cols], np.uint8)[v]
    p.a[y0:y1, x0:x1, 3] = 255


def between(a, b, n):
    return [cv(a, b, i / (n - 1)) for i in range(n)]


def few(p, n):
    see = p.a[:, :, 3] > 0
    im = Image.fromarray(p.a[:, :, :3], "RGB").quantize(n, method=Image.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    p.a[see, :3] = np.asarray(im)[see]
    return p


def wide(s):
    return sum(FONT[ord(c) - 32].shape[1] for c in s)


def say(p, x, y, s, c, z=1):
    for ch in s:
        g = FONT[ord(ch) - 32]
        for gy, gx in zip(*np.nonzero(g[:, :, 3])):
            p.box(c, x + gx * z, y + gy * z, z, z)
        x += g.shape[1] * z


def sign(p, x, y, s, paint, ink, edge=INK):
    w = wide(s) + 10
    p.box(edge, x, y, w, 18), p.box(paint, x + 1, y + 1, w - 2, 16), p.box(cv(paint, 0xffffff, .4), x + 1, y + 1, w - 2, 1)
    say(p, x + 5, y + 2, s, ink)


def solid(p, c, x, y, w, h, edge=True):
    """a thing with a light side and a dark one"""
    if edge:
        p.box(INK, x - 1, y - 1, w + 2, h + 2)
    p.box(c, x, y, w, h)
    p.box(cv(c, 0xffffff, .3), x, y, w, 1), p.box(cv(c, 0xffffff, .16), x, y, 1, h)
    p.box(cv(c, INK, .3), x, y + h - 1, w, 1), p.box(cv(c, INK, .3), x + w - 1, y, 1, h)


def bunting(p, x0, x1, y, sag, n):
    pts = [(x0 + (x1 - x0) * i / 20, y + sag * (1 - (i / 10 - 1) ** 2)) for i in range(21)]
    p.line(INK, pts, 1.2)
    for i in range(n):
        t = (i + .5) / n
        x, yy = x0 + (x1 - x0) * t, y + sag * (1 - (t * 2 - 1) ** 2)
        c = (0xe84858, 0xf8d040, 0x4890e0, 0xf8f8ff, 0x58b868)[i % 5]
        p.poly(INK, [(x - 6, yy), (x + 6, yy), (x, yy + 13)]), p.poly(c, [(x - 4.6, yy + .8), (x + 4.6, yy + .8), (x, yy + 11)])
        p.poly(cv(c, INK, .25), [(x, yy + .8), (x + 4.6, yy + .8), (x, yy + 11)])


def cloud(p, x, y, k, c=0xffffff, lo=0xc8dcf4):
    for a, b, r in ((-14, 0, 8), (0, -5, 12), (13, 0, 9), (24, 3, 6), (-24, 3, 5)):
        p.ball(lo, x + a * k, y + b * k + 2, r * k)
    for a, b, r in ((-14, 0, 8), (0, -5, 12), (13, 0, 9), (24, 3, 6), (-24, 3, 5)):
        p.ball(c, x + a * k, y + b * k, r * k)


def tree(p, x, y, r, c, rs):
    p.line(INK, [(x, y), (x + 1, y - r * 1.6)], r * .36 + 2), p.line(0x6c4830, [(x, y), (x + 1, y - r * 1.6)], r * .36)
    bits = [(x + rs.uniform(-.8, .8) * r, y - r * 2 + rs.uniform(-.8, .6) * r, r * rs.uniform(.5, .75)) for _ in range(9)]
    for g, cc in ((1.4, INK), (0, cv(c, INK, .35))):
        for a, b, q in bits:
            p.ball(cc, a, b, q + g)
    for a, b, q in bits:
        p.ball(c, a - 1, b - 2, q * .8)
    for a, b, q in bits[::2]:
        p.ball(cv(c, 0xf8f8a0, .35), a - 2, b - q * .45, q * .35, q * .22)


def windows(p, x, y, w, h, glass, frame, nx=2, ny=3):
    p.box(INK, x - 2, y - 2, w + 4, h + 4), p.box(frame, x - 1, y - 1, w + 2, h + 2)
    ramp(p, x, y, x + w, y + h, glass)
    p.poly(cv(glass[0], 0xffffff, .5), [(x + w * .5, y), (x + w * .75, y), (x + w * .2, y + h), (x, y + h), (x, y + h * .8)])
    for i in range(1, nx):
        p.box(frame, x + w * i // nx, y, 1, h)
    for i in range(1, ny):
        p.box(frame, x, y + h * i // ny, w, 1)
    p.box(cv(frame, INK, .3), x - 3, y + h + 1, w + 6, 2)


def brickwork(p, x, y, w, h, c, rs, bw=10, bh=5):
    p.box(cv(c, INK, .32), x, y, w, h)
    for r in range(0, h, bh):
        for q in range(-(r // bh % 2) * bw // 2, w, bw):
            a, b = max(q, 0), min(q + bw - 1, w)
            if b > a:
                p.box(cv(c, (INK, 0xffffff)[rs.randint(2)], rs.uniform(0, .13)), x + a, y + r, b - a, min(bh - 1, h - r))


def hall():
    p, rs = Fast(BW, BH), np.random.RandomState(1)
    ramp(p, 0, 0, BW, 104, between(0xb8a070, 0xf0dcA8, 6))
    for x in range(-4, BW, 74):                 # beams
        p.poly(INK, [(x + 1, 0), (x + 12, 0), (x + 12, 104), (x + 1, 104)]), p.poly(0x88582c, [(x + 2, 0), (x + 11, 0), (x + 11, 104), (x + 2, 104)]), p.box(0xb07c40, x + 2, 0, 2, 104)
    for x in (22, 98, 324, 398):
        windows(p, x, 14, 34, 60, between(0x88c8f0, 0xe8f8ff, 5), 0xf4f0e4, 2, 4)
    # the stage, its curtain, and the piano nobody plays
    p.box(INK, 150, 4, 146, 118), p.box(0x401828, 152, 6, 142, 112)
    ramp(p, 164, 24, 282, 112, between(0x305080, 0x88b8d8, 6))
    p.ball(0xf8e890, 200, 50, 11)
    for x, h in ((174, 30), (198, 22), (226, 36), (252, 26), (274, 32)):
        p.ball(0x487848, x, 114, 17, h), p.ball(0x609858, x - 3, 114, 11, h * .8)
    for side in (0, 1):
        for i in range(7):
            x = 153 + i * 5 if not side else 288 - i * 5
            c = 0xb82840 if i % 2 else 0xd84858
            p.poly(c, [(x, 6), (x + 5, 6), (x + (4 if side else 1) + (i * .6 if side else -i * .6), 118), (x + (0 if side else -3), 118)])
    for i in range(12):
        p.ball(INK, 158 + i * 12, 8, 8, 10), p.ball(0xc83048 if i % 2 else 0xd84858, 158 + i * 12, 7, 7, 9), p.line(0xf0c848, [(152 + i * 12, 14), (158 + i * 12, 17.5), (164 + i * 12, 14)], 1.6)
    solid(p, 0x8c5830, 146, 118, 154, 18)
    for x in range(156, 296, 18):
        p.box(0x683c20, x, 121, 12, 12), p.box(0xa87040, x + 1, 122, 10, 1)
    # panelling
    p.box(0x744824, 0, 104, 146, 80), p.box(0x744824, 301, 104, 141, 80), p.box(INK, 0, 103, 146, 1), p.box(INK, 301, 103, 141, 1), p.box(0xb88048, 0, 104, 146, 3), p.box(0xb88048, 301, 104, 141, 3)
    p.box(0x744824, 146, 137, 155, 47)
    for x in range(4, BW, 24):
        y = 112 if x < 140 or x > 298 else 142
        p.box(0x583418, x, y, 18, 178 - y), p.box(0x8c5a30, x + 1, y + 1, 16, 176 - y), p.box(0xa87040, x + 1, y + 1, 16, 1)
    bunting(p, 0, 148, 6, 14, 9), bunting(p, 298, 442, 6, 14, 9)
    sign(p, 172, 26, "JUMBLE SALE", 0xf8f0d0, 0xc02840)
    # a table: an urn, cups, and what nobody wants
    for x0, w in ((14, 118), (312, 120)):
        p.box(INK, x0 - 1, 137, w + 2, 41), p.box(0xf4f0f8, x0, 138, w, 34), p.box(0xffffff, x0, 138, w, 3)
        for x in range(x0 + 6, x0 + w, 13):
            p.poly(0xc8c4dc, [(x, 141), (x + 3, 141), (x + 5, 172), (x + 1, 172)])
        p.box(0x483828, x0 + 4, 172, 3, 10), p.box(0x483828, x0 + w - 7, 172, 3, 10)
    p.box(INK, 25, 104, 26, 34), p.box(0xa8b0c4, 26, 105, 24, 32), p.box(0xe4ecf8, 29, 106, 5, 30), p.box(0x707890, 44, 105, 6, 32), p.ball(INK, 38, 103, 9, 4), p.ball(0xc0c8d8, 38, 102, 8, 3), p.ball(0x202028, 38, 98, 2.4), p.box(0x282430, 36, 130, 5, 3)
    for i in range(6):
        x = 60 + i * 11
        p.ball(INK, x, 135, 5, 3.6), p.ball(0xffffff, x, 134.6, 4, 2.6), p.ball(0x986038, x, 133.6, 2.6, 1)
    solid(p, 0x4870a8, 326, 116, 22, 21), p.box(0x90c0e8, 329, 119, 13, 12), p.box(0xe0c040, 344, 120, 2, 2)           # a telly
    p.ball(INK, 366, 126, 9, 12), p.ball(0xe8a848, 366, 126, 8, 11), p.poly(0xf8f0e0, [(355, 116), (377, 116), (372, 103), (360, 103)]), p.line(INK, [(355, 116), (377, 116), (372, 103), (360, 103), (355, 116)], 1)
    for i, c in enumerate((0xc84848, 0x4878b8, 0x58a058, 0xd8a840, 0x8858a8)):
        solid(p, c, 384 + i * 8, 118 - i % 2 * 3, 7, 19 + i % 2 * 3)
    p.box(0x4c2c14, 0, 182, BW, 8), p.box(0x2c1a10, 0, 188, BW, 2)
    return p


def street():
    p, rs = Fast(BW, BH), np.random.RandomState(2)
    ramp(p, 0, 0, BW, 90, between(0x60b0f0, 0xe0f4ff, 7))
    cloud(p, 90, 22, .9), cloud(p, 300, 14, 1.1)
    for i, c in enumerate((0xc06048, 0xe8dcc0, 0xa85040, 0x98b0c0, 0xc87850)):
        x = i * 90 - 6
        brickwork(p, x, 34, 89, 130, c, rs) if i != 1 and i != 3 else p.box(c, x, 34, 89, 130)
        p.box(INK, x + 88, 26, 2, 140)
        p.poly(INK, [(x - 2, 36), (x + 6, 14), (x + 84, 14), (x + 91, 36)]), p.poly(0x586078, [(x, 34), (x + 7, 16), (x + 83, 16), (x + 89, 34)])
        for r in range(4):
            for q in range(x + 4 + r % 2 * 4, x + 84, 8):
                p.box(0x485068, q, 18 + r * 4, 7, 1)
        solid(p, 0xa05840, x + 60, 3, 14, 14), p.box(0xc89058, x + 62, 0, 4, 3), p.box(0xc89058, x + 68, 0, 4, 3)
        windows(p, x + 10, 46, 24, 30, between(0x486888, 0xa8d0e8, 4), 0xffffff), windows(p, x + 52, 46, 24, 30, between(0x486888, 0xa8d0e8, 4), 0xffffff)
        windows(p, x + 46, 98, 34, 40, between(0x486888, 0xa8d0e8, 4), 0xffffff, 3, 2)
        dc = (0x3068a8, 0xc03040, 0x287850, 0xe0b030, 0x6838a0)[i]
        p.box(INK, x + 10, 94, 26, 72), p.box(0xf4f0e8, x + 11, 95, 24, 70), p.box(dc, x + 14, 104, 18, 61), p.box(cv(dc, 0xffffff, .3), x + 14, 104, 18, 1), p.box(0xa8d0e8, x + 14, 97, 18, 5)
        for yy in (108, 136):
            p.box(cv(dc, INK, .3), x + 17, yy, 12, 22), p.box(cv(dc, 0xffffff, .12), x + 18, yy + 1, 10, 20)
        p.box(0xf0d050, x + 20, 132, 6, 2), p.ball(0xf0d050, x + 29, 134, 1.4)
        for q in range(4):                      # a window box
            p.ball(0x489048, x + 50 + q * 8, 139, 4), p.ball((0xf04868, 0xf8e048, 0xf890c0, 0xffffff)[(q + i) % 4], x + 50 + q * 8, 137, 2.4)
    p.box(INK, 0, 158, BW, 1), p.box(0xb8b4c0, 0, 159, BW, 31), p.box(0xdcd8e4, 0, 159, BW, 2)
    for x in range(0, BW, 34):
        p.box(0x9894a4, x, 161, 1, 22)
    p.box(0x9894a4, 0, 171, BW, 1), p.box(0x888494, 0, 184, BW, 6), p.box(0xe8e4f0, 0, 184, BW, 1)
    for x in (92, 352):                         # beacons
        for y in range(70, 180, 14):
            p.box(INK, x - 3, y, 8, 14), p.box((0xffffff, 0x282430)[(y // 14) % 2], x - 2, y, 6, 14)
        p.ball(INK, x + 1, 62, 11), p.ball(0xf88818, x + 1, 62, 10), p.ball(0xffc850, x - 1, 59, 6), p.ball(0xfff0b0, x - 3, 57, 2.4)
    p.ball(INK, 222, 128, 13, 6), p.box(INK, 210, 128, 25, 54), p.box(0xd82838, 211, 128, 23, 53), p.ball(0xe84050, 222, 128, 12, 5), p.box(0xf87078, 214, 132, 3, 46), p.box(0xa01828, 229, 130, 5, 50), p.box(INK, 215, 139, 14, 3), p.box(0xf4f0e0, 216, 146, 11, 9)
    sign(p, 262, 78, "LANG TOUN", 0xf8e040, INK)
    return p


def canteen():
    p, rs = Fast(BW, BH), np.random.RandomState(3)
    ramp(p, 0, 0, BW, 80, between(0xd8e8c8, 0xf4f8e4, 4))
    p.box(0x78a878, 0, 78, BW, 2)
    for y in range(80, 184, 12):
        for x in range(0, BW, 12):
            c = 0x98d0b8 if (x // 12 + y // 12) % 2 else 0xe4f4e8
            p.box(cv(c, INK, .2), x, y, 12, 12), p.box(c, x, y, 11, 11), p.box(cv(c, 0xffffff, .5), x + 1, y + 1, 4, 1)
    for x in (40, 200, 360):                    # lamps
        p.line(INK, [(x, 0), (x, 12)], 1.4), p.poly(INK, [(x - 5, 10), (x + 5, 10), (x + 18, 23), (x - 18, 23)]), p.poly(0x58a078, [(x - 4, 11), (x + 4, 11), (x + 16, 22), (x - 16, 22)]), p.ball(0xfff8c0, x, 23, 6, 3)
    # the hatch
    p.box(INK, 122, 34, 196, 96), p.box(0xf0f0f4, 124, 36, 192, 92), ramp(p, 130, 42, 310, 116, between(0x506878, 0x98b8c0, 5))
    for x in range(140, 300, 26):
        p.box(INK, x, 42, 1, 14), p.ball(INK, x, 62, 8, 7), p.ball((0xd08048, 0xb0b8c8)[x // 26 % 2], x, 61.4, 7, 6), p.ball((0xf0b880, 0xe8f0f8)[x // 26 % 2], x - 2, 59, 2.6)
    for i in range(6):
        solid(p, (0xe0e4ec, 0xb8c0d0)[i % 2], 134 + i * 30, 96, 26, 20), p.ball((0xf4ecc0, 0x68a848, 0xe89040, 0xa86038, 0xf8d860, 0xe8a0b0)[i], 147 + i * 30, 97, 11, 5), p.ball((0xffffe8, 0x98d068, 0xf8b868, 0xc88858, 0xfff0a0, 0xf8c8d0)[i], 144 + i * 30, 95.6, 5, 2)
        for q in range(3):
            p.line(0xf4f8f8, [(142 + i * 30 + q * 4, 88), (140 + i * 30 + q * 4, 83), (143 + i * 30 + q * 4, 78)], 1)
    solid(p, 0xc8d0dc, 118, 116, 204, 13), p.box(0xf4f8ff, 118, 117, 204, 2)
    solid(p, 0x202c28, 18, 28, 84, 62), p.box(0xb07840, 16, 26, 88, 3), p.box(0xb07840, 16, 89, 88, 3), p.box(0xb07840, 16, 26, 3, 66), p.box(0xb07840, 101, 26, 3, 66)
    say(p, 30, 31, "TODAY", 0xf8f8f0), say(p, 24, 46, "Stovies", 0xf8e890), say(p, 24, 59, "Mair stovies", 0xf8e890), say(p, 24, 72, "A bridie", 0xf0a8b8)
    sign(p, 336, 40, "NAE RUNNING", 0xd83848, 0xffffff), p.ball(INK, 372, 82, 14), p.ball(0xffffff, 372, 82, 13), p.line(INK, [(372, 82), (372, 73)], 1.8), p.line(INK, [(372, 82), (378, 85)], 1.8)
    for x0 in (4, 130, 256, 376):               # tables, with trays
        p.box(INK, x0, 146, 112, 7), p.box(0xf0a848, x0 + 1, 147, 110, 5), p.box(0xf8d088, x0 + 1, 147, 110, 1)
        for x in (x0 + 12, x0 + 94):
            p.line(INK, [(x, 153), (x - 4, 183)], 3.4), p.line(0x98a0b4, [(x, 153), (x - 4, 183)], 1.6)
        solid(p, 0x4888c8, x0 + 20, 142, 32, 4), p.ball(0xffffff, x0 + 34, 141, 9, 3), p.ball(0xf4ecc0, x0 + 34, 139, 6, 3.4), solid(p, 0xd8f0f8, x0 + 62, 135, 6, 11)
        solid(p, 0xc84858, x0 + 74, 142, 28, 4)
    p.box(0x689880, 0, 184, BW, 6), p.box(0x98c8b0, 0, 184, BW, 1)
    return p


def library():
    p, rs = Fast(BW, BH), np.random.RandomState(4)
    p.box(0x4c2c1c, 0, 0, BW, BH)
    cols = (0xb83840, 0x305890, 0x38784c, 0xd0a040, 0x703878, 0x8c5030, 0xe0d8c0, 0x286878, 0xa04828)
    for x0 in (0, 78, 156, 288, 366):
        solid(p, 0x7c4c28, x0, 8, 76, 176), p.box(0x9c6838, x0 - 2, 4, 80, 6), p.box(0xc08c50, x0 - 2, 4, 80, 1), p.box(INK, x0 - 2, 10, 80, 1)
        for r in range(6):
            y = 14 + r * 28
            p.box(0x2c1810, x0 + 5, y, 66, 25), p.box(0xa87040, x0 + 4, y + 25, 68, 2)
            x = x0 + 6
            while x < x0 + 68:
                w, h = rs.randint(3, 7), rs.randint(16, 23)
                w = min(w, x0 + 71 - x)
                if rs.rand() < .08:
                    x += 5
                    continue
                c = cols[rs.randint(len(cols))]
                p.box(c, x, y + 25 - h, w, h), p.box(cv(c, 0xffffff, .3), x, y + 25 - h, 1, h), p.box(cv(c, INK, .35), x + w - 1, y + 25 - h, 1, h)
                if w > 3:
                    p.box(0xf0d070, x + 1, y + 28 - h, w - 2, 1), p.box(0xf0d070, x + 1, y + 21, w - 2, 1)
                x += w
    # a tall window between them, and the desk
    p.box(0x603820, 233, 0, 55, 190)
    windows(p, 240, 18, 40, 84, between(0xf0a050, 0xfff0b8, 6), 0x382418, 3, 5), p.ball(0x382418, 260, 18, 21, 10), p.ball(0xf8b868, 260, 18, 19, 8.4), p.box(0x382418, 259, 10, 1, 90)
    solid(p, 0x8c5830, 218, 136, 84, 48), p.box(0xb87c44, 214, 132, 92, 5), p.box(0xe0a868, 214, 132, 92, 1), p.box(0x6c4020, 224, 143, 32, 34), p.box(0x6c4020, 264, 143, 32, 34)
    p.box(0x282430, 236, 130, 14, 2), p.line(0xd0a040, [(243, 130), (243, 118)], 2), p.poly(INK, [(231, 119), (255, 119), (250, 109), (236, 109)]), p.poly(0x289058, [(232.6, 118), (253.4, 118), (249, 110), (237, 110)]), p.box(0xfff0a0, 234, 119, 18, 2)
    for i, c in enumerate((0xb83840, 0x305890, 0xd0a040)):
        solid(p, c, 270 - i, 128 - i * 5, 24, 4)
    sign(p, 230, 106, "WHEESHT", 0xf8f0d8, 0x802028)
    p.line(INK, [(120, 184), (134, 20)], 5), p.line(INK, [(140, 184), (146, 20)], 5), p.line(0xb88048, [(120, 184), (134, 20)], 3), p.line(0xb88048, [(140, 184), (146, 20)], 3)
    for i in range(1, 12):
        t = i / 12
        p.box(INK, 120 + 14 * t, 184 - 164 * t, 20 - 8 * t, 3), p.box(0xd8a060, 121 + 14 * t, 184 - 164 * t, 18 - 8 * t, 1.4)
    q = wide("CARNEGIE LIBRARY") + 10
    sign(p, 260 - q // 2, 0, "CARNEGIE LIBRARY", 0xd8b050, 0x40200c)
    p.box(0x3c2014, 0, 184, BW, 6), p.box(0x704828, 0, 184, BW, 1)
    return p


def fete():
    p, rs = Fast(BW, BH), np.random.RandomState(5)
    ramp(p, 0, 0, BW, 130, between(0x50a8f0, 0xd8f4ff, 8))
    cloud(p, 60, 24, 1), cloud(p, 380, 34, .9), cloud(p, 250, 12, .7)
    for x, h, c in ((40, 40, 0x78b070), (150, 52, 0x6ca868), (300, 46, 0x78b070), (420, 56, 0x6ca868)):
        p.ball(cv(c, 0xd0ecff, .4), x, 138, 110, h)
    p.box(INK, 86, 78, 74, 54), p.box(0xb0a48c, 86, 80, 73, 52), p.poly(INK, [(84, 81), (92, 62), (154, 62), (163, 81)]), p.poly(0x788490, [(87, 80), (93, 64), (153, 64), (160, 80)])
    for x in range(94, 156, 13):                # the Abbey
        p.box(INK, x, 88, 8, 26), p.ball(INK, x + 4, 88, 4, 5), p.box(0x587898, x + 1, 89, 6, 24), p.ball(0x587898, x + 4, 89, 3, 4), p.box(0x384868, x + 3.6, 86, 1, 27)
        p.box(0x8c806c, x - 4, 82, 2, 50)
    p.box(INK, 38, 30, 50, 102), p.box(0xc0b498, 40, 32, 46, 100), p.box(0xd8ceb4, 40, 32, 6, 100), p.box(0x988c74, 78, 32, 8, 100)
    p.box(INK, 36, 22, 54, 17), p.box(0xc8bca0, 37, 23, 52, 15)
    say(p, 63 - wide("BRUCE") // 2, 24, "BRUCE", 0x584838)
    for x in (37, 50, 63, 76, 85):
        p.box(INK, x - 1, 14, 6, 9), p.box(0xd8ceb4, x, 15, 4, 8)
    for x in (50, 68):
        p.box(INK, x, 50, 9, 28), p.ball(INK, x + 4.5, 50, 4.5, 6), p.box(0x485070, x + 1.4, 51, 6, 26), p.ball(0x485070, x + 4.4, 51, 3, 4.4)
    for x, r in ((20, 20), (172, 15), (428, 24), (352, 15)):
        tree(p, x, 142, r, 0x489848, rs)
    ramp(p, 0, 132, BW, 190, between(0x78c050, 0x58a840, 5))
    # the big tent
    p.poly(INK, [(226, 104), (268, 60), (326, 60), (368, 104), (362, 160), (232, 160)])
    for i in range(10):
        t0, t1 = i / 10, (i + 1) / 10
        c = 0xf8f8ff if i % 2 else 0xe04858
        p.poly(c, [(269 + 56 * t0, 62), (269 + 56 * t1, 62), (229 + 136 * t1, 103), (229 + 136 * t0, 103)]), p.poly(cv(c, INK, .12), [(229 + 136 * t0, 105), (229 + 136 * t1, 105), (234 + 126 * t1, 158), (234 + 126 * t0, 158)])
        p.ball(c, 229 + 136 * (t0 + t1) / 2, 104, 7, 6)
    p.poly(INK, [(284, 158), (297, 108), (310, 158)]), p.poly(0x5c2838, [(287, 158), (297, 114), (307, 158)])
    p.line(INK, [(297, 60), (297, 44)], 1.6), p.poly(0xf8d040, [(298, 44), (312, 48), (298, 53)])
    sign(p, 256, 124, "TEAS", 0xf8f0d0, 0x286048)
    # the maypole
    p.line(INK, [(196, 172), (196, 20)], 5), p.line(0xf8f8ff, [(196, 172), (196, 20)], 3)
    for y in range(24, 170, 12):
        p.line(0xe04858, [(194.6, y + 5), (197.4, y)], 2.4, over=[0xf8f8ff])
    for i, c in enumerate((0xe84858, 0xf8d040, 0x4890e0, 0x58b868, 0xc070d8, 0xf890b8)):
        x = 146 + i * 20
        p.line(c, [(196, 24), ((196 + x) / 2 + 4, 80 + i % 2 * 6), (x, 158)], 1.7)
    p.ball(INK, 196, 18, 9, 6), p.ball(0x58a048, 196, 18, 8, 5)
    for i in range(5):
        p.ball((0xf04868, 0xf8e048, 0xffffff)[i % 3], 190 + i * 3, 18 + i % 2 * 2, 1.8)
    bunting(p, -10, 196, 34, 26, 13), bunting(p, 196, 452, 34, 22, 16)
    solid(p, 0xb07840, 14, 138, 70, 5), p.box(0x805028, 20, 143, 4, 24), p.box(0x805028, 74, 143, 4, 24)       # the cakes
    for i, c in enumerate((0xf8c0d0, 0x905030, 0xf8f0c0)):
        x = 26 + i * 23
        p.ball(INK, x, 137, 9, 3), p.ball(0xffffff, x, 136, 8, 2), p.box(INK, x - 7, 126, 14, 10), p.box(c, x - 6, 127, 12, 8), p.box(cv(c, 0xffffff, .5), x - 6, 127, 12, 2), p.ball(0xe02838, x, 125, 2)
    x, y = 120, 176                             # one of the Glen's peacocks, not impressed
    for i in range(13):
        a = math.pi * (1.02 + i * .08)
        p.line(INK, [(x, y - 4), (x + 21 * math.cos(a), y - 4 + 21 * math.sin(a))], 5)
    for i in range(13):
        a = math.pi * (1.02 + i * .08)
        p.line((0x2c8c68, 0x38a878)[i % 2], [(x, y - 4), (x + 20 * math.cos(a), y - 4 + 20 * math.sin(a))], 3.4), p.ball(0xe8c848, x + 18 * math.cos(a), y - 4 + 18 * math.sin(a), 2), p.ball(0x2038a0, x + 18 * math.cos(a), y - 4 + 18 * math.sin(a), 1)
    p.ball(INK, x, y - 3, 6, 7), p.ball(0x2848c0, x, y - 3, 5, 6), p.line(INK, [(x, y - 6), (x, y - 14)], 4.6), p.line(0x3058d8, [(x, y - 6), (x, y - 14)], 2.8), p.ball(INK, x, y - 15, 3.4), p.ball(0x3058d8, x, y - 15, 2.4), p.box(0xffffff, x + 1, y - 16, 1, 1), p.line(0xe8c848, [(x + 2, y - 15), (x + 5, y - 14)], 1.2)
    for _ in range(90):
        x, y = rs.randint(BW), rs.randint(146, 188)
        p.put((0xf8f8ff, 0xf8e850, 0x98d868, 0x98d868)[rs.randint(4)], (x, y))
    return p


def site():
    p, rs = Fast(BW, BH), np.random.RandomState(6)
    ramp(p, 0, 0, BW, 150, between(0x4858a0, 0xf8a868, 5) + between(0xf8b878, 0xfff0b8, 4))
    p.ball(0xfff8d0, 330, 104, 20), p.ball(0xfffff0, 330, 104, 16)
    p.box(0x8c6080, 0, 132, BW, 8)              # the far shore; the Forth; and the Bridge
    for x in range(0, BW, 9):
        p.ball(0x8c6080, x, 133, 8, 3 + 2 * math.sin(x * .06))
    ramp(p, 0, 138, BW, 156, between(0xf8b080, 0x706098, 4))
    for _ in range(40):
        p.box(0xffe8b8, rs.randint(BW), rs.randint(139, 151), rs.randint(4, 16), 1)
    for w, c, dx in ((3.6, 0x401828, 0), (2, 0xb83828, -.5)):
        def bar(*q):
            p.line(c, [(a + dx, b2 + dx) for a, b2 in q], w)
        for x in (232, 330, 428):
            for e in (-1, 1):
                bar((x + e * 5, 58), (x + e * 9, 144))
                bar((x + e * 5, 58), (x + e * 28, 78), (x + e * 47, 107)), bar((x + e * 9, 144), (x + e * 28, 128), (x + e * 47, 116))
                bar((x + e * 5, 60), (x + e * 27, 128)), bar((x + e * 9, 142), (x + e * 27, 78)), bar((x + e * 27, 78), (x + e * 41, 119)), bar((x + e * 27, 128), (x + e * 41, 98))
            bar((x - 5, 59), (x + 5, 59)), bar((x - 6, 84), (x + 9, 142)), bar((x + 6, 84), (x - 9, 142))
        bar((180, 110), (BW + 6, 110))
    for x in range(262, 312, 9):                # the 17.42 to Dunfermline
        p.box(0x282838, x, 103, 8, 6), p.box(0xf8e090, x + 1, 104, 6, 2)
    for x in (232, 330, 428):
        p.box(0x584860, x - 14, 143, 28, 5)
    ramp(p, 0, 150, BW, 190, between(0x98685c, 0x885c3c, 4))
    # a crane
    for a, b in (((372, 160), (372, 22)), ((384, 160), (384, 22)), ((250, 24), (430, 24)), ((250, 34), (430, 34)), ((378, 4), (258, 24)), ((378, 4), (428, 24)), ((378, 4), (372, 24)), ((378, 4), (384, 24))):
        p.line(INK, [a, b], 3)
    for a, b in (((372, 160), (372, 22)), ((384, 160), (384, 22)), ((250, 24), (430, 24)), ((250, 34), (430, 34))):
        p.line(0xf8c830, [a, b], 1.6)
    for y in range(36, 160, 12):
        p.line(0xe0a020, [(372, y), (384, y + 12)], 1.2)
    for x in range(252, 428, 10):
        p.line(0xe0a020, [(x, 34), (x + 5, 24), (x + 10, 34)], 1)
    solid(p, 0xe84830, 386, 36, 14, 16), p.box(0xa8e0f8, 388, 38, 10, 7), solid(p, 0x787888, 412, 36, 16, 14)
    p.line(INK, [(276, 34), (276, 78)], 1.2), p.box(INK, 254, 78, 44, 5), p.box(0xc04838, 255, 79, 42, 3), p.box(0xf08068, 255, 79, 42, 1)
    # what they're putting up, and what holds it
    brickwork(p, 20, 70, 176, 104, 0xc87050, rs)
    for x in (20, 52, 92, 148):
        brickwork(p, x, 62, 20, 8, 0xc87050, rs)
    for x in (44, 108, 160):
        p.box(INK, x - 1, 88, 30, 36), ramp(p, x, 89, x + 28, 123, between(0xf0a068, 0xf8d090, 3)), p.box(0xd8b888, x - 3, 123, 34, 4)
    for x in range(8, 220, 42):
        p.line(INK, [(x, 180), (x, 40)], 4), p.line(0xb8c0d0, [(x, 180), (x, 40)], 2)
    for y in (58, 100, 142):
        p.line(INK, [(2, y), (222, y)], 3.4), p.line(0xb8c0d0, [(2, y), (222, y)], 1.6), p.box(INK, 2, y + 3, 218, 5), p.box(0xd8a860, 3, y + 4, 216, 3)
        for x in range(8, 220, 42):
            p.ball(0x707890, x, y, 3)
    p.line(0x8890a4, [(8, 140), (50, 102)], 1.6), p.line(0x8890a4, [(134, 98), (176, 60)], 1.6)
    sign(p, 84, 68, "HARD HATS", 0xf8d020, INK)
    # a mixer
    p.ball(INK, 262, 140, 21, 17, -20), p.ball(0xe88028, 262, 140, 19.6, 15.6, -20), p.ball(0xf8b060, 256, 133, 10, 6, -20), p.ball(INK, 280, 131, 8, 11, -20), p.ball(0x605860, 281, 131, 6, 9, -20)
    p.line(INK, [(252, 154), (244, 180)], 4), p.line(INK, [(270, 154), (278, 180)], 4), p.ball(INK, 246, 178, 8), p.ball(0x888898, 246, 178, 3)
    for i in range(4):
        for q in range(5 - i):                  # bricks
            solid(p, cv(0xc06040, 0xffffff, (i * 3 + q) % 4 * .06), 306 + q * 13 + i * 6, 172 - i * 8, 12, 7)
    # a barrier
    p.box(INK, 392, 146, 50, 10)
    for i in range(6):
        p.poly((0xf83828, 0xffffff)[i % 2], [(393 + i * 9, 154), (397 + i * 9, 147), (406 + i * 9, 147), (402 + i * 9, 154)])
    p.box(INK, 400, 156, 3, 22), p.box(INK, 430, 156, 3, 22)
    return p


def glen():
    p, rs = Fast(BW, BH), np.random.RandomState(7)
    ramp(p, 0, 0, BW, 120, between(0x7898c0, 0xf0e8e8, 8))
    cloud(p, 110, 18, 1.2, 0xf4f4fc, 0xb8c4dc), cloud(p, 330, 30, 1.3, 0xf4f4fc, 0xb8c4dc), cloud(p, 220, 8, .8, 0xf4f4fc, 0xb8c4dc)

    def hills(seed, base, high, c, snow):
        r2 = np.random.RandomState(seed)
        f = [(r2.uniform(.006, .05), r2.uniform(0, 6)) for _ in range(5)]
        for x in range(BW):
            h = base - high * (.5 + .5 * sum(math.sin(x * a + b) / (1 + i) for i, (a, b) in enumerate(f)) / 1.8)
            h = int(h)
            for y in range(h, 142):
                d = y - h
                t = .25 * ((x * 3 + y * 5 + int(6 * math.sin(x * .13 + y * .07))) % 11 < 4)
                p.a[y, x] = rgb(0xf4f8ff if d < snow + (x * 7 % 5) else cv(c, INK, t * .5 + min(d / 160, .2))) + (255,)
    for x in range(BW):                         # the Lomonds: West, East, and the ridge between
        w1, e1 = 66 * math.exp(-((x - 128) / 44) ** 2) + 22 * math.exp(-((x - 170) / 70) ** 2), 58 * math.exp(-((x - 330) / 34) ** 2) + 26 * math.exp(-((x - 300) / 70) ** 2)
        h = int(126 - w1 - e1 - 6 * math.sin(x * .02) - 1.4 * math.sin(x * .31))
        for y in range(h, 150):
            t = .22 * ((x * 3 + y * 5 + int(6 * math.sin(x * .13 + y * .07))) % 11 < 4)
            c = cv(0x8c78a8 if y < h + 18 + 4 * math.sin(x * .2) else 0x688c70, INK, t * .5 + min((y - h) / 260, .2))
            p.a[y, x] = rgb(c) + (255,)
    for i, (x, w, c) in enumerate(((0, 96, 0xe0c060), (96, 74, 0x88b058), (170, 110, 0xd8b850), (280, 82, 0x78a850), (362, 80, 0xe8c868))):        # barley
        p.poly(c, [(x, 128 + i % 2 * 3), (x + w, 131 - i % 2 * 3), (x + w + 8, 153), (x - 8, 153)])
        for q in range(4, w, 7):
            p.line(cv(c, INK, .14), [(x + q, 131), (x + q - 2 + q * 6 / w, 153)], .8, over=[c])
        p.line(0x406840, [(x, 128 + i % 2 * 3), (x + w, 131 - i % 2 * 3)], 2.4)
    ramp(p, 0, 150, BW, 190, between(0x689858, 0x487c40, 5))
    for _ in range(130):                        # heather
        x, y = rs.randint(BW), rs.randint(152, 189)
        p.ball((0xa060a8, 0xc080c0, 0x588848)[rs.randint(3)], x, y, 2.4, 1.6)
    for x0, c in ((30, 0xf4f0e4), (208, 0xe8e0f4)):       # tents
        p.poly(INK, [(x0 - 3, 124), (x0 + 30, 98), (x0 + 63, 124), (x0 + 60, 166), (x0, 166)]), p.poly(c, [(x0, 124), (x0 + 30, 101), (x0 + 60, 124), (x0 + 58, 165), (x0 + 2, 165)]), p.poly(cv(c, INK, .2), [(x0 + 30, 101), (x0 + 60, 124), (x0 + 58, 165), (x0 + 38, 165)])
        p.poly(INK, [(x0 + 20, 165), (x0 + 30, 128), (x0 + 40, 165)]), p.line(INK, [(x0 + 30, 100), (x0 + 30, 82)], 1.6)
        p.box(INK, x0 + 31, 81, 20, 13), p.box(0x2860b0, x0 + 31, 82, 19, 11), p.line(0xffffff, [(x0 + 31, 82), (x0 + 49, 92)], 2, over=[0x2860b0]), p.line(0xffffff, [(x0 + 49, 82), (x0 + 31, 92)], 2, over=[0x2860b0])
    for x, y0, y1 in ((132, 166, 64), (150, 168, 78)):    # cabers, waiting
        p.line(INK, [(x, y0), (x + 10, y1)], 9), p.line(0x8c5c38, [(x, y0), (x + 10, y1)], 7), p.line(0xb88050, [(x - 1.4, y0), (x + 8.6, y1)], 2)
        p.ball(0xe8c088, x + 10, y1, 3.6, 2)
    sign(p, 346, 130, "CERES GAMES", 0xf4f0e0, 0x204880), p.box(INK, 400, 150, 3, 26)
    for x, y in ((290, 164), (404, 124 + 58)):            # sheep
        p.ball(INK, x, y, 9, 7), p.ball(0xf8f4ec, x, y - .4, 8, 6), p.ball(INK, x + 8, y - 3, 3.6, 3), p.box(INK, x - 5, y + 5, 2, 5), p.box(INK, x + 3, y + 5, 2, 5)
    return p


def wall():
    p, rs = Fast(BW, BH), np.random.RandomState(8)
    ramp(p, 0, 0, BW, 128, between(0x181848, 0x8c3c80, 6) + between(0xb84878, 0xf8a868, 5) + between(0xf8b878, 0xffe8a8, 3))
    for _ in range(80):
        x, y = rs.randint(BW), rs.randint(60)
        p.put((0xffffff, 0xb8b0e8)[rs.randint(2)], (x, y))
    p.ball(0xfff8d8, 84, 30, 13), p.ball(cv(0x181848, 0x8c3c80, .35), 90, 26, 12)
    for x in range(0, BW, 6):
        p.ball(0xf8d890, x, 126 + 3 * math.sin(x * .05), 7, 2)
    x = -8                                      # roofs, with the light behind them
    while x < BW:
        w = rs.randint(46, 70)
        h = rs.randint(28, 46)
        p.box(0x382850, x, 150 - h, w, h + 6)
        n = 6                                   # crow-stepped, as they do in the East Neuk
        for i in range(n):
            a, y = x + w / 2 * i / n, 150 - h - 22 * (i + 1) / n
            p.box(0x4c3468, a, y, w - (a - x) * 2, 23 / n + 1), p.box(0xf09070, a, y, w / 2 / n + 1, 1), p.box(0xc86878, x + w - (a - x) - w / 2 / n - 1, y, w / 2 / n + 1, 1)
        q = x + rs.randint(8, w - 16)
        q = int(x + w / 2 - 5)
        p.box(0x302448, q, 118 - h, 10, 12), p.box(0xe88870, q, 118 - h, 10, 1), p.box(0x302448, q + 1, 113 - h, 3, 5), p.box(0x302448, q + 6, 113 - h, 3, 5)
        for a in (x + 10, x + w - 20):
            p.box(0x201838, a, 160 - h, 10, 13), p.box(0xf8d068 if rs.rand() < .45 else 0x584878, a + 1, 161 - h, 8, 11), p.box(0x201838, a + 5, 161 - h, 1, 11)
        x += w
    p.line(INK, [(0, 72), (110, 84), (230, 82), (340, 86), (442, 70)], 1.2)        # washing
    for i, (x, c, k) in enumerate(((52, 0xf4f0ff, 0), (92, 0xe85868, 1), (136, 0x68a8e0, 2), (182, 0xf8d860, 1), (300, 0xf4f0ff, 0), (350, 0x70c080, 2), (396, 0xf090b0, 1))):
        y = 82 - abs(x - 230) * .02
        if k == 0:
            p.poly(INK, [(x - 15, y - 1), (x + 15, y - 1), (x + 14, y + 36), (x - 16, y + 35)]), p.poly(c, [(x - 14, y), (x + 14, y), (x + 13, y + 35), (x - 15, y + 34)]), p.poly(cv(c, INK, .2), [(x + 2, y), (x + 6, y), (x + 4, y + 35), (x + 1, y + 35)])
        elif k == 1:
            p.poly(INK, [(x - 8, y - 1), (x + 8, y - 1), (x + 17, y + 11), (x + 11, y + 15), (x + 9, y + 12), (x + 9, y + 28), (x - 9, y + 28), (x - 9, y + 12), (x - 11, y + 15), (x - 17, y + 11)]), p.poly(c, [(x - 7, y), (x + 7, y), (x + 15.4, y + 11), (x + 11, y + 13.4), (x + 8, y + 9), (x + 8, y + 27), (x - 8, y + 27), (x - 8, y + 9), (x - 11, y + 13.4), (x - 15.4, y + 11)])
        else:
            p.poly(INK, [(x - 9, y - 1), (x + 9, y - 1), (x + 11, y + 32), (x + 2, y + 32), (x, y + 12), (x - 2, y + 32), (x - 11, y + 32)]), p.poly(c, [(x - 8, y), (x + 8, y), (x + 9.8, y + 31), (x + 3, y + 31), (x, y + 8), (x - 3, y + 31), (x - 9.8, y + 31)])
        p.box(0xf0d890, x - 6, y - 3, 2, 5), p.box(0xf0d890, x + 5, y - 3, 2, 5)
    brickwork(p, 0, 124, BW, 66, 0x985060, rs, 14, 7)
    p.box(INK, 0, 120, BW, 6), p.box(0xc08890, 0, 121, BW, 4), p.box(0xf8c0a0, 0, 121, BW, 1)
    for x in (24, 60, 386):                     # bins
        p.box(INK, x, 146, 28, 36), p.box(0x788098, x + 1, 147, 26, 34), p.box(0xb0b8cc, x + 4, 147, 4, 34), p.box(0x505870, x + 21, 147, 6, 34)
        for y in (154, 164, 174):
            p.box(0x505870, x + 1, y, 26, 1)
        p.ball(INK, x + 14, 145, 17, 5), p.ball(0x98a0b8, x + 14, 144, 16, 4), p.ball(0xd0d8e8, x + 10, 143, 8, 1.4), p.box(INK, x + 10, 137, 8, 3)
    p.poly(0xf0f0f0, [(96, 182), (102, 172), (104, 178), (110, 174), (108, 182)]), p.line(0xf0e8d0, [(118, 180), (132, 178)], 1.4)       # a fish, as was
    for q in range(4):
        p.line(0xf0e8d0, [(120 + q * 3, 176), (121 + q * 3, 182)], 1)
    p.box(INK, 196, 128, 52, 56), p.box(0x386858, 198, 130, 48, 54)
    for x in range(198, 246, 8):
        p.box(0x284c44, x + 7, 130, 1, 54), p.box(0x508c78, x, 130, 1, 54)
    p.ball(0xe8c040, 238, 158, 2), p.box(INK, 212, 164, 18, 16), p.box(0x786050, 214, 166, 14, 14), p.box(0x201830, 214, 176, 14, 4)            # with a flap in it
    sign(p, 296, 146, "EDWIN'S", 0xf0e8d8, 0x302040)
    p.ball(0x688850, 270, 184, 12, 9), p.ball(0x86a860, 266, 181, 7, 5), p.ball(0x688850, 350, 186, 10, 8), p.ball(0x86a860, 347, 183, 6, 4)
    return p


PLACES = (hall, street, canteen, library, fete, site, glen, wall)


def floor(k):
    """rows nearer to us are larger; the middle of it stays where it is"""
    p, rs = Fast(FLW, FLH), np.random.RandomState(60 + k)
    ys, xs = np.mgrid[0:FLH, 0:FLW]
    f = .60 + ys * .0133                        # game.h has the same: 256ths, 154 + 3.4 y
    X, D = (xs - FLW / 2) / f, 1 / f * 100
    r2 = np.random.RandomState(k).rand(FLH, FLW)
    base = [(0xb87840, 0), (0x585c6c, 0), (0xc8d8c0, 0), (0x8c3040, 0), (0x68b048, 0), (0xa87850, 0), (0x5c9048, 0), (0x787088, 0)][k][0]
    a = np.ones((FLH, FLW, 3)) * rgb(base)
    row = np.floor(D / 9)
    if k == 0:                                  # boards
        n = np.floor(X / 26)
        a *= (1 + .10 * (((n * 7 + 3) % 5) / 2 - 1))[..., None]
        a[(np.abs(X / 26 - np.round(X / 26)) < .02 / f)] *= .62
        a[((D + n * 13) % 37) < .5] *= .7
    elif k == 1:                                # a crossing
        n = np.floor(X / 44)
        a *= (.94 + .14 * r2)[..., None]
        a[(n % 2 == 0) & (D > 78) & (D < 138)] = rgb(0xe8e8f0)
        a *= (.97 + .06 * r2)[..., None]
        a[:3] = rgb(0x8c8898)
    elif k == 2:
        n = np.floor(X / 30) + np.floor(D / 11)
        a = np.where((n % 2 == 0)[..., None], rgb(0xe8f0e0), rgb(0x78b098)) * (.98 + .03 * r2)[..., None]
    elif k == 3:                                # a carpet
        a *= (.95 + .1 * r2)[..., None]
        u, v = np.abs((X / 60) % 1 - .5) * 2, np.abs((D / 22) % 1 - .5) * 2
        a[(u + v > .92) & (u + v < 1.06)] = rgb(0xe0b050)
        a[u + v < .24] = rgb(0xe0b050)
        a[(u + v > .4) & (u + v < .5)] = rgb(0x5c1c34)
        a[1:4] = rgb(0xe0b050)
    elif k in (4, 6):
        a *= (.90 + .10 * (np.sin(X * .09 + D * .4) > .2) + .12 * r2)[..., None]
        for _ in range(150):
            x, y = rs.randint(FLW), rs.randint(FLH - 3)
            h = 2 + y // 14
            a[max(y - h, 0):y, x] = rgb((0x98d868, 0x90b860)[k == 6])
            if rs.rand() < .3:
                a[max(y - h, 0), x] = rgb(((0xffffff, 0xf8e850), (0xc080c0, 0xa060a8))[k == 6][rs.randint(2)])
    elif k == 5:
        a *= (.88 + .2 * r2)[..., None]
        a *= (.96 + .08 * (np.sin(X * .05 + D * .3) > 0))[..., None]
        for _ in range(40):
            x, y = rs.randint(4, FLW - 8), rs.randint(4, FLH - 4)
            a[y, x:x + 4 + y // 12] = rgb(0xd0b090)
            a[y + 1, x:x + 4 + y // 12] = rgb(0x684830)
        a[(np.abs(D - 104) < 1.6)] = rgb(0x785438)
    else:                                       # setts
        n, m = np.floor(X / 17 + (row % 2) * .5), row
        a *= (.92 + .16 * (((n * 5 + m * 3) % 7) / 6))[..., None]
        e = (np.abs((X / 17 + (row % 2) * .5) % 1 - .5) > .46) | ((D % 9) < 1.1)
        a[e] = rgb(0x483c5c)
        hi = ((D % 9) > 7.6) & ~e
        a[hi] = np.minimum(a[hi] * 1.18 + 10, 255)
    a *= (.80 + .24 * np.floor(np.clip(ys / FLH, 0, 1) * 6 + BAYER[ys % 4, xs % 4]) / 6)[..., None]
    p.a[:, :, :3], p.a[:, :, 3] = np.clip(a, 0, 255).astype(np.uint8), 255
    return p


# ---- those who came to watch ----
def watcher(k, up):
    skin = (0xf4c8a0, 0x8c5838, 0xe0a878, 0xf0b898, 0xb87850, 0xf4d0b8)[k]
    hair = (0x603020, 0x201418, 0xe8b848, 0xe8e8f4, 0x301820, 0xc85830)[k]
    top = (0x4878b8, 0xd8a038, 0xa84868, 0x588858, 0x7858a0, 0xb85838)[k]
    low = (0x383850, 0x584038, 0x484868, 0x604858, 0x303848, 0x405068)[k]
    p = Fast(30, 58)
    b = -1 if up else 0
    for q in (-1, 1):
        limb(p, low, [(15 + q * 2.6, 38 + b), (15 + q * 3.4, 53)], 5.6, 4.6, 1)
        p.ball(INK, 15 + q * 4.4, 54.4, 3.8, 2), p.ball(0x382830, 15 + q * 4.4, 54, 2.8, 1.2)
    for q in (-1, 1):
        limb(p, cv(top, INK, .1), [(15 + q * 6, 23 + b), (15 + q * 10, 15 if up else 30), (15 + q * (8 if up else 6), 8 if up else 36)], 4.8, 4, 1)
        p.ball(INK, 15 + q * (8 if up else 6), 7 if up else 36, 3), p.ball(skin, 15 + q * (8 if up else 6), 7 if up else 36, 2)
    p.poly(INK, [(6, 22 + b), (15, 18 + b), (24, 22 + b), (22.6, 41 + b), (7.4, 41 + b)])
    lo, _, hi = shades(top)
    p.poly(top, [(7.2, 23 + b), (15, 19 + b), (22.8, 23 + b), (21.4, 40 + b), (8.6, 40 + b)]), p.poly(lo, [(7.2, 23 + b), (11, 21 + b), (11, 40 + b), (8.6, 40 + b)]), p.box(hi, 17, 24 + b, 2, 12)
    p.ball(INK, 15, 12 + b, 7.6, 8), p.ball(hair, 15, 11 + b, 6.6, 6.8), p.ball(skin, 15, 13 + b, 5.6, 5.6)
    p.box(INK, 12, 12 + b, 2, 2), p.box(INK, 17, 12 + b, 2, 2)
    if up:
        p.ball(0x781c30, 15, 16.4 + b, 2.2, 1.8)
    else:
        p.box(0x884038, 14, 16 + b, 3, 1)
    # they are further off, so a little paler
    m = p.a[:, :, 3] > 0
    p.a[m, :3] = (p.a[m, :3] * .82 + np.array(rgb(0xa8b0c8)) * .18).astype(np.uint8)
    return few(p, 24)


if __name__ == "__main__":
    import sys
    im = Image.new("RGB", (BW * 2, (BH + FLH) * 4))
    for k in range(8):
        a = PLACES[k]()
        few(a, 200)
        x, y = k % 2 * BW, k // 2 * (BH + FLH)
        im.paste(Image.fromarray(a.a, "RGBA").convert("RGB"), (x, y))
        im.paste(Image.fromarray(few(floor(k), 60).a, "RGBA").convert("RGB").crop((37, 0, 37 + BW, FLH)), (x, y + BH))
        for i in range(6):
            q = Image.fromarray(watcher(i, i % 2).a, "RGBA")
            im.paste(q, (x + 40 + i * 64, y + 128), q)
    im.save(sys.argv[1])
