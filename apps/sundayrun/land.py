"""What stands beside the road in The Sunday Run (original): houses and the like
are solids, photographed as the cars are; trees and bushes are heaps of round
leaves with the light on them; the far hills are drawn across."""
import math

import numpy as np

from cars import PAINT, PAINT2, CHROME, DARK, GLASS, LAMP, WHITE, cyl, ell, photo, rbox, smin, stick, V

STONE, ROOF, WALL, WOOD, BRICK, GOLD, LEAF, ROPE, LIT = range(20, 29)
MORE = {
    STONE: ((.50, .47, .46), .02, 8, 0), ROOF: ((.80, .33, .16), .03, 10, 0), WALL: ((.95, .92, .84), .02, 8, 0), WOOD: ((.42, .26, .16), .03, 10, 0),
    BRICK: ((.62, .30, .24), .02, 8, 0), GOLD: ((.95, .72, .2), .3, 60, .1), LEAF: ((.24, .46, .2), .02, 6, 0), ROPE: ((.85, .8, .65), 0, 6, 0), LIT: ((1.0, .82, .42), 0, 9, .9),
    CHROME: ((.62, .66, .74), .5, 60, 0), DARK: ((.10, .09, .12), .04, 10, 0),
}


def shrink(f, k, turn=0.0, up=0.0):            # as big as it is, seen as a model on a table
    c, s = math.cos(turn), math.sin(turn)

    def g(p, lean=0):
        q = p * k
        q = np.stack([c * q[..., 0] - s * q[..., 2], q[..., 1] + up, s * q[..., 0] + c * q[..., 2]], -1)
        return [(m, v / k) for m, v in f(q)]
    return g


def gable(p, w, y0, h, d, c=(0, 0)):            # a roof with its ridge along x
    a = math.atan2(h, d)
    z = np.abs(p[..., 2] - c[1])
    v = (p[..., 1] - y0 - h) * math.cos(a) + z * math.sin(a)
    return np.maximum(np.maximum(v, np.abs(p[..., 0] - c[0]) - w), y0 - p[..., 1])


def crowstep(p, x, y0, h, d, t=.28):            # the stepped gable ends of old Fife
    z = np.floor(np.abs(p[..., 2]) / .55) * .55
    top = y0 + h * (1 - z / d) + .28
    return np.maximum(np.maximum((p[..., 1] - top) * .5, np.abs(p[..., 0] - x) - t), np.maximum(np.abs(p[..., 2]) - d - .1, -p[..., 1]))


def cottage(wall=WALL, roof=ROOF, two=False):
    H = 5.0 if two else 2.9

    def f(p):
        o = []
        d = lambda m, v: o.append((m, v))
        d(wall, rbox(p, (0, H / 2, 0), (4.6, H / 2, 2.9), .05))
        r = gable(p, 4.5, H - .1, 2.9, 3.25)
        d(roof, r - .05 * np.abs(np.sin(p[..., 0] * 7)) - .04 * np.abs(np.sin(p[..., 1] * 6)))
        d(wall if two else STONE, np.minimum(crowstep(p, 4.6, H, 2.9, 2.9), crowstep(p, -4.6, H, 2.9, 2.9)))
        for x in (-4.3, 4.3):
            d(STONE, rbox(p, (x, H + 3.3, 0), (.5, .9, .6), .05))
            d(ROOF, cyl(p, (x - .1, H + 4.4, 0), .2, .35, 1))
        for y in ((1.6, 4.0) if two else (1.6,)):
            for x in (-3, 3) if y < 2 else (-3, 0, 3):
                d(STONE, rbox(p, (x, y, -2.93), (.72, .88, .06), .02))
                d(DARK if (x + y) % 2 else LIT, rbox(p, (x, y, -2.97), (.52, .7, .08), .02))
                d(WHITE, np.minimum(rbox(p, (x, y, -3.03), (.04, .7, .06), .01), rbox(p, (x, y, -3.03), (.52, .04, .06), .01)))
        d(PAINT, rbox(p, (0, 1.05, -2.95), (.55, 1.05, .08), .02))
        d(STONE, rbox(p, (0, .08, -3.3), (.9, .1, .5), .03))
        return o
    return f


def lighthouse(p):
    o = []
    d = lambda m, v: o.append((m, v))
    y = p[..., 1]
    r = 2.1 - y * .055
    t = np.maximum(np.maximum(np.hypot(p[..., 0], p[..., 2]) - r, y - 17), -y) * .95
    d(WALL, t)
    d(PAINT, np.maximum(np.maximum(np.hypot(p[..., 0], p[..., 2]) - r - .04, np.abs(y - 11) - 1.7), 0) * .95 + np.maximum(np.hypot(p[..., 0], p[..., 2]) - r - .04, np.abs(y - 11) - 1.7).clip(None, 0))
    d(DARK, cyl(p, (0, 17.1, 0), 2.0, .18, 1))
    d(DARK, np.maximum(np.abs(np.hypot(p[..., 0], p[..., 2]) - 1.9) - .05, np.minimum(np.abs(y - 18.1) - .06, np.maximum(np.abs(np.sin(np.arctan2(p[..., 0], p[..., 2]) * 7)) * .4 - .07, np.abs(y - 17.6) - .5))) * .6)
    d(LIT, cyl(p, (0, 18.5, 0), 1.05, 1.3, 1))
    d(DARK, np.minimum(*[stick(p, (a * 1.07, 17.2, -.3), (a * 1.07, 19.8, -.3), .07) for a in (-1, 1)]))
    d(DARK, stick(p, (0, 17.2, -1.1), (0, 19.8, -1.1), .07))
    d(PAINT, np.maximum(ell(p, (0, 19.7, 0), (1.4, 1.2, 1.4)), 19.7 - y))
    d(DARK, stick(p, (0, 20.8, 0), (0, 21.7, 0), .07))
    for h in (3, 7.5, 14):
        d(DARK, rbox(p, (0, h, -r.mean() if False else -(2.1 - h * .055)), (.3, .5, .12), .05))
    d(PAINT, rbox(p, (0, 1.0, -2.05), (.5, 1.0, .1), .05))
    d(WALL, rbox(p, (4.0, 1.4, .3), (2.2, 1.4, 1.5), .05))
    d(ROOF, gable(p, 2.3, 2.8, 1.3, 1.7, (4.0, .3)))
    return o


def phonebox(p):
    o = []
    d = lambda m, v: o.append((m, v))
    d(PAINT, np.maximum(rbox(p, (0, 1.2, 0), (.46, 1.2, .46), .03), -rbox(p, (0, 1.22, 0), (.34, .86, .6), .02)))
    d(PAINT, np.minimum(rbox(p, (0, 2.34, 0), (.52, .09, .52), .04), ell(p, (0, 2.4, 0), (.44, .18, .44))))
    d(WHITE, rbox(p, (0, 2.22, -.47), (.34, .07, .03), .01))
    d(LIT, rbox(p, (0, 1.22, 0), (.33, .85, .30), .02))
    for x in (-.12, .12):
        d(PAINT, rbox(p, (x, 1.22, -.40), (.02, .86, .03), .005))
    for k in range(7):
        d(PAINT, rbox(p, (0, .5 + k * .24, -.40), (.34, .018, .03), .005))
    d(DARK, rbox(p, (0, .05, 0), (.5, .06, .5), .02))
    return o


def boat(p):
    o = []
    d = lambda m, v: o.append((m, v))
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    wide = 1.35 * np.sqrt(np.clip(1 - (x / 4.3) ** 2, 0, 1)) + .05
    hull = np.maximum(np.maximum(np.abs(z) - wide * np.clip(.55 + y * .5, .2, 1.1), y - 1.1 - .035 * x * x), np.maximum(np.abs(x) - 4.2, -.2 - y)) * .6
    d(PAINT, hull)
    d(WHITE, np.maximum(hull - .05, np.abs(y - .95 - .035 * x * x) - .09))
    d(PAINT2, rbox(p, (1.2, 1.9, 0), (.8, .85, .7), .08))
    d(DARK, rbox(p, (1.2, 2.2, -.66), (.55, .25, .1), .03))
    d(WOOD, np.minimum(stick(p, (-1.2, 1, 0), (-1.2, 5.4, 0), .07), stick(p, (-1.2, 1.8, 0), (-3.7, 3.4, 0), .05)))
    d(ROPE, np.minimum(stick(p, (-1.2, 5.3, 0), (-4.1, 1.6, 0), .025), stick(p, (-1.2, 5.3, 0), (4.1, 1.6, 0), .025)))
    d(ROOF, np.minimum(ell(p, (-2.4, 1.35, -.8), (.3, .3, .3)), ell(p, (-1.7, 1.3, -.95), (.28, .28, .28))))
    return o


def sheep(p):
    o = []
    d = lambda m, v: o.append((m, v))
    b = ell(p, (0, .72, 0), (.62, .38, .34)) - .035 * np.sin(p[..., 0] * 23) * np.sin(p[..., 1] * 21) * np.sin(p[..., 2] * 23)
    d(WHITE, smin(b * .8, ell(p, (-.55, .98, 0), (.16, .13, .15)), .05))
    d(DARK, ell(p, (-.72, .9, -.04), (.15, .17, .11)))
    d(DARK, np.minimum(stick(p, (-.6, 1.02, -.16), (-.52, .97, -.24), .035), stick(p, (-.6, 1.02, .12), (-.52, .97, .2), .035)))
    for x in (-.35, .35):
        for z in (-.16, .16):
            d(DARK, stick(p, (x, .5, z), (x, .02, z), .05))
    return o


def wall(p):
    o = []
    y, x = p[..., 1], p[..., 0]
    row = np.floor(y / .34)
    sx = (x + row * .37) / .62
    gap = np.minimum(np.abs(sx - np.round(sx)) * .62, np.abs(y / .34 - np.round(y / .34)) * .34)
    o.append((STONE, np.maximum(rbox(p, (0, .55, 0), (4.0, .55, .3), .04), .0 - y) + np.clip(.05 - gap, 0, .05) * 1.2))
    o.append((STONE, rbox(p, (0, 1.16, 0), (4.0, .10, .36), .06) + .04 * np.sin(x * 9)))
    return o


def stone(p):
    b = rbox(p, (0, 1.7, 0), (.62, 1.8, .34), .22) + .09 * np.sin(p[..., 1] * 2.1 + p[..., 0] * 1.3) + .05 * np.sin(p[..., 0] * 5 + 1)
    return [(STONE, b * .8), (LEAF, ell(p, (0, .05, 0), (1.2, .25, .9)))]


SOLID = {   # name: what, metres across, metres high, paint, second paint, dots across, turned
    "COTTAGE": (cottage(), 12.4, 8.6, (.15, .38, .62), None, 168, .42),
    "COTTAGE2": (cottage(two=True), 12.4, 10.8, (.72, .14, .12), None, 168, -.38),
    "COTTAGE3": (cottage(STONE, DARK), 12.4, 8.6, (.12, .42, .30), None, 168, -.45),
    "LIGHTHOUSE": (lighthouse, 11.0, 22.3, (.82, .10, .10), None, 124, .1),
    "PHONE": (phonebox, 1.3, 2.75, (.80, .05, .06), None, 42, .3),
    "BOAT": (boat, 9.4, 6.0, (.10, .30, .62), (.95, .9, .8), 110, .15),
    "BOAT2": (boat, 9.4, 6.0, (.78, .16, .10), (.95, .9, .8), 110, -.2),
    "SHEEP": (sheep, 1.9, 1.35, (1, 1, 1), None, 54, .3),
    "WALL": (wall, 7.6, 1.5, (1, 1, 1), None, 130, 0),
    "STONE": (stone, 2.8, 3.7, (1, 1, 1), None, 54, .35),
}


def solid(name):
    f, wide, high, a, b, w, turn = SOLID[name]
    k = wide / 2.4
    h = int(w * high / wide + .5)
    return photo(shrink(f, k, turn), a, b, w, h, 0, 0, 2.4, more=MORE, aa=3, y0=-.62 - .05 * 1)


# ---- leaves ----
def heap(w, h, balls, tones, seed, rough=.5, trunk=None, size=2.2):
    """round heaps of leaves: balls of (x, y, r); tones from dark to light"""
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    best = np.full((h, w), -1e9, np.float32)
    tone = np.zeros((h, w), np.float32)
    im = np.zeros((h, w, 3), np.float32)
    a = np.zeros((h, w), bool)
    if trunk:
        for (x0, y0, r0, x1, y1, r1), c in trunk:
            for t in np.linspace(0, 1, 80):
                x, y, r = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r0 + (r1 - r0) * t
                m = (np.abs(yy - y) < 1.2) & (np.abs(xx - x) < r)
                im[m] = (np.array(c) * (1.15 - .6 * np.clip((xx[m] - x) / r * .5 + .5, 0, 1))[:, None])
                a |= m
    for bx, by, br in balls:                    # every ball is many leaves
        n = int(br * br * 1.5 / (size * size) * 3)
        for _ in range(n):
            q, d = rng.uniform(0, math.tau), br * math.sqrt(rng.uniform(0, 1))
            x, y = bx + d * math.cos(q), by + d * math.sin(q) * .92
            nx, ny = (x - bx) / br, (y - by) / br
            nz = math.sqrt(max(0, 1 - nx * nx - ny * ny))
            lit = -.50 * nx - .72 * ny + .35 * nz + rng.normal(0, .17 * rough * 2)
            s = size * rng.uniform(.6, 1.25)
            m = ((xx - x) / s) ** 2 + ((yy - y) / (s * .8)) ** 2 < 1
            z = br * nz + by * .2 + rng.uniform(0, 4)
            m &= z > best
            best[m] = z
            tone[m] = lit
            a |= m
    leaf = best > -1e8
    k = np.clip(((tone + .75) / 1.75 * len(tones)).astype(int), 0, len(tones) - 1)
    pal = np.array([[c >> 16 & 255, c >> 8 & 255, c & 255] for c in tones], np.float32) / 255
    im[leaf] = pal[k][leaf]
    return np.clip(im, 0, 1), a


GREEN = [0x14302c, 0x1c4632, 0x2a6034, 0x44802f, 0x6ea233, 0xa6c448, 0xd8de74]
PINE = [0x0e2630, 0x143a38, 0x1d5040, 0x2e6a44, 0x4a8848, 0x78a850]
AUTUMN = [0x46201e, 0x702a1c, 0xa23c1a, 0xd05a1c, 0xee8a2c, 0xfcc04c]
GORSE = [0x1c3a24, 0x2c5628, 0x4a7428, 0xc89a10, 0xf2c41c, 0xffe65a]
PINK = [0x5a2648, 0x8a3a62, 0xbe5a82, 0xe486a0, 0xf8b4c0, 0xffdcdc]
BARK = (.36, .25, .20)


def tree(w, h, tones, seed, lean=0):
    rng = np.random.default_rng(seed)
    cx, top = w / 2, h * .36
    balls = [(cx + rng.uniform(-.28, .28) * w, top + rng.uniform(-.17, .22) * h, w * rng.uniform(.17, .25)) for _ in range(9)] + [(cx, top, w * .28)]
    balls = [(x, max(y, r + 1), r) for x, y, r in balls]
    balls = [(min(max(x, r + 1), w - r - 1), y, r) for x, y, r in balls]
    t = [((cx, h, w * .055, cx + lean, h * .45, w * .03), BARK), ((cx, h * .66, w * .03, cx - w * .2, h * .42, w * .014), BARK), ((cx, h * .62, w * .03, cx + w * .2, h * .40, w * .014), BARK)]
    return heap(w, h, sorted(balls, key=lambda b: b[1]), tones, seed, trunk=t)


def pine(w, h, seed):
    balls = []
    for i in range(9):
        t = i / 8
        r = w * (.08 + .30 * t)
        y = h * (.07 + .76 * t)
        for k in (-1, 1, 0):
            balls.append((w / 2 + k * r * .5, y + abs(k) * h * .02, r * .55))
    return heap(w, h, balls, PINE, seed, trunk=[((w / 2, h, w * .05, w / 2, h * .1, w * .02), BARK)], size=2.0)


def bush(w, h, tones, seed, n=7):
    rng = np.random.default_rng(seed)
    balls = [(w * (i + .5) / n * .8 + w * .1, h - h * rng.uniform(.28, .46), h * rng.uniform(.38, .5)) for i in range(n)]
    balls = [(min(max(x, r + 1), w - r - 1), max(y, r + 1), r) for x, y, r in balls]
    return heap(w, h, balls, tones, seed, size=1.9)


LEAVES = {  # name: picture, metres across
    "TREE": (lambda: tree(104, 120, GREEN, 3), 8.4), "TREE2": (lambda: tree(112, 110, GREEN, 8, 4), 8.8), "AUTUMN": (lambda: tree(104, 116, AUTUMN, 5), 8.2), "BLOSSOM": (lambda: tree(100, 104, PINK, 6), 7.2),
    "PINE": (lambda: pine(72, 138, 4), 6.0), "GORSE": (lambda: bush(84, 40, GORSE, 7), 4.6), "BUSH": (lambda: bush(80, 38, GREEN, 9), 4.2),
}


# ---- far away, and joined at the ends ----
def line(w, parts, seed):
    rng = np.random.default_rng(seed)
    x = np.arange(w) / w * math.tau
    y = np.zeros(w)
    for k, a in parts:
        y += a * np.sin(x * k + rng.uniform(0, math.tau))
    return y


def peak(w, at, wide, high, p=1.5):
    x = np.abs((np.arange(w) - at + w / 2) % w - w / 2) / wide
    return high * np.clip(1 - x, 0, 1) ** p


def hills(w=960, h=64, tones=(0x5a7fa6, 0x6f93b4, 0x4d7196, 0x86a8c2), seed=2, peaks=((250, 120, 34), (345, 110, 30), (700, 260, 15))):
    top = h - 14 - line(w, ((3, 3), (7, 2), (13, 1.2), (29, .8), (61, .5)), seed) - sum(peak(w, *p) for p in peaks)
    im = np.zeros((h, w, 3), np.float32)
    yy = np.arange(h)[:, None]
    a = yy >= top[None]
    slope = np.gradient(np.convolve(np.tile(top, 3), np.ones(7) / 7, "same")[w:2 * w])
    rng = np.random.default_rng(seed)
    grain = np.repeat(rng.uniform(-1, 1, (h, w // 3 + 1)), 3, 1)[:, :w]
    v = -slope[None] * 1.6 + (yy - top[None]) * -.03 + .5 + grain * .25
    k = np.clip((v * 4).astype(int), 0, 3)
    order = [2, 0, 1, 3]
    pal = np.array([[tones[o] >> 16 & 255, tones[o] >> 8 & 255, tones[o] & 255] for o in order], np.float32) / 255
    im[:] = pal[k]
    return im, a


def clouds(w=960, h=100, seed=4):
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    best = np.zeros((h, w), np.float32) - 9
    tone = np.zeros((h, w), np.float32)
    for c in range(11):
        cx, base, wide = (c + rng.uniform(.1, .9)) * w / 11, rng.uniform(.35, .96) * h, rng.uniform(34, 92)
        for i in range(int(wide / 2.6)):
            q = rng.uniform(-1, 1)
            r = (1 - q * q) * rng.uniform(.10, .27) * wide + 2.5
            x, y = cx + q * wide, base - r * .55 - rng.uniform(0, 1) * (1 - q * q) * wide * .13
            dx = (xx - x + w / 2) % w - w / 2
            dy = (yy - y) * 1.25
            d = dx * dx + dy * dy
            m = (d < r * r) & (yy < base)
            z = np.sqrt(np.clip(r * r - d, 0, None)) + y * .05
            m &= z > best
            best[m] = z[m]
            tone[m] = (-.45 * dx[m] - .85 * dy[m]) / r + (base - yy[m]) / (wide * .5) * .5 - .15
    a = best > -8
    steps = [0x8ea2cc, 0xaab8dc, 0xc6cfe8, 0xe0e4f2, 0xf4f4fa, 0xffffff]
    bay = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .5
    k = np.clip(((tone + .8) / 1.8 * 6 + bay[np.arange(h)[:, None] % 4, np.arange(w)[None] % 4] * .7).astype(int), 0, 5)
    pal = np.array([[c >> 16 & 255, c >> 8 & 255, c & 255] for c in steps], np.float32) / 255
    return pal[k], a


def city(w=960, h=96, seed=3):
    rng = np.random.default_rng(seed)
    im = np.zeros((h, w, 3), np.float32)
    a = np.zeros((h, w), bool)
    for layer, (c, lo, hi) in enumerate((((.16, .12, .34), 34, 90), ((.10, .07, .24), 16, 62))):
        x = 0
        while x < w:
            b = int(rng.integers(9, 30))
            t = h - int(rng.uniform(lo, hi) * (1 - .55 * abs((x / w * 2) % 1 - .5)))
            e = min(x + b, w)
            im[t:, x:e] = np.array(c) * rng.uniform(.8, 1.3)
            a[t:, x:e] = True
            im[t:, x:x + 1] *= 1.5
            hue = [(1, .78, .36), (.45, .85, 1), (1, .45, .75)][int(rng.integers(0, 3))]
            for yy in range(t + 3, h, 3):
                for xx in range(x + 2, e - 2, 3):
                    if rng.uniform() < (.30 if layer else .22):
                        im[yy, xx] = np.array(hue) * (1 if layer else .6)
            if rng.uniform() < .3:
                m = int(rng.integers(3, 12))
                im[t - m:t, x + b // 2 if x + b // 2 < w else w - 1] = c
                a[t - m:t, min(x + b // 2, w - 1)] = True
                im[t - m, min(x + b // 2, w - 1)] = (1, .2, .2)
            x += b + int(rng.integers(0, 4))
    return im, a


def bridge(w=960, h=70):                        # three great diamonds of red steel, over a firth
    from PIL import Image, ImageDraw
    z = 4
    im = Image.new("RGBA", (w * z, h * z))
    d = ImageDraw.Draw(im)
    red, dim = (178, 62, 46, 255), (132, 44, 42, 255)
    deck, foot = h - 22, h - 1
    L = lambda a, b, c, t: d.line([(a[0] * z, a[1] * z), (b[0] * z, b[1] * z)], fill=c, width=int(t * z))
    for cx in (300, 480, 660):
        for s in (-1, 1):
            tip = (cx + s * 78, deck)
            L((cx + s * 5, 4), (cx + s * 11, foot), red, 2.2)
            L((cx + s * 5, 4), tip, red, 1.5)
            L((cx + s * 11, foot), tip, red, 2.2)
            for k in range(5):
                f0, f1 = k / 5, (k + 1) / 5
                up = lambda f: (cx + s * (5 + 73 * f), 4 + (deck - 4) * f)
                lo = lambda f: (cx + s * (11 + 67 * f), foot + (deck - foot) * f)
                L(up(f0), lo(f1), dim, .8)
                L(lo(f0), up(f1), dim, .8)
        L((cx - 5, 4), (cx + 5, 4), red, 2)
        L((cx - 7, 20), (cx + 7, 20), dim, 1)
    L((170, deck), (790, deck), red, 2)
    for cx in (390, 570):
        for k in range(6):
            L((cx - 12 + k * 4, deck), (cx - 10 + k * 4, deck - 5), dim, .7)
        L((cx - 12, deck - 5), (cx + 12, deck - 5), red, 1)
    for x in range(180, 220, 13):
        L((x, deck), (x, foot), (120, 112, 120, 255), 2.4)
    for x in range(745, 790, 13):
        L((x, deck), (x, foot), (120, 112, 120, 255), 2.4)
    q = np.asarray(im.resize((w, h), Image.BOX)).astype(np.float32) / 255
    return q[..., :3] / 1, q[..., 3] > .45


# ---- by the road, drawn flat ----
def board(w, h, draw, z=4):
    from PIL import Image, ImageDraw
    im = Image.new("RGBA", (w * z, h * z))
    d = ImageDraw.Draw(im)
    d.z = z
    draw(d, z, w, h)
    q = np.asarray(im.resize((w, h), Image.BOX)).astype(np.float32) / 255
    a = q[..., 3] > .45
    return np.where(a[..., None], q[..., :3] / 1, 0), a


def face(size, kind="grotesque-bold"):
    import os
    from PIL import ImageFont
    return ImageFont.truetype(os.path.join(os.path.dirname(__file__), "..", "..", "third_party", "fonts", "ninefold-outline-%s.ttf" % kind), size)


def chevron(d, z, w, h):
    for x in (w * .18, w * .82):
        d.rectangle([(x - 1.5) * z, h * .4 * z, (x + 1.5) * z, h * z], fill=(104, 104, 120, 255))
    d.rounded_rectangle([0, 0, w * z - 1, h * .62 * z], 2 * z, fill=(28, 24, 40, 255))
    d.rectangle([2 * z, 2 * z, (w - 2) * z, (h * .62 - 2) * z], fill=(250, 206, 40, 255))
    for k in range(3):
        x, m, t = (5 + k * (w - 8) / 3) * z, h * .31 * z, h * .24 * z
        a = (w - 8) / 6.4 * z
        d.polygon([(x, m - t), (x + a * .8, m - t), (x + a * 1.7, m), (x + a * .8, m + t), (x, m + t), (x + a * .9, m)], fill=(28, 24, 40, 255))


def pole(d, z, w, h):
    d.rectangle([(w / 2 - 1.6) * z, 0, (w / 2 + 1.6) * z, h * z], fill=(86, 62, 54, 255))
    d.rectangle([(w / 2 - 1.6) * z, 0, (w / 2 - .4) * z, h * z], fill=(130, 98, 76, 255))
    for y in (5, 12):
        d.rectangle([1 * z, y * z, (w - 1) * z, (y + 2) * z], fill=(98, 72, 60, 255))
        for x in (2, 7, w - 9, w - 4):
            d.rectangle([x * z, (y - 2.4) * z, (x + 2) * z, y * z], fill=(214, 226, 232, 255))


def lamppost(d, z, w, h):
    d.rectangle([(w * .70) * z, 6 * z, (w * .70 + 3) * z, h * z], fill=(66, 64, 92, 255))
    d.rectangle([(w * .70) * z, 6 * z, (w * .70 + 1) * z, h * z], fill=(120, 118, 156, 255))
    d.arc([6 * z, 2 * z, (w * .70 + 3) * z, 30 * z], 180, 360, fill=(66, 64, 92, 255), width=int(2.4 * z))
    d.ellipse([1 * z, 13 * z, 13 * z, 19 * z], fill=(255, 236, 170, 255))


def gantry(words, c):
    def f(d, z, w, h):
        for x in (4, w - 12):
            d.rectangle([x * z, 4 * z, (x + 8) * z, h * z], fill=(196, 200, 214, 255))
            d.rectangle([(x + 5) * z, 4 * z, (x + 8) * z, h * z], fill=(122, 126, 152, 255))
            for y in range(8, h, 12):
                d.line([(x * z, y * z), ((x + 8) * z, (y + 10) * z)], fill=(92, 96, 124, 255), width=z)
        d.rectangle([0, 3 * z, w * z, 37 * z], fill=(250, 246, 232, 255))
        d.rectangle([2 * z, 5 * z, (w - 2) * z, 35 * z], fill=c + (255,))
        for k in range(8):
            for j in range(4):
                if (k + j) % 2:
                    for o in (4, w - 4 - 8 * 6.8):
                        d.rectangle([(o + k * 6.8) * z, (7 + j * 6.8) * z, (o + k * 6.8 + 6.8) * z, (7 + j * 6.8 + 6.8) * z], fill=(250, 246, 232, 255))
        d.text((w / 2 * z, 20 * z), words, font=face(23 * z), fill=(255, 250, 236, 255), anchor="mm")
    return f


def neon(words, c, c2, tall=False):
    def f(d, z, w, h):
        for x in (w * .2, w * .8):
            d.rectangle([(x - 2) * z, h * .5 * z, (x + 2) * z, h * z], fill=(40, 32, 66, 255))
        b = h * .70
        d.rounded_rectangle([0, 0, w * z - 1, b * z], 5 * z, fill=(22, 14, 44, 255))
        d.rounded_rectangle([3 * z, 3 * z, (w - 3) * z, (b - 3) * z], 4 * z, outline=c2 + (255,), width=int(1.8 * z))
        ls = words.split("/")
        for i, t in enumerate(ls):
            size = int((b - 12) / len(ls) * .92)
            while face(size * z).getlength(t) > (w - 14) * z:
                size -= 1
            d.text((w / 2 * z, (b * (i + .5) / len(ls) * .84 + b * .08) * z), t, font=face(size * z), fill=(c if not i else c2) + (255,), anchor="mm")
    return f


def tower(seed, base, hue):
    def f(d, z, w, h):
        rng = np.random.default_rng(seed)
        top = 8
        d.rectangle([2 * z, top * z, (w - 2) * z, h * z], fill=base + (255,))
        d.rectangle([2 * z, top * z, 7 * z, h * z], fill=tuple(int(v * 1.5) for v in base) + (255,))
        d.rectangle([w * .3 * z, 1 * z, w * .62 * z, top * z], fill=tuple(int(v * .8) for v in base) + (255,))
        for y in range(top + 5, h - 24, 8):
            for x in range(11, w - 8, 8):
                r = rng.uniform()
                c = hue if r < .34 else (255, 214, 130) if r < .5 else tuple(int(v * .6) for v in base)
                d.rectangle([x * z, y * z, (x + 4) * z, (y + 5) * z], fill=c + (255,))
        d.rectangle([2 * z, (h - 20) * z, (w - 2) * z, (h - 17) * z], fill=hue + (255,))
        d.rectangle([12 * z, (h - 14) * z, (w - 12) * z, h * z], fill=(255, 226, 168, 255))
        d.rectangle([(w / 2 - 1) * z, (h - 14) * z, (w / 2 + 1) * z, h * z], fill=base + (255,))
    return f


def signpost(d, z, w, h):
    d.rectangle([(w / 2 - 2) * z, 0, (w / 2 + 2) * z, h * z], fill=(120, 112, 116, 255))
    for y, s in ((4, 1), (20, -1)):
        a, b = (w / 2 - 4, w - 1) if s > 0 else (w / 2 + 4, 1)
        d.polygon([(a * z, y * z), ((b - s * 8) * z, y * z), (b * z, (y + 6.5) * z), ((b - s * 8) * z, (y + 13) * z), (a * z, (y + 13) * z)], fill=(244, 240, 226, 255), outline=(30, 30, 44, 255))
        for k in range(3):
            d.rectangle([(w / 2 + s * (4 + k * 8) + (0 if s > 0 else -6)) * z, (y + 5) * z, (w / 2 + s * (4 + k * 8) + (6 if s > 0 else 0)) * z, (y + 8.5) * z], fill=(30, 30, 44, 255))


def tin(d, z, w, h):                            # of fish, for the passenger
    d.ellipse([1 * z, 10 * z, (w - 1) * z, (h - 1) * z], fill=(126, 134, 152, 255))
    d.rectangle([1 * z, 9 * z, (w - 1) * z, 17 * z], fill=(44, 112, 196, 255))
    d.rectangle([1 * z, 15 * z, (w - 1) * z, 17 * z], fill=(250, 206, 70, 255))
    d.ellipse([1 * z, 1 * z, (w - 1) * z, 18 * z], fill=(206, 214, 228, 255))
    d.ellipse([4 * z, 3 * z, (w - 4) * z, 16 * z], fill=(246, 248, 252, 255))
    d.ellipse([11 * z, 6 * z, 27 * z, 13 * z], fill=(44, 112, 196, 255))
    d.polygon([(25 * z, 9.5 * z), (32 * z, 6 * z), (32 * z, 13 * z)], fill=(44, 112, 196, 255))
    d.ellipse([14 * z, 8 * z, 16 * z, 10 * z], fill=(246, 248, 252, 255))


FLAT = {    # name: what, dots across and up, metres across
    "CHEVRON": (chevron, 72, 52, 3.1), "POLE": (pole, 34, 150, 2.0), "LAMPPOST": (lamppost, 46, 150, 2.6), "SIGNPOST": (signpost, 78, 84, 2.7),
    "CHECK": (gantry("CHECKPOINT", (196, 30, 44)), 330, 150, 14.4), "START": (gantry("THE SUNDAY RUN", (24, 84, 150)), 330, 150, 14.4), "GOAL": (gantry("HOME FOR TEA", (30, 120, 70)), 330, 150, 14.4),
    "NEON1": (neon("CHIPPY/SALT OR SAUCE", (255, 92, 150), (96, 236, 255)), 118, 84, 6.4), "NEON2": (neon("HOTEL/INDIGO", (255, 220, 90), (150, 120, 255)), 96, 104, 5.6), "NEON3": (neon("TEA/24 HOURS", (120, 255, 190), (255, 130, 90)), 104, 84, 5.6),
    "TIN": (tin, 40, 27, 1.5),
    "TOWER1": (tower(1, (52, 40, 96), (255, 96, 170)), 92, 250, 9.0), "TOWER2": (tower(2, (34, 48, 100), (90, 226, 255)), 110, 210, 10.5), "TOWER3": (tower(3, (66, 36, 84), (255, 190, 80)), 78, 290, 8.0),
}


def flat(name):
    f, w, h, _ = FLAT[name]
    return board(w, h, f)
