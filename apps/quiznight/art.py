"""Quiz Night's pictures (original; 2.0): a pub on quiz night, its four regulars,
the board and the die, dot by dot on a screen of 384 x 240, as the sixteen bit
computers had it. "python3 art.py FILE HEADER" writes the file the program
carries and its art.gen.h; "--sheet DIR" pictures to look at."""
import math
import os
import re
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
from pen import Pen, bundle, cv, font, rgb  # noqa: E402

INK = 0x1a1024
CAT = (0x3c8ce0, 0xd8942a, 0x3cb468, 0xd84c9c, 0x8c60dc, 0xe86038)
WHO = (0xd83c38, 0x3c78e0, 0x38ac58, 0xf0b428)
W, H, CELL = 384, 240, 24
BX, BY = 6, 16
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def dither(p, x0, y0, x1, y1, a, b, down=True, steps=5):
    """from colour a to b, in steps with a chequer between them"""
    ys, xs = np.mgrid[y0:y1, x0:x1]
    t = (ys - y0) / max(y1 - y0 - 1, 1) if down else (xs - x0) / max(x1 - x0 - 1, 1)
    v = np.clip(np.floor(t * steps + BAYER[ys % 4, xs % 4]), 0, steps).astype(int)
    pal = np.array([rgb(cv(a, b, i / steps)) for i in range(steps + 1)], np.uint8)
    p.a[y0:y1, x0:x1, :3] = pal[v]
    p.a[y0:y1, x0:x1, 3] = 255


def light(p, x, y, rx, ry, col, much=.6, cone=False):
    """lamplight on what is there already, in steps"""
    ys, xs = np.mgrid[0:p.h, 0:p.w]
    d = np.sqrt(((xs - x) / rx) ** 2 + ((ys - y) / ry) ** 2)
    if cone:
        d = np.where(ys < y, 9, np.maximum(np.abs(xs - x) / (rx * (.25 + .75 * (ys - y) / ry)), (ys - y) / ry))
    v = np.clip(np.floor((1 - d) * 4 + BAYER[ys % 4, xs % 4]), 0, 4) / 4 * much
    base = p.a[:, :, :3].astype(float)
    out = base + (np.array(rgb(col)) - base) * v[:, :, None] * .5 + np.array(rgb(col)) * v[:, :, None] * .12
    p.a[:, :, :3] = np.clip(out, 0, 255).astype(np.uint8)


def few(p, n=200):                              # no more than so many colours
    im = Image.fromarray(p.a[:, :, :3], "RGB").quantize(n, method=Image.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    p.a[:, :, :3] = np.asarray(im)
    return p


# ---- the sorts of question ----
def mark(q, cat, x, y, c, dark):
    """a sort's sign on 16 x 16 dots, its corner at x, y"""
    def at(*pts):
        return [(x + a, y + b) for a, b in pts]
    if cat == 0:                                # a globe with land on it
        q.ball(c, x + 8, y + 8, 7)
        q.poly(dark, at((3, 4), (7, 2), (9, 4), (7, 7), (8, 10), (6, 13), (4, 10), (2, 8)))
        q.poly(dark, at((11, 5), (14, 6), (14.6, 9), (12, 12), (10.6, 9)))
    elif cat == 1:                              # an hourglass
        q.box(c, x + 2, y + 1, 12, 2)
        q.box(c, x + 2, y + 13, 12, 2)
        q.poly(c, at((3.4, 3), (12.6, 3), (12.6, 5), (9, 8), (12.6, 11), (12.6, 13), (3.4, 13), (3.4, 11), (7, 8), (3.4, 5)))
        q.poly(dark, at((5.4, 4.4), (10.6, 4.4), (8, 7)))
        q.poly(dark, at((5, 12.6), (11, 12.6), (8, 10.4)))
    elif cat == 2:                              # a flask
        q.box(c, x + 5, y + 1, 6, 2)
        q.poly(c, at((6, 2), (10, 2), (10, 6), (14, 13), (13, 15), (3, 15), (2, 13), (6, 6)))
        q.poly(dark, at((5, 10), (11, 10), (12.4, 13), (3.6, 13)))
        q.put(c, (x + 6, y + 11), (x + 9, y + 12), (x + 8, y + 10))
    elif cat == 3:                              # two notes
        q.ball(c, x + 4, y + 12.4, 2.8, 2.2)
        q.ball(c, x + 12, y + 11, 2.8, 2.2)
        q.box(c, x + 5, y + 3, 2, 10)
        q.box(c, x + 13, y + 2, 2, 9)
        q.poly(c, at((5, 3), (15, 1), (15, 5), (5, 7)))
    elif cat == 4:                              # an open book
        q.poly(c, at((8, 4), (5, 2.4), (1, 3), (1, 13), (5, 12.4), (8, 14), (11, 12.4), (15, 13), (15, 3), (11, 2.4)))
        q.box(dark, x + 7, y + 4, 2, 10)
        for k in (5, 7, 9):
            q.box(dark, x + 3, y + k, 3, 1)
            q.box(dark, x + 10, y + k, 3, 1)
    else:                                       # a cup
        q.poly(c, at((4, 1), (12, 1), (12, 6), (10, 9), (6, 9), (4, 6)))
        q.line(c, at((4, 2.6), (1.6, 3), (2, 6), (5, 7)), 1.3)
        q.line(c, at((12, 2.6), (14.4, 3), (14, 6), (11, 7)), 1.3)
        q.box(c, x + 7, y + 9, 2, 4)
        q.box(c, x + 4, y + 13, 8, 2)
        q.box(dark, x + 5, y + 3, 1, 3)


def paw(q, x, y, c):
    q.ball(c, x + 8, y + 11, 4, 3.2)
    for a, b in ((3, 7), (6.2, 3.6), (9.8, 3.6), (13, 7)):
        q.ball(c, x + a, y + b, 1.7, 2)


def star(q, x, y, c, r=7):
    q.poly(c, [(x + 8 + math.sin(i * math.pi / 5) * (r if i % 2 == 0 else r * .45), y + 8.4 - math.cos(i * math.pi / 5) * (r if i % 2 == 0 else r * .45)) for i in range(10)])


def bell(q, x, y, c, dark):
    q.ball(c, x + 8, y + 7, 5, 5.4)
    q.poly(c, [(x + 3, y + 7), (x + 13, y + 7), (x + 15, y + 12), (x + 1, y + 12)])
    q.ball(dark, x + 8, y + 13.4, 2, 1.4)
    q.box(c, x + 7, y, 2, 2)


def paw_sign():
    p = Pen(16, 16)
    paw(p, 0, 0, 0xffffff)
    p.outline(INK)
    return p


def icon(cat):
    p = Pen(16, 16)
    mark(p, cat, 0, 0, 0xffffff, cv(CAT[cat], 0x000000, .25))
    return p


def badge(cat, has):
    p = Pen(12, 12)
    c = CAT[cat] if has else 0x5c4a58
    p.ball(INK, 6, 6, 5.9)
    p.ball(c, 6, 6, 4.9)
    if has:
        p.ball(cv(c, 0xffffff, .5), 5, 4.4, 2.8, 2, over=True)
        p.ball(c, 6, 6.4, 2.6)
        star(p, -2, -2.4, 0xffffff, 3.2)
    else:
        p.ball(0x3c2e40, 6, 6, 3.4)
    return p


# ---- the regulars ----
SKIN = ((0xf4b890, 0xd08860), (0xf8cca8, 0xd89c80), (0xc88858, 0x985c38), (0x9c6440, 0x704028))


def eyes(p, x, y, pose, brow, wide=10):
    for s in (-1, 1):
        ex = x + s * wide / 2
        if pose in (1, 3):                      # shut; when glad they curve
            p.line(INK, [(ex - 2, y + (pose == 3)), (ex, y - (pose == 3)), (ex + 2, y + (pose == 3))], 1.1)
        else:
            p.box(0xffffff, ex - 2, y - 2, 4, 4)
            dx, dy = (1, -2) if pose == 2 else (0, 0) if pose == 4 else (-.5 + .5 * (s < 0), -1)
            p.box(INK, ex - 1 + dx, y + dy, 2, 2)
        up = -5 - (pose in (2, 3)) + (pose == 4)
        p.line(brow, [(ex - 2.6, y + up + (1.6 if pose == 4 and s < 0 else 0) + (0 if pose != 4 else 0)), (ex + 2.6, y + up + (1.6 if pose == 4 and s > 0 else 0))], 1.5)


def mouth(p, x, y, pose, dark=0x8c2c34):
    if pose == 3:
        p.poly(dark, [(x - 4.4, y - 1), (x + 4.4, y - 1), (x + 3, y + 3), (x, y + 4), (x - 3, y + 3)])
        p.box(0xffffff, x - 3, y - 1, 6, 1)
        p.box(0xf08080, x - 1, y + 2, 3, 1)
    elif pose == 4:
        p.line(dark, [(x - 3.4, y + 2), (x, y), (x + 3.4, y + 2)], 1.2)
    elif pose == 2:
        p.box(dark, x - 1, y, 3, 1)
    else:
        p.line(dark, [(x - 3.4, y), (x, y + 1.6), (x + 3.4, y)], 1.2)


def body(p, c, pose, skin):
    dark, lit = cv(c, INK, .35), cv(c, 0xffffff, .3)
    p.poly(c, [(8, 58), (9, 47), (15, 41), (22, 38), (34, 38), (41, 41), (47, 47), (48, 58)])
    p.poly(dark, [(41, 41), (47, 47), (48, 58), (42, 58), (41, 50)], over=[c])
    p.poly(lit, [(9, 47), (15, 41), (19, 39.6), (15, 45), (13, 50)], over=[c])
    p.poly(skin[1], [(23, 33), (33, 33), (33, 39), (28, 42), (23, 39)])


def arms(p, c, pose, skin):
    dark = cv(c, INK, .35)
    if pose == 3:                               # hands in the air
        for s in (-1, 1):
            x = 28 + s * 19
            p.line(dark, [(28 + s * 16, 48), (28 + s * 23, 38), (x, 20)], 8)
            p.line(c, [(28 + s * 15.4, 47), (28 + s * 22, 37), (x - s * .6, 20)], 6.4)
            p.ball(skin[0], x, 14, 4.2, 4.6)
            p.line(skin[1], [(x - 2, 15), (x + 2, 15)], 1)
    elif pose == 2:                             # a hand to the chin
        p.line(dark, [(42, 56), (45, 48), (36, 40)], 8)
        p.line(c, [(41.6, 56), (44.4, 48), (36, 40.6)], 6.4)
        p.ball(skin[0], 33, 36, 4.4, 3.6)
        p.line(skin[1], [(30, 37), (33, 38), (36, 37)], 1)


def head(p, skin, w=11.5, h=13):
    p.ball(skin[1], 28 - w, 23, 2.6, 3.4)
    p.ball(skin[1], 28 + w, 23, 2.6, 3.4)
    p.ball(skin[0], 28, 23, w, h)
    p.ball(skin[1], 28, 38, w, 5.4, over=[skin[0]])
    p.line(skin[1], [(28 + w - 1, 16), (28 + w - .6, 24), (28 + w - 3, 31)], 2.4, over=[skin[0]])


def guest(n, pose):
    p, s = Pen(56, 58), SKIN[n]
    if n == 0:                                  # Red: flat cap, a beard like a hedge
        body(p, 0xc83434, pose, s)
        for x in range(12, 46, 6):
            p.box(0xe8b0a0, x, 51, 3, 2)
        head(p, s, 12)
        p.ball(0xb85820, 28, 33, 12.4, 9)
        p.ball(s[0], 28, 25, 8.4, 5)
        p.ball(0xd87830, 23, 34, 5, 4, over=[0xb85820])
        p.line(0x883c14, [(24, 37), (25, 41)], 1.2, over=[0xb85820, 0xd87830])
        p.line(0x883c14, [(32, 36), (31, 41)], 1.2, over=[0xb85820, 0xd87830])
        p.ball(0xb85820, 24, 28.8, 5, 2)
        p.ball(0xb85820, 32, 28.8, 5, 2)
        p.ball(0xe89868, 28, 25.6, 2.8, 2.4)
        eyes(p, 28, 21, pose, 0x98481c)
        mouth(p, 28, 31, pose, 0x701c20)
        p.ball(0x485068, 27, 12, 14, 7)
        p.poly(0x343a50, [(12, 13), (42, 13), (45, 16), (40, 17), (14, 16)])
        for x, y in ((18, 9), (24, 7), (30, 7), (36, 9), (21, 12), (27, 11), (33, 11)):
            p.box(0x6c7898, x, y, 2, 1)
        p.ball(0x6c7898, 27, 6, 1.6, 1.2)
    elif n == 1:                                # Blue: a tall blue rinse, wings on her glasses
        p.ball(0x6c90d8, 28, 14, 15, 14)
        body(p, 0x3468c8, pose, s)
        for x, y in ((21, 40), (24, 42), (28, 43), (32, 42), (35, 40)):
            p.ball(0xfff8f0, x, y, 1.6)
        head(p, s, 11)
        p.ball(0x6c90d8, 28, 9.4, 14, 8)
        p.ball(0x6c90d8, 16.6, 18, 3.6, 8)
        p.ball(0x6c90d8, 39.4, 18, 3.6, 8)
        p.ball(0xa8c4f8, 23, 5.6, 6, 3, turn=-20, over=[0x6c90d8])
        for x0, y0, x1, y1 in ((18, 12, 26, 9), (28, 12, 37, 10), (30, 4, 38, 7), (15, 16, 16, 24), (40, 16, 40, 24)):
            p.line(0x4868b0, [(x0, y0), ((x0 + x1) / 2, min(y0, y1) - 1), (x1, y1)], 1, over=[0x6c90d8])
        eyes(p, 28, 22, pose, 0x4868b0)
        for q in (-1, 1):
            x = 28 + q * 5
            p.line(0xd83878, [(x - q * 4, 20), (x - q * 3.6, 24.6), (x + q * 2.4, 25), (x + q * 4, 21), (x + q * 6.4, 18), (x - q * 4, 19.4)], 1.1)
        p.box(0xd83878, 26, 20, 4, 1)
        p.ball(0xf09c98, 20.4, 28, 2.4, 1.5)
        p.ball(0xf09c98, 35.6, 28, 2.4, 1.5)
        p.box(s[1], 27, 26, 2, 1)
        mouth(p, 28, 31, pose, 0xc82050)
        p.ball(0xffe070, 16.6, 27.6, 1.5)
        p.ball(0xffe070, 39.4, 27.6, 1.5)
    elif n == 2:                                # Green: a mohican and a denim jacket
        body(p, 0x4c6488, pose, s)
        p.poly(0x282430, [(22, 38), (34, 38), (32, 58), (24, 58)])
        p.poly(0x6c88b0, [(15, 41), (22, 37), (24, 50), (19, 46)])
        p.poly(0x3c5070, [(41, 41), (34, 37), (32, 50), (37, 46)])
        p.ball(0xf0e040, 15, 51, 2)
        p.ball(0xe84860, 41, 52, 2)
        p.put(0xffffff, (27, 47), (28, 47), (26, 48), (29, 48), (27, 50), (28, 50))
        head(p, s, 11)
        p.ball(cv(s[0], INK, .25), 28, 11.4, 10, 3.4, over=[s[0]])
        for k, (x, y) in enumerate(((21.6, 7), (24.6, 1.6), (28, 0), (31.4, 1.6), (34.4, 7))):
            p.poly(0x38b058 if k % 2 else 0x68e070, [(28 + (x - 28) * .35 - 2.6, 13), (x - 1.4, y + 1), (x + 1, y), (28 + (x - 28) * .35 + 2.6, 13)])
        p.line(0x1c7840, [(28, 4), (28, 12)], 1)
        eyes(p, 28, 21.6, pose, 0x402418)
        p.put(0xe8f0f8, (38, 18), (38, 20), (39, 26), (39, 27))
        p.line(s[1], [(27, 23), (26.4, 26.4), (29, 26.8)], 1.1)
        p.put(0xe8f0f8, (29, 27))
        mouth(p, 28, 31, pose)
        p.box(0x5c3820, 27, 35, 2, 2)
    else:                                       # Gold: curls and hoops
        for x, y, r in ((16, 15, 7), (40, 15, 7), (20, 8, 7), (36, 8, 7), (28, 6, 7), (14, 23, 6), (42, 23, 6), (15, 31, 5.4), (41, 31, 5.4)):
            p.ball(0x3c2030, x, y, r)
        for x, y in ((14, 13), (20, 5), (28, 3), (37, 6), (42, 14), (13, 22), (14, 30), (24, 9), (33, 9)):
            p.line(0x744058, [(x - 2, y + 1), (x, y - 1), (x + 2, y)], 1.1, over=[0x3c2030])
        body(p, 0xe8a820, pose, s)
        for x in range(10, 47, 4):
            p.box(0xfff0b0, x, 50 + (x // 4) % 2, 2, 1)
            p.box(0xb87010, x + 1, 53 + (x // 4) % 2, 2, 1)
        head(p, s, 11)
        for x, y, r in ((21, 12, 4), (27, 10.4, 4), (33, 11.4, 4), (37, 14, 3)):
            p.ball(0x3c2030, x, y, r)
        p.line(0x744058, [(20, 11), (22, 9.4), (25, 9.6)], 1.1)
        eyes(p, 28, 22, pose, 0x2c1420)
        p.line(s[1], [(28.6, 23), (28, 27), (30, 27)], 1.1)
        mouth(p, 28, 31, pose, 0xb02840)
        for q in (-1, 1):
            p.line(0xffd850, [(28 + q * 12, 27), (28 + q * 14, 30), (28 + q * 12, 33), (28 + q * 10.4, 30), (28 + q * 12, 27)], 1.1)
    arms(p, (0xc83434, 0x3468c8, 0x4c6488, 0xe8a820)[n], pose, s)
    p.outline(INK)
    if pose == 4:                               # a bead of worry
        p.box(0x90d8ff, 41, 12, 2, 4)
        p.put(0xffffff, (41, 13))
    return p


def stool():
    p = Pen(56, 58)
    p.poly(0x5c3420, [(18, 40), (22, 40), (16, 58), (12, 58)])
    p.poly(0x5c3420, [(34, 40), (38, 40), (44, 58), (40, 58)])
    p.box(0x44241a, 16, 50, 24, 2)
    p.ball(0x7c1c30, 28, 38, 14, 4)
    p.ball(0xb03448, 28, 36.6, 14, 3.4)
    p.ball(0xe07080, 23, 35.6, 6, 1.1)
    p.outline(INK)
    return p


def pawn(n, step):
    c, s = WHO[n], SKIN[n]
    hair = (0x485068, 0x6c90d8, 0x50c868, 0x3c2030)[n]
    p = Pen(16, 22)
    y = -step
    p.poly(c, [(4, 19), (5, 12 + y), (11, 12 + y), (12, 19)])
    p.poly(cv(c, INK, .35), [(9.4, 12 + y), (11, 12 + y), (12, 19), (9.6, 19)], over=[c])
    if step:
        p.box(INK, 4, 19, 3, 2)
        p.box(INK, 10, 18, 3, 2)
    else:
        p.box(INK, 5, 19, 2, 2)
        p.box(INK, 9, 19, 2, 2)
    p.ball(s[0], 8, 8 + y, 4)
    if n == 0:
        p.ball(0xb85820, 8, 10.4 + y, 3.6, 2.2)
        p.ball(hair, 8, 5 + y, 5, 2.2)
    elif n == 1:
        p.ball(hair, 8, 4.4 + y, 4.6, 3.4)
    elif n == 2:
        p.poly(hair, [(6.4, 6 + y), (6, 1 + y), (8, 2 + y), (10, 1 + y), (9.6, 6 + y)])
    else:
        for a, b in ((4, 7), (12, 7), (6, 4), (10, 4)):
            p.ball(hair, a, b + y, 2.4)
    p.put(INK, (6, 8 + y), (9, 8 + y))
    p.outline(INK)
    return p


# ---- the die, still and in the air ----
def die(n):
    p = Pen(44, 44)
    p.poly(0xf8f0e0, [(4, 13), (14, 5), (40, 5), (30, 13)])
    p.poly(0xb0a4b0, [(30, 13), (40, 5), (40, 31), (30, 39)])
    p.box(0xe4d8cc, 4, 13, 26, 26)
    p.box(0xffffff, 4, 13, 26, 2)
    p.box(0xffffff, 4, 13, 2, 26)
    dots = ((), (4,), (0, 8), (0, 4, 8), (0, 2, 6, 8), (0, 2, 4, 6, 8), (0, 2, 3, 5, 6, 8))
    for i in dots[n]:
        p.ball(0xa01c28, 9 + i % 3 * 8, 18 + i // 3 * 8, 2.7)
        p.put(0xe86060, (8 + i % 3 * 8, 17 + i // 3 * 8))
    top, side = n % 6 + 1, (n + 2) % 6 + 1
    for i in dots[top if top != n else side]:
        u, v = i % 3 / 2, i // 3 / 2
        p.ball(0xa01c28, 12 + u * 17 + (1 - v) * 5 - 1, 11 - (1 - v) * 4.4, 1.9, .8)
    for i in dots[side if side != top else 2]:
        u, v = i % 3 / 2, i // 3 / 2
        p.ball(0x741420, 32.4 + u * 5.4, 16 + v * 16 - u * 4.6, .9, 1.7)
    p.outline(INK)
    return p


def tumble(k):
    p = Pen(44, 44)
    a = k * 22.5 + 11
    pts = [(22 + 17 * math.cos(math.radians(a + 90 * i)), 22 + 17 * math.sin(math.radians(a + 90 * i))) for i in range(4)]
    p.poly(0xe4d8cc, pts)
    c = (22, 22)
    near = [(x + (c[0] - x) * .22, y + (c[1] - y) * .22) for x, y in pts]
    p.poly(0xb0a4b0, [pts[0], pts[1], near[1], near[0]], over=True)
    p.poly(0xffffff, [pts[2], pts[3], near[3], near[2]], over=True)
    for i in range((1, 3, 2, 5)[k]):
        b = math.radians(a + i * 72)
        r = 0 if i == 0 else 7
        p.ball(0xa01c28, 22 + r * math.cos(b), 22 + r * math.sin(b), 2.4)
    p.outline(INK)
    return p


# ---- the pub ----
def bottle(p, x, base, c, k):
    h = (22, 18, 25, 20)[k % 4]
    w = (6, 8, 5, 7)[k % 4]
    lit, dark = cv(c, 0xffffff, .45), cv(c, INK, .4)
    p.box(c, x, base - h * 2 // 3, w, h * 2 // 3)
    p.box(c, x + w // 2 - 1, base - h, 3, h // 2)
    p.box(dark, x + w - 1, base - h * 2 // 3, 1, h * 2 // 3)
    p.box(lit, x + 1, base - h * 2 // 3 + 1, 1, h // 2)
    p.box((0xf0e0b0, 0xe8e8e0, 0xd8b878)[k % 3], x + 1, base - h * 2 // 5, w - 2, h // 5)
    p.box((0xe0a030, 0xb02030, 0x303040)[k % 3], x + w // 2 - 1, base - h, 3, 2)


def wall(p):
    dither(p, 0, 0, W, 152, 0x4a1a38, 0x74284a)
    motif = ["..#..", ".###.", "##.##", ".###.", "..#..", ".#.#.", "#...#"]
    for gy, y in enumerate(range(18, 146, 14)):
        for x in range((gy % 2) * 9 - 4, W, 18):
            for r, row in enumerate(motif):
                for k, ch in enumerate(row):
                    if ch == "#" and 0 <= x + k < W:
                        p.a[y + r, x + k, :3] = rgb(cv(0x8c3858, 0x74284a, 1 - y / 200))


def panelling(p, top):
    dither(p, 0, top, W, H, 0x6c3c20, 0x3c1c18)
    p.box(0xa8683a, 0, top, W, 2)
    p.box(0xd0905a, 0, top, W, 1)
    p.box(0x2c1418, 0, top + 5, W, 1)
    for x in range(-8, W, 40):
        p.box(0x2c1418, x, top + 12, 34, 1)
        p.box(0x2c1418, x, top + 12, 1, H)
        p.box(0x94583a, x + 33, top + 13, 1, H)
        dither(p, max(x + 2, 0), top + 14, min(x + 32, W), H, 0x7c4828, 0x4c281c)


def pub():
    p = Pen(W, H)
    wall(p)
    panelling(p, 150)
    # the window, with London in it
    p.box(0x3c1c18, 14, 34, 62, 78)
    p.box(0x8c5430, 15, 35, 60, 76)
    dither(p, 19, 39, 71, 107, 0x141440, 0x4c4c98)
    p.ball(0xfff4c8, 58, 52, 7)
    p.ball(0xe0d098, 56, 54, 2)
    p.ball(0xe0d098, 60, 49, 1.4)
    for x, y in ((24, 46), (33, 43), (41, 50), (28, 58), (47, 60), (65, 66)):
        p.put(0xffffff, (x, y))
    for x, y, w in ((19, 88, 11), (30, 82, 9), (39, 90, 12), (51, 84, 10), (61, 92, 10)):
        p.box(0x1c1838, x, y, w, 107 - y)
        p.poly(0x1c1838, [(x, y), (x + w / 2, y - 5), (x + w, y)])
        for k in range(2):
            if (x + k) % 3:
                p.box(0xf8c858, x + 2 + k * 4, y + 5 + k * 4, 2, 2)
    p.box(0x8c5430, 44, 39, 2, 68)
    p.box(0x8c5430, 19, 71, 52, 2)
    p.box(0xc88850, 12, 111, 66, 4)
    p.box(0x3c1c18, 12, 115, 66, 1)
    for s, x in ((1, 12), (-1, 78)):            # curtains
        p.poly(0x982c3c, [(x, 30), (x + s * 14, 30), (x + s * 9, 60), (x + s * 3, 78), (x + s * 9, 110), (x, 110)])
        for k in (3, 7):
            p.line(0x6c1c30, [(x + s * k, 31), (x + s * k * .8, 60), (x + s * 2, 78), (x + s * k * .8, 110)], 1.2, over=[0x982c3c])
        p.box(0xf0c050, min(x, x + s * 5), 77, 5, 2)
    p.box(0xe0a840, 8, 28, 74, 2)
    # behind the bar
    p.box(0x2c1418, 96, 28, 192, 118)
    p.box(0x7c4828, 98, 30, 188, 116)
    p.box(0xa8683a, 98, 30, 188, 2)
    dither(p, 104, 36, 280, 146, 0x2c3458, 0x5c5c90)
    for k in range(5):                          # a mirror's streaks
        p.line(0x7484b8, [(118 + k * 34, 40), (106 + k * 34, 70)], 2, over=None)
    cols = (0x2c8c4c, 0xc88028, 0x9c3040, 0x3c68b8, 0xd8c8a0, 0x6c3c8c, 0x48a898, 0xe0a040)
    for row, base in enumerate((70, 106, 142)):
        x, k = 109, row * 3
        while x < 270:
            if (k * 5 + row) % 7 == 3:          # glasses upside down
                p.box(0xb8d0e8, x, base - 11, 7, 7)
                p.box(0xe8f8ff, x + 1, base - 10, 1, 5)
                p.box(0xb8d0e8, x + 3, base - 4, 1, 3)
                p.box(0xb8d0e8, x + 1, base - 1, 5, 1)
            else:
                bottle(p, x, base, cols[(k * 3 + row) % 8], k)
            x += 11
            k += 1
        p.box(0xc88850, 102, base, 180, 2)
        p.box(0x5c3420, 102, base + 2, 180, 3)
    # the dartboard
    p.ball(0x2c1418, 334, 72, 31)
    p.ball(0x5c3420, 334, 72, 30)
    p.ball(0x181420, 334, 72, 25)
    for k in range(20):
        a0, a1 = math.radians(k * 18 - 9), math.radians(k * 18 + 9)
        for r0, r1, c in ((0, 20, (0xe8dcb8, 0x282430)[k % 2]), (18, 20, (0x38a050, 0xc83038)[k % 2]), (10, 12, (0x38a050, 0xc83038)[k % 2])):
            p.poly(c, [(334 + r * math.sin(a), 72 - r * math.cos(a)) for r, a in ((r0, a0), (r1, a0), (r1, a1), (r0, a1))])
    p.ball(0x38a050, 334, 72, 3)
    p.ball(0xe83840, 334, 72, 1.6)
    for x, y, c in ((338, 60, 0xf0c040), (326, 78, 0x60b0f0)):
        p.line(0xd8d8e8, [(x, y), (x + 5, y + 3)], 1)
        p.poly(c, [(x + 5, y + 1), (x + 10, y + 3), (x + 8, y + 7), (x + 5, y + 4)])
    # the slate under it
    p.box(0x3c1c18, 305, 110, 60, 34)
    p.box(0x94583a, 306, 111, 58, 32)
    p.box(0x24302c, 309, 114, 52, 26)
    g = font()

    def chalk(x, y, s, c):
        for ch in s:
            a = g[ord(ch) - 32]
            m = a[:, :, 3] > 0
            p.a[y:y + a.shape[0], x:x + a.shape[1]][m] = rgb(c) + (255,)
            x += a.shape[1]
    chalk(320, 114, "QUIZ", 0xf0f0e0)
    chalk(312, 126, "Tonight!", 0xf8d070)
    # flags along the top
    for k in range(-1, 17):
        x, y = k * 24, 6
        p.line(0xe8d8c0, [(x, y), (x + 12, y + 4), (x + 24, y)], 1)
        p.poly(CAT[k % 6], [(x + 4, y + 3), (x + 14, y + 4.6), (x + 9, y + 15)])
        p.poly(CAT[(k + 3) % 6], [(x + 15, y + 4.6), (x + 24, y + 1.6), (x + 20.6, y + 13)])
    for x in (86, 192, 298):                    # the lamps
        light(p, x, 26, 92, 150, 0xffc870, .85, cone=True)
        light(p, x, 28, 52, 44, 0xffd890, .7)
        p.box(0x181018, x, 0, 1, 14)
        p.poly(0x1c6c4c, [(x - 5, 14), (x + 6, 14), (x + 15, 25), (x - 14, 25)])
        p.poly(0x48b080, [(x - 5, 14), (x - 1, 14), (x - 7, 25), (x - 14, 25)])
        p.box(0xe0c050, x - 14, 25, 29, 1)
        p.ball(0xfff8d0, x + .5, 26.6, 5, 2.6)
    return few(p)


# ---- the table with the board on it ----
SQUARES = (6, 0, 1, 2, 9, 3, 4, 5, 0, 7, 1, 2, 3, 4, 5, 8, 0, 1, 2, 3, 8, 4, 5, 0, 9, 1, 2, 3, 4, 5)


def where(i):
    c = i if i < 10 else 9 if i < 15 else 24 - i if i < 25 else 0
    r = 0 if i < 10 else i - 9 if i < 15 else 6 if i < 25 else 30 - i
    return BX + c * CELL, BY + r * CELL


def tile(p, x, y, c):
    p.box(INK, x, y, 24, 24)
    p.box(c, x + 1, y + 1, 22, 22)
    p.box(cv(c, 0xffffff, .5), x + 1, y + 1, 22, 2)
    p.box(cv(c, 0xffffff, .3), x + 1, y + 1, 2, 22)
    p.box(cv(c, INK, .45), x + 1, y + 21, 22, 2)
    p.box(cv(c, INK, .3), x + 21, y + 3, 2, 20)


def table():
    p = Pen(W, H)
    rs = np.random.RandomState(4)
    for k in range(8):
        y = k * 30
        c = cv(0x70401f, 0x5a3018, (k * 5 % 4) / 3)
        dither(p, 0, y, W, y + 30, cv(c, 0xffffff, .08), cv(c, INK, .15), steps=3)
        for _ in range(26):                     # the grain
            gx, gy = rs.randint(-20, W), y + rs.randint(2, 28)
            p.box(cv(c, INK, .28), gx, gy, rs.randint(8, 46), 1)
        p.box(0x2c1410, 0, y + 29, W, 1)
        p.box(cv(c, 0xffffff, .2), 0, y, W, 1)
        for gx in (60 + k * 83 % 240, 330 - k * 47 % 90):
            p.box(0x2c1410, gx, y, 1, 30)
    x0, y0, w, h = BX - 5, BY - 5, 250, 178
    p.box(0x24100c, x0 + 3, y0 + 4, w, h)       # its shadow, the frame
    p.box(INK, x0, y0, w, h)
    p.box(0xe0a840, x0 + 1, y0 + 1, w - 2, h - 2)
    p.box(0xffe090, x0 + 1, y0 + 1, w - 2, 1)
    p.box(0xffe090, x0 + 1, y0 + 1, 1, h - 2)
    p.box(0xa06820, x0 + 2, y0 + h - 3, w - 3, 2)
    p.box(0xa06820, x0 + w - 3, y0 + 2, 2, h - 3)
    dither(p, BX + CELL, BY + CELL, BX + 9 * CELL, BY + 6 * CELL, 0x1c5850, 0x103438)
    for y in range(BY + CELL, BY + 6 * CELL):
        for x in range(BX + CELL, BX + 9 * CELL):
            if (x + y) % 16 == 0 or (x - y) % 16 == 0:
                p.a[y, x, :3] = rgb(0x246860)
    q0, q1, q2, q3 = BX + CELL, BY + CELL, 8 * CELL, 5 * CELL
    p.box(INK, q0, q1, q2, 2)
    p.box(INK, q0, q1, 2, q3)
    p.box(0x348878, q0, q1 + q3 - 1, q2, 1)
    p.box(0x348878, q0 + q2 - 1, q1, 1, q3)
    for i, s in enumerate(SQUARES):
        x, y = where(i)
        c = CAT[s] if s < 6 else (0xf0e4c8, 0xf8cc40, 0xf4f0ff, 0x3c3854)[s - 6]
        tile(p, x, y, c)
        if s < 6:
            mark(p, s, x + 5, y + 5, cv(c, INK, .5), c)
            mark(p, s, x + 4, y + 4, 0xffffff, cv(c, INK, .2))
        elif s == 6:
            star(p, x + 4, y + 4, 0xb83030)
            star(p, x + 4, y + 4, 0xf05848, 4.6)
        elif s == 7:
            star(p, x + 5, y + 5, 0xa87010)
            star(p, x + 4, y + 4, 0xffffff)
        elif s == 8:
            bell(p, x + 5, y + 5, 0x9890b0, 0x9890b0)
            bell(p, x + 4, y + 4, 0xe0a028, 0xa85c18)
            p.box(0xffe890, x + 9, y + 8, 1, 6)
        else:
            paw(p, x + 4, y + 4, 0xffffff)
    return few(p, 220)


def pint():                                     # and its mat
    p = Pen(30, 38)
    p.box(0xe8dcc0, 0, 10, 28, 28)
    p.box(0xb03040, 2, 12, 24, 24)
    p.ball(0xe8dcc0, 14, 24, 10)
    p.poly(0xe89828, [(5, 5), (24, 5), (22, 33), (7, 33)])
    p.poly(0xf8c050, [(6, 8), (11, 8), (11, 32), (8, 32)], over=[0xe89828])
    p.poly(0xb86818, [(20, 8), (24, 8), (22, 33), (19, 33)], over=[0xe89828])
    p.ball(0xfff8e8, 14.5, 4, 10, 4)
    p.ball(0xe8d8c0, 14.5, 7, 9, 2, over=[0xfff8e8])
    p.put(0xffe8a0, (10, 14), (14, 20), (11, 25), (16, 12), (15, 28))
    return p


# ---- the name over the door ----
def logo():
    glyphs = {"Q": [[(1, 3), (3, 1), (8, 1), (10, 3), (10, 11), (8, 13), (3, 13), (1, 11), (1, 3)], [(6.6, 9.6), (11, 14.4)]], "U": [[(1, 1), (1, 11), (3, 13), (8, 13), (10, 11), (10, 1)]],
              "I": [[(1, 1), (1, 13)]], "Z": [[(1, 1), (9.6, 1), (1, 13), (9.6, 13)]], "N": [[(1, 13), (1, 1), (10, 13), (10, 1)]],
              "G": [[(10, 3), (8, 1), (3, 1), (1, 3), (1, 11), (3, 13), (8, 13), (10, 11), (10, 7.4), (6.4, 7.4)]], "H": [[(1, 1), (1, 13)], [(10, 1), (10, 13)], [(1, 7), (10, 7)]], "T": [[(0, 1), (10, 1)], [(5, 1), (5, 13)]]}
    wide = {"I": 2, "T": 10}
    w, h, k = 330, 52, 2.35
    x, lines = 9, []
    for i, ch in enumerate("QUIZ NIGHT"):
        if ch == " ":
            x += 5
            continue
        for st in glyphs[ch]:
            lines.append([((x + a) * k, 8 + b * k + (1.6 if i % 2 else -1.6)) for a, b in st])
        x += wide.get(ch, 11) + 4
    z = 8
    span = max(a for st in lines for a, _ in st) + min(a for st in lines for a, _ in st)
    lines = [[(a + (w - span) / 2, b) for a, b in st] for st in lines]

    def strokes(q, c, t, dx=0, dy=0):
        for pts in lines:
            def paint(d, pts=pts):
                v = [((a + dx) * z, (b + dy) * z) for a, b in pts]
                d.line(v, fill=255, width=int(t * z), joint="curve")
                for a, b in v:
                    d.rectangle([a - t * z / 2, b - t * z / 2, a + t * z / 2, b + t * z / 2], fill=255)
            q.shape(c, paint)
    p = Pen(w, h)
    for d in range(5):
        strokes(p, INK, 9, 1, d + 1)
    strokes(p, INK, 9.4)
    for d in range(3, 0, -1):
        strokes(p, 0x902048, 6.6, 0, d)
    strokes(p, 0xffffff, 6.6)
    inner = Pen(w, h)
    strokes(inner, 0xffffff, 6.6)
    m = inner.a[:, :, 3] > 0
    ys, xs = np.mgrid[0:h, 0:w]
    t = np.clip((ys - 6) / 38, 0, 1)
    ramp = [0xfff8d0, 0xffe880, 0xffd048, 0xf8a830, 0xe87828, 0xd05030]
    v = np.clip(np.floor(t * 5 + BAYER[ys % 4, xs % 4]), 0, 5).astype(int)
    pal = np.array([rgb(c) for c in ramp], np.uint8)
    p.a[m, :3] = pal[v][m]
    top = m & ~np.vstack([np.zeros((1, w), bool), m[:-1]])
    p.a[top, :3] = 255
    return p


def every():
    return [("ICON", [icon(c).a for c in range(6)]), ("BADGE", [badge(c, h).a for h in (False, True) for c in range(6)]), ("GUEST", [guest(n, k).a for n in range(4) for k in range(5)]),
            ("STOOL", [stool().a]), ("PAW", [paw_sign().a]), ("PAWN", [pawn(n, k).a for n in range(4) for k in range(2)]), ("DIE", [die(n).a for n in range(1, 7)]), ("TUMBLE", [tumble(k).a for k in range(4)]),
            ("PUB", [pub().a]), ("TABLE", [table().a]), ("PINT", [pint().a]), ("LOGO", [logo().a]), ("FONT", font(True))]


def squares_match():                            # the board as rules.h has it
    text = open(os.path.join(HERE, "rules.h"), encoding="utf-8").read()
    s = re.search(r"board\[SQUARES\] = \{[^\n]*\n(.*?)\};", text, re.S)[1]
    names = {"SQ_START": 6, "SQ_ANY": 7, "SQ_ALL": 8, "SQ_DIP": 9}
    got = tuple(names[w] if w in names else int(w) for w in re.findall(r"\w+", s))
    assert got == SQUARES, got


def blob():
    squares_match()
    return bundle(every())


if __name__ == "__main__":
    if sys.argv[1] == "--sheet":
        d = sys.argv[2]
        os.makedirs(d, exist_ok=True)
        for name, ps in every():
            if name == "FONT":
                continue
            cols = 5 if name == "GUEST" else 6
            cols = min(cols, len(ps))
            w, h = max(q.shape[1] for q in ps) + 2, max(q.shape[0] for q in ps) + 2
            im = Image.new("RGB", (cols * w, -(-len(ps) // cols) * h), (110, 76, 70))
            for i, q in enumerate(ps):
                a = Image.fromarray(q, "RGBA")
                im.paste(a, (i % cols * w, i // cols * h), a)
            k = 3
            im.resize((im.width * k, im.height * k), Image.NEAREST).save("%s/%s.png" % (d, name))
    else:
        data, names = blob()
        open(sys.argv[1], "wb").write(data)
        if len(sys.argv) > 2:
            open(sys.argv[2], "w").write("/* Made by apps/quiznight/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % n for n in names) + ", P_COUNT = %d };\n" % struct.unpack(">I", data[:4])[0])
        print("quiz night art: %d KB" % (len(data) // 1024))
