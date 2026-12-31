"""The eight of Square Go (original): puppets of bones, posed by where
their hands and feet go, and painted into pixels with their coats on. Every
one of them has every pose; what is in the hand differs."""
import math

import numpy as np
from PIL import Image, ImageDraw

from pen import Pen, cv, rgb

INK = 0x1c1428
Z = 6


class Fast(Pen):
    """the same pen, but it only looks where it paints"""

    def shape_in(self, col, x0, y0, x1, y1, draw, over=None):
        x0, y0, x1, y1 = max(int(x0) - 1, 0), max(int(y0) - 1, 0), min(int(x1) + 2, self.w), min(int(y1) + 2, self.h)
        if x0 >= x1 or y0 >= y1:
            return
        im = Image.new("L", ((x1 - x0) * Z, (y1 - y0) * Z), 0)
        draw(ImageDraw.Draw(im), x0, y0)
        m = np.asarray(im.resize((x1 - x0, y1 - y0), Image.BOX)) >= 128
        a = self.a[y0:y1, x0:x1]
        if over is True:
            m = m & (a[:, :, 3] > 0)
        elif over is not None:
            m = m & np.any([np.all(a[:, :, :3] == rgb(c), 2) & (a[:, :, 3] > 0) for c in over], 0)
        a[m] = rgb(col) + (255,)

    def poly(self, c, pts, over=None):
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        self.shape_in(c, min(xs), min(ys), max(xs), max(ys), lambda d, x, y: d.polygon([((a - x) * Z, (b - y) * Z) for a, b in pts], fill=255), over)

    def ball(self, c, x, y, rx, ry=None, turn=0, over=None):
        ry = ry or rx
        s, t = math.sin(math.radians(turn)), math.cos(math.radians(turn))
        self.poly(c, [(x + rx * math.cos(a) * t - ry * math.sin(a) * s, y + rx * math.cos(a) * s + ry * math.sin(a) * t) for a in (i * math.tau / 40 for i in range(40))], over)

    def line(self, c, pts, w0, w1=None, over=None):
        w1 = w1 or w0
        n, r = len(pts), max(w0, w1) / 2
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]

        def paint(d, x, y):
            for i in range(n - 1):
                (ax, ay), (bx, by) = pts[i], pts[i + 1]
                k = max(2, int(math.hypot(bx - ax, by - ay) * 2))
                for j in range(k + 1):
                    t = j / k
                    q = (w0 + (w1 - w0) * (i + t) / (n - 1)) / 2 * Z
                    u, v = (ax + (bx - ax) * t - x) * Z, (ay + (by - ay) * t - y) * Z
                    d.ellipse([u - q, v - q, u + q, v + q], fill=255)
        self.shape_in(c, min(xs) - r, min(ys) - r, max(xs) + r, max(ys) + r, paint, over)


# ---- who ----
WHO = (
    dict(id="maureen", skin=0xf2c4a4, hair=0xc8b8d8, top=0xc84878, low=0x6c4078, leg=0xd8a888, shoe=0x583048, style="curlers", skirt=9, sleeve=1, belly=2.5, tall=.94, prop="bag"),
    dict(id="alan", skin=0xf0b896, hair=0xd8d8e0, top=0xf0e030, low=0x283048, leg=0x283048, shoe=0x18141c, style="cap", skirt=0, sleeve=1, belly=4.5, tall=1.08, prop="pole"),
    dict(id="doreen", skin=0xb87850, hair=0x382028, top=0x78b8e0, low=0x78b8e0, leg=0xb87850, shoe=0xf0f0f8, style="net", skirt=11, sleeve=.45, belly=3.5, tall=.92, prop="ladle", apron=1),
    dict(id="nigel", skin=0xf4d0b0, hair=0x8c5830, top=0x587848, low=0x786048, leg=0x786048, shoe=0x482c20, style="parting", skirt=0, sleeve=1, belly=0, tall=1.06, prop="book", tie=1),
    dict(id="barnaby", skin=0xf0b898, hair=0xd06828, top=0xf4f4f8, low=0xf4f4f8, leg=0xf4f4f8, shoe=0x302028, style="flowers", skirt=0, sleeve=1, belly=1, tall=1.0, prop="stick", sash=1),
    dict(id="kev", skin=0xe0a078, hair=0x503828, top=0xf08028, low=0x3c5c90, leg=0x3c5c90, shoe=0x987040, style="helmet", skirt=0, sleeve=.35, belly=3, tall=1.04, prop="spade", vest=1),
    dict(id="morag", skin=0xf4c4a8, hair=0xd84c20, top=0xf0ece0, low=0x286048, leg=0xf4c4a8, shoe=0x30242c, style="plait", skirt=8, sleeve=.5, belly=1.5, tall=1.1, prop="log", kilt=1),
    dict(id="edwin", skin=0x342e44, hair=0x342e44, top=0x342e44, low=0x342e44, leg=0x342e44, shoe=0x342e44, style="cat", skirt=0, sleeve=1, belly=0, tall=.86, prop="paw"),
)

# ---- how they stand: hip; how far the back leans; head; near hand and far hand, from the shoulder; near foot and far foot; the thing in the hand; face ----
def P(hip, lean, head, near, far, nf, ff, prop=-60, face="calm", strike=None):
    return dict(hip=hip, lean=lean, head=head, near=near, far=far, nf=nf, ff=ff, prop=prop, face=face, strike=strike)


def mid(a, b, t):
    o = dict(b if t >= .5 else a)
    for k in ("hip", "near", "far", "nf", "ff"):
        o[k] = tuple(p + (q - p) * t for p, q in zip(a[k], b[k]))
    for k in ("lean", "head", "prop"):
        o[k] = a[k] + (b[k] - a[k]) * t
    return o


S0 = P((0, -37), 7, 0, (9, 9), (19, 1), (-13, 0), (12, 0))
S1 = P((0, -35.4), 10, 1, (10, 11), (20, 4), (-13, 0), (12, 0), -54)
W0 = P((0, -37), 9, 0, (8, 9), (18, 3), (-15, 0), (14, 0))
W1 = P((0, -38), 9, 0, (11, 9), (15, 3), (-5, -5), (4, 0))
W2 = P((0, -37), 9, 0, (13, 8), (13, 4), (14, 0), (-14, 0))
W3 = P((0, -38), 9, 0, (11, 9), (15, 3), (4, 0), (-4, -5))
POSES = dict(
    idle0=S0, idle1=mid(S0, S1, .5), idle2=S1, idle3=mid(S0, S1, .55),
    walk0=W0, walk1=W1, walk2=mid(W1, W2, .6), walk3=W2, walk4=W3, walk5=mid(W3, W0, .6),
    crouch=P((-3, -21), 16, -6, (9, 7), (17, 0), (-14, 0), (13, 0), -70),
    dip=P((-1, -29), 13, -4, (6, 12), (14, 8), (-13, 0), (12, 0), -40),
    jump0=P((0, -42), 4, -4, (2, 14), (13, -12), (-9, -6), (9, -14), -30), jump1=P((0, -40), 14, 0, (8, 8), (16, 0), (-6, -16), (10, -20), -60),
    guard=P((-4, -36), -5, -8, (13, -9), (15, -2), (-15, 0), (9, 0), -96, "wince"), guardlow=P((-5, -21), 4, -8, (13, -7), (15, 0), (-15, 0), (10, 0), -96, "wince"),
    jab0=P((0, -37), 2, 0, (8, 9), (7, 4), (-13, 0), (13, 0), -60, "cross"), jab1=P((5, -36), 15, 3, (4, 10), (29, -3), (-14, 0), (16, 0), -50, "cross", "far"),
    big0=P((-4, -37), -12, -4, (-15, -15), (15, 4), (-15, 0), (11, 0), -140, "cross"), big1=P((3, -37), 6, 0, (6, -24), (12, 8), (-14, 0), (15, 0), -70, "cross", "prop"),
    big2=P((8, -34), 22, 4, (27, -3), (4, 12), (-15, 0), (19, 0), 4, "cross", "prop"), big3=P((7, -34), 24, 6, (20, 17), (2, 12), (-15, 0), (18, 0), 58, "cross"),
    toe0=P((-4, -21), 6, 0, (8, 8), (15, 2), (-10, 0), (12, -3), -60, "cross"), toe1=P((-5, -20), 2, 2, (6, 10), (14, 4), (-11, 0), (33, -3), -50, "cross", "ff"),
    sweep0=P((-5, -20), 14, 4, (-4, 14), (12, 10), (-15, 0), (10, 0), -170, "cross"), sweep1=P((0, -18), 24, -8, (24, 15), (2, 14), (-14, 0), (15, 0), 12, "cross", "prop"),
    air1=P((0, -42), -8, 4, (-4, 12), (12, -8), (-8, -22), (28, -26), -30, "cross", "ff"), airbig0=P((0, -42), -10, -4, (-8, -22), (12, 2), (-8, -18), (10, -22), -130, "cross"),
    airbig1=P((0, -42), 28, 4, (24, 8), (0, 10), (-14, -16), (8, -22), 34, "cross", "prop"),
    grab0=P((4, -36), 14, 2, (20, 2), (23, -2), (-14, 0), (16, 0), -80, "cross", "far"), grab1=P((-4, -36), -20, 0, (12, -20), (14, -20), (-14, 0), (12, 0), -100, "glad"),
    throw0=P((-5, -36), -14, -2, (-14, -10), (18, -4), (-15, 0), (12, 0), -150, "cross"), throw1=P((6, -35), 18, 4, (26, -6), (0, 12), (-15, 0), (18, 0), -20, "cross", "near"),
    lunge=P((10, -32), 34, -14, (28, -2), (-6, 12), (-24, 0), (20, 0), 0, "cross", "prop"), barge=P((8, -33), 40, -20, (4, 16), (10, 10), (-24, 0), (16, -4), -150, "cross", "body"),
    rise0=P((-1, -23), 26, -4, (2, 16), (14, 6), (-13, 0), (13, 0), 60, "cross"), rise1=P((2, -44), -4, -10, (13, -26), (-4, 14), (-7, -8), (9, -22), -70, "cross", "prop"),
    spin0=P((0, -38), 4, 0, (24, -12), (-20, -4), (-10, 0), (10, -4), -10, "cross", "prop"), spin1=P((0, -38), 0, 4, (2, -26), (2, 14), (-6, 0), (8, 0), -90, "cross", "prop"),
    spin2=P((0, -38), -4, 0, (-22, -12), (22, -4), (10, 0), (-10, -4), 190, "cross", "far"), spin3=P((0, -38), 0, -4, (4, 6), (-4, -20), (7, 0), (-6, 0), 20, "cross", "prop"),
    leap=P((0, -34), 52, -30, (22, 6), (28, -2), (-26, -20), (-18, -28), 10, "cross", "far"),
    hurt0=P((-4, -36), -16, -14, (6, 14), (10, 8), (-14, 0), (11, 0), -20, "ow"), hurt1=P((-5, -33), 32, 18, (12, 12), (16, 10), (-13, 0), (10, 0), 20, "ow"),
    reel=P((0, -34), -48, -24, (4, -22), (14, -16), (10, -14), (18, -22), -70, "ow"), fall=P((0, -14), -74, -10, (-4, -22), (10, -20), (24, -14), (28, -24), -100, "ow"),
    down=P((4, -6), -86, -4, (-6, 14), (4, 18), (34, -1), (36, -3), 170, "out"), up=P((-4, -20), 30, 6, (12, 18), (14, 14), (-14, 0), (13, 0), 30, "wince"),
    win0=P((0, -38), -4, -4, (6, -24), (12, 12), (-10, 0), (9, 0), -70, "glad"), win1=P((0, -39), -8, -6, (8, -28), (-6, -26), (-9, -2), (9, 0), -84, "glad"),
    huff0=P((-1, -37.5), -6, -10, (8, 13), (13, 10), (-9, 0), (9, 0), 80, "smug"), huff1=P((-1, -38.5), -10, -16, (8, 12), (13, 9), (-9, 0), (12, -3), 80, "smug"),
)
NAMES = list(POSES)
PW, PH, OX, OY = 220, 150, 110, 138


def bones(a, b, l1, l2, way):
    """the joint between two bones, from a to as near b as they reach"""
    dx, dy = b[0] - a[0], b[1] - a[1]
    d = max(math.hypot(dx, dy), 1e-3)
    if d > l1 + l2 - .3:
        k = (l1 + l2 - .3) / d
        b, d = (a[0] + dx * k, a[1] + dy * k), l1 + l2 - .3
        dx, dy = b[0] - a[0], b[1] - a[1]
    if d < abs(l1 - l2) + .5:
        d = abs(l1 - l2) + .5
    q = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    h = math.sqrt(max(l1 * l1 - q * q, 0)) * way
    u, v = dx / d, dy / d
    return (a[0] + u * q - v * h, a[1] + v * q + u * h), b


def shades(c):
    return cv(c, INK, .38 if c != 0x342e44 else .45), c, cv(c, 0xffffff, .34 if c != 0x342e44 else .2)


def limb(p, c, pts, w0, w1, k):
    lo, _, hi = shades(c)
    p.line(INK, pts, (w0 + 2.2) * k, (w1 + 2.2) * k)
    p.line(lo, pts, w0 * k, w1 * k)
    p.line(c, [(x + .9 * k, y - .7 * k) for x, y in pts], (w0 - 1.5) * k, (w1 - 1.3) * k, over=[lo])
    p.line(hi, [(x + 1.5 * k, y - 1.3 * k) for x, y in pts], max((w0 - 5) * k, .9), max((w1 - 4) * k, .8), over=[c])


def prop(p, kind, hand, ang, k):
    """the thing in the hand; where its far end is"""
    a = math.radians(ang)
    u, v = math.cos(a), math.sin(a)
    x, y = hand

    def at(d, e=0):
        return x + (u * d - v * e) * k, y + (v * d + u * e) * k

    def rod(c, d0, d1, w):
        p.line(INK, [at(d0), at(d1)], (w + 2) * k)
        p.line(cv(c, INK, .35), [at(d0), at(d1)], w * k)
        p.line(c, [at(d0, -.5), at(d1, -.5)], max(w - 1.2, .9) * k, over=[cv(c, INK, .35)])
    if kind == "bag":
        p.line(INK, [at(0), at(5, -3), at(13, -5)], 1.4 * k), p.line(INK, [at(0), at(5, 3), at(13, 5)], 1.4 * k)
        p.poly(INK, [at(11, -8.4), at(26, -10.4), at(26, 10.4), at(11, 8.4)])
        p.poly(0x7c2838, [at(12.2, -7), at(24.8, -9), at(24.8, 9), at(12.2, 7)])
        p.poly(0xb84058, [at(12.2, -7), at(24.8, -9), at(24.8, 3), at(12.2, 3)])
        p.poly(0xe07888, [at(13.4, -6), at(22.8, -7.4), at(22.8, -4.6), at(13.4, -4)])
        p.line(0xf0c840, [at(12.6, -5.6), at(12.6, 5.6)], 1.8 * k), p.ball(0xfff0a0, *at(13, 0), 1.8 * k)
        return at(20)
    if kind == "pole":
        rod(0xe8e8f0, -22, 32, 2.6)
        for d in (-16, -4, 8, 20):
            p.line(0x282430, [at(d), at(d + 4)], 2.4 * k)
        p.ball(INK, *at(41), 11.6 * k), p.ball(0xf8d020, *at(41), 10.4 * k), p.ball(0x282430, *at(41), 8 * k), p.ball(0xf83840, *at(41), 6.8 * k)
        p.line(0xffffff, [at(41, -4), at(41, 4)], 2.4 * k)
        return at(42)
    if kind == "ladle":
        rod(0xc8ccd8, -3, 20, 2)
        p.ball(INK, *at(24), 6.4 * k), p.ball(0x9ca0b4, *at(24), 5.2 * k), p.ball(0xf4ecc8, *at(23.6, -.8), 3.8 * k), p.ball(0xffffff, *at(22.6, -2), 1.3 * k)
        return at(24)
    if kind == "book":
        p.poly(INK, [at(-2, -8), at(14, -8), at(14, 8), at(-2, 8)])
        p.poly(0x842c30, [at(-1, -7), at(13, -7), at(13, 7), at(-1, 7)])
        p.poly(0xb84040, [at(1.4, -7), at(13, -7), at(13, 5), at(1.4, 5)])
        p.line(0xf0e8c8, [at(1, 6.4), at(12.6, 6.4)], 1.6 * k), p.line(0xf0c840, [at(4, -3), at(10, -3)], 1.4 * k), p.line(0xf0c840, [at(5, 0), at(9, 0)], 1 * k)
        return at(11)
    if kind == "stick":
        rod(0xc89050, -6, 25, 3)
        for d, c in ((-4, 0xe83848), (22, 0x3870d0)):
            p.line(c, [at(d), at(d + 2)], 3 * k)
        p.line(INK, [at(-5), (at(-5)[0] - 5 * k, at(-5)[1] + 8 * k)], 3.6 * k), p.line(0xffffff, [at(-5), (at(-5)[0] - 5 * k, at(-5)[1] + 8 * k)], 2.2 * k)
        return at(24)
    if kind == "spade":
        rod(0xb07840, -12, 20, 2.8), rod(0xd84030, -14, -11, 5)
        p.poly(INK, [at(18, -6.4), at(30, -6.4), at(37, 0), at(30, 6.4), at(18, 6.4)])
        p.poly(0x8890a4, [at(19.2, -5.2), at(29.6, -5.2), at(35.4, 0), at(29.6, 5.2), at(19.2, 5.2)])
        p.poly(0xc4ccdc, [at(19.6, -4.6), at(29, -4.6), at(33, -1.2), at(19.6, -1)])
        return at(30)
    if kind == "log":
        rod(0x8c5c38, -13, 27, 8)
        for d in (-6, 5, 15):
            p.line(0x5c3820, [at(d, 1.6), at(d + 6, 1.4)], 1 * k)
        p.ball(INK, *at(27), 3.4 * k, 5.4 * k, turn=ang), p.ball(0xe8c088, *at(27.4), 2.4 * k, 4.2 * k, turn=ang), p.ball(0xb88850, *at(27.4), 1.1 * k, 2 * k, turn=ang)
        return at(25)
    for e in (-2, 0, 2):                        # claws
        p.line(0xffffff, [at(3, e), at(6.4, e * 1.5)], 1.2 * k)
    return at(6)


def head(p, d, x, y, k, face, turn):
    """looking to the right, x, y its middle"""
    st = d["style"]
    skin, h = d["skin"], d["hair"]
    lo, _, hi = shades(skin)
    hd, _, hl = shades(h)
    s, t = math.sin(math.radians(turn)), math.cos(math.radians(turn))

    def at(a, b):
        return x + (a * t - b * s) * k, y + (a * s + b * t) * k

    def ball(c, a, b, rx, ry=None, over=None):
        p.ball(c, *at(a, b), rx * k, (ry or rx) * k, turn, over)

    def poly(c, pts, over=None):
        p.poly(c, [at(*q) for q in pts], over)

    def line(c, pts, w, over=None):
        p.line(c, [at(*q) for q in pts], max(w * k, 1), None, over)
    if st == "cat":
        for a, b, w in ((-5, -13, -1), (5.4, -13.6, 1)):
            poly(INK, [(a - 5.4, b + 9), (a + w, b - 5.4), (a + 5.8, b + 9)])
            poly(skin, [(a - 3.8, b + 9), (a + w, b - 3), (a + 4.2, b + 9)])
            poly(0xe08898, [(a - 1.4, b + 7), (a + w, b), (a + 2.4, b + 7)])
        ball(INK, 0, 0, 12.4, 10.8), ball(lo, 0, 0, 11.2, 9.6), ball(skin, .8, -1, 10, 8.4), ball(hi, 2, -6.6, 5, 1.6, over=[skin])
        ball(cv(skin, 0xffffff, .16), 6, 4, 5, 3.6)
        for a, r in ((.6, 3.4), (8, 2.9)):
            if face in ("ow", "wince", "out"):
                line(0xf0e850, [(a - 2, -2.4), (a + 1.4, -.8), (a - 2, .8)], 1.1)
            elif face in ("glad", "smug"):
                line(0xf0e850, [(a - 2.4, 0), (a, -2), (a + 2.4, 0)], 1.3)
            else:
                ball(0xf4ec58, a, -1, r, r * (1 if face == "calm" else .8)), ball(INK, a + .9, -1, 1.1, r * .8)
                if face == "cross":
                    line(INK, [(a - 3, -4.6 if a < 5 else -2.6), (a + 2.6, -2.8 if a < 5 else -4.4)], 1.6)
        poly(0xf090a0, [(7.6, 2), (10.4, 2), (9, 3.8)])
        if face in ("cross", "ow", "glad"):
            ball(0x781c30, 8.6, 5.8, 2.4, 1.8), poly(0xffffff, [(7, 4.6), (8.2, 4.6), (7.6, 6.6)])
        for b in (3, 5):
            line(0xd8d8e8, [(3, b), (-6, b + (b - 4) * 1.6)], .7), line(0xd8d8e8, [(12, b), (18, b + (b - 4) * 1.6)], .7)
        return
    # behind
    if st == "plait":
        limb(p, h, [at(-7, -2), at(-13, 6), at(-12, 18)], 6.4, 3.4, k)
        p.ball(0x286048, *at(-12, 17), 2 * k)
    ball(INK, 0, 0, 10.9, 11.7), ball(INK, 3.4, 6, 7.6, 6.9)
    ball(lo, 0, 0, 9.8, 10.6), ball(lo, 3.4, 6, 6.5, 5.8)
    ball(skin, 1.6, -.6, 8.4, 9.6), ball(skin, 4.2, 5.4, 5.5, 5)

    def bare(a, b, rx, ry):                     # where the hair stops and the face begins
        ball(skin, a, b, rx, ry, over=[hd, h, hl, INK, 0x9c7088])

    # the hair and the hat first: nothing may lie across the eyes
    ear = True
    if st == "curlers":
        ball(INK, -3, -5, 10.8, 9.6), ball(hd, -3, -5, 9.8, 8.6), ball(h, -2, -6.4, 8.6, 7)
        bare(4.4, 1.4, 5.4, 8)
        for a, b in ((-10.8, -2), (-9.4, -8.8), (-3.4, -13), (4, -12.4), (-10, 4.4)):
            ball(INK, a, b, 4.4, 3.6), ball(0xf078a8, a, b, 3.4, 2.6), line(0xffc0d8, [(a - 1.8, b - 1), (a + 1.6, b - 1)], 1), line(0xb84078, [(a - 1.8, b + 1.2), (a + 1.6, b + 1.2)], .8)
    elif st == "cap":
        ball(INK, -6.4, .4, 4.6, 6.4), ball(h, -6.2, .4, 3.6, 5.4), bare(3.6, 2, 6, 7)
        ball(INK, -.8, -9.4, 11.8, 6), ball(0x20283c, -.8, -9.6, 10.8, 5), ball(0x384868, 0, -11, 8.4, 2.8)
        poly(INK, [(2, -9.4), (16.6, -8), (15.6, -5.2), (2, -5.8)]), poly(0x181c2c, [(3, -8.4), (15.2, -7.2), (14.6, -6.2), (3, -6.8)])
        ball(0xf8d020, 5.4, -10.8, 2.2)
    elif st == "net":
        ball(INK, -3.4, -4.6, 11, 10), ball(hd, -3.4, -4.6, 10, 9), ball(h, -2.8, -6, 8.4, 6.8)
        for q in range(-14, 8, 4):
            line(0x9c7088, [(q, -13), (q + 7, 3)], .7, over=[hd, h]), line(0x9c7088, [(q + 7, -13), (q, 3)], .7, over=[hd, h])
        bare(4.2, 1.6, 5.4, 8)
        poly(INK, [(-4, -12.2), (9, -12.4), (10.4, -7), (-4, -6.4)]), poly(0xffffff, [(-3, -11.2), (8.4, -11.4), (9.2, -8), (-3, -7.4)])
    elif st == "parting":
        ball(INK, -3, -5, 10.6, 9), ball(hd, -3, -5, 9.6, 8), ball(h, -2, -6.4, 8.2, 6)
        bare(4.4, 1.4, 5.6, 7.6)
        poly(INK, [(-3, -13), (9.8, -11.6), (9.6, -6.4), (3, -6.8)]), poly(h, [(-3, -12), (8.8, -10.6), (8.6, -7.4), (3, -7.8)]), line(hl, [(-3, -10.6), (6, -9.4)], 1.2)
    elif st == "flowers":
        ball(INK, -4, 3, 8.4, 9), ball(hd, -4, 3, 7.4, 8), bare(4, 0, 5.8, 8)
        poly(INK, [(-4.6, 2.4), (-1, 5.6), (4, 5), (11, 5.4), (9.6, 13.6), (2, 17), (-4, 12)]), poly(hd, [(-3.6, 4.4), (-1, 6.8), (4, 6.2), (10, 6.6), (8.6, 13), (2, 15.6), (-3, 11)]), poly(h, [(0, 7), (4, 6.4), (9.8, 6.8), (7.8, 12), (3, 13)])
        ball(INK, 0, -9.6, 14, 3.8), ball(0xd8b060, 0, -9.8, 12.8, 2.7), ball(INK, -.4, -13.4, 8.8, 5), ball(0xe8c878, -.4, -13.4, 7.8, 4)
        for a, c in ((-9, 0xe84858), (-5, 0xf8f060), (-1, 0x70a8f0), (3, 0xf078b0), (7, 0xffffff), (10.4, 0xe84858)):
            ball(INK, a, -11, 3), ball(c, a, -11, 2.1), ball(0xfff8c0, a, -11.2, .8)
    elif st == "helmet":
        ball(INK, -6.4, 1, 4.4, 6), ball(hd, -6.2, 1, 3.4, 5), bare(3.6, 2, 6, 7)
        ball(INK, -.8, -8, 11.8, 9), ball(0xc89818, -.8, -8.2, 10.8, 8), ball(0xf8d030, .2, -9.4, 9.2, 6.4), ball(0xfff0a0, 2.6, -12.4, 3.6, 1.8)
        ball(skin, 3.4, .6, 6, 6.6, over=[0xc89818, 0xf8d030, INK])
        poly(INK, [(-11.6, -7.6), (15, -8.6), (15, -5.2), (-11.6, -4.6)]), poly(0xe0b020, [(-10.6, -6.8), (14.2, -7.6), (14.2, -6), (-10.6, -5.4)])
    elif st == "plait":
        ball(INK, -3, -4, 10.6, 9.6), ball(hd, -3, -4, 9.6, 8.6), ball(h, -2, -5.4, 8.4, 6.8)
        bare(4.4, 1.6, 5.4, 7.6)
        poly(INK, [(-9.4, -7), (-8, -15), (6, -16), (10.4, -8.4), (10, -6)]), poly(0x203060, [(-8, -9), (-7, -14), (5.4, -15), (9, -9.6)]), poly(0xe83848, [(-8.4, -7.4), (-8.2, -9.6), (9, -10.2), (9.4, -7.2)])
        ball(INK, -.4, -16.4, 3.4), ball(0xf04858, -.4, -16.4, 2.4)
    # an ear, and some colour in the cheek
    if ear and st not in ("curlers", "plait"):
        ball(lo, -3.6, 2, 2.6, 3.3), ball(skin, -3.2, 1.8, 1.7, 2.4), ball(lo, -3, 2, .7, 1.2)
    ball(cv(skin, 0xe85048, .24), 2.6, 4, 2.3, 1.4, over=[skin])
    # the nose, of some size
    big = {"alan": 1.4, "kev": 1.2, "nigel": 1.1, "barnaby": 1.1}.get(d["id"], .95)
    ball(INK, 10.2, 2.4, 3.1 * big, 2.7 * big), ball(cv(skin, 0xe86058, .38 if big > 1.15 else .16), 10, 2.2, 2.1 * big, 1.7 * big), ball(hi, 10.4, 1.4, .9, .7)
    ball(skin, 7.4, 1.8, 1.8, 1.8)
    # the eyes: white all round, a lid above, and both of them looking at you know who
    for a, r in ((2, 2.7), (7.7, 2.1)):
        if face in ("ow", "wince"):
            line(INK, [(a - 2, -4), (a + 1.6, -2), (a - 2, 0)], 1.3)
        elif face == "out":
            line(INK, [(a - 1.9, -3.9), (a + 1.9, -.1)], 1.3), line(INK, [(a + 1.9, -3.9), (a - 1.9, -.1)], 1.3)
        elif face in ("glad", "smug"):
            line(INK, [(a - 2.2, -1), (a, -3.2), (a + 2.2, -1)], 1.4)
        else:
            if st == "parting":                 # behind glass
                ball(0xffffff, a, -1.7, r + .9, r + .9)
            else:
                ball(INK, a, -1.9, r + .55, r + .75), ball(0xffffff, a, -1.7, r - .1, r)
            ball(INK, a + r * .34, -1.5, r * .52, r * .66)
            if k > 1.3:
                ball(0xffffff, a + r * .52, -2.3, .55)
    brow = hd if st not in ("curlers", "cap", "net") else 0x807088 if st == "curlers" else 0xf0f0f8 if st == "cap" else 0x281418
    n = 2.2 if st in ("cap", "flowers") else 1.5
    up = dict(cross=(-7, -4.2), ow=(-5, -6.8), wince=(-6.4, -5), glad=(-6, -6.2), smug=(-6.8, -5.8)).get(face, (-6.4, -5))
    line(brow, [(-1, up[0]), (4, up[1])], n), line(brow, [(6.4, up[1]), (10, up[0])], n)
    # the mouth
    lips = 0xd02850 if st == "curlers" else 0x782838
    if face == "cross":
        poly(INK, [(2.6, 6.6), (9, 6), (8.4, 9.4), (3.4, 9.8)]), poly(0xffffff, [(3.6, 7.2), (8, 6.8), (7.8, 8.2), (3.9, 8.6)])
    elif face in ("ow", "out"):
        ball(0x701828, 6, 8, 2.4, 2.7), ball(0xe06878, 6, 9.3, 1.4, 1)
    elif face == "glad":
        poly(0x701828, [(1.6, 6), (9.2, 5.6), (6.6, 10.4), (3.6, 9.8)]), poly(0xffffff, [(2.4, 6.2), (8.6, 5.8), (7.8, 7.4), (3.2, 7.6)])
    elif face == "smug":
        line(lips, [(2.4, 6.8), (5.4, 8.6), (8.8, 6.2)], 1.3)
    elif st != "cap":
        line(lips, [(3, 8.2), (6, 7.6), (8.6, 8)], 1.4)
    # and what is worn on it
    if st in ("curlers", "net"):
        ball(0xf0c840, -3, 6, 1.5)
    elif st == "cap":                           # a moustache
        poly(INK, [(2, 4.8), (11.4, 4.2), (12.8, 8), (7, 7.2), (1, 8.6)]), poly(h, [(2.8, 5.4), (11, 5), (11.8, 7), (7, 6.4), (2, 7.6)])
    elif st == "parting":                       # his spectacles
        for a, r in ((2, 3.9), (8.2, 3.2)):
            q = [(a + r * math.cos(i * math.tau / 14), -1.7 + r * math.sin(i * math.tau / 14)) for i in range(15)]
            line(INK, q, .95)
        line(INK, [(-2, -2), (-5, -2.4)], 1)
    elif st == "helmet":                        # has not shaved
        for a in range(-1, 9, 2):
            p.put(cv(skin, INK, .3), at(a, 9.8)), p.put(cv(skin, INK, .3), at(a + 1, 11))
    elif st == "plait":                         # freckles
        for a, b in ((1, 4), (3, 4.8), (4.8, 3.8)):
            p.put(cv(skin, 0xa04018, .5), at(a, b))


def fighter(w, name, k=1.0, paper=None, only=None):
    """the picture, and where the blow lands (from the feet)"""
    d, q = WHO[w], POSES[name]
    n, m, ox, oy = paper or (PW, PH, OX, OY)
    p = Fast(n, m)
    T, st = d["tall"], d["style"]
    cat = st == "cat"
    j = lambda v: (ox + v[0] * k, oy + v[1] * k)            # noqa: E731
    hip = (q["hip"][0], q["hip"][1] * T)
    lean = math.radians(q["lean"])
    long = 25 * T
    up = (math.sin(lean), -math.cos(lean))
    sho = (hip[0] + up[0] * long, hip[1] + up[1] * long)
    side = (-up[1], up[0])
    ns, fs = (sho[0] - side[0] * 3.4, sho[1] - side[1] * 3.4), (sho[0] + side[0] * 4.4, sho[1] + side[1] * 4.4)
    nk = (sho[0] + up[0] * 11.5 + side[0] * 1.5, sho[1] + up[1] * 11.5 + side[1] * 1.5)
    arm, leg = 15.5 * T, 19.6 * T
    top, low, legc, skin, shoe = d["top"], d["low"], d["leg"], d["skin"], d["shoe"]
    b = d["belly"]

    def draw_arm(s, to, far):
        el, h = bones(s, (sho[0] + to[0], sho[1] + to[1]), arm, arm, 1)
        f = (lambda c: cv(c, INK, .2)) if far else (lambda c: c)
        c = f(top)
        if d["sleeve"] < 1:
            limb(p, f(skin), [j(s), j(el), j(h)], 7.4, 5.8, k)
            e2 = (s[0] + (el[0] - s[0]) * 2 * d["sleeve"], s[1] + (el[1] - s[1]) * 2 * d["sleeve"]) if d["sleeve"] < .5 else el
            limb(p, c, [j(s), j(e2)], 9.4, 8.8, k)
        else:
            limb(p, c, [j(s), j(el), j(h)], 9 if not cat else 7.4, 6.6 if not cat else 6, k)
        if st == "cap":
            p.line(0xf4f4ff, [j(((el[0] * 2 + h[0]) / 3, (el[1] * 2 + h[1]) / 3)), j(((el[0] + h[0]) / 2, (el[1] + h[1]) / 2))], 7 * k, over=[c, *shades(c)])
        if d["id"] == "barnaby":
            p.line(0x3870d0, [j(((el[0] + h[0] * 2) / 3, (el[1] + h[1] * 2) / 3)), j(((el[0] + h[0] * 3) / 4, (el[1] + h[1] * 3) / 4))], 7.6 * k)
        return h

    def fist(h, far):
        c = cv(skin, INK, .15) if far else skin
        lo, _, hi = shades(c)
        p.ball(INK, *j(h), 5.2 * k), p.ball(lo, *j(h), 4.2 * k), p.ball(c, *j((h[0] + .6, h[1] - .7)), 3.4 * k), p.ball(hi, *j((h[0] + 1.2, h[1] - 1.8)), 1.4 * k, over=[c])

    def draw_leg(off, foot, far):
        a = (hip[0] + off, hip[1] + 1)
        f = (lambda c: cv(c, INK, .2)) if far else (lambda c: c)
        an = (foot[0] - 1, foot[1] - 4)
        kn, an = bones(a, an, leg, leg, -1)
        limb(p, f(legc), [j(a), j(kn), j(an)], 11 if not cat else 9.6, 7 if not cat else 6, k)
        if d["id"] == "barnaby":                # bells
            for t in (.35, .5):
                x, y = kn[0] + (an[0] - kn[0]) * t, kn[1] + (an[1] - kn[1]) * t
                p.line(0xe83848, [j((x - 3.6, y)), j((x + 3.6, y))], 1.6 * k)
                for e in (-3, 0, 3):
                    p.ball(0xf8d040, *j((x + e, y + 1.6)), 1.3 * k)
        if d.get("kilt"):                       # socks
            limb(p, f(0xe8e4d8), [j(((kn[0] + an[0] * 2) / 3, (kn[1] + an[1] * 2) / 3)), j(an)], 8, 7, k)
        turn = math.degrees(math.atan2(an[1] - kn[1], an[0] - kn[0])) - 90 if foot[1] < -5 else 0
        t = math.radians(max(-80, min(turn, 60)))
        fx, fy = an[0] + math.cos(t) * 3 - math.sin(t) * 1.6, an[1] + math.sin(t) * 3 + math.cos(t) * 1.6
        c = f(shoe)
        lo, _, hi = shades(c)
        dg = math.degrees(t)
        p.ball(INK, *j((fx, fy)), 8 * k, 4.2 * k, dg), p.ball(lo, *j((fx, fy)), 7 * k, 3.2 * k, dg), p.ball(c, *j((fx + .5, fy - .8)), 6 * k, 2.2 * k, dg), p.ball(hi, *j((fx + 2, fy - 1.6)), 2 * k, .7 * k, dg)
        return fx + 5, fy
    if only != "head":
        if cat:                                 # the tail says what he thinks
            wag = {"calm": 1, "cross": -1.6, "ow": 2.4}.get(q["face"], 0) * 4
            a = (hip[0] - 4, hip[1] + 2)
            limb(p, skin, [j(a), j((a[0] - 12, a[1] + 1)), j((a[0] - 19 - wag, a[1] - 10)), j((a[0] - 17 + wag, a[1] - 24))], 6, 4.4, k)
        fh = draw_arm(fs, q["far"], True)
        fist(fh, True)
        off = 3.4 + b * .4
        ffoot = draw_leg(off, q["ff"], True)
        nfoot = draw_leg(-off, q["nf"], False)
        # the body: hips to shoulders
        lo, _, hi = shades(top)
        W = 9.6 + b * .5

        def on(a, h2):                          # along the back, and across
            return j((hip[0] + up[0] * h2 + side[0] * a, hip[1] + up[1] * h2 + side[1] * a))
        out = [on(-W + 1, -3), on(-W, long * .5), on(-W - 1.4, long - 3), on(-5, long + 4), on(5, long + 4.4), on(W + 1.6, long - 3), on(W + b, long * .42), on(W - .6 + b * .7, -3)]
        c0 = (sum(x for x, _ in out) / 8, sum(y for _, y in out) / 8)
        def grown(g):
            return [(x + (x - c0[0]) / max(math.hypot(x - c0[0], y - c0[1]), 1) * g * k, y + (y - c0[1]) / max(math.hypot(x - c0[0], y - c0[1]), 1) * g * k) for x, y in out]
        p.poly(INK, grown(1.3)), p.poly(lo, out)
        sh = [(x + 2.4 * k, y - 1.4 * k) for x, y in grown(-1.6)]
        p.poly(top, sh, over=[lo])
        p.poly(hi, [on(3, long + 1), on(W - 1, long - 2), on(W - 2 + b * .8, long * .5), on(W - 4 + b * .5, long * .55)], over=[top])
        if d["id"] == "maureen":
            for a, h2 in ((-5, 6), (0, 14), (5, 7), (-6, 18), (6, 19), (1, 3)):
                p.ball(0xf8d0e0, *on(a, h2), 1.5 * k), p.ball(0xf8f060, *on(a, h2), .6 * k)
            p.line(0xf8f8ff, [on(2, long + 2), on(5, long - 2), on(9, long + 1)], 2 * k)           # pearls
        if st == "cap":                         # a coat that can be seen
            p.poly(0xf4f4ff, [on(-W, 9), on(W + b, 9), on(W + b, 13), on(-W, 13)], over=[lo, top, hi]), p.poly(0xf4f4ff, [on(-5, 4), on(-1, 4), on(-2, long + 3), on(-6, long + 3)], over=[lo, top, hi])
            p.line(INK, [on(6 + b * .6, -2), on(6 + b * .8, 9), on(6, long)], .9 * k)
        if d.get("apron"):
            p.poly(0xd8dcf0, [on(-2, -4), on(W + b, -4), on(W + b, 12), on(8, long - 1), on(1, long - 1), on(-1, 12)], over=[lo, top, hi])
            p.poly(0xffffff, [on(1, -3), on(W + b, -3), on(W + b, 11), on(8, long - 2), on(3, long - 2), on(1, 12)], over=[0xd8dcf0])
        if d.get("tie"):
            p.poly(0xf0ece0, [on(3, long + 3), on(9, long + 2), on(8, 9)]), p.poly(0xb83840, [on(6, long + 1), on(8.4, long), on(9.4, 9), on(7, 7)])
            for h2 in (5, 11, 17):
                p.line(cv(top, INK, .22), [on(-W, h2), on(4, h2)], 1 * k, over=[top])
        if d.get("sash"):
            for u0 in (0, 1):
                p.line((0xe83848, 0x3870d0)[u0], [on((-W, W)[u0], long - 1), on((W, -W)[u0], 1)], 3.4 * k, over=[lo, top, hi])
            p.ball(0xf8d040, *on(0, long * .5), 2.4 * k)
        if d.get("vest"):
            p.poly(0xd8dcec, [on(1, long + 3), on(7, long + 3), on(9 + b, 0), on(5, 0)]), p.poly(0xf0f070, [on(-W - 1, 9), on(W + 4, 9), on(W + 4, 12.4), on(-W - 1, 12.4)], over=[lo, top, hi])
            p.line(0x583820, [on(-W, 0), on(W + b, 0)], 3 * k)
        if d.get("kilt"):
            p.poly(0x203858, [on(-W - 1, long), on(-3, long + 3), on(1, 0), on(-W, 0)], over=[lo, top, hi]), p.poly(0x203858, [on(W + 3, long), on(8, long + 2), on(9, 0), on(W + 2, 0)], over=[lo, top, hi])
        if cat:
            p.ball(0xffffff, *on(7, long - 1), 4 * k, 4.6 * k), p.line(0xe84848, [on(-6, long + 4.6), on(8, long + 4.4)], 2.4 * k), p.ball(0xf8d040, *on(7, long + 2.4), 1.8 * k)
        if d["skirt"]:
            ln = d["skirt"] + 5
            sw = (q["nf"][0] + q["ff"][0]) * .12 - up[0] * 6
            lo2, _, hi2 = shades(low)
            crouched = hip[1] > -26
            flat = abs(q["lean"]) > 60          # lying down
            dn = (lambda a, h2: on(a, -h2)) if flat else (lambda a, h2: j((hip[0] + a + sw * h2 / ln, hip[1] + h2)))  # noqa: E731
            if flat:
                dn = lambda a, h2: j((hip[0] + h2 * 1.3, hip[1] + a * .55))      # noqa: E731
            g = 5 + (4 if crouched else 0)
            hem = [(-W + 1, -2), (W + b * .7, -2), (W + g + b * .6, ln), (W * .3, ln + 1.4), (-W - g + 1, ln)]
            p.poly(INK, [dn(a * 1.12, h2 + (1.6 if h2 > 0 else -1.2)) for a, h2 in hem]), p.poly(lo2, [dn(*v) for v in hem])
            p.poly(low, [dn(a + (2 if a < 0 else 0), h2 - 1) for a, h2 in hem], over=[lo2])
            if d.get("kilt"):
                for e in (-9, -3, 3, 9):
                    p.line(0xd8c040, [dn(e, -1), dn(e * 1.4, ln)], .9 * k, over=[low, lo2]), p.line(0x183828, [dn(e + 2, -1), dn((e + 2) * 1.4, ln)], 1.6 * k, over=[low, lo2])
                for h2 in (3, 9):
                    p.line(0xc83840, [dn(-20, h2), dn(20, h2)], 1 * k, over=[low, lo2, 0x183828])
                p.ball(INK, *dn(9, 7), 3.8 * k, 4.6 * k), p.ball(0xe8d8c0, *dn(9, 7), 2.8 * k, 3.6 * k)
            else:
                for e in (-7, 0, 7):
                    p.line(lo2, [dn(e, 1), dn(e * 1.4, ln)], 1 * k, over=[low])
                p.line(hi2, [dn(4, 0), dn(8, ln - 3)], 1.4 * k, over=[low])
            if d.get("apron"):
                p.poly(0xffffff, [dn(1, -2), dn(W + b * .5, -2), dn(W + 4 + b * .5, ln - 3), dn(2, ln - 3)], over=[low, lo2, hi2])
            p.line(cv(low, INK, .5) if not d.get("apron") else 0xffffff, [dn(-W + 1, -1), dn(W + b * .7, -1)], 2 * k)
        elif legc == low and not cat and not d.get("vest"):
            p.line(cv(low, INK, .45), [on(-W + 1, -1), on(W - 1 + b * .7, -1)], 2.4 * k)
    head(p, d, *j(nk), k, q["face"], q["lean"] * .35 + q["head"])
    if only == "head":
        return p, None
    nh = bones(ns, (sho[0] + q["near"][0], sho[1] + q["near"][1]), arm, arm, 1)[1]
    drop = name == "down"
    if q["face"] == "calm":                     # at rest, the bag hangs and the book is under the arm
        q = dict(q, prop={"bag": 82 - (q["prop"] + 60) * 1.5, "book": 24, "pole": q["prop"] - 16}.get(d["prop"], q["prop"]))
    tip = prop(p, d["prop"], j(nh) if not drop else j((hip[0] - 26, -3)), q["prop"] if not drop else 176, k)
    h2 = draw_arm(ns, q["near"], False)
    fist(h2, False)
    if cat and q["strike"] in ("prop", "near", "far"):              # a swipe
        x, y = j(h2 if q["strike"] != "far" else fh)
        for e in (-4, 0, 4):
            p.line(0xffffff, [(x + 3 * k, y + e * k), (x + 9 * k, y + (e * 1.5 - 1) * k)], 1.4 * k)
    s = q["strike"]
    hit = {"far": fh, "near": h2, "ff": ffoot, "nf": nfoot, "body": (sho[0] + 8, sho[1] + 8), "prop": ((tip[0] - ox) / k, (tip[1] - oy) / k)}.get(s, (0, 0))
    return p, hit


def cropped(p):
    see = p.a[:, :, 3] > 0
    ys, xs = np.nonzero(see)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return p.a[y0:y1, x0:x1], x0, y0


if __name__ == "__main__":
    import sys
    pick = sys.argv[2].split(",") if len(sys.argv) > 2 else NAMES
    im = Image.new("RGB", (len(pick) * 150, 8 * 140), (110, 150, 170))
    for w in range(8):
        for i, nm in enumerate(pick):
            a = Image.fromarray(fighter(w, nm)[0].a, "RGBA").crop((35, 6, 185, 146))
            im.paste(a, (i * 150, w * 140), a)
    im = im.crop((0, 0, im.width, im.height)) if len(sys.argv) < 4 else im.crop((0, 140 * int(sys.argv[3]), im.width, 140 * int(sys.argv[3]) + 560)).resize((im.width * 2, 1120), Image.NEAREST)
    im.save(sys.argv[1])
