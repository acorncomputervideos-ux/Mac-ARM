#!/usr/bin/env python3
"""Things in the rooms and in his pockets (original pixel art; docs/TESSEL.md).
    python3 apps/tessel/props.py OUT.png"""
import math
import sys

import numpy as np
from PIL import Image, ImageDraw


class Bit:
    """A small picture with nothing behind it."""
    def __init__(self, w, h):
        self.im = Image.new("RGBA", (w, h))
        self.d = ImageDraw.Draw(self.im)

    def r(self, x, y, w, h, c, up=0, dn=0):
        self.d.rectangle((x, y, x + w - 1, y + h - 1), fill=self.c(c))
        if up:
            self.d.line((x, y, x + w - 1, y), fill=self.c(up)), self.d.line((x, y, x, y + h - 1), fill=self.c(up))
        if dn:
            self.d.line((x, y + h - 1, x + w - 1, y + h - 1), fill=self.c(dn)), self.d.line((x + w - 1, y, x + w - 1, y + h - 1), fill=self.c(dn))
        return self

    @staticmethod
    def c(v):
        return (v >> 16, v >> 8 & 255, v & 255, 255)

    def o(self, x0, y0, x1, y1, c):
        self.d.ellipse((x0, y0, x1, y1), fill=self.c(c))
        return self

    def p(self, c, *pts):
        self.d.polygon(pts, fill=self.c(c))
        return self

    def l(self, c, *pts, w=1):
        self.d.line(pts, fill=self.c(c), width=w)
        return self

    def t(self, c, *pts):
        for q in pts:
            if 0 <= q[0] < self.im.width and 0 <= q[1] < self.im.height:
                self.im.putpixel(q, self.c(c))
        return self

    def ink(self, c=0x18121c):
        """A dark line round it."""
        a = np.array(self.im)
        on = a[..., 3] > 0
        q = np.zeros_like(on)
        q[1:] |= on[:-1]
        q[:-1] |= on[1:]
        q[:, 1:] |= on[:, :-1]
        q[:, :-1] |= on[:, 1:]
        a[q & ~on] = self.c(c)
        self.im = Image.fromarray(a)
        return self


G, GD, GL = 0xd8a840, 0x8c6420, 0xf8dc80
W0, W1, W2 = 0xf8f4e8, 0xd8d0c0, 0x9c9488


def paper(c=W0, tilt=0):
    b = Bit(20, 20)
    b.p(c, (4 + tilt, 2), (15 + tilt, 2), (16, 17), (3, 17)).l(W2, (3, 17), (16, 17))
    return b


def items():
    d = {}
    b = Bit(20, 20)
    d["watch"] = b.o(4, 5, 16, 17, GD).o(4, 4, 15, 16, G).o(6, 6, 13, 14, W0).l(0x201820, (10, 10), (10, 7)).l(0x201820, (10, 10), (12, 11)).r(9, 1, 2, 3, G).l(GL, (5, 7), (7, 5)).l(GD, (12, 1), (18, 2)).t(GL, (14, 1), (17, 3)).ink()
    b = paper(0xf0e0a0)
    b.r(5, 4, 9, 2, 0xb83c30)
    for y, w in ((8, 9), (10, 7), (12, 9), (14, 5)):
        b.r(5, y, w, 1, 0x504840)
    d["telegram"] = b.ink()
    b = Bit(20, 20)
    d["cocoa"] = b.r(6, 6, 8, 12, 0x2c6c5c, 0x5ca894, 0x183c34).r(7, 2, 6, 4, 0xc8c8d0, 0xf8f8ff, 0x707078).r(6, 10, 8, 2, 0xd8c090).t(0xffffff, (7, 8)).ink()
    b = Bit(20, 20)
    d["glass"] = b.p(0xa8c8d8, (5, 2), (14, 2), (13, 17), (6, 17)).r(7, 13, 6, 3, 0xd8b860).l(0xf4fcff, (6, 3), (7, 15)).l(0x5c7c94, (13, 3), (12, 16)).l(0xf4fcff, (5, 2), (14, 2)).ink()
    b = Bit(20, 20)
    d["cake"] = b.p(0xc88c48, (2, 9), (13, 5), (17, 9), (17, 16), (2, 16)).p(0xf8f8ff, (2, 9), (13, 4), (17, 8), (17, 10), (2, 11)).t(0x4c2c18, (5, 13), (8, 14), (11, 12), (14, 14), (7, 12)).l(0x8c5828, (2, 16), (17, 16)).ink()
    b = Bit(20, 20)
    b.d.ellipse((3, 3, 12, 12), outline=b.c(G))
    d["monocle"] = b.o(4, 4, 11, 11, 0xb8d8e8).l(0xffffff, (6, 7), (8, 5)).l(0x302838, (11, 11), (14, 14), (12, 17), (16, 18), w=1).ink()
    b = Bit(20, 20)
    b.p(0xe8e0d0, (4, 6), (15, 6), (16, 18), (3, 18)).l(0xffffff, (4, 6), (3, 17)).l(0xc04058, (5, 9), (14, 9)).l(0xc04058, (5, 12), (15, 12)).l(0xc04058, (4, 15), (15, 15))
    d["drops"] = b.o(5, 1, 9, 6, 0xf0c040).o(9, 2, 13, 6, 0xf07050).t(0xfff0c0, (6, 2), (10, 3)).ink()
    b = paper()
    b.r(5, 4, 5, 1, 0x3c5c8c)
    for y in (7, 9, 11, 13):
        b.r(5, y, 9 - y % 3, 1, 0x706860)
    d["report"] = b.o(10, 11, 14, 15, 0xc03838).ink()
    b = Bit(20, 20)
    d["revolver"] = b.r(1, 5, 13, 3, 0x5c6474, 0x98a4b8, 0x343a48).r(9, 5, 6, 6, 0x4c5464, 0x8490a4, 0x282c38).p(0x7c4828, (13, 9), (17, 9), (19, 17), (15, 17)).l(0xa86c40, (13, 9), (15, 16)).l(0x343a48, (10, 12), (12, 13), (13, 11)).t(0x60a058, (3, 8), (4, 9), (11, 11)).ink()
    b = Bit(20, 20)
    b.d.ellipse((2, 6, 8, 12), outline=b.c(G))
    b.d.ellipse((3, 7, 7, 11), outline=b.c(GD))
    d["key"] = b.r(9, 8, 9, 2, G, GL).r(14, 10, 1, 3, G).r(17, 10, 1, 3, GD).ink()
    b = paper(0xa8b4dc)
    for y in (4, 6, 8, 10, 12):
        b.r(5, y, 9 - y % 4, 1, 0x34407c)
    d["carbon"] = b.ink()
    b = Bit(20, 20)
    d["harmonia"] = b.p(G, (3, 17), (5, 8), (10, 2), (15, 8), (17, 17)).l(GL, (4, 16), (6, 8), (10, 3)).o(6, 7, 14, 15, W0).l(0x201820, (10, 11), (7, 11)).l(0x201820, (10, 11), (12, 9)).o(8, 8, 9, 9, 0x101010).r(2, 17, 16, 2, GD).ink()
    b = paper()
    for y in (4, 6, 8, 10):
        b.r(5, y, 9 - y % 4, 1, 0x302830)
    d["order"] = b.t(0xc83030, (8, 5), (11, 9)).r(9, 14, 5, 1, 0x302830).ink()
    b = Bit(20, 20)
    d["bbc"] = b.r(2, 5, 16, 11, W0, 0xffffff, W2).l(W2, (2, 5), (10, 11), (17, 5)).r(14, 6, 3, 3, 0xb83040).ink()
    b = paper()
    d["sample"] = b.r(5, 4, 9, 1, 0x302830).r(5, 6, 7, 1, 0x302830).t(0xc83030, (9, 7)).ink()
    b = Bit(20, 20)
    d["blotter"] = b.p(0xe8a0a8, (2, 6), (15, 4), (18, 14), (5, 17)).l(0x207848, (6, 10), (8, 8), (9, 12), (11, 9), (14, 10)).l(0xf8c8cc, (2, 6), (15, 4)).ink()
    b = Bit(20, 20)
    d["ticket"] = b.p(0xe8a860, (2, 7), (16, 4), (18, 13), (4, 16)).l(0x5c2c18, (6, 9), (13, 8)).l(0x5c2c18, (7, 12), (15, 10)).o(3, 10, 5, 12, 0x302020).ink()
    b = Bit(20, 20)
    b.r(3, 3, 13, 9, 0x88b890, 0xc8e8c8, 0x406848).r(5, 5, 9, 1, 0x305c3c).o(8, 6, 11, 9, 0x305c3c)
    d["bonds"] = b.r(5, 9, 12, 9, 0x7c2838, 0xb85060, 0x481420).r(8, 11, 6, 1, GL).o(9, 13, 12, 16, GL).ink()
    b = Bit(20, 20)
    d["trumpet"] = b.p(0xc84838, (2, 8), (16, 3), (16, 17), (2, 12)).l(0xf08870, (2, 8), (16, 3)).l(0x7c2018, (2, 12), (16, 17)).r(16, 2, 2, 16, G, GL).r(0, 8, 2, 5, 0x302830).ink()
    b = Bit(20, 20)
    b.r(3, 2, 13, 16, 0xe8dcb0, 0xfffff0, W2).r(5, 4, 9, 2, 0x2c6c4c)
    for y in (8, 10, 12, 14):
        b.r(5, y, 5, 1, 0x605848).r(12, y, 2, 1, 0xb04030)
    d["waybill"] = b.ink()
    b = Bit(20, 20)
    d["card"] = b.p(W0, (3, 7), (17, 4), (18, 14), (5, 17)).l(0x207848, (7, 10), (10, 9), (14, 9)).l(0x207848, (8, 13), (13, 12)).o(2, 2, 5, 5, 0x8c58c8).o(4, 1, 7, 4, 0xa878e0).t(GL, (4, 4)).ink()
    b = Bit(20, 20)
    b.r(4, 3, 12, 15, 0x7c2430, 0xb85060, 0x481018).r(6, 5, 8, 4, GL)
    d["diary"] = b.r(15, 4, 2, 13, W0).ink()
    b = paper(0xf0c868)
    d["handbill"] = b.r(5, 4, 9, 2, 0xa02038).p(0xa02038, (6, 16), (9, 8), (13, 16)).o(8, 7, 11, 10, 0x302030).r(7, 6, 5, 1, 0x302030).ink()
    b = Bit(20, 20)
    d["hairpin"] = b.l(0x9c7430, (4, 15), (14, 5), w=2).l(0xe8c060, (7, 17), (16, 8), w=2).l(0xf8e090, (13, 4), (16, 5), (17, 8), w=2).ink()
    b = Bit(20, 20)
    d["penny"] = b.o(3, 3, 16, 16, 0x8c5028).o(4, 4, 15, 15, 0xb87840).l(0xe8b070, (5, 9), (6, 6), (9, 4)).o(7, 6, 11, 11, 0x8c5028).p(0x8c5028, (6, 14), (9, 10), (13, 14)).ink()
    b = Bit(20, 20)
    d["plan"] = b.r(2, 4, 16, 12, 0x5c80b0, 0xa8c8e8, 0x2c4870).o(4, 6, 11, 13, 0xe8f4ff).o(5, 7, 10, 12, 0x5c80b0).o(10, 8, 15, 13, 0xe8f4ff).o(11, 9, 14, 12, 0x5c80b0).l(0x50d080, (12, 6), (16, 6)).ink()
    b = Bit(20, 20)
    d["pass"] = b.r(2, 5, 16, 10, W0, 0xffffff, W2).o(4, 7, 9, 12, 0x504840).o(5, 8, 8, 11, W0).l(0x504840, (7, 8), (7, 10)).r(11, 8, 5, 1, 0x504840).r(11, 10, 4, 1, 0x504840).r(11, 12, 5, 1, 0xb03040).ink()
    return {k: np.array(v.im) for k, v in d.items()}


def cab():
    """Miss Bell's taxi, from the side."""
    b = Bit(82, 38)
    c, cl, cd = 0x7c2430, 0xb84858, 0x4c1420
    b.p(0x18141c, (14, 4), (52, 4), (54, 18), (12, 18)).l(0x4c4450, (14, 3), (52, 3), w=2)
    b.r(17, 7, 14, 10, 0x8cb0c8).r(34, 7, 14, 10, 0x8cb0c8).l(0xe0f0f8, (19, 15), (25, 8)).l(0xe0f0f8, (37, 15), (43, 8))
    b.r(11, 18, 43, 12, c, cl, cd).p(c, (54, 18), (72, 19), (73, 30), (54, 30)).l(cl, (54, 18), (72, 19)).l(cd, (31, 18), (31, 30)).l(cd, (50, 18), (50, 30)).r(33, 21, 3, 1, G)
    for x in (57, 61, 65):
        b.l(cd, (x, 21), (x, 28))
    b.r(72, 17, 4, 13, 0xc8a050, GL, GD).l(0x18141c, (52, 4), (55, 18), w=2)
    b.r(56, 9, 3, 10, 0x302830).l(0x302830, (56, 12), (62, 15))        # the wheel
    b.r(55, 14, 5, 4, 0x34303c).r(56, 11, 3, 3, 0xe8e0c0)                # the meter: FOR HIRE
    for x in (18, 61):
        b.o(x - 1, 21, x + 15, 37, 0x14121a).o(x + 2, 24, x + 12, 34, 0xa8884c).o(x + 5, 27, x + 9, 31, 0x4c3420)
        for a in range(0, 180, 30):
            q = math.radians(a)
            b.l(0x5c4424, (x + 7 - 4 * math.cos(q), 29 - 4 * math.sin(q)), (x + 7 + 4 * math.cos(q), 29 + 4 * math.sin(q)))
        b.d.arc((x - 3, 18, x + 17, 38), 180, 360, fill=b.c(0x241c28), width=2)
    b.r(33, 30, 27, 2, 0x241c28).o(74, 18, 80, 24, 0xc8a050).o(76, 19, 80, 23, 0xfff8d0).r(6, 24, 5, 3, 0x302830).r(9, 20, 2, 3, 0xe04030)
    b.r(25, 0, 14, 4, 0x302830).r(26, 1, 12, 2, 0xf8d880).r(12, 12, 2, 4, 0x302830)
    return b.ink()


def parrot():
    b = Bit(22, 28)
    g, gd, gl = 0x38a050, 0x1c6838, 0x80d868
    b.p(gd, (8, 16), (13, 15), (10, 27), (6, 27)).p(0xc83c34, (9, 20), (11, 20), (9, 27), (7, 27)).o(6, 7, 15, 19, g).o(5, 8, 11, 19, gd).l(gl, (6, 10), (7, 17)).l(0x3c60c0, (8, 12), (8, 18)).l(0xc83c34, (10, 12), (9, 15))
    b.o(8, 2, 16, 10, g).o(10, 1, 15, 5, 0xf0c838).o(12, 4, 15, 7, W0).t(0x100c10, (14, 5), (14, 6)).p(0x504850, (16, 4), (19, 6), (18, 10), (16, 8)).l(0xa09898, (16, 4), (18, 6)).l(0x685848, (10, 19), (10, 21)).l(0x685848, (13, 19), (13, 21))
    return b.ink()


def case():
    b = Bit(30, 20)
    b.r(1, 4, 28, 15, 0xa8683c, 0xd8986c, 0x5c3018).r(1, 11, 28, 1, 0x5c3018).r(5, 4, 3, 15, 0x7c4424).r(22, 4, 3, 15, 0x7c4424).r(12, 1, 7, 2, 0x5c3018).r(12, 1, 1, 4, 0x5c3018).r(18, 1, 1, 4, 0x5c3018).r(13, 9, 5, 4, G, GL, GD).t(0x201820, (14, 10), (15, 10), (16, 10))
    return b.ink()


def small(name):
    if name == "watch":
        return Bit(8, 8).o(1, 1, 6, 6, G).o(2, 2, 5, 5, W0).t(0x201820, (3, 3), (4, 4)).t(GL, (3, 0))
    if name == "flask":
        return Bit(8, 14).r(1, 4, 6, 9, 0x2c6c5c, 0x5ca894, 0x183c34).r(2, 1, 4, 3, 0xc8c8d0, 0xf8f8ff).r(1, 7, 6, 1, 0xd8c090)
    if name == "glass":
        return Bit(8, 12).p(0x90b8c8, (1, 1), (6, 1), (5, 10), (2, 10)).l(0xf4fcff, (1, 1), (2, 9)).l(0xf4fcff, (1, 1), (6, 1)).r(2, 8, 4, 2, 0xc8a850)
    if name == "cake":
        return Bit(16, 9).o(0, 4, 15, 8, 0xe8e8f0).o(2, 5, 13, 7, 0xb8c0d0).p(0xc08040, (4, 6), (4, 3), (11, 2), (12, 6)).l(0xffffff, (4, 3), (11, 2), w=2)
    if name == "mono":
        return Bit(10, 7).o(0, 0, 5, 5, G).o(1, 1, 4, 4, 0xd8f0ff).t(0xffffff, (2, 2)).l(0x302030, (5, 4), (7, 6), (9, 5))
    if name == "card":
        return Bit(8, 7).p(W0, (0, 2), (6, 0), (7, 4), (1, 6)).l(0x207848, (2, 3), (5, 2))
    if name == "trumpet":
        return Bit(14, 9).p(0xc84838, (1, 3), (11, 0), (11, 8), (1, 5)).l(0xf08870, (1, 3), (11, 0)).r(11, 0, 2, 9, G)
    raise KeyError(name)


def props():
    d = {"%s_p" % n: small(n) for n in ("watch", "flask", "glass", "cake", "mono", "card", "trumpet")}
    d.update(cab_p=cab(), parrot_p=parrot(), case_p=case())
    return {k: np.array(v.im) for k, v in d.items()}


if __name__ == "__main__":
    s = Image.new("RGB", (960, 420), (84, 76, 92))
    x = y = 8
    for a in list(items().values()) + list(props().values()):
        im = Image.fromarray(a).resize((a.shape[1] * 4, a.shape[0] * 4), Image.Resampling.NEAREST)
        if x + im.width > 950:
            x, y = 8, y + 96
        s.paste(im, (x, y), im)
        x += im.width + 8
    s.save(sys.argv[1])
