#!/usr/bin/env python3
"""Ninefold Navigator's pictures (original artwork): the toolbar's and the start
page's icons, and the start page's three banners. Drawn from shapes at
eight times their size with Pillow, then made smaller.

    browserart.py OUTDIR            (as kept: art/browser)
"""
import math
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

K = 8                                   # samples a pixel, each way
INK = (34, 36, 58)


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


class Pic:
    def __init__(self, w, h=None):
        self.w, self.h = w, h or w
        self.im = Image.new("RGBA", (self.w * K, self.h * K))

    def mask(self):
        m = Image.new("L", self.im.size)
        return m, ImageDraw.Draw(m)

    def lay(self, m, top, bottom=None, alpha=1.0):
        """Colour from `top` to `bottom` over the mask's own height."""
        bottom = bottom or top
        box = m.getbbox()
        if not box:
            return
        x0, y0, x1, y1 = box
        g = Image.new("RGB", (1, y1 - y0))
        for y in range(y1 - y0):
            t = y / max(1, y1 - y0 - 1)
            g.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(rgb(top), rgb(bottom))))
        c = Image.new("RGBA", self.im.size)
        c.paste(g.resize((x1 - x0, y1 - y0)), (x0, y0))
        c.putalpha(m.point(lambda v: round(v * alpha)))
        self.im = Image.alpha_composite(self.im, c)

    # every shape: corners in pixels; edge: an outline of that width round it
    def _shape(self, draw, top, bottom, edge, ink, alpha):
        if edge:
            m, d = self.mask()
            draw(d, edge)
            self.lay(m, ink, ink, alpha)
        m, d = self.mask()
        draw(d, 0)
        self.lay(m, top, bottom, alpha)
        return m

    def poly(self, pts, top, bottom=None, edge=0, ink="22243a", alpha=1.0):
        p = [(x * K, y * K) for x, y in pts]

        def draw(d, e):
            d.polygon(p, fill=255)
            if e:
                r = e * K
                q = p + p[:1]
                d.line(q, fill=255, width=round(2 * r))
                for x, y in p:
                    d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return self._shape(draw, top, bottom, edge, ink, alpha)

    def oval(self, x0, y0, x1, y1, top, bottom=None, edge=0, ink="22243a", alpha=1.0):
        return self._shape(lambda d, e: d.ellipse(((x0 - e) * K, (y0 - e) * K, (x1 + e) * K, (y1 + e) * K), fill=255),
                           top, bottom, edge, ink, alpha)

    def box(self, x0, y0, x1, y1, r, top, bottom=None, edge=0, ink="22243a", alpha=1.0):
        return self._shape(lambda d, e: d.rounded_rectangle(((x0 - e) * K, (y0 - e) * K, (x1 + e) * K - 1, (y1 + e) * K - 1),
                                                            (r + e if r else 0) * K, fill=255), top, bottom, edge, ink, alpha)

    def line(self, pts, w, colour, alpha=1.0, inside=None):
        m, d = self.mask()
        p = [(x * K, y * K) for x, y in pts]
        r = w * K / 2
        d.line(p, fill=255, width=round(w * K))
        for x, y in p:
            d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        if inside:
            m = ImageChops.multiply(m, inside)
        self.lay(m, colour, colour, alpha)

    def gloss(self, inside, x0, y0, x1, y1, alpha=0.45):
        """A soft light over the upper part of a shape."""
        m, d = self.mask()
        d.ellipse((x0 * K, y0 * K, x1 * K, y1 * K), fill=255)
        self.lay(ImageChops.multiply(m, inside), "ffffff", "ffffff", alpha)

    def small(self, shadow=True):
        im = self.im
        if shadow:
            k = max(1, self.w // 24)
            a = im.getchannel("A").filter(ImageFilter.GaussianBlur(k * K * 0.7)).point(lambda v: v * 35 // 100)
            s = Image.new("RGBA", im.size, (0, 0, 20, 0))
            off = Image.new("L", im.size)
            off.paste(a, (0, k * K))
            s.putalpha(off)
            im = Image.alpha_composite(s, im)
        # made smaller with the colours weighed by how solid they are
        return im.convert("RGBa").resize((self.w, self.h), Image.BOX).convert("RGBA")


def arc(cx, cy, r, a, b, n=40, ry=None):
    ry = ry or r
    return [(cx + r * math.cos(math.radians(a + (b - a) * i / n)), cy + ry * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)]


def star(cx, cy, r, inner=0.45):
    return [(cx + (r if i % 2 == 0 else r * inner) * math.sin(math.pi * i / 5), cy - (r if i % 2 == 0 else r * inner) * math.cos(math.pi * i / 5)) for i in range(10)]


# ---- the toolbar, 24 x 24 ----
def back(flip=False):
    p = Pic(24)
    pts = [(2.5, 11.5), (12, 2.8), (12, 7.6), (21.5, 7.6), (21.5, 15.4), (12, 15.4), (12, 20.2)]
    if flip:
        pts = [(24 - x, y) for x, y in pts]
    m = p.poly(pts, "8fc4ff", "1f62d0", 1)
    p.gloss(m, -2, -6, 26, 11.5, 0.38)
    return p


def reload():
    p = Pic(24)
    for a, tip in ((200, 1), (20, 1)):
        ring = arc(12, 11.5, 8.6, a, a + 118) + arc(12, 11.5, 4.9, a + 118, a)
        e = math.radians(a + 118)
        ox, oy = 12 + 6.75 * math.cos(e), 11.5 + 6.75 * math.sin(e)
        tx, ty = -math.sin(e), math.cos(e)
        head = [(ox + math.cos(e) * 4.6, oy + math.sin(e) * 4.6), (ox + tx * 6.2, oy + ty * 6.2), (ox - math.cos(e) * 4.6, oy - math.sin(e) * 4.6)]
        n = len(ring) // 2
        whole = ring[:n] + head + ring[n:]
        m = p.poly(whole, "8fe08a", "1c8a3a", 0.9)
        p.gloss(m, -2, -8, 26, 10, 0.3)
    return p


def stop():
    p = Pic(24)
    s = 4.0
    o = [(8, 2), (16, 2), (21.5, 7.5), (21.5, 15.5), (16, 21), (8, 21), (2.5, 15.5), (2.5, 7.5)]
    m = p.poly(o, "ff8f80", "c8202a", 1)
    p.gloss(m, -2, -8, 26, 11, 0.32)
    c = (12, 11.5)
    for d in (1, -1):
        p.line([(c[0] - s, c[1] - s * d), (c[0] + s, c[1] + s * d)], 2.8, "ffffff")
    return p


def house(size=24):
    k = size / 24
    p = Pic(size)
    q = lambda pts: [(x * k, y * k) for x, y in pts]
    p.box(16 * k, 3.4 * k, 18.6 * k, 10 * k, 0, "d07050", "a84a34", 1 * k)
    p.poly(q([(5, 10), (19, 10), (19, 20.5), (5, 20.5)]), "fff6dc", "ecd098", 1 * k)
    m = p.poly(q([(12, 2.4), (22.4, 12), (1.6, 12)]), "f08a6a", "c0402c", 1 * k)
    p.gloss(m, -2 * k, -6 * k, 26 * k, 9 * k, 0.25)
    p.box(10 * k, 14 * k, 14 * k, 20.5 * k, 0, "7a94e8", "3a50b0", 0.8 * k)
    return p


def favourite(on, size=24):
    k = size / 24
    p = Pic(size)
    m = p.poly(star(12 * k, 12.2 * k, 10.6 * k), "fff0a0" if on else "ffffff", "f0a010" if on else "c4c8d4", 1 * k, "22243a" if on else "5c6078")
    p.gloss(m, 0, -5 * k, 24 * k, 11.5 * k, 0.4)
    return p


def clock(size=24):
    k = size / 24
    p = Pic(size)
    p.oval(2.2 * k, 1.7 * k, 21.8 * k, 21.3 * k, "b8a0f0", "5a3cb4", 1 * k)
    p.oval(5 * k, 4.5 * k, 19 * k, 18.5 * k, "ffffff", "e4e6f4", 0.5 * k)
    for a in range(0, 360, 90):
        x, y = math.sin(math.radians(a)), math.cos(math.radians(a))
        p.line([(12 * k + x * 5.6 * k, 11.5 * k + y * 5.6 * k)] * 2, 1.4 * k, "7a7e98")
    p.line([(12 * k, 7 * k), (12 * k, 11.5 * k), (15.4 * k, 13.6 * k)], 1.7 * k, "22243a")
    return p


# ---- beside words, 16 x 16 ----
def globe(size=16, x=None):
    k = size / 16
    p = Pic(size)
    m = p.oval(1.4 * k, 1.2 * k, 14.6 * k, 14.4 * k, "8ad0ff", "1c58c0", 0.7 * k, "123070")
    for rx in (2.7, 5.6):
        for f in (1, -1):
            p.line([(8 * k + f * rx * k * math.sin(math.radians(t)), 7.8 * k - 6.6 * k * math.cos(math.radians(t))) for t in range(0, 181, 10)], 0.7 * k, "ffffff", 0.62, m)
    p.line([(1.4 * k, 7.8 * k), (14.6 * k, 7.8 * k)], 0.7 * k, "ffffff", 0.62, m)
    for y in (4.2, 11.4):
        p.line([(1.4 * k, y * k), (14.6 * k, y * k)], 0.7 * k, "ffffff", 0.55, m)
    p.gloss(m, 1 * k, -3 * k, 12 * k, 7 * k, 0.28)
    return p


def lock():
    p = Pic(16)
    ring = arc(8, 6, 4, 180, 360) + [(12, 9), (10, 9)] + arc(8, 6, 2, 360, 180) + [(6, 9), (4, 9)]
    p.poly(ring, "e4e6ee", "9a9eb0", 0.6)
    m = p.box(2.8, 7.2, 13.2, 14.4, 1, "ffe07a", "d89410", 0.7, "5a3a08")
    p.gloss(m, 0, 4, 16, 10.4, 0.35)
    p.oval(7, 9.2, 9, 11.2, "5a3a08")
    p.line([(8, 10.4), (8, 12.4)], 1, "5a3a08")
    return p


def paper():
    p = Pic(16)
    p.poly([(3, 1.4), (9.6, 1.4), (13, 4.8), (13, 14.2), (3, 14.2)], "ffffff", "dfe3f0", 0.7, "4a4e68")
    p.poly([(9.6, 1.4), (13, 4.8), (9.6, 4.8)], "b4bace", "c8cddd", 0.4, "4a4e68")
    for y, x in ((6.6, 11.2), (8.8, 11.2), (11, 9)):
        p.line([(5, y), (x, y)], 0.9, "5a86d8")
    return p


# ---- the start page's places, 48 x 48 ----
def frog():
    p = Pic(48)
    p.poly([(31, 32), (34, 29), (44.5, 39.5), (41.5, 43.5)], "e8b060", "a86a20", 1.2)
    m = p.oval(3.5, 3.5, 36.5, 36.5, "e8ecf6", "9aa2ba", 1.3)
    g = p.oval(7, 7, 33, 33, "d8f4ff", "9ad4f4", 0.8)
    # the frog behind the glass
    f, d = p.mask()
    d.ellipse((8.5 * K, 17 * K, 31.5 * K, 37 * K), fill=255)
    p.lay(ImageChops.multiply(f, g), "8ee06a", "35a040")
    for x in (13.6, 26.4):
        p.oval(x - 4.4, 11.5, x + 4.4, 20.3, "8ee06a", "5cc050")
        p.oval(x - 2.9, 13, x + 2.9, 18.8, "ffffff", "e8f0f0", 0.5)
        p.oval(x - 1.3, 14.4, x + 1.3, 18, "22243a")
    p.line(arc(20, 21.5, 6.6, 25, 155), 1.3, "1c5c2c")
    p.gloss(g, 4, -8, 32, 17, 0.4)
    return p


def news():
    p = Pic(48)
    p.poly([(38, 11), (44, 13), (43, 41), (36, 42)], "d8dce8", "a8aec4", 1.2)
    p.poly([(4.5, 6), (38, 6), (38, 42), (7, 42), (4.5, 39.5)], "ffffff", "e6e9f2", 1.2)
    p.box(8.5, 10, 34, 15.5, 0, "303452")
    p.box(8.5, 19, 20.5, 29, 0, "8ad0ff", "e8d8a0", 0.6)
    p.poly([(8.5, 29), (13, 23), (16, 26), (18, 24.5), (20.5, 27.5), (20.5, 29)], "3e9a50")
    for y in (20, 23, 26, 29):
        p.line([(24, y), (33.4, y)], 1.3, "8a90a8")
    for y, x in ((33, 33.4), (36, 33.4), (39, 26)):
        p.line([(9.2, y), (x, y)], 1.3, "8a90a8")
    return p


def first():
    """The first web site: a black cube of a workstation with a page on its screen."""
    p = Pic(48)
    p.poly([(16, 34), (32, 34), (35, 43), (13, 43)], "5a5e72", "33364a", 1.2)
    m = p.box(4.5, 5, 43.5, 35.5, 2, "6a6e84", "33364a", 1.2)
    p.gloss(m, -6, -12, 54, 14, 0.18)
    g = p.box(8, 8.5, 40, 31.5, 0.5, "f8faff", "d8e0f0", 0.6)
    p.box(8, 8.5, 40, 12, 0, "7a58d0", "5a3cb4")
    p.line([(11, 16), (24, 16)], 1.6, "22243a")
    for y, a, b in ((20.5, 11, 21), (24, 11, 18), (27.5, 11, 20)):
        p.line([(a, y), (b, y)], 1.3, "2a50e0")
    c = (31, 22)
    pts = [(c[0] + 5.6 * math.cos(math.radians(a)), c[1] + 5.6 * math.sin(math.radians(a))) for a in (90, 210, 330)]
    for x, y in pts:
        p.line([c, (x, y)], 1.1, "5a5e72")
        p.oval(x - 1.9, y - 1.9, x + 1.9, y + 1.9, "ffd060", "e89020", 0.5)
    p.oval(c[0] - 2.3, c[1] - 2.3, c[0] + 2.3, c[1] + 2.3, "8ad0ff", "2a68d0", 0.5)
    return p


def volume():
    """An encyclopedia, open."""
    p = Pic(48)
    p.poly([(2.8, 12), (45.2, 12), (45.2, 41), (27, 41), (24, 43), (21, 41), (2.8, 41)], "4a78d8", "24469a", 1.2)
    for f in (1, -1):
        q = lambda x, y: (24 + f * x, y)
        page = [q(0, 11), q(5, 7.6), q(11, 6.6), q(18, 8.4), q(18, 36.6), q(11, 34.8), q(5, 35.8), q(0, 39)]
        p.poly(page, "ffffff", "e2e6f0", 0.9)
        for y in (14, 18, 22, 26, 30):
            if f == 1 and y in (14, 18, 22):
                continue
            p.line([q(3.6, y - 0.6), q(8, y - 1.8), q(15, y - 1.6)], 1.3, "8a90a8")
    p.oval(29.5, 11.8, 38.5, 20.8, "8ad0ff", "2a68d0", 0.6)
    p.poly([(31, 15), (34, 13.5), (35.5, 15.5), (33.5, 17.5), (31.8, 17.2)], "5cc060")
    p.line([(24, 11.5), (24, 38)], 1, "7a80a0")
    return p


def compass():
    p = Pic(48)
    p.oval(20.5, 1.8, 27.5, 8.8, "f8dc88", "c08820", 1.2)
    m = p.oval(4.5, 6, 43.5, 45, "ffe49a", "b87c18", 1.2)
    f = p.oval(9, 10.5, 39, 40.5, "ffffff", "dfe6f4", 0.8)
    for a in range(0, 360, 30):
        s, c = math.sin(math.radians(a)), -math.cos(math.radians(a))
        r = 10.6 if a % 90 == 0 else 12
        p.line([(24 + s * r, 25.5 + c * r), (24 + s * 13, 25.5 + c * 13)], 1.3 if a % 90 == 0 else 0.9, "5a5e78")
    a = math.radians(38)
    s, c = math.sin(a), -math.cos(a)
    for f, top, bot in ((1, "ff8070", "d02030"), (-1, "9ab4f0", "3a58b8")):
        p.poly([(24 + f * s * 11, 25.5 + f * c * 11), (24 - c * 3.2, 25.5 + s * 3.2), (24 + c * 3.2, 25.5 - s * 3.2)], top, bot, 0.6)
    p.oval(22.4, 23.9, 25.6, 27.1, "fff0b0", "d09a20", 0.6)
    p.gloss(m, 6, 0, 42, 22, 0.25)
    return p


def radio():
    p = Pic(48)
    p.line([(33, 14), (42.5, 3)], 1.6, "4a4e68")
    p.oval(41, 1.5, 44, 4.5, "ff8070", "d02030", 0.5)
    m = p.box(3.5, 13, 44.5, 42, 5, "f08a6a", "b03a2c", 1.2)
    p.gloss(m, -4, 0, 52, 22, 0.22)
    p.oval(7.5, 17.5, 27.5, 37.5, "fff2d0", "e0c088", 0.9)
    for y in range(21, 36, 3):
        for x in range(11, 26, 3):
            if (x + 0.5 - 17.5) ** 2 + (y - 27.5) ** 2 < 62:
                p.oval(x - 0.4, y - 0.9, x + 1.4, y + 0.9, "7a4a34")
    p.box(31, 18.5, 41, 25.5, 1, "fff8dc", "f0d890", 0.7)
    p.line([(33, 23.6), (39, 23.6)], 0.8, "7a4a34")
    p.line([(35.5, 20), (35.5, 24.4)], 1.1, "d02030")
    for x in (33.3, 38.9):
        p.oval(x - 2.3, 30, x + 2.3, 34.6, "fff2d0", "c8a468", 0.7)
    return p


def shelf():
    p = Pic(48)
    x = 5
    for w, h, a, b in ((7, 30, "e87060", "a8302c"), (6, 26, "ffd868", "c88c1c"), (8, 32, "6ab0f4", "2458b8"), (6, 28, "7ed07a", "2c8a40")):
        p.box(x, 39 - h, x + w, 39, 0.8, a, b, 1.1)
        p.line([(x + 1.4, 39 - h + 5), (x + w - 1.4, 39 - h + 5)], 1.2, "ffffff", 0.75)
        p.line([(x + 1.4, 34), (x + w - 1.4, 34)], 1.2, "ffffff", 0.75)
        x += w + 1.2
    p.poly([(36, 12.5), (41.2, 10.8), (45, 37), (39.6, 39)], "b898f0", "5a3cb4", 1.1)
    p.box(2, 39.5, 46, 43.5, 1, "d8a868", "8a5a28", 1.1)
    return p


def disk():
    p = Pic(48)
    m = p.poly([(5, 5), (39.5, 5), (43.5, 9), (43.5, 43.5), (5, 43.5)], "7a86e0", "343a94", 1.3)
    p.gloss(m, -6, -10, 54, 18, 0.18)
    p.box(13, 5, 35, 18, 0, "eceef6", "a8aec4", 0.7)
    p.box(27.5, 7, 32, 16, 0, "4a50a8", "343a94", 0.4)
    p.box(10, 23.5, 38.5, 43.5, 0, "ffffff", "e6e9f2", 0.7)
    for y, x in ((28, 34.5), (32, 34.5), (36, 26)):
        p.line([(14, y), (x, y)], 1.4, "30a060")
    return p


def bulb():
    p = Pic(24)
    p.oval(1, -0.5, 23, 21.5, "fff4a0", "ffe060", alpha=0.35)
    m = p.poly(arc(12, 9, 7, 140, 400) + [(14.8, 16.4), (9.2, 16.4)], "fffce0", "ffcf40", 0.9)
    p.gloss(m, 5, 0, 16, 8, 0.6)
    p.box(9, 17, 15, 21.4, 1, "c8ccd8", "7a7e94", 0.8)
    p.line([(9.4, 19.2), (14.6, 19.2)], 0.7, "4a4e68")
    return p


def lens():
    p = Pic(24)
    p.poly([(14.6, 16.4), (16.6, 14.4), (22.4, 20.2), (20.2, 22.4)], "e8b060", "a86a20", 0.8)
    p.oval(2, 2, 18, 18, "e8ecf6", "8a92ac", 0.9)
    g = p.oval(4.4, 4.4, 15.6, 15.6, "e8f8ff", "8accf4", 0.5)
    p.gloss(g, 2, -3, 15, 9.5, 0.5)
    return p


# ---- the badge at the right of the toolbar: a lighthouse whose beam goes round
BADGE, TURNS = 44, 32


def badge(only=None, R=6):
    """The one at rest and TURNS pictures, side by side; `only` that one, R times as large (the icon)."""
    W = BADGE * R
    rnd = random.Random(4)
    stars = [(rnd.random() * W, rnd.random() * 24 * R, rnd.choice((0.35, 0.35, 0.5, 0.7)) * R, rnd.randint(120, 255), rnd.random()) for _ in range(26)]
    horizon = 31 * R
    lx, ly = 29 * R, 12.6 * R           # the lamp

    def light(im, m, colour, how=1.0):  # added, as light is
        g = ImageChops.multiply(Image.new("RGB", im.size, rgb(colour)), Image.merge("RGB", (m.point(lambda v: round(v * how)),) * 3))
        return ImageChops.add(im, g)

    def blank():
        m = Image.new("L", (W, W))
        return m, ImageDraw.Draw(m)

    strip = Image.new("RGB", (BADGE * TURNS, BADGE))
    for f in range(TURNS + 1) if only is None else [only]:
        turn = (f - 1) / TURNS
        a = 2 * math.pi * turn + math.pi            # from pointing left, towards us, right, away
        im = Image.new("RGB", (W, W))
        d = ImageDraw.Draw(im)
        sky = [(0, "16134a"), (0.45, "3b2a86"), (0.8, "8a55ae"), (1, "f0a08c")]
        for y in range(horizon):
            t = y / horizon
            for (p0, c0), (p1, c1) in zip(sky, sky[1:]):
                if t <= p1:
                    u = (t - p0) / (p1 - p0)
                    d.line([(0, y), (W, y)], fill=tuple(round(i + (j - i) * u) for i, j in zip(rgb(c0), rgb(c1))))
                    break
        for x, y, r, v, ph in stars:
            k = round(v * (0.75 + 0.25 * math.sin(2 * math.pi * (ph + turn * 2)))) if f else v
            d.ellipse((x - r, y - r, x + r, y + r), fill=(k, k, min(255, k + 20)))
        for y in range(horizon, W):
            t = (y - horizon) / (W - horizon)
            d.line([(0, y), (W, y)], fill=tuple(round(i + (j - i) * min(1, t * 1.6)) for i, j in zip(rgb("a868a0"), rgb("1a1858"))))
        for row, (base, amp, n, c) in enumerate(((33.2, 0.45, 5, "7c5aae"), (35.8, 0.6, 4, "5a48a4"), (38.8, 0.8, 3, "3c3690"), (42, 1.0, 2, "28266e"))):
            way = 1 if row % 2 else -1
            pts = [(x, (base + amp * math.sin(2 * math.pi * (n * x / W + way * (turn if f else 0)) + row * 1.7)) * R) for x in range(0, W + 1, 3)]
            d.polygon(pts + [(W, W), (0, W)], fill=rgb(c))
            d.line(pts, fill=tuple(min(255, v + 46) for v in rgb(c)), width=max(1, R // 3))
        near, side = math.sin(a) * -1, math.cos(a)  # near: 1 is towards us
        if f and near < 0.15:                       # behind the tower
            im = beam(im, lx, ly, side, near, R, W, light, blank)
        # the rock
        rock = [(14.5, 44), (17, 38.6), (20.5, 36.4), (23, 33.4), (28, 32), (34, 32.6), (37.5, 35.4), (41.5, 37.6), (44, 41), (44, 44)]
        d = ImageDraw.Draw(im)
        d.polygon([(x * R, y * R) for x, y in rock], fill=rgb("1c1a42"))
        d.polygon([(x * R, y * R) for x, y in ((23, 33.4), (28, 32), (34, 32.6), (31, 35), (25, 35.6), (20.5, 36.4))], fill=rgb("4c4488"))
        # the tower: lit from the left, two bands
        top, foot, yt, yf = 2.5, 4.3, 16.4, 33.4

        def half(y):
            return top + (foot - top) * max(0, (y - yt) / (yf - yt)) ** 1.25

        for y in range(round(yt * R), round(yf * R)):
            yy = y / R
            h = half(yy)
            band = 20.2 <= yy < 23.8 or 27.4 <= yy < 31
            for x in range(round((29 - h) * R), round((29 + h) * R)):
                u = (x / R - 29 + h) / (2 * h)
                k = 1.04 - 0.62 * max(0, u - 0.25) ** 1.1
                c = rgb("e2483c") if band else rgb("fff6e8")
                im.putpixel((x, y), tuple(min(255, round(v * k)) for v in c))
        d = ImageDraw.Draw(im)
        q = lambda *v: tuple(i * R for i in v)
        d.rectangle(q(27.9, 24.6, 29.1, 26.6), fill=rgb("2a2858"))
        d.rectangle(q(27.9, 17.4, 29.1, 19.2), fill=rgb("2a2858"))
        d.rounded_rectangle(q(25.2, 15.2, 32.8, 16.8), 0.5 * R, fill=rgb("2c2a5c"))     # the gallery
        d.rectangle(q(26.9, 10.4, 31.1, 15.2), fill=rgb("ffe9a0"))
        for x in (26.9, 28.9, 30.8):
            d.rectangle(q(x, 10.4, x + 0.35, 15.2), fill=rgb("2c2a5c"))
        d.pieslice(q(26.2, 7.2, 31.8, 13.4), 180, 360, fill=rgb("c8382e"))
        d.ellipse(q(28.5, 5.7, 29.5, 7.5), fill=rgb("c8382e"))
        m, md = blank()                             # the lamp's own glow
        g = 4.2 if not f else 4.2 + 4.5 * max(0, near) ** 6
        md.ellipse((lx - g * R, ly - g * R, lx + g * R, ly + g * R), fill=255)
        im = light(im, m.filter(ImageFilter.GaussianBlur(g * R / 2.2)), "ffd870", 0.75 if not f else 0.7 + 0.3 * max(0, near) ** 6)
        if f and near >= 0.15:
            im = beam(im, lx, ly, side, near, R, W, light, blank)
        if only is not None:
            return im
        small = im.resize((BADGE, BADGE), Image.LANCZOS)
        if f == 0:
            first = small
        else:
            strip.paste(small, ((f - 1) * BADGE, 0))
    out = Image.new("RGB", (BADGE * (TURNS + 1), BADGE))
    out.paste(first, (0, 0))
    out.paste(strip, (BADGE, 0))
    return out


def beam(im, lx, ly, side, near, R, W, light, blank):
    far = 62 * R
    ex, ey = lx + side * far, ly + (near * 0.30 + 0.10) * far * (0.5 + abs(near) * 0.5)
    spread = (5.5 + 6 * max(0, near) + 3 * abs(near)) * R
    dx, dy = ex - lx, ey - ly
    n = math.hypot(dx, dy) or 1
    nx, ny = -dy / n, dx / n
    m, d = blank()
    for k, v in ((1.5, 60), (1.0, 110), (0.5, 160)):
        d.polygon([(lx + nx * R * 0.9, ly + ny * R * 0.9), (ex + nx * spread * k, ey + ny * spread * k),
                   (ex - nx * spread * k, ey - ny * spread * k), (lx - nx * R * 0.9, ly - ny * R * 0.9)], fill=v)
    fade = Image.new("L", (W, 1))
    reach = 40 * R * max(0.35, abs(side))
    fade.putdata([round(255 * max(0, 1 - abs(x - lx) / reach) ** 0.8) for x in range(W)])
    m = ImageChops.multiply(m.filter(ImageFilter.GaussianBlur(R * 0.7)), fade.resize((W, W)))
    im = light(im, m, "ffd478", (1 - 0.35 * max(0, near) ** 3) if near > -0.3 else 0.95 + near * 0.5)
    if -0.6 < near < 0.6:                     # where it falls on the sea
        m, d = blank()
        cx, cy = lx + side * 25 * R, (36.5 + 4 * near) * R
        d.ellipse((cx - 9 * R, cy - 1.8 * R, cx + 9 * R, cy + 1.8 * R), fill=170)
        im = light(im, m.filter(ImageFilter.GaussianBlur(R * 1.2)), "ffcc70", 0.6 * (1 - abs(near) / 0.6) ** 0.5)
    return im


# ---- the banners ----
SKIES = {
    "morning": dict(sky=("5a78c8", "f0b8a8", "ffe6b8"), far=("9a88b8", "c89ab0"), hills=(("7a82b0", "9a90b4"), ("4f7a78", "6a9480"), ("2f5f50", "447a58")),
                    ball=(0.72, 0.62, 30, "fff4d0", "ffdc90"), glow="ffe8b0", water=("e8b8a8", "7a90b8"), stars=0),
    "day": dict(sky=("2f7ad8", "7cc0f4", "d8f0ff"), far=("8ab4dc", "a8cce4"), hills=(("6aa0c0", "8ab8b8"), ("4fa060", "7cc068"), ("2c7a44", "54a04c")),
                ball=(0.80, 0.30, 24, "fffbe0", "ffe878"), glow="fff8c8", water=("8cd0f0", "2f80c8"), stars=0),
    "night": dict(sky=("141238", "3a2a78", "8a5aa8"), far=("44357a", "5a4490"), hills=(("352c68", "4a3a80"), ("241f50", "342c66"), ("151336", "221e4a")),
                  ball=(0.78, 0.30, 22, "fffdf0", "e4e0f4"), glow="b8a8f0", water=("6a4a98", "1c1846"), stars=170),
}


def banner(which, w=860, h=150):
    s = SKIES[which]
    R = 3
    W, H = w * R, h * R
    rnd = random.Random(9)

    def ramp(cols, x0, y0, x1, y1):
        g = Image.new("RGB", (1, y1 - y0))
        cs = [rgb(c) for c in cols]
        for y in range(y1 - y0):
            t = y / max(1, y1 - y0 - 1) * (len(cs) - 1)
            i = min(int(t), len(cs) - 2)
            g.putpixel((0, y), tuple(round(a + (b - a) * (t - i)) for a, b in zip(cs[i], cs[i + 1])))
        return g.resize((x1 - x0, y1 - y0))

    im = ramp(s["sky"], 0, 0, W, H)
    d = ImageDraw.Draw(im)
    for _ in range(s["stars"]):
        x, y, r = rnd.random() * W, rnd.random() ** 1.5 * H * 0.72, rnd.choice((1.2, 1.2, 1.8, 2.6))
        v = rnd.randint(150, 255)
        d.ellipse((x - r, y - r, x + r, y + r), fill=(v, v, 255))

    def blend(m, colour):
        im.paste(Image.new("RGB", im.size, rgb(colour)), (0, 0), m)

    bx, by, br = s["ball"][0] * W, s["ball"][1] * H, s["ball"][2] * R
    for r, a in ((5.0, 40), (3.0, 60), (1.8, 80)):
        m = Image.new("L", im.size)
        ImageDraw.Draw(m).ellipse((bx - br * r, by - br * r, bx + br * r, by + br * r), fill=a)
        blend(m.filter(ImageFilter.GaussianBlur(br * r / 3)), s["glow"])
    m = Image.new("L", im.size)
    ImageDraw.Draw(m).ellipse((bx - br, by - br, bx + br, by + br), fill=255)
    im.paste(ramp(s["ball"][3:5], 0, 0, W, round(2 * br)).resize((W, H)), (0, 0), m)
    if which == "night":                        # the moon's seas
        for dx, dy, r in ((-0.35, -0.2, 0.22), (0.3, 0.3, 0.28), (0.25, -0.42, 0.14)):
            m2 = Image.new("L", im.size)
            ImageDraw.Draw(m2).ellipse((bx + (dx - r) * br, by + (dy - r) * br, bx + (dx + r) * br, by + (dy + r) * br), fill=90)
            blend(m2.filter(ImageFilter.GaussianBlur(R)), "b0a8d0")
    # clouds
    if which != "night":
        m = Image.new("L", im.size)
        c = ImageDraw.Draw(m)
        for cx, cy, k in ((0.47, 0.24, 1.0), (0.63, 0.40, 0.6), (0.94, 0.52, 0.8)):
            for dx, dy, r in ((-46, 5, 12), (-28, -1, 17), (-6, -7, 21), (18, -2, 17), (38, 5, 12)):
                x, y, r = cx * W + dx * k * R, cy * H + dy * k * R, r * k * R
                c.ellipse((x - r, y - r, x + r, y + r), fill=215)
            c.rectangle((cx * W - 58 * k * R, cy * H + 8 * k * R, cx * W + 52 * k * R, cy * H + 40 * k * R), fill=0)
        blend(m.filter(ImageFilter.GaussianBlur(R * 1.2)), "ffffff")

    # mountains far off, then hills
    def ridge(base, tall, waves, jag=0, seed=1):
        q = random.Random(seed)
        ph = [q.random() * 6.3 for _ in waves]
        out = []
        for x in range(0, W + 1, 2):
            t = x / W * 6.283
            y = sum(math.sin(t * f + p) * a for (f, a), p in zip(waves, ph))
            if jag:
                y += (abs((x / W * jag) % 1 - 0.5) * 2 - 0.5) * 1.5
            out.append((x, (base - tall * y) * H))
        return out

    def ground(line, cols):
        m = Image.new("L", im.size)
        ImageDraw.Draw(m).polygon(line + [(W, H), (0, H)], fill=255)
        top = max(0, int(min(y for _, y in line)))
        g = Image.new("RGB", im.size)
        g.paste(ramp(cols, 0, 0, W, H - top), (0, top))
        im.paste(g, (0, 0), m)

    ground(ridge(0.68, 0.09, ((3, 0.4), (7, 0.3)), 9, 4), s["far"])
    ground(ridge(0.76, 0.05, ((2, 0.9), (5, 0.5)), 0, 7), s["hills"][0])
    # a lake between the hills
    wy = int(0.80 * H)
    im.paste(ramp(s["water"], 0, 0, W, H - wy), (0, wy))
    d = ImageDraw.Draw(im)
    for _ in range(70):
        y = wy + 4 + rnd.random() ** 1.4 * (H - wy)
        x = bx + (rnd.random() - 0.5) * (60 + (y - wy) * 3) * R * 0.8
        n = (4 + rnd.random() * 12) * R
        d.line((x - n, y, x + n, y), fill=rgb(s["ball"][4]), width=max(1, R // 2))
    # the near shore: left and right, a lake view between
    near = [(x, y + H * 0.30 * math.exp(-((x / W - 0.70) / 0.17) ** 2)) for x, y in ridge(0.84, 0.05, ((1.5, 0.8), (4, 0.6)), 0, 3)]
    ground(near, s["hills"][1])
    q = random.Random(5)

    def tree(x, y, k, cols):
        m = Image.new("L", im.size)
        c = ImageDraw.Draw(m)
        for i in range(3):
            c.polygon([(x, y - (30 - i * 7) * k), (x - (6 + i * 3) * k, y - (14 - i * 7) * k), (x + (6 + i * 3) * k, y - (14 - i * 7) * k)], fill=255)
        c.rectangle((x - 1.4 * k, y - 2 * k, x + 1.4 * k, y + 4 * k), fill=255)
        im.paste(ramp(cols, 0, 0, W, H), (0, 0), m)

    front = ridge(0.95, 0.04, ((2.5, 0.8), (6, 0.5)), 0, 11)
    for _ in range(44):
        i = q.randrange(len(near))
        if 0.56 < near[i][0] / W < 0.86:
            continue
        tree(near[i][0], near[i][1] + q.random() * 14 * R, (0.5 + q.random() * 0.45) * R, s["hills"][2])
    ground(front, s["hills"][2])
    return im.resize((w, h), Image.LANCZOS)


SMALL = {
    "back": back, "forward": lambda: back(True), "reload": reload, "stop": stop, "home": house, "star": lambda: favourite(False),
    "starred": lambda: favourite(True), "history": clock,
    "globe16": globe, "lock16": lock, "page16": paper, "home16": lambda: house(16), "star16": lambda: favourite(True, 16), "history16": lambda: clock(16),
    "frog": frog, "news": news, "first": first, "volume": volume, "compass": compass, "radio": radio, "shelf": shelf, "disk": disk,
    "bulb": bulb, "lens": lens,
}


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    os.makedirs(argv[1], exist_ok=True)
    for name, f in SMALL.items():
        p = f()
        p.small(p.w > 16).save(os.path.join(argv[1], name + ".png"), optimize=True)
    badge().save(os.path.join(argv[1], "badge.png"), optimize=True)
    for name in SKIES:
        banner(name).save(os.path.join(argv[1], name + ".jpg"), quality=90, subsampling=0, progressive=False)


if __name__ == "__main__":
    main(sys.argv)
