"""A room as pixel art (original): shapes with a colour and a step of light
each, so that shadows and lamps fall on everything alike. `day` is the room
with the light on, `night` the same at three in the morning."""
import math
import random

import numpy as np
from PIL import Image, ImageDraw

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def rgb(v):
    return np.array([v >> 16 & 255, v >> 8 & 255, v & 255], float)


class Scene:
    def __init__(self, w, h, clear=False):
        self.w, self.h = w, h
        self.c = np.zeros((h, w, 3))
        self.s = np.zeros((h, w))               # steps of light, by hand
        self.a = np.zeros((h, w), bool) if clear else np.ones((h, w), bool)
        self.g = np.zeros((h, w))               # shines by itself, 0 to 1
        self.r = random.Random(7)

    # ---- shapes ----
    def mask(self, draw):
        im = Image.new("1", (self.w, self.h), 0)
        draw(ImageDraw.Draw(im))
        return np.asarray(im)

    def fill(self, m, c, s=0, glow=0):
        self.c[m], self.s[m], self.a[m], self.g[m] = rgb(c), s, True, glow

    def box(self, x, y, w, h, c, s=0, glow=0):
        x0, y0, x1, y1 = max(0, x), max(0, y), min(self.w, x + w), min(self.h, y + h)
        if x1 > x0 and y1 > y0:
            q = (slice(y0, y1), slice(x0, x1))
            self.c[q], self.s[q], self.a[q], self.g[q] = rgb(c), s, True, glow

    def poly(self, pts, c, s=0, glow=0):
        self.fill(self.mask(lambda d: d.polygon([(round(x), round(y)) for x, y in pts], fill=1)), c, s, glow)

    def oval(self, x, y, w, h, c, s=0, glow=0):
        self.fill(self.mask(lambda d: d.ellipse([x, y, x + w - 1, y + h - 1], fill=1)), c, s, glow)

    def line(self, pts, c, s=0, w=1, glow=0):
        self.fill(self.mask(lambda d: d.line([(round(x), round(y)) for x, y in pts], fill=1, width=w)), c, s, glow)

    def dot(self, c, *pts, s=0, glow=0):
        for x, y in pts:
            self.box(int(x), int(y), 1, 1, c, s, glow)

    def round(self, x, y, w, h, r, c, s=0, glow=0):
        self.fill(self.mask(lambda d: d.rounded_rectangle([x, y, x + w - 1, y + h - 1], r, fill=1)), c, s, glow)

    # ---- light, by hand ----
    def lit(self, x, y, w, h, by):
        x0, y0 = max(0, x), max(0, y)
        self.s[y0:max(0, y + h), x0:max(0, x + w)] += by

    def shade(self, m, by):
        self.s[m] += by

    def slope(self, x, y, w, h, a, b, down=True):       # from a steps to b, bands with a stipple between them
        for j in range(max(0, y), min(self.h, y + h)):
            for i in range(max(0, x), min(self.w, x + w)):
                t = (j - y) / max(1, h - 1) if down else (i - x) / max(1, w - 1)
                v = a + (b - a) * t
                self.s[j, i] += math.floor(v + BAYER[j & 3, i & 3])

    def cast(self, x, y, w, h, by=-1):                  # a shadow with a stippled edge
        self.lit(x, y, w, h, by)
        for i in range(x, x + w):
            if (i + y + h) & 1 and 0 <= i < self.w and y + h < self.h:
                self.s[y + h, i] += by

    def panel(self, x, y, w, h, c, s=0, deep=1):         # raised: light above and left, dark below and right
        self.box(x, y, w, h, c, s)
        self.lit(x, y, w, deep, 1.4)
        self.lit(x, y, deep, h, .7)
        self.lit(x, y + h - deep, w, deep, -1.4)
        self.lit(x + w - deep, y, deep, h, -1)

    def sunk(self, x, y, w, h, c, s=0):
        self.box(x, y, w, h, c, s)
        self.lit(x, y, w, 1, -1.6)
        self.lit(x, y, 1, h, -1.2)
        self.lit(x, y + h - 1, w, 1, 1)
        self.lit(x + w - 1, y, 1, h, .6)

    def wood(self, x, y, w, h, c, s=0, across=True, deep=1):
        self.panel(x, y, w, h, c, s, deep)
        r = random.Random(x * 31 + y * 17 + w)
        n = max(1, (h if across else w) * max(w, h) // 170)
        for _ in range(n):
            if across:
                L = r.randint(6, max(7, w // 3))
                i, j = r.randint(x, max(x, x + w - L)), r.randint(y + deep, max(y + deep, y + h - 1 - deep))
                self.lit(i, j, min(L, x + w - i), 1, r.choice((-.8, -.8, .6)))
            else:
                L = r.randint(6, max(7, h // 3))
                i, j = r.randint(x + deep, max(x + deep, x + w - 1 - deep)), r.randint(y, max(y, y + h - L))
                self.lit(i, j, 1, min(L, y + h - j), r.choice((-.8, -.8, .6)))

    def outline(self, c=0x1a1020, s=0):
        a = self.a
        n = np.zeros_like(a)
        n[1:] |= a[:-1]; n[:-1] |= a[1:]; n[:, 1:] |= a[:, :-1]; n[:, :-1] |= a[:, 1:]
        self.fill(n & ~a, c, s)

    # ---- to dots ----
    def colours(self):
        """Each step darker is bluer as well, each step lighter warmer."""
        s = np.clip(self.s, -7, 5)[..., None]
        dark = self.c * np.power([.80, .775, .85], -np.minimum(s, 0)) + np.array([1.0, 0, 3.0]) * -np.minimum(s, 0)
        up = 1 - np.power(.83, np.maximum(s, 0))
        return np.clip(dark + (np.array([255, 246, 214]) - dark) * up, 0, 255)

    def day(self):
        return self.colours()

    def night(self, lamps, ambient=(.27, .30, .50)):
        """lamps: (field 0..1 as an array, colour). The fields come out in bands."""
        c = self.colours()
        light = np.ones((self.h, self.w, 3)) * ambient
        yy, xx = np.mgrid[0:self.h, 0:self.w]
        b = BAYER[yy & 3, xx & 3]
        for f, col in lamps:
            q = np.floor(np.clip(f, 0, 1) * 7 + b * .55 + .2) / 7
            light = light + q[..., None] * rgb(col) / 255
        out = np.clip(c * np.minimum(light, 1.25), 0, 255)
        g = self.g[..., None]
        return out * (1 - g) + c * g

    def field(self, x, y, r, squash=1.0, power=1.3):     # a pool of light
        yy, xx = np.mgrid[0:self.h, 0:self.w]
        d = np.hypot(xx - x, (yy - y) * squash) / r
        return np.clip(1 - d, 0, 1) ** power

    def beam(self, pts, top=1.0):                        # a patch of moonlight
        im = Image.new("L", (self.w, self.h), 0)
        ImageDraw.Draw(im).polygon(pts, fill=int(255 * top))
        return np.asarray(im) / 255.0
