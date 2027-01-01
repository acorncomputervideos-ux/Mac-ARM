#!/usr/bin/env python3
"""The Control Strip's smooth pictures (2.0), for Porcelain and Nocturne:
original artwork, 20 x 18 with soft edges, drawn with Pillow sixteen times as
large and made smaller. The older looks keep the pixel ones (strip_art.h).

    stripart.py > src/ui/strip_smooth.h
    stripart.py preview OUT.png
"""
import math
import sys

from PIL import Image, ImageChops, ImageDraw

W, H, K = 20, 18, 16
NAMES = "PROGRAMS SOUND NETWORK SHARING DISK ACTIVITY THEME PICTURE KEYBOARD CAMERA CAT SLEEP".split()
INK, PALE = [(70, 66, 112), (206, 200, 244)], [(214, 212, 232), (92, 82, 150)]     # by day, by night


class Pic:
    def __init__(self, night):
        self.im, self.night = Image.new("RGBA", (W * K, H * K)), night
        self.ink, self.pale = INK[night], PALE[night]

    def mask(self):
        m = Image.new("L", self.im.size)
        return m, ImageDraw.Draw(m)

    def lay(self, m, top, low=None):
        """Colour through a mask, lighter above."""
        low = low or top
        g = Image.new("RGBA", (1, H * K))
        box = m.getbbox() or (0, 0, 1, 1)
        for y in range(H * K):
            t = min(max((y - box[1]) / max(1, box[3] - box[1]), 0), 1)
            g.putpixel((0, y), tuple(int(a + (b - a) * t) for a, b in zip(top, low)) + (255,))
        g = g.resize(self.im.size)
        g.putalpha(m)
        self.im = Image.alpha_composite(self.im, g)

    def box(self, x, y, w, h, r, top, low=None, hole=None):
        m, d = self.mask()
        d.rounded_rectangle([x * K, y * K, (x + w) * K - 1, (y + h) * K - 1], r * K, fill=255)
        if hole:
            d.rounded_rectangle([(x + hole) * K, (y + hole) * K, (x + w - hole) * K - 1, (y + h - hole) * K - 1], max(0, r - hole) * K, fill=0)
        self.lay(m, top, low)

    def disc(self, x, y, r, top, low=None, ry=None):
        m, d = self.mask()
        ry = ry or r
        d.ellipse([(x - r) * K, (y - ry) * K, (x + r) * K, (y + ry) * K], fill=255)
        self.lay(m, top, low)

    def poly(self, pts, top, low=None, soft=0):
        m, d = self.mask()
        p = [(x * K, y * K) for x, y in pts]
        d.polygon(p, fill=255)
        if soft:
            d.line(p + p[:2], fill=255, width=int(soft * 2 * K), joint="curve")
            for x, y in p:
                d.ellipse([x - soft * K, y - soft * K, x + soft * K, y + soft * K], fill=255)
        self.lay(m, top, low)

    def line(self, pts, w, c):
        m, d = self.mask()
        p = [(x * K, y * K) for x, y in pts]
        d.line(p, fill=255, width=int(w * K), joint="curve")
        for x, y in (p[0], p[-1]):
            d.ellipse([x - w * K / 2, y - w * K / 2, x + w * K / 2, y + w * K / 2], fill=255)
        self.lay(m, c)

    def arc(self, x, y, r, a0, a1, w, c):
        self.line([(x + r * math.cos(math.radians(a)), y + r * math.sin(math.radians(a))) for a in range(a0, a1 + 1, 4)], w, c)


def programs(p):
    for x, y, a, b in ((2, 1.5, (122, 172, 255), (62, 104, 232)), (10.8, 1.5, (255, 214, 104), (244, 160, 40)),
                       (2, 9.7, (255, 142, 160), (226, 62, 104)), (10.8, 9.7, (124, 224, 160), (40, 168, 104))):
        p.box(x, y, 7.2, 7.2, 2.1, a, b)


def sound(p):
    p.poly([(2.6, 6.6), (5.2, 6.6), (9.4, 3), (9.4, 15), (5.2, 11.4), (2.6, 11.4)], p.ink, soft=.8)
    for r in (3.2, 6, 8.8):
        p.arc(9.6, 9, r, -42, 42, 1.5, (138, 108, 246) if r < 8 else (186, 166, 250) if not p.night else (112, 92, 206))


def network(p):
    p.disc(10, 9, 7.6, (126, 184, 255), (52, 92, 226))
    w = (236, 244, 255)
    p.line([(2.8, 9), (17.2, 9)], .9, w)
    for r in (3.4,):
        m, d = p.mask()
        d.ellipse([(10 - r) * K, 1.6 * K, (10 + r) * K, 16.4 * K], outline=255, width=int(.9 * K))
        p.lay(m, w)
    p.line([(10, 1.8), (10, 16.2)], .9, w)
    for y, h in ((5.2, 5.9), (12.8, 5.9)):
        p.line([(10 - h, y), (10 + h, y)], .8, w)


def sharing(p):
    p.box(1.6, 3, 8, 5, 1.6, (150, 136, 246))
    p.box(1.6, 4.8, 15.4, 10.6, 1.9, (172, 160, 255), (108, 88, 226))
    w = (255, 255, 255)
    p.line([(7.2, 10.2), (11.8, 7.9)], 1, w)
    p.line([(7.2, 10.2), (11.8, 12.5)], 1, w)
    for x, y in ((7, 10.2), (11.9, 7.8), (11.9, 12.6)):
        p.disc(x, y, 1.5, w)


def disk(p):
    p.poly([(4.6, 2.2), (12.2, 2.2), (15.2, 5.2), (15.2, 15.8), (4.6, 15.8)], (92, 98, 150), (54, 56, 100), soft=.9)
    for x in (5.6, 7.7, 9.8):
        p.box(x, 2.8, 1.3, 3.2, .3, (255, 206, 92))
    p.box(5.2, 8.4, 9.4, 6.4, .9, (250, 250, 255), (224, 226, 244))
    p.box(6.6, 10, 6.6, 1.1, .5, (236, 84, 110))
    p.box(6.6, 12.1, 4.4, 1.1, .5, (160, 164, 196))


def activity(p):                                        # the graph is drawn on it (ctlstrip.c)
    p.box(1, 1.5, 18, 15, 3, *(((74, 70, 124), (30, 28, 62)) if not p.night else ((140, 130, 206), (98, 88, 166))))
    p.box(2, 2.5, 16, 13, 2.1, (30, 30, 62), (18, 18, 42))


def theme(p):
    m, d = p.mask()
    d.ellipse([1.4 * K, 1.8 * K, 18.4 * K, 16.4 * K], fill=255)
    d.ellipse([10.6 * K, 10.6 * K, 14.2 * K, 14 * K], fill=0)
    d.ellipse([12.8 * K, 12.4 * K, 20 * K, 19 * K], fill=0)
    p.lay(m, (246, 214, 170), (222, 168, 116))
    for x, y, c in ((5.4, 9.6, (236, 72, 110)), (7.4, 5.5, (250, 176, 40)), (11.8, 4.7, (64, 184, 110)), (15.2, 7.6, (70, 120, 240))):
        p.disc(x, y, 1.55, c)


def picture(p):
    p.box(1.2, 2, 17.6, 14, 2.6, (255, 255, 255), (232, 232, 246))
    m, d = p.mask()
    d.rounded_rectangle([2.5 * K, 3.3 * K, 17.5 * K, 14.7 * K], 1.5 * K, fill=255)
    p.lay(m, (132, 184, 255), (206, 214, 255))
    for pts, a, b in (([(0, 15.5), (6.4, 7.4), (13, 15.5)], (128, 104, 236), (96, 72, 206)), ([(7, 15.5), (13.4, 9.6), (20, 15.5)], (238, 126, 170), (214, 88, 150))):
        h, e = p.mask()
        e.polygon([(x * K, y * K) for x, y in pts], fill=255)
        p.lay(ImageChops.multiply(h, m), a, b)
    p.disc(13.8, 6.2, 1.5, (255, 226, 120))
    p.box(1.2, 2, 17.6, 14, 2.6, p.pale, hole=.7)


def keyboard(p):
    p.box(.9, 4, 18.2, 10.6, 2.3, (252, 252, 255), (222, 222, 238))
    p.box(.9, 4, 18.2, 10.6, 2.3, p.pale if not p.night else (150, 142, 206), hole=.7)
    for x in range(5):
        for y in range(2):
            p.box(2.9 + x * 3, 5.9 + y * 2.5, 2.1, 1.6, .5, (122, 116, 170))
    p.box(5.9, 10.9, 8.1, 1.6, .6, (138, 108, 246))


def camera(p):
    p.box(6.4, 2.2, 7.2, 4, 1.4, (104, 98, 152))
    p.box(1.2, 4.3, 17.6, 11.6, 2.6, (112, 106, 162), (66, 62, 110))
    p.disc(10, 10.1, 4.5, (238, 238, 250))
    p.disc(10, 10.1, 3.5, (88, 150, 255), (44, 60, 190))
    p.disc(8.9, 8.8, 1.1, (214, 234, 255))
    p.disc(16.2, 6.8, .8, (255, 200, 84))


def cat(p):
    c, lo = ((40, 38, 58), (26, 24, 40)) if not p.night else ((116, 106, 176), (84, 76, 142))
    for s in (1, -1):
        x = lambda v: 10 + s * v
        p.poly([(x(6.4), 8.4), (x(6.3), 2.2), (x(1.6), 5.2)], c, soft=.5)
        p.poly([(x(5.4), 6.4), (x(5.4), 3.8), (x(3.4), 5.2)], (226, 132, 156))
    p.disc(10, 10.2, 7.2, c, lo, ry=6)
    for s in (1, -1):
        p.disc(10 + s * 3, 9.6, 1.75, (255, 224, 92))
        p.disc(10 + s * 3, 9.6, .6, (20, 18, 32), ry=1.4)
        p.line([(10 + s * 4.6, 12.7), (10 + s * 9, 12.2)], .5, p.ink)
        p.line([(10 + s * 4.6, 13.5), (10 + s * 8.7, 14.2)], .5, p.ink)
    p.poly([(9.1, 12), (10.9, 12), (10, 13)], (240, 150, 170), soft=.2)


def sleep(p):
    m, d = p.mask()
    d.ellipse([2.4 * K, 2 * K, 16.8 * K, 16.4 * K], fill=255)
    d.ellipse([7.2 * K, -.4 * K, 19.6 * K, 12 * K], fill=0)
    p.lay(m, (255, 220, 120), (240, 164, 44))
    for x, y, r in ((12.4, 5.2, 2.1), (16.6, 9.2, 1.4)):
        p.poly([(x + r * (1 if i % 2 == 0 else .34) * math.sin(i * math.pi / 4), y - r * (1 if i % 2 == 0 else .34) * math.cos(i * math.pi / 4)) for i in range(8)], (150, 122, 250) if not p.night else (214, 200, 255))


def pictures(night):
    out = []
    for n in NAMES:
        p = Pic(night)
        globals()[n.lower()](p)
        # made smaller with the colours weighed by how solid they are
        out.append(p.im.convert("RGBa").resize((W, H), Image.BOX).convert("RGBA"))
    return out


if len(sys.argv) > 2:
    sheet = Image.new("RGB", (12 * 26, 52), (242, 241, 248))
    sheet.paste((46, 37, 86), (0, 26, 12 * 26, 52))
    for n in range(2):
        for i, im in enumerate(pictures(n)):
            sheet.paste(im, (i * 26 + 3, n * 26 + 4), im)
    sheet.resize((sheet.width * 5, sheet.height * 5), Image.NEAREST).save(sys.argv[2])
else:
    print("#pragma once\n/* Made by tools/stripart.py: the Control Strip's smooth pictures, by day and by\n * night (original artwork). 0xAARRGGBB. */")
    print("#define SMOOTH_W %d\n#define SMOOTH_H %d" % (W, H))
    print("static const uint32_t smooth_pics[2][STRIP_NTILES][SMOOTH_W * SMOOTH_H] = {")
    for n in range(2):
        print("    {")
        for name, im in zip(NAMES, pictures(n)):
            print("    [STRIP_%s] = {" % name)
            px = ["0x%x" % (a << 24 | r << 16 | g << 8 | b) if a else "0" for r, g, b, a in im.get_flattened_data()]
            for i in range(0, len(px), W):
                print("        " + ",".join(px[i:i + W]) + ",")
            print("    },")
        print("    },")
    print("};")
