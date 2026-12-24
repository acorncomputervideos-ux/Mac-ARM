#!/usr/bin/env python3
"""The train, and the snow round it (original; docs/SLEEPER.md), painted with
the brushes of the first case (apps/tessel/brush.py, things.py).
    python3 apps/sleeper/train.py OUT.png [place ...]     a look at them, twice the size"""
import math
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tessel"))
from brush import *         # noqa: E402,F403
from things import *        # noqa: E402,F403
from rooms import tiny, fogbank, lamppost  # noqa: E402

TEAK, CREAM, GREEN = 0x7c4424, 0xc8bc9c, 0x24483c
NIGHT, DAY = (0x080e22, 0x1c2a48), (0xa8b8d4, 0xe4ecf8)


def pane(p, x, y, w, h, day, blind=0.0, c=0x9c5c30):
    """A carriage window: snow outside, or the dark, and a blind on a roller."""
    p.shadow(x + w / 2, y + h / 2 + 2, w * .7, h * .7, .75)
    p.wood(x - 3, y - 3, w + 6, h + 6, c)
    m = p.rect(x, y, w, h)
    p.ramp(m, *(DAY if day else NIGHT))
    if day:
        hill = y + h * .42 + 3 * np.sin(XX * .11 + x) + 2 * np.sin(XX * .23)
        p.fill(m & (YY > hill), 0xf0f4ff, .05, CLOUD, .12), p.fill(m & (YY > hill + h * .3), 0xd0dcf0, .05, CLOUD, .15)
        for i in range(w * h // 26):
            q = (i * 7919 + x * 31) % (w * h)
            p.dot(x + q % w, y + q // w, 0xffffff)
        p.lamp(x + w / 2, y + h, 62, 0x90a8d8, .55)
        p.glow += (m * .12)[..., None] * rgb(0xc0d4ff)
    else:
        for i in range(w * h // 60):
            q = (i * 7919 + x * 31) % (w * h)
            p.dot(x + q % w, y + q // w, 0x4c5c80)
        p.line(x + 2, y + h - 3, x + w // 3, y + 1, 0x24345c)
    p.hline(x, y, w, rgb(c) * .5), p.hline(x, y + h // 4, w, rgb(c) * .8), p.vline(x + w // 2, y, h // 4, rgb(c) * .8)
    if blind:
        b = int(h * blind)
        p.fill(p.rect(x, y, w, b), 0x3c5c4c, .05, STREAKV, .15), p.hline(x, y + b - 1, w, 0xa8c0a8), p.vline(x + w // 2, y + b, 4, 0xd8c8a0), p.dot(x + w // 2, y + b + 4, 0xf0e0b0)
    p.box(x - 4, y + h + 3, w + 8, 3, rgb(c) * 1.2)


def curtains(p, x, y, w, h, c=0x8c2838):
    for s in (0, 1):
        for i in range(7):
            xx = x - 5 + i if not s else x + w - 2 + i
            f = .62 + .5 * abs(math.sin(i * 1.2 + s))
            for yy in range(y - 5, y + h + 4):
                p.dot(xx, yy, np.minimum(rgb(c) * f * (1.1 - (yy - y) / h * .3), 255))
        p.hline(x - 5 if not s else x + w - 2, y + int(h * .62), 7, BRASS)
    p.fill(p.rect(x - 7, y - 7, w + 14, 3), BRASS2), p.hline(x - 7, y - 7, w + 14, BRASS)


def lampglobe(p, x, y, k=1.0, lit=True):
    p.fill(p.rect(x - 2, y, 5, 3), BRASS), p.fill(p.oval(x + .5, y + 6, 5, 4), 0xfff4d0 if lit else 0xc8ccc8), p.hline(x - 3, y + 3, 7, BRASS2)
    if lit:
        p.lamp(x, y + 6, 105, 0xffd898, .95 * k, power=1.4), p.shine(x, y + 6, 22, 0xffd080, .3 * k)


def wall(p, b, c=TEAK, light=0x9c6438, rail=True):
    """Varnished panels, in two heights, with a line of inlay."""
    p.fill(b.back, c, .04, STREAKV, .28)
    h = b.base - b.top
    y = b.top + int(h * .58)
    for x in range(b.x0 + 2, b.x1 - 8, 26):
        w = min(24, b.x1 - x - 2)
        p.panel(x, y + 4, w, b.base - y - 10, c), p.panel(x + 2, y + 6, w - 4, b.base - y - 14, c, False)
        p.panel(x, b.top + 4, w, y - b.top - 7, c)
    p.box(b.x0, y, b.x1 - b.x0, 3, light), p.hline(b.x0, y - 2, b.x1 - b.x0, 0xd8a868)
    for m, k in ((b.lw, .72), (b.rw, .6)):
        if m is not None:
            p.fill(m, rgb(c) * k, .05, STREAKV, .25)
    p.fill(b.ceil, 0xb8ac90, .03), p.mul(b.ceil & (XX % 26 == 2), .85)
    b.skirting(rgb(c) * .7, 5)


def number(p, x, y, n):
    p.fill(p.oval(x + .5, y + .5, 6.4, 6.4), BRASS3), p.fill(p.oval(x + .5, y + .5, 5.4, 5.4), 0xf0e8d0)
    s = str(n)
    tiny(p, x + 1 - len(s) * 2 + (len(s) == 1), y - 2, s, 0x201818)


def berthdoor(p, x, base, n, open_=False, w=30, h=66):
    y = base - h
    p.wood(x - 3, y - 3, w + 6, h + 3, 0x9c5c30)
    if open_:
        p.ramp(p.rect(x, y, w, h), 0x30241c, 0x140c0c), p.wood(x + w - 7, y, 7, h, 0x8c4c28, True)
    else:
        p.wood(x, y, w, h, 0x8c4c28, True), p.panel(x + 4, y + 18, w - 8, 22, 0), p.panel(x + 4, y + 44, w - 8, 17, 0), p.panel(x + 6, y + 46, w - 12, 13, 0, False)
        p.fill(p.rect(x + 6, y + 20, w - 12, 18), 0xa86c3c, .04, STREAK, .3), p.hline(x + 6, y + 29, w - 12, 0xd8a868)
        p.fill(p.rect(x + w - 6, y + 40, 3, 4), BRASS), p.dot(x + w - 5, y + 46, 0x140c08), p.vline(x + w - 5, y + 40, 1, 0xfff4c0)
    number(p, x + w // 2, y + 9, n)


def corridor(first, day, open_=()):
    p = Pic(0x505070 if day else 0x3c3448, 3)
    b = Box(p, 0, W, 10, 98)
    wall(p, b)
    p.fill(b.floor, 0x4c2c24, .05)
    u, z = b.ground()
    m = b.floor
    p.fill(m, 0x7c2838, .07, CLOUD, .2)                                # a carpet as long as the car
    p.fill(m & ((YY == 101) | (YY == 102) | (YY == 139) | (YY == 140)), 0xd0a050)
    k = (XX + (YY // 6 % 2) * 12) % 24
    p.fill(m & (YY > 105) & (YY < 136) & (YY % 6 == 2) & ((k == 5) | (k == 6)), 0xb85860)
    p.mul(m & (YY < 101), .55), p.mul(p.rect(0, 141, W, 3), .6)
    p.box(0, 6, W, 5, 0xa87040), p.hline(0, 11, W, 0x3c2014)
    for i in range(5):
        x = 24 + i * 58
        berthdoor(p, x, 98, first + 4 - i, first + 4 - i in open_)
        if i < 4:
            p.fill(p.rect(x + 43, 34, 2, 6), BRASS2), p.fill(p.poly((x + 40, 34), (x + 38, 27), (x + 50, 27), (x + 48, 34)), 0xffe8b0), p.lamp(x + 44, 32, 74, 0xffc880, .62 if day else .8), p.shine(x + 44, 30, 15, 0xffc070, .32)
    p.box(0, 72, 20, 3, BRASS2), p.box(300, 72, 20, 3, BRASS2)
    for x in (52 + 2, 110 + 2, 168 + 2, 226 + 2):
        p.fill(p.rect(x + 6, 73, 14, 2), BRASS), p.hline(x + 6, 75, 14, BRASS3)
    for x in (70, 160, 250):
        lampglobe(p, x, 0, .9 if not day else .6)
    # the ends: doors with glass
    for x in (0, 306):
        p.wood(x, 14, 14, 84, 0x9c5c30, True), p.ramp(p.rect(x + 3, 22, 8, 34), *((0xb8c8e0, 0x90a0c0) if day else (0x28344c, 0x1c2438))), p.panel(x + 3, 62, 8, 28, 0)
    p.fill(p.rect(11, 58, 2, 4), BRASS), p.fill(p.rect(307, 58, 2, 4), BRASS)
    if day:
        p.lamp(160, 150, 190, 0x90a8d8, .6, .7)
    return p


def corr_an():
    return corridor(1, False)


def corr_bn():
    return corridor(6, False)


def corr_a():
    return corridor(1, True, (4,))


def corr_b():
    return corridor(6, True)


def berth(day, c, quilt, blind=.0, unmade=False, window=(134, 28, 46, 32)):
    """A first-class sleeping compartment: the bed, the window, the basin and the rack."""
    p = Pic(0x50506c if day else 0x3c3448, 5)
    b = Box(p, 26, 294, 8, 96)
    wall(p, b, c)
    b.boards(0x5c3826)
    rug(p, b, 90, 250, 106, 138, 0x34506c, 0xc8b088, 0x24344c)
    pane(p, *window, day, blind)
    curtains(p, window[0], window[1], window[2], window[3], 0x7c3040)
    # the rack over the bed
    for x in (32, 104):
        p.fill(p.poly((x, 30), (x + 4, 30), (x + 1, 38)), BRASS2)
    p.box(28, 27, 90, 3, BRASS, 1.5)
    for x in range(30, 116, 5):
        p.vline(x, 21, 6, BRASS2)
    p.hline(28, 21, 90, BRASS)
    # the bed, its pillow to the wall
    p.shadow(76, 122, 58, 8)
    p.wood(26, 72, 6, 50, 0x8c4c28, True), p.wood(122, 86, 6, 36, 0x8c4c28, True), p.wood(30, 108, 94, 12, 0x7c4424)
    p.fill(p.rect(32, 94, 90, 15), 0xe8e4dc, .03), p.fill(p.poly((32, 94), (36, 84), (58, 84), (60, 94)), 0xf8f4ec, .04), p.hline(37, 84, 20, 0xffffff), p.mul(p.rect(34, 92, 26, 2), .85)
    q = p.poly((58, 92), (62, 88), (120, 88), (122, 94), (122, 114), (58, 114)) if not unmade else p.poly((74, 94), (84, 84), (112, 88), (122, 92), (122, 116), (66, 114))
    p.fill(q, quilt, .05, CLOUD, .25), p.fill(q & ((XX + YY) % 12 == 0), rgb(quilt) * 1.25), p.fill(q & ((XX - YY) % 12 == 0), rgb(quilt) * .72)
    p.fill(p.poly((56, 91), (64, 88), (70, 88), (66, 114), (58, 114)) if not unmade else p.poly((70, 94), (82, 84), (88, 86), (74, 114), (66, 114)), 0xf8f4ec, .03)
    p.front(p.rect(26, 72, 102, 50) & ((YY > 84) | (XX < 32)), 118)
    # the basin, with a glass above it
    p.box(222, 66, 40, 4, 0xd8d4d0, 1.3), p.wood(224, 70, 36, 27, 0x8c4c28, True), p.panel(227, 74, 14, 20, 0), p.panel(243, 74, 14, 20, 0), p.dot(239, 84, BRASS), p.dot(245, 84, BRASS)
    p.fill(p.oval(242, 67, 13, 3), 0xb0b4bc), p.fill(p.oval(242, 67.5, 10, 2), 0x70788c), p.fill(p.rect(240, 58, 2, 7), BRASS), p.fill(p.rect(240, 58, 6, 2), BRASS)
    p.box(226, 26, 32, 28, BRASS2, 1.5), p.ramp(p.rect(228, 28, 28, 24), 0x9cb0c0, 0x4c5c74), p.line(232, 48, 244, 30, 0xd8e8f0), p.line(236, 49, 248, 31, 0xc0d4e0)
    p.fill(p.rect(262, 60, 2, 16), BRASS), p.fill(p.poly((262, 62), (270, 62), (271, 84), (261, 84)), 0xf0ece4, .03), p.hline(262, 78, 9, 0x5878a0)       # a towel
    # the door, on the right, going away
    d = p.poly((299, 20), (318, 9), (319, 134), (299, 112))
    p.fill(d, 0x9c5c30, .05, STREAKV, .3), p.fill(p.poly((302, 25), (315, 17), (315, 60), (302, 60)), 0x7c4424, .05, STREAKV, .3), p.fill(p.poly((302, 66), (315, 66), (315, 122), (302, 108)), 0x7c4424, .05, STREAKV, .3), p.fill(p.rect(300, 66, 3, 5), BRASS)
    lampglobe(p, 160, 0, .75 if day else 1.05)
    # the reading lamp over the pillow
    p.fill(p.rect(33, 56, 2, 5), BRASS), p.fill(p.poly((31, 56), (40, 52), (42, 58), (34, 61)), 0x2c7c54), p.shine(40, 62, 16, 0xffe0a0, .25), p.lamp(44, 66, 60, 0xffe0a0, .7)
    return p


def case(p, x, base, w, h, c, label=None):
    p.box(x, base - h, w, h, c), p.fill(p.rect(x + w // 2 - 3, base - h - 2, 6, 2), rgb(c) * .6), p.vline(x + 3, base - h, h, rgb(c) * .6), p.vline(x + w - 4, base - h, h, rgb(c) * .6), p.dot(x + w // 2 - 1, base - h + 1, BRASS)
    if label:
        p.fill(p.rect(x + w // 2 - 3, base - h + h // 2, 7, 4), label)


def b1n():
    p = berth(False, 0x6c4030, 0x34507c, .75)
    case(p, 40, 21, 24, 12, 0x8c5c34, 0xf0e0b0), case(p, 68, 21, 17, 9, 0x34445c)
    p.fill(p.rect(206, 60, 9, 11), 0x2c6c5c), p.vline(207, 60, 11, 0x5ca894), p.fill(p.rect(208, 57, 5, 3), 0xc8c8d0)
    table(p, 198, 71, 22, 97)
    return p


def b1():
    p = berth(True, 0x6c4030, 0x34507c, .0, True)
    case(p, 40, 21, 24, 12, 0x8c5c34, 0xf0e0b0), case(p, 68, 21, 17, 9, 0x34445c)
    p.fill(p.rect(206, 60, 9, 11), 0x2c6c5c), p.vline(207, 60, 11, 0x5ca894), p.fill(p.rect(208, 57, 5, 3), 0xc8c8d0)
    table(p, 198, 71, 22, 97)
    return p


def b3():                       # everything folded, and a sampler of a life
    p = berth(True, 0x64483c, 0x6c8c78, .35)
    case(p, 36, 21, 26, 11, 0x6c4c38), p.fill(p.rect(70, 13, 13, 8), 0x587088), p.hline(70, 13, 13, 0x98b0c8)
    table(p, 192, 71, 26, 97)
    p.fill(p.rect(196, 67, 9, 4), 0x7c2c30), p.fill(p.rect(196, 65, 10, 2), 0x2c4c6c)
    return p


def b4():                       # the sheet is over all of it
    p = berth(True, 0x5c3c30, 0x5c3444, 1.0)
    case(p, 38, 21, 34, 14, 0x3c2c30, 0xc8a050)
    m = p.poly((34, 92), (38, 82), (50, 80), (60, 84), (74, 86), (96, 84), (110, 82), (118, 78), (121, 84), (122, 112), (34, 112))
    p.fill(m, 0xe8e8ec, .03, CLOUD, .15)
    for x0, x1 in ((62, 70), (84, 80), (102, 108)):
        p.line(x0, 86, x1, 111, 0xb8b8c8)
    p.line(38, 83, 50, 81, 0xffffff), p.line(110, 82, 118, 79, 0xffffff)
    table(p, 194, 71, 24, 97)
    p.fill(p.rect(198, 69, 12, 2), 0x2c5c48), p.fill(p.rect(212, 65, 3, 6), 0xc8d8e0)
    return p


def b5():                       # nobody's: linen, and a hamper upon wheels
    p = berth(True, 0x54443c, 0x7c7468, .0)
    for i in range(5):
        p.box(66 + i % 3 * 18, 74 - i // 3 * 8, 17, 8, 0xe8e4dc), p.hline(66 + i % 3 * 18, 78 - i // 3 * 8, 17, 0xc0bcc0)
    p.fill(p.rect(66, 82, 53, 7), 0xe8e4dc)
    p.shadow(204, 128, 32, 6)
    m = p.rect(176, 98, 56, 26)
    p.fill(m, 0xb88c50, .05), p.fill(m & ((XX // 3 + YY // 2) % 2 == 0), 0x8c6434), p.box(174, 95, 60, 5, 0xc89c5c, 1.5), p.fill(p.rect(186, 98, 4, 10), 0x5c3420), p.fill(p.rect(218, 98, 4, 10), 0x5c3420), p.dot(187, 105, BRASS), p.dot(219, 105, BRASS)
    for x in (183, 225):
        p.fill(p.oval(x, 127, 4, 4), 0x201c20), p.fill(p.oval(x, 127, 2, 2), 0x9098a0)
    p.front(p.rect(174, 95, 60, 36), 128)
    return p


def b7():                       # a gentleman who curls
    p = berth(True, 0x5c4030, 0xa83038, .0, True)
    case(p, 34, 21, 40, 13, 0x5c4c34)
    p.line(96, 24, 92, 76, 0xc89c5c, 2), p.fill(p.poly((86, 74), (99, 74), (98, 82), (84, 82)), 0xd8b868, .1)          # a broom
    table(p, 192, 71, 26, 97)
    p.fill(p.rect(196, 61, 6, 10), 0x7c4c18), p.fill(p.rect(197, 58, 4, 3), 0x9c6428), p.fill(p.rect(196, 64, 6, 4), 0xf0e4c0), p.fill(p.rect(206, 66, 5, 5), 0xc8a060)
    p.shadow(176, 124, 14, 4), p.fill(p.oval(176, 118, 12, 7), 0x6c7484, .1, CLOUD, .4), p.fill(p.oval(176, 116, 11, 5), 0x98a0b0, .1, CLOUD, .4), p.fill(p.rect(170, 107, 13, 3), 0xc03838), p.fill(p.rect(174, 109, 3, 6), BRASS)
    p.front(p.oval(176, 117, 12, 8) | p.rect(170, 107, 13, 6), 124)
    return p


def b8():                       # a room of one's own, with a machine in it
    p = berth(True, 0x583848, 0x5c2c74, .0)
    case(p, 34, 21, 28, 14, 0x5c2c74, BRASS), case(p, 66, 21, 20, 11, 0x5c2c74, BRASS), p.fill(p.oval(102, 15, 11, 6), 0xd8b0c0), p.fill(p.oval(102, 13, 10, 4), 0xf0d0dc)
    table(p, 176, 74, 40, 99)
    p.box(182, 63, 24, 11, 0x24242c, 1.8), p.fill(p.rect(180, 59, 28, 4), 0x14141c), p.fill(p.rect(185, 48, 17, 12), 0xf8f4e8), p.hline(187, 51, 12, 0x504850), p.hline(187, 53, 9, 0x504850), p.hline(187, 55, 11, 0x504850), p.fill(p.rect(178, 60, 2, 2), 0xc8ccd4)
    for k in range(9):
        p.dot(184 + k * 2.4, 67, 0xe8e8f0), p.dot(185 + k * 2.4, 70, 0xe8e8f0)
    p.fill(p.rect(208, 71, 7, 3), 0xf0ece0), p.fill(p.rect(177, 72, 4, 2), 0x201c28)
    return p


def dine(day):
    p = Pic(0x505070 if day else 0x443844, 8)
    b = Box(p, 0, W, 10, 90)
    wall(p, b, 0x7c4828, 0xa86c3c)
    p.fill(b.floor, 0x2c5048, .06, CLOUD, .2)
    k = ((XX // 9 + YY // 7) % 2 == 0)
    p.fill(b.floor & k, 0x346058, .06, CLOUD, .2), p.fill(b.floor & (YY > 139), 0xc8a050), p.mul(b.floor & (YY < 94), .6)
    p.box(0, 6, W, 5, 0xc08850), p.hline(0, 4, W, 0xe8c888)
    for i in range(3):
        x = 26 + i * 68
        pane(p, x, 22, 44, 30, day), curtains(p, x, 22, 44, 30, 0x24584c)
    for i in range(4):
        x = 14 + i * 68
        if x < 215:
            p.fill(p.rect(x - 1, 34, 2, 5), BRASS2), p.fill(p.poly((x - 3, 34), (x - 5, 27), (x + 5, 27), (x + 3, 34)), 0xffe0a0), p.lamp(x, 30, 58, 0xffc880, .5), p.shine(x, 30, 13, 0xffc070, .3)
    # tables along the windows
    for i in range(3):
        x = 22 + i * 68
        for c in (x - 8, x + 44):
            p.box(c, 62, 13, 14, 0x8c3040, 1.4), p.fill(p.rect(c, 76, 13, 6), 0x6c2434), p.fill(p.rect(c + 1, 82, 2, 14), 0x4c2818), p.fill(p.rect(c + 10, 82, 2, 14), 0x4c2818)
        p.shadow(x + 24, 98, 28, 5)
        m = p.poly((x + 4, 70), (x + 45, 70), (x + 48, 94), (x + 1, 94))
        p.fill(m, 0xe8e4dc, .03), p.fill(m & (YY > 74) & ((XX - x) % 9 < 2), 0xb8b4bc), p.fill(m & (YY < 73), 0xffffff)
        tablelamp(p, x + 24, 72, 0xd86850, True, 15), p.shine(x + 24, 64, 13, 0xffb060, .3), p.lamp(x + 24, 64, 46, 0xffc080, .7)
        p.fill(p.rect(x + 9, 69, 8, 2), 0xffffff), p.fill(p.rect(x + 33, 69, 8, 2), 0xffffff), p.fill(p.rect(x + 18, 65, 2, 5), 0xa8c8d0)
        p.front(m | p.rect(x - 8, 62, 13, 34) | p.rect(x + 44, 62, 13, 34) | p.rect(x + 14, 56, 20, 16), 98)
    # the bar
    p.box(228, 14, 70, 42, 0x5c3420, 1.5), p.ramp(p.rect(232, 18, 62, 34), 0x5c7080, 0x303c50), p.line(240, 48, 256, 20, 0x90a8b8), p.line(246, 48, 262, 20, 0x788c9c)
    for r, y in enumerate((34, 51)):
        p.box(232, y, 62, 2, 0xa87848)
        for i in range(11):
            c = [0x2c6c44, 0x9c5c20, 0xc8d8e0, 0x6c2430, 0xd8b050, 0x34446c][(i * 5 + r) % 6]
            h = 8 + (i * 3 + r) % 4
            p.fill(p.rect(234 + i * 5 + i // 3, y - h, 4, h), c), p.vline(234 + i * 5 + i // 3, y - h, h, np.minimum(rgb(c) * 1.6 + 30, 255)), p.fill(p.rect(235 + i * 5 + i // 3, y - h - 2, 2, 2), 0x302420), p.fill(p.rect(234 + i * 5 + i // 3, y - h // 2 - 1, 4, 2), 0xf0e8d0)
    p.shadow(262, 100, 42, 6)
    p.wood(226, 74, 72, 26, 0x6c3820, True), p.box(222, 69, 78, 5, 0xb87840, 1.5, tex=STREAK), p.hline(226, 95, 72, BRASS)
    for x in range(230, 290, 23):
        p.panel(x, 78, 18, 15, 0)
    p.fill(p.rect(286, 60, 9, 9), 0xb0b8c4), p.vline(287, 60, 9, 0xf0f4f8), p.fill(p.poly((268, 69), (269, 63), (274, 63), (275, 69)), 0xc8dce4), p.fill(p.rect(270, 66, 4, 2), 0xf0f0d0)
    p.wood(306, 14, 14, 78, 0xa06434, True), p.ramp(p.rect(310, 22, 7, 32), 0x6c7484, 0x3c4458), p.fill(p.rect(307, 58, 2, 4), BRASS)
    p.front(p.rect(222, 69, 78, 31) | p.rect(286, 60, 9, 9), 101)
    lampglobe(p, 110, 0, .7 if day else .95), lampglobe(p, 230, 0, .7 if day else .95)
    if day:
        p.lamp(110, 150, 180, 0x90a8d8, .5, .6)
    p.wood(0, 14, 12, 78, 0xa06434, True), p.ramp(p.rect(2, 22, 7, 32), 0x6c7484, 0x3c4458), p.fill(p.rect(9, 58, 2, 4), BRASS)
    return p


def dining_n():
    return dine(False)


def dining():
    return dine(True)


def galley():
    p = Pic(0x565468, 11)
    b = Box(p, 14, 306, 8, 94)
    p.fill(b.back, 0xd8d4c4, .03), p.fill(b.lw, 0xa8a498, .04), p.fill(b.rw, 0x989488, .04), p.fill(b.ceil, 0xb0ac9c, .03)
    p.mul(b.back & (YY > 44) & ((YY % 7 == 2) | ((XX + (YY // 7 % 2) * 6) % 12 == 0)), .86), p.fill(b.back & ((YY == 42) | (YY == 43)), 0x3c6c8c)
    b.tiles(0x9c9890, 0x4c5058, .5)
    pane(p, 128, 20, 40, 24, True, .2)
    # the range
    p.shadow(68, 112, 48, 6)
    p.box(24, 64, 88, 44, 0x34343c, 1.6), p.box(22, 60, 92, 5, 0x5c5c68, 1.6)
    for x in (30, 74):
        p.box(x, 72, 32, 24, 0x24242c, 1.5), p.fill(p.rect(x + 4, 76, 24, 2), 0xb0b4bc), p.fill(p.oval(x + 16, 86, 4, 4), BRASS2), p.fill(p.oval(x + 16, 86, 2, 2), 0x24242c)
    p.fill(p.rect(63, 74, 10, 5), 0xf08030), p.fill(p.rect(64, 76, 8, 2), 0xffd060), p.lamp(68, 78, 60, 0xff9048, .7), p.shine(68, 76, 12, 0xff8030, .3)
    p.fill(p.rect(84, 8, 9, 52), 0x3c3c48), p.vline(85, 8, 52, 0x6c6c7c)
    for x, w, h, c in ((28, 18, 10, 0xc87848), (52, 22, 13, 0xa8b0bc)):
        p.box(x, 60 - h, w, h, c, 1.5), p.hline(x - 2, 60 - h, w + 4, np.minimum(rgb(c) * 1.4, 255)), p.fill(p.rect(x + w, 60 - h + 3, 7, 2), rgb(c) * .7)
    p.fill(p.rect(101, 46, 11, 14), 0xb8c0c8), p.vline(102, 46, 14, 0xf8f8ff), p.line(112, 50, 116, 46, 0xb8c0c8, 2), p.fill(p.rect(104, 43, 4, 3), 0x303038)        # the kettle
    # copper on hooks
    p.fill(p.rect(26, 18, 54, 2), BRASS2)
    for i, r in enumerate((7, 6, 5, 4)):
        x = 33 + i * 13
        p.vline(x, 20, 5, BRASS3), p.fill(p.oval(x, 25 + r, r, r), 0xb86838, .05), p.fill(p.oval(x - 1, 24 + r, r - 2, r - 2), 0xe09860)
    # shelves: plates, and sauces with a great deal of label
    for y in (28, 46):
        p.box(184, y, 84, 3, 0x9c7850)
    for i in range(9):
        p.fill(p.oval(190 + i * 5, 22, 3, 5.5), 0xf0f0f4), p.fill(p.oval(191 + i * 5, 22, 2, 4), 0xb0bccc)
    for i in range(6):
        c = [0x7c2c1c, 0x4c2c18, 0xc89030][i % 3]
        p.fill(p.rect(238 + i * 5, 17, 4, 11), c), p.fill(p.rect(238 + i * 5, 21, 4, 4), 0xf0e4c0), p.fill(p.rect(239 + i * 5, 14, 2, 3), 0xd0c0a0)
    for i in range(7):
        c = [0x3c6c8c, 0xc8a058, 0x8c3c34][i % 3]
        p.box(188 + i * 11, 36, 9, 10, c), p.fill(p.rect(190 + i * 11, 39, 5, 3), 0xf0e8d0)
    # the dresser and the urn
    p.shadow(230, 110, 44, 6)
    p.box(186, 66, 88, 5, 0xc89c60, 1.4, tex=STREAK), p.wood(190, 71, 80, 36, 0x8c5c34, True)
    for x in (194, 233):
        p.panel(x, 76, 33, 27, 0), p.fill(p.rect(x + 14, 88, 5, 2), BRASS)
    p.box(196, 48, 16, 18, 0xb8c0cc, 1.4), p.hline(194, 48, 20, 0xf0f4f8), p.fill(p.rect(202, 45, 4, 3), 0x303038), p.fill(p.rect(202, 60, 4, 3), BRASS)
    p.fill(p.oval(232, 62, 12, 4), 0xf0f0f4), p.fill(p.poly((224, 61), (228, 53), (238, 53), (241, 61)), 0xa86434, .1, CLOUD, .4), p.fill(p.rect(250, 58, 13, 8), 0xf0ece0), p.fill(p.rect(250, 60, 13, 2), 0x4878a8)
    p.front(p.rect(186, 45, 88, 62) & (YY > 60) | p.rect(196, 45, 16, 21), 108)
    p.front(p.rect(22, 46, 95, 62) & (YY > 58), 108)
    lampglobe(p, 160, 0, .95)
    p.wood(0, 14, 11, 100, 0x9c9484, True), p.wood(309, 14, 11, 100, 0x8c8474, True), p.fill(p.rect(8, 64, 2, 4), BRASS), p.fill(p.rect(310, 64, 2, 4), BRASS)
    return p


def curling(p, x, base):
    p.shadow(x, base, 12, 3), p.fill(p.oval(x, base - 5, 10, 6), 0x5c6474, .1, CLOUD, .4), p.fill(p.oval(x, base - 7, 9, 4), 0x8c94a4, .1, CLOUD, .4), p.fill(p.rect(x - 5, base - 15, 11, 2), 0xc03838), p.fill(p.rect(x - 1, base - 14, 3, 5), BRASS)


def van():
    p = Pic(0x4c4c64, 13)
    b = Box(p, 20, 300, 6, 96)
    for m, k in ((b.back, 1), (b.lw, .75), (b.rw, .6)):
        p.fill(m, rgb(0x6c5440) * k, .06, STREAKV, .3)
    p.mul(b.back & (XX % 11 == 0), .6), p.fill(b.ceil, 0x4c4038, .05)
    for y in (30, 66):
        p.box(20, y, 280, 4, 0x4c3828)
    b.boards(0x5c4838, .42)
    # the big doors, a little open, and the white beyond them
    p.box(228, 12, 60, 84, 0x3c3028, 1.5)
    p.ramp(p.rect(246, 16, 24, 80), 0xb8c8e4, 0xf0f4ff), p.fill(p.poly((246, 74), (258, 70), (270, 76), (270, 96), (246, 96)), 0xffffff), p.fill(p.poly((246, 84), (270, 80), (270, 96), (246, 96)), 0xd8e4f8)
    p.wood(230, 14, 16, 82, 0x7c4c30, True), p.wood(270, 14, 16, 82, 0x7c4c30, True), p.line(231, 16, 245, 94, 0x9c6844, 2), p.line(285, 16, 271, 94, 0x9c6844, 2)
    p.beam([(246, 40), (270, 40), (240, 143), (170, 143)], 0xa8c0f0, .8, 4), p.lamp(258, 60, 90, 0xa8c0f0, .9)
    # trunks, hampers, and a stag that somebody could not part with
    r = np.random.RandomState(4)
    for x, y, w, h, c in ((62, 96, 40, 20, 0x5c3420), (66, 76, 32, 14, 0x34445c), (104, 96, 34, 26, 0x8c5c34), (108, 70, 26, 12, 0x6c2c34), (142, 96, 28, 16, 0x4c5c4c)):
        case(p, x, y, w, h, c, [0xf0e0b0, 0xe8a050, 0xa8c8d8][r.randint(3)])
    m = p.rect(144, 62, 24, 18)
    p.fill(m, 0xb08850), p.fill(m & ((XX // 2 + YY // 2) % 2 == 0), 0x886434), p.box(143, 60, 26, 3, 0xc89c60)
    p.fill(p.oval(192, 36, 6, 8), 0x8c5c38, .1), p.fill(p.poly((188, 38), (196, 38), (193, 50), (190, 50)), 0x9c6c44), p.box(182, 48, 20, 8, 0x4c2c1c), p.dot(189, 35, 0x100808), p.dot(195, 35, 0x100808)
    for s in (-1, 1):
        for a, c2 in (((4, -6), (12, -14)), ((9, -11), (16, -9)), ((11, -13), (11, -20))):
            p.line(192 + s * a[0], 36 + a[1], 192 + s * c2[0], 36 + c2[1], 0xd8c8a0, 2)
    # the guard's own corner: a stove, a desk, his flags
    p.box(20, 78, 34, 4, 0xa87848, 1.4), p.fill(p.rect(22, 82, 3, 18), 0x5c3c28), p.fill(p.rect(48, 82, 3, 18), 0x5c3c28), p.fill(p.rect(26, 74, 14, 4), 0xf0e8d0), p.fill(p.rect(42, 70, 5, 8), 0x2c6c5c)
    p.line(30, 44, 26, 64, 0xc89c5c), p.fill(p.poly((30, 44), (44, 47), (41, 57), (28, 54)), 0xc83038), p.line(46, 44, 43, 64, 0xc89c5c), p.fill(p.poly((46, 44), (58, 48), (55, 58), (44, 54)), 0x2c8c50)
    for x, base in ((112, 122), (134, 126), (124, 134)):
        curling(p, x, base)
    p.front(p.oval(112, 116, 11, 8) | p.oval(134, 120, 11, 8) | p.oval(124, 128, 11, 9), 134)
    # a basket by the stove, with a cushion that has been slept on
    p.shadow(190, 104, 18, 4), p.box(176, 82, 26, 20, 0x2c2c34, 1.6), p.fill(p.rect(181, 88, 16, 8), 0xf07828), p.fill(p.rect(183, 91, 12, 4), 0xffd060), p.fill(p.rect(186, 56, 6, 26), 0x34343c), p.lamp(189, 92, 74, 0xff9048, 1.0), p.shine(189, 92, 18, 0xff8030, .3)
    p.fill(p.oval(212, 106, 13, 5), 0x8c6438, .1), p.fill(p.oval(212, 104, 10, 3), 0xa83848)
    p.fill(p.rect(118, 6, 2, 12), 0x302820), p.fill(p.poly((113, 18), (126, 18), (128, 28), (111, 28)), 0xffe0a0), p.box(112, 27, 15, 2, 0x4c4038), p.lamp(119, 24, 110, 0xffd080, 1.0), p.shine(119, 23, 20, 0xffc060, .35)
    p.wood(0, 14, 12, 100, 0x6c4c34, True), p.fill(p.rect(9, 64, 2, 4), BRASS)
    return p


def snowsky(p, day):
    p.ramp(p.rect(0, 0, W, 90), *((0x8c9cbc, 0xd8e0f0) if day else (0x060a1c, 0x24345c)))
    p.px[:90] = (p.px * (.85 + .35 * CLOUD[..., None]))[:90]


def hills(p, y, c, a=9, seed=0, f=.021):
    h = y + a * np.sin(XX * f + seed) + a * .5 * np.sin(XX * f * 2.7 + seed * 2)
    p.fill(YY > h, c, .03, CLOUD, .12)
    return h


def snowground(p, y, day, tracks=()):
    c, d = (0xe8eefc, 0xb8c8e8) if day else (0x5c6c98, 0x3c4a74)
    m = YY >= y + 2 * np.sin(XX * .06)
    p.ramp(m, d, c, lo=y, hi=143)
    p.px[m] = (p.px * (.9 + .2 * noise(41, 5, cellx=26)[..., None]))[m]
    for i in range(70):
        q = (i * 7919) % (W * (H - y))
        p.dot(q % W, y + q // W, 0xffffff if day else 0x90a4d0)
    for x0, y0, x1, y1 in tracks:       # where people have walked
        n = max(abs(x1 - x0), abs(y1 - y0)) // 6
        for k in range(n):
            x, yy = x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n + (k % 2) * 3
            p.fill(p.oval(x, yy, 2.4, 1.2), rgb(d) * .8), p.hline(x - 1, yy + 1, 4, c)


def pole(p, x, base, h, day):
    c = 0x3c3030 if day else 0x141824
    p.fill(p.rect(x, base - h, 2, h), c)
    for k in (0, 6):
        p.hline(x - 6, base - h + 3 + k, 14, c), p.dot(x - 6, base - h + 2 + k, 0xf0f4ff), p.dot(x + 7, base - h + 2 + k, 0xf0f4ff)
    p.hline(x - 1, base - h - 1, 4, 0xf0f4ff)


def engine():
    """The front of the train, up to its lamps in a drift."""
    p = Pic(0xd0d0dc, 17)
    snowsky(p, True), hills(p, 48, 0xc8d4ec, 12, 1.0), hills(p, 62, 0xdce6f8, 9, 2.6, .03), hills(p, 74, 0xeaf0ff, 5, .4, .05)
    pole(p, 232, 84, 56, True), pole(p, 292, 78, 40, True)
    for k in range(3):
        p.line(0, 22 + k * 5, 232, 31 + k * 3, 0x4c5468), p.line(233, 31 + k * 3, 292, 40 + k * 2, 0x4c5468)
    # the box, far off
    p.box(276, 58, 22, 12, 0x8c5c3c), p.fill(p.poly((273, 58), (287, 50), (301, 58)), 0xf4f8ff), p.fill(p.rect(278, 59, 18, 6), 0xffe0a0), p.vline(284, 59, 6, 0x6c4430), p.vline(290, 59, 6, 0x6c4430), p.shine(287, 62, 13, 0xffd080, .3)
    snowground(p, 96, True, ((22, 118, 180, 122), (180, 122, 318, 112), (180, 126, 60, 140)))
    # the luggage van
    p.shadow(30, 104, 60, 7, .7)
    p.box(-4, 34, 66, 58, 0x6c3028, 1.4), p.fill(p.poly((-4, 34), (-4, 28), (62, 28), (64, 34)), 0xf0f4ff), p.hline(-4, 48, 66, 0xd8b050)
    p.wood(6, 40, 34, 52, 0x5c2820, True), p.fill(p.rect(20, 42, 12, 50), 0x241814), p.fill(p.rect(4, 38, 38, 2), 0x302020), p.box(8, 92, 30, 4, 0x4c4440), p.box(12, 98, 24, 4, 0x4c4440)
    p.fill(p.rect(48, 52, 9, 10), 0xffd890), p.lamp(26, 66, 34, 0xffc880, .4)
    # the tender, the cab, the boiler: green under a great deal of white
    p.box(66, 48, 42, 40, 0x24503c, 1.5), p.fill(p.poly((66, 48), (72, 42), (100, 40), (108, 48)), 0x18181c), p.fill(p.poly((66, 47), (74, 40), (90, 38), (104, 42), (108, 48), (96, 45), (80, 44)), 0xf4f8ff), tiny(p, 76, 64, "L.N.R.", 0xf0d070)
    p.box(110, 32, 30, 56, 0x24503c, 1.5), p.fill(p.rect(115, 42, 14, 16), 0xf0a050), p.fill(p.rect(118, 44, 8, 12), 0xffd080), p.shine(122, 52, 18, 0xff9040, .4), p.fill(p.poly((106, 32), (110, 27), (140, 27), (143, 32)), 0xf4f8ff), p.fill(p.rect(110, 88, 30, 6), 0x303038)
    m = p.rect(140, 44, 66, 30)
    p.ramp(m, 0x3c7058, 0x14281f), p.fill(m & (YY == 48), 0x6ca888), p.fill(p.rect(140, 74, 70, 5), 0x8c2c28)
    for x in (150, 170, 190):
        p.fill(p.rect(x, 44, 2, 30), BRASS)
    p.box(200, 40, 14, 36, 0x24242c, 1.6), p.fill(p.oval(207, 58, 9, 14), 0x34343c), p.fill(p.oval(207, 58, 6, 10), 0x202028), p.fill(p.rect(203, 24, 9, 18), 0x24242c), p.fill(p.rect(201, 22, 13, 4), 0x3c3c48), p.fill(p.poly((158, 44), (160, 36), (168, 36), (170, 44)), BRASS), p.vline(161, 37, 6, 0xfff0b0)
    p.fill(p.poly((140, 45), (150, 42), (170, 43), (186, 41), (202, 44), (202, 46), (140, 47)), 0xf4f8ff)
    for x, r in ((122, 9), (152, 14), (182, 14), (90, 8), (74, 8)):
        p.fill(p.oval(x, 88, r, r), 0x7c2824), p.fill(p.oval(x, 88, r - 2, r - 2), 0x3c1818)
        for a in range(0, 180, 30):
            q = math.radians(a)
            p.line(x - (r - 2) * math.cos(q), 88 - (r - 2) * math.sin(q), x + (r - 2) * math.cos(q), 88 + (r - 2) * math.sin(q), 0x8c3430)
    p.box(146, 85, 42, 3, 0xb8bcc8, 1.5)
    # and the drift that stopped it
    d = p.poly((192, 104), (200, 74), (212, 52), (224, 44), (240, 56), (252, 78), (276, 92), (276, 106))
    p.ramp(d, 0xffffff, 0xc8d4f0, lo=44, hi=106)
    p.px[d] = (p.px * (.9 + .16 * CLOUD[..., None]))[d]
    p.fill(p.poly((56, 98), (80, 90), (120, 94), (160, 92), (200, 96), (200, 104), (56, 104)), 0xeef3ff, .02, CLOUD, .1)
    p.fill(p.rect(212, 82, 6, 5), 0xffe8a0), p.shine(215, 84, 20, 0xffd880, .5)
    p.front(p.rect(0, 0, 1, 1), 0)
    return p


def sleeping_car(p, x, y, w, day, blinds=(), h=44):
    c = 0x5c2c24
    p.box(x, y, w, h, c, 1.5), p.fill(p.poly((x - 2, y), (x + 4, y - 7), (x + w - 4, y - 7), (x + w + 2, y)), 0xf0f4ff if day else 0x7c8cb8), p.fill(p.rect(x, y + h - 14, w, 1), 0xe0b050), p.fill(p.rect(x, y + 4, w, 1), 0xe0b050), p.fill(p.rect(x, y + h, w, 5), 0x201c20)


def cutting():
    """The sleeping car, from outside: ten windows, and what has been thrown out of one."""
    p = Pic(0xc8c8d8, 19)
    snowsky(p, True), hills(p, 22, 0xccd8f0, 8, 3.0), hills(p, 34, 0xe2eafa, 6, 1.0, .04)
    pole(p, 40, 44, 34, True), pole(p, 270, 40, 30, True)
    p.shadow(160, 104, 200, 9, .75)
    sleeping_car(p, 14, 36, 292, True, h=52)
    tiny(p, 112, 81, "SLEEPING CAR", 0xf0d070), tiny(p, 176, 81, "NIGHT MAIL", 0xf0d070)
    for i in range(10):                 # the engine is on the right: ten is nearest to it
        x = 22 + i * 28
        n = i + 1
        p.box(x, 44, 22, 20, 0x8c5030, 1.4), p.ramp(p.rect(x + 2, 46, 18, 16), 0x34445c, 0x5c6c84), p.line(x + 4, 60, x + 11, 47, 0x90a4bc)
        if n in (4,):
            p.fill(p.rect(x + 2, 46, 18, 16), 0x3c5c4c)
        elif n in (3, 9):
            p.fill(p.rect(x + 2, 46, 18, 6), 0x3c5c4c)
        elif n in (1, 7, 8):
            p.ramp(p.rect(x + 2, 46, 18, 16), 0xffd890, 0xd89850), p.fill(p.rect(x + 2, 46, 3, 16), 0x7c3040), p.fill(p.rect(x + 17, 46, 3, 16), 0x7c3040), p.shine(x + 11, 54, 16, 0xffc060, .2)
        p.fill(p.poly((x - 1, 65), (x + 23, 65), (x + 21, 62), (x + 8, 63), (x + 1, 61)), 0xf4f8ff)
    for x in (50, 78, 242, 270):
        p.fill(p.oval(x, 96, 9, 9), 0x302828), p.fill(p.oval(x, 96, 6, 6), 0x5c5458)
    snowground(p, 98, True, ((316, 122, 20, 126),))
    p.fill(p.poly((0, 96), (40, 92), (90, 99), (150, 94), (210, 99), (262, 93), (320, 98), (320, 106), (0, 106)), 0xf0f5ff, .02, CLOUD, .1)
    p.fill(p.oval(229, 110, 3.4, 1.6), 0x7c90bc), p.fill(p.oval(229, 111, 2.4, .9), 0x5c70a0)      # a small hole
    p.box(304, 40, 16, 48, 0x6c3830, 1.3), p.fill(p.poly((302, 40), (306, 33), (320, 33), (320, 40)), 0xf0f4ff)
    return p


def cabin(day):
    """The signal box: glass on three sides, and brass."""
    p = Pic(0x5c5c78 if day else 0x3c3448, 23)
    b = Box(p, 12, 308, 6, 92)
    p.fill(b.back, 0x7c6448, .04, STREAKV, .25), p.fill(b.lw, 0x5c4834, .05, STREAKV, .25), p.fill(b.rw, 0x4c3c2c, .05, STREAKV, .25), p.fill(b.ceil, 0x9c8c70, .03)
    b.boards(0x6c5038, .36)
    m = p.rect(20, 14, 196, 32)
    p.fill(p.rect(17, 11, 202, 38), 0xb09468), p.ramp(m, *(DAY if day else NIGHT))
    if day:
        h = 30 + 5 * np.sin(XX * .04) + 2 * np.sin(XX * .11)
        p.fill(m & (YY > h), 0xf0f5ff, .03, CLOUD, .12), p.fill(p.rect(60, 33, 60, 4), 0x5c2c24), p.fill(p.rect(60, 31, 60, 2), 0xffffff), p.fill(p.rect(122, 32, 12, 5), 0x24503c), p.lamp(118, 40, 130, 0xa8bce8, .7)
        for k in range(8):
            p.fill(p.rect(63 + k * 7, 34, 4, 2), 0xffd890)
    else:
        h = 34 + 5 * np.sin(XX * .04)
        p.fill(m & (YY > h), 0x34446c, .03, CLOUD, .15), p.fill(p.oval(174, 22, 5, 5), 0xf4f0d8), p.shine(174, 22, 20, 0xc0ccf0, .4), p.lamp(150, 50, 110, 0x5c78c0, .5)
        for k in range(8):
            p.fill(p.rect(63 + k * 7, 36, 4, 2), 0xffd070)
    for x in range(20, 217, 28):
        p.vline(x, 14, 32, 0xd8c090), p.vline(x + 1, 14, 32, 0x8c7450)
    p.hline(20, 30, 196, 0xc8b080)
    # the shelf of instruments, and the diagram of the line above
    p.box(20, 52, 150, 3, 0xb08050)
    for i, c in enumerate((0x7c4424, 0x8c5030, 0x7c4424)):
        x = 30 + i * 44
        p.wood(x, 38 + 1, 16, 13, c), p.fill(p.oval(x + 8, 45, 4.5, 4.5), 0xf4ecd0), p.line(x + 8, 45, x + 8 + (i - 1) * 3, 42, 0x201818), p.fill(p.oval(x + 24, 49, 5, 3), BRASS), p.dot(x + 23, 47, 0xfff4c0)
    p.box(228, 14, 74, 34, 0x4c3020, 1.4), p.fill(p.rect(231, 17, 68, 28), 0xf0e8d0)
    p.hline(235, 26, 60, 0x24344c), p.line(256, 26, 266, 36, 0x24344c), p.hline(266, 36, 26, 0x24344c), p.fill(p.rect(291, 33, 2, 7), 0xa82c2c), tiny(p, 236, 19, "SUMMIT", 0x24344c), tiny(p, 262, 39, "COAL", 0x24344c), p.fill(p.rect(246, 24, 2, 5), 0xc03030), p.fill(p.rect(254, 24, 2, 5), 0x3060b0)
    # the levers
    p.box(26, 92, 128, 12, 0x34343c, 1.6)
    for i, c in enumerate((0xe0b030, 0xc83030, 0x3868c0, 0x24242c)):
        x = 42 + i * 30
        p.fill(p.poly((x, 96), (x + 4, 96), (x + 1, 62), (x - 2, 62)), c), p.line(x + 1, 95, x - 1, 63, np.minimum(rgb(c) * 1.6 + 30, 255)), p.fill(p.rect(x - 3, 54, 5, 9), 0xd0d8e4), p.vline(x - 2, 54, 9, 0xffffff), p.fill(p.rect(x - 3, 84, 9, 7), BRASS), tiny(p, x, 85, str(i + 1), 0x201810)
    p.front(p.rect(26, 54, 128, 50) & (YY > 90), 104)
    # the stove and the chair, the telephone
    p.shadow(196, 106, 20, 5), p.box(184, 72, 24, 32, 0x2c2c34, 1.7), p.fill(p.rect(189, 80, 14, 9), 0x3c2018), p.fill(p.rect(193, 49, 6, 23), 0x34343c), p.box(181, 69, 30, 4, 0x44444c)
    p.fill(p.rect(188, 61, 11, 8), 0x3c6c8c), p.vline(189, 61, 8, 0x7cacd0), p.line(199, 64, 203, 61, 0x3c6c8c, 2)
    p.wood(228, 54, 16, 24, 0x7c4424), p.fill(p.oval(232, 59, 2.4, 2.4), BRASS), p.fill(p.oval(239, 59, 2.4, 2.4), BRASS), p.fill(p.poly((234, 65), (239, 65), (242, 71), (231, 71)), 0x18181c), p.fill(p.rect(245, 58, 3, 13), 0x18181c)
    wingchair(p, 262, 118, 0x3c6c5c)
    p.fill(p.rect(118, 0, 2, 5), BRASS2)
    lampglobe(p, 150, 0, .7 if day else 1.15)
    p.wood(0, 16, 9, 106, 0x7c5c3c, True), p.fill(p.rect(6, 66, 2, 4), BRASS)
    return p


def box():
    return cabin(True)


def box_n():
    return cabin(False)


def siding():
    """The coal siding by moonlight, where it stops."""
    p = Pic(0x9098c0, 29)
    snowsky(p, False)
    for i in range(60):
        q = (i * 7919) % (W * 50)
        p.dot(q % W, q // W, 0xa0b0d8)
    p.fill(p.oval(246, 24, 11, 11), 0xf4f0dc), p.fill(p.oval(243, 22, 3, 2), 0xd8d4c4), p.fill(p.oval(249, 28, 2, 2), 0xd8d4c4), p.shine(246, 24, 46, 0xa8bcf0, .5)
    hills(p, 56, 0x34446c, 12, 1.4), hills(p, 70, 0x44567e, 8, 3.0, .03)
    snowground(p, 90, False, ((300, 122, 190, 126),))
    # the rails, and what they come to
    for y0, y1 in ((112, 104), (119, 109)):
        p.line(0, y0, 180, y1, 0x8c9cc8, 1), p.line(0, y0 + 1, 180, y1 + 1, 0x1c2440, 1)
    p.box(176, 78, 7, 34, 0x4c3428), p.box(200, 78, 7, 34, 0x4c3428), p.box(170, 82, 44, 8, 0xa83030, 1.5), p.fill(p.rect(188, 72, 7, 8), 0xe03028), p.shine(191, 76, 24, 0xf04030, .5), p.lamp(191, 78, 60, 0xe04838, .6), p.hline(170, 81, 44, 0xb8c8f0)
    d = p.poly((196, 114), (206, 88), (222, 74), (244, 72), (262, 84), (284, 104), (290, 116))
    p.ramp(d, 0xa8b8e0, 0x5c6c9c, lo=72, hi=116)
    p.box(222, 76, 28, 4, 0x5c4030), p.line(228, 78, 240, 62, 0x6c4c38, 2), p.line(232, 60, 248, 66, 0x9c7850, 2), p.fill(p.oval(226, 86, 5, 5), 0x24202c), p.fill(p.oval(246, 84, 5, 5), 0x24202c)      # the trolley, on end
    # coal under the snow, and a hut
    p.fill(p.poly((10, 94), (26, 72), (52, 66), (76, 76), (92, 94)), 0x14141c, .1, CLOUD, .5), p.fill(p.poly((22, 78), (30, 70), (52, 64), (72, 73), (60, 72), (46, 70), (34, 76)), 0x98a8d4)
    p.box(106, 58, 34, 34, 0x3c3038, 1.4), p.fill(p.poly((102, 58), (123, 44), (144, 58)), 0x90a0cc), p.fill(p.rect(116, 68, 12, 10), 0xffd070), p.shine(122, 73, 26, 0xffb850, .5), p.lamp(122, 76, 70, 0xffc060, .9), p.vline(121, 68, 10, 0x3c3038)
    pole(p, 300, 92, 66, False)
    p.lamp(246, 40, 230, 0x90a8f0, .5)
    return p


def kings():
    """Ten minutes to go."""
    p = Pic(0x505878, 31)
    p.ramp(p.rect(0, 0, W, 96), 0x182440, 0x54607c)
    for k in range(5):
        y, w = 2 + k * 6, 200 - k * 26
        ring = np.abs(np.hypot((XX - 226) / w, (YY - 84 + k * 2) / (84 - k * 8)) - 1)
        p.fill((ring < .022 + k * .003) & (YY < 84), [0x202838, 0x2c3448, 0x384258, 0x465068, 0x545f78][k])
    for a in range(-8, 6):
        p.line(226 + a * 27, -8 + abs(a) * 5, 226 + a * 8, 48 + abs(a) * 2, 0x34405c)
    p.fill(YY >= 92, 0x80848c, .06, CLOUD, .2)
    u = (XX - 220) * 40 / np.maximum(YY - 52, 1)
    p.mul((YY >= 92) & ((np.abs(u / 12 - np.round(u / 12)) < .03) | np.isin(YY, (96, 102, 111, 124, 140))), .78)
    p.wet = 40
    # the train, all along the left
    p.shadow(100, 94, 130, 5)
    p.box(-4, 28, 214, 58, 0x5c2c24, 1.5), p.fill(p.poly((-4, 28), (-4, 21), (204, 21), (212, 28)), 0x30303c), p.hline(-4, 62, 214, 0xe0b050), p.hline(-4, 32, 214, 0xe0b050)
    for i in range(6):
        x = 6 + i * 26 + (i > 3) * 28
        p.box(x, 38, 20, 19, 0x7c4430, 1.4), p.ramp(p.rect(x + 2, 40, 16, 15), 0xffe0a0, 0xe0a050), p.fill(p.rect(x + 2, 40, 3, 15), 0x24584c), p.fill(p.rect(x + 15, 40, 3, 15), 0x24584c), p.fill(p.rect(x + 7, 48, 6, 7), 0x5c3828), p.shine(x + 10, 48, 16, 0xffb850, .25), p.lamp(x + 10, 60, 46, 0xffc870, .5)
    p.wood(110, 34, 24, 52, 0x7c3c2c, True), p.ramp(p.rect(114, 40, 16, 18), 0xffe0a0, 0xe0a050), p.fill(p.rect(129, 62, 2, 5), BRASS), p.box(106, 86, 32, 4, 0x4c4440)
    tiny(p, 20, 67, "SLEEPING CAR", 0xf0d070), tiny(p, 150, 67, "DINING CAR", 0xf0d070), p.fill(p.rect(-4, 86, 214, 6), 0x201c24), p.fill(p.rect(0, 90, 214, 3), 0xc8c8c0)
    p.box(140, 6, 86, 17, 0x1c3c5c, 1.5), tiny(p, 146, 9, "8.25  NIGHT MAIL", 0xf8f0d8), tiny(p, 146, 15, "INVERLOCHTY", 0xf0c060), p.vline(148, 0, 6, 0x283448), p.vline(218, 0, 6, 0x283448)
    # the clock, the lamp, a barrow of mail and a holly wreath
    p.box(262, 4, 27, 27, 0x20242c, 1.6), dial(p, 275.5, 17.5, 11, 8, 15), p.vline(275, 0, 4, 0x20242c)
    for x in (246, 306):
        p.box(x, 0, 6, 94, 0x3c5c54, 1.7), p.box(x - 2, 88, 10, 8, 0x3c5c54, 1.5), p.box(x - 3, 40, 12, 3, 0x4c7468)
    p.fill(p.oval(249, 54, 8, 8), 0x2c6c3c, .2), p.fill(p.oval(249, 54, 4, 4), 0x3c5c54), p.fill(p.oval(245, 49, 1.4, 1.4), 0xe03030), p.fill(p.oval(254, 58, 1.4, 1.4), 0xe03030), p.fill(p.poly((245, 60), (253, 60), (255, 67), (249, 63), (243, 67)), 0xc83040)
    p.shadow(280, 126, 26, 4)
    for x in (264, 296):
        p.fill(p.oval(x, 122, 5, 5), 0x201c20), p.fill(p.oval(x, 122, 3, 3), 0x8c6438)
    p.box(256, 112, 50, 4, 0x4c6c5c), p.fill(p.oval(268, 105, 9, 8), 0xb0a080, .06, CLOUD, .3), p.fill(p.oval(284, 103, 10, 9), 0xa09070, .06, CLOUD, .3), p.fill(p.oval(297, 107, 7, 6), 0xb8a888, .06, CLOUD, .3), tiny(p, 279, 102, "GPO", 0x4c3c2c)
    p.front(p.rect(256, 95, 50, 32), 126)
    for x in (110, 230, 300):
        p.lamp(x, 30, 120, 0xf0e0b8, .8)
    fogbank(p, 0xc0c8d8, .4, 60, 104, 21, 180)
    return p


def title():
    import title as deco
    p = Pic(0xa8acd0, 37)
    snowsky(p, False)
    for i in range(46):
        q = (i * 7919) % (W * 60)
        p.dot(q % W, q // W, 0x98a8d0)
    p.fill(p.oval(286, 20, 12, 12), 0xf4f0dc), p.fill(p.oval(283, 18, 3, 2), 0xd8d4c4), p.shine(286, 20, 60, 0xa8bcf0, .5)
    p.fill(p.rect(0, 84, W, 34), 0x24345c, .03, CLOUD, .15)
    hills(p, 88, 0x2c3a60, 12, 2.2, .019), hills(p, 100, 0x3c4c78, 7, .2, .03)
    p.fill(p.rect(0, 100, W, 16), 0x3c4c78, .04, CLOUD, .15)
    snowground(p, 114, False)
    # the train across it, all its windows lit
    y = 104
    for k, (x, w, c) in enumerate(((-6, 74, 0x5c2c24), (71, 74, 0x5c2c24), (148, 70, 0x5c2c24), (221, 34, 0x24503c))):
        p.box(x, y, w, 20, c, 1.4), p.fill(p.rect(x, y - 3, w, 3), 0x90a0d0), p.fill(p.rect(x, y + 20, w, 3), 0x14141c)
        for i in range((w - 6) // 9 if k < 3 else 0):
            q = p.rect(x + 5 + i * 9, y + 5, 6, 7)
            p.fill(q, 0xffd070)
            p.light[q] = 1.5
        if k < 3:
            p.hline(x, y + 15, w, 0xe0b050), p.shine(x + w / 2, y + 10, 40, 0xffa040, .26, flat=.7), p.lamp(x + w / 2, y + 26, 60, 0xffb050, .8, .4)
    p.box(257, y + 2, 34, 13, 0x24503c, 1.5), p.box(255, y - 5, 12, 25, 0x24503c, 1.5), p.fill(p.rect(258, y - 1, 6, 8), 0xffa040), p.shine(261, y + 3, 16, 0xff8030, .6), p.fill(p.rect(284, y - 6, 5, 9), 0x1c1c24), p.fill(p.oval(291, y + 9, 4, 7), 0x1c1c24), p.fill(p.rect(256, y + 15, 38, 3), 0x8c2c28), p.fill(p.rect(270, y, 5, 3), BRASS)
    for x in (264, 274, 284):
        p.fill(p.oval(x, y + 20, 4, 4), 0x24202c)
    p.fill(p.poly((282, 130), (290, 108), (298, 98), (306, 94), (320, 100), (320, 130)), 0x6c7cac, .03, CLOUD, .2)
    p.fill(p.poly((0, 126), (60, 124), (120, 127), (190, 124), (260, 128), (320, 122), (320, 143), (0, 143)), 0x54648e, .03, CLOUD, .15)
    p.shine(294, y + 9, 22, 0xffe8a0, .7)
    for k in range(5):
        p.shine(280 - k * 13, 92 - k * 7 + (k % 2) * 3, 11 + k * 3, 0x8c94b8, .30 - k * .03)
    g = Pic(0xffffff)
    g.px[:] = -1
    a, b = ("DEATH TAKES", 27, 6, 2), ("THE SLEEPER", 27, 6, 2)
    xa, xb = 146 - deco.width(*a) // 2, 146 - deco.width(*b) // 2
    for i, (n, q) in enumerate(((60, 0xf4cc70), (44, 0xd89838), (28, 0xa86424))):
        g.px[76 + i * 4:78 + i * 4, 146 - n:146 + n] = rgb(q)
    deco.words(g, xa, 10, *a), deco.words(g, xb, 43, *b)
    m = g.px[..., 0] >= 0
    p.px[m], p.light[m], p.glow[m] = (g.px * .72)[m], 1, 0
    return p


PLACES = "kings dining_n corr_an corr_bn b1n b1 corr_a corr_b b3 b4 b5 b7 b8 dining galley van engine cutting box box_n siding title".split()


def shown(n):
    i, pal = quantise(globals()[n]().finish(), 200)
    return pal[i]


if __name__ == "__main__":
    from concurrent.futures import ProcessPoolExecutor
    names = sys.argv[2:] or PLACES
    with ProcessPoolExecutor(4) as ex:
        v = list(ex.map(shown, names))
    cols = 1 if len(v) == 1 else 2 if len(v) <= 8 else 3
    s = Image.new("RGB", (cols * (W * 2 + 4), (len(v) + cols - 1) // cols * (H * 2 + 4)))
    for k, a in enumerate(v):
        s.paste(Image.fromarray(a).resize((W * 2, H * 2), 0), (k % cols * (W * 2 + 4), k // cols * (H * 2 + 4)))
    s.save(sys.argv[1])
