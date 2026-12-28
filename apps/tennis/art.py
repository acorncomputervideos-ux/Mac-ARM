"""New Balls Please's pictures (original): eight players from the back and
from the front, five courts, a crowd and a ball, dot by dot on a screen of
384 x 240. "python3 art.py FILE HEADER" writes the file the program carries
and its art.gen.h; "--sheet DIR" pictures to look at."""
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


def seen(x, y, z=0):
    """a place on court, in cm, on the screen: game.h does the same sum"""
    s = 65536 / (260702 - y * 57)
    return 192 + x * s, -103 + 908 * s - z * s * .9


def ramp(p, x0, y0, x1, y1, cols):
    ys, xs = np.mgrid[y0:y1, x0:x1]
    t = (ys - y0) / max(y1 - y0 - 1, 1) * (len(cols) - 1)
    v = np.clip(np.floor(t + BAYER[ys % 4, xs % 4]), 0, len(cols) - 1).astype(int)
    p.a[y0:y1, x0:x1, :3] = np.array([rgb(c) for c in cols], np.uint8)[v]
    p.a[y0:y1, x0:x1, 3] = 255


def between(a, b, n):
    return [cv(a, b, i / (n - 1)) for i in range(n)]


def few(p, n=120):
    see = p.a[:, :, 3] > 0
    im = Image.fromarray(p.a[:, :, :3], "RGB").quantize(n, method=Image.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    p.a[see, :3] = np.asarray(im)[see]
    return p


# ---- the players ----
# skin, hair, shirt, shorts or skirt, shoes, racket; what kind of hair; a skirt; how wide, how tall
WHO = (
    dict(skin=0xf4c8a0, hair=0xe8b848, top=0xffffff, low=0xf07098, shoe=0xffffff, bat=0xe83868, style="tail", skirt=1, wide=1, tall=1),
    dict(skin=0xf0b898, hair=0xa8a0a0, top=0x68b8e8, low=0xf8f8f8, shoe=0x3858a0, bat=0xe0a030, style="bald", skirt=0, wide=1.35, tall=.92),
    dict(skin=0xb87850, hair=0x301820, top=0xf04030, low=0x302840, shoe=0xf8d040, bat=0xf8d040, style="puffs", skirt=1, wide=1.05, tall=1.02),
    dict(skin=0xf4d0b8, hair=0xe8e8f4, top=0xb080d8, low=0xf4f0ff, shoe=0xb080d8, bat=0x8850b8, style="bun", skirt=1, wide=1.05, tall=.84),
    dict(skin=0x8c5838, hair=0x201418, top=0xf8c828, low=0x208858, shoe=0xffffff, bat=0x208858, style="flat", skirt=0, wide=.9, tall=1.16),
    dict(skin=0xf0c8a8, hair=0xd8783c, top=0xf4f0dc, low=0x786048, shoe=0x584038, bat=0x487848, style="wild", skirt=0, wide=.95, tall=1.04),
    dict(skin=0xe0a878, hair=0x603020, top=0x40c0a8, low=0xffffff, shoe=0xf07050, bat=0x3070d0, style="bob", skirt=1, wide=1.1, tall=.98),
    dict(skin=0x282434, hair=0x282434, top=0x282434, low=0x282434, shoe=0xffffff, bat=0xe84848, style="cat", skirt=0, wide=1, tall=.94),
)
# where feet, hands and head go, from the back, in dots with the feet at 0: (left foot, right foot, left hand, right hand, racket's angle, lean, crouch)
POSES = (
    ((-6, 0), (6, 0), (2, -17), (6, -17), -50, 0, 1.5), ((-6, 0), (6, 0), (2, -16), (6, -16), -56, 0, 2.5),                    # ready
    ((-7, -4), (5, 0), (-8, -20), (10, -16), 20, 1, 0), ((-2, -1), (2, -2), (-5, -17), (9, -18), 10, 1, 1),
    ((-5, 0), (7, -4), (-9, -15), (8, -21), 0, 1, 0), ((-2, -2), (2, -1), (-7, -18), (10, -17), 10, 1, 1),                     # running
    ((-7, 0), (6, 0), (-8, -24), (14, -20), -20, -1, 1), ((-7, 0), (7, 0), (-7, -21), (15, -17), 8, 1, 1.5), ((-6, 0), (7, 0), (-9, -18), (-1, -29), -130, 2, 0),        # forehand
    ((-6, 0), (7, 0), (-12, -20), (-10, -20), -160, 1, 1), ((-7, 0), (7, 0), (-13, -17), (-12, -18), 172, -1, 1.5), ((-7, 0), (6, 0), (5, -29), (6, -28), -50, -2, 0),   # two hands, the other side
    ((-5, 0), (6, 0), (-4, -36), (9, -26), -70, 0, 0), ((-5, 0), (6, 0), (-7, -24), (8, -40), -84, 0, 0), ((-6, 0), (6, -1), (-6, -17), (-2, -17), 130, 1, 1.5),         # up and over
    ((-6, 0), (6, 0), (-12, -38), (12, -38), -70, 0, 0), ((-6, -3), (6, -3), (-13, -41), (12, -41), -50, 0, 0),                # delighted
    ((-5, 0), (5, 0), (-8, -13), (8, -12), 74, 0, 3),          # not
)
N_POSES = len(POSES)


def player(w, front, pose, k, paper=None):
    """feet at the bottom, in the middle; k: how big"""
    d = WHO[w]
    fl, fr, hl, hr, bat, lean, low = POSES[pose]
    n, m = paper or ((72, 72) if k > .8 else (46, 46))
    p = Pen(n, m)
    cx, fy = n / 2, m - 2.5
    s = -1 if front else 1
    T, W = d["tall"], d["wide"]

    def at(x, y):
        return cx + s * x * k, fy + y * k * (1 if y > -3 else T)
    hip, sho, head = -15 + low, -28 + low, -37.4 + low
    cat = d["style"] == "cat"
    skin, dark = d["skin"], cv(d["skin"], INK, .22)
    top, topd = d["top"], cv(d["top"], INK, .24)
    lowc, lowd = d["low"], cv(d["low"], INK, .24)

    def limb(c, a, b, bend, t):
        (x0, y0), (x1, y1) = a, b
        q = ((x0 + x1) / 2 + bend, (y0 + y1) / 2)
        p.line(c, [at(x0, y0), at(*q), at(x1, y1)], t * k, t * k * .86)

    def racket():
        a = math.radians(bat)
        x, y = hr
        u, v = math.cos(a), math.sin(a)
        p.line(INK, [at(x, y), at(x + 7 * u, y + 7 * v)], 3.4 * k)
        cxr, cyr = at(x + 13 * u, y + 13 * v)
        yy, xx = np.mgrid[0:m, 0:n]
        dx, dy = xx + .5 - cxr, yy + .5 - cyr
        a1 = math.atan2(v * T, s * u)
        e, f = dx * math.cos(a1) + dy * math.sin(a1), -dx * math.sin(a1) + dy * math.cos(a1)
        r = np.sqrt((e / (7.2 * k)) ** 2 + (f / (5.6 * k)) ** 2)
        p.a[r <= 1.1] = rgb(d["bat"]) + (255,)
        inner = r <= (.76 if k > .8 else .7)
        p.a[inner] = rgb(0xf4f4ff) + (255,)
        p.a[inner & (((xx + yy) % 3) == 0)] = rgb(0xb8b8d0) + (255,)
        p.line(d["bat"], [at(x + 4 * u, y + 4 * v), at(x + 7 * u, y + 7 * v)], 2 * k)
        p.line(0x604030, [at(x - 1 * u, y - 1 * v), at(x + 4 * u, y + 4 * v)], 2.2 * k)
    behind = pose == 8 or (pose < 2 and not front)
    if behind:
        racket()
    if cat:                                     # his tail
        w0 = math.sin(pose * 1.7) * 3
        p.line(skin, [at(0, hip + 2), at(-10, hip + 1), at(-13 - w0, hip - 7), at(-9 - w0, hip - 14)], 3.4 * k, 2.6 * k)
    for f, off in ((fl, -3.4 * W), (fr, 3.4 * W)):
        limb(skin, (off, hip + 1), (f[0], f[1] - 1.5), (1.4 if off > 0 else -1.4), 4.4)
        x, y = at(f[0], f[1])
        if not cat:
            p.line(0xffffff, [at(f[0], f[1] - 5), at(f[0], f[1] - 2)], 4.2 * k)
        p.ball(d["shoe"], x, y - .6 * k, 3.6 * k, 2.3 * k)
        p.ball(cv(d["shoe"], INK, .3), x, y + .8 * k, 3.4 * k, 1.1 * k, over=[d["shoe"]])
    if pose not in (9, 10, 11):
        limb(skin, (-7.4 * W + lean, sho + 3), hl, -1.6, 3.6)
    # the body
    p.poly(top, [at(-7.6 * W + lean, sho + 1), at(7.6 * W + lean, sho + 1), at(6.2 * W, hip + 1), at(-6.2 * W, hip + 1)])
    p.ball(top, *at(lean, sho + 2.2), 7.8 * W * k, 3.4 * k)
    if d["wide"] > 1.2:
        p.ball(top, *at(0, hip - 3), 8.6 * W * k, 5.6 * k)
    p.poly(topd, [at(3.4 * W * s + lean, sho), at(7.8 * W * s + lean, sho + 1), at(6.4 * W * s, hip + 1), at(2.8 * W * s, hip + 1)], over=[top])
    if cat:
        if front:
            p.ball(0xffffff, *at(lean, sho + 3.6), 3 * k, 3.2 * k)
        p.box(0xe84848, at(-6 * W, 0)[0] if s > 0 else at(6 * W, 0)[0], at(0, sho)[1] - 1, 12 * W * k, max(1.6 * k, 1))
    elif d["skirt"]:
        p.poly(lowc, [at(-6.2 * W, hip - 2), at(6.2 * W, hip - 2), at(9.6 * W, hip + 5.6), at(-9.6 * W, hip + 5.6)])
        for q in (-5, 0, 5):
            p.line(lowd, [at(q * W * .8, hip), at(q * W * 1.2, hip + 5.4)], .9 * k, over=[lowc])
    else:
        p.poly(lowc, [at(-6.8 * W, hip - 2), at(6.8 * W, hip - 2), at(7.8 * W, hip + 6), at(.8, hip + 6), at(0, hip + 3), at(-.8, hip + 6), at(-7.8 * W, hip + 6)])
        p.poly(lowd, [at(3.4 * s * W, hip - 2), at(6.8 * s * W, hip - 2), at(7.8 * s * W, hip + 6), at(3.6 * s * W, hip + 6)], over=[lowc])
    if d["style"] == "wild" and front:          # a pen in the pocket
        p.box(0x3050c0, *at(3 * s + 1, sho + 5), max(1, 1.4 * k), 3 * k)
    if not behind and hr[1] < -26:
        racket()
    # the head
    hx, hy = at(lean * 1.6, head)
    r = 8.2 * k
    h, hd, hl2 = d["hair"], cv(d["hair"], INK, .3), cv(d["hair"], 0xffffff, .35)
    st = d["style"]
    if st == "tail":
        p.line(h, [(hx - s * 5 * k, hy - 4 * k), (hx - s * 12 * k, hy - 1 * k), (hx - s * 11 * k, hy + 7 * k)], 5.4 * k, 2.4 * k)
    if st == "puffs":
        for q in (-1, 1):
            p.ball(h, hx + q * 7.4 * k, hy - 6.4 * k, 5 * k)
    if st == "bun":
        p.ball(h, hx, hy - 9.6 * k, 4 * k, 3.6 * k)
    if st == "wild":
        for q in range(7):
            a = math.pi + q * math.pi / 6
            p.poly(h, [(hx + r * .8 * math.cos(a - .3), hy + r * .8 * math.sin(a - .3)), (hx + r * 1.6 * math.cos(a), hy + r * 1.45 * math.sin(a)), (hx + r * .8 * math.cos(a + .3), hy + r * .8 * math.sin(a + .3))])
    if cat:
        for q in (-1, 1):
            p.poly(h, [(hx + q * 1.4 * k, hy - 6 * k), (hx + q * 7.4 * k, hy - 14 * k), (hx + q * 8 * k, hy - 2 * k)])
            if front:
                p.poly(0xf0a0b0, [(hx + q * 3.8 * k, hy - 7 * k), (hx + q * 6.4 * k, hy - 11 * k), (hx + q * 6.8 * k, hy - 6 * k)], over=[h])
    p.ball(skin, hx, hy, r, r * .96)
    if front:
        p.ball(dark, hx, hy + r * .62, r * .8, r * .34, over=[skin])
        p.ball(skin, hx, hy + r * .42, r * .86, r * .4, over=[skin, dark])
    if not cat:
        if not front:
            if st == "bald":
                p.ball(h, hx, hy + 2.4 * k, r * 1.02, r * .62)
                p.ball(skin, hx, hy - 1.6 * k, r * .86, r * .82)
                p.ball(0xffffff, hx - 2.4 * k, hy - 5 * k, 2 * k, 1.2 * k)
            else:
                p.ball(h, hx, hy - .4 * k, r * 1.05, r * .98)
                p.ball(hd, hx + 1 * k, hy + 3.4 * k, r * .86, r * .5, over=[h])
                p.ball(hl2, hx - 2.4 * k, hy - 4 * k, 2.8 * k, 1.4 * k, over=[h])
                if st == "bob":
                    p.box(h, hx - 8.6 * k, hy, 17.2 * k, 7 * k)
        elif st == "bald":
            for q in (-1, 1):
                p.ball(h, hx + q * 7.8 * k, hy + 1.6 * k, 2 * k, 3.6 * k)
            p.ball(0xffffff, hx - 2.4 * k, hy - 5 * k, 2 * k, 1.2 * k)
        else:
            p.ball(h, hx, hy - 4.6 * k, r * 1.05, r * .62)
            p.ball(skin, hx + (2.4 if st == "tail" else 0) * k, hy - .4 * k, r * .8, r * .5, over=[h])
            p.ball(hl2, hx - 2.4 * k, hy - 7 * k, 2.8 * k, 1.1 * k, over=[h])
            if st == "bob":
                for q in (-1, 1):
                    p.box(h, hx + (q * 7.6 - 1.4) * k, hy - 4 * k, 3 * k, 10 * k)
    if st == "flat":                            # a band round it
        p.box(0xffffff, hx - r, hy - 4 * k, 2 * r, max(2 * k, 1))
    if st == "puffs":
        p.box(0xf8d040, hx - r, hy - 4 * k, 2 * r, max(1.8 * k, 1))
    if st == "tail" and front:
        p.box(0xe83868, hx - r + 1, hy - 5 * k, 2 * r - 2, max(1.8 * k, 1))
    if st == "bob":
        p.poly(0xffffff, [(hx - 9 * k, hy - 4 * k), (hx - 5 * k, hy - 9 * k), (hx + 5 * k, hy - 9 * k), (hx + 9 * k, hy - 4 * k)])
        if front:
            p.line(0x40c0a8, [(hx - 10.4 * k, hy - 3.6 * k), (hx + 10.4 * k, hy - 3.6 * k)], 2.2 * k)
    if front:
        glad, sad = pose in (15, 16), pose == 17
        for q in (-1, 1):
            ex, ey = hx + q * 3.2 * k, hy + .6 * k
            if cat:
                p.ball(0xf0e850, ex, ey, 2.3 * k, (.9 if sad else 2.1) * k)
                p.box(INK, ex - .5, ey - 1.4 * k, 1, max(2.8 * k, 1))
            elif glad:
                p.line(INK, [(ex - 1.6 * k, ey + .6 * k), (ex, ey - .9 * k), (ex + 1.6 * k, ey + .6 * k)], 1)
            else:
                p.box(INK, ex - .8 * k, ey - 1.2 * k, max(1.7 * k, 1), max(2.7 * k, 2))
            if st in ("wild", "bun"):
                yy, xx = np.mgrid[0:m, 0:n]
                rr = np.hypot(xx + .5 - ex, yy + .5 - ey)
                p.a[(rr < 3.3 * k) & (rr > 2.3 * k)] = rgb(0x484058 if st == "wild" else 0xd8a030) + (255,)
        if cat:
            p.ball(0xf0a0b0, hx, hy + 3.2 * k, 1.2 * k, .9 * k)
            for q in (-1, 1):
                p.line(0xc8c8d8, [(hx + q * 4 * k, hy + 4 * k), (hx + q * 9 * k, hy + 3 * k)], .8)
        elif glad:
            p.poly(0x902838, [(hx - 2.8 * k, hy + 3.4 * k), (hx + 2.8 * k, hy + 3.4 * k), (hx, hy + 6.4 * k)])
        else:
            p.line(0xa04848, [(hx - 1.8 * k, hy + (5.4 if sad else 4.4) * k), (hx, hy + (4.2 if sad else 5) * k), (hx + 1.8 * k, hy + (5.4 if sad else 4.4) * k)], 1)
        if st == "bald":                        # a moustache of the old school
            p.line(h, [(hx - 4 * k, hy + 4.4 * k), (hx, hy + 3 * k), (hx + 4 * k, hy + 4.4 * k)], 2 * k)
    # the near arms, and the racket if it is in front
    if not behind and hr[1] >= -26:
        racket()
    if pose in (9, 10, 11):
        limb(skin, (-7 * W + lean, sho + 3), hl, -1, 3.6)
    limb(topd, (7.4 * W + lean, sho + 2.6), (7.4 * W + lean + (hr[0] - 7.4 * W) * .3, sho + 2.6 + (hr[1] - sho) * .3), 0, 4.6)
    limb(skin, (7.4 * W + lean + (hr[0] - 7.4 * W) * .3, sho + 3 + (hr[1] - sho) * .3), hr, 1.4, 3.5)
    p.ball(skin, *at(*hr), 2.2 * k)
    p.outline(INK)
    return p


def face(w):
    """a portrait, 40 x 40"""
    d, k = WHO[w], 1.5
    a = player(w, True, 0, k, (120, 120)).a
    y = max(0, int(117.5 + (-35.9 * d["tall"] - 14) * k))
    a = a[y:y + 38, 41:79]
    p = Pen(40, 40)
    ramp(p, 0, 0, 40, 40, between(cv(d["top"], 0x3858b0, .6), cv(d["low"], 0xffffff, .4), 6))
    q = p.a[1:39, 1:39]
    q[a[:, :, 3] > 0] = a[a[:, :, 3] > 0]
    p.a[0, :] = p.a[-1, :] = p.a[:, 0] = p.a[:, -1] = rgb(INK) + (255,)
    return p


# ---- the courts ----
def court(c):
    p = Pen(SW, SH)
    out, inn, line = ((0x50a040, 0x68b84c, 0xffffff), (0xc86038, 0xd87848, 0xfff4e8), (0x207868, 0x3878c8, 0xffffff), (0x483068, 0x6844a0, 0x70f0ff), (0xb08050, 0xc89864, 0xffffff))[c]
    rs = np.random.RandomState(40 + c)
    # what is beyond it, down to the back wall at 60
    if c == 0:
        ramp(p, 0, 0, SW, 40, between(0x68b8f8, 0xd8f4ff, 6))
        for x in range(-10, SW + 20, 13):
            r = 11 + rs.randint(7)
            p.ball(0x2c7038, x, 32, r, r * 1.1)
            p.ball(0x48943c, x - 3, 28, r * .6, r * .6)
        p.box(0xf8f0e0, 118, 6, 148, 34)        # the pavilion
        p.poly(0x386840, [(110, 9), (138, -8), (246, -8), (274, 9)])
        for x in range(124, 262, 18):
            p.box(0x587890, x, 14, 11, 13)
            p.box(0x90b8c8, x, 14, 11, 4)
    elif c == 1:
        ramp(p, 0, 0, SW, 40, between(0xf8b070, 0xfff0c8, 6))
        p.ball(0xffffe0, 300, 16, 11)
        for x, h in ((20, 26), (52, 34), (90, 22), (240, 30), (330, 36), (366, 24)):       # cypresses
            p.ball(0x386048, x, 40, 6, h)
            p.ball(0x588858, x - 2, 38, 2.4, h * .8)
        p.poly(0xe0a070, [(130, 40), (130, 18), (160, 8), (190, 18), (190, 40)])
        p.poly(0xb85840, [(126, 20), (160, 5), (194, 20), (190, 22), (160, 10), (130, 22)])
    elif c == 2:
        ramp(p, 0, 0, SW, 42, between(0x181838, 0x303868, 5))
        for x in range(12, SW, 36):
            p.box(0xf8f8ff, x, 4, 14, 3)
            p.box(0x8890c8, x, 7, 14, 1)
    elif c == 3:
        ramp(p, 0, 0, SW, 42, between(0x100830, 0x702878, 7))
        for _ in range(60):
            p.put(0xffffff, (rs.randint(SW), rs.randint(26)))
        x = 0
        while x < SW:
            w, h = 14 + rs.randint(22), 12 + rs.randint(28)
            p.box(0x181030, x, 42 - h, w, h)
            for yy in range(44 - h, 40, 4):
                for xx in range(x + 2, x + w - 2, 4):
                    if rs.rand() < .4:
                        p.box((0xf8d060, 0x70f0ff, 0xff80c0)[rs.randint(3)], xx, yy, 2, 2)
            x += w + 1
    else:
        ramp(p, 0, 0, SW, 24, between(0x58c0f0, 0xe0f8ff, 5))
        ramp(p, 0, 24, SW, 42, between(0x2080b8, 0x50b8d0, 4))
        p.a[24, ::3, :3] = rgb(0xffffff)
        yy, xx = np.mgrid[0:SH, 0:SW]
        r = np.hypot(xx - 322, yy - 14)          # a big wheel, along the coast
        p.a[(r < 14) & (r > 12.4)] = rgb(0xe84878) + (255,)
        for a in range(8):
            b = a * math.pi / 4
            p.line(0xf8f8ff, [(322, 14), (322 + 12 * math.cos(b), 14 + 12 * math.sin(b))], .9)
            p.ball((0xf8d040, 0x50b0f0)[a % 2], 322 + 13 * math.cos(b), 14 + 13 * math.sin(b), 1.8)
        p.poly(0x604878, [(300, 42), (322, 14), (344, 42), (340, 42), (322, 20), (304, 42)])
    # stands, where the crowd sits (game.h puts it there), and the wall
    st = ((0x386840, 0x2c5434), (0x88583c, 0x684030), (0x283060, 0x202450), (0x281848, 0x201038), (0x4878a0, 0x386088))[c]
    p.box(st[0], 0, 38, SW, 12)
    p.box(st[1], 0, 44, SW, 1), p.box(st[1], 0, 49, SW, 1)
    wall = (0x1c5030, 0x205848, 0x184898, 0x301858, 0xf0f0f0)[c]
    p.box(wall, 0, 50, SW, 12)
    p.box(cv(wall, 0xffffff, .25), 0, 50, SW, 1)
    p.box(cv(wall, INK, .4), 0, 60, SW, 2)
    # the floor
    ys, xs = np.mgrid[62:SH, 0:SW]
    s = (ys + .5 + 103) / 908
    gy, gx = (260702 - 65536 / s) / 57, (xs + .5 - 192) / s
    inside = (np.abs(gx) < 560) & (np.abs(gy) < 1189 + 20)
    base = np.where(inside[..., None], rgb(inn), rgb(out)).astype(float)
    if c == 0:                                  # mown in stripes, and worn at the ends
        st2 = (np.floor((gx + 5000) / 137) % 2).astype(bool)
        base[st2] = base[st2] * .93
        worn = (np.abs(np.abs(gy) - 1240) < 70) & (np.abs(gx) < 330) & (rs.rand(*gx.shape) < .55)
        base[worn] = rgb(0xb8a868)
    elif c == 1:
        base *= (1 + .05 * np.sin(gx / 90 + gy / 60 + np.sin(gy / 130) * 2))[..., None]
        m = rs.rand(*gx.shape) < .05
        base[m] *= .9
    elif c == 4:                                # planks
        k = np.floor((gy + 9000) / 74)
        base *= (1 + .07 * (((k * 7) % 5) - 2) / 2)[..., None]
        edge = np.floor((gy + 9000) / 74) != np.floor((gy + 9000 + 7 / s * .28) / 74)
        base[edge] *= .8
        nail = edge & (np.abs((gx + k * 170) % 400) < 8)
        base[nail] *= .6
    elif c == 3:
        base *= (1 + .10 * ((np.floor(gx / 150) + np.floor(gy / 150)) % 2))[..., None]
    else:
        base *= (.98 + .04 * (BAYER[ys % 4, xs % 4] > .5))[..., None]
    fade = np.clip((ys - 62) / 178, 0, 1)       # lighter as it comes to us
    base = base * (.90 + .13 * np.floor(fade * 6 + BAYER[ys % 4, xs % 4]) / 6)[..., None]

    def mark(on):
        base[on] = rgb(line)
    half = 1.25 / s / 2
    dy = (gy - np.roll(gy, 1, 0))
    dy[0] = dy[1]
    long_ = np.abs(gy) <= 1189 + dy
    for X in (412, 548):
        mark((np.abs(np.abs(gx) - X) < half + 1.4) & long_)
    mark((np.abs(gx) < half + 1.2) & (np.abs(gy) <= 640))
    for Y, X in ((1189, 548), (-1189, 548), (640, 412), (-640, 412)):
        mark((np.abs(gy - Y) < dy * .62) & (np.abs(gx) <= X + 3))
    mark((np.abs(gx) < half + 1.2) & (np.abs(np.abs(gy) - 1180) < 16))
    p.a[62:SH, :, :3] = np.clip(base, 0, 255).astype(np.uint8)
    p.a[62:SH, :, 3] = 255
    # the umpire's chair, by the net post
    x, y = seen(640, -20)
    p.line(INK, [(x - 5, y), (x - 3, y - 26)], 3), p.line(INK, [(x + 7, y), (x + 5, y - 26)], 3)
    p.line(0xf8f8ff, [(x - 5, y), (x - 3, y - 26)], 1.2), p.line(0xf8f8ff, [(x + 7, y), (x + 5, y - 26)], 1.2)
    for k in range(5, 26, 5):
        p.box(0xd8d8f0, x - 4, y - k, 10, 1)
    p.box(INK, x - 7, y - 28, 16, 4), p.box(0x4870c0, x - 6, y - 27, 14, 2)
    if c == 0:                                  # strawberries
        for q in (-1, 1):
            x, y = seen(q * 760, 420)
            p.ball(0x503020, x, y, 9, 4), p.ball(0xe8c890, x, y - 1, 8, 3)
            for i in range(5):
                p.ball(0xe83048, x - 5 + i * 2.6, y - 3 - i % 2 * 1.6, 1.9)
                p.put(0x50b040, (x - 5 + i * 2.6, y - 5 - i % 2 * 1.6))
    if c == 3:                                  # and the edge of the roof
        for q in (-1, 1):
            for gy2 in range(-1300, 1500, 230):
                x, y = seen(q * 820, gy2)
                p.box(0x70f0ff, x - 1, y - 9, 2, 9)
    return few(p, 200)


def net():
    """across the middle, with its posts: its foot is at line 27"""
    x0, _ = seen(-560, 0)
    x1, _ = seen(560, 0)
    w = int(x1 - x0) + 9
    p = Pen(w, 30)
    for x in range(4, w - 4):
        t = abs(x - w / 2) / (w / 2)
        top = 27 - round(20.6 + 3.2 * t * t)
        for y in range(top, 27):
            if y < top + 3:
                p.a[y, x] = rgb(0xffffff if y < top + 2 else 0xb8b8d0) + (255,)
            elif (x + y) % 3 == 0 or (x - y) % 3 == 0:
                p.a[y, x] = rgb(0x282840) + (255,)
        if abs(x - w // 2) < 1:
            p.a[top:27, x] = rgb(0xffffff) + (255,)
    for x in (1, w - 5):
        p.box(INK, x, 1, 4, 28), p.box(0x70c080, x + 1, 2, 2, 26), p.ball(0xf8d040, x + 2, 2, 2)
    return p


def fan(k, look):
    """one of the crowd: 10 x 12"""
    skin = (0xf4c8a0, 0x8c5838, 0xe0a878, 0xf0b898, 0xb87850, 0xf4d0b8)[k]
    hair = (0x603020, 0x201418, 0xe8b848, 0xe8e8f4, 0x301820, 0xc85830)[k]
    top = (0xe85858, 0xf8d040, 0x50b0e8, 0xf8f8f8, 0x70c870, 0xc080e0)[k]
    p = Pen(10, 12)
    p.ball(top, 5, 11.4, 4.4, 3.6)
    p.ball(hair, 5, 4.2, 3.6, 3.7)
    p.ball(skin, 5 + look * .9, 5.4, 2.7, 2.7)
    p.put(INK, (4 + look, 5), (6 + look, 5))
    return p


def ball(r):
    p = Pen(2 * r + 3, 2 * r + 3)
    c = r + 1.5
    p.ball(0xd8f040, c, c, r)
    p.ball(0xf8ffa0, c - r * .3, c - r * .35, r * .5, over=True)
    p.outline(INK)
    return p


def umpire(k):
    p = Pen(18, 22)
    p.poly(0x203868, [(3, 12), (15, 12), (17, 21), (1, 21)])
    p.poly(0xffffff, [(7, 12), (11, 12), (9, 17)])
    p.box(0xe84848, 8, 13, 2, 4)
    p.ball(0xe0a878, 9, 7.6, 4.6)
    p.poly(0xffffff, [(3, 5), (5, 1), (13, 1), (15, 5)])
    p.line(0x203868, [(2, 5), (16, 5)], 1.6)
    p.put(INK, (7, 7), (11, 7))
    if k:
        p.ball(0x902838, 9, 10.4, 1.7, 1.5)
    else:
        p.line(0x804030, [(7, 10), (11, 10)], 1)
    p.outline(INK)
    return p


def cup():
    p = Pen(40, 48)
    p.ball(0xf0b020, 6, 14, 6, 7), p.ball(0xf0b020, 34, 14, 6, 7)
    p.a[8:20, 3:9] = 0
    p.a[8:20, 31:37] = 0
    p.poly(0xf8c838, [(8, 4), (32, 4), (29, 22), (23, 29), (17, 29), (11, 22)])
    p.poly(0xfff0a0, [(11, 6), (15, 6), (15, 21), (13, 20)], over=True)
    p.poly(0xd08818, [(27, 5), (32, 4), (29, 22), (23, 29), (21, 29), (26, 20)], over=True)
    p.box(0xf8c838, 18, 28, 4, 9)
    p.box(0xd08818, 21, 28, 1, 9)
    p.box(0x704028, 11, 37, 18, 8), p.box(0x986040, 11, 37, 18, 2)
    p.ball(0xe83048, 20, 13, 4.4, 4.6)
    p.poly(0x48b048, [(16, 9), (20, 11), (24, 9), (21, 7), (19, 7)])
    p.outline(INK)
    return p


GLYPHS = {"N": [[(1, 13), (1, 1), (10, 13), (10, 1)]], "E": [[(9, 1), (1, 1), (1, 13), (9, 13)], [(1, 7), (7.4, 7)]], "W": [[(1, 1), (4, 13), (7, 5), (10, 13), (13, 1)]],
          "B": [[(1, 1), (1, 13), (7.6, 13), (9.8, 11), (9.8, 9), (7.6, 7), (1, 7)], [(1, 1), (7, 1), (9, 2.6), (9, 5.2), (7, 7)]], "L": [[(1, 1), (1, 13), (9, 13)]],
          "S": [[(10, 3), (8, 1), (3, 1), (1, 3), (1, 5.4), (3, 7), (8, 7), (10, 8.8), (10, 11), (8, 13), (3, 13), (1, 11)]], "P": [[(1, 13), (1, 1), (8, 1), (10, 3), (10, 6), (8, 8), (1, 8)]]}


def logo():
    """NEW BALLS, the A one of them, and PLEASE beneath"""
    w, h, z = 330, 88, 8
    p = Pen(w, h)

    def word(text, k, y0):
        wide = dict(W=14, L=9, E=9, A=13)
        total = sum(16 / k if c == " " and k < 2 else 8 if c == " " else wide.get(c, 11) + 3.4 for c in text) - 3.4
        x, out, at = (w / k - total) / 2, [], None
        for c in text:
            if c == " ":
                x += 8
                continue
            if c == "A" and k > 2:
                at = ((x + 6) * k, y0 + 7 * k)
            else:
                for st in GLYPHS.get(c, [[(1, 13), (5.5, 1), (10, 13)], [(3, 9), (8, 9)]]):
                    out.append([((x + a) * k, y0 + b * k) for a, b in st])
            x += wide.get(c, 11) + 3.4
        return out, at

    def strokes(lines, c, t, dx=0, dy=0):
        for pts in lines:
            def paint(d, pts=pts):
                v = [((a + dx) * z, (b + dy) * z) for a, b in pts]
                d.line(v, fill=255, width=int(t * z), joint="curve")
                for a, b in v:
                    d.ellipse([a - t * z / 2, b - t * z / 2, a + t * z / 2, b + t * z / 2], fill=255)
            p.shape(c, paint)
    a, at = word("NEW BALLS", 2.5, 8)
    b, _ = word("PLEASE", 1.7, 57)
    for d in range(4):
        strokes(a, INK, 12.4, 0, d), strokes(b, INK, 8.6, 0, d)
        p.ball(INK, at[0], at[1] + d, 20)
    strokes(a, 0x2860b8, 9, 0, 1.6)
    strokes(a, 0xffffff, 9)
    m = np.all(p.a[:, :, :3] == 255, 2)
    ys, xs = np.mgrid[0:h, 0:w]
    t = np.clip(np.floor((ys - 6) / 38 * 5 + BAYER[ys % 4, xs % 4]), 0, 5).astype(int)
    p.a[m, :3] = np.array([rgb(c) for c in between(0xffffff, 0x70c0ff, 6)], np.uint8)[t][m]
    strokes(b, 0xa83018, 5.6, 0, 1.4)
    strokes(b, 0xffb030, 5.6)
    strokes(b, 0xffe890, 1.6, -.6, -1.4)
    x, y = at
    p.ball(0xb8d020, x, y, 17.4), p.ball(0xdcf448, x - .8, y - 1.4, 15.8), p.ball(0xf8ffb0, x - 6, y - 7, 5.4, 4)
    for q in (-1, 1):                           # its seam
        p.line(0xffffff, [(x + q * (15.6 - 8.4 * math.cos(i * .31 - 1.24)), y + 17 * math.sin(i * .31 - 1.24)) for i in range(9)], 2, over=[0xb8d020, 0xdcf448, 0xf8ffb0])
    return p


def every():
    return [("NEAR", [player(w, False, k, .98).a for w in range(8) for k in range(N_POSES)]), ("FAR", [player(w, True, k, .64).a for w in range(8) for k in range(N_POSES)]),
            ("HERO", [player(w, True, k, .98).a for w in range(8) for k in (0, 1, 15, 16)]), ("FACE", [face(w).a for w in range(8)]), ("COURT", [court(c).a for c in range(5)]), ("NET", [net().a]),
            ("FAN", [fan(k, q).a for k in range(6) for q in (-1, 0, 1)]), ("BALL", [ball(r).a for r in (1, 2, 3, 4)]), ("UMPIRE", [umpire(0).a, umpire(1).a]), ("CUP", [cup().a]), ("LOGO", [logo().a]), ("FONT", font(True))]


def blob():
    return bundle(every())


if __name__ == "__main__":
    if sys.argv[1] == "--sheet":
        d = sys.argv[2]
        os.makedirs(d, exist_ok=True)
        for name, ps in every():
            if name == "FONT":
                continue
            cols = min({"NEAR": N_POSES, "FAR": N_POSES, "HERO": 8, "COURT": 2, "FAN": 9}.get(name, 8), len(ps))
            w, h = max(q.shape[1] for q in ps) + 2, max(q.shape[0] for q in ps) + 2
            im = Image.new("RGB", (cols * w, -(-len(ps) // cols) * h), (90, 160, 90))
            for i, q in enumerate(ps):
                a = Image.fromarray(q, "RGBA")
                im.paste(a, (i % cols * w, i // cols * h), a)
            k = 2 if w > 60 or name == "FAR" else 4
            im.resize((im.width * k, im.height * k), Image.NEAREST).save("%s/%s.png" % (d, name))
    else:
        data, names = blob()
        open(sys.argv[1], "wb").write(data)
        if len(sys.argv) > 2:
            open(sys.argv[2], "w").write("/* Made by apps/tennis/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % n for n in names) + ", POSES = %d, P_COUNT = %d };\n" % (N_POSES, struct.unpack(">I", data[:4])[0]))
        print("tennis art: %d KB" % (len(data) // 1024))
