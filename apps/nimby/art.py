#!/usr/bin/env python3
"""Nimby's pictures (original pixel art; 1.0): little models put together
dot by dot (16 to a square of the map each way), and seen from the corner,
two dots across for one down, in the way of the early 1990s. 64 colours in
all; art.h says which are changed by the season, the night and the clock.
    python3 apps/nimby/art.py SHEET.png     a look at all of them
    python3 apps/nimby/art.py FILE.bin      as the program has them
resources.py puts `blob()` in the program."""
import math
import random
import struct
import sys

PAL = """000000 1a1c2c 3a3e52 5a6072 8a90a0 b6bac6 dfe2e8 ffffff
2f6a3c 3f8644 58a34c 7cbf58 1e4636 2a6440 43884a 6aa850
26448c 335fb0 4a80cc 8cc0ea dcc48c b89864 74303a a4443e
cf6a50 4a3034 785040 a87c50 c4943c e8c458 f8ecb4 e07838
2a4262 40709a 84b8d4 5a3a70 8e60a8 2c7270 58ac9c eca0a4
36425e 4c6488 d04040 484a5a 5c5e6e e4dcb8 a48c60 866e4a
e04828 f89038 ffe070 6c7484 9ca4b0 d8b08c 1c5a4a f0f4f8
3c2c50 c8d870 7090b8 506a50 e8a040 b03060 404860 909878""".split()
(_, INK, G1, G2, G3, G4, G5, WHITE, GR0, GR1, GR2, GR3, T0, T1, T2, T3, W0, W1, W2, W3, SAND, SAND2, B0, B1, B2, N0, N1, N2, Y0, Y1, Y2, OR,
 A0, A1, A2, P0, P1, C0, C1, PINK, WIN, WIN2, BEACON, R0, R1, LINE, D1, D0, F0, F1, F2, S0, S1, TAN, DEEP, SNOW, V0, LIME, SKY, MOSS, GOLD, WINE, SL0, OLIVE) = range(64)

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def dith(a, b, t, x, y):
    """b by t of 16, else a, in the pattern of the time."""
    return b if BAYER[y & 3][x & 3] < t else a


SMOKE, KEEP = {}, []                    # where smoke comes from, by picture


class Model:
    """Dots in a box n squares wide; each has a colour for its top, its left
    side (facing +y) and its right side (facing +x)."""

    def __init__(self, n=1, ground=None, seed=1):
        self.n, self.v, self.r, self.smoke = n, {}, random.Random(seed), []       # smoke: where it comes out
        s = 16 * n
        for x in range(s):
            for y in range(s):
                c = (ground or grass)(self, x, y)
                self.v[x, y, 0] = (c, c, c)

    def dot(self, x, y, z, m):
        if 0 <= x < 16 * self.n and 0 <= y < 16 * self.n:
            self.v[int(x), int(y), int(z)] = (m, m, m) if isinstance(m, int) else m

    def box(self, x0, y0, z0, x1, y1, z1, m):          # up to, not with, x1 y1 z1
        for x in range(x0, x1):
            for y in range(y0, y1):
                for z in range(z0, z1):
                    if x in (x0, x1 - 1) or y in (y0, y1 - 1) or z in (z0, z1 - 1):
                        self.dot(x, y, z, m)

    def shade(self, x0, y0, z0, x1, y1, z1, l2, r2):     # the walls run into a darker colour toward the ground
        h = z1 - z0
        for z in range(z0, z1):
            t = int(12 * (z1 - z) / h) - 2
            for x in range(x0, x1):
                self.side(x, y1 - 1, z, left=lambda c, x=x: dith(c, l2, t, x, z))
            for y in range(y0, y1):
                self.side(x1 - 1, y, z, right=lambda c, y=y: dith(c, r2, t, y, z))

    def side(self, x, y, z, left=None, right=None):
        if (x, y, z) in self.v:
            t, l, r = self.v[x, y, z]
            self.v[x, y, z] = (t, left(l) if callable(left) else l if left is None else left, right(r) if callable(right) else r if right is None else right)

    def windows(self, x0, y0, z0, x1, y1, z1, dx=3, dz=4, w=1, h=2, start=1, two=0.35, sill=None):
        """On both walls that show, in rows; some of them the other sort (which is lit at another time)."""
        for z in range(z0, z1 - h + 1, dz):
            for wall in range(2):
                a, b = (x0, x1) if wall == 0 else (y0, y1)
                for u in range(a + start, b - w - start + 1 + (start == 0), dx):
                    c = WIN2 if self.r.random() < two else WIN
                    for i in range(w):
                        for j in range(h):
                            if wall == 0:
                                self.side(u + i, y1 - 1, z + j, left=c)
                            else:
                                self.side(x1 - 1, u + i, z + j, right=c)
                        if sill is not None:
                            if wall == 0:
                                self.side(u + i, y1 - 1, z - 1, left=sill)
                            else:
                                self.side(x1 - 1, u + i, z - 1, right=sill)

    def rim(self, x0, y0, x1, y1, z, m):
        for x in range(x0, x1):
            self.dot(x, y0, z, m), self.dot(x, y1 - 1, z, m)
        for y in range(y0, y1):
            self.dot(x0, y, z, m), self.dot(x1 - 1, y, z, m)

    def gable(self, x0, y0, x1, y1, z, along, light, dark, wall):
        """A pitched roof, its ridge along x or y; eaves stick out by one."""
        a0, a1 = (y0 - 1, y1 + 1) if along == "x" else (x0 - 1, x1 + 1)
        b0, b1 = (x0 - 1, x1 + 1) if along == "x" else (y0 - 1, y1 + 1)
        half = (a1 - a0) / 2
        for a in range(a0, a1):
            up = int(min(a - a0, a1 - 1 - a) * 0.75)
            front = a - a0 >= half
            for b in range(b0, b1):
                x, y = (b, a) if along == "x" else (a, b)
                m = dark if front == (along == "y") else light
                if (up + (b & 1)) % 3 == 0:
                    m = (m[1], m[1], m[2])
                for k in range(0, up + 1):
                    end = b in (b0 + 1, b1 - 2)
                    if k == up or b in (b0, b1 - 1) and k >= up - 1:
                        self.dot(x, y, z + k, m)
                    elif end and b0 < b < b1 - 1:
                        self.dot(x, y, z + k, wall)

    def drum(self, cx, cy, r, z0, z1, m, top=None):         # a round thing, lit from the left
        t, l, d = m
        for x in range(int(cx - r), int(cx + r) + 1):
            for y in range(int(cy - r), int(cy + r) + 1):
                dx, dy = x + .5 - cx, y + .5 - cy
                if dx * dx + dy * dy <= r * r + .2:
                    k = (dx - dy) / (r * 1.42)                # -1 at the left, 1 at the right
                    for z in range(z0, z1):
                        c = t if k < -.55 else dith(t, l, int((k + .55) * 26), x + y, z) if k < 0 else dith(l, d, int(k * 20), x + y, z)
                        self.dot(x, y, z, (top if top is not None and z == z1 - 1 else c, c, c))

    def ball(self, cx, cy, cz, r, cols, squash=1.0):         # cols: dark to light
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            for y in range(int(cy - r) - 1, int(cy + r) + 2):
                for z in range(max(1, int(cz - r)), int(cz + r) + 2):
                    dx, dy, dz = x + .5 - cx, y + .5 - cy, (z - cz) / squash
                    if dx * dx + dy * dy + dz * dz <= r * r:
                        lit = (-.55 * dx * .4 + .5 * dy * .5 - .3 * dx + .95 * dz) / r + self.r.uniform(-.28, .28)
                        i = min(max(int((lit + .9) / 1.8 * len(cols)), 0), len(cols) - 1)
                        self.dot(x, y, z, cols[i])

    def tree(self, x, y, big=0):
        h = 3 + big + self.r.randrange(2)
        for z in range(1, h):
            self.dot(x, y, z, (N1, N1, N0))
        self.ball(x + .5, y + .5, h + 1.4 + big * .5, 2.1 + big * .7, (T0, T1, T1, T2, T3), 1.15)

    def pine(self, x, y, h=9):
        self.dot(x, y, 1, N0)
        for z in range(2, h):
            r = (h - z) * .36 + (.5 if z % 3 == 2 else 0)
            for i in range(-3, 4):
                for j in range(-3, 4):
                    if i * i + j * j <= r * r + .3:
                        self.dot(x + i, y + j, z, T0 if i - j > 0 else T1 if self.r.random() < .75 else T2)

    def picture(self):
        """(width, height, how far up the ground's top corner is, dots)"""
        s = 16 * self.n
        top = max(z - (x + y) // 2 for x, y, z in self.v)
        top = max(top, 0)
        w, h = 32 * self.n, 16 * self.n + 1 + top
        px = [[0] * w for _ in range(h)]
        for (x, y, z), (t, l, r) in sorted(self.v.items(), key=lambda i: (i[0][0] + i[0][1], i[0][2], i[0][0])):
            sx, sy = s - 1 + x - y, top + (x + y) // 2 - z
            if (x, y, z + 1) not in self.v:
                px[sy][sx] = px[sy][sx + 1] = t
            if z and (x, y + 1, z) not in self.v:
                px[sy + 1][sx] = l
            elif z:
                px[sy + 1][sx] = l
            if z:
                px[sy + 1][sx + 1] = r
        SMOKE[id(px)] = [(x - y, (x + y) // 2 - z) for x, y, z in self.smoke]
        KEEP.append(px)
        return w, 16 * self.n + top, top, px


# ---- what is under things ----
def grass(m, x, y):
    k = m.r.random()
    return GR0 if k < .05 else GR3 if k < .10 else GR1 if k < .34 or (x + y) % 7 == 0 and k < .5 else GR2


def paving(m, x, y):
    return G4 if x % 4 == 0 or y % 4 == 0 else G5 if m.r.random() < .85 else G4


def yard(m, x, y):
    return D1 if m.r.random() < .8 else D0


def tarmac(m, x, y):
    return R0 if m.r.random() < .8 else R1


BRICK, CREAM, GREYS, TANS = (B2, B1, B0), (Y2, Y2, TAN), (G4, G4, G3), (TAN, TAN, N2)
CONC, BLUE, TEAL, DARK, PURPLE = (G5, G5, G4), (A2, A1, A0), (C1, C1, C0), (G3, G2, G1), (P1, P1, P0)
RED_ROOF, SLATE, BROWN_ROOF, GREEN_ROOF = ((B2, B1, B1), (B1, B0, B0)), ((G3, G2, G2), (G2, G1, G1)), ((N2, N1, N1), (N1, N0, N0)), ((C1, C0, C0), (C0, DEEP, DEEP))


def house(seed, wall, roof, along, x0=3, y0=3, x1=12, y1=11, h=6, extra=None):
    m = Model(1, seed=seed)
    m.box(x0, y0, 1, x1, y1, h, wall)
    m.windows(x0, y0, 3, x1, y1, h - 1, dx=4, w=2, h=2)
    mid = (x0 + x1) // 2
    for z in range(1, 4):
        m.side(mid, y1 - 1, z, left=[N1, B1, C0, P0][seed % 4])
    m.gable(x0, y0, x1, y1, h, along, roof[0], roof[1], wall)
    m.box(x0 + 1, y0 + 1, h, x0 + 3, y0 + 3, h + 6, (B1, B1, B0))
    for y in range(y1, 16):                 # a path to the gate
        m.dot(mid, y, 0, SAND2)
    if extra:
        extra(m)
    return m


def hedge(m, x0, y0, x1, y1):
    for x in range(x0, x1):
        for y in range(y0, y1):
            m.dot(x, y, 1, T1 if m.r.random() < .7 else T2), m.dot(x, y, 2, T2 if m.r.random() < .7 else T3)


def flowers(m, *at):
    for x, y in at:
        m.dot(x, y, 1, m.r.choice((PINK, Y1, WHITE, B2)))


def pool(m, x0, y0, x1, y1):
    for x in range(x0 - 1, x1 + 1):
        for y in range(y0 - 1, y1 + 1):
            m.dot(x, y, 0, W3 if x0 <= x < x1 and y0 <= y < y1 and (x + y) % 5 else W2 if x0 <= x < x1 and y0 <= y < y1 else G5)


def homes():
    out = [[], [], [], []]
    out[0] = [
        house(4, CREAM, RED_ROOF, "x", extra=lambda m: (m.tree(13, 3), hedge(m, 1, 14, 6, 15), flowers(m, (10, 13), (12, 13), (2, 12)))),
        house(5, BRICK, SLATE, "y", 4, 2, 12, 11, extra=lambda m: (m.tree(1, 12), hedge(m, 14, 2, 15, 10), flowers(m, (13, 13), (11, 14)))),
        house(6, (WHITE, G5, G4), GREEN_ROOF, "x", 2, 2, 11, 9, 5, extra=lambda m: (pool(m, 9, 11, 14, 14), m.pine(13, 4, 10))),
        house(7, TANS, BROWN_ROOF, "y", 3, 3, 12, 12, 5, extra=lambda m: (m.tree(1, 3), m.tree(14, 13), flowers(m, (2, 14), (4, 14)))),
        house(8, (C1, C1, C0), RED_ROOF, "x", 3, 4, 13, 12, 5, extra=lambda m: (hedge(m, 0, 0, 1, 12), m.tree(13, 1, 1))),
    ]
    for seed, wall, roof in ((11, BRICK, SLATE), (12, CREAM, BROWN_ROOF)):       # a terrace: three doors, three chimneys
        m = Model(1, seed=seed)
        m.box(1, 3, 1, 15, 11, 9, wall)
        m.windows(1, 3, 6, 15, 11, 9, dx=3, w=1, h=2, sill=G5 if wall is BRICK else TAN)
        for i in range(3):
            for z in range(1, 4):
                m.side(2 + i * 5, 10, z, left=(C0, P0, B1)[i]), m.side(4 + i * 5, 10, z, left=WIN if z > 1 else None)
            m.box(1 + i * 5, 5, 9, 3 + i * 5, 7, 15, (B1, B1, B0))
            m.dot(2 + i * 5, 12, 0, G4), m.dot(2 + i * 5, 13, 0, G4), m.dot(2 + i * 5, 14, 0, G4)
        m.gable(1, 3, 15, 11, 9, "x", roof[0], roof[1], wall)
        hedge(m, 0, 14, 2, 15), hedge(m, 4, 14, 7, 15), hedge(m, 9, 14, 12, 15)
        out[1].append(m)
    m = Model(1, seed=13)                                                       # maisonettes
    m.box(2, 2, 1, 14, 12, 12, (Y2, Y2, TAN)), m.shade(2, 2, 1, 14, 12, 12, TAN, N2)
    m.windows(2, 2, 3, 14, 12, 12, dx=3, dz=4, w=2, h=2, sill=B1)
    m.box(1, 1, 12, 15, 13, 13, (B2, B1, B0)), m.box(4, 4, 13, 12, 10, 14, (B1, B0, B0)), m.tree(14, 14)
    out[1].append(m)
    for seed, wall, dark, h, trim in ((21, BRICK, (B0, N0), 24, Y2), (22, CONC, (G4, G2), 28, C1), (23, CREAM, (TAN, N2), 21, B1)):       # flats
        m = Model(1, seed=seed)
        m.box(2, 2, 1, 14, 13, h, wall), m.shade(2, 2, 1, 14, 13, h, *dark)
        m.windows(2, 2, 3, 14, 13, h - 1, dx=3, dz=4, w=2 if seed == 22 else 1, h=2)
        for z in range(5, h - 1, 4):
            for x in range(6, 10):
                m.dot(x, 13, z - 3, (trim, trim, trim))
        m.rim(2, 2, 14, 13, h, (trim, trim, G3)), m.box(4, 4, h, 8, 8, h + 4, GREYS)
        m.drum(11, 6, 1.6, h, h + 4, (N2, N1, N0))
        m.tree(0, 14), m.tree(14, 15)
        out[2].append(m)
    for seed, wall, dark, trim, h1, h2 in ((31, CONC, (G4, G2), (C1, C0), 58, 44), (33, BRICK, (B0, N0), (Y2, TAN), 46, 62), (34, (TAN, TAN, N2), (N2, N1), (WHITE, G5), 52, 36)):
        m = Model(2, paving, seed)                                                   # a pair of towers round a garden
        for x in range(2, 30):
            for y in range(20, 30):
                m.dot(x, y, 0, grass(m, x, y))
        for x0, y0, h in ((2, 2, h1), (18, 4, h2)):
            m.box(x0, y0, 1, x0 + 12, y0 + 13, h, wall), m.shade(x0, y0, 1, x0 + 12, y0 + 13, h, *dark)
            m.windows(x0, y0, 5, x0 + 12, y0 + 13, h - 2, dx=2, dz=4, w=1, h=2, two=.5)
            for z in range(8, h - 2, 8):
                for x in range(x0, x0 + 12):
                    m.side(x, y0 + 12, z, left=trim[0])
                for y in range(y0, y0 + 13):
                    m.side(x0 + 11, y, z, right=trim[1])
            m.rim(x0, y0, x0 + 12, y0 + 13, h, (G5, G5, G3)), m.box(x0 + 3, y0 + 3, h, x0 + 8, y0 + 8, h + 5, GREYS)
            m.dot(x0 + 5, y0 + 5, h + 5, G2), m.dot(x0 + 5, y0 + 5, h + 6, BEACON)
        for x, y in ((4, 24), (10, 27), (16, 23), (24, 26), (28, 21)):
            m.tree(x, y, 1)
        out[3].append(m)
    m = Model(2, seed=32)                                                      # one great block, stepped
    for i, (a, h) in enumerate(((2, 22), (6, 40), (10, 54))):
        z0 = 1 if i == 0 else ((2, 22), (6, 40))[i - 1][1]
        m.box(a, a, z0, 32 - a, 30 - a, h, (Y2, Y2, TAN)), m.shade(a, a, z0, 32 - a, 30 - a, h, TAN, N2)
        m.windows(a, a, z0 + 2, 32 - a, 30 - a, h - 1, dx=3, dz=4, w=2, h=2, two=.4)
        m.rim(a, a, 32 - a, 30 - a, h, (B2, B1, B0))
        for t in range(a + 1, 31 - a, 4):
            if i < 2:
                m.ball(t + .5, 28 - a + .5, h + 1.5, 1.6, (T0, T1, T2, T3)), m.ball(30 - a + .5, t + .5, h + 1.5, 1.6, (T0, T1, T2))
    m.box(14, 13, 54, 18, 17, 62, BRICK), m.gable(14, 13, 18, 17, 62, "x", *GREEN_ROOF, BRICK)
    for z in range(1, 6):
        for x in range(14, 18):
            m.side(x, 27, z, left=N0)
    out[3].append(m)
    return out


def awning(m, x0, x1, y, z, a, b):
    for x in range(x0, x1):
        for k in range(3):
            m.dot(x, y + k, z - k // 2, (a, a, a) if (x // 2) % 2 else (b, b, b))


def shops():
    out = [[], [], [], []]
    for seed, wall, a, b, sign in ((41, BRICK, B2, WHITE, Y1), (42, CREAM, C0, WHITE, B1), (43, (PINK, PINK, B2), Y1, WHITE, P0), (44, TEAL, OR, Y2, WHITE)):
        m = Model(1, paving, seed)
        m.box(1, 2, 1, 15, 12, 8, wall), m.rim(1, 2, 15, 12, 8, (G5, wall[1], wall[2]))
        for x in range(2, 14):
            for z in range(2, 4):
                m.side(x, 11, z, left=WIN2 if x not in (7, 8) else N0)
            m.side(x, 11, 6, left=sign)
        for x in range(3, 13, 2):
            m.side(x, 11, 6, left=INK)
        m.windows(1, 2, 3, 15, 12, 6, dx=3, w=2, h=2)
        awning(m, 1, 15, 12, 5, a, b)
        m.box(4, 4, 8, 7, 7, 10, GREYS)
        if seed in (42, 44):
            m.tree(14, 14)
        out[0].append(m)
    for seed, wall, h, trim in ((51, BRICK, 17, Y1), (52, BLUE, 19, WHITE), (53, CREAM, 15, P1)):
        m = Model(1, paving, seed)
        m.box(1, 1, 1, 15, 13, h, wall), m.shade(1, 1, 1, 15, 13, h, wall[2], {B0: N0, A0: INK, TAN: N2}[wall[2]])
        m.windows(1, 1, 8, 15, 13, h - 1, dx=3, dz=4, w=2, h=2)
        for x in range(2, 14):
            for z in range(2, 5):
                m.side(x, 12, z, left=WIN2 if x % 4 else trim)
        for y in range(2, 12):
            for z in range(2, 5):
                m.side(14, y, z, right=WIN if y % 4 else trim)
        awning(m, 1, 15, 13, 6, trim, B1 if trim != P1 else WHITE)
        m.rim(1, 1, 15, 13, h, (trim, trim, G3)), m.box(5, 4, h, 9, 7, h + 3, GREYS)
        out[1].append(m)
    m = Model(1, paving, 61)                                                   # offices in glass
    m.box(2, 2, 1, 14, 14, 33, (A2, A1, A0))
    for z in range(3, 32):
        for u in range(2, 14):
            c = WIN2 if (u * 7 + z // 3 * 5) % 4 else WIN
            m.side(u, 13, z, left=A2 if z % 3 == 0 else dith(A1, c, 10, u, z)), m.side(13, u, z, right=A1 if z % 3 == 0 else dith(A0, c, 8, u, z))
    m.rim(2, 2, 14, 14, 33, (WHITE, A2, A1)), m.box(5, 5, 33, 10, 10, 36, GREYS)
    for z in range(36, 43):
        m.dot(7, 7, z, G2)
    m.dot(7, 7, 43, BEACON)
    out[2].append(m)
    m = Model(1, paving, 62)                                                   # and in stone, stepped
    for a, z0, h in ((1, 1, 20), (3, 20, 30), (5, 30, 36)):
        m.box(a, a, z0, 16 - a, 15 - a, h, (Y2, Y2, TAN)), m.shade(a, a, z0, 16 - a, 15 - a, h, TAN, N2)
        m.windows(a, a, z0 + 2, 16 - a, 15 - a, h - 1, dx=2, dz=4, w=1, h=3)
        m.rim(a, a, 16 - a, 15 - a, h, (WHITE, Y2, TAN))
    for z in range(36, 44):
        m.dot(7, 7, z, (Y1, Y1, Y0))
    out[2].append(m)
    m = Model(1, paving, 63)                                                   # a department store with a sign
    m.box(1, 1, 1, 15, 14, 22, PURPLE), m.shade(1, 1, 1, 15, 14, 22, P0, V0)
    m.windows(1, 1, 7, 15, 14, 21, dx=3, dz=4, w=2, h=2, two=.6)
    for x in range(2, 14):
        for z in range(2, 5):
            m.side(x, 13, z, left=WIN2 if x % 3 else Y1), m.side(14, x, z, right=WIN2 if x % 3 else Y1)
    m.box(2, 12, 22, 14, 13, 28, (Y1, Y1, Y0))
    for i, row in enumerate(("#.#.##.#.#", "###.#..###", "#.#.##.#.#")):
        for j, c in enumerate(row):
            if c == "#":
                m.side(3 + j, 12, 26 - i, left=B0)
    out[2].append(m)
    m = Model(2, paving, 71)                                                   # the tall one
    for a, z0, h in ((2, 1, 14), (5, 14, 62), (8, 62, 76), (11, 76, 84)):
        m.box(a, a, z0, 32 - a, 32 - a, h, (A2, A1, A0))
        for z in range(z0 + 1, h):
            for u in range(a, 32 - a):
                pier = (u - a) % 4 == 0
                c = WIN2 if (u * 5 + z // 4 * 3) % 7 < 3 else WIN
                m.side(u, 31 - a, z, left=G5 if pier else A1 if z % 4 == 0 else c), m.side(31 - a, u, z, right=G3 if pier else A0 if z % 4 == 0 else c)
        m.rim(a, a, 32 - a, 32 - a, h, (WHITE, G5, G3))
    m.drum(16, 16, 1.4, 84, 92, (G5, G4, G2))
    for z in range(92, 100):
        m.dot(15, 15, z, G4)
    m.dot(15, 15, 100, BEACON)
    for x, y in ((29, 30), (22, 30), (30, 22), (15, 30), (30, 15)):
        m.tree(x, y)
    out[3].append(m)
    for seed, one, two in ((72, (TEAL, C0, DEEP), ((B2, B2, B1), B1, B0)), (73, (PURPLE, P0, V0), (TEAL, C0, DEEP)), (74, ((Y1, Y1, Y0), Y0, N1), (BLUE, A0, INK))):
        m = Model(2, paving, seed)                                                   # twin slabs over a shopping hall
        m.box(2, 2, 1, 30, 30, 10, CREAM), m.windows(2, 2, 3, 30, 30, 9, dx=4, dz=5, w=3, h=4, two=.7), m.rim(2, 2, 30, 30, 10, (B2, B1, B0))
        for y0, h, c in ((4, 70 - seed % 3 * 6, one), (18, 50 + seed % 3 * 4, two)):
            m.box(5, y0, 10, 27, y0 + 9, h, c[0])
            m.windows(5, y0, 12, 27, y0 + 9, h - 1, dx=2, dz=3, w=1, h=2, two=.45)
            m.shade(5, y0, 10, 27, y0 + 9, 14, c[1], c[2]), m.rim(5, y0, 27, y0 + 9, h, (WHITE, Y1, Y0))
            m.box(9, y0 + 2, h, 15, y0 + 6, h + 4, GREYS)
        out[3].append(m)
    return out


def chimney(m, x, y, z0, z1, r=1.6, c=(B2, B1, B0)):
    m.drum(x, y, r, z0, z1, c, INK), m.drum(x, y, r, z1 - 4, z1 - 2, (WHITE, WHITE, G4))
    m.smoke.append((int(x), int(y), z1))


def sawtooth(m, x0, y0, x1, y1, z, n):
    w = (x1 - x0) // n
    for i in range(n):
        for k in range(w):
            up = (w - 1 - k) * 5 // w
            for y in range(y0, y1):
                for j in range(up + 1):
                    if j == up or y == y1 - 1 or k == 0:
                        m.dot(x0 + i * w + k, y, z + j, (G4 if k else WIN2, G4, G3) if y != y1 - 1 else (G4, G3, G3))


def works():
    out = [[], [], [], []]
    for seed, wall, roof in ((81, TANS, GREEN_ROOF), (82, GREYS, RED_ROOF), (83, BRICK, SLATE)):       # sheds
        m = Model(1, yard, seed)
        m.box(1, 2, 1, 13, 11, 6, wall), m.gable(1, 2, 13, 11, 6, "x", *roof, wall)
        for x in range(4, 8):
            for z in range(1, 5):
                m.side(x, 10, z, left=G2 if z % 2 else G3)
        for x, y in ((10, 13), (12, 13), (11, 14)):
            m.box(x, y, 1, x + 2, y + 2, 3, (N2, N1, N0))
        out[0].append(m)
    m = Model(1, yard, 91)
    m.box(1, 2, 1, 15, 14, 8, BRICK), m.windows(1, 2, 3, 15, 14, 7, dx=3, w=2, h=3), sawtooth(m, 1, 2, 13, 14, 8, 3), chimney(m, 13.5, 3.5, 1, 24)
    out[1].append(m)
    m = Model(1, yard, 92)                                                     # tanks
    for x, y, h, c in ((4.5, 5, 13, (WHITE, G5, G3)), (11, 4.5, 10, (WHITE, G5, G3)), (5, 12, 8, (Y1, Y1, Y0))):
        m.drum(x, y, 3.4, 1, h, c, G5)
    m.box(9, 9, 1, 15, 15, 6, TEAL), m.windows(9, 9, 3, 15, 15, 6, dx=3, w=1, h=2)
    for x in range(5, 12):
        m.dot(x, 8, 5, OR)
    out[1].append(m)
    m = Model(1, yard, 93)
    m.box(1, 1, 1, 15, 9, 13, GREYS), m.windows(1, 1, 3, 15, 9, 12, dx=2, dz=4, w=1, h=2), m.rim(1, 1, 15, 9, 13, (Y1, Y1, Y0))
    m.box(2, 11, 1, 6, 15, 4, (B2, B1, B0)), m.box(8, 11, 1, 12, 15, 4, (A2, A1, A0)), m.box(4, 11, 4, 8, 15, 7, (Y1, Y0, Y0))
    out[1].append(m)
    m = Model(1, yard, 101)                                                    # a refinery
    for x, h, c in ((3, 30, (G5, G4, G2)), (7, 24, (WHITE, G5, G3)), (11, 34, (G5, G4, G2))):
        m.drum(x + .5, 4, 1.8, 1, h, c)
        for z in range(6, h, 6):
            m.drum(x + .5, 4, 2.4, z, z + 1, (Y1, Y0, N1))
    m.drum(4.5, 11.5, 3.6, 1, 11, (WHITE, G5, G3), G5), m.box(9, 9, 1, 15, 15, 9, BRICK), m.windows(9, 9, 3, 15, 15, 8, dx=2, dz=3)
    for z in range(1, 38):
        m.dot(14, 2, z, G2)
    m.dot(14, 2, 38, F1), m.dot(14, 2, 39, F2)
    out[2].append(m)
    m = Model(1, yard, 102)                                                    # a mill, two chimneys
    m.box(1, 1, 1, 15, 12, 19, BRICK), m.shade(1, 1, 1, 15, 12, 19, B0, N0), m.windows(1, 1, 3, 15, 12, 18, dx=2, dz=4, w=1, h=3)
    m.rim(1, 1, 15, 12, 19, (B2, B2, B1)), chimney(m, 4, 4, 19, 38), chimney(m, 9.5, 4, 19, 33)
    m.box(2, 13, 1, 7, 16, 4, (N2, N1, N0))
    out[2].append(m)
    m = Model(2, yard, 111)                                                    # the great works
    m.box(2, 2, 1, 30, 16, 16, BRICK), m.shade(2, 2, 1, 30, 16, 16, B0, N0), m.windows(2, 2, 4, 30, 16, 15, dx=3, dz=5, w=2, h=3)
    sawtooth(m, 2, 2, 27, 16, 16, 5)
    for x in (4, 10, 16):
        chimney(m, x + .5, 5, 16, 50, 2.2)
    m.box(14, 18, 1, 30, 30, 12, GREYS), m.windows(14, 18, 4, 30, 30, 11, dx=4, dz=4, w=2, h=2), m.rim(14, 18, 30, 30, 12, (Y1, Y1, Y0))
    for x, y in ((5, 22), (5, 28), (11, 28)):
        m.drum(x, y, 2.8, 1, 12, (WHITE, G5, G3), G5)
    out[3].append(m)
    m = Model(2, yard, 112)                                                    # and a steel mill
    m.box(2, 14, 1, 30, 30, 14, (C1, C0, DEEP)), m.windows(2, 14, 3, 30, 30, 12, dx=3, dz=5, w=2, h=2), m.gable(2, 14, 30, 30, 14, "x", *SLATE, (C1, C0, DEEP))
    for x, h in ((6, 46), (15, 40), (24, 52)):
        m.drum(x, 6, 4, 1, h - 14, (N2, N1, N0)), m.drum(x, 6, 2, h - 14, h, (G4, G3, G1), INK), m.drum(x, 6, 4.4, h - 18, h - 16, (F1, F0, B0)), m.smoke.append((x, 6, h))
    out[3].append(m)
    return out


def zones():
    out = []
    for c, d, seed in ((GR3, T1, 1), (SKY, A0, 2), (GOLD, N1, 3)):
        m = Model(1, yard, seed)
        for i in range(16):
            for a, b in ((i, 0), (i, 15), (0, i), (15, i)):
                if i % 4 < 2:
                    m.dot(a, b, 0, c)
        for x, y in ((1, 1), (14, 1), (1, 14), (14, 14)):
            for z in range(1, 4):
                m.dot(x, y, z, WHITE if z < 3 else (c, c, d))
        if seed == 1:                        # what it is for, on the ground: a house, a purse, a cog
            pic = ("...##...", "..####..", ".######.", "########", ".##..##.", ".##..##.")
        elif seed == 2:
            pic = (".######.", "##....##", "########", "########", "########", ".######.")
        else:
            pic = ("#.#..#.#", "########", ".##..##.", ".##..##.", "########", "#.#..#.#")
        for j, row in enumerate(pic):
            for i, ch in enumerate(row):
                if ch == "#":
                    m.dot(4 + i, 5 + j, 0, c)
        out.append(m)
    return out


def civic():
    out = {}
    m = Model(2, paving, 121)                                                  # police
    m.box(3, 3, 1, 28, 20, 16, (A2, A1, A0)), m.shade(3, 3, 1, 28, 20, 16, A0, INK), m.windows(3, 3, 5, 28, 20, 15, dx=3, dz=5, w=2, h=3)
    m.rim(3, 3, 28, 20, 16, (WHITE, WHITE, G4)), m.box(12, 20, 1, 19, 23, 9, (WHITE, G5, G4))
    for z in range(1, 6):
        for x in range(14, 17):
            m.side(x, 22, z, left=A0)
    m.box(14, 8, 16, 18, 12, 19, GREYS), m.ball(16, 10, 21, 2.2, (A0, A1, SKY, WHITE))
    for x, c in ((4, WHITE), (22, WHITE)):
        m.box(x, 25, 1, x + 6, 28, 3, (c, c, G4)), m.box(x + 1, 25, 3, x + 4, 28, 4, (A1, WIN, WIN)), m.dot(x + 2, 26, 4, BEACON)
    out["police"] = m
    m = Model(2, paving, 122)                                                  # fire
    m.box(3, 4, 1, 28, 20, 13, BRICK), m.shade(3, 4, 1, 28, 20, 13, B0, N0), m.windows(3, 4, 8, 28, 20, 12, dx=4, dz=5, w=2, h=3), m.rim(3, 4, 28, 20, 13, (Y2, Y2, TAN))
    for i in range(3):
        for x in range(5 + i * 8, 11 + i * 8):
            for z in range(1, 7):
                m.side(x, 19, z, left=WHITE if z == 6 or x == 5 + i * 8 else B2 if z % 2 else B1)
    m.box(20, 5, 13, 26, 11, 30, BRICK), m.windows(20, 5, 24, 26, 11, 29, dx=2, w=1, h=3), m.gable(20, 5, 26, 11, 30, "x", *SLATE, BRICK)
    m.box(6, 22, 1, 16, 26, 4, (B2, B1, B0)), m.box(13, 22, 4, 16, 26, 5, (WHITE, WIN, WIN)), m.box(6, 23, 4, 13, 25, 5, (G5, G4, G3)), m.dot(14, 24, 5, BEACON)
    out["fire"] = m
    m = Model(2, seed=123)                                                     # school
    m.box(3, 3, 1, 29, 13, 11, CREAM), m.windows(3, 3, 4, 29, 13, 10, dx=4, dz=5, w=3, h=3), m.gable(3, 3, 29, 13, 11, "x", *RED_ROOF, CREAM)
    m.box(13, 9, 1, 19, 16, 17, BRICK), m.gable(13, 9, 19, 16, 17, "y", *SLATE, BRICK)
    for x in range(15, 17):
        for z in range(1, 5):
            m.side(x, 15, z, left=N0)
        m.side(x, 15, 13, left=WHITE), m.side(x, 15, 14, left=WHITE)
    for x in range(4, 29):
        for y in range(18, 30):
            m.dot(x, y, 0, R1 if x not in (4, 28) and y not in (18, 29) else WHITE)
    for x in range(8, 14):
        m.dot(x, 24, 0, Y1), m.dot(x, 21, 0, Y1)
    for i, (x, y) in enumerate(((19, 22), (21, 25), (25, 21), (24, 26), (10, 26))):
        m.dot(x, y, 1, (B2, A1, Y1, C1, P1)[i]), m.dot(x, y, 2, TAN)
    m.tree(1, 16, 1), m.tree(30, 14, 1)
    out["school"] = m
    m = Model(1, seed=131)                                                     # parks
    for i in range(16):
        m.dot(i, 8, 0, SAND), m.dot(8, i, 0, SAND)
    m.tree(3, 3, 1), m.tree(12, 4), m.tree(3, 12), m.box(11, 11, 1, 14, 12, 2, (N2, N1, N0)), flowers(m, (6, 6), (10, 6), (6, 10), (5, 6), (6, 5), (11, 6))
    out["park"] = m
    m = Model(1, seed=132)
    m.drum(8, 8, 5.4, 0, 2, (G5, G4, G3)), m.drum(8, 8, 4.3, 1, 2, (W3, W2, W2)), m.drum(8, 8, 1, 2, 6, (G5, G4, G3))
    for x, y, z in ((8, 7, 7), (7, 7, 8), (9, 8, 6), (6, 7, 6), (7, 9, 5), (10, 8, 4), (5, 7, 4), (8, 10, 3)):
        m.dot(x, y, z, W3)
    m.tree(1, 1), m.tree(14, 14), flowers(m, (14, 2), (13, 2), (2, 14), (2, 13))
    out["fountain"] = m
    m = Model(3, yard, 141)                                                    # coal
    m.box(3, 3, 1, 40, 20, 26, GREYS), m.shade(3, 3, 1, 40, 20, 26, G3, G1), m.windows(3, 3, 6, 40, 20, 24, dx=4, dz=7, w=2, h=4), m.rim(3, 3, 40, 20, 26, (Y1, Y1, Y0))
    for x in (9, 20, 31):
        chimney(m, x, 10, 26, 72, 2.9)
    for cx, cy in ((11, 34), (27, 34)):                                        # cooling towers
        for z in range(1, 38):
            r = 6.6 - 2.4 * math.sin(min(z / 30, 1.15) * 1.55) + max(0, z - 30) * .08
            m.drum(cx, cy, r, z, z + 1, (WHITE, G5, G3), G2 if z == 37 else None)
    for x in range(36, 46):
        for y in range(24, 45):
            h = max(0, 7 - abs(x - 41) - abs((y - 24) % 11 - 5) // 2)
            for z in range(1, h + 1):
                m.dot(x, y, z, INK if m.r.random() < .7 else G1)
    m.box(40, 8, 1, 45, 14, 8, BRICK), m.windows(40, 8, 3, 45, 14, 7, dx=2)
    out["coal"] = m
    for f in range(3):                                                         # a wind turbine
        m = Model(1, seed=151)
        m.drum(8, 8, 1, 1, 34, (WHITE, G5, G4)), m.box(7, 7, 34, 9, 11, 36, (WHITE, G5, G4)), flowers(m, (3, 4), (12, 11), (5, 13)), m.tree(13, 3)
        for b in range(3):
            a = math.radians(b * 120 + f * 40 + 90)
            for r in range(1, 15):
                x, z = 7.5 + math.cos(a) * r, 35 + math.sin(a) * r
                m.dot(round(x), 11, round(z), G5 if r < 11 else WHITE)
        out["wind%d" % f] = m
    m = Model(3, paving, 161)                                                  # a football ground
    for x in range(48):
        for y in range(48):
            dx, dy = (x - 23.5) / 22, (y - 23.5) / 22
            d = max(abs(dx), abs(dy)) * .6 + math.hypot(dx, dy) * .5
            if 11 <= x < 37 and 13 <= y < 35:
                line = x in (11, 36, 24) or y in (13, 34) or abs(math.hypot(x - 24, y - 24) - 5) < .6
                m.dot(x, y, 0, WHITE if line else GR2 if x // 4 % 2 else GR3)
            elif d < 1.02:
                h = int(3 + (max(abs(dx) * 22 - 13, abs(dy) * 22 - 11, 0)) * 1.3)
                for z in range(1, h + 1):
                    edge = d > .95
                    m.dot(x, y, z, (m.r.choice((B2, WHITE, B1, Y1, B2)) if not edge else G5, G4 if z % 5 else WIN2, G3 if z % 5 else WIN))
    for x, y in ((4, 4), (43, 4), (4, 43), (43, 43)):
        for z in range(1, 30):
            m.dot(x, y, z, G2)
        m.box(x - 1, y - 1, 30, x + 2, y + 1, 33, (WHITE, WIN2, WIN2))
    out["stadium"] = m
    m = Model(2, paving, 171)                                                  # the town hall
    m.box(3, 4, 1, 29, 20, 14, (WHITE, Y2, TAN)), m.shade(3, 4, 1, 29, 20, 14, TAN, N2), m.windows(3, 4, 4, 29, 20, 13, dx=3, dz=5, w=1, h=3), m.rim(3, 4, 29, 20, 14, (WHITE, WHITE, G5))
    m.box(10, 20, 1, 22, 25, 2, CONC), m.box(10, 19, 12, 22, 25, 14, (WHITE, WHITE, G5))
    for x in range(10, 22, 3):
        for z in range(2, 12):
            m.dot(x, 24, z, (WHITE, WHITE, G4)), m.dot(x + 1, 24, z, (G5, G5, G4))
    m.gable(10, 19, 22, 24, 14, "y", *SLATE, (WHITE, WHITE, G5))
    m.box(12, 8, 14, 20, 16, 28, (WHITE, Y2, TAN)), m.windows(12, 8, 16, 20, 16, 21, dx=3, w=1, h=3)
    for u, z in ((15, 24), (16, 24), (15, 25), (16, 25), (14, 24), (14, 25), (17, 24), (17, 25), (15, 23), (16, 23), (15, 26), (16, 26)):
        m.side(u, 15, z, left=WHITE if (u, z) not in ((15, 24), (15, 25), (16, 24)) else INK), m.side(19, u - 4, z, right=WHITE if (u, z) not in ((15, 24), (15, 25)) else INK)
    m.ball(16, 12, 29, 4.4, (DEEP, C0, C1, C1), 1.1)
    for z in range(33, 42):
        m.dot(16, 12, z, G3)
    for i in range(4):
        m.dot(17 + i, 12, 40, B1), m.dot(17 + i, 12, 41, WHITE if i % 2 else B1), m.dot(17 + i, 12, 39, B1)
    for x, y in ((3, 28), (28, 28), (28, 23)):
        m.tree(x, y)
    out["hall"] = m
    m = Model(1, paving, 181)                                                  # the cat, in bronze
    m.box(4, 4, 1, 12, 12, 7, (G5, G4, G3)), m.box(3, 3, 1, 13, 13, 2, (G5, G5, G4))
    for x in range(6, 10):
        m.side(x, 11, 4, left=Y1)
    cat = (Y0, N2, N1, N0)
    m.ball(8, 8, 10, 2.9, cat[::-1], 1.25), m.ball(8.4, 9.4, 15, 2.2, cat[::-1])
    for x in (7, 9):
        m.dot(x, 9, 18, N2), m.dot(x, 9, 17, N2), m.dot(x, 10, 15, Y2)
    for i, z in enumerate((8, 8, 9, 11, 13)):
        m.dot(11 + (i > 1), 7, z, N1)
    for x, y in ((1, 1), (14, 1), (1, 14), (14, 14)):
        m.dot(x, y, 1, T1), m.ball(x + .5, y + .5, 2.5, 1.6, (T0, T1, T2, T3))
    out["statue"] = m
    return out


# ---- the land ----
def water(m, x, y, shore=0):            # shore: a bit for each side with land; -y, +x, +y, -x as the roads
    d = min([99] + ([y] if shore & 1 else []) + ([15 - x] if shore & 2 else []) + ([15 - y] if shore & 4 else []) + ([x] if shore & 8 else []))
    d += ((x * 7 + y * 5) % 5 == 0) - ((x * 3 + y * 11) % 7 == 0)
    if d < 1:
        return SAND2
    if d < 2:
        return SAND
    if d < 3:
        return W3
    if d < 5:
        return dith(W2, W1, 8, x, y)
    k = (x * 5 + y * 3 + (x * y) // 7) % 23
    return W3 if k == 0 and (x + y) % 3 == 0 else W2 if k < 3 else W1 if (x + y * 2) % 9 else W0


def road(m, x, y, mask):
    on = lambda bit: mask >> bit & 1
    mid = 3 <= x < 13 and 3 <= y < 13
    tar = mid or on(0) and y < 3 and 3 <= x < 13 or on(1) and x >= 13 and 3 <= y < 13 or on(2) and y >= 13 and 3 <= x < 13 or on(3) and x < 3 and 3 <= y < 13
    if not tar:
        return paving(m, x, y) if 2 <= x < 14 and 2 <= y < 14 or tar else G4 if (on(0) and y < 3 or on(2) and y > 12) and x in (2, 13) or (on(1) and x > 12 or on(3) and x < 3) and y in (2, 13) else grass(m, x, y)
    ew, ns = on(1) or on(3), on(0) or on(2)
    if ew and not ns and y in (7,) and x % 8 in (2, 3, 4, 5) or ns and not ew and x in (7,) and y % 8 in (2, 3, 4, 5):
        return LINE
    if bin(mask).count("1") >= 3 and ((on(0) and y == 2 or on(2) and y == 13) and x % 2 or (on(1) and x == 13 or on(3) and x == 2) and y % 2):
        return WHITE
    return tarmac(m, x, y)


def bridge(way):                         # over the water, on legs; way 0: along x
    m = Model(1, water, 5)
    for a in range(16):
        for b in range(2, 14):
            x, y = (a, b) if way == 0 else (b, a)
            c = G5 if b in (2, 13) else LINE if b == 7 and a % 8 in (2, 3, 4, 5) else R0
            m.dot(x, y, 4, (c, G4, G3)), m.dot(x, y, 3, (G3, G3, G2))
            if b in (2, 13) and a % 4 == 0:
                m.dot(x, y, 5, B1), m.dot(x, y, 6, B1)
            elif b in (2, 13):
                m.dot(x, y, 6, B2)
    for a in (3, 12):
        for b in (3, 12):
            for z in range(1, 3):
                x, y = (a, b) if way == 0 else (b, a)
                m.dot(x, y, z, (G3, G3, G2))
    return m


def bare(m, x, y):
    return 0


def pylon(mask, over):                   # over: of a road; drawn after what is there
    m = Model(1, bare, 1)
    m.v = {}
    if not over:
        for z in range(1, 15):
            for x, y in ((7, 7), (8, 8)):
                if z < 12 or x == 7:
                    m.dot(x, y, z, (N2, N1, N0))
    arms = ((mask & 10) and not (mask & 5))
    for i in range(-3, 4):
        m.dot(*((7, 7 + i) if arms else (7 + i, 7)), 13, (N2, N1, N0))
    for off in (-3, 3):
        for bit, (dx, dy) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
            if mask >> bit & 1:
                for k in range(0, 9):
                    x, y = 7 + dx * k, 7 + dy * k
                    if dx:
                        y += off if arms or mask & 10 == mask else off
                    else:
                        x += off
                    sag = 14 - (k * 3) // 8
                    m.dot(min(x, 15), min(y, 15), sag, INK)
    return m


def car(way, c):
    m = Model(1, bare, 1)
    m.v = {}
    t, l, r = c
    if way == 0:
        m.box(5, 7, 1, 10, 9, 2, c), m.box(6, 7, 2, 9, 9, 3, (t, WIN2, WIN2))
    else:
        m.box(7, 5, 1, 9, 10, 2, c), m.box(7, 6, 2, 9, 9, 3, (t, WIN2, WIN2))
    return m


def flames(f):
    m = Model(1, lambda m, x, y: INK if m.r.random() < .6 else N0, 200 + f)
    r = random.Random(f)
    for i in range(9):
        x, y, h = r.randrange(2, 14), r.randrange(2, 14), r.randrange(6, 17)
        for z in range(1, h):
            w = 1.7 * (1 - z / h) + .3
            for a in range(-2, 3):
                for b in range(-2, 3):
                    if a * a + b * b <= w * w:
                        m.dot(x + a, y + b, z, F2 if z < h * .35 else F1 if z < h * .7 else F0)
    return m


def rubble(seed):
    m = Model(1, yard, seed)
    for _ in range(26):
        x, y = m.r.randrange(1, 14), m.r.randrange(1, 14)
        m.box(x, y, 1, x + m.r.randrange(1, 3), y + m.r.randrange(1, 3), 1 + m.r.randrange(1, 4), m.r.choice((GREYS, BRICK, (N1, N1, N0), DARK)))
    return m


def loose(rows, cols):                   # a picture as letters
    w = max(map(len, rows))
    return w, len(rows), 0, [[cols.get(c, 0) for c in row.ljust(w, ".")] for row in rows]


def puffs():
    out = []
    for r, c in ((2, (G2, G3)), (3, (G3, G4)), (4, (G3, G4)), (5, (G4, G5))):
        px = [[0] * (2 * r + 2) for _ in range(2 * r + 1)]
        for y in range(2 * r + 1):
            for x in range(2 * r + 2):
                d = math.hypot(x - r - .5, y - r) / (r + .3)
                if d < 1 and not (r > 3 and (x + y) % 2 and d > .55):
                    px[y][x] = c[1] if x + y * 1.4 < 2 * r else c[0]
        out.append((2 * r + 2, 2 * r + 1, 0, px))
    return out


def twister(f):
    w, h = 46, 74
    px = [[0] * w for _ in range(h)]
    r = random.Random(f)
    for y in range(h):
        half = 3 + (h - y) * .26 + math.sin(y * .35 + f * 2.1) * 1.6
        mid = w / 2 + math.sin(y * .11 + f * 1.3) * 4
        for x in range(w):
            d = (x - mid) / half
            if abs(d) < 1:
                band = math.sin(y * .9 + d * 2.4 + f * 2.1)
                c = G1 if d > .5 else G2 if band > .2 else G3 if d > -.4 else G4
                if abs(d) < .72 or (x + y + f) % 2:
                    px[y][x] = c
    for _ in range(26):                  # what it has picked up
        y = r.randrange(20, h)
        x = int(w / 2 + r.uniform(-1, 1) * (8 + (h - y) * .3))
        if 0 < x < w - 1:
            px[y][x] = px[y][x - 1] = r.choice((N1, B1, T1, G1))
    return w, h, 0, px


CAT = """
......oo..........oo..........
.....okko........okko.........
.....okpko......okpko.........
....okkppkoooooookppkko.......
....okkkkkkkkkkkkkkkkko.......
...okkkkkkkkkkkkkkkkkkko......
...okkkKkkkkkkkkkkKkkkko......
...okkGYYGkkkkkkGYYGkkko......
...okkYYoYkkkkkkYoYYkkko......
...okkYYoYkkkkkkYoYYkkko......
..wwokGYYGkkppkkGYYGkoww......
...okkkkkkkkppkkkkkkkkko......
..wwokkkkkkkookkkkkkkoww......
....okkkkkoowwookkkkko........
.....okkkkkkkkkkkkkko.........
......ookkkkkkkkkkoo..........
.......okkkkwwkkkko...........
......okkkkwwwwkkkko..........
.....okkkkkwwwwkkkkko.........
....okkkkkkkwwkkkkkkko........
...okkKkkkkkkkkkkkkKkko.......
...okkKkkkkkkkkkkkkKkkko......
..okkKkkkkkkkkkkkkkkKkko...oo.
..okkKkkkkkkkkkkkkkkKkkko.okko
..okkKkkkkkkkkkkkkkkKkkko.okko
.okkkKkkkkkkkkkkkkkkKkkkkookko
.okkkkkkkkkkkkkkkkkkkkkkkkkkko
.okkkkkkkokkkkkkokkkkkkkkkkko.
.okkkkkkkokkkkkkokkkkkkkkkoo..
..owwkwkoowkwwkwookwkwwooo....
...oooooo.oooooo..ooooo.......
""".strip("\n").split("\n")
CAT_PAW = """
......oo..........oo..........
.....okko........okko.....ooo.
.....okpko......okpko...oowwwo
....okkppkoooooookppkko.okwwwo
....okkkkkkkkkkkkkkkkko.okkkwo
...okkkkkkkkkkkkkkkkkkkookkkko
...okkkKkkkkkkkkkkKkkkkookkko.
...okkGYYGkkkkkkGYYGkkkookkko.
...okkYoYYkkkkkkYYoYkkkokkkko.
...okkYoYYkkkkkkYYoYkkkokkko..
..wwokGYYGkkppkkGYYGkowwkkko..
...okkkkkkkkppkkkkkkkkokkkko..
..wwokkkkkkkookkkkkkkowwkko...
....okkkkkooPPookkkkkokkkko...
.....okkkkkoPPokkkkkkkkkko....
......ookkkkookkkkkkkkkkko....
.......okkkkwwkkkkkkkkkko.....
......okkkkwwwwkkkkkkkko......
.....okkkkkwwwwkkkkkkko.......
....okkkkkkkwwkkkkkkko........
...okkKkkkkkkkkkkkkkko........
...okkKkkkkkkkkkkkkkkko.......
..okkKkkkkkkkkkkkkkkKkko...oo.
..okkKkkkkkkkkkkkkkkKkkko.okko
..okkKkkkkkkkkkkkkkkKkkko.okko
.okkkKkkkkkkkkkkkkkkKkkkkookko
.okkkkkkkkkkkkkkkkkkkkkkkkkkko
.okkkkkkkokkkkkkkkkkkkkkkkkko.
.okkkkkkkokkkkkkkkkkkkkkkkoo..
..owwkwkookkkkkkkkkkkkkooo....
...oooooo.ooooooooooooo.......
""".strip("\n").split("\n")


def big_cat(rows):
    w, h, _, px = loose(rows, {"o": INK, "k": SL0, "K": G1, "w": WHITE, "p": PINK, "P": PINK, "Y": LIME, "G": MOSS})
    return w * 2, h * 2, 0, [[px[y // 2][x // 2] for x in range(w * 2)] for y in range(h * 2)]


def boat(way):
    m = Model(1, bare, 1)
    m.v = {}
    f = (lambda a, b, z, c: m.dot(a, b, z, c)) if way == 0 else (lambda a, b, z, c: m.dot(b, a, z, c))
    for a in range(2, 14):
        for b in range(6, 10):
            if a > 11 and b in (6, 9):
                continue
            f(a, b, 1, (N2, B1, B0)), f(a, b, 2, (N2, WHITE, G4))
    for a in range(4, 8):
        for b in range(6, 10):
            for z in range(3, 6):
                f(a, b, z, (B2, WHITE if z != 4 else WIN, G4 if z != 4 else WIN))
    f(9, 8, 3, G2), f(9, 8, 4, G2), f(9, 8, 5, G2)
    return m


def sprites():
    """name: picture, in order"""
    out = {}
    for name, sets in (("home", homes()), ("shop", shops()), ("work", works())):
        for lvl, ms in enumerate(sets):
            for i, m in enumerate(ms):
                out["%s%d%c" % (name, lvl + 1, 97 + i)] = m.picture()
    for name, m in zip(("zhome", "zshop", "zwork"), zones()):
        out[name] = m.picture()
    for name, m in civic().items():
        out[name] = m.picture()
    for i in range(4):
        out["grass%d" % i] = Model(1, seed=300 + i).picture()
    for i in range(4):
        m = Model(1, seed=310 + i)
        for _ in range(3 + i):
            x, y = m.r.randrange(2, 14), m.r.randrange(2, 14)
            m.pine(x, y, m.r.randrange(9, 15)) if m.r.random() < .4 else m.tree(x, y, m.r.randrange(2))
        out["trees%d" % i] = m.picture()
    for i in range(16):
        out["water%d" % i] = Model(1, lambda m, x, y, i=i: water(m, x, y, i), 1).picture()
    for i in range(16):
        out["road%d" % i] = Model(1, lambda m, x, y, i=i: road(m, x, y, i), 400).picture()
    out["bridge0"], out["bridge1"] = bridge(0).picture(), bridge(1).picture()
    for i in range(16):
        out["wire%d" % i] = pylon(i, False).picture()
    out["over0"], out["over1"] = pylon(10, True).picture(), pylon(5, True).picture()
    for i, c in enumerate(((B2, B1, B0), (Y1, Y1, Y0), (WHITE, G5, G3), (SKY, A1, A0))):
        for w in range(2):
            out["car%d" % (i * 2 + w)] = car(w, c).picture()
    for i in range(3):
        out["flame%d" % i] = flames(i).picture()
    out["rubble0"], out["rubble1"] = rubble(1).picture(), rubble(2).picture()
    for i, p in enumerate(puffs()):
        out["puff%d" % i] = p
    for i in range(3):
        out["twist%d" % i] = twister(i)
    out["cat0"], out["cat1"] = big_cat(CAT), big_cat(CAT_PAW)
    out["boat0"], out["boat1"] = boat(0).picture(), boat(1).picture()
    return out


def trimmed(p):
    """(width, height, x of the ground's top corner from the left, its y, dots) with nothing round it"""
    w, h, top, px = p
    ox = w // 2
    rows = [y for y in range(h) if any(px[y])]
    if not rows:
        return 1, 1, 0, 0, [[0]]
    cols = [x for x in range(w) if any(px[y][x] for y in rows)]
    y0, y1, x0, x1 = rows[0], rows[-1] + 1, cols[0], cols[-1] + 1
    return x1 - x0, y1 - y0, ox - x0, top - y0, [px[y][x0:x1] for y in range(y0, y1)]


# ---- the tools' pictures, 22 by 16 ----
LETTERS = {"o": INK, "w": WHITE, "g": GR2, "G": GR0, "t": T1, "T": T2, "r": B2, "R": B1, "y": Y1, "Y": Y0, "e": Y2, "b": A1, "B": A0, "c": SKY, "k": G1, "K": G3, "l": G5,
           "L": G4, "n": N1, "N": N2, "f": F1, "F": F2, "p": PINK, "s": SAND2, "d": C0, "D": C1, "x": R0, "X": R1, "z": SL0, "v": P1, "i": LIME}
ICONS = dict(
    look="""
.....ooooo............
...oocccccoo..........
..occwwccccco.........
..ocwwcccccco.........
.ocwwcccccccco........
.ocwccccccccco........
.occccccccccco........
.occccccccccco........
..occccccccco.........
..occccccccco.........
...oocccccoooo........
.....oooooonNno.......
...........onNno......
............onNno.....
.............onno.....
..............oo......
""",
    clear="""
.......ooooooo........
.......occcoeo........
.......occcoeo........
...oo..occcoeo....oo..
...oko.ooooooooo.oYo..
...oko.oyyyyyyyyooYo..
..ooooooyyyyyyyyyoYo..
..oyyyyyyyyYYYYYyoYYo.
..oyYYYYYyyyyyyyyoYYo.
..ooooooooooooooooYYo.
.okKkKkKkKkKkKkKkoYYo.
.oKoooKoooKoooKoKoYYYo
.okolokolokolokokooYYo
.oKoooKoooKoooKoKo.ooo
..okKkKkKkKkKkKko.....
...ooooooooooooo......
""",
    road="""
.........oooo.........
.......ooxxxxoo.......
.....oolxxxxxxloo.....
....olxxxxwwxxxxlo....
....olxxxxwwxxxxlo....
....olxxxxxxxxxxlo....
...olxxxxxwwxxxxxlo...
...olxxxxxwwxxxxxlo...
...olxxxxxwwxxxxxlo...
..olxxxxxxxxxxxxxxlo..
..olxxxxxxwwxxxxxxlo..
..olxxxxxxwwxxxxxxlo..
.olxxxxxxxwwxxxxxxxlo.
.olxxxxxxxwwxxxxxxxlo.
.olxxxxxxxxxxxxxxxxlo.
..oooooooooooooooooo..
""",
    wire="""
..........oo....oooo..
.........onNo...oyo...
...ooooooonNoooooyo...
..oNNNNNNNNNNNNoyyoo..
...olooooonNooloyyyyo.
o..olo...onNo.oooyyo..
.oo.o....onNo..ooyo...
...ooo...onNo...oyo..o
......ooooNNooo.oo.oo.
.........onNo..ooooo..
.........onNo.........
.........onNo.........
.........onNo.........
.........onNo.........
.....ggggonNogggg.....
...ggGgggGooggggGggg..
""",
    home="""
..........oo...ooo....
.........orro..oRo....
........orrrro.oRo....
.......orrrrrrooRo....
......orrRrrRrroRo....
.....orrrrrrrrrrro....
....orrRrrRrrRrrrro...
...orrrrrrrrrrrrrrro..
..oooooooooooooooooo..
....oeeeeeeeeeeeeo....
....oebboeooooeobbo...
....oebbeeonnoeebbo...
....oeeeeeonnoeeeeo...
....oeeeeeonyoeeeeo...
..ggoeeeeeonnoeeeeogg.
..gggooooooooooooogGg.
""",
    shop="""
...oooooooooooooooo...
...obbbwbbwbwbbwbbo...
...obbbbbbbbbbbbbbo...
..oooooooooooooooooo..
..orrwwrrwwrrwwrrwwo..
..orrwwrrwwrrwwrrwwo..
..orrwwrrwwrrwwrrwwo..
...oo.oo.oo.oo.oo.o...
...oeeeeeeeeeeeeeeo...
...oeccccceeooooeeo...
...oecwcyceeonnoeeo...
...oewcryceeonnoeeo...
...oecccccceonyoeeo...
...oeeeeeeeeonnoeeo...
...oooooooooooooooo...
..LLLLLLLLLLLLLLLLLL..
""",
    work="""
.............LLL......
..........LLLlLL......
.........LlLL.........
.....ooo..............
.....oro...ooo........
.....owo...oro........
.....oro...oro........
.....oro...oro........
...o.oro.o.oro.o......
..oKooroKoooroKo.oooo.
.oKLoorKLoorroLoooLLo.
oooooooooooooooooooooo
oRRRRRRRRRRRRRRRRRRRRo
oRyyRyyRyyRyyRyyRooRRo
oRyyRyyRyyRyyRyyRooRRo
oooooooooooooooooooooo
""",
    park="""
.......ooooo..........
.....ooTTTTToo........
....oTTiiTTTTTo.......
...oTTiiTTTTTTto......
...oTTTTTTtTTttto.....
...oTtTTTTTTtttto.....
....otttTTttttto......
.....ootttttoo........
.......oonoo..........
.........no...........
........onNo.ooooooo..
........onNo.oNNNNNo..
..ggggggonNogooooooog.
.gggGggooonNoogoggogg.
..ggggggggggggggggGg..
......................
""",
    police="""
..........oo..........
.........oyyo.........
....ooo.oyyyyo.ooo....
....oyyoyyyyyyoyyo....
.....oyyybbbbyyyo.....
.....oyybbwwbbyyo.....
....oyybbbwwbbbyyo....
...oyyybwwwwwwbyyyo...
...oyyybbwwwwbbyyyo...
....oyybbwwwwbbyyo....
.....oyybwbbwbyyo.....
.....oyyybbbbyyyo.....
....oyyoyyyyyyoyyo....
....ooo.oyyyyo.ooo....
.........oyyo.........
..........oo..........
""",
    fire="""
...........o..........
..........ofo.........
.........offo..o......
.........offfoofo.....
......o.offffffffo....
.....ofoofffFfffffo...
.....offfffFFFffffo...
....offffffFFFFfffo...
....offfFffFFFFFfffo..
....offFFFFFwFFFfffo..
....offFFFwwwwFFfffo..
.....offFFwwwwFFffo...
.....offFFwwwwFFfo....
......offFFwwFFfo.....
.......ooffffffo......
.........oooooo.......
""",
    school="""
..........oo..........
.......oozzzzoo.......
....oozzzzzzzzzzoo....
..oozzzzzzzzzzzzzzoo..
.ozzzzzzzzzzzzzzzzzzo.
..oozzzzzzzzzzzzzzyo..
....oozzzzzzzzzzooyo..
.....oozzzzzzzzoo.yo..
.....okzoozzoozko.yo..
.....okzzzoozzzko.yo..
.....okzzzzzzzzkooyyo.
.....okzzzzzzzzkooyyo.
......okzzzzzzko.oyyo.
.......oozzzzoo..oyyo.
.........oooo.....oo..
......................
""",
    coal="""
......LLL.....LLL.....
.....LlL.....LlL......
.....ooo.....ooo......
.....oro..o..oro......
.....owo.ooo.owo......
.....oro.owlooro......
.....oro.owlLoro......
.....orooowlLoro......
.....oro.owlLoro......
...ooorooowlLoroooo...
...oKKKKoollLLoKKKo...
..oooooooolllLooooooo.
..oLLLLLolllLLKoLyLyo.
..oLyLyLolllLLKoLyLyo.
..oLyLyLolllLLKoLLLLo.
..ooooooooooooooooooo.
""",
    wind="""
..........oo..........
..........owo.........
..........owo.........
...........owo........
...........owo........
....ooooo..owo........
...owwwwwwooloo.......
....oooowwollowo......
........oooooowwo.....
..........olo.owwo....
..........olo..owwo...
..........olo...owo...
..........olo....oo...
.........ollLo........
..ggggGggollLogggGgg..
.gGggggggooooogggggGg.
""",
    stadium="""
..oo..............oo..
.owwo............owwo.
..oo....oooooo....oo..
..Ko..oorwbyrwoo..oK..
..Kooorwbyrwbyrwoo.K..
..oorwyoooooooobywoo..
.orwyoogGgGgGgGooyro..
.owboogGgGwwgGgGoobwo.
.obyogGgGwgGwgGgGoybo.
.olLoogGgGwwgGgGooLlo.
.olLLoogGgGgGgGooLLlo.
.olkLLLooooooooLLLklo.
..oolkLLkLLkLLkLLkoo..
....oolLkLLkLLkLoo....
......oooooooooo......
......................
""",
    hall="""
...........orr........
...........orrr.......
...........orr........
..........oDo.........
.........oDDdo........
........oDDDddo.......
........oooooo........
........oeewso........
..o.....oeowoo....o...
.ooooooooooooooooooo..
.owwwwooowwwwooowwwo..
.oeeooowwwwwwwwoooeo..
.oeoeoooooooooooeoso..
.oeoeowowowwowowoeoo..
.oeeeowowowwowowoeso..
.oooooooooooooooooooo.
""",
    statue="""
.......oo...oo........
.......oYo.oYo........
.......oNYoNYo........
.......oNNNNNo........
.......oeNNeNo........
.......oNNNNNo..oo....
........oNNno...oNo...
.......oNNNnno..oNo...
......oNNNNnnno.oNo...
......oNNNNnnnooNo....
......oNoNnonnoo......
.....oooooooooooo.....
.....olllllllLLLo.....
......olyyyyLLLo......
.....ollllllLLLLo.....
....oooooooooooooo....
""",
    bolt="""
....oooo
...oyyo.
..oyyo..
.oyyooo.
oyyyyyo.
oooyyo..
..oyo...
.oyo....
.oo.....
""",
    pause="""
oo.oo
oo.oo
oo.oo
oo.oo
oo.oo
oo.oo
oo.oo
""",
    play="""
oo...
oooo.
ooooo
oooo.
oo...
""",
    fast="""
oo...oo...
oooo.oooo.
oooooooooo
oooo.oooo.
oo...oo...
""",
    faster="""
oo...oo...oo...
oooo.oooo.oooo.
ooooooooooooooo
oooo.oooo.oooo.
oo...oo...oo...
""")

# ---- letters, 7 dots high and two below the line ----
FONT = """
A .###. #...# #...# ##### #...# #...# #...#
B ####. #...# #...# ####. #...# #...# ####.
C .###. #...# #.... #.... #.... #...# .###.
D ####. #...# #...# #...# #...# #...# ####.
E ##### #.... #.... ####. #.... #.... #####
F ##### #.... #.... ####. #.... #.... #....
G .###. #...# #.... #.### #...# #...# .###.
H #...# #...# #...# ##### #...# #...# #...#
I ### .#. .#. .#. .#. .#. ###
J ...## ....# ....# ....# #...# #...# .###.
K #...# #..#. #.#.. ##... #.#.. #..#. #...#
L #.... #.... #.... #.... #.... #.... #####
M #...# ##.## #.#.# #.#.# #...# #...# #...#
N #...# ##..# ##..# #.#.# #..## #..## #...#
O .###. #...# #...# #...# #...# #...# .###.
P ####. #...# #...# ####. #.... #.... #....
Q .###. #...# #...# #...# #.#.# #..#. .##.#
R ####. #...# #...# ####. #.#.. #..#. #...#
S .#### #.... #.... .###. ....# ....# ####.
T ##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..
U #...# #...# #...# #...# #...# #...# .###.
V #...# #...# #...# #...# .#.#. .#.#. ..#..
W #...# #...# #...# #.#.# #.#.# ##.## #...#
X #...# #...# .#.#. ..#.. .#.#. #...# #...#
Y #...# #...# .#.#. ..#.. ..#.. ..#.. ..#..
Z ##### ....# ...#. ..#.. .#... #.... #####
a .... .... .##. ...# .### #..# .###
b #... #... ###. #..# #..# #..# ###.
c ... ... .## #.. #.. #.. .##
d ...# ...# .### #..# #..# #..# .###
e .... .... .##. #..# #### #... .###
f .## #.. ### #.. #.. #.. #..
g .... .... .### #..# #..# #..# .### ...# .##.
h #... #... ###. #..# #..# #..# #..#
i # . # # # # #
j .# .. .# .# .# .# .# .# #.
k #... #... #..# #.#. ##.. #.#. #..#
l # # # # # # #
m ..... ..... ####. #.#.# #.#.# #.#.# #.#.#
n .... .... ###. #..# #..# #..# #..#
o .... .... .##. #..# #..# #..# .##.
p .... .... ###. #..# #..# #..# ###. #... #...
q .... .... .### #..# #..# #..# .### ...# ...#
r ... ... #.# ##. #.. #.. #..
s .... .... .### #... .##. ...# ###.
t #.. #.. ### #.. #.. #.. .##
u .... .... #..# #..# #..# #..# .###
v ..... ..... #...# #...# .#.#. .#.#. ..#..
w ..... ..... #.#.# #.#.# #.#.# #.#.# .#.#.
x ... ... #.# #.# .#. #.# #.#
y .... .... #..# #..# #..# #..# .### ...# .##.
z .... .... #### ..#. .#.. #... ####
0 .###. #...# #..## #.#.# ##..# #...# .###.
1 .#. ##. .#. .#. .#. .#. ###
2 .###. #...# ....# ..##. .#... #.... #####
3 .###. #...# ....# ..##. ....# #...# .###.
4 ...#. ..##. .#.#. #..#. ##### ...#. ...#.
5 ##### #.... ####. ....# ....# #...# .###.
6 .###. #.... #.... ####. #...# #...# .###.
7 ##### ....# ...#. ..#.. ..#.. ..#.. ..#..
8 .###. #...# #...# .###. #...# #...# .###.
9 .###. #...# #...# .#### ....# ....# .###.
. . . . . . . #
, .. .. .. .. .. .. .# #.
: . . # . . . #
; .. .. .# .. .. .. .# #.
! # # # # # . #
? .###. #...# ....# ..##. ..#.. ..... ..#..
' # # . . . . .
" #.# #.# ... ... ... ... ...
- ... ... ... ### ... ... ...
+ ..... ..#.. ..#.. ##### ..#.. ..#.. .....
= .... .... #### .... #### .... ....
/ ....# ....# ...#. ..#.. .#... #.... #....
( .# #. #. #. #. #. .#
) #. .# .# .# .# .# #.
% ##..# ##..# ...#. ..#.. .#... #..## #..##
& .##.. #..#. #..#. .##.. #.#.# #..#. .##.#
* ..... #.#.# .###. ##### .###. #.#.# .....
~ ..##. .#..# .#... ###.. .#... .#... #####
""".strip().split("\n")                 # ~ is a pound

LOGO = """
##...##.####.##...##.#####..##...##
##...##.####.###.###.######.##...##
###..##..##..#######.##..##.##...##
####.##..##..##.#.##.##..##.##...##
##.####..##..##...##.#####...#####.
##..###..##..##...##.#####....###..
##...##..##..##...##.##..##...###..
##...##..##..##...##.##..##...###..
##...##.####.##...##.######...###..
##...##.####.##...##.#####....###..
"""


def logo():
    """Its name in blocks of brick, three dots to a block, with depth."""
    rows = LOGO.strip().split("\n")
    w, h, s = len(rows[0]) * 5 + 8, len(rows) * 5 + 8, 5
    px = [[0] * w for _ in range(h)]
    solid = lambda x, y: 0 <= y // s < len(rows) and 0 <= x // s < len(rows[0]) and y >= 0 and x >= 0 and rows[y // s][x // s] == "#"
    for y in range(h):
        for x in range(w):
            a, b = x - 2, y - 2
            if solid(a, b):
                edge = not solid(a, b - 1) or not solid(a - 1, b)
                low = not solid(a, b + 1) or not solid(a + 1, b)
                t = b * 16 // (len(rows) * s)
                px[y][x] = F2 if edge else F0 if low else dith(Y1, F1, t, a, b)
            elif any(solid(a - k, b - k) for k in range(1, 5)):
                px[y][x] = B0
            elif any(solid(a - k + i, b - k + j) for k in range(0, 5) for i in (-1, 0, 1) for j in (-1, 0, 1)):
                px[y][x] = INK
    return w, h, 0, px


def extras():
    out = {"i" + k: loose(v.strip("\n").split("\n"), LETTERS) for k, v in ICONS.items()}
    out["logo"] = logo()
    return out


def blob():
    """For the program; all numbers low byte first. A count; for each picture
    its name (8), width, height, where the ground's top corner is, three places
    for smoke (999: none), and where its dots start; 96 letters from the space
    on, each a width and nine rows of bits; 64 colours; the dots."""
    pics = {**sprites(), **extras()}
    head, dots = b"", b""
    for name, p in pics.items():
        w, h, ox, oy, px = trimmed(p)
        smoke = (SMOKE.get(id(p[3]), []) + [(999, 999)] * 3)[:3]
        head += struct.pack("<8s4h6hI", name.encode(), w, h, ox, oy, *[v for xy in smoke for v in xy], len(dots))
        dots += bytes(c for row in px for c in row)
    font = {" ": (2, [0] * 9)}
    for line in FONT:
        rows = line[2:].split(" ")
        font[line[0]] = (len(rows[0]), [sum(1 << i for i, c in enumerate(row) if c == "#") for row in rows + ["."] * (9 - len(rows))])
    letters = b"".join(bytes([font.get(chr(32 + i), font["?"])[0]] + font.get(chr(32 + i), font["?"])[1]) for i in range(96))
    return struct.pack("<H", len(pics)) + head + letters + bytes.fromhex("".join(PAL)) + dots


def show(path, scale=2):
    from PIL import Image
    pal = [tuple(int(c[i:i + 2], 16) for i in (0, 2, 4)) for c in PAL]
    s = {**sprites(), **extras()}
    im = Image.new("RGB", (760, 1500), (70, 90, 110))
    x = y = rowh = 0
    for name, (w, h, top, px) in s.items():
        if x + w > 760:
            x, y, rowh = 0, y + rowh + 2, 0
        for j in range(h):
            for i in range(w):
                if px[j][i]:
                    im.putpixel((x + i, y + j), pal[px[j][i]])
        x, rowh = x + w + 2, max(rowh, h)
    im = im.crop((0, 0, 760, y + rowh + 2))
    im.resize((im.width * scale, im.height * scale), 0).save(path)
    print(len(s), "pictures", sum(p[0] * p[1] for p in s.values()), "dots", im.size)


if __name__ == "__main__":
    if sys.argv[1].endswith(".png"):
        show(sys.argv[1])
    else:
        open(sys.argv[1], "wb").write(blob())
