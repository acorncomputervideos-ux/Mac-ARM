"""A pen for pixel art (original): shapes in, pixels out, and the art file that
apps/common/small.h reads."""
import math
import os
import re
import struct

import numpy as np
from PIL import Image, ImageDraw

Z = 8


def rgb(v):
    return (v >> 16, v >> 8 & 255, v & 255)


# ---- a pen that leaves pixels, not smudges ----
class Pen:
    def __init__(self, w, h, scale=1.0):
        self.w, self.h, self.s = w, h, scale
        self.a = np.zeros((h, w, 4), np.uint8)

    def shape(self, col, draw, over=None, need=0.5):
        im = Image.new("L", (self.w * Z, self.h * Z), 0)
        draw(ImageDraw.Draw(im))
        m = np.asarray(im.resize((self.w, self.h), Image.BOX)) >= 255 * need
        if over is True:
            m &= self.a[:, :, 3] > 0
        elif over is not None:
            m &= np.any([np.all(self.a[:, :, :3] == rgb(c), 2) & (self.a[:, :, 3] > 0) for c in over], 0)
        self.a[m] = rgb(col) + (255,)

    def ball(self, c, x, y, rx, ry=None, turn=0, **k):
        ry = ry or rx
        s, t, q = math.sin(math.radians(turn)), math.cos(math.radians(turn)), Z * self.s
        pts = [((x + rx * math.cos(a) * t - ry * math.sin(a) * s) * q, (y + rx * math.cos(a) * s + ry * math.sin(a) * t) * q)
               for a in (i * math.tau / 60 for i in range(60))]
        self.shape(c, lambda d: d.polygon(pts, fill=255), **k)

    def line(self, c, pts, w0, w1=None, **k):
        w1 = w1 or w0
        n, p, z = len(pts), [pts[0]] + list(pts) + [pts[-1]], Z * self.s

        def paint(d):
            for i in range(1, n):
                for j in range(25):
                    t = j / 24
                    q = [0.5 * (2 * p[i][a] + (p[i + 1][a] - p[i - 1][a]) * t + (2 * p[i - 1][a] - 5 * p[i][a] + 4 * p[i + 1][a] - p[i + 2][a]) * t * t
                                + (3 * p[i][a] - p[i - 1][a] - 3 * p[i + 1][a] + p[i + 2][a]) * t ** 3) for a in (0, 1)]
                    r = (w0 + (w1 - w0) * (i - 1 + t) / (n - 1)) / 2 * z
                    d.ellipse([q[0] * z - r, q[1] * z - r, q[0] * z + r, q[1] * z + r], fill=255)
        self.shape(c, paint, **k)

    def poly(self, c, pts, **k):
        q = Z * self.s
        self.shape(c, lambda d: d.polygon([(x * q, y * q) for x, y in pts], fill=255), **k)

    def box(self, c, x, y, w, h):
        x0, y0, x1, y1 = max(int(x), 0), max(int(y), 0), min(int(x + w), self.w), min(int(y + h), self.h)
        if x1 > x0 and y1 > y0:
            self.a[y0:y1, x0:x1] = rgb(c) + (255,)

    def put(self, c, *dots):
        for x, y in dots:
            if 0 <= x < self.w and 0 <= y < self.h:
                self.a[int(y), int(x)] = rgb(c) + (255,)

    def rim(self, top, side=None, of=None):     # light along the upper edge, so that a dark thing shows at night
        m = self.a[:, :, 3] > 0
        up = m & ~np.vstack([np.zeros((1, self.w), bool), m[:-1]])
        lr = m & ~up & (~np.hstack([np.zeros((self.h, 1), bool), m[:, :-1]]) | ~np.hstack([m[:, 1:], np.zeros((self.h, 1), bool)]))
        if of is not None:
            is_ = np.any([np.all(self.a[:, :, :3] == rgb(c), 2) for c in of], 0)
            up, lr = up & is_, lr & is_
        self.a[up] = rgb(top) + (255,)
        if side is not None:
            self.a[lr] = rgb(side) + (255,)

    def outline(self, c):                       # a line round the outside
        m = self.a[:, :, 3] > 0
        o = np.zeros_like(m)
        o[1:] |= m[:-1]
        o[:-1] |= m[1:]
        o[:, 1:] |= m[:, :-1]
        o[:, :-1] |= m[:, 1:]
        self.a[o & ~m] = rgb(c) + (255,)

    def flip(self):
        p = Pen(self.w, self.h)
        p.a = self.a[:, ::-1].copy()
        return p


def cv(a, b, t):
    a, b = rgb(a), rgb(b)
    v = [int(a[i] + (b[i] - a[i]) * t) for i in range(3)]
    return v[0] << 16 | v[1] << 8 | v[2]


CLEAR = {"R": ("#####.", "######", "##..##", "##..##", "##..##", "#####.", "####..", "##.##.", "##..##"),
         "e": (".####.", "##..##", "##..##", "######", "##....", "##..##", ".####.")}


def font(clear=False):
    """The letters; clear: an R and an e that can't be taken for an A and an o."""
    out = []
    text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "third_party", "fonts", "ninefold-pixel-12.bdf"), encoding="latin-1").read()
    for g in text.split("STARTCHAR")[1:]:
        c = int(re.search(r"ENCODING (-?\d+)", g)[1])
        if 32 <= c < 127:
            w, h, x, y = map(int, re.search(r"BBX (-?\d+) (-?\d+) (-?\d+) (-?\d+)", g).groups())
            p = Pen(max(int(re.search(r"DWIDTH (\d+)", g)[1]), 1), 14)
            for k, line in enumerate(g.split("BITMAP\n")[1].split("\n")[:h]):
                p.put(0xffffff, *[(q + x, 10 - (y + h) + k) for q in range(w) if int(line[q], 16) > 7])
            if clear and chr(c) in CLEAR:
                p.a[:] = 0
                rows = CLEAR[chr(c)]
                p.put(0xffffff, *[(q + x, 10 - (y + h) + k) for k, row in enumerate(rows) for q in range(6) if row[q] == "#"])
            out.append((c, p.a))
    assert [c for c, _ in out] == list(range(32, 127))
    return [a for _, a in out]


def pack(a):
    """w, h, how many colours; the colours, 0RGB; then a byte a pixel, 0 being none."""
    h, w = a.shape[:2]
    v = (a[:, :, 0].astype(np.uint32) << 16 | a[:, :, 1].astype(np.uint32) << 8 | a[:, :, 2])
    see = a[:, :, 3] > 0
    cols, at = np.unique(v[see], return_inverse=True)
    assert len(cols) < 255, len(cols)
    px = np.zeros((h, w), np.uint8)
    px[see] = at + 1
    data = struct.pack(">HHHH", w, h, len(cols) + 1, 0) + struct.pack(">I", 0) + b"".join(struct.pack(">I", int(c)) for c in cols) + px.tobytes()
    return data + b"\0" * (-len(data) % 4)


def bundle(named):
    pics, first, names = [], 0, []
    for name, ps in named:
        names.append((name, first))
        first += len(ps)
        pics += [pack(p) for p in ps]
    head, at = struct.pack(">I", len(pics)), 4 + 4 * len(pics)
    for p in pics:
        head += struct.pack(">I", at)
        at += len(p)
    return head + b"".join(pics), names
