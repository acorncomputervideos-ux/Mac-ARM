#!/usr/bin/env python3
"""Things in the rooms and in his pockets (original pixel art; docs/SLEEPER.md).
    python3 apps/sleeper/bits.py OUT.png"""
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tessel"))
from props import Bit, G, GD, GL, W0, W1, W2, paper  # noqa: E402
import props as first  # noqa: E402


def pig(n, stain=False):
    """A stone hot-water bottle, end on, with its number."""
    b = Bit(20, 20)
    b.o(2, 5, 17, 18, 0xa88c5c).o(2, 4, 16, 16, 0xd0b47c).o(4, 5, 11, 10, 0xe8d4a4).r(8, 1, 5, 4, 0x6c4c30, 0x9c7448, 0x3c2818).r(5, 8, 9, 8, 0xe0c890)
    if n == 3:                      # round
        b.l(0x181418, (7, 8), (10, 8)).l(0x181418, (11, 9), (11, 10)).l(0x181418, (8, 11), (10, 11)).l(0x181418, (11, 12), (11, 13)).l(0x181418, (7, 14), (10, 14))
        b.t(0xb89c68, (6, 9), (6, 10), (6, 12), (6, 13))
    else:                           # with a flat top
        b.r(6, 8, 6, 1, 0x181418).l(0x181418, (11, 9), (9, 11)).l(0x181418, (8, 11), (10, 11)).l(0x181418, (11, 12), (11, 13)).l(0x181418, (7, 14), (10, 14)).l(0x383450, (6, 9), (7, 11)).l(0x383450, (6, 12), (6, 14))
    if stain:
        b.o(12, 11, 17, 17, 0x7c2420).t(0x9c3830, (13, 12), (14, 13)).t(0x7c2420, (11, 17))
    return b.ink()


def items():
    d = {"watch": first.items()["watch"]}
    b = paper(0xf0d8a0)
    b.r(5, 4, 10, 2, 0x6c2c28)
    for y in (8, 11, 14):
        b.r(5, y, 9, 1, 0x504840)
    b.r(12, 12, 3, 4, 0xc03c34)
    d["ticket"] = b.ink()
    d["pig3"], d["pig8"] = pig(3, True), pig(8)
    b = Bit(20, 20)
    b.d.ellipse((12, 8, 17, 13), outline=b.c(W1), width=1)
    d["cup"] = b.r(3, 6, 11, 11, W0, 0xffffff, W2).r(3, 9, 11, 2, 0x4878a8).o(3, 4, 13, 8, W1).o(4, 5, 12, 7, 0x5c3420).t(0xe8e0d0, (6, 6), (9, 6)).ink()
    b = Bit(20, 20)
    b.d.ellipse((2, 2, 9, 9), outline=b.c(0xa8b0bc), width=2)
    d["carkey"] = b.l(0xa8b0bc, (8, 8), (15, 15), w=2).r(13, 13, 5, 5, 0xc8d0dc, 0xf8f8ff, 0x70788c).r(15, 15, 1, 1, 0x302838).ink()
    b = Bit(20, 20)
    for i, (x, y) in enumerate(((2, 4), (4, 6), (6, 8), (9, 9), (12, 9), (14, 7), (16, 5))):
        b.o(x - 1, y - 1, x + 1, y + 1, G if i % 2 else GL)
    d["chain"] = b.r(1, 6, 3, 5, 0xb8c0cc, 0xf8f8ff, 0x707888).l(0xd0a040, (16, 6), (16, 14)).r(14, 14, 5, 3, 0xd0a040, GL, GD).t(0xd0a040, (17, 10), (18, 11)).ink()
    b = paper()
    for y, w in ((4, 9), (6, 8), (8, 10), (10, 6), (12, 9), (14, 5)):
        b.l(0x34446c, (4, y), (4 + w, y))
    d["leaf"] = b.l(0xc04040, (6, 10), (9, 9)).ink()
    b = Bit(20, 20)
    d["diary"] = b.r(4, 2, 12, 16, 0x24202c, 0x4c4458, 0x100c18).r(5, 3, 1, 14, 0x6c2838).r(8, 5, 6, 4, GD, GL).r(15, 8, 3, 3, G).ink()
    b = paper(0xe8e8f0)
    for y, w in ((5, 9), (7, 8), (9, 9), (11, 7)):
        b.r(5, y, w, 1, 0x605868)
    d["letter"] = b.r(9, 14, 6, 2, 0x9c3838).ink()
    b = Bit(20, 20)
    d["book"] = b.r(3, 2, 13, 16, 0x8c2838, 0xc85060, 0x4c1420).r(4, 15, 12, 2, W0).r(6, 5, 7, 2, GL).r(6, 8, 7, 1, GL).p(0x201820, (9, 10), (12, 14), (6, 14)).ink()
    b = Bit(20, 20)
    d["gin"] = b.p(0xb8d4dc, (4, 3), (15, 3), (13, 17), (6, 17)).p(0xdcecf0, (5, 7), (14, 7), (13, 16), (6, 16)).o(8, 7, 12, 11, 0xf0e060).l(0xffffff, (6, 4), (7, 15)).ink()
    b = Bit(20, 20)
    d["coal"] = b.l(0x9098a8, (3, 8), (6, 2), (13, 2), (16, 8)).p(0x606878, (2, 9), (17, 9), (15, 18), (4, 18)).l(0x98a0b4, (3, 10), (5, 17)).p(0x18161e, (3, 9), (5, 5), (8, 7), (11, 4), (14, 7), (16, 9)).t(0x5c5c70, (6, 7), (11, 6), (13, 8)).ink()
    b = Bit(20, 20)
    d["roll"] = b.o(2, 10, 17, 17, 0xc88c44).r(2, 9, 16, 3, 0xb84838).t(0xf0b0a0, (4, 10), (8, 10), (12, 9), (15, 10)).o(2, 3, 17, 11, 0xe0a858).t(0xf8e0a8, (6, 5), (9, 4), (12, 6), (8, 7)).l(0x5c2818, (4, 11), (9, 12), (14, 11)).ink()
    b = Bit(20, 20)
    d["bead"] = b.o(5, 5, 14, 14, 0x14101c).o(6, 6, 10, 10, 0x40385c).t(0xf0ecff, (7, 7), (8, 7), (7, 8)).t(0x6c6490, (12, 12), (11, 13)).l(0xd8c8a0, (1, 10), (4, 10)).l(0xd8c8a0, (15, 10), (18, 9)).ink(0x4c4460)
    b = Bit(20, 20)
    d["matches"] = b.r(2, 9, 15, 8, 0xc8a040, 0xf0d480, 0x7c5c1c).r(5, 11, 9, 4, 0xb83030).r(4, 5, 12, 4, 0xe8dcc0)
    for x in (5, 8, 11, 14):
        d["matches"].r(x, 3, 1, 5, 0xd8b880).r(x, 2, 1, 2, 0xd03028)
    d["matches"] = b.ink()
    return {k: v if isinstance(v, np.ndarray) else np.array(v.im) for k, v in d.items()}


def props():
    d = {}
    b = Bit(24, 24)                 # Wee Tam, as far as anybody can see him
    b.r(6, 1, 12, 20, 0x7c4424, 0xa86c3c, 0x4c2818).o(7, 3, 11, 7, G).o(13, 3, 17, 7, G).t(0x302010, (9, 5), (15, 5)).p(0x201c24, (9, 10), (15, 10), (18, 16), (6, 16)).o(8, 11, 16, 15, 0x4c4858).r(19, 4, 3, 12, 0x201c24, 0x4c4858)
    d["phone_p"] = b.ink()
    b = Bit(20, 24)                 # a door, which somebody is behind
    b.r(3, 1, 14, 21, 0x7c4424, 0xa86c3c, 0x4c2818).r(5, 9, 10, 11, 0x643418, 0x4c2818, 0x9c6434).o(7, 3, 13, 8, G).l(0x201820, (9, 4), (9, 6)).l(0x201820, (9, 6), (12, 6)).l(0x201820, (11, 4), (11, 7)).r(14, 13, 2, 2, GL)
    d["door_p"] = b.ink()
    b = Bit(12, 11)
    d["cup_p"] = b.r(2, 2, 6, 7, W0, 0xffffff, W2).r(2, 4, 6, 1, 0x4878a8).r(8, 3, 2, 4, W1).ink()
    b = Bit(26, 16)
    d["pig_p"] = b.r(5, 3, 15, 10, 0xc8b088, 0xe0cca0, 0x9c8458).o(1, 3, 8, 12, 0xd8c4a0).o(17, 3, 24, 12, 0xb09870).r(11, 1, 5, 3, 0x5c4028).l(0x181418, (3, 5), (5, 5), (5, 10), (3, 10)).t(0x181418, (4, 8)).o(18, 6, 24, 12, 0x7c2420).ink()
    return {k: np.array(v.im) for k, v in d.items()}


if __name__ == "__main__":
    s = Image.new("RGB", (860, 340), (84, 76, 92))
    x = y = 8
    for a in list(items().values()) + list(props().values()):
        im = Image.fromarray(a).resize((a.shape[1] * 4, a.shape[0] * 4), Image.Resampling.NEAREST)
        if x + im.width > 850:
            x, y = 8, y + 100
        s.paste(im, (x, y), im)
        x += im.width + 8
    s.save(sys.argv[1])
