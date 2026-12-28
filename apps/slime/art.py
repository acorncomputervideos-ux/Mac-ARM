"""Slime and Punishment's pictures (original): the snails, their weapons and
five places to throw them about in, dot by dot on a screen of 384 x 240.
"python3 art.py FILE HEADER" writes the file the program carries and its
art.gen.h; "--sheet DIR" pictures to look at."""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
from pen import Pen, bundle, cv, font, rgb  # noqa: E402

INK = 0x201430
TEAM = (0xe84444, 0x4488f0, 0x48c060, 0xf0b030)
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
SW, SH = 384, 240


def ramp(p, x0, y0, x1, y1, cols):
    """colours from top to bottom, chequered where they meet"""
    ys, xs = np.mgrid[y0:y1, x0:x1]
    t = (ys - y0) / max(y1 - y0 - 1, 1) * (len(cols) - 1)
    v = np.clip(np.floor(t + BAYER[ys % 4, xs % 4]), 0, len(cols) - 1).astype(int)
    p.a[y0:y1, x0:x1, :3] = np.array([rgb(c) for c in cols], np.uint8)[v]
    p.a[y0:y1, x0:x1, 3] = 255


def between(a, b, n):
    return [cv(a, b, i / (n - 1)) for i in range(n)]


# ---- the snails ----
BODY, BLUSH, SHADE, LIGHT = 0xf0d8a0, 0xf0a090, 0xc8a068, 0xfff4d0


def shell(p, x, y, c, turn=0, r=7.4):
    dark, lit = cv(c, INK, .42), cv(c, 0xffffff, .5)
    p.ball(c, x, y, r)
    p.ball(dark, x + 1, y + 2.4, r * .86, r * .62, over=[c])
    p.ball(c, x - .4, y - .8, r * .84, over=[dark])
    a = math.radians(turn)
    pts = []
    for k in range(13):                         # the curl
        b, q = a + k * .62, r * .74 * (1 - k / 15)
        pts.append((x + q * math.cos(b), y + q * math.sin(b)))
    p.line(dark, pts, 1.5, 1.1, over=[c])
    p.ball(lit, x - r * .34, y - r * .5, r * .3, r * .2, over=[c, dark])


def snail(team, pose):
    """28 x 24, looking right, its foot's middle at 14, 23. 0-3 crawling, 4 blinking, 5 taking aim (one eye shut), 6 ouch, 7 and 8 delighted, 9 in its shell"""
    p, c = Pen(28, 24), TEAM[team]
    w = (0, 1, 2, 1)[pose] if pose < 4 else 0
    if pose == 9:
        shell(p, 13, 14.6, c, 0, 8.4)
        p.box(INK, 16, 18, 6, 4)
        p.put(0xffffff, (18, 19), (18, 20), (21, 19), (21, 20))
        p.outline(INK)
        return p
    up = 2 if pose in (7, 8) else 0
    p.poly(BODY, [(2 + w, 23), (4, 20), (13, 18), (18, 14 - up), (24, 14 - up), (25, 18), (23, 21), (24 + w * .6, 23)])      # foot and neck
    p.line(SHADE, [(4, 22.6), (13, 22), (23, 22.6)], 1.2, over=[BODY])
    p.ball(BODY, 21.4, 13 - up, 4.3, 4)
    p.ball(LIGHT, 22.4, 11.6 - up, 2, 1.2, over=[BODY])
    shell(p, 10.6, 13.4 - (pose in (1, 3)) * .5, c, 0)
    tilt = {6: -3, 7: -1.4, 8: 1.4}.get(pose, 0)
    for k, x in enumerate((19.6, 24)):          # eyes on stalks
        top = 5.4 - up + (pose == 6) * 2.4 + (.8 if k and pose in (1, 2) else 0)
        ex = x + tilt * (.6 if k else 1)
        p.line(BODY, [(x, 11 - up), (ex, top + 2)], 1.7)
        if pose == 4 or (pose == 5 and k == 0) or pose in (7, 8):
            p.ball(BODY, ex, top, 2.4)
            p.line(INK, [(ex - 1.6, top + (pose > 6) * .8), (ex, top - (pose > 6) * .8), (ex + 1.6, top + (pose > 6) * .8)], 1.1)
        else:
            p.ball(0xffffff, ex, top, 2.7 if pose == 6 else 2.4)
            p.box(INK, ex + (0 if pose == 6 else .2), top - 1, 2, 2) if pose != 6 else p.put(INK, (ex, top))
    y = 15 - up
    if pose == 6:
        p.ball(0x802838, 22.6, y + .4, 1.6, 1.8)
    elif pose in (7, 8):
        p.poly(0x802838, [(20, y - .8), (25, y - 1.2), (24, y + 1.6), (21.4, y + 1.6)])
        p.box(0xf07080, 22, y + .6, 2, 1)
    else:
        p.line(0x904040, [(21, y + .4), (23, y + 1), (25, y - .4)], 1)
        p.put(BLUSH, (19, y - 1), (20, y - 1))
    p.outline(INK)
    return p


def rolling(team, k):
    p = Pen(20, 20)
    shell(p, 10, 10, TEAM[team], k * 90, 8)
    if k % 2:
        p.ball(BODY, (17, 3)[k == 3], (10, 11)[k == 3], 2)
    p.outline(INK)
    return p


def grave(team):
    p = Pen(20, 20)
    p.poly(0x8890a8, [(4, 19), (4, 8), (7, 3), (13, 3), (16, 8), (16, 19)])
    p.poly(0x687090, [(13, 3), (16, 8), (16, 19), (13.6, 19)], over=[0x8890a8])
    p.poly(0xb0b8d0, [(4, 19), (4, 8), (7, 3), (8, 3), (6, 8), (6, 19)], over=[0x8890a8])
    shell(p, 10, 9.6, TEAM[team], 0, 3.6)
    p.box(0x505870, 7, 15, 6, 1)
    p.ball(0x58b848, 4, 19, 3, 2)
    p.ball(0x58b848, 16, 19.4, 3, 1.6)
    p.outline(INK)
    return p


# ---- the weapons: 16 x 16, pointing right ----
def weapon(w):
    p = Pen(16, 16)
    if w == 0:                                  # the sprout, on its way
        p.poly(0x90a050, [(1, 5), (5, 7), (5, 10), (1, 12), (3, 8.4)])
        p.ball(0x48a040, 9, 8.4, 5)
        p.ball(0x78d058, 8, 6.6, 3, 2, over=True)
        p.line(0x2c7030, [(5, 10), (9, 8.4), (13, 9)], 1, over=True)
        p.line(0x2c7030, [(9, 8.4), (11, 5)], 1, over=True)
    elif w == 1:                                # an egg that has been in vinegar
        p.ball(0xe8e0b8, 8, 8.4, 5, 6)
        p.ball(0xfffce8, 6.6, 6, 1.7, 2.3, over=True)
        for x, y in ((9, 11), (11, 8), (8, 9), (10, 5)):
            p.put(0x90a860, (x, y))
        p.line(0x4c8c38, [(8, 3), (9, 1), (12, 1)], 1.3)
        p.put(0xffd040, (13, 1), (12, 0))
    elif w == 2:                                # the pea shooter
        p.box(0x88b8c8, 1, 6, 13, 4)
        p.box(0xd0f0f8, 1, 6, 13, 1)
        p.box(0x5888a0, 1, 9, 13, 1)
        p.ball(0x60c840, 14, 7.6, 1.8)
    elif w == 3:                                # a jar of gherkins
        p.box(0xb8e0d0, 3, 4, 10, 11)
        for x in (4, 7, 10):
            p.box(0x58903c, x, 6, 2, 8)
            p.box(0x88c058, x, 6, 1, 7)
        p.box(0xd04040, 3, 1, 10, 3)
        p.box(0xf07868, 3, 1, 10, 1)
        p.box(0xf0f0d8, 4, 9, 8, 3)
        p.box(0x6c8c50, 5, 10, 6, 1)
    elif w == 4:                                # his picture on the panel
        return Pen_crop(hedgehog(0), 16)
    elif w == 5:                                # a gull
        p.ball(0xffffff, 7, 9, 5, 3)
        p.ball(0xffffff, 12, 6, 2.6)
        p.poly(0x98a8c0, [(1, 8), (9, 7), (6, 12)])
        p.poly(0xf0a030, [(14, 5.6), (16, 7), (13.6, 7.6)])
        p.put(INK, (12, 5))
        p.box(0xf0a030, 7, 12, 1, 3)
        p.box(0xf0a030, 9, 12, 1, 3)
    elif w == 6:                                # salt
        p.poly(0xe8f0f8, [(4, 5), (12, 5), (13, 15), (3, 15)])
        p.poly(0xa8b8d0, [(10, 5), (12, 5), (13, 15), (10.6, 15)], over=True)
        p.ball(0xb0b8c8, 8, 4, 4, 3)
        p.put(INK, (6, 3), (8, 2), (10, 3))
        p.box(0x4068c0, 6, 8, 3, 1)
        p.box(0x4068c0, 6, 9, 1, 1)
        p.box(0x4068c0, 6, 10, 3, 1)
        p.box(0x4068c0, 8, 11, 1, 1)
        p.box(0x4068c0, 6, 12, 3, 1)
    elif w == 7:                                # a mallet
        p.line(0xd8a860, [(1, 14), (11, 5)], 2)
        p.poly(0xb86838, [(7, 3), (11, 0), (15, 6), (11, 9)])
        p.poly(0xe89858, [(7, 3), (11, 0), (12, 1.6), (8, 4.6)])
        p.line(0xe84444, [(9.6, 5), (13.4, 2.6)], 1.2, over=True)
    elif w == 8:                                # a saucer of beer
        p.poly(0x4878c0, [(1, 9), (15, 9), (12, 15), (4, 15)])
        p.box(0x88b0e8, 2, 10, 2, 1)
        p.ball(0xf0a830, 8, 9, 6.4, 1.8)
        for x, y in ((4, 8), (7, 7), (10, 8), (12, 8)):
            p.ball(0xfffce8, x, y, 1.6)
    elif w == 9:                                # a trowel
        p.poly(0xc0c8d8, [(6, 4), (12, 5), (15.6, 8.4), (12, 11), (6, 12)])
        p.poly(0xf0f4ff, [(6, 4), (12, 5), (15.6, 8.4), (7, 7.4)], over=True)
        p.box(0x8890a0, 4, 7, 3, 2)
        p.box(0xc84838, 0, 6, 5, 4)
        p.box(0xf08060, 0, 6, 5, 1)
    elif w == 10:                               # an envelope
        p.box(0xfff8e8, 1, 4, 14, 9)
        p.line(0xb0a090, [(1, 4), (8, 9), (15, 4)], 1)
        p.box(0xe04848, 11, 5, 3, 3)
        p.box(0xb0a090, 3, 11, 5, 1)
    elif w == 11:                               # lettuce
        p.ball(0x48b048, 8, 9, 6.6, 5.6)
        for x, y, c in ((4, 7, 0x80d860), (8, 5, 0x98e878), (12, 7, 0x80d860), (6, 11, 0x68c850), (11, 11, 0x68c850)):
            p.ball(c, x, y, 3, 2.6)
        p.line(0xe0f8c0, [(8, 14), (8, 6)], 1.1)
    elif w == 12:                               # a shell with a zip
        shell(p, 8, 8.6, 0x9888d0, 0, 6.6)
        p.line(0xf0e080, [(8, 2), (8, 15)], 1.2)
        p.put(0xffffff, (8, 5), (8, 9))
    else:                                       # The Big Cabbage
        p.ball(0x58b050, 8, 8.4, 7, 6.8)
        p.ball(0x88d870, 6.4, 6, 4, 3, over=True)
        for a in (20, 100, 160, 250, 320):
            p.line(0x2c7038, [(8, 9), (8 + 7 * math.cos(math.radians(a)), 9 + 6 * math.sin(math.radians(a)))], 1, over=True)
        p.put(INK, (6, 8), (10, 8))
        p.line(INK, [(5, 6), (7, 7)], 1)
        p.line(INK, [(9, 7), (11, 6)], 1)
    p.outline(INK)
    return p


def Pen_crop(q, n):
    p = Pen(n, n)
    im = Image.fromarray(q.a, "RGBA")
    p.a = np.asarray(im.crop((im.width - n, im.height - n, im.width, im.height))).copy()
    return p


def gherkin():
    p = Pen(12, 12)
    p.line(0x4c8838, [(3, 9), (6, 6), (9, 3)], 4.6)
    p.line(0x88c858, [(3, 7.6), (6, 4.6), (8, 2.8)], 1.4)
    p.put(0x2c5c28, (5, 8), (7, 6), (9, 5))
    p.outline(INK)
    return p


def dropping():
    p = Pen(10, 12)
    p.ball(0xf4f4e8, 5, 7, 3, 3.6)
    p.poly(0xf4f4e8, [(3, 6), (5, 0), (7, 6)])
    p.ball(0x98a080, 5.6, 8, 1.2)
    p.outline(INK)
    return p


def hedgehog(k):
    p = Pen(22, 16)
    for i in range(9):
        a = math.radians(178 + i * 22)
        p.poly(0x685040, [(9 + 6 * math.cos(a - .24), 10 + 6 * math.sin(a - .24)), (9 + 9.4 * math.cos(a), 10 + 8.6 * math.sin(a)), (9 + 6 * math.cos(a + .24), 10 + 6 * math.sin(a + .24))])
    p.ball(0x806048, 9, 10, 6.8, 5)
    p.poly(0xe8c090, [(13, 6.6), (17, 8), (21, 11.6), (17, 14), (12, 14)])
    p.box(INK, 20, 10, 2, 2)
    p.put(INK, (16, 9))
    p.put(0xffffff, (16, 8))
    for x in ((5, 13), (7, 11))[k]:
        p.box(0xb08860, x, 14, 2, 2)
    for x, y in ((5, 8), (8, 6), (11, 8), (8, 10)):
        p.put(0xc0a080, (x, y))
    p.outline(INK)
    return p


def gull(k):
    p = Pen(34, 24)
    p.ball(0xffffff, 16, 13, 8, 4)
    p.ball(0xffffff, 25, 10, 4)
    p.poly(0xf0a030, [(28, 9), (33.4, 11), (28, 12.6)])
    p.put(INK, (26, 9))
    p.line(INK, [(24, 7), (27, 8)], 1)
    p.poly(0xffffff, [(9, 12), (2, 10), (3, 15), (9, 15)])
    wing = [(11, 11), (19, 11), (13, 1), (6, 0)] if k == 0 else [(11, 12), (19, 12), (14, 23), (7, 23)]
    p.poly(0xb0c0d8, wing)
    p.poly(0x606880, [wing[3], wing[2], ((wing[2][0] + 14) / 2, (wing[2][1] * 2 + 12) / 3), ((wing[3][0] * 2 + 11) / 3, (wing[3][1] * 2 + 12) / 3)])
    p.outline(INK)
    return p


def parcel(landed):
    p = Pen(24, 34)
    if not landed:                              # it has an umbrella
        p.ball(0xe84878, 12, 9, 11, 8.6)
        p.box(0, 0, 9, 24, 9)
        p.a[9:18] = 0
        p.poly(0xfff0f0, [(9, 1), (15, 1), (16, 9), (8, 9)], over=[0xe84878])
        p.line(0x604838, [(12, 9), (12, 20)], 1.1)
    p.box(0xd8a060, 5, 20, 14, 13)
    p.box(0xf0c888, 5, 20, 14, 2)
    p.box(0xa87038, 16, 22, 3, 11)
    p.box(0xe84444, 11, 20, 2, 13)
    p.box(0xe84444, 5, 25, 14, 2)
    p.ball(0xe84444, 9.6, 19, 2.4, 1.6)
    p.ball(0xe84444, 14.4, 19, 2.4, 1.6)
    p.outline(INK)
    return p


def boom(k, big):
    n = 116 if big else 72
    p = Pen(n, n)
    rs, c = np.random.RandomState(3 + k), n / 2
    r = (.5, .8, .96, .9)[k] * c * .9
    if k < 3:
        for col, f in ((0xe04828, 1), (0xf89030, .84), (0xffd848, .62), (0xfffce0, .36)):
            f *= (1, .94, .72)[k]
            for i in range(11):
                a = i * math.tau / 11 + k
                p.ball(col, c + r * f * .62 * math.cos(a), c + r * f * .62 * math.sin(a), r * f * (.3 + .12 * rs.rand()))
            p.ball(col, c, c, r * f * .74)
    if k >= 2:
        for i in range(12):
            a, q = i * math.tau / 12 + .2, r * (.72 + .2 * rs.rand())
            p.ball((0x807888, 0x605870)[i % 2], c + q * math.cos(a), c + q * math.sin(a), r * (.2 if k == 2 else .13))
            p.ball(0xa8a0b0, c + q * math.cos(a) - 1, c + q * math.sin(a) - 1.6, r * (.12 if k == 2 else .07))
    return p


def aim():
    p = Pen(13, 13)
    p.ball(INK, 6.5, 6.5, 6.4)
    p.ball(0xffffff, 6.5, 6.5, 5.4)
    p.ball(0xe83838, 6.5, 6.5, 4.2)
    p.ball(0xffffff, 6.5, 6.5, 2.6)
    p.ball(0xe83838, 6.5, 6.5, 1.2)
    return p


def arrow():
    p = Pen(14, 14)
    p.poly(0xffe060, [(4, 0), (10, 0), (10, 6), (14, 6), (7, 14), (0, 6), (4, 6)])
    p.poly(0xf0a020, [(8, 0), (10, 0), (10, 6), (14, 6), (7, 14), (8, 8)], over=True)
    p.outline(INK)
    return p


# ---- the places ----
def cloud(p, x, y, k, c=0xffffff, s=0xd0e4f8):
    for dx, dy, r in ((-14, 2, 6), (-5, -2, 9), (7, -1, 8), (16, 3, 5)):
        p.ball(s, x + dx * k, y + dy * k + 1.6 * k, r * k)
    for dx, dy, r in ((-14, 1, 5.4), (-5, -3, 8.4), (7, -2, 7.4), (16, 2, 4.4)):
        p.ball(c, x + dx * k, y + dy * k, r * k)


def few(p, n=120):
    see = p.a[:, :, 3] > 0
    im = Image.fromarray(p.a[:, :, :3], "RGB").quantize(n, method=Image.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    p.a[see, :3] = np.asarray(im)[see]
    return p


def hills(p, base, amp, per, cols, seed, w=512):
    """a row of hills that joins itself at the sides"""
    rs = np.random.RandomState(seed)
    ph = [(k, rs.rand() * math.tau, amp / (1 + i * 1.4)) for i, k in enumerate(per)]
    for x in range(w):
        h = int(base + sum(a * math.sin(x * math.tau / w * k + f) for k, f, a in ph))
        for y in range(max(h, 0), p.h):
            p.a[y, x] = rgb(cols[0] if y < h + 2 else cols[1] if y < h + 9 + (x + y) % 2 * 2 else cols[2]) + (255,)


def sky(t):
    p = Pen(SW, SH)
    if t == 0:                                  # the garden, in June
        ramp(p, 0, 0, SW, SH, between(0x4c9cf0, 0xc8f0ff, 9))
        p.ball(0xfff8c0, 316, 40, 20)
        p.ball(0xffe878, 316, 40, 17)
        for x, y, k in ((60, 40, 1.4), (170, 70, 1), (260, 30, .8), (350, 96, 1.2), (110, 110, .7)):
            cloud(p, x, y, k)
    elif t == 1:                                # the seaside
        ramp(p, 0, 0, SW, 150, between(0x30b0e8, 0xf8f0c8, 9))
        ramp(p, 0, 150, SW, SH, between(0x2898c8, 0x50d0d0, 5))
        for i in range(60):
            p.box(0xb0f0f0, (i * 71) % SW, 153 + (i * 37) % 84, 5 + i % 9, 1)
        p.ball(0xffffe8, 70, 44, 18)
        p.ball(0xfff098, 70, 44, 15)
        cloud(p, 200, 50, 1.3)
        cloud(p, 310, 90, .9)
        for x, y, c in ((250, 140, 0xffffff), (120, 145, 0xf08060)):
            p.poly(c, [(x, y), (x, y - 22), (x + 14, y)])
            p.poly(0xe8e8f8, [(x - 2, y), (x - 2, y - 18), (x - 10, y)])
            p.poly(0x905038, [(x - 12, y + 2), (x + 16, y + 2), (x + 11, y + 7), (x - 8, y + 7)])
    elif t == 2:                                # the churchyard, by moonlight
        ramp(p, 0, 0, SW, SH, between(0x181040, 0x7848a0, 9))
        rs = np.random.RandomState(4)
        for _ in range(90):
            p.put((0xffffff, 0xc0b0f0)[rs.randint(2)], (rs.randint(SW), rs.randint(170)))
        p.ball(0xf8f0c8, 90, 56, 28)
        for x, y, r in ((80, 48, 5), (100, 64, 7), (96, 40, 3), (76, 68, 3)):
            p.ball(0xe0d0a0, x, y, r)
        for x, y in ((180, 60), (210, 44), (240, 80), (300, 50)):
            p.poly(0x100828, [(x - 9, y - 3), (x - 4, y - 1), (x, y - 3), (x + 4, y - 1), (x + 9, y - 3), (x + 4, y + 3), (x, y + 1), (x - 4, y + 3)])
    elif t == 3:                                # a birthday tea
        ramp(p, 0, 0, SW, SH, between(0xf878b0, 0xfff0d0, 9))
        for i in range(6):
            x = 30 + i * 66
            y = 40 + (i * 53) % 70
            c = (0x60b8f8, 0xf8e060, 0x90e080, 0xc088f0, 0xf87060, 0x60d8d0)[i]
            p.line(0xffffff, [(x, y + 16), (x + 3, y + 30), (x - 2, y + 46)], 1)
            p.ball(c, x, y, 12, 15)
            p.ball(cv(c, 0xffffff, .6), x - 4, y - 6, 3, 4)
            p.poly(c, [(x - 3, y + 18), (x, y + 14), (x + 3, y + 18)])
        for i in range(70):
            p.box((0xffffff, 0xf8e060, 0x90e8f0)[i % 3], (i * 97) % SW, (i * 61) % 200, 2, 2)
    else:                                       # the moon, which is cheese
        ramp(p, 0, 0, SW, SH, between(0x080818, 0x283070, 8))
        rs = np.random.RandomState(9)
        for _ in range(170):
            p.put((0xffffff, 0x90a8f0, 0xf8e0a0)[rs.randint(3)], (rs.randint(SW), rs.randint(SH)))
        p.ball(0x3078d0, 290, 64, 34)           # home
        p.ball(0x58b8f0, 284, 58, 25, 24, over=True)
        for x, y, a, b in ((278, 50, 11, 8), (298, 74, 12, 9), (308, 50, 6, 7), (276, 78, 6, 4)):
            p.ball(0x50b050, x, y, a, b, over=True)
        p.line(0xffffff, [(262, 60), (284, 55), (310, 62)], 3, over=True)
        p.line(0xf0e0b0, [(40, 30), (90, 48)], 1)
        p.ball(0xffffff, 92, 49, 1.6)
    return few(p)


def far(t):
    """512 x 130, joining itself: what is behind the land"""
    p = Pen(512, 130)
    if t == 0:
        hills(p, 50, 14, (2, 3, 5), (0xa8e0a0, 0x88c890, 0x78b888), 1)
        for i in range(9):
            x, y = 24 + i * 57, 62 + (i * 31) % 22
            p.ball(0x509868, x, y, 11, 13)
            p.ball(0x68b078, x - 3, y - 4, 7, 7)
            p.box(0x705040, x - 1, y + 12, 3, 9)
        for x in range(0, 512, 16):             # next door's fence
            p.poly(0xe8f0e8, [(x + 2, 128), (x + 2, 98), (x + 7, 92), (x + 12, 98), (x + 12, 128)])
            p.box(0xb8c8c8, x + 11, 99, 1, 30)
        p.box(0xd0dcd8, 0, 106, 512, 4)
    elif t == 1:
        hills(p, 96, 10, (1, 3, 4), (0xffe8a8, 0xf0d088, 0xe0b870), 2)
        for x in (60, 250, 400):                # palms and a hut or two
            p.line(0x906040, [(x, 104), (x + 5, 70), (x + 14, 44)], 5, 3)
            for a in (-160, -120, -60, -20, 20, 160):
                b = math.radians(a)
                p.line(0x389850, [(x + 14, 43), (x + 14 + 14 * math.cos(b), 40 + 12 * math.sin(b)), (x + 14 + 25 * math.cos(b), 50 + 12 * math.sin(b))], 5, 1.6)
        for x, c in ((130, 0xf07070), (156, 0x70b8f0), (182, 0xf8d860), (320, 0x80d890), (346, 0xf090c0)):
            p.poly(cv(c, INK, .25), [(x - 2, 78), (x + 10, 66), (x + 22, 78)])
            for k in range(5):
                p.box(c if k % 2 == 0 else 0xffffff, x + k * 4, 78, 4, 26)
            p.box(cv(c, INK, .4), x + 6, 86, 8, 18)
    elif t == 2:
        hills(p, 74, 12, (1, 2, 5), (0x503880, 0x3c2868, 0x302058), 3)
        p.box(0x281848, 330, 34, 60, 60)        # the church
        p.box(0x281848, 384, 10, 24, 84)
        p.poly(0x201040, [(380, 12), (396, -22), (412, 12)])
        p.poly(0x201040, [(324, 36), (336, 22), (384, 22), (384, 36)])
        for x, y in ((340, 50), (356, 50), (372, 50), (391, 30)):
            p.box(0xf8c850, x, y, 7, 13)
            p.ball(0xf8c850, x + 3.5, y, 3.5)
        for i in range(12):
            x, y = 14 + i * 26 + (i > 8) * 130, 84 + (i * 17) % 20
            p.box(0x685898, x, y, 11, 18)
            p.ball(0x685898, x + 5.5, y, 5.5)
            p.box(0x504080, x + 9, y, 2, 18)
        for x in (100, 470):
            p.line(0x201040, [(x, 110), (x + 2, 60), (x - 4, 30)], 7, 3)
            for q in ((-26, 24), (20, 16), (-14, 8), (26, 38)):
                p.line(0x201040, [(x + 1, 62), (x + q[0] * .5, 44), (x + q[0], q[1])], 3, 1)
    elif t == 3:
        for i, (x, h, c) in enumerate(((0, 60, 0xf8a0c8), (100, 78, 0xa0d8f8), (210, 56, 0xf8e088), (310, 84, 0xc0a0f0), (420, 64, 0x98e0b0))):
            p.box(c, x, 130 - h, 92, h)         # cakes on stands
            p.box(cv(c, INK, .18), x + 84, 130 - h, 8, h)
            for k in range(8):
                p.ball(0xfffaf0, x + 6 + k * 11.6, 130 - h, 7, 6 + (k * 5) % 6)
            p.box(cv(c, 0xffffff, .5), x, 130 - h // 2, 92, 4)
            for k in range(3):
                p.box((0x60b8f8, 0xf87070, 0xf8e060)[k], x + 20 + k * 24, 130 - h - 20, 3, 16)
                p.ball(0xffc040, x + 21.5 + k * 24, 130 - h - 23, 2, 3.4)
    else:
        hills(p, 66, 13, (2, 3, 7), (0xe8c860, 0xc8a048, 0xb08838), 5)
        for i in range(17):
            x, y, r = (i * 83) % 512, 92 + (i * 29) % 34, 4 + i % 5
            for d in (-512, 0, 512):
                p.ball(0x907028, x + d, y, r * 1.5, r * .8)
                p.ball(0xe8c860, x + d, y + 1.4, r * 1.3, r * .5)
        p.poly(0xe04848, [(236, 74), (244, 40), (252, 24), (260, 40), (268, 74)])   # somebody's rocket
        p.poly(0xffffff, [(243, 46), (246, 36), (258, 36), (261, 46)])
        p.ball(0x60c0f0, 252, 56, 4)
        p.poly(0xb03038, [(236, 74), (226, 86), (240, 80)])
        p.poly(0xb03038, [(268, 74), (278, 86), (264, 80)])
    return few(p, 80)


def dirt(t):
    """64 x 64, joining itself every way: the inside of the ground"""
    base, dark, lit = ((0x9c6438, 0x7c4c2c, 0xc08850), (0xe8c478, 0xcca058, 0xfce8a8), (0x584868, 0x403450, 0x786890), (0x8c5030, 0x6c3820, 0xb87040), (0xf0c848, 0xd8a030, 0xffe888))[t]
    p = Pen(64, 64)
    ramp(p, 0, 0, 64, 64, [base, base])
    rs = np.random.RandomState(20 + t)

    def lots(n, c, r0, r1, flat=.7):
        for _ in range(n):
            x, y, r = rs.randint(64), rs.randint(64), r0 + (r1 - r0) * rs.rand()
            for dx in (-64, 0, 64):
                for dy in (-64, 0, 64):
                    p.ball(c, x + dx, y + dy, r, r * flat)
    if t == 4:                                  # holes, being cheese
        lots(9, dark, 3, 8, 1)
        q = p.a.copy()
        m = np.all(q[:, :, :3] == rgb(dark), 2)
        low = m & ~np.roll(m, -2, 0)
        p.a[low, :3] = rgb(lit)
        p.a[m & ~np.roll(m, 1, 0), :3] = rgb(cv(dark, INK, .3))
    elif t == 3:                                # sponge, with a layer of jam
        lots(26, dark, .6, 1.8, 1)
        lots(16, lit, .6, 1.4, 1)
        for x in range(64):
            y = 30 + round(1.4 * math.sin(x * math.tau / 32))
            p.a[y:y + 5, x, :3] = rgb(0xfff0d8)
            p.a[y + 5:y + 10, x, :3] = rgb(0xe03858)
            p.a[y + 5, x, :3] = rgb(0xf87088)
    else:
        lots(22, dark, 1, 4)
        lots(20, lit, .7, 2)
        if t == 0:
            lots(4, 0xb0a898, 2, 3.6)
            lots(3, 0xe8a0a0, 1, 1.4, 1)
        if t == 1:
            for x, y in ((12, 14), (44, 40), (26, 52)):
                p.ball(0xf0a0a0, x, y, 3)
                p.line(0xc07070, [(x, y + 3), (x, y - 3)], 1)
        if t == 2:
            for x, y in ((14, 18), (46, 46)):
                p.line(0xe0d8c8, [(x - 5, y), (x + 5, y + 2)], 1.8)
                for q in (-6, 6):
                    p.ball(0xe0d8c8, x + q, y + (q > 0) * 2, 1.6)
    return p


TOPS = ((0x2c7828, 0x50b838, 0x90e858), (0xb88848, 0xf8dc98, 0xfff8d0), (0x284838, 0x487858, 0x78b078), (0xd04878, 0xf890b8, 0xffe0ec), (0xb07820, 0xf8dc70, 0xfffcc8))


def props(t):
    """things that stand on the ground, and are ground themselves"""
    out = []

    def new(w, h):
        out.append(Pen(w, h))
        return out[-1]
    if t == 0:
        p = new(44, 40)                         # a flowerpot, with its flower
        p.poly(0xd07040, [(10, 20), (34, 20), (30, 39), (14, 39)])
        p.poly(0xa04c28, [(28, 20), (34, 20), (30, 39), (26, 39)], over=[0xd07040])
        p.box(0xe88850, 8, 17, 28, 5)
        p.line(0x389038, [(22, 17), (22, 10)], 2)
        for a in range(0, 360, 60):
            p.ball(0xf8f8ff, 22 + 6 * math.cos(math.radians(a)), 7 + 5 * math.sin(math.radians(a)), 3.4)
        p.ball(0xf8c830, 22, 7, 3)
        p = new(46, 42)                         # a toadstool
        p.poly(0xf8f0d8, [(17, 20), (29, 20), (31, 41), (15, 41)])
        p.poly(0xd0c0a0, [(26, 20), (29, 20), (31, 41), (27, 41)], over=True)
        p.ball(0xe03838, 23, 17, 21, 15)
        low = p.a[24:]
        low[np.all(low[:, :, :3] == rgb(0xe03838), 2)] = 0
        p.poly(0xf8f0d8, [(17, 24), (29, 24), (31, 41), (15, 41)])
        p.poly(0xd0c0a0, [(26, 24), (29, 24), (31, 41), (27, 41)], over=True)
        for x, y, r in ((14, 11, 3), (26, 7, 4), (35, 15, 3), (22, 18, 2.4)):
            p.ball(0xffffff, x, y, r)
        p = new(58, 30)                         # a boot
        p.poly(0x58a048, [(6, 1), (24, 1), (25, 14), (44, 17), (52, 22), (52, 27), (6, 27)])
        p.poly(0x80c868, [(7, 2), (12, 2), (12, 24), (7, 24)], over=True)
        p.box(0x305828, 5, 25, 48, 4)
        p.box(0xe04848, 6, 1, 18, 3)
    elif t == 1:
        p = new(50, 34)                         # a sandcastle
        for x in (1, 19, 37):
            p.box(0xe0b060, x, 9 if x == 19 else 14, 12, 25)
            for k in (0, 5, 10):
                p.box(0xe0b060, x + k, 6 if x == 19 else 11, 2, 4)
        p.box(0xd0a050, 10, 21, 30, 13)
        p.ball(0x805028, 25, 33, 4, 7)
        p.box(0x806040, 24, 0, 1, 7)
        p.poly(0xe84848, [(25, 0), (33, 2), (25, 5)])
        p = new(34, 34)                         # a beach ball
        p.ball(0xffffff, 17, 17, 16)
        for a, c in ((0, 0xe84848), (120, 0x48a0f0), (240, 0xf8d040)):
            b = math.radians(a)
            p.poly(c, [(17, 17)] + [(17 + 17 * math.cos(b + i * .13), 17 + 17 * math.sin(b + i * .13)) for i in range(9)], over=True)
        p.ball(0xffffff, 17, 17, 3)
        p = new(52, 34)                         # a bucket and what's in it
        p.poly(0x48a0f0, [(8, 10), (36, 10), (32, 33), (12, 33)])
        p.poly(0x3070c0, [(29, 10), (36, 10), (32, 33), (27, 33)], over=True)
        p.line(0xf0f0f0, [(9, 11), (22, 1), (35, 11)], 1.6)
        p.ball(0xf8e0a0, 22, 10, 13, 3)
        p.line(0xe84848, [(40, 33), (45, 14), (47, 6)], 2.4)
        p.ball(0xe84848, 47, 5, 4, 5)
    elif t == 2:
        p = new(30, 36)                         # a stone
        p.poly(0x9890b0, [(3, 35), (3, 12), (8, 4), (22, 4), (27, 12), (27, 35)])
        p.poly(0x706888, [(22, 4), (27, 12), (27, 35), (23, 35)], over=True)
        g = font(True)
        x = 6
        for ch in "RIP":
            a = g[ord(ch) - 32]
            m = a[:, :, 3] > 0
            q = p.a[12:12 + a.shape[0], x:x + a.shape[1]]
            q[m] = rgb(0x504868) + (255,)
            x += a.shape[1]
        p = new(40, 34)                         # a pumpkin
        p.ball(0xe87820, 12, 20, 10, 13)
        p.ball(0xe87820, 28, 20, 10, 13)
        p.ball(0xf89838, 20, 20, 10, 14)
        p.line(0x487830, [(20, 7), (23, 1)], 3)
        p.poly(0xfff080, [(10, 19), (13, 13), (16, 19)])
        p.poly(0xfff080, [(24, 19), (27, 13), (30, 19)])
        p.poly(0xfff080, [(9, 23), (15, 25), (20, 24), (25, 25), (31, 23), (26, 30), (14, 30)])
        p = new(56, 26)                         # a bone
        p.line(0xf0e8d8, [(10, 13), (46, 13)], 8)
        for x in (8, 48):
            for y in (7, 19):
                p.ball(0xf0e8d8, x, y, 6)
        p.line(0xc8b8a8, [(12, 16), (44, 16)], 2, over=True)
    elif t == 3:
        p = new(44, 40)                         # a cupcake
        p.poly(0x60a8e8, [(8, 20), (36, 20), (31, 39), (13, 39)])
        for x in (13, 19, 25, 31):
            p.line(0x3878c0, [(x, 21), (22 + (x - 22) * .8, 38)], 1.2, over=True)
        for y, r in ((17, 17), (11, 13), (6, 8)):
            p.ball(0xfff0f8, 22, y, r, 5.4)
            p.line(0xf0b0d0, [(22 - r + 3, y + 3), (22, y + 4.4), (22 + r - 3, y + 3)], 1.2, over=True)
        p.ball(0xe02840, 22, 2.8, 3)
        p = new(26, 52)                         # a candle that is lit
        p.box(0xffffff, 8, 16, 10, 36)
        for y in range(16, 52, 10):
            p.poly(0xf06090, [(8, y + 6), (18, y), (18, y + 5), (8, y + 11)], over=True)
        p.box(INK, 12, 12, 1, 4)
        p.ball(0xf8a020, 12.5, 8, 4, 6)
        p.ball(0xfff080, 12.5, 9.6, 2, 3.4)
        p = new(46, 34)                         # a strawberry
        p.poly(0xe83048, [(4, 10), (14, 5), (32, 5), (42, 10), (36, 24), (23, 33), (10, 24)])
        for i in range(12):
            p.put(0xf8e080, (9 + (i * 13) % 28, 11 + (i * 7) % 15))
        p.poly(0x48b048, [(10, 8), (16, 1), (22, 5), (28, 0), (36, 8), (28, 9), (22, 12), (16, 9)])
    else:
        p = new(44, 34)                         # a wedge of something sharper
        p.poly(0xf8a838, [(2, 14), (40, 3), (42, 14)])
        p.box(0xf0c040, 2, 14, 40, 19)
        for x, y, r in ((12, 23, 4), (24, 28, 3), (33, 21, 4.4), (20, 18, 2)):
            p.ball(0xc89020, x, y, r)
        p = new(40, 40)                         # a lander
        p.poly(0xd8d8e8, [(10, 6), (30, 6), (35, 20), (5, 20)])
        p.poly(0xa0a0b8, [(24, 6), (30, 6), (35, 20), (27, 20)], over=True)
        p.box(0xf0b840, 6, 20, 28, 7)
        p.ball(0x60c0f0, 18, 13, 4)
        for s in (-1, 1):
            p.line(0xc0c0d0, [(20 + s * 12, 26), (20 + s * 17, 38)], 2.4)
            p.box(0xc0c0d0, 20 + s * 17 - 4, 37, 8, 3)
        p.box(0xe84848, 19, 0, 2, 6)
        p = new(24, 44)                         # a flag, somebody was here
        p.box(0xe0e0f0, 4, 1, 3, 43)
        p.poly(0x8858e0, [(7, 2), (23, 4), (22, 17), (7, 16)])
        shell(p, 14.4, 9.6, 0xf8c840, 0, 4.4)
    for p in out:
        p.outline(INK)
    return out


def water(t, k):
    """64 x 26, joining itself"""
    c = ((0x3088d8, 0x70c8f8, 0xffffff), (0x18a8b8, 0x60e0d8, 0xffffff), (0x409838, 0x90e050, 0xe0ff90), (0xe8b020, 0xf8dc60, 0xfffce0), (0x7038c0, 0xb078f0, 0xf0d8ff))[t]
    p = Pen(64, 26)
    for x in range(64):
        y = 5 + 2.4 * math.sin((x + k * 8) * math.tau / 32) + math.sin((x - k * 16) * math.tau / 64)
        for q in range(int(y), 26):
            d = q - int(y)
            p.a[q, x] = rgb(c[2] if d < 1 else c[1] if d < 3 or (d < 5 and (x + q) % 2) else c[0] if (q * 7 + (x + k * 8) // 9 * 5) % 23 else cv(c[0], c[1], .5)) + (255,)
    return p


def logo():
    """SLIME in slime, and PUNISHMENT beneath it"""
    glyphs = {"S": [[(10, 3), (8, 1), (3, 1), (1, 3), (1, 5.4), (3, 7), (8, 7), (10, 8.8), (10, 11), (8, 13), (3, 13), (1, 11)]], "L": [[(1, 1), (1, 13), (9, 13)]], "I": [[(1, 1), (1, 13)]],
              "M": [[(1, 13), (1, 1), (6.5, 8), (12, 1), (12, 13)]], "E": [[(9, 1), (1, 1), (1, 13), (9, 13)], [(1, 7), (7.4, 7)]], "P": [[(1, 13), (1, 1), (8, 1), (10, 3), (10, 6), (8, 8), (1, 8)]],
              "U": [[(1, 1), (1, 11), (3, 13), (8, 13), (10, 11), (10, 1)]], "N": [[(1, 13), (1, 1), (10, 13), (10, 1)]], "H": [[(1, 1), (1, 13)], [(10, 1), (10, 13)], [(1, 7), (10, 7)]], "T": [[(0, 1), (10, 1)], [(5, 1), (5, 13)]],
              "&": [[(10, 13), (3, 4), (4, 1.4), (7, 1.4), (8, 4), (2, 8), (1.4, 11), (4, 13), (7, 12.6), (10, 8.6)]]}
    wide = {"I": 2, "M": 13, "L": 9, "E": 9}
    w, h, z = 300, 92, 8
    p = Pen(w, h)

    def word(text, k, y0, wob):
        total = sum(wide.get(c, 11) + 3.6 for c in text) - 3.6
        x, out = (w / k - total) / 2, []
        for i, ch in enumerate(text):
            for st in glyphs[ch]:
                out.append([((x + a) * k, y0 + b * k + (wob if i % 2 else -wob)) for a, b in st])
            x += wide.get(ch, 11) + 3.6
        return out

    def strokes(q, lines, c, t, dx=0, dy=0, square=False):
        for pts in lines:
            def paint(d, pts=pts):
                v = [((a + dx) * z, (b + dy) * z) for a, b in pts]
                d.line(v, fill=255, width=int(t * z), joint="curve")
                for a, b in v:
                    (d.rectangle if square else d.ellipse)([a - t * z / 2, b - t * z / 2, a + t * z / 2, b + t * z / 2], fill=255)
            q.shape(c, paint)
    a, b = word("SLIME", 3.2, 5, 1.6), word("PUNISHMENT", 1.75, 60, .8)
    drips = [(52, 48, 15), (90, 50, 9), (118, 48, 18), (160, 50, 11), (196, 48, 20), (236, 50, 10)]
    for d in range(4):
        strokes(p, a, INK, 14, 0, d)
        strokes(p, b, INK, 8.6, 0, d, True)
    for x, y, n in drips:
        p.line(INK, [(x, y), (x, y + n)], 8)
    strokes(p, a, 0x2c8c30, 10.4, 0, 1.4)
    strokes(p, a, 0x60d040, 10.4)
    for x, y, n in drips:
        p.line(0x2c8c30, [(x + .6, y - 2), (x + .6, y + n)], 5)
        p.line(0x60d040, [(x, y - 4), (x, y + n - 1)], 4.4)
        p.ball(0x60d040, x, y + n, 2.8)
        p.ball(0xd8ffb0, x - 1, y + n - 1, 1)
    strokes(p, a, 0x98f060, 6, -.8, -1.4)
    strokes(p, a, 0xe0ffc0, 1.6, -2, -3)
    strokes(p, b, 0x982838, 5.6, 0, 1.6, True)
    strokes(p, b, 0xff7058, 5.6, 0, 0, True)
    g, x = font(True), w // 2 - 12
    m = np.all(p.a[:, :, :3] == rgb(0xff7058), 2)
    ys, xs = np.mgrid[0:h, 0:w]
    t = np.clip(np.floor((ys - 60) / 26 * 4 + BAYER[ys % 4, xs % 4]), 0, 4).astype(int)
    p.a[m, :3] = np.array([rgb(c) for c in between(0xffe8a0, 0xf05040, 5)], np.uint8)[t][m]
    q = Pen(40, 18)                             # the little word between
    x = 9
    for ch in "and":
        a = g[ord(ch) - 32]
        q.a[3:3 + a.shape[0], x:x + a.shape[1]][a[:, :, 3] > 0] = rgb(0xffffff) + (255,)
        x += a.shape[1]
    q.outline(INK), q.outline(INK)
    s = q.a[:, :, 3] > 0
    p.a[45:63, 12:52][s] = q.a[s]
    return p


def every():
    out = [("SNAIL", [snail(t, k).a for t in range(4) for k in range(10)]), ("ROLL", [rolling(t, k).a for t in range(4) for k in range(4)]), ("GRAVE", [grave(t).a for t in range(4)]),
           ("ARM", [weapon(w).a for w in range(14)]), ("GHERKIN", [gherkin().a]), ("DROPPING", [dropping().a]), ("HOG", [hedgehog(0).a, hedgehog(1).a]), ("GULL", [gull(0).a, gull(1).a]),
           ("PARCEL", [parcel(False).a, parcel(True).a]), ("BOOM", [boom(k, False).a for k in range(4)]), ("BIGBOOM", [boom(k, True).a for k in range(4)]), ("AIM", [aim().a]), ("ARROW", [arrow().a]),
           ("SKY", [sky(t).a for t in range(5)]), ("FAR", [far(t).a for t in range(5)]), ("DIRT", [dirt(t).a for t in range(5)]), ("PROP", [p.a for t in range(5) for p in props(t)]),
           ("WATER", [water(t, k).a for t in range(5) for k in range(4)]), ("LOGO", [logo().a]), ("FONT", font(True))]
    return out


def blob():
    return bundle(every())


if __name__ == "__main__":
    if sys.argv[1] == "--sheet":
        d = sys.argv[2]
        os.makedirs(d, exist_ok=True)
        for name, ps in every():
            if name == "FONT":
                continue
            cols = min({"SNAIL": 10, "SKY": 2, "FAR": 1, "ROLL": 8, "ARM": 7, "WATER": 4, "PROP": 3}.get(name, 5), len(ps))
            w, h = max(q.shape[1] for q in ps) + 2, max(q.shape[0] for q in ps) + 2
            im = Image.new("RGB", (cols * w, -(-len(ps) // cols) * h), (110, 150, 200))
            for i, q in enumerate(ps):
                a = Image.fromarray(q, "RGBA")
                im.paste(a, (i % cols * w, i // cols * h), a)
            k = 4 if w < 60 else 2 if w < 320 else 1
            im.resize((im.width * k, im.height * k), Image.NEAREST).save("%s/%s.png" % (d, name))
    else:
        data, names = blob()
        open(sys.argv[1], "wb").write(data)
        if len(sys.argv) > 2:
            tops = "static const unsigned ground_top[5][3] = { " + ", ".join("{ 0x%06x, 0x%06x, 0x%06x }" % t for t in TOPS) + " };\n"
            open(sys.argv[2], "w").write("/* Made by apps/slime/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % n for n in names) + ", P_COUNT = %d };\n" % struct.unpack(">I", data[:4])[0] + tops)
        print("slime art: %d KB" % (len(data) // 1024))
