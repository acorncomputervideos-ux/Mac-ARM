"""What the rooms of Death Keeps Time are painted with (original;
docs/TESSEL.md): shapes, stuffs and lamps on a picture of 320 by 144 dots,
which is then lit and put into a few dozen colours with a pattern of dots,
as the pictures of the early 1990s were."""
import math

import numpy as np
from PIL import Image, ImageDraw

W, H = 320, 144
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - 0.47
YY, XX = np.mgrid[0:H, 0:W]


def rgb(v):
    if isinstance(v, (tuple, list, np.ndarray)):
        return np.array(v, float)
    return np.array([v >> 16 & 255, v >> 8 & 255, v & 255], float)


def noise(seed, cell=1, w=W, h=H, cellx=None):
    """Smooth noise from 0 to 1 whose lumps are `cell` dots across."""
    r = np.random.RandomState(seed)
    cx, cy = cellx or cell, cell
    g = r.rand(int(h / cy) + 3, int(w / cx) + 3)
    y, x = np.mgrid[0:h, 0:w]
    fy, fx = y / cy, x / cx
    iy, ix = fy.astype(int), fx.astype(int)
    ty, tx = fy - iy, fx - ix
    ty, tx = ty * ty * (3 - 2 * ty), tx * tx * (3 - 2 * tx)
    a = g[iy, ix] * (1 - tx) + g[iy, ix + 1] * tx
    b = g[iy + 1, ix] * (1 - tx) + g[iy + 1, ix + 1] * tx
    return a * (1 - ty) + b * ty


GRAIN = noise(1, 1)
CLOUD = 0.5 * noise(2, 24) + 0.3 * noise(3, 9) + 0.2 * noise(4, 3)
STREAK = 0.6 * noise(5, 2, cellx=40) + 0.4 * noise(6, 1, cellx=14)
STREAKV = 0.6 * noise(7, 40, cellx=2) + 0.4 * noise(8, 14, cellx=1)


class Pic:
    def __init__(self, ambient=0x303038, seed=1):
        self.px = np.zeros((H, W, 3))
        self.light = np.ones((H, W, 3)) * rgb(ambient) / 255
        self.glow = np.zeros((H, W, 3))
        self.r = np.random.RandomState(seed)
        self.fronts = []
        self.polish = None      # a floor that shines: its dots, where it begins, how much, and how it was before things stood on it
        self.wet = 0
        self.bare = np.zeros((H, W), bool)

    # ---- masks ----
    def poly(self, *pts):
        im = Image.new("1", (W, H))
        ImageDraw.Draw(im).polygon([(round(x), round(y)) for x, y in pts], fill=1)
        return np.array(im)

    def rect(self, x, y, w, h):
        return (XX >= x) & (XX < x + w) & (YY >= y) & (YY < y + h)

    def oval(self, cx, cy, rx, ry):
        return ((XX + .5 - cx) / rx) ** 2 + ((YY + .5 - cy) / ry) ** 2 <= 1

    # ---- filling ----
    def fill(self, m, c, grain=0.0, tex=None, amt=0.25):
        v = np.ones((H, W, 3)) * rgb(c)
        k = 1 + grain * (GRAIN - 0.5) * 2
        if tex is not None:
            k = k + amt * (tex - 0.5) * 2
        self.px[m] = np.clip(v * k[..., None], 0, 255)[m]

    def ramp(self, m, a, b, vertical=True, lo=None, hi=None):
        """From a (top, or left) to b."""
        ys, xs = np.nonzero(m)
        if not len(ys):
            return
        q, p = (YY, ys) if vertical else (XX, xs)
        lo, hi = p.min() if lo is None else lo, p.max() if hi is None else hi
        t = np.clip((q - lo) / max(hi - lo, 1), 0, 1)[..., None]
        self.px[m] = (rgb(a) * (1 - t) + rgb(b) * t)[m]

    def mul(self, m, k):
        self.px[m] = np.clip(self.px[m] * k, 0, 255)

    def dot(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.px[int(y), int(x)] = rgb(c)

    def hline(self, x, y, w, c):
        self.fill(self.rect(x, y, w, 1), c)

    def vline(self, x, y, h, c):
        self.fill(self.rect(x, y, 1, h), c)

    def line(self, x0, y0, x1, y1, c, w=1):
        im = Image.new("1", (W, H))
        ImageDraw.Draw(im).line([(x0, y0), (x1, y1)], fill=1, width=w)
        self.fill(np.array(im), c)

    def box(self, x, y, w, h, c, up=1.35, down=0.55, tex=None, grain=0.05, amt=0.2):
        """Something square: lit from the top left, darker below right."""
        self.fill(self.rect(x, y, w, h), c, grain, tex, amt)
        self.mul(self.rect(x, y, w, 1), up), self.mul(self.rect(x, y, 1, h), 1 + (up - 1) * .6)
        self.mul(self.rect(x, y + h - 1, w, 1), down), self.mul(self.rect(x + w - 1, y, 1, h), down + .15)

    def wood(self, x, y, w, h, c, upright=False, **k):
        self.box(x, y, w, h, c, tex=STREAKV if upright else STREAK, amt=0.3, **k)

    def panel(self, x, y, w, h, c, sunk=True):
        a, b = (0.55, 1.4) if sunk else (1.4, 0.55)
        self.mul(self.rect(x, y, w, 1), a), self.mul(self.rect(x, y, 1, h), a)
        self.mul(self.rect(x, y + h - 1, w, 1), b), self.mul(self.rect(x + w - 1, y, 1, h), b)

    def shadow(self, cx, cy, rx, ry, k=0.5):
        d = ((XX - cx) / rx) ** 2 + ((YY - cy) / ry) ** 2
        t = np.clip(1.3 - d, 0, 1)[..., None]
        self.px = self.px * (1 - (1 - k) * np.minimum(t * 1.6, 1))

    # ---- lamps ----
    def lamp(self, x, y, r, c, k=1.0, flat=1.0, power=1.6, mask=None):
        d = np.sqrt((XX - x) ** 2 + ((YY - y) / flat) ** 2) / r
        f = np.clip(1 - d, 0, 1) ** power * k
        if mask is not None:
            f = f * mask
        self.light += f[..., None] * rgb(c) / 255

    def shine(self, x, y, r, c, k=0.6, power=2.0, flat=1.0):
        """Light in the air itself."""
        d = np.sqrt((XX - x) ** 2 + ((YY - y) / flat) ** 2) / r
        self.glow += (np.clip(1 - d, 0, 1) ** power * k)[..., None] * rgb(c)

    def beam(self, pts, c, k=0.4, soft=2):
        m = self.poly(*pts).astype(float)
        for _ in range(soft):
            m = (m + np.roll(m, 1, 0) + np.roll(m, -1, 0) + np.roll(m, 1, 1) + np.roll(m, -1, 1)) / 5
        self.light += m[..., None] * rgb(c) / 255 * k
        return m

    # ---- something people can stand behind ----
    def front(self, m, base):
        """The dots of m, drawn over whoever stands above the line `base`."""
        self.fronts.append((m.copy(), base))

    def finish(self):
        v = self.px * self.light + self.glow
        if self.polish:             # the wall, upside down in the floor, where nothing stands
            m, base, k, was = self.polish
            f = self.px.sum(axis=2, keepdims=True) / np.maximum(was.sum(axis=2, keepdims=True), 1)
            bare = m & (np.abs(self.px - was * f).sum(axis=2) < 14) & (f[..., 0] < 1.3)
            self.bare = bare
            soft = v.copy()
            for _ in range(3):
                soft = (soft + np.roll(soft, 1, 0) + np.roll(soft, -1, 0) + np.roll(soft, 1, 1) + np.roll(soft, -1, 1)) / 5
            d = YY - base
            up = soft[np.clip(base - 1 - d * 13 // 10, 0, H - 1), XX]
            v = np.where(bare[..., None], v * 1.14 + np.minimum(up, 230) * (k * np.exp(-np.maximum(d, 0) / 26))[..., None], v)
        b = np.clip(v - 165, 0, 160)        # what is very bright spreads a little
        for n in (1, 2, 4, 6):
            b = (b + np.roll(b, n, 0) + np.roll(b, -n, 0) + np.roll(b, n, 1) + np.roll(b, -n, 1)) / 5
        v = v + b * .55
        v = 255 * (1 - np.exp(-np.clip(v, 0, None) / 255 * 1.25)) * 1.22     # bright things crowd together, not burn out
        return np.clip(v, 0, 255)

    def lightmap(self):
        """How the room lights whoever is in it: 40 by 18, 128 for as they are painted."""
        v = self.light + self.glow / 255 * .6
        for n in (1, 2, 4, 6, 6):
            q = np.pad(v, ((n, n), (n, n), (0, 0)), "edge")
            v = (q[n:-n, n:-n] + q[2 * n:, n:-n] + q[:-2 * n, n:-n] + q[n:-n, 2 * n:] + q[n:-n, :-2 * n]) / 5
        v = v[4::8, 4::8]
        lum = (v @ np.array([.3, .5, .2]))[..., None]
        mean = lum[7:17].mean()
        hue = v / np.maximum(lum, 1e-3)
        out = np.clip(lum / mean, .2, 4) ** .48 * (1 + (hue - 1) * .42)
        return np.clip(out * 126, 62, 158).astype(np.uint8)


def quantise(v, n, amount=11):
    """n colours chosen for this picture, mixed with a pattern of dots."""
    im = Image.fromarray(np.clip(v, 0, 255).astype(np.uint8))
    pal = np.array(im.quantize(n, Image.Quantize.MEDIANCUT, kmeans=3).getpalette()[:n * 3], float).reshape(-1, 3)
    b = BAYER[YY % 4, XX % 4][..., None] * amount * (0.35 + 0.65 * v.mean(axis=2, keepdims=True) / 255)
    want = np.clip(v + b, 0, 255).reshape(-1, 1, 3)
    w = np.array([0.9, 1.2, 0.8])
    out = np.empty(H * W, np.uint8)
    for i in range(0, H * W, 4096):
        out[i:i + 4096] = (((want[i:i + 4096] - pal[None]) * w) ** 2).sum(axis=2).argmin(axis=1)
    return out.reshape(H, W), pal.round().astype(np.uint8)


# ---- a room like a box: the back wall, two sides going away, and the floor ----
class Box:
    def __init__(self, p, x0, x1, top, base):
        """The back wall from x0 to x1, top to base; the others meet the edges."""
        self.p, self.x0, self.x1, self.top, self.base = p, x0, x1, top, base
        self.vx, self.vy = (x0 + x1) / 2, top + (base - top) * .52
        def out(x, y, to):       # the line from the far point through x, y, at column `to`
            return self.vy + (y - self.vy) * (to - self.vx) / (x - self.vx)
        self.back = p.rect(x0, top, x1 - x0, base - top)
        self.lw = p.poly((x0 - 1, top), (x0 - 1, base - 1), (-1, out(x0, base, -1)), (-1, out(x0, top, -1))) if x0 > 0 else None
        self.rw = p.poly((x1, top), (x1, base - 1), (W, out(x1, base, W)), (W, out(x1, top, W))) if x1 < W else None
        self.floor = (YY >= base) & ~(self.lw if self.lw is not None else False) & ~(self.rw if self.rw is not None else False)
        self.ceil = (YY < top) & ~(self.lw if self.lw is not None else False) & ~(self.rw if self.rw is not None else False)

    def ground(self):
        """Where on the floor each dot is: across, and away from us."""
        z = (H + 40 - self.vy) / np.maximum(YY + .5 - self.vy, 1)
        return (XX - self.vx) * z / 40, z * 3

    def boards(self, c, wide=0.32):
        u, z = self.ground()
        n = np.floor(u / wide)
        self.p.fill(self.floor, c, 0.06, np.sin(n * 12.9898) * .5 + .5, 0.12)
        fr = u / wide - n
        self.p.px[self.floor & (fr < 0.09)] *= 0.62
        st = noise(31, 2, cellx=3)
        self.p.px[self.floor] *= (0.9 + 0.2 * st)[self.floor][:, None]
        self.p.polish = (self.floor, self.base, .2, self.p.px.copy())

    def tiles(self, a, b, size=0.6):
        u, z = self.ground()
        chk = (np.floor(u / size) + np.floor(z / size * .8)) % 2 < 1
        self.p.fill(self.floor & chk, a, 0.05, CLOUD, .2), self.p.fill(self.floor & ~chk, b, 0.05, CLOUD, .2)
        self.p.polish = (self.floor, self.base, .3, self.p.px.copy())

    def paper(self, m, c, d, kind="damask", flat=1.0):
        """Wallpaper."""
        p = self.p
        p.fill(m, c, 0.03, CLOUD, 0.1)
        x, y = XX, YY
        if kind == "stripe":
            p.fill(m & (x % 10 < 5), d, 0.03, CLOUD, 0.1)
            p.fill(m & (x % 10 == 5), rgb(d) * 1.25)
        elif kind == "damask":
            a, b = (x % 12), ((y + (x // 12 % 2) * 7) % 14)
            s = "....#......./...###....../..#####.....#/.#.###.#..../...###....../.#..#..#..../..#.#.#...../...###....../....#......./............/............/............/............/............".split("/")
            t = np.array([[c2 == "#" for c2 in r.ljust(12, ".")[:12]] for r in s])
            p.fill(m & t[b, a], d, 0.03, CLOUD, 0.1)
        elif kind == "dots":
            p.fill(m & ((x + (y // 6 % 2) * 4) % 8 == 0) & (y % 6 == 0), d)
        if flat != 1.0:
            p.mul(m, flat)

    def skirting(self, c, h=6):
        p = self.p
        m = p.rect(self.x0, self.base - h, self.x1 - self.x0, h)
        p.fill(m, c, .04)
        p.mul(p.rect(self.x0, self.base - h, self.x1 - self.x0, 1), 1.4), p.mul(p.rect(self.x0, self.base - 1, self.x1 - self.x0, 1), .5)

    def wainscot(self, c, h, step=22, y=None):
        """Panelling to h dots up, on the back wall."""
        p = self.p
        y = self.base - h
        m = p.rect(self.x0, y, self.x1 - self.x0, h)
        p.fill(m, c, .04, STREAKV, .25)
        p.mul(p.rect(self.x0, y, self.x1 - self.x0, 2), 1.45), p.mul(p.rect(self.x0, y + 2, self.x1 - self.x0, 1), .5)
        for x in range(self.x0 + 3, self.x1 - step + 6, step):
            p.panel(x, y + 7, min(step - 5, self.x1 - x - 3), h - 16, c)
            p.panel(x + 2, y + 9, min(step - 9, self.x1 - x - 7), h - 20, c, False)
        p.mul(p.rect(self.x0, self.base - 5, self.x1 - self.x0, 1), 1.35), p.mul(p.rect(self.x0, self.base - 1, self.x1 - self.x0, 1), .45)
