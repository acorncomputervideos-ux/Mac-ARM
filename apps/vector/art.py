"""VECTOR's pictures (original): sixty-odd small squares that the world is
papered with, four skies, the name, and the letters. All of it is worked out
here, dot by dot.

    art.py ART.bin NAMES.h [SHEET.png]
"""
import math
import os
import re
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
from pen import Pen, bundle, cv  # noqa: E402

N = 64
Y, X = np.mgrid[0:N, 0:N].astype(float)


def rgb(c):
    return np.array([c >> 16, c >> 8 & 255, c & 255], float)


def noise(seed, *oct_, size=N, wide=None):
    """Smooth noise that joins itself at the edges: octaves are (cells, how much)."""
    r = np.random.RandomState(seed)
    w = wide or size
    out = np.zeros((size, w))
    for n, amp in oct_:
        nx = max(1, n * w // size)
        g = r.rand(n, nx)
        y, x = np.mgrid[0:size, 0:w].astype(float)
        fy, fx = y * n / size, x * nx / w
        iy, ix = fy.astype(int), fx.astype(int)
        ty, tx = fy - iy, fx - ix
        ty, tx = ty * ty * (3 - 2 * ty), tx * tx * (3 - 2 * tx)
        a = g[iy % n, ix % nx] * (1 - tx) + g[iy % n, (ix + 1) % nx] * tx
        b = g[(iy + 1) % n, ix % nx] * (1 - tx) + g[(iy + 1) % n, (ix + 1) % nx] * tx
        out += (a * (1 - ty) + b * ty) * amp
    return out / sum(a for _, a in oct_)


def ramp(t, *cols):
    t = np.clip(t, 0, 1) * (len(cols) - 1)
    c = np.array([rgb(k) for k in cols])
    i = np.minimum(t.astype(int), len(cols) - 2)
    f = (t - i)[..., None]
    return c[i] * (1 - f) + c[i + 1] * f


class Tile:
    def __init__(s, base):
        s.a = base.copy() if isinstance(base, np.ndarray) else np.ones((N, N, 3)) * rgb(base)
        s.hole = np.zeros((N, N), bool)

    def lay(s, mask, col, t=1.0):
        m = (mask if mask.dtype != bool else mask.astype(float))[..., None] * t
        s.a = s.a * (1 - m) + (col if isinstance(col, np.ndarray) and col.ndim == 3 else rgb(col)) * m
        return s

    def times(s, k):
        s.a = np.clip(s.a * (k[..., None] if isinstance(k, np.ndarray) else k), 0, 255)
        return s

    def bevel(s, x, y, w, h, up=1.28, down=.62):        # light along the top and left, dark along the others
        k = np.ones((N, N))
        k[y:y + h, x:x + w][0] *= up
        k[y:y + h, x:x + w][:, 0] *= up
        k[y:y + h, x:x + w][-1] *= down
        k[y:y + h, x:x + w][:, -1] *= down
        return s.times(k)

    def rivet(s, x, y, c=0xd8dce0):
        s.lay(disc(x + .8, y + .8, 2.4), 0x101418, .55).lay(disc(x, y, 1.9), c, .9).lay(disc(x - .5, y - .5, .9), 0xffffff, .8)
        return s


def disc(x, y, r, soft=.6):
    d = np.hypot((X - x + N / 2) % N - N / 2, (Y - y + N / 2) % N - N / 2)
    return np.clip((r - d) / soft + .5, 0, 1)


def seg(x0, y0, x1, y1, r):
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
    return np.clip(r - np.hypot(X - x0 - t * dx, Y - y0 - t * dy) + .5, 0, 1)


T = []


def tile(name):
    def d(f):
        T.append((name, f))
        return f
    return d


@tile("white")
def _():
    return Tile(0xffffff)


@tile("grass")
def _():
    n, f = noise(1, (4, 1), (8, .8), (16, .5)), noise(2, (32, 1), (64, .8))
    t = Tile(ramp(n * .72 + f * .28, 0x2c7a34, 0x3f9a3a, 0x5cb83e, 0x84d04a, 0xa8e05c))
    r = np.random.RandomState(4)
    for _k in range(120):                       # blades, light and dark
        x, y = r.randint(0, N, 2)
        for j in range(r.randint(2, 5)):
            t.a[(y - j) % N, (x + (j > 2)) % N] = rgb((0xb4ea68, 0x2a7432, 0x92d850)[_k % 3])
    for x, y, c in ((9, 14, 0xfff4b0), (41, 30, 0xffffff), (23, 50, 0xffd0e4), (56, 7, 0xfff4b0), (50, 55, 0xffffff)):
        t.lay(disc(x, y, 1.5), c)
        t.a[y, x] = rgb(0xf0b030)
    return t


@tile("bank")
def _():                                        # grass over an edge, with earth and stone under it
    n = noise(5, (4, 1), (8, 1), (16, .7), (32, .4))
    t = Tile(ramp(n, 0x4e3828, 0x74543a, 0x96704a, 0xb48a5c))
    r = np.random.RandomState(6)
    for k in range(13):
        x, y = r.randint(0, N), r.randint(22, 62)
        w = r.uniform(3, 7)
        d = np.hypot(((X - x + 32) % N - 32) / w, ((Y - y + 32) % N - 32) / (w * .62))
        t.lay(np.clip((1.15 - d) * 5, 0, 1), 0x38281e, .8).lay(np.clip((1 - d) * 5, 0, 1), (0xa89c88, 0x8c8474, 0xbcb09a)[k % 3])
        t.lay(np.clip((.7 - np.hypot((X - x + w * .25) / w, (Y - y + w * .22) / (w * .6))) * 3, 0, 1), 0xdcd2ba, .5)
    drop = 13 + 7 * noise(7, (16, 1), (32, .8))[0] + 5 * np.abs(np.sin(X[0] * math.pi / 8))
    t.lay(Y < drop[None, :] + 2.5, 0x2a1c14, .6)
    t.lay(Y < drop[None, :], ramp(1 - Y / 26 + (noise(8, (32, 1), (16, 1)) - .5) * .7, 0x1f6a30, 0x3c963a, 0x7ccc48, 0xa8e45c))
    return t


@tile("rock")
def _():
    n = noise(9, (4, 1), (8, .9), (16, .6), (32, .4))
    e = np.roll(n, 1, 0) - np.roll(n, -1, 0) + np.roll(n, 1, 1) - np.roll(n, -1, 1)
    t = Tile(ramp(n * .7 + e * 3 + .2, 0x40362e, 0x685848, 0x8c7860, 0xb09a78))
    for k in range(5):                          # beds, one on another
        y = 6 + 13 * k + 3 * np.sin(X * math.tau / N * (1 + k % 2) + k * 2)
        t.lay(np.clip(1.4 - np.abs(Y - y), 0, 1), 0x2c241e, .7).lay(np.clip(1 - np.abs(Y - y - 2), 0, 1), 0xcab48e, .35)
    return t


def blocks(seed, cols, mortar, rows=4, per=2, rough=.35, jog=True, moss=0):
    t = Tile(mortar)
    n = noise(seed, (8, 1), (16, 1), (32, .8))
    h = N // rows
    r = np.random.RandomState(seed)
    for j in range(rows):
        w = N // per
        off = (w // 2 if j % 2 and jog else 0)
        for i in range(per):
            c = rgb(cols[r.randint(len(cols))])
            x0 = i * w + off
            ix = (np.arange(w - 1) + x0) % N
            iy = np.arange(h - 1) + j * h
            shade = (1 - rough / 2 + n[np.ix_(iy, ix)] * rough)[..., None]
            b = c * shade
            b[0] *= 1.22
            b[:, 0] *= 1.16
            b[-1] *= .68
            b[:, -1] *= .72
            t.a[np.ix_(iy, ix)] = np.clip(b, 0, 255)
    if moss:
        m = np.clip((noise(seed + 50, (4, 1), (8, 1), (32, .5)) - .56) * 9, 0, 1)
        t.lay(m, ramp(noise(seed + 51, (32, 1), (16, 1)), 0x3c7a34, 0x82bc4c), moss)
    return t


@tile("flags")
def _():
    t = blocks(11, (0xb8b09c, 0xa8a08e, 0xc6bea6, 0x9c9886), 0x4c4a40, 2, 2, .4, False, .9)
    t.lay(seg(6, 10, 18, 22, .7), 0x57534a, .8).lay(seg(18, 22, 16, 28, .6), 0x57534a, .8).lay(seg(44, 40, 56, 58, .7), 0x57534a, .8)
    return t


@tile("wall")
def _():
    t = blocks(13, (0xa89e88, 0x988e7a, 0xb4aa92, 0x8c8472), 0x443f36, 4, 2, .5, True, .7)
    return t


@tile("plank")
def _():
    t = Tile(0x3c2818)
    g = noise(15, (4, 1), size=N)
    r = np.random.RandomState(16)
    for i in range(4):
        c = (0xb07c48, 0x9c6a3a, 0xc08c54, 0xa87242)[i]
        y0 = i * 16
        yy = np.arange(15) + y0
        grain = np.sin((np.arange(15)[:, None] + g[y0:y0 + 15] * 9) * 1.7) * .1 + 1
        b = rgb(c) * grain[..., None] * (1 + (r.rand(15, N, 1) - .5) * .08)
        b[0] *= 1.25
        b[-1] *= .7
        t.a[yy] = np.clip(b, 0, 255)
        x = (20, 52, 8, 36)[i]
        t.a[y0:y0 + 15, x] *= .45
        for k in (x - 4, x + 4):
            t.rivet(k % N, y0 + 4, 0x787068).rivet(k % N, y0 + 11, 0x787068)
    return t


@tile("crate")
def _():
    t = Tile(0xb4803e)
    n = noise(17, (4, 1), (32, .6))
    for i in range(6):
        x0 = 5 + i * 9
        t.a[:, x0:x0 + 8] = rgb((0xb88444, 0xa8763a)[i % 2]) * (.86 + .28 * n[:, x0:x0 + 8, None])
        t.a[:, x0 + 8] = rgb(0x4c3218)
    t.lay(seg(8, 8, 56, 56, 4.6), 0x5c3c1c).lay(seg(8, 8, 56, 56, 3.4), 0xd09c58)
    for x, y, w, h in ((0, 0, 64, 9), (0, 55, 64, 9), (0, 0, 9, 64), (55, 0, 9, 64)):
        t.a[y:y + h, x:x + w] = rgb(0xd8a460) * (.9 + .2 * n[y:y + h, x:x + w, None])
        t.bevel(x, y, w, h, 1.2, .55)
    for x in (4, 59):
        for y in (4, 59):
            t.rivet(x, y, 0xc8ccd4)
    glow = disc(32, 32, 9)                      # there is something in it
    t.lay(disc(32, 32, 11), 0x4c3218).lay(glow, 0x2090d8).lay(disc(32, 32, 6), 0x70d8ff).lay(disc(30, 30, 2.4), 0xffffff)
    return t


@tile("crack")
def _():
    t = blocks(11, (0xc8b490, 0xb8a480), 0x4c4030, 1, 1, .5, False)
    for pts in (((32, 30), (20, 22), (16, 8), (6, 2)), ((32, 30), (46, 20), (52, 6), (62, 3)), ((32, 30), (26, 46), (30, 60)), ((32, 30), (48, 40), (60, 58)), ((20, 22), (6, 30), (2, 44)), ((46, 20), (60, 28)), ((26, 46), (10, 54))):
        for (a, b), (c, d) in zip(pts, pts[1:]):
            t.lay(seg(a + .9, b + 1, c + .9, d + 1, 1.4), 0xf4e4c0, .5).lay(seg(a, b, c, d, 1.5), 0x2a2018)
    return t


@tile("leaf")
def _():
    d, a = np.hypot(X - 31.5, Y - 31.5), np.arctan2(Y - 31.5, X - 31.5)
    t = Tile(ramp(d / 40 + .12 * np.sin(a * 12), 0xffe06c, 0xff9a4c, 0xf0508c, 0xc83078))
    t.lay(np.clip(1.6 - np.abs(np.sin(a * 6)) * d * .2, 0, 1) * (d > 9), 0xffd8f0, .8)
    t.lay(disc(31.5, 31.5, 10), 0xc87818).lay(disc(31.5, 31.5, 8.6), 0xffe880)
    for k in range(12):
        t.lay(disc(31.5 + 5.6 * math.cos(k * math.tau / 12), 31.5 + 5.6 * math.sin(k * math.tau / 12), 1), 0xd08820)
    return t


@tile("slab")
def _():
    n = noise(19, (4, 1), (8, 1), (32, .8))
    t = Tile(ramp(n, 0x847868, 0xa89a84, 0xc4b69c))
    t.bevel(0, 0, 64, 64), t.bevel(1, 1, 62, 62, 1.15, .75)
    for a, b, c, d in ((10, 0, 18, 18), (18, 18, 8, 34), (18, 18, 36, 26), (36, 26, 40, 48), (40, 48, 63, 52), (36, 26, 58, 12), (40, 48, 26, 63)):
        t.lay(seg(a, b, c, d, 1.3), 0x3c342c)
    return t


@tile("floor")
def _():                                        # plates, with a tread on them
    n = noise(21, (4, 1), (8, 1), (32, .5))
    t = Tile(ramp(n, 0x5c6470, 0x788290, 0x949eac))
    k = ((X + Y) % 16 < 8) != ((X - Y) % 16 < 8)
    u = np.where(k, (X + Y) % 8, (X - Y) % 8)
    t.lay((u > 2) & (u < 5) & (((X // 8).astype(int) + (Y // 8).astype(int)) % 2 == 0), 0xb4bcc8, .6)
    t.lay(np.clip((noise(22, (4, 1), (8, 1), (16, 1)) - .6) * 8, 0, 1), 0xa05c30, .6)
    t.bevel(0, 0, 32, 64), t.bevel(32, 0, 32, 64)
    for x in (4, 27, 36, 59):
        for y in (5, 58):
            t.rivet(x, y)
    return t


@tile("girder")
def _():
    n = noise(23, (4, 1), (8, 1), (32, .5))
    t = Tile(ramp(n, 0x3c4450, 0x566070, 0x6c7888))
    for i in range(2):
        t.lay((X >= i * 32 + 5) & (X < i * 32 + 27) & (Y >= 20) & (Y < 58), 0x2c323c)
        t.bevel(i * 32 + 4, 19, 24, 40, .6, 1.4)
        for y in range(24, 56, 5):
            t.a[y:y + 2, i * 32 + 8:i * 32 + 24] = rgb(0x14181e)
    stripe = (X + Y) % 16 < 8
    t.a[2:12] = np.where(stripe[2:12, :, None], rgb(0xf0b820), rgb(0x26262c)) * (.85 + .3 * n[2:12, :, None])
    t.a[1], t.a[12], t.a[13] = rgb(0xc8d0dc), rgb(0x14161c), rgb(0x8c98a8)
    t.lay(np.clip((noise(24, (4, 1), (8, 1)) - .58) * 7, 0, 1) * (Y > 14), 0xa85c2c, .55)
    return t


@tile("belt")
def _():
    t = Tile(0x2c2c34)
    n = noise(25, (8, 1), (32, 1))
    t.times(.8 + .4 * n)
    for k in range(2):                          # arrows; they run along v
        y = 32 * k
        d = np.abs(X - 31.5) * .62 + ((Y - y) % 32)
        t.lay((d > 16) & (d < 25) & (np.abs(X - 31.5) < 17), 0xf4c428)
    for y in range(0, 64, 8):
        t.a[y] *= .5
        t.a[(y + 1) % 64] *= 1.4
    t.a[:, :5] = rgb(0x8c98a8)
    t.a[:, 59:] = rgb(0x8c98a8)
    t.a[:, 5], t.a[:, 58] = rgb(0x14141a), rgb(0x14141a)
    return t


@tile("cog")
def _():
    d, a = np.hypot(X - 31.5, Y - 31.5), np.arctan2(Y - 31.5, X - 31.5)
    n = noise(27, (4, 1), (32, .8))
    t = Tile(ramp(n, 0x9c6c28, 0xc89040, 0xe4b45c))
    t.lay((d > 13) & (d < 24) & (np.abs(np.sin(a * 2.5)) > .34), 0x4c3414)
    t.lay(np.abs(d - 25) < .8, 0xffe0a0).lay(np.abs(d - 30.5) < .9, 0x6c4a1c)
    t.lay(disc(31.5, 31.5, 8), 0x5c4018).lay(disc(31.5, 31.5, 6.4), 0xf0c878).lay(disc(31.5, 31.5, 2.6), 0x3c2810)
    return t


@tile("grate")
def _():
    t = Tile(0x1c2028)
    for k in range(0, 64, 8):
        t.a[k:k + 3] = rgb(0x707c8c)
        t.a[k] = rgb(0xb0bccc)
        t.a[:, k:k + 3] = rgb(0x64707e)
        t.a[:, k] = rgb(0xa4b0c0)
    t.lay((X < 4) | (X > 59) | (Y < 4) | (Y > 59), 0xe8b020)
    t.bevel(0, 0, 64, 64)
    return t


@tile("lava")
def _():
    n = noise(29, (4, 1), (8, 1), (16, .5))
    c = np.abs(noise(30, (4, 1), (8, .7), (16, .3)) - .5) * 2
    t = Tile(ramp(1 - c * 2.4 + n * .2, 0x8c1c08, 0xd84410, 0xff8c1c, 0xffd850, 0xfff8c0))
    t.lay(np.clip((c - .34) * 6, 0, 1), ramp(n, 0x381410, 0x6c2414), .85)
    return t


@tile("press")
def _():
    n = noise(31, (4, 1), (16, .7))
    t = Tile(np.where((((X + Y) % 32) < 16)[..., None], rgb(0xf4c020), rgb(0x24242a)) * (.8 + .35 * n[..., None]))
    t.lay((Y > 6) & (Y < 26) & (X > 6) & (X < 58), 0x8894a4).times(1).bevel(7, 7, 50, 19)
    t.lay((Y > 10) & (Y < 22) & (X > 10) & (X < 54), 0x50586a)
    for x in range(14, 54, 9):
        t.a[12:21, x:x + 3] = rgb(0x20242c)
    t.bevel(0, 0, 64, 64)
    return t


@tile("gate")
def _():
    n = noise(33, (4, 1), (16, .7))
    t = Tile(ramp(n, 0x4c5464, 0x68748a))
    for i in range(4):
        t.bevel(i * 16, 0, 16, 64)
        t.a[8:56, i * 16 + 7:i * 16 + 9] = rgb(0x70e0ff)
        t.a[8:56, [i * 16 + 6, i * 16 + 9]] = rgb(0x2470a0)
    t.a[0:5], t.a[59:64] = rgb(0x9caabc), rgb(0x343c4a)
    t.lay(disc(32, 32, 11), 0x2c3440).lay(disc(32, 32, 9), 0x1878b8).lay(disc(32, 32, 5), 0x9cecff)
    return t


@tile("glass")
def _():                                        # not made of anything much
    d = np.minimum.reduce([X, Y, 63 - X, 63 - Y])
    t = Tile(ramp(noise(35, (4, 1), (8, 1)), 0x1858a0, 0x2c80d0))
    t.lay((X % 16 < 1) | (Y % 16 < 1), 0x58c0f8).lay(d < 4, 0xb8f4ff).lay((d >= 4) & (d < 6), 0x40a8f0)
    for k in range(4):
        t.lay(disc(16 + 32 * (k % 2), 16 + 32 * (k // 2), 3), 0xe8ffff)
    return t


@tile("block")
def _():
    t = blocks(37, (0xb8ae98, 0xaaa08a), 0x4a453c, 1, 1, .45, False)
    t.bevel(8, 8, 48, 48, .7, 1.25)
    t.lay(np.abs(np.hypot(X - 31.5, Y - 31.5) - 13) < 1.6, 0x6c6454).lay(disc(31.5, 31.5, 5), 0x6c6454)
    return t


GLYPHS = (((0, -9, -8, 6), (-8, 6, 8, 6), (8, 6, 0, -9)), ((-8, -8, 8, 8), (8, -8, -8, 8)), ((-9, 0, 9, 0), (0, -9, 0, 9)), ((-8, -6, 0, 6), (0, 6, 8, -6), (0, 6, 0, -10)))


@tile("tiles")
def _():
    n = noise(39, (4, 1), (8, 1), (32, .6))
    t = Tile(ramp(n, 0x4c8c94, 0x68aab0, 0x8cc8c4))
    for i in range(2):
        for j in range(2):
            t.a[j * 32:j * 32 + 31, i * 32:i * 32 + 31] *= (1.0, .84)[(i + j) % 2]
            t.bevel(i * 32, j * 32, 32, 32, 1.22, .6)
    t.lay(np.abs(np.abs(X - 31.5) + np.abs(Y - 31.5) - 14) < 1.4, 0xe8c860).lay(np.abs(X - 31.5) + np.abs(Y - 31.5) < 6, 0xe8c860)
    t.lay(np.clip((noise(40, (4, 1), (16, 1)) - .6) * 8, 0, 1), 0x2c6c5c, .6)
    return t


@tile("carved")
def _():
    t = blocks(41, (0x5c98a0, 0x4e8890, 0x6cacb0), 0x204048, 2, 2, .5, True)
    for i in range(4):
        cx, cy = 16 + 32 * (i % 2) + (16 if i > 1 else 0), 16 + 32 * (i // 2)
        for a, b, c, d in GLYPHS[i]:
            m = seg(cx + a, cy + b, cx + c, cy + d, 1.5) + (seg(cx - N + a, cy + b, cx - N + c, cy + d, 1.5) if cx > 50 else 0)
            t.lay(np.clip(m, 0, 1), 0xf0d470 if i % 3 == 0 else 0x1c3c46)
    t.a[:4] = rgb(0xd8b850)
    t.a[4] = rgb(0x584818)
    return t


@tile("sand")
def _():
    n = noise(43, (4, 1), (8, .7))
    y = np.sin((Y + n * 26) * math.tau / 10.667) * .5 + .5
    t = Tile(ramp(y * .5 + noise(44, (32, 1), (64, 1)) * .4 + n * .2, 0x8c8a5c, 0xb8b07c, 0xdcd09c))
    for x, yy, c in ((10, 12, 0xf4ecd4), (44, 40, 0xe0a890), (28, 54, 0xf4ecd4)):
        t.lay(disc(x, yy, 2.4), 0x6c6844, .6).lay(disc(x - .6, yy - .7, 1.8), c)
    return t


@tile("shell")
def _():
    d, a = np.hypot(X - 31.5, Y - 31.5), np.arctan2(Y - 31.5, X - 31.5)
    t = Tile(ramp(.5 + .5 * np.sin(a * 14 + d * .12), 0xe07898, 0xffc0b8, 0xfff0e0))
    t.lay(np.abs(d % 10 - 5) < .8, 0xf8a0a8, .7).lay(disc(31.5, 31.5, 7), 0xfffbf0).lay(disc(29.5, 29.5, 3), 0xffffff)
    return t


@tile("marble")
def _():
    n = noise(45, (4, 1), (8, .8), (16, .5))
    v = np.abs(np.sin((X + Y + n * 60) * math.tau / 64))
    t = Tile(ramp(v ** .5, 0x8ca4ac, 0xd4e0dc, 0xf4f8ee))
    t.bevel(0, 0, 32, 32), t.bevel(32, 32, 32, 32)
    t.a[0:32, 32:] *= .8
    t.a[32:, 0:32] *= .8
    t.bevel(32, 0, 32, 32), t.bevel(0, 32, 32, 32)
    return t


@tile("frieze")
def _():
    n = noise(46, (4, 1), (8, .8), (32, .5))
    t = Tile(ramp(n, 0xa8b8b8, 0xccd8d0, 0xe8ece0))
    t.a[0:5] = rgb(0xf0d068)
    t.a[5] = rgb(0x6c5818)
    for i in range(4):                          # a key, going round
        x = i * 16
        for a, b, c, d in ((1, 24, 1, 11), (1, 11, 13, 11), (13, 11, 13, 21), (13, 21, 6, 21), (6, 21, 6, 16), (1, 24, 16, 24)):
            t.lay(seg(x + a, b, x + c, d, 1), 0x3c8c98)
    for x in range(0, 64, 16):
        t.a[30:, x + 6:x + 16] *= .86
        t.a[30:, x + 5] *= .62
        t.a[30:, x + 6] *= 1.2
    t.a = np.clip(t.a, 0, 255)
    return t


@tile("gold")
def _():
    n = noise(47, (4, 1), (16, .7))
    t = Tile(ramp(n, 0xb07818, 0xe8b030, 0xffe078))
    t.bevel(0, 0, 64, 64), t.bevel(6, 6, 52, 52, .7, 1.3)
    return t


@tile("circuit")
def _():
    n = noise(49, (4, 1), (8, 1))
    t = Tile(ramp(n, 0x1c1a38, 0x282650))
    t.bevel(0, 0, 32, 32, 1.7, .5), t.bevel(32, 32, 32, 32, 1.7, .5), t.bevel(32, 0, 32, 32, 1.7, .5), t.bevel(0, 32, 32, 32, 1.7, .5)
    for pts in (((0, 10), (14, 10), (22, 18), (22, 40), (30, 48), (64, 48)), ((10, 64), (10, 44), (4, 38), (0, 38)), ((44, 0), (44, 14), (54, 24), (64, 24)), ((44, 14), (36, 22), (36, 34)), ((64, 38), (50, 38), (44, 32)), ((0, 48), (3, 48))):
        for (a, b), (c, d) in zip(pts, pts[1:]):
            t.lay(seg(a, b, c, d, 2), 0x5030a0, .6).lay(seg(a, b, c, d, .8), 0xb478ff)
    for x, y in ((22, 30), (36, 34), (44, 32), (10, 44), (54, 24)):
        t.lay(disc(x, y, 3), 0x40d8f0).lay(disc(x, y, 1.5), 0xf0ffff)
    return t


@tile("coreside")
def _():
    n = noise(51, (4, 1), (16, .7))
    t = Tile(ramp(n, 0x24203e, 0x34305c))
    for i in range(4):
        t.bevel(i * 16, 8, 16, 56, 1.5, .5)
    t.a[0:3] = rgb(0x8890c8)
    t.a[3:7] = rgb(0x48e0f8)
    t.a[4:6] = rgb(0xe0ffff)
    t.a[7] = rgb(0x0c0a1c)
    r = np.random.RandomState(52)
    for i in range(4):
        for y in range(12, 60, 6):
            if r.rand() < .6:
                t.a[y:y + 2, i * 16 + 4:i * 16 + 4 + r.randint(3, 9)] = rgb((0xc060ff, 0x5048a0, 0xff5090)[r.randint(3)])
    return t


@tile("dark")
def _():                                        # what the Null leaves of things
    n = noise(53, (4, 1), (8, 1), (16, .5))
    c = np.abs(noise(54, (4, 1), (8, .8)) - .5)
    t = Tile(ramp(n, 0x14101e, 0x2c2440))
    t.lay(np.clip(1.4 - c * 26, 0, 1), 0xff3080).lay(np.clip(1 - c * 60, 0, 1), 0xffc0e0)
    t.bevel(0, 0, 64, 64, 1.8, .5)
    return t


@tile("light")
def _():                                        # and what it hasn't got to
    d = np.minimum.reduce([X, Y, 63 - X, 63 - Y])
    n = noise(55, (4, 1), (8, 1))
    t = Tile(ramp(n, 0xc0d4f0, 0xf0f8ff))
    t.lay(d < 5, 0x58c8f8).lay(d < 2, 0xf0ffff).lay((d > 10) & (d < 12), 0x80b8e8)
    t.lay(disc(31.5, 31.5, 10), 0x58c8f8).lay(disc(31.5, 31.5, 7), 0xf8ffff)
    return t


@tile("panel")
def _():
    n = noise(57, (4, 1), (16, .7))
    t = Tile(ramp(n, 0x90989c, 0xb8bcb8))
    for i in range(2):
        for j in range(2):
            t.bevel(i * 32, j * 32, 32, 32, 1.14, .6)
            for a, b in ((4, 4), (27, 4), (4, 27), (27, 27)):
                t.rivet(i * 32 + a, j * 32 + b, 0x8c9498)
    t.lay((np.abs(Y - 47.5) < 3) & (X < 31), 0xf08030).lay((X > 41) & (X < 55) & (Y > 10) & (Y < 22), 0x3c4c58)
    for y in range(12, 22, 3):
        t.a[y, 43:53] = rgb(0x70c8e8)
    return t


@tile("bark")
def _():
    n = noise(59, (4, 1), (8, 1))
    s = np.sin((X + n * 16) * math.tau / 9.14)
    return Tile(ramp(s * .35 + .45 + noise(60, (32, 1), (16, 1)) * .3, 0x4c3020, 0x7c5434, 0xa8784c))


def leafy(seed, cols, n=70, r0=4, r1=8, edge=31):       # a mass of leaves with a ragged outline
    t = Tile(cols[0])
    r = np.random.RandomState(seed)
    see = np.zeros((N, N))
    for k in range(n):
        a, d = r.uniform(0, math.tau), math.sqrt(r.rand()) * (edge - 5)
        x, y, q = 31.5 + d * math.cos(a), 31.5 + d * math.sin(a) * .94, r.uniform(r0, r1)
        lit = np.clip(.5 - (y - 31.5) / 70 - (x - 31.5) / 130 + r.uniform(-.14, .14), 0, 1)
        m = (np.hypot(X - x, (Y - y) * 1.3) < q)
        c = ramp(np.full((N, N), lit), *cols)
        t.a[m] = c[m] * .72
        m2 = np.hypot(X - x + .8, (Y - y + 1) * 1.3) < q - 1.2
        t.a[m2] = c[m2]
        see[m] = 1
    t.hole = see == 0
    return t


@tile("leaves")
def _():
    return leafy(61, (0x1c5c34, 0x2c8440, 0x54b048, 0x98dc58, 0xdcf890))


@tile("blossom")
def _():
    return leafy(62, (0x9c3c78, 0xd8609c, 0xf890b8, 0xffc0d4, 0xfff4f0))


def tuft(seed, cols, blades, tall=58, spread=26, wide=2.2, tip=None):
    t = Tile(cols[1])
    see = np.zeros((N, N))
    r = np.random.RandomState(seed)
    for k in range(blades):
        x = 32 + r.uniform(-1, 1) * spread * .4
        h, lean = tall * r.uniform(.55, 1), r.uniform(-1, 1) * spread
        c = rgb(cols[k % len(cols)])
        for j in range(41):
            q = j / 40
            px, py, w = x + lean * q ** 1.7, 63 - h * q, wide * (1 - q * .8)
            m = np.hypot(X - px, Y - py) < w
            t.a[m] = c * (.55 + .6 * q)
            see[m] = 1
        if tip:
            m = np.hypot(X - x - lean, Y - 63 + h) < tip[1]
            t.a[m] = rgb(tip[0][k % len(tip[0])])
            m2 = np.hypot(X - x - lean, Y - 63 + h) < tip[1] * .4
            t.a[m2] = rgb(tip[2])
            see[m] = 1
    t.a = np.clip(t.a, 0, 255)
    t.hole = see == 0
    return t


@tile("fern")
def _():
    return tuft(63, (0x3c9c40, 0x64c04c, 0x2c803c, 0x8cd858), 17, 56, 30, 2.6)


@tile("flowers")
def _():
    return tuft(64, (0x4ca844, 0x74c850), 9, 50, 24, 1.3, ((0xffffff, 0xff88b0, 0xffd84c), 5.4, 0xf0a020))


@tile("reeds")
def _():
    return tuft(65, (0x8cb858, 0x64984c, 0xb0cc6c), 12, 62, 12, 1.5, ((0x8c5430,), 2.6, 0xa86c40))


@tile("coral")
def _():
    t = Tile(0xf07080)
    see = np.zeros((N, N))

    def go(x, y, a, h, w, d):
        x2, y2 = x + h * math.sin(a), y - h * math.cos(a)
        m = seg(x, y, x2, y2, w) > .5
        t.a[m] = (rgb(0xf86880) * (.7 + .4 * (63 - Y[m, None]) / 63))
        m2 = seg(x - 1, y, x2 - 1, y2, w * .4) > .5
        t.a[m2] = rgb(0xffc0b0)
        see[m] = 1
        if d:
            for k in (-1, 1):
                go(x2, y2, a + k * .52 + .08, h * .74, w * .78, d - 1)
    go(32, 63, 0, 19, 4.4, 4)
    t.a = np.clip(t.a, 0, 255)
    t.hole = see == 0
    return t


@tile("kelp")
def _():
    t = Tile(0x3c8c4c)
    see = np.zeros((N, N))
    for k, x0 in enumerate((16, 34, 50)):
        for j in range(60):
            px = x0 + 5 * math.sin(j * .16 + k * 2)
            m = np.hypot((X - px) / (4.6 if j % 12 > 4 else 2.2), Y - 63 + j) < 1.3
            t.a[m] = rgb((0x48a854, 0x78c45c, 0x34884c)[k]) * (.6 + .5 * j / 60)
            see[m] = 1
    t.hole = see == 0
    return t


@tile("water")
def _():
    a = np.abs(noise(67, (4, 1), (8, .6)) - .5)
    t = Tile(ramp(noise(68, (4, 1), (8, 1)), 0x1c78a0, 0x2c9cc0))
    t.lay(np.clip(1.3 - a * 24, 0, 1), 0xa8f0f4)
    return t


@tile("falls")
def _():
    s = noise(69, (4, 1), size=N)[0] * .4 + noise(70, (32, 1))[0] * .6
    v = noise(71, (8, 1), (16, 1))
    t = Tile(ramp(s[None, :] * .6 + v * .55 - .05, 0x3c98c8, 0x88d0ec, 0xe8fcff))
    return t


@tile("plate")
def _():                                        # what VECTOR is made of
    n = noise(73, (4, 1), (16, .5))
    t = Tile(ramp(n, 0xe4e2dc, 0xfcfaf4))
    t.a[31:33] = rgb(0x8c8c90)
    t.a[33] = rgb(0xffffff)
    t.a[:, 31:33] = rgb(0x9c9ca0)
    for x, y in ((6, 6), (57, 6), (6, 57), (57, 57), (25, 25), (38, 25), (25, 38), (38, 38)):
        t.rivet(x, y, 0xb4b8bc)
    t.lay(np.clip((noise(74, (4, 1), (16, 1)) - .66) * 9, 0, 1), 0xb09c80, .4)
    return t


@tile("rust")
def _():                                        # and the others
    n = noise(75, (4, 1), (8, 1), (32, .6))
    t = Tile(ramp(n, 0x9c948c, 0xc4bcb0, 0xe0d8cc))
    t.lay(np.clip((noise(76, (4, 1), (8, 1), (32, .5)) - .5) * 8, 0, 1), 0xc07850, .7)
    t.bevel(0, 0, 32, 32, 1.2, .6), t.bevel(32, 0, 32, 32, 1.2, .6), t.bevel(0, 32, 64, 32, 1.2, .6)
    for x, y in ((5, 5), (26, 5), (37, 5), (58, 5), (5, 58), (58, 58)):
        t.rivet(x, y, 0x807870)
    return t


@tile("glow")
def _():
    d = np.hypot(X - 31.5, Y - 31.5) / 31
    return Tile(np.clip(1 - d, 0, 1)[..., None] ** 1.8 * 255 * np.ones(3))


@tile("halo")
def _():
    d = np.hypot(X - 31.5, Y - 31.5) / 31
    return Tile((np.clip(1 - np.abs(d - .8) * 6, 0, 1) ** 1.5 + .16 * (d < .8))[..., None] * 255 * np.ones(3))


@tile("shade")
def _():                                        # under everybody's feet: how much is left
    d = np.hypot(X - 31.5, Y - 31.5) / 31
    return Tile((1 - .62 * np.clip((1 - d) * 2.2, 0, 1))[..., None] * 255 * np.ones(3))


@tile("puff")
def _():
    n = noise(77, (4, 1), (8, 1))
    d = np.hypot(X - 31.5, Y - 31.5) / 31 + (n - .5) * .5
    t = Tile(np.clip(1.15 - d + (32 - Y) / 90, .3, 1)[..., None] * 255 * np.ones(3))
    t.hole = d > .82
    return t


@tile("star")
def _():
    a, d = np.arctan2(Y - 31.5, X - 31.5), np.hypot(X - 31.5, Y - 31.5)
    q = np.clip(1 - np.abs(X - 31.5) * np.abs(Y - 31.5) / 26 - d / 31, 0, 1)
    del a
    return Tile(q[..., None] * 255 * np.ones(3))


@tile("cloud")
def _():
    n = noise(79, (4, 1), (8, .7), (16, .4), (32, .2))
    return Tile(ramp((n - .3) * 1.9, 0x6cb4d8, 0xb4dcec, 0xffffff))


@tile("smog")
def _():
    n = noise(80, (4, 1), (8, .7), (16, .4), (32, .2))
    return Tile(ramp((n - .3) * 1.9, 0x4c1c10, 0xa04418, 0xf88c30))


@tile("rift")
def _():
    n = noise(81, (4, 1), (8, .7), (16, .4))
    c = np.abs(noise(82, (4, 1), (8, .8)) - .5)
    t = Tile(ramp((n - .3) * 1.9, 0x100c28, 0x30186c, 0x6c30b0))
    return t.lay(np.clip(1.2 - c * 30, 0, 1), 0xf060ff)


@tile("banner")
def _():
    t = Tile(0xb83850)
    t.times(.8 + .3 * np.abs(np.sin(X * math.pi / 21)))
    t.lay((X < 4) | (X > 59), 0xf0d068)
    t.lay(np.abs(np.hypot(X - 31.5, Y - 26) - 13) < 1.8, 0xf0d068).lay(disc(31.5, 26, 6), 0x70e0ff)
    t.hole = Y > 62 - np.abs(X - 31.5) * .5
    return t


@tile("nullskin")
def _():
    c = np.abs(noise(83, (4, 1), (8, .8), (16, .4)) - .5)
    t = Tile(ramp(noise(84, (4, 1), (8, 1)), 0x9c94b4, 0xd4ccec))
    return t.lay(np.clip(1.3 - c * 26, 0, 1), 0x3c2c58).lay(np.clip(1 - c * 60, 0, 1), 0xff70b0)


@tile("glyph")
def _():                                        # four signs, one in each quarter
    t = Tile(0x000000)
    for i in range(4):
        cx, cy = 15.5 + 32 * (i % 2), 15.5 + 32 * (i // 2)
        for a, b, c, d in GLYPHS[i]:
            t.lay(seg(cx + a, cy + b, cx + c, cy + d, 2), 0xffffff)
    t.hole = t.a[:, :, 0] < 100
    return t


def pack16(a, hole=None):
    v = np.clip(np.round(np.clip(a, 0, 255) / 255 * 31), 0, 31).astype(np.uint16)
    o = v[..., 0] << 10 | v[..., 1] << 5 | v[..., 2]
    if hole is not None:
        o = np.where(hole, 0x8000, o).astype(np.uint16)
    return o


# ---- the skies: 512 x 160, all the way round and joining itself ----
SKW, SKH = 512, 160


def sky(zone):
    y, x = np.mgrid[0:SKH, 0:SKW].astype(float)
    t = y / SKH
    hor = 92
    if zone == 0:
        a = ramp(np.clip(y / hor, 0, 1), 0x2c78d0, 0x58a8e8, 0xa0dcf0, 0xfff0d0)
        a = np.where((y > hor)[..., None], ramp((y - hor) / (SKH - hor), 0xf0f0e0, 0xb8e0e8, 0x7cc4dc), a)
        n = noise(101, (5, 1), (10, .8), (20, .6), (40, .4), (80, .2), size=SKH, wide=SKW)
        c = np.clip((n - .5 + .12 * np.exp(-((y - 60) / 26) ** 2)) * 5, 0, 1) * np.clip((y - 6) / 26, 0, 1) * (y < 118)
        up = np.clip(.5 + (np.roll(n, 3, 0) - n) * 9, 0, 1)
        a = a * (1 - c[..., None]) + ramp(1 - up, 0xffffff, 0xfff4e0, 0xa8c4dc) * c[..., None]
        d = np.hypot(x - 380, y - 34)
        a += np.clip(1 - d / 60, 0, 1)[..., None] ** 2 * np.array([190, 170, 90]) + (d < 9)[..., None] * 255
        for x0, y0, w in ((60, 84, 46), (170, 78, 30), (250, 90, 60), (440, 82, 40), (330, 94, 26)):     # islands, a long way off
            for k in range(SKW):
                q = abs((k - x0 + 256) % 512 - 256) / w
                if q < 1:
                    top = y0 - (1 - q) ** .7 * w * .22 * (1 + .3 * math.sin(k * .5))
                    bot = y0 + (1 - q) ** 1.6 * w * .7 * (1 + .2 * math.sin(k * .9))
                    for j in range(int(top), int(bot)):
                        a[j, k] = rgb(cv(0x6cb48c, 0x9cc8c8, .4) if j < y0 + 1 else cv(0x7c94a8, 0xa8cce0, min(1, (j - y0) / (w * .7))))
        return np.clip(a, 0, 255)
    if zone == 1:
        a = ramp(np.clip(t * 1.1, 0, 1), 0x241420, 0x4c2028, 0x94402c, 0xe88038, 0xffb850, 0xa83c18, 0x501408)
        n = noise(103, (4, 1), (8, .8), (16, .6), (32, .4), size=SKH, wide=SKW)
        a = a * (.7 + .55 * n[..., None])
        r = np.random.RandomState(104)
        for deep, col, lift in ((0, 0x9c4a34, 0), (1, 0x64283a, 12), (2, 0x381828, 26)):         # chimneys behind chimneys
            k = 0
            while k < SKW:
                w = r.randint(8, 34)
                h = r.randint(8, 34) + (22 if r.rand() < .22 and w < 16 else 0)
                top = 88 + lift - h
                a[top:, k:k + w] = rgb(col) * (1 - .25 * np.clip((y[top:, k:min(k + w, SKW)] - top) / 70, 0, 1)[..., None])
                a[top, k:k + w] = rgb(cv(col, 0xffc070, .4))
                for j in range(top + 5, SKH - 4, 7):
                    for i in range(k + 3, min(k + w - 2, SKW), 5):
                        if r.rand() < .3:
                            a[j:j + 2, i:i + 2] = rgb(0xffd878 if deep else 0xe89850)
                k += w + r.randint(0, 6)
        return np.clip(a, 0, 255)
    if zone == 2:
        a = ramp(t, 0x0c3850, 0x125c70, 0x1c8c94, 0x38b8b0, 0x1c7c88, 0x0c4458)
        n = noise(105, (4, 1), (8, .8), (16, .5), size=SKH, wide=SKW)
        for k in range(9):                      # light, down from above
            x0, sl = k * 57 + 11, .35 * math.sin(k * 2.1)
            d = np.abs((x - x0 - y * sl + 256) % 512 - 256)
            a += (np.clip(1 - d / (7 + y * .13), 0, 1) * np.clip(1 - y / 150, 0, 1))[..., None] * np.array([50, 110, 100]) * .6
        r = np.random.RandomState(106)
        for deep, col, base in ((0, 0x2c98a0, 104), (1, 0x186874, 116), (2, 0x0c4454, 130)):     # the city
            k = 0
            while k < SKW:
                w = r.randint(12, 40)
                h = r.randint(10, 40)
                top = base - h
                dome = r.rand() < .35
                for i in range(k, min(k + w, SKW)):
                    q = (i - k - w / 2) / (w / 2)
                    tt = top - (int(w * .34 * math.sqrt(max(0, 1 - q * q))) if dome else 0)
                    if not dome and (i - k) % 8 < 3 and h > 24:
                        tt += 5
                    a[tt:, i] = rgb(col)
                    a[tt, i] = rgb(cv(col, 0xd0ffe8, .4))
                    if (i - k) % 7 == 3:
                        a[top + 8:top + 14, i] = rgb(cv(col, 0xf8f0a0, .5 if r.rand() < .6 else .05))
                k += w + r.randint(2, 14)
        return np.clip(a * (.86 + .25 * n[..., None]), 0, 255)
    a = ramp(t, 0x05040f, 0x120a30, 0x2c1260, 0x5c2090, 0x301060, 0x0a0620)
    n = noise(107, (4, 1), (8, .8), (16, .6), (32, .4), size=SKH, wide=SKW)
    c = np.abs(noise(108, (4, 1), (8, .7), (16, .4), size=SKH, wide=SKW) - .5)
    a = a * (.6 + .8 * n[..., None]) + np.clip(1 - c * 16, 0, 1)[..., None] * np.array([120, 40, 170]) * .7
    r = np.random.RandomState(109)
    for _k in range(260):
        i, j = r.randint(0, SKW), r.randint(0, 100)
        a[j, i] = rgb((0xffffff, 0xb0c8ff, 0xffc0f0)[r.randint(3)]) * r.uniform(.4, 1)
    d = np.hypot(x - 256, (y - 62) * 1.0)       # the Core, a long way off, with things going round it
    a += np.clip(1 - d / 80, 0, 1)[..., None] ** 2 * np.array([90, 150, 230])
    a[d < 13] = rgb(0xf0fcff)
    for r0, sq, col in ((34, .3, 0xa0e8ff), (52, .24, 0xe080ff), (74, .2, 0x7090ff)):
        e = np.abs(np.hypot(x - 256, (y - 62 - (x - 256) * .12) / sq) - r0)
        a = np.where((e < 1.6)[..., None] & ~((d < 13)[..., None] & (y < 62)[..., None]), rgb(col), a)
    for k in range(0, SKW, 32):                 # and the grid, going away for ever
        x1 = 256 + (k - 256) * 1.0
        for j in range(112, SKH):
            i = int(x1 + (k - 256) * (j - 112) * .02) % SKW
            a[j, i] = a[j, i] * .5 + rgb(0x40c8f0) * .5
    for j in (112, 114, 117, 121, 127, 135, 146):
        a[j] = a[j] * .5 + rgb(0x40c8f0) * .5
    return np.clip(a, 0, 255)



FONTS = os.path.join(HERE, "..", "..", "third_party", "fonts")
FAT = os.path.join(FONTS, "ninefold-outline-grotesque-bolditalic.ttf")
SIGNS = {126: 0xa9, 96: 0x2122}                 # two that the game writes as ~ and `


def letters():
    """The small letters: a plain bold grotesque with hard edges, on the baseline of the pixel font they stand in for."""
    f, out = ImageFont.truetype(os.path.join(FONTS, "ninefold-outline-grotesque-bold.ttf"), 11), {}
    for c in range(32, 127):
        w = max(1, round(f.getlength(chr(c))))
        im = Image.new("L", (w + 8, 14), 0)
        d = ImageDraw.Draw(im)
        d.fontmode = "1"
        d.text((4, 10), chr(c), font=f, fill=255, anchor="ls")
        a = np.asarray(im) > 0
        ink = np.flatnonzero(a.any(0))
        if len(ink):                            # one clear dot after each
            a, w = a[:, ink[0]:], ink[-1] - ink[0] + 2
        p = Pen(w, 14)
        ys, xs = np.nonzero(a[:, :w])
        p.put(0xffffff, *zip(xs.tolist(), ys.tolist()))
        out[c] = p
    p = Pen(10, 14)
    p.put(0xffffff, *[(q, r + 1) for r, row in enumerate(("###.#...#", ".#..##.##", ".#..#.#.#", ".#..#...#")) for q, v in enumerate(row) if v == "#"])
    out[0x2122] = p
    p = Pen(11, 14)
    p.put(0xffffff, *[(q, k + 2) for k, row in enumerate(("..#####..", ".#.....#.", "#..###..#", "#.#.....#", "#.#.....#", "#.#.....#", "#..###..#", ".#.....#.", "..#####..")) for q, v in enumerate(row) if v == "#"])
    out[0xa9] = p
    return [out[SIGNS.get(c, c)] for c in range(32, 127)]


def soft(size, chars, h, base):
    """Large letters, as how much of each dot they cover (the game puts the colour in); four dots of lean either side."""
    f, out = ImageFont.truetype(FAT, size * 4), []
    for c in chars:
        w = max(1, round(f.getlength(c) / 4))
        im = Image.new("L", ((w + 8) * 4, h * 4), 0)
        ImageDraw.Draw(im).text((16, base * 4), c, font=f, fill=255, anchor="ls")
        a = np.asarray(im, float).reshape(h, 4, w + 8, 4).mean((1, 3))
        a = np.round(a / 36.4) * 36.4
        p = Pen(w + 8, h)
        p.a[..., :3] = np.clip(a, 0, 255)[..., None].round()
        p.a[..., 3] = np.where(a > 8, 255, 0)
        out.append(p)
    return out


# The name: straight cuts, one weight, leaning. In hundredths of a letter's height, and all by hand.
NAME = {
    "V": (86, [[(0, 0), (30, 0), (46, 62), (62, 0), (92, 0), (61, 100), (31, 100)]], []),
    "E": (68, [[(0, 0), (66, 0), (66, 26), (29, 26), (29, 38), (59, 38), (59, 61), (29, 61), (29, 74), (66, 74), (66, 100), (0, 100)]], []),
    "C": (76, [[(16, 0), (74, 0), (74, 27), (36, 27), (30, 33), (30, 67), (36, 73), (74, 73), (74, 100), (16, 100), (0, 84), (0, 16)]], []),
    "T": (74, [[(0, 0), (76, 0), (76, 27), (53, 27), (53, 100), (23, 100), (23, 27), (0, 27)]], []),
    "O": (88, [[(18, 0), (68, 0), (86, 18), (86, 82), (68, 100), (18, 100), (0, 82), (0, 18)]], [[(35, 27), (51, 27), (57, 33), (57, 67), (51, 73), (35, 73), (29, 67), (29, 33)]]),
    "R": (80, [[(0, 0), (62, 0), (78, 16), (78, 48), (66, 60), (80, 100), (49, 100), (37, 64), (29, 64), (29, 100), (0, 100)]], [[(29, 24), (45, 24), (49, 28), (49, 38), (45, 42), (29, 42)]]),
}


def logo(w=300, h=90):
    """VECTOR, as it would be on the box: flat white on a hard dark edge, and the rest of the name on a bar under it."""
    z, tall, lean = 6, 57, .2
    im = Image.new("RGBA", (w * z, h * z), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    k = tall / 100

    def name(col, grow=0, dx=0, dy=0, holes=True):
        x0 = 10
        for ch in "VECTOR":
            wide, solid, hole = NAME[ch]

            def at(q):
                return [((x0 + px * k + (100 - py) * k * lean - 6 + dx) * z, (6 + py * k + dy) * z) for px, py in q]
            for q in solid:
                q = at(q)
                d.polygon(q, fill=col)
                if grow:
                    d.line(q + q[:2], fill=col, width=int(grow * 2 * z), joint="curve")
            if holes and not grow:
                for q in hole:
                    d.polygon(at(q), fill=(10, 16, 34, 255))
            x0 += wide * k - 2.6 + (6 if ch != "V" else 4)
    for n in range(8, 0, -1):
        name((226, 84, 20, 255), 2.4, n * .55, n * .55)
    name((10, 16, 34, 255), 2.4)
    name((250, 250, 244, 255))
    f = ImageFont.truetype(FAT, 13 * z)
    y = 69
    bar = [(6, y), (w - 8, y), (w - 12, y + 18), (2, y + 18)]
    d.polygon([((x + 1.6) * z, (q + 1.6) * z) for x, q in bar], fill=(10, 16, 34, 255))
    d.polygon([(x * z, q * z) for x, q in bar], fill=(226, 84, 20, 255))
    text = "BEYOND THE GRID"
    total = sum(f.getlength(c) for c in text) + (len(text) - 1) * 5.4 * z
    x = (w * z - total) / 2 - 3 * z
    for c in text:
        d.text((x, (y + 14) * z), c, font=f, fill=(255, 250, 236, 255), anchor="ls")
        x += f.getlength(c) + 5.4 * z
    a = np.asarray(im, float).reshape(h, z, w, z, 4)
    al = a[..., 3].mean((1, 3))
    c = (a[..., :3] * (a[..., 3:] / 255)).mean((1, 3)) / np.maximum(al / 255, 1e-6)[..., None]
    p = Pen(w, h)
    p.a[..., :3] = np.round(np.clip(c, 0, 255) / 17) * 17
    p.a[..., 3] = np.where(al > 127, 255, 0)
    return p


def maker(w=230, h=70):
    """Whose game it is, for the first screen."""
    z = 6
    im = Image.new("RGB", (w * z, h * z), (255, 255, 255))
    d = ImageDraw.Draw(im)
    ink = (52, 36, 140)
    f = ImageFont.truetype(FAT, 46 * z)
    d.text((w * z / 2, 44 * z), "indigo", font=f, fill=ink, anchor="ms")
    x0, x1 = w * z / 2 - f.getlength("indigo") / 2, w * z / 2 + f.getlength("indigo") / 2
    d.rectangle((x0, 54 * z, x1, 67 * z), fill=ink)
    g = ImageFont.truetype(FAT, 11 * z)
    text, gap = "COMPUTERS", 4 * z
    x = (x0 + x1 - sum(g.getlength(c) for c in text) - 8 * gap) / 2
    for c in text:
        d.text((x, 64.6 * z), c, font=g, fill=(255, 255, 255), anchor="ls")
        x += g.getlength(c) + gap
    a = np.asarray(im, float).reshape(h, z, w, z, 3).mean((1, 3))
    p = Pen(w, h)
    p.a[..., :3], p.a[..., 3] = np.round(a / 17) * 17, 255
    return p


def seg_at(xx, yy, x0, y0, x1, y1):
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((xx - x0) * dx + (yy - y0) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
    return np.hypot(xx - x0 - t * dx, yy - y0 - t * dy)


def small():
    """Little pictures for the edges of the screen."""
    out = []
    p = Pen(13, 15)                             # a crystal
    p.poly(0x1870c0, [(6.5, 0), (12.5, 5), (10, 12), (6.5, 15), (3, 12), (.5, 5)])
    p.poly(0x58c8f8, [(6.5, 1), (11, 5), (6.5, 13)]), p.poly(0xa8f0ff, [(6.5, 1), (2, 5), (6.5, 13)]), p.poly(0xf4ffff, [(6.5, 1), (4, 5), (6.5, 7), (9, 5)])
    out.append(("CRYSTAL", [p]))
    cells = []
    for on in (1, 0):                           # a cell, full and empty
        p = Pen(11, 16)
        p.box(0x101830, 0, 1, 11, 15), p.box(0x101830, 3, 0, 5, 2), p.box(0x8898b0, 4, 1, 3, 1), p.box(0x34405c, 1, 2, 9, 13)
        if on:
            p.box(0x1c78d8, 2, 3, 7, 11), p.box(0x58c8ff, 2, 3, 5, 9), p.box(0xd8f8ff, 3, 4, 2, 6)
        else:
            p.box(0x1c2438, 2, 3, 7, 11)
        cells.append(p)
    out.append(("CELL", cells))
    sh = []
    for on in (1, 0):                           # a record
        p = Pen(14, 14)
        p.poly(0x3c1848 if on else 0x181c30, [(7, 0), (14, 7), (7, 14), (0, 7)])
        p.poly(0xffb8f0 if on else 0x343c58, [(7, 1.5), (12.5, 7), (7, 12.5), (1.5, 7)])
        p.poly(0xf060c8 if on else 0x28304a, [(7, 7), (12.5, 7), (7, 12.5), (1.5, 7)])
        if on:
            p.box(0xffffff, 5, 4, 2, 2)
        sh.append(p)
    out.append(("SHARD", sh))
    p = Pen(20, 18)                             # his face, for the menus
    p.ball(0x20283c, 10, 9, 10, 9), p.ball(0xf4f0e4, 10, 9, 9, 8), p.ball(0x101830, 10, 9, 6.4), p.ball(0x2890e8, 10, 9, 5), p.ball(0x98ecff, 10, 9, 3.4), p.ball(0x081024, 10, 9, 2.2), p.put(0xffffff, (7, 6), (8, 6), (7, 7))
    out.append(("FACE", [p]))
    nulls = []
    for k in range(3):                          # its: open, half shut, wide
        p = Pen(44, 44)
        for a in range(8):
            q = a * math.tau / 8 + .2
            c, s = math.cos(q), math.sin(q)
            p.poly((0x201838, 0x2c2250)[a % 2], [(22 + c * 21.5, 22 + s * 21.5), (22 + math.cos(q + .5) * 15, 22 + math.sin(q + .5) * 15), (22, 22), (22 + math.cos(q - .5) * 15, 22 + math.sin(q - .5) * 15)])
        p.ball(0x100c20, 22, 22, 15), p.ball(0xd4ccec, 22, 22, 13.6), p.ball(0x9c90c4, 23, 24, 12.4), p.ball(0xe8e4fc, 21, 20.5, 11.6)
        p.ball(0x701c60, 22, 22, 8.4), p.ball(0xff50a8, 22, 22, 7), p.ball(0xffb8dc, 22, 22, 4.4 if k != 2 else 5.4), p.ball(0x180820, 22, 22, (2.8, 2.8, 1.6)[k], (5.6, 4, 5.6)[k]), p.ball(0xffffff, 18.5, 17.5, 1.8)
        if k == 1:
            p.poly(0x2c2250, [(6, 8), (38, 8), (36, 18.5), (22, 16.5), (8, 18.5)]), p.poly(0x201838, [(8, 34), (22, 28.5), (36, 34), (30, 38), (14, 38)])
        nulls.append(p)
    out.append(("NULL", nulls))
    return out


def bake():
    ts = []
    for name, f in T:
        t = f()
        ts.append((name, pack16(t.a, t.hole)))
    skies = [pack16(sky(k)) for k in range(4)]
    named = [("LOGO", [logo()])] + small() + [("MAKER", [maker()]), ("FONT", letters()), ("BIG", soft(21, map(chr, range(32, 127)), 26, 20)), ("RANK", soft(46, "-CBAS", 50, 42))]
    pics, names = bundle([(n, [p.a for p in ps]) for n, ps in named])
    count = struct.unpack(">I", pics[:4])[0]
    head = "/* Made by apps/vector/art.py; do not change it here. */\nenum { " + ", ".join("P_%s = %d" % (n, k) for n, k in names) + ", P_COUNT = %d };\n" % count
    head += "enum { " + ", ".join("X_%s" % n.upper() for n, _ in ts) + ", X_COUNT };\nenum { SKW = %d, SKH = %d };\n" % (SKW, SKH)
    data = b"".join(a.astype(">u2").tobytes() for _, a in ts) + b"".join(a.astype(">u2").tobytes() for a in skies)
    return pics, data, head, ts, skies


def blob():
    pics, data, head, _, _ = bake()
    return struct.pack(">I", len(data)) + data + pics, head


if __name__ == "__main__":
    pics, data, head, ts, skies = bake()
    open(sys.argv[1], "wb").write(struct.pack(">I", len(data)) + data + pics)
    if not (os.path.exists(sys.argv[2]) and open(sys.argv[2]).read() == head):
        open(sys.argv[2], "w").write(head)
    if len(sys.argv) > 3:
        def show(a):
            v = np.stack([(a >> 10 & 31), (a >> 5 & 31), a & 31], -1).astype(np.uint8) * 8
            v[a >= 0x8000] = (255, 0, 255)
            return Image.fromarray(v)
        im = Image.new("RGB", (12 * 130, 5 * 130 + 2 * 330 + 280), (30, 30, 40))
        for k, (_, a) in enumerate(ts):
            im.paste(show(a).resize((128, 128), 0), (k % 12 * 130, k // 12 * 130))
        for k, a in enumerate(skies):
            im.paste(show(a).resize((768, 240)), (k % 2 * 780, 655 + k // 2 * 250))
        lg = Image.fromarray(logo().a, "RGBA").resize((300 * 3, 90 * 3), 0)
        im.paste(lg, (10, 1160), lg)
        x = 840
        for _, ps in small():
            for p in ps:
                q = Image.fromarray(p.a, "RGBA").resize((p.w * 3, p.h * 3), 0)
                im.paste(q, (x, 1170), q)
                x += p.w * 3 + 8
        im.save(sys.argv[3])
