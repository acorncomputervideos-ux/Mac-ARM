"""Sixteen colours and a checkerboard (original): the way a picture was made
for a colour screen in 1988. Every shape is filled with two of the sixteen,
mixed by a pattern of dots; nothing else is ever on the screen."""
import math
import os
import sys

import numpy as np

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
PAL = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
K, NAVY, GREEN, TEAL, RED, PURPLE, BROWN, GREY, DARK, BLUE, LIME, CYAN, PINK, MAGENTA, YELLOW, WHITE = range(16)
NONE = 255
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + .5) / 16
Z = 4


class Art:
    def __init__(self, w, h, c=NONE):
        self.w, self.h = w, h
        self.a = np.full((h, w), c, np.uint8)
        self.y, self.x = np.mgrid[0:h, 0:w]
        self.b = np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w]

    # a shape is a mask; c a colour, or (from, to, how much) with the last a number or a field of them
    def put(self, m, c):
        if isinstance(c, tuple):
            a, b, t = c
            if callable(t):
                ys, xs = np.nonzero(m)
                if not len(ys):
                    return
                x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
                t = t((self.x - x0) / max(1, x1 - x0), (self.y - y0) / max(1, y1 - y0))
            self.a[m] = np.where(np.broadcast_to(t, self.a.shape) > self.b, b, a)[m]
        else:
            self.a[m] = c

    def mask(self, draw):
        im = Image.new("L", (self.w * Z, self.h * Z), 0)
        draw(ImageDraw.Draw(im))
        return np.asarray(im.resize((self.w, self.h), Image.BOX)) >= 128

    def box(self, c, x, y, w, h):
        self.put((self.x >= x) & (self.x < x + w) & (self.y >= y) & (self.y < y + h), c)

    def poly(self, c, *p):
        self.put(self.mask(lambda d: d.polygon([(x * Z, y * Z) for x, y in p], fill=255)), c)

    def round(self, c, x, y, w, h, r):
        self.put(self.mask(lambda d: d.rounded_rectangle((x * Z, y * Z, (x + w) * Z - 1, (y + h) * Z - 1), r * Z, fill=255)), c)

    def ball(self, c, x, y, rx, ry=None):
        ry = ry or rx
        self.put(self.mask(lambda d: d.ellipse(((x - rx) * Z, (y - ry) * Z, (x + rx) * Z, (y + ry) * Z), fill=255)), c)

    def line(self, c, *p, w=1):
        self.put(self.mask(lambda d: (d.line([(x * Z + 2, y * Z + 2) for x, y in p], fill=255, width=int(w * Z), joint="curve"),
                                      [d.ellipse((x * Z + 2 - w * 2, y * Z + 2 - w * 2, x * Z + 2 + w * 2, y * Z + 2 + w * 2), fill=255) for x, y in p] if w > 1 else None)), c)

    def dots(self, c, *p):
        for x, y in p:
            if 0 <= x < self.w and 0 <= y < self.h:
                self.a[int(y), int(x)] = c

    def rim(self, c, every=True):               # a line round the outside
        m = self.a != NONE
        q = np.pad(m, 1)
        o = q[:-2, 1:-1] | q[2:, 1:-1] | q[1:-1, :-2] | q[1:-1, 2:]
        self.a[o & ~m] = c

    def paste(self, s, x, y, flip=False):
        a = s.a[:, ::-1] if flip else s.a
        x0, y0, x1, y1 = max(0, x), max(0, y), min(self.w, x + s.w), min(self.h, y + s.h)
        if x1 <= x0 or y1 <= y0:
            return
        a = a[y0 - y:y1 - y, x0 - x:x1 - x]
        t = self.a[y0:y1, x0:x1]
        t[a != NONE] = a[a != NONE]

    def text(self, c, x, y, s, shadow=None, big=1):
        import eightbit
        g = eightbit.glyphs()
        for ch in s:
            for r, row in enumerate(g[ch]):
                for q, v in enumerate(row):
                    if v:
                        for dx, dy, k in (((1, 1, shadow),) if shadow is not None else ()) + ((0, 0, c),):
                            self.box(k, x + q * big + dx, y + r * big + dy, big, big)
            x += 8 * big

    def bevel(self, x, y, w, h, hi, lo):
        self.box(hi, x, y, w, 1), self.box(hi, x, y, 1, h), self.box(lo, x, y + h - 1, w, 1), self.box(lo, x + w - 1, y, 1, h)

    def image(self, back=(255, 0, 255)):
        p = np.array(PAL + [back] * 240, np.uint8)
        return Image.fromarray(p[self.a])


def down(k=1.0, o=0.0):
    return lambda x, y: y * k + o


def across(k=1.0, o=0.0):
    return lambda x, y: x * k + o


def lit(x0=.35, y0=.3, k=1.1, o=0.0):           # from a lamp up there, falling off all round
    return lambda x, y: np.hypot(x - x0, y - y0) * k + o


def wave(n, a=.5):
    return lambda x, y: a + .4 * np.sin(x * n * math.tau)
