#!/usr/bin/env python3
"""The rooms of Death Keeps Time (original; docs/TESSEL.md).
    python3 apps/tessel/rooms.py OUT.png [room ...]     a look at them, twice the size"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from brush import *         # noqa: E402,F403
from things import *        # noqa: E402,F403


def harmonia(p):
    p.shadow(209, 32, 18, 20, .6)
    p.box(199, 42, 21, 4, 0xf0e8dc), p.fill(p.poly((201, 42), (203, 26), (209, 18), (215, 26), (217, 42)), BRASS2, .1), p.fill(p.poly((203, 41), (205, 26), (209, 20), (210, 41)), BRASS, .06)
    dial(p, 209.5, 31, 6, 9, 12)
    for a in (20, 95, 140, 200, 290):
        q = math.radians(a)
        p.line(207, 28, 207 + 6 * math.cos(q), 28 + 6 * math.sin(q), 0x30281c)
    p.fill(p.oval(207, 28, 1.3, 1.3), 0x080606)
    p.fill(p.oval(209, 16, 2, 2), BRASS), p.vline(209, 12, 3, BRASS)


def study(harm=True, chair=None):
    p = Pic(0x484060)
    b = Box(p, 34, 286, 6, 92)
    p.fill(b.ceil, 0x6c5c4c, .04)
    b.paper(b.back, 0x2c5444, 0x3a6852), b.paper(b.lw, 0x2c5444, 0x34604c, flat=.75), b.paper(b.rw, 0x2c5444, 0x34604c, flat=.6)
    b.boards(0x6c4028)
    b.wainscot(0x6c3a22, 30)
    for m, k in ((b.lw, .7), (b.rw, .55)):
        yy = b.vy + (92 - 30 - b.vy) * np.abs(XX - b.vx) / (b.vx - 34)
        p.fill(m & (YY > yy), rgb(0x6c3a22) * k, .05, STREAKV, .2), p.fill(m & (np.abs(YY - yy) < 1.2), rgb(0x9c5c38) * k)
    p.fill(p.rect(34, 4, 252, 4), 0x94785c), p.hline(34, 8, 252, 0x3c2c20)
    rug(p, b, 60, 262, 100, 138)
    bookcase(p, 38, 16, 52, 76, 5, seed=2)
    window(p, 112, 22, 30, 42, curtain=0x742038)
    # the hole in the glass
    p.fill(p.oval(121, 33, 1.6, 1.6), 0x05060c)
    for a in range(0, 360, 45):
        q = math.radians(a + 12)
        p.line(121 + 2 * math.cos(q), 33 + 2 * math.sin(q), 121 + 5.5 * math.cos(q), 33 + 5.5 * math.sin(q), 0xa8b8d0)
    fireplace(p, 180, 92, 58, 42)
    p.fill(p.rect(197, 14, 24, 30), 0x2c5444)
    # the Harmonia, stopped at 9.12
    if harm:
        harmonia(p)
    for x in (184, 232):
        p.fill(p.rect(x, 38, 2, 8), 0xf0e8d0), p.fill(p.rect(x - 2, 45, 6, 1), BRASS), p.fill(p.poly((x, 38), (x + .5, 34), (x + 1, 38)), 0xffd060)
    wallclock(p, 260, 34, 7, (10, 8), tail=16)
    cuckoo(p, 160, 18, (10, 8))

    if chair:                       # its back to the window, its face to the fire
        wingchair(p, 146, 118)
        p.chair = p.poly((144, 97), (146, 80), (152, 72), (171, 72), (178, 80), (180, 97), (180, 114), (174, 119), (149, 119), (144, 114))
    if chair == "dead":
        p.fill(p.oval(162, 78, 4.6, 5), 0xd8b8a0), p.fill(p.poly((157, 77), (157, 72), (167, 72), (167, 77), (165, 75), (159, 75)), 0xb0b0b8), p.fill(p.rect(159, 80, 7, 1), 0xb0b0b8)       # asleep, one would say
        p.dot(160, 78, 0x604840), p.dot(161, 78, 0x604840), p.dot(164, 78, 0x604840), p.dot(165, 78, 0x604840)
        p.fill(p.poly((153, 88), (158, 84), (167, 84), (172, 88), (173, 101), (152, 101)), 0x5c2c44, .08), p.fill(p.poly((160, 84), (165, 84), (162, 92)), 0xf0f0f0)
        p.line(159, 85, 163, 98, 0x8c4c68), p.line(166, 85, 163, 98, 0x3c1c2c)
        p.fill(p.poly((152, 100), (174, 100), (177, 110), (175, 117), (150, 117), (149, 109)), 0x3c5878, .05, CLOUD, .3)       # a rug over the knees
        for k in range(151, 176, 5):
            p.vline(k, 102, 14, 0x546c90)
        p.hline(150, 106, 26, 0x546c90), p.hline(150, 112, 26, 0x546c90)
        p.line(169, 82, 176, 75, 0xf0d890, 2), p.line(168, 83, 170, 81, 0xe8ecf4)         # the paper-knife
    # desk across the front left, with a green lamp
    p.shadow(66, 124, 58, 9)
    p.wood(14, 98, 92, 25, 0x7c4426), p.box(10, 93, 100, 6, 0x945630, 1.5), p.fill(p.rect(26, 94, 62, 3), 0x2c5c40, .05)
    for x in (17, 79):
        for k in range(3):
            p.panel(x, 100 + k * 7, 24, 6, 0, False), p.fill(p.rect(x + 10, 102 + k * 7, 4, 1), BRASS)
    p.fill(p.rect(44, 100, 32, 23), 0x1c100c), p.panel(43, 100, 34, 6, 0, False), p.fill(p.rect(58, 102, 4, 1), BRASS), p.dot(60, 104, 0x100808)
    tablelamp(p, 26, 95)
    p.fill(p.rect(46, 92, 14, 2), 0xf0ead8), p.fill(p.rect(48, 91, 13, 1), 0xd8d0b8), p.fill(p.rect(70, 90, 5, 4), 0x202840), p.line(74, 90, 78, 84, 0xf0f0e8), p.fill(p.rect(88, 91, 8, 3), 0x7c2c24)
    p.front(p.rect(10, 93, 100, 31) | p.poly((17, 95), (22, 77), (31, 77), (36, 95)) | p.rect(74, 84, 5, 10), 122)
    p.lamp(212, 86, 96, 0xff9048, 1.15), p.lamp(26, 86, 88, 0xffe8a0, 1.35), p.lamp(209, 30, 60, 0xffd890, .7), p.lamp(126, 40, 60, 0x4868b0, .5), p.lamp(160, 130, 150, 0x906c50, .5)
    p.shine(26, 84, 30, 0xffe8a0, .22), p.shine(209, 84, 34, 0xff8030, .2), p.shine(184, 36, 9, 0xffc060, .5), p.shine(232, 36, 9, 0xffc060, .5)
    return p


def lamppost(p, x, base, h=88):
    p.shadow(x, base, 9, 3)
    c = 0x1c2630
    p.fill(p.rect(x - 1, base - h + 10, 3, h - 10), c), p.vline(x - 1, base - h + 10, h - 10, 0x4c6070), p.fill(p.rect(x - 3, base - 12, 7, 12), c), p.vline(x - 3, base - 12, 12, 0x4c6070), p.hline(x - 7, base - h + 16, 15, 0x34424c)
    m = p.poly((x - 5, base - h - 4), (x + 6, base - h - 4), (x + 3, base - h + 10), (x - 3, base - h + 10))
    p.fill(m, 0xffeca8), p.fill(p.poly((x - 7, base - h - 4), (x, base - h - 10), (x + 7, base - h - 4)), c), p.vline(x - 5, base - h - 4, 6, c), p.vline(x + 5, base - h - 4, 6, c), p.vline(x, base - h - 3, 12, 0xfffff0), p.dot(x, base - h - 11, c)


def house(p, x, w, top, base, wall, doorx=None, lit=(), floors=3, stucco=26, dc=0x203c30):
    """A tall house front of brick, stucco to the first floor."""
    m = p.rect(x, top, w, base - top)
    p.fill(m, wall, .05, CLOUD, .2)
    br = (YY % 3 == 0) | ((XX + (YY // 3 % 2) * 3) % 6 == 0)
    p.mul(m & br, .84)
    s = p.rect(x, base - stucco - 6, w, stucco + 6)
    p.fill(s, 0xb8b0a0, .04, CLOUD, .2), p.mul(s & (YY % 7 == 0), .72)
    p.box(x, base - stucco - 10, w, 4, 0xc8c0b0), p.box(x - 1, top, w + 2, 5, 0xb8b0a0)
    n = max(2, w // 24)
    fh = (base - stucco - 12 - top - 6) / max(floors - 1, 1)
    k = 0
    for f in range(floors):
        for i in range(n):
            wx = int(x + (i + .5) * w / n) - 6
            wy, hh = (int(top + 9 + f * fh), int(fh) - 11) if f < floors - 1 else (base - stucco - 1, stucco - 9)
            if f == floors - 1 and doorx is not None and abs(wx + 6 - doorx) < 16:
                continue
            on = k in lit
            k += 1
            p.box(wx - 2, wy - 3, 16, hh + 5, 0xc0b8a8)
            p.ramp(p.rect(wx, wy, 12, hh), 0xf8d080 if on else 0x101828, 0xd88838 if on else 0x26344c)
            if on:
                p.fill(p.rect(wx, wy, 3, hh), 0x9c4430), p.fill(p.rect(wx + 9, wy, 3, hh), 0x9c4430), p.shine(wx + 6, wy + hh / 2, 16, 0xf0a050, .28)
            p.vline(wx + 6, wy, hh, 0xc8c0b0), p.hline(wx, wy + hh // 2, 12, 0xc8c0b0), p.hline(wx - 3, wy + hh + 1, 18, 0xd0c8b8)
    if doorx is not None:
        for s2 in (-13, 10):
            p.box(doorx + s2, base - 36, 4, 30, 0xd8d0c0)
        p.box(doorx - 16, base - 41, 33, 5, 0xd8d0c0), p.fill(p.poly((doorx - 17, base - 41), (doorx, base - 49), (doorx + 17, base - 41)), 0xc8c0b0)
        p.ramp(p.oval(doorx, base - 30, 8, 7) & (YY < base - 30), 0xffe0a0, 0xe8a050)
        p.wood(doorx - 7, base - 30, 14, 24, dc, True)
        for a in (0, 1):
            p.panel(doorx - 5 + a * 6, base - 27, 4, 8, 0), p.panel(doorx - 5 + a * 6, base - 16, 4, 8, 0)
        p.dot(doorx + 4, base - 18, BRASS), p.fill(p.rect(doorx - 1, base - 17, 3, 1), BRASS), p.dot(doorx, base - 24, BRASS)
        for i in range(3):
            p.box(doorx - 11 - i * 2, base - 6 + i * 3, 23 + i * 4, 3, 0xb0a898)


def railings(p, x0, x1, base, h=15, c=0x141c28):
    for x in range(x0, x1, 4):
        p.vline(x, base - h, h, c), p.dot(x, base - h - 1, 0x50606c)
    p.hline(x0, base - h + 2, x1 - x0, 0x2c3a48), p.hline(x0, base - 3, x1 - x0, c)


def street(p, y, kerb=5, wet=0x30384c):
    p.wet = 60
    p.fill(p.rect(0, y, W, H - y), 0x6c7078, .06, CLOUD, .25)
    for yy, step in ((y + 5, 38), (y + 12, 46)):
        p.mul(p.rect(0, yy, W, 1), .75)
    u = (XX - 160) * 40 / np.maximum(YY - y + 34, 1)
    p.mul((YY >= y) & (np.abs(u / 9 - np.round(u / 9)) < .03), .8)
    k = y + 20
    p.box(0, k, W, kerb, 0x9094a0), p.fill(p.rect(0, k + kerb, W, H), wet, .1)
    z = 30 / np.maximum(YY - k + 6, 1)
    cob = ((np.floor((XX - 160) * z / 14 + (np.floor(z * 14) % 2) * .5) + np.floor(z * 14)) % 2 < 1) & (YY >= k + kerb)
    p.mul(cob, .84)
    return k + kerb


def fogbank(p, c=0x6c7c98, k=.35, y0=0, y1=H, seed=4, x0=-60):
    f = (0.65 * noise(seed, 46) + .35 * noise(seed + 1, 15)) * np.clip((YY - y0) / 30, 0, 1) * np.clip((y1 - YY) / 30, 0, 1) * np.clip((XX - x0) / 50, 0, 1)
    p.glow += (f * k)[..., None] * rgb(c)
    p.light *= (1 - .45 * f)[..., None]


def square():
    p = Pic(0x586890)
    p.ramp(p.rect(0, 0, W, 100), 0x0a1024, 0x2c3858)
    r = np.random.RandomState(3)
    for i in range(14):             # roofs far off
        x, h = i * 25 - 8, 30 + r.randint(26)
        p.fill(p.rect(x, 96 - h, 26, h), 0x1c2640), p.fill(p.rect(x + 5, 90 - h, 4, 8), 0x1c2640)
        if i % 3 == 0:
            p.fill(p.rect(x + 12, 104 - h, 3, 4), 0xc89850)
    house(p, -8, 74, 6, 100, 0x6c4438, lit=(4,), floors=4)
    house(p, 68, 122, 0, 100, 0x7c4c3c, doorx=130, lit=(2, 6, 10, 13), floors=4)
    house(p, 192, 76, 8, 100, 0x5c4038, doorx=230, lit=(1,), floors=4, dc=0x5c1c1c)
    street(p, 100)
    railings(p, 0, 106, 101), railings(p, 154, 206, 101), railings(p, 254, 272, 101)
    # the trees of the garden, on the right
    for bx, by, ln, a0, w in ((300, 122, 34, -1.6, 5), (322, 118, 34, -1.8, 5)):
        def limb(x, y, ln, a, w):
            if ln < 4:
                return
            x2, y2 = x + math.cos(a) * ln, y + math.sin(a) * ln
            p.line(x, y, x2, y2, 0x181820, max(1, int(w)))
            if w > 2:
                p.line(x - 1, y, x2 - 1, y2, 0x38404c)
            for d in (-.45, .15, .6):
                limb(x2, y2, ln * (.62 + .12 * r.rand()), a + d + (r.rand() - .5) * .3, w * .6)
        limb(bx, by, ln, a0, w)
    railings(p, 270, 320, 121, 18)
    lamppost(p, 86, 118, 92), lamppost(p, 258, 116, 84)
    p.front(p.rect(83, 22, 8, 96) | p.rect(78, 14, 17, 28), 118), p.front(p.rect(255, 28, 8, 90) | p.rect(250, 20, 17, 28), 116), p.front(p.rect(270, 102, 50, 20) & (p.px.sum(2) < 300), 121)
    for x, y in ((86, 32), (258, 38)):
        p.lamp(x, y, 120, 0xffd080, 1.25), p.shine(x, y, 38, 0xffc878, .55), p.shine(x, y, 90, 0xd8a868, .22)
        p.shine(x, 136, 40, 0xffc070, .3, flat=.35)
    p.lamp(130, 72, 40, 0xffd090, .6)
    fogbank(p, k=.55, y0=40, y1=150)
    return p


def hall():
    p = Pic(0x504858)
    b = Box(p, 40, 280, 4, 88)
    p.fill(b.ceil, 0x8c8070, .04)
    b.paper(b.back, 0x8c3a30, 0x7a2e28, "stripe"), b.paper(b.lw, 0x8c3a30, 0x7a2e28, flat=.7), b.paper(b.rw, 0x8c3a30, 0x7a2e28, flat=.6)
    b.tiles(0xd8d0bc, 0x3c3840)
    b.wainscot(0xc8bca4, 26, 24)
    p.fill(p.rect(40, 2, 240, 5), 0xd8ccb0), p.hline(40, 7, 240, 0x5c4434)
    rug(p, b, 40, 200, 96, 140, 0x2c4464, 0xc8a058, 0x7c2430)
    # the stairs go up to the right
    for i in range(13):
        x, y = 176 + i * 9, 88 - i * 6
        p.box(x, y - 6, W - x, 6, 0x9c6438, tex=STREAK), p.fill(p.rect(x + 1, y - 6, 9, 1), 0xd89c5c)
        p.fill(p.rect(x, y - 5, 9, 5), 0xd0c4ac), p.fill(p.rect(x + 2, y - 6, 7, 2), 0x9c2430)
    p.fill(p.poly((178, 90), (292, 14), (330, 14), (330, 90)) & (YY > 90 - (XX - 176) * 6 / 9 + 1), 0xb8ac94, .04)
    p.fill(p.poly((184, 88), (300, 11), (330, 11), (330, 88)) & (YY > 95 - (XX - 176) * 6 / 9), 0xa89c84, .04)
    for i in range(4):
        x = 214 + i * 27
        t = 96 - (x - 176) * 6 / 9 + 7
        p.fill(p.poly((x, 84), (x, t + 14), (x + 20, t + 1), (x + 20, 84)), 0x94886f), p.panel(x, int(t + 14), 20, int(84 - t - 14), 0)
    for i in range(13):
        x, y = 180 + i * 9, 82 - i * 6
        for d in (0, 4):
            p.vline(x + d, y - 24 - (3 if d else 0) + 0, 24, 0xe8e0cc), p.vline(x + d + 1, y - 24 - (3 if d else 0), 24, 0x8c8068)
    p.line(174, 60, 300, -24, 0x5c2c18, 4), p.line(174, 58, 300, -26, 0xa85c34, 1)
    p.wood(170, 50, 8, 39, 0x6c3420, True), p.fill(p.oval(174, 48, 5, 5), 0x8c4a2c), p.dot(172, 46, 0xf0b080)
    door(p, 118, 22, 34, 66, 0x7c4020)          # the study
    longcase(p, 46, 91, 82, 0x6c3420, (10, 8))
    longcase(p, 156, 89, 66, 0x8c5a30, (10, 8))
    wallclock(p, 100, 26, 6, (10, 8)), cuckoo(p, 82, 14, (10, 8))
    # the telephone on its little table
    table(p, 74, 66, 32, 92, 0x7c4426)
    p.fill(p.rect(88, 62, 8, 4), 0x14141c), p.fill(p.rect(91, 50, 2, 13), 0x24242c), p.vline(91, 50, 13, 0x707080), p.fill(p.poly((88, 47), (95, 46), (95, 51), (88, 51)), 0x1c1c24), p.vline(97, 52, 9, 0x24242c), p.fill(p.rect(96, 50, 3, 3), 0x24242c)
    p.fill(p.rect(77, 64, 8, 2), 0xe8e0c8)
    # umbrellas; the front door is on the left, the drawing room on the right wall
    m = p.poly((6, 24), (30, 33), (30, 105), (6, 128))
    p.fill(m, 0x244434, .05, STREAKV, .2), p.line(6, 24, 30, 33, 0xc8bca4, 3), p.line(5, 24, 5, 128, 0xc8bca4, 3), p.line(31, 33, 31, 105, 0xc8bca4, 3)
    p.fill(p.poly((10, 34), (26, 39), (26, 52), (10, 52)), 0x24345c), p.fill(p.poly((11, 36), (25, 41), (25, 50), (11, 50)), 0x5878a0)
    for y0, y1 in ((62, 80), (86, 108)):
        p.line(10, y0, 26, y0 - 2, 0x142820), p.line(10, y0, 10, y1, 0x142820), p.line(26, y0 - 2, 26, y1 - 4, 0x4c7860), p.line(10, y1, 26, y1 - 4, 0x4c7860)
    p.fill(p.rect(26, 76, 2, 4), BRASS)
    p.fill(p.poly((38, 96), (50, 96), (48, 114), (40, 114)), 0x8c6438, .1), p.hline(38, 96, 13, 0xd8a868)
    for x, c in ((41, 0x1c1c28), (44, 0x5c2434), (47, 0x20342c)):
        p.line(x, 100, x + 1, 84, c, 2), p.dot(x, 82, 0xb88850), p.dot(x + 2, 83, 0xb88850)
    p.front(p.rect(38, 81, 13, 34) & ~p.rect(38, 81, 13, 1), 114)
    # a chandelier
    p.vline(150, 0, 5, BRASS2)
    for a in range(-3, 4):
        x = 150 + a * 7
        p.vline(x, 8 - abs(a), 4, 0xfff0c0), p.fill(p.rect(x - 1, 12 - abs(a), 3, 1), BRASS)
    p.hline(130, 11, 41, BRASS2), p.fill(p.oval(150, 13, 4, 3), BRASS)
    p.lamp(150, 16, 190, 0xffe0a8, 1.05), p.lamp(150, 110, 110, 0xd0a880, .45), p.shine(150, 9, 34, 0xffe0a0, .4)
    return p


def club():
    p = Pic(0x3c2c58)
    p.fill(p.rect(0, 0, W, 86), 0x2c1c44, .05, CLOUD, .25)
    fan = np.arctan2(YY - 88, XX - 214)         # a great fan of the new decorative kind, behind the band
    rad = np.hypot(XX - 214, YY - 88)
    m = (rad < 84) & (YY < 80)
    ray = np.floor(fan * 14 / math.pi)
    p.fill(m & (ray % 2 == 0), 0x1c6c74, .04), p.fill(m & (ray % 2 != 0), 0xd89c3c, .04)
    p.fill(m & (np.abs(fan * 14 / math.pi - np.round(fan * 14 / math.pi)) * rad < 2.2), 0xf8dc90)
    p.fill(m & (np.abs(rad - 82) < 2), 0xf8dc90), p.fill(m & (np.abs(rad - 50) < 1.2), 0xf8dc90)
    for x in (0, 120, 304):                     # stepped pillars
        p.box(x, 0, 14, 86, 0x3c2c5c), p.box(x + 3, 0, 8, 86, 0x54407c), p.vline(x + 7, 0, 86, 0xd8a850)
        for k in range(3):
            p.box(x - k * 2, 8 - k * 4, 14 + k * 4, 4, 0xd8a850)
    # the bar on the left with its bottles, before a glass
    p.box(16, 10, 100, 56, 0x3c2014), p.ramp(p.rect(20, 14, 92, 46), 0x7090a0, 0x384458)
    p.px[p.rect(20, 14, 92, 46) & ((XX + YY) % 23 < 5)] *= 1.25
    r = np.random.RandomState(5)
    for sy in (30, 46, 61):
        x = 22
        while x < 108:
            c = [0x3c8c4c, 0xc87828, 0x8c2c34, 0xe8e0c0, 0x5c3c1c, 0x34608c, 0xd8b038][r.randint(7)]
            h, w = 8 + r.randint(5), 3 + r.randint(2)
            p.fill(p.rect(x, sy - h + 3, w, h - 3), c, .08), p.fill(p.rect(x + w // 2, sy - h, 1 + (w > 3), 4), c), p.vline(x, sy - h + 4, h - 5, np.minimum(rgb(c) * 1.7, 255)), p.fill(p.rect(x, sy - 5, w, 2), 0xe8dcc0)
            x += w + 1 + r.randint(3)
        p.hline(20, sy, 92, 0xd8a850), p.hline(20, sy + 1, 92, 0x3c2014)
    b = Box(p, 0, 320, 0, 86)
    b.vy, b.vx = 30, 170
    p.fill(YY >= 86, 0x5c3420)
    b.floor = YY >= 86
    b.boards(0x6c4028, .3)
    # the stage
    p.box(140, 80, 164, 7, 0xc88c4c, tex=STREAK), p.box(140, 87, 164, 8, 0x241830)
    for x in range(144, 302, 8):
        p.fill(p.oval(x + 2, 91, 1.6, 1.6), 0xffe8a0)
    # a piano
    p.wood(240, 48, 44, 34, EBONY), p.box(236, 46, 52, 4, 0x3c2c2c, 1.8), p.fill(p.rect(240, 62, 44, 4), 0xf0ece0)
    for x in range(241, 284, 3):
        p.vline(x, 62, 2, 0x100c10)
    p.box(236, 66, 52, 3, 0x342426, 1.6), p.fill(p.rect(254, 52, 14, 8), 0xf0e8d0), p.line(256, 54, 266, 54, 0x504840), p.line(256, 57, 266, 57, 0x504840), p.fill(p.rect(276, 40, 3, 6), 0xb8d0d8), p.fill(p.rect(276, 43, 3, 3), 0xc87830)
    # drums
    p.fill(p.oval(172, 70, 12, 11), 0xc8a050), p.fill(p.oval(172, 70, 10.5, 9.8), 0xf0e4cc)
    for i, c in enumerate("HC"):
        for y, row in enumerate({"H": ("1.1", "1.1", "111", "1.1", "1.1"), "C": (".11", "1..", "1..", "1..", ".11")}[c]):
            for xx, q in enumerate(row):
                if q == "1":
                    p.dot(168 + i * 5 + xx, 68 + y, 0x8c2434)
    p.box(156, 62, 10, 8, 0x8c2434), p.hline(156, 62, 10, 0xf0e4cc), p.line(186, 48, 186, 80, 0xb0b0b8), p.fill(p.oval(186, 48, 8, 1.4), BRASS), p.line(152, 52, 152, 80, 0xb0b0b8), p.fill(p.oval(152, 52, 6, 1.2), BRASS)
    # the bar's counter
    p.shadow(66, 100, 66, 6)
    p.box(8, 70, 112, 4, 0xb87848, 1.5), p.wood(10, 74, 108, 24, 0x5c2c1c, True)
    for x in range(12, 112, 18):
        p.panel(x, 77, 16, 17, 0), p.fill(p.poly((x + 8, 79), (x + 13, 85), (x + 8, 92), (x + 3, 85)), 0xc89040)
    p.hline(10, 96, 108, BRASS)
    for x in (30, 34, 92):
        p.fill(p.rect(x, 65, 3, 3), 0xc8e0e8), p.vline(x + 1, 68, 2, 0xc8e0e8)
    p.fill(p.rect(60, 62, 5, 8), 0xd0d4dc), p.fill(p.rect(61, 60, 3, 2), 0x9094a0), p.vline(60, 62, 8, 0xffffff)
    for x in (26, 52, 78, 104):
        p.shadow(x, 112, 7, 3), p.fill(p.rect(x - 1, 90, 2, 21), 0x8890a0), p.fill(p.oval(x, 111, 5, 1.6), 0x60687c), p.fill(p.oval(x, 89, 6, 2.6), 0x9c2434), p.hline(x - 4, 87, 8, 0xe05058)
        p.front(p.rect(x - 7, 86, 14, 27) & (p.oval(x, 89, 6, 2.6) | p.rect(x - 1, 90, 2, 21) | p.oval(x, 111, 5, 1.6)), 112)
    # little tables with little lamps
    for x, y in ((150, 134), (262, 138)):
        p.shadow(x, y + 1, 22, 5)
        p.fill(p.rect(x - 2, y - 16, 4, 16), 0x241820)
    for x, y in ((150, 134), (262, 138)):
        m = p.oval(x, y - 20, 21, 5.5)
        c = p.rect(x - 20, y - 20, 41, 10) & (((XX - x) / 21) ** 2 < 1) & (YY < y - 14 + 3 * np.abs(np.sin(XX * .5)) + 4 * np.sqrt(np.clip(1 - ((XX - x) / 21) ** 2, 0, 1)))
        p.fill(c, 0xc0b4b8, .05), p.mul(c & (np.sin(XX * 1.1) > .2), .75)
        p.fill(m, 0xf0e4e0, .02)
        p.fill(p.rect(x - 1, y - 31, 2, 10), BRASS), p.fill(p.poly((x - 3, y - 36), (x + 3, y - 36), (x + 6, y - 29), (x - 6, y - 29)), 0xf07858), p.hline(x - 6, y - 29, 13, 0xffe8b0)
        p.fill(p.rect(x + 9, y - 26, 3, 4), 0xc8e0e8), p.vline(x + 10, y - 22, 3, 0xc8e0e8)
        p.front(m | c | p.rect(x - 1, y - 31, 2, 10) | p.poly((x - 3, y - 36), (x + 3, y - 36), (x + 6, y - 29), (x - 6, y - 29)) | p.rect(x - 2, y - 16, 4, 16) | p.rect(x + 9, y - 26, 4, 8), y)
        p.lamp(x, y - 28, 56, 0xff9868, .95), p.shine(x, y - 30, 16, 0xff9060, .4)
    b1 = p.beam([(196, -4), (206, -4), (238, 82), (186, 82)], 0xfff0c8, .7)
    b2 = p.beam([(296, -4), (304, -4), (290, 82), (240, 82)], 0xc890ff, .6)
    p.glow += (b1 * .09)[..., None] * rgb(0xfff0c8) + (b2 * .08)[..., None] * rgb(0xc890ff)
    p.lamp(66, 34, 80, 0xffd890, .95), p.lamp(214, 60, 110, 0xffc890, .75), p.lamp(214, 92, 90, 0xffb860, .5, .4)
    fogbank(p, 0x9888b0, .16, 0, 100, 9)
    return p


def flat():
    """Tessel's rooms in Marrow Street: everything square to everything else."""
    p = Pic(0x504c60)
    b = Box(p, 30, 290, 6, 90)
    p.fill(b.ceil, 0x8c8478, .03)
    b.paper(b.back, 0xc8a868, 0xb08c50, "stripe"), b.paper(b.lw, 0xc8a868, 0xb08c50, flat=.75), b.paper(b.rw, 0xc8a868, 0xb08c50, flat=.65)
    b.boards(0x7c5030)
    b.skirting(0x5c3420, 8)
    p.fill(p.rect(30, 4, 260, 4), 0xe0d4b8), p.hline(30, 8, 260, 0x6c5434)
    rug(p, b, 90, 240, 98, 136, 0x2c5c58, 0xd8b870, 0x5c2430)
    window(p, 58, 20, 34, 44, curtain=0x2c5c58)
    # the timetables, in order
    bookcase(p, 236, 22, 46, 68, 4, 0x6c3a22, seed=8)
    for i in range(14):
        p.fill(p.rect(240 + i * 3, 25, 2, 12), 0xc83830 if i % 2 else 0xd8d0b0), p.dot(240 + i * 3, 28, 0x302018)
    fireplace(p, 124, 90, 50, 40, 0x8c5c48)
    mantelclock(p, 141, 46, (9, 40))
    p.fill(p.rect(128, 40, 4, 6), 0x3c5c8c), p.fill(p.rect(166, 40, 4, 6), 0x3c5c8c), p.fill(p.rect(129, 38, 2, 2), 0xf0e0c0), p.fill(p.rect(167, 38, 2, 2), 0xf0e0c0)
    picture(p, 128, 10, 42, 24, "sea", 4)
    # a map of the railways of Switzerland
    p.shadow(208, 34, 22, 20, .7), p.box(190, 14, 38, 34, 0x3c2418), p.fill(p.rect(192, 16, 34, 30), 0xe8dcb4, .05)
    p.fill(p.poly((195, 36), (199, 25), (208, 20), (220, 22), (224, 30), (218, 40), (206, 42)), 0xb8c890, .06)
    for a in (((197, 34), (207, 28)), ((207, 28), (219, 25)), ((207, 28), (212, 39)), ((219, 25), (217, 38)), ((207, 28), (206, 21))):
        p.line(*a[0], *a[1], 0xb82c28)
    for x, y in ((197, 34), (207, 28), (219, 25), (212, 39), (217, 38)):
        p.fill(p.rect(x - 1, y - 1, 2, 2), 0x201818)
    # door on the left wall
    m = p.poly((4, 22), (24, 31), (24, 104), (4, 126))
    p.fill(m, 0x6c3a22, .05, STREAKV, .25), p.line(4, 22, 24, 31, 0xa86c40, 3), p.line(3, 22, 3, 126, 0xa86c40, 3), p.line(25, 31, 25, 104, 0xa86c40, 3)
    for y0, y1 in ((34, 58), (66, 104)):
        p.line(8, y0, 21, y0 + 4, 0x301810), p.line(8, y0, 8, y1 + 2, 0x301810), p.line(21, y0 + 4, 21, y1 - 4, 0xa86c40), p.line(8, y1 + 2, 21, y1 - 4, 0xa86c40)
    p.fill(p.rect(20, 66, 2, 4), BRASS)
    # hat stand, desk with the telephone and the gas ring
    p.fill(p.rect(38, 40, 2, 56), 0x4c2818), p.vline(38, 40, 56, 0x9c6040), p.line(33, 98, 39, 90, 0x4c2818, 2), p.line(45, 98, 39, 90, 0x4c2818, 2), p.line(34, 40, 39, 45, 0x7c4830, 2), p.line(44, 40, 39, 45, 0x7c4830, 2)
    p.fill(p.oval(34, 38, 6, 2), 0x24242c), p.fill(p.oval(34, 35, 4, 4), 0x2c2c38)
    table(p, 184, 70, 46, 95, 0x7c4426)
    p.fill(p.rect(190, 66, 8, 4), 0x14141c), p.fill(p.rect(193, 54, 2, 13), 0x24242c), p.vline(193, 54, 13, 0x808090), p.fill(p.poly((190, 51), (197, 50), (197, 55), (190, 55)), 0x1c1c24), p.vline(199, 56, 9, 0x24242c)
    p.fill(p.rect(206, 60, 12, 9), 0xc8ccd4), p.fill(p.rect(209, 57, 6, 3), 0xa0a4b0), p.line(218, 61, 222, 58, 0xc8ccd4, 2), p.hline(206, 60, 12, 0xffffff), p.fill(p.rect(204, 69, 16, 1), 0x302830), p.vline(208, 61, 7, 0xffffff)
    wingchair(p, 100, 112, 0x2c4c6c, 28, 42), p.front(p.rect(97, 70, 35, 43) & (YY < 112) & (p.px.sum(2) > 0) & (p.poly((97, 112), (97, 90), (100, 78), (108, 70), (121, 70), (128, 78), (132, 90), (132, 112))), 111)
    plant(p, 58, 98, 0x7c3c2c, 26)
    standard(p, 262, 108, 72), p.front(p.poly((255, 36), (268, 36), (275, 56), (249, 56)) | p.rect(261, 46, 2, 62) | p.oval(262, 107, 6, 2), 108)
    p.lamp(262, 50, 150, 0xffdc98, 1.3), p.lamp(149, 86, 80, 0xff9048, .8), p.lamp(75, 40, 60, 0x4868b0, .5), p.lamp(150, 120, 120, 0xb08c68, .4)
    p.shine(262, 50, 34, 0xffdc90, .3), p.shine(149, 80, 26, 0xff8030, .2)
    return p


def drawing(t=(10, 9)):
    p = Pic(0x504c60)
    b = Box(p, 26, 294, 4, 88)
    p.fill(b.ceil, 0xa89c8c, .03)
    b.paper(b.back, 0x587890, 0x7094a8), b.paper(b.lw, 0x587890, 0x64889c, flat=.75), b.paper(b.rw, 0x587890, 0x64889c, flat=.65)
    b.boards(0x7c5030)
    b.wainscot(0xe0d8c8, 24, 26)
    p.fill(p.rect(26, 2, 268, 5), 0xf0e8d8), p.hline(26, 7, 268, 0x4c5c68)
    rug(p, b, 60, 270, 98, 138, 0x4c5c80, 0xd8c090, 0x7c3444)
    window(p, 52, 18, 32, 46, curtain=0x8c3c5c), window(p, 238, 18, 32, 46, curtain=0x8c3c5c)
    fireplace(p, 126, 88, 64, 42, 0xe8e0d4)
    m = p.rect(140, 10, 36, 32)
    p.shadow(158, 28, 26, 22, .7), p.box(137, 7, 42, 37, BRASS, 1.4), p.ramp(p.rect(140, 10, 36, 31), 0x88a0b0, 0xb8b0a0), p.mul(p.rect(140, 10, 36, 31) & ((XX + YY) % 29 < 6), 1.25)
    mantelclock(p, 128, 42, t, 0x7c3422, 11), p.fill(p.rect(182, 34, 5, 8), 0x3c5c8c), p.fill(p.oval(184.5, 31, 5, 4), 0xe85868), p.fill(p.oval(182, 33, 2, 2), 0xf8b0b0), p.fill(p.oval(187, 32, 2, 2), 0x4c8c4c)
    picture(p, 100, 16, 20, 28, 0x5c2430, 5), picture(p, 200, 16, 24, 20, "land", 6)
    # the wireless, on its stand by the window
    table(p, 198, 66, 32, 92, 0x5c3420)
    p.wood(201, 50, 26, 16, 0x8c4c28), p.fill(p.oval(208, 58, 5, 5), 0x3c2418), p.fill(p.oval(208, 58, 4, 4), 0xb89868), p.mul(p.oval(208, 58, 4, 4) & (XX % 2 == 0), .6), p.fill(p.rect(215, 53, 9, 4), 0xf8e0a0), p.fill(p.rect(216, 60, 2, 2), 0xe8dcc0), p.fill(p.rect(221, 60, 2, 2), 0xe8dcc0)
    # the sofa
    c = rgb(0xb89048)
    p.shadow(74, 116, 46, 7)
    p.fill(p.poly((36, 86), (44, 80), (104, 80), (112, 86), (112, 106), (36, 106)), c, .06, CLOUD, .2), p.hline(44, 80, 60, c * 1.5)
    for x in range(48, 104, 11):
        p.dot(x, 88, c * .45), p.dot(x + 1, 88, c * 1.4), p.dot(x + 5, 94, c * .45)
    p.fill(p.rect(40, 100, 68, 8), c * 1.2, .06), p.hline(40, 100, 68, c * 1.6), p.vline(74, 101, 7, c * .6), p.fill(p.rect(38, 108, 72, 7), c * .75, .06)
    for x in (30, 108):
        p.fill(p.rect(x, 94, 10, 21), c * 1.05, .06), p.fill(p.oval(x + 5, 94, 5.5, 4), c * 1.35), p.fill(p.oval(x + 5, 94, 2.5, 2), c * .8)
    for x in (34, 111):
        p.fill(p.rect(x, 115, 3, 3), DARKW)
    p.front(p.poly((30, 116), (30, 92), (36, 84), (44, 80), (104, 80), (112, 84), (118, 92), (118, 116)), 112)
    # the parrot's cage upon its pole
    x = 272
    p.shadow(x, 118, 9, 3), p.fill(p.rect(x - 1, 76, 2, 42), BRASS2), p.vline(x - 1, 76, 42, BRASS), p.fill(p.oval(x, 117, 7, 2), BRASS2)
    dome = (p.oval(x, 58, 12, 12) & (YY < 58)) | p.rect(x - 12, 58, 24, 18)
    p.mul(dome, .7)
    p.fill(dome & ((XX - x) % 4 == 0), BRASS), p.hline(x - 12, 58, 24, BRASS), p.box(x - 13, 74, 26, 4, BRASS2), p.fill(p.oval(x, 45, 2, 2), BRASS), p.hline(x - 7, 69, 14, 0x8c6438)
    p.front(dome & ((XX - x) % 4 == 0) | p.rect(x - 13, 74, 26, 4) | p.rect(x - 1, 78, 2, 40) | p.oval(x, 117, 7, 2), 117)
    m = p.poly((3, 20), (20, 28), (20, 100), (3, 118))
    p.fill(m, 0xe0d8c8, .05), p.line(2, 20, 21, 28, 0xf0e8d8, 3), p.line(2, 20, 2, 118, 0xf0e8d8, 2), p.line(22, 28, 22, 99, 0xf0e8d8, 2)
    for y0, y1 in ((32, 56), (64, 98)):
        p.line(6, y0, 17, y0 + 4, 0x8c8478), p.line(6, y0, 6, y1 + 2, 0x8c8478), p.line(17, y0 + 4, 17, y1 - 4, 0xffffff), p.line(6, y1 + 2, 17, y1 - 4, 0xffffff)
    p.fill(p.rect(17, 64, 2, 4), BRASS)
    plant(p, 34, 92, 0x2c6c7c, 24, 4)
    p.vline(160, 0, 3, BRASS)
    p.lamp(160, 10, 190, 0xffe8b8, 1.05), p.lamp(158, 84, 84, 0xff9850, .7), p.lamp(160, 126, 130, 0xb09c80, .4), p.lamp(214, 54, 30, 0xffe0a0, .4)
    p.shine(158, 78, 26, 0xff8030, .18)
    return p


def kitchen():
    p = Pic(0x4c4454)
    b = Box(p, 24, 296, 0, 88)
    p.fill(b.back, 0xe0d8c0, .03, CLOUD, .1), p.fill(b.lw, 0xb8b09c, .03), p.fill(b.rw, 0xa09884, .03)
    til = b.back & (YY > 40)
    p.fill(til, 0xe8ecec, .02), p.mul(til & ((YY % 8 == 0) | ((XX + (YY // 8 % 2) * 4) % 8 == 0)), .78), p.fill(p.rect(24, 38, 272, 3), 0x3c6c80)
    b.tiles(0xb85c40, 0x9c4834, .5)
    # the range
    p.shadow(72, 92, 44, 5)
    p.box(36, 6, 76, 36, 0xc8c0a8, tex=CLOUD), p.box(32, 40, 84, 5, 0x6c3a22)
    p.fill(p.rect(42, 45, 64, 44), 0x1c1418)
    p.box(38, 56, 72, 34, 0x2c3038, 1.8), p.box(36, 54, 76, 4, 0x3c424c, 1.9)
    for x in (42, 82):
        p.box(x, 62, 22, 18, 0x343a44, 1.7), p.hline(x + 5, 66, 12, 0xb0b8c0)
    p.fill(p.rect(66, 62, 14, 12), 0x100808), p.ramp(p.rect(67, 66, 12, 7), 0xf8a030, 0xd84818)
    for x in range(67, 80, 3):
        p.vline(x, 62, 12, 0x14141c)
    p.fill(p.rect(46, 44, 16, 10), 0xb86838), p.hline(46, 44, 16, 0xf0b080), p.fill(p.rect(52, 41, 4, 3), 0x8c4c28), p.vline(48, 45, 8, 0xe89860)
    p.fill(p.oval(94, 48, 8, 6), 0x303848), p.fill(p.rect(91, 40, 6, 3), 0x303848), p.line(86, 47, 82, 43, 0x303848, 2), p.dot(90, 45, 0x90a0b8), p.dot(91, 44, 0x90a0b8)
    for x, c in ((44, 0xc87840), (56, 0xc87840), (68, 0xc87840), (82, 0xb06830)):       # pans in a row
        r = 5 if x < 80 else 6
        p.vline(x, 14, 8, 0x5c4030), p.fill(p.oval(x + .5, 14 + 8 + r, r, r), c), p.fill(p.oval(x - .5, 13 + 8 + r, r - 2, r - 2), rgb(c) * 1.3)
    # the dresser
    p.wood(176, 10, 74, 80, 0x54789c, True), p.box(173, 7, 80, 4, 0x6088a8), p.box(173, 52, 80, 4, 0x6c94b4)
    for sy in (22, 36, 50):
        p.fill(p.rect(180, sy - 11, 66, 11), 0x34506c)
        for x in range(183, 244, 11):
            if sy < 45:
                p.fill(p.oval(x + 4, sy - 5, 4.6, 4.6), 0xf0f0f0), p.fill(p.oval(x + 4, sy - 5, 3, 3), 0x4870b0), p.fill(p.oval(x + 4, sy - 5, 2, 2), 0xf0f0f0)
            else:
                p.fill(p.rect(x + 1, sy - 6, 6, 6), 0xd8b070 if x % 2 else 0xe8e8e0), p.fill(p.rect(x + 2, sy - 8, 4, 2), 0x7c4c28)
        p.hline(180, sy, 66, 0x80a8c8)
    for x in (180, 204, 228):
        p.panel(x, 58, 20, 8, 0, False), p.fill(p.rect(x + 9, 61, 3, 2), BRASS), p.panel(x, 69, 20, 18, 0), p.fill(p.rect(x + (16 if x < 220 else 2), 77, 2, 2), BRASS)
    p.fill(p.rect(232, 40, 10, 10), 0x9c2430), p.hline(232, 43, 10, 0xf0e0c0), p.hline(232, 46, 10, 0xf0e0c0)       # RAT POISON
    # clock, wireless with its horn, back door
    wallclock(p, 142, 24, 9, (10, 11), 0x3c3c44)
    p.box(262, 58, 26, 4, 0x8c6438), p.wood(265, 47, 14, 11, 0x5c3420), p.fill(p.rect(267, 50, 4, 4), 0xf0d890), p.fill(p.rect(274, 50, 3, 3), 0xc8c0b0)
    p.line(280, 57, 282, 44, 0x2c2430, 3), p.fill(p.poly((281, 46), (272, 28), (294, 26), (284, 46)), 0x3c3040, .05), p.fill(p.oval(283, 27, 11, 4), 0x5c4c60), p.fill(p.oval(283, 27, 8, 2.6), 0x181018)
    m = p.poly((2, 16), (18, 24), (18, 98), (2, 116))
    p.fill(m, 0x44684c, .05, STREAKV, .2), p.line(1, 16, 19, 24, 0x8c9c80, 3), p.line(20, 24, 20, 98, 0x8c9c80, 2)
    p.line(5, 60, 15, 60, 0x243c2c), p.fill(p.rect(15, 62, 2, 4), BRASS)
    # the table in the middle, scrubbed
    p.shadow(166, 128, 62, 7)
    for x in (112, 214):
        p.fill(p.rect(x, 106, 5, 22), 0x9c6c40), p.vline(x, 106, 22, 0xd8a870)
    p.wood(104, 98, 122, 6, 0xd8a870), p.fill(p.rect(108, 104, 114, 5), 0xa87848), p.hline(108, 108, 114, 0x6c4828)
    p.fill(p.oval(134, 95, 12, 5), 0xe8dcc8), p.fill(p.oval(134, 94, 9, 3.4), 0xc8b89c), p.line(136, 93, 146, 84, 0xc89860, 2)       # a bowl
    p.fill(p.rect(166, 88, 10, 10), 0xc8d0dc), p.fill(p.oval(171, 88, 5, 2), 0xffffff), p.fill(p.oval(196, 97, 11, 2.4), 0xf0f0f0), p.fill(p.rect(188, 91, 16, 5), 0x9c6030), p.fill(p.oval(196, 91, 8, 2.4), 0xd89c50)
    for x, c in ((152, 0xd84030), (157, 0xd84030), (155, 0x58943c)):
        p.fill(p.oval(x, 96, 3, 2.6), c)
    p.front(p.rect(104, 98, 122, 11) | p.rect(112, 106, 5, 22) | p.rect(214, 106, 5, 22) | p.oval(134, 95, 12, 5) | p.rect(166, 87, 10, 11) | p.rect(186, 88, 21, 11) | p.rect(149, 93, 12, 6) | p.poly((134, 93), (146, 82), (148, 85), (138, 95)), 126)
    p.vline(166, 0, 10, 0x4c4038), p.fill(p.poly((158, 16), (166, 9), (175, 16)), 0x2c6444), p.hline(158, 16, 18, 0xfff4c0)
    p.lamp(166, 20, 190, 0xffecc0, 1.15), p.lamp(72, 72, 60, 0xff8838, .8), p.lamp(160, 124, 120, 0xa89078, .35), p.shine(166, 17, 26, 0xfff0c0, .35), p.shine(73, 68, 18, 0xff7020, .25)
    return p


def clocks():
    """Finch's shop in Clerkenwell. No two agree."""
    p = Pic(0x484058)
    b = Box(p, 20, 300, 0, 90)
    b.paper(b.back, 0x6c5c40, 0x7c6c4c, "dots"), p.fill(b.lw, 0x54462f, .04), p.fill(b.rw, 0x483c2a, .04)
    b.boards(0x5c3c26)
    b.wainscot(0x4c3020, 22)
    r = np.random.RandomState(12)
    # the shop window at the left, HCNIF backwards
    p.box(22, 14, 66, 50, 0x3c5c4c), p.ramp(p.rect(25, 17, 60, 44), 0x101830, 0x3c4c68), p.px.__setitem__(p.rect(25, 17, 60, 44), (p.px * (.75 + .6 * CLOUD[..., None]))[p.rect(25, 17, 60, 44)])
    p.vline(54, 17, 44, 0x3c5c4c), p.vline(55, 17, 44, 0x5c8c74)
    for k, g in enumerate(("H", "C", "N", "I", "F")):
        rows = {"H": ("1..1", "1..1", "1111", "1..1", "1..1"), "C": ("111.", "...1", "...1", "...1", "111."), "N": ("1..1", "11.1", "1.11", "1..1", "1..1"), "I": (".1..", ".1..", ".1..", ".1..", ".1.."), "F": ("1111", "...1", ".111", "...1", "...1")}[g]
        for y, row in enumerate(rows):
            for x, c in enumerate(row):
                if c == "1":
                    p.fill(p.rect(29 + k * 11 + x * 2, 24 + y * 2, 2, 2), 0xd8b050)
    longcase(p, 94, 92, 84, 0x6c3420, (3, 20)), longcase(p, 116, 91, 70, 0x3c2820, (11, 47)), longcase(p, 276, 92, 88, 0x7c4c2c, (6, 5))
    for i, (x, y, rr) in enumerate(((146, 14, 8), (168, 26, 6), (188, 12, 7), (208, 30, 8), (230, 13, 9), (252, 28, 6), (148, 40, 5), (186, 38, 6), (254, 10, 5), (232, 42, 6))):
        wallclock(p, x, y, rr, (r.randint(12), r.randint(60)) if i != 5 else (11, 10), [MAHOG, 0x4c2c20, 0x8c5c34, 0x2c2c34][i % 4], tail=8 if i in (1, 5) else 0)
    p.box(140, 60, 130, 3, 0x8c5c38), p.box(142, 63, 3, 8, 0x5c3420), p.box(264, 63, 3, 8, 0x5c3420)
    for i, x in enumerate((146, 170, 196, 222, 246)):
        mantelclock(p, x, 60, (r.randint(12), r.randint(60)), [0x2c2a30, 0x7c3422, 0xc8b898, 0x2c4c54, BRASS2][i], 13)
    # the bench he works at
    p.shadow(206, 122, 66, 7)
    p.wood(150, 92, 112, 5, 0x9c6840), p.wood(154, 97, 104, 24, 0x5c3824, True)
    for x in (158, 192, 226):
        for k in range(2):
            p.panel(x, 100 + k * 10, 30, 8, 0, False), p.fill(p.rect(x + 13, 103 + k * 10, 4, 1), BRASS)
    for x, y, c in ((166, 90, BRASS), (172, 90, 0xb0b8c8), (178, 91, BRASS2), (240, 90, 0xc8c8d0), (234, 91, BRASS)):
        p.fill(p.oval(x, y, 3, 2), c), p.dot(x, y, 0x302018)
    p.fill(p.rect(186, 82, 13, 10), BRASS2), p.fill(p.oval(192, 87, 3, 3), 0x302018), p.fill(p.oval(192, 87, 2, 2), BRASS), p.hline(186, 82, 13, 0xfff0b0)
    p.fill(p.rect(248, 82, 6, 10), 0x5c7c94), p.fill(p.rect(249, 79, 4, 3), 0x3c2c20), p.fill(p.rect(248, 86, 6, 3), 0xf0e8d0)      # a jar, with a gap where its brother was
    p.line(216, 91, 212, 74, BRASS2, 2), p.line(212, 74, 222, 66, BRASS2, 2), p.fill(p.poly((218, 62), (228, 66), (224, 74), (214, 70)), 0x3c7c5c), p.line(215, 71, 223, 74, 0xfff0b0, 1)
    p.front(p.rect(150, 92, 112, 30) | p.rect(163, 87, 20, 6) | p.rect(186, 82, 13, 10) | p.rect(248, 79, 6, 13) | p.rect(231, 88, 13, 5), 120)
    m = p.poly((2, 22), (14, 27), (14, 102), (2, 116))
    p.fill(m, 0x3c5c4c, .05), p.fill(p.poly((4, 30), (12, 34), (12, 64), (4, 64)), 0x28344c), p.line(1, 21, 16, 27, 0x5c8c74, 2), p.line(16, 27, 16, 101, 0x5c8c74, 2), p.fill(p.rect(11, 70, 2, 3), BRASS)
    p.lamp(218, 72, 130, 0xffdc90, 1.35), p.lamp(120, 20, 130, 0xffd090, .7), p.lamp(56, 60, 60, 0x4868a8, .5), p.lamp(150, 130, 120, 0x9c7c58, .4), p.shine(220, 76, 34, 0xffe0a0, .3)
    return p


def chemist():
    p = Pic(0x505068)
    b = Box(p, 18, 302, 0, 88)
    p.fill(b.back, 0x3c6458, .04), p.fill(b.lw, 0x2c4c44, .04), p.fill(b.rw, 0x284038, .04)
    b.tiles(0xe0dccc, 0x5c7c74, .45)
    r = np.random.RandomState(7)
    p.wood(24, 2, 214, 84, 0x7c4c2c, True)
    for sy in (18, 34, 50):
        p.fill(p.rect(28, sy - 13, 206, 13), 0x2c1c14)
        x = 30
        while x < 228:
            c, w, h = [0xe8e8e0, 0x3c7c5c, 0x34548c, 0x9c6428, 0xd8e0e0, 0x8c3c34][r.randint(6)], 5 + r.randint(3), 9 + r.randint(3)
            p.fill(p.rect(x, sy - h + 2, w, h - 2), c, .04), p.fill(p.rect(x + 1, sy - h, w - 2, 2), rgb(c) * .8), p.vline(x + 1, sy - h + 3, h - 4, np.minimum(rgb(c) * 1.4 + 20, 255)), p.fill(p.rect(x + 1, sy - 6, w - 2, 3), 0xf0e4c0), p.dot(x + 2, sy - 5, 0x5c2c20)
            x += w + 1 + (r.rand() < .2)
        p.hline(26, sy, 210, 0xb87848), p.hline(26, sy + 1, 210, 0x3c2014)
    for i in range(16):
        for k in range(3):
            p.box(28 + i * 13, 54 + k * 10, 12, 9, 0x8c5c38), p.fill(p.rect(31 + i * 13, 56 + k * 10, 6, 2), 0xf0e8d0), p.dot(34 + i * 13, 60 + k * 10, BRASS)
    # three great carboys in the window at the right
    p.box(244, 8, 54, 60, 0x7c4c2c), p.ramp(p.rect(248, 12, 46, 52), 0x101830, 0x3c4c68)
    for x, c in ((257, 0xd83830), (271, 0x30a858), (285, 0x3070d8)):
        p.fill(p.oval(x, 54, 6.4, 8), c), p.fill(p.rect(x - 1, 38, 3, 10), rgb(c) * .8), p.fill(p.oval(x + .5, 36, 2, 3), 0xd8e0e8), p.fill(p.oval(x - 2, 51, 1.4, 3), np.minimum(rgb(c) * 1.3 + 90, 255)), p.shine(x, 54, 16, c, .35), p.lamp(x, 70, 40, c, .5)
    p.box(242, 63, 58, 4, 0xa86c40)
    # the counter
    p.shadow(130, 116, 96, 7)
    p.box(40, 86, 180, 4, 0xf0ece4, 1.1), p.wood(44, 90, 172, 26, 0x6c3a22, True)
    for x in range(48, 206, 24):
        p.panel(x, 93, 21, 19, 0), p.panel(x + 2, 95, 17, 15, 0, False)
    p.fill(p.rect(60, 66, 12, 20), 0xd8e8e8), p.ramp(p.rect(61, 72, 10, 13), 0xe86890, 0xf8a0a0), p.fill(p.rect(63, 63, 6, 3), 0xb0c0c8), p.vline(62, 68, 16, 0xffffff)      # pear drops
    p.fill(p.rect(164, 70, 24, 16), 0x5c5c68), p.fill(p.poly((164, 70), (168, 62), (184, 62), (188, 70)), 0x74747c), p.fill(p.rect(170, 64, 12, 4), 0xf0e8d0), p.hline(164, 80, 24, BRASS)     # the till
    for k in range(4):
        p.fill(p.oval(168 + k * 5, 75, 1.6, 1.6), 0xf0f0e8)
    p.vline(112, 66, 20, BRASS), p.hline(102, 67, 21, BRASS), p.fill(p.oval(103, 78, 5, 1.6), BRASS2), p.fill(p.oval(122, 76, 5, 1.6), BRASS2), p.line(103, 68, 99, 77, BRASS2), p.line(103, 68, 107, 77, BRASS2), p.line(122, 68, 118, 75, BRASS2), p.line(122, 68, 126, 75, BRASS2), p.fill(p.rect(108, 84, 9, 2), BRASS2)
    p.fill(p.poly((134, 85), (138, 80), (156, 80), (158, 85)), 0x3c1c1c), p.fill(p.poly((137, 83), (140, 80), (154, 80), (155, 83)), 0xf0e8d0), p.line(147, 80, 147, 83, 0x8c7c64)       # the book
    p.front(p.rect(40, 86, 180, 30) | p.rect(60, 63, 12, 23) | p.rect(164, 62, 24, 24) | p.rect(98, 66, 30, 20) & (p.px.sum(2) > 420) | p.rect(134, 80, 25, 6), 114)
    m = p.poly((2, 18), (13, 23), (13, 98), (2, 112))
    p.fill(m, 0x7c4c2c, .05), p.fill(p.poly((4, 26), (11, 30), (11, 62), (4, 62)), 0x28344c), p.line(15, 22, 15, 97, 0xa86c40, 2), p.fill(p.rect(10, 68, 2, 3), BRASS)
    for x in (90, 180):
        p.vline(x, 0, 5, BRASS), p.fill(p.oval(x, 8, 5, 4.4), 0xfff8e0), p.shine(x, 8, 24, 0xfff0c8, .4), p.lamp(x, 10, 150, 0xfff0d0, .85)
    p.lamp(150, 126, 120, 0xa8a090, .4)
    return p


def lab():
    """Under Scotland Yard: Miss Crumb's domain."""
    p = Pic(0x44546c)
    b = Box(p, 26, 294, 0, 86)
    g = 0xc0d4cc
    p.fill(b.back, g, .02), p.mul(b.back & ((YY % 7 == 0) | ((XX + (YY // 7 % 2) * 5) % 10 == 0)), .78), p.fill(p.rect(26, 50, 268, 6), 0x2c5c54), p.fill(b.lw, 0x7c9490, .03), p.fill(b.rw, 0x6c807c, .03)
    b.tiles(0x8c9c9c, 0x74848c, .4)
    p.fill(p.rect(0, 4, W, 4), 0x8c7060), p.hline(0, 4, W, 0xc8a890), p.fill(p.rect(0, 10, W, 2), 0x8c7060)      # pipes
    for x in (70, 170, 250):
        p.fill(p.rect(x, 2, 4, 11), 0x6c5448)
    # the wall of drawers one does not open
    p.box(34, 18, 74, 70, 0x708088)
    for k in range(3):
        for i in range(3):
            p.box(37 + i * 24, 21 + k * 22, 21, 19, 0x98a8b0, 1.3), p.fill(p.rect(44 + i * 24, 24 + k * 22, 8, 4), 0xf0ecd8), p.box(43 + i * 24, 33 + k * 22, 10, 3, 0xd0d8e0)
    # shelves with worse things
    r = np.random.RandomState(4)
    for sy in (30, 48):
        p.box(186, sy, 100, 3, 0x8c6438)
        for x in range(190, 280, 12):
            c = [0xb8d8a0, 0xe8c078, 0xa8c8e0, 0xd8a0a8][r.randint(4)]
            p.fill(p.rect(x, sy - 12, 8, 12), rgb(c) * .85), p.fill(p.oval(x + 4, sy - 5, 2.4, 3), rgb(c) * .45), p.fill(p.rect(x, sy - 13, 8, 2), 0x2c2c34), p.vline(x + 1, sy - 10, 9, 0xffffff)
    door(p, 130, 24, 32, 62, 0x5c7470, 0x44584c, panes=True)
    wallclock(p, 172, 24, 6, (10, 40), 0x34343c)
    # her bench: a burner, tubes, a microscope
    p.shadow(228, 120, 66, 7)
    p.box(168, 86, 120, 5, 0x34343c, 1.7), p.wood(172, 91, 112, 28, 0x7c5434, True)
    for x in (176, 212, 248):
        p.panel(x, 95, 32, 20, 0), p.fill(p.rect(x + 14, 97, 4, 1), BRASS)
    for i, c in enumerate((0xd84840, 0x48a868, 0x4880d8, 0xe8c040, 0xa858b8)):
        p.fill(p.rect(178 + i * 5, 76, 3, 10), 0xd8e8f0), p.fill(p.rect(178 + i * 5, 80, 3, 6), c)
    p.box(175, 83, 28, 2, 0x9c6c40), p.box(175, 77, 28, 1, 0x9c6c40)
    p.fill(p.rect(216, 80, 2, 6), 0x6c7078), p.fill(p.poly((214, 80), (217, 71), (220, 80)), 0x58a0f8), p.fill(p.poly((216, 80), (217, 75), (218, 80)), 0xe0f0ff), p.line(210, 70, 224, 70, 0x9098a0), p.vline(210, 70, 16, 0x9098a0), p.vline(224, 70, 16, 0x9098a0)
    p.fill(p.poly((214, 58), (220, 58), (224, 69), (210, 69)), 0xc8e0e8), p.fill(p.poly((212, 64), (222, 64), (224, 69), (210, 69)), 0x90d060), p.fill(p.rect(215, 53, 4, 5), 0xc8e0e8)
    p.fill(p.rect(250, 84, 14, 2), 0x202028), p.line(262, 84, 262, 72, 0x202028, 3), p.line(261, 72, 252, 62, 0x202028, 4), p.line(260, 71, 252, 61, BRASS, 2), p.fill(p.rect(252, 78, 11, 2), 0x202028), p.line(254, 76, 257, 70, BRASS2, 2)
    p.front(p.rect(168, 86, 120, 34) | p.rect(175, 76, 28, 10) | p.rect(209, 53, 17, 33) & (p.px.sum(2) > 380) | p.rect(248, 60, 18, 26) & (p.px.sum(2) < 330), 118)
    p.shadow(74, 118, 42, 6)            # and a table with a sheet
    for x in (42, 104):
        p.fill(p.rect(x, 104, 2, 14), 0x9098a0), p.fill(p.oval(x + 1, 118, 2, 2), 0x202028)
    p.box(36, 98, 78, 6, 0xb0b8c0)
    p.fill(p.poly((40, 98), (40, 92), (48, 89), (54, 92), (72, 86), (84, 89), (100, 92), (104, 86), (109, 88), (110, 98)), 0xe8ecf0, .02)
    for x in range(42, 110, 7):
        p.vline(x, 96, 10, 0xe8ecf0), p.vline(x + 2, 97, 8, 0xb0b8c4), p.line(x, 94, x + 4, 90, 0xb8c0cc)
    p.front(p.rect(36, 86, 78, 20) & (p.px.sum(2) > 440), 116)
    for x in (110, 222):
        p.vline(x, 0, 14, 0x3c3c44), p.fill(p.poly((x - 10, 20), (x, 13), (x + 10, 20)), 0x2c5c4c), p.hline(x - 10, 20, 21, 0xffffff), p.lamp(x, 24, 150, 0xe0fff0, 1.0), p.shine(x, 21, 26, 0xe0fff0, .3)
    p.beam([(212, 21), (232, 21), (270, 100), (170, 100)], 0xe0fff0, .25)
    p.shine(217, 74, 12, 0x60a0ff, .5), p.lamp(160, 124, 130, 0x90a0b0, .35)
    return p


def river():
    """The Embankment, the tide out."""
    p = Pic(0x5c6c94)
    p.ramp(p.rect(0, 0, W, 70), 0x0c1430, 0x44506c)
    p.shine(236, 20, 60, 0x98a8c8, .5), p.fill(p.oval(236, 20, 8, 8), 0xf0f0e0), p.fill(p.oval(233, 18, 1.6, 1.4), 0xc8c8c0), p.fill(p.oval(239, 23, 1.2, 1.2), 0xc8c8c0)
    r = np.random.RandomState(9)
    for i in range(24):
        x, h = i * 14 - 6, 8 + r.randint(12)
        p.fill(p.rect(x, 62 - h, 15, h + 6), 0x243048)
        for q in range(2):
            if r.rand() < .5:
                p.dot(x + 3 + r.randint(9), 64 - r.randint(3, h), 0xe8b060)
    p.fill(p.oval(70, 44, 13, 12), 0x243048), p.fill(p.rect(58, 44, 25, 24), 0x243048), p.fill(p.rect(68, 26, 5, 8), 0x243048), p.vline(70, 20, 7, 0x243048)        # a dome
    p.fill(p.rect(166, 14, 9, 54), 0x243048), p.fill(p.poly((165, 14), (170, 2), (176, 14)), 0x243048), p.fill(p.oval(170.5, 20, 3.4, 3.4), 0xf8e8a8), p.dot(170, 18, 0x302018), p.dot(170, 19, 0x302018), p.dot(170, 20, 0x302018), p.dot(172, 20, 0x302018), p.fill(p.rect(130, 48, 42, 18), 0x243048)
    for x in range(132, 166, 6):
        p.vline(x, 44, 6, 0x243048), p.dot(x + 2, 56, 0xe8b060)
    p.ramp(p.rect(0, 66, W, 34), 0x3c4c68, 0x182438)
    p.mul((YY >= 66) & (YY < 100) & (STREAK > .6), 1.35)
    for x, c in ((236, 0xd8dce8), (170, 0xf0d890), (70, 0x4c5c78)):
        for y in range(67, 98, 2):
            w = 2 + (y - 60) // 7 + r.randint(4)
            p.fill(p.rect(x - w + r.randint(5) - 2, y, w * 2, 1), rgb(c) * (.8 if c != 0xd8dce8 else .95))
    for bx in (264, 320, 210):          # the bridge
        p.fill(p.rect(bx - 6, 54, 12, 34), 0x2c3448), p.vline(bx - 6, 54, 34, 0x5c6880)
    p.fill(p.rect(196, 46, 130, 7), 0x343e54), p.hline(196, 46, 130, 0x6c7890)
    for cx in (237, 292):
        p.fill((((XX - cx) / 26) ** 2 + ((YY - 72) / 18) ** 2 > 1) & p.rect(cx - 27, 53, 54, 16), 0x343e54)
    for x in range(204, 320, 22):
        p.vline(x, 40, 6, 0x343e54), p.fill(p.rect(x - 1, 38, 3, 3), 0xffe8a0), p.shine(x, 39, 10, 0xffc878, .4)
    p.fill(p.poly((20, 86), (84, 86), (78, 94), (28, 94)), 0x201c24), p.hline(20, 86, 64, 0x6c5c58), p.fill(p.rect(56, 78, 14, 8), 0x3c3034), p.fill(p.rect(60, 80, 3, 3), 0xf8c868), p.vline(40, 70, 16, 0x201c24)        # a lighter
    # mud, then the wall and the steps
    m = (YY > 98 + 3 * np.sin(XX * .06) + 2 * np.sin(XX * .17))
    p.fill(m, 0x5c5048, .08, CLOUD, .4), p.mul(m & (STREAK > .72), 1.35), p.mul(m & (STREAK < .25), .75)
    for x, y, w in ((60, 112, 7), (142, 106, 5), (212, 124, 9), (120, 134, 8), (270, 110, 6)):
        p.fill(p.oval(x, y, w, w * .4), 0x6c7c94), p.hline(x - w // 2, y - 1, w, 0xb0bcd0)
    p.fill(p.oval(186, 114, 9, 9) & ~p.oval(186, 114, 7, 7) & (YY < 116), 0x3c2c24), p.line(230, 132, 250, 128, 0x3c2c24, 3), p.line(94, 122, 108, 126, 0x74604c, 2)      # a hoop, a plank
    for i in range(7):
        p.box(0, 98 + i * 6, 34 - i * 2 + 6 * i // 2, 6, 0x8c8c90, tex=CLOUD)
    p.fill(p.rect(0, 40, 20, 60), 0x74747c, .06, CLOUD, .3), p.mul(p.rect(0, 40, 20, 60) & ((YY % 9 == 0) | ((XX + (YY // 9 % 2) * 8) % 16 == 0)), .7), p.box(0, 36, 24, 5, 0x9c9ca4)
    p.box(4, 22, 8, 14, 0x3c4450), p.fill(p.oval(8, 14, 6, 6), 0xffecb0), p.shine(8, 14, 50, 0xffc878, .6), p.lamp(8, 14, 110, 0xffd080, 1.0)
    p.lamp(236, 60, 150, 0xa0b0d8, .5), p.lamp(150, 130, 120, 0x8c8c98, .3)
    fogbank(p, 0x7888a8, .4, 40, 120, 14)
    return p


def office():
    """Sable and Sable, of Lincoln's Inn: nothing out of its place."""
    p = Pic(0x484858)
    b = Box(p, 30, 290, 4, 88)
    p.fill(b.ceil, 0x7c7468, .03)
    for m, k in ((b.back, 1), (b.lw, .7), (b.rw, .6)):
        p.fill(m, rgb(0x6c4028) * k, .04, STREAKV, .25)
    for y0, h in ((10, 34), (50, 32)):
        for x in range(34, 286, 28):
            p.panel(x, y0, 24, h, 0), p.panel(x + 2, y0 + 2, 20, h - 4, 0, False)
    p.fill(p.rect(30, 3, 260, 5), 0x9c6440), p.hline(30, 8, 260, 0x2c1810)
    b.boards(0x5c3824)
    rug(p, b, 80, 250, 98, 138, 0x2c4c3c, 0xb89858, 0x3c2424)
    window(p, 142, 16, 36, 48, curtain=0x3c5c44, cols=3)
    p.wood(40, 10, 70, 78, 0x5c3018, True), p.box(37, 7, 76, 4, 0x7c4828)        # deed boxes, all square
    for k in range(5):
        for i in range(3):
            p.box(43 + i * 22, 13 + k * 15, 20, 13, 0x20242c, 1.8), p.fill(p.rect(47 + i * 22, 17 + k * 15, 12, 4), 0xe0d4b0), p.fill(p.rect(52 + i * 22, 23 + k * 15, 3, 1), BRASS)
    bookcase(p, 214, 14, 44, 74, 5, 0x5c3018, 5)
    for sy in range(5):                     # law reports: all alike
        for i in range(9):
            p.fill(p.rect(218 + i * 4, 18 + int(sy * 13.2), 4, 9), 0x9c7c50, .04), p.vline(218 + i * 4, 18 + int(sy * 13.2), 9, 0xd0b080), p.fill(p.rect(219 + i * 4, 20 + int(sy * 13.2), 3, 2), 0x7c2420)
    wallclock(p, 126, 24, 8, (11, 20), 0x3c2014, 12), wallclock(p, 198, 24, 7, (11, 20), 0x3c2014)
    # hat stand, two hats
    p.fill(p.rect(274, 34, 2, 62), 0x3c1c10), p.vline(274, 34, 62, 0x8c5434), p.line(269, 98, 275, 90, 0x3c1c10, 2), p.line(281, 98, 275, 90, 0x3c1c10, 2), p.line(268, 36, 275, 42, 0x6c3c24, 2), p.line(282, 36, 275, 42, 0x6c3c24, 2)
    for x, c in ((268, 0x2c2c34), (283, 0x7c7068)):
        p.fill(p.oval(x, 34, 7, 2), c), p.fill(p.rect(x - 4, 27, 9, 7), c), p.fill(p.rect(x - 4, 31, 9, 2), 0x14141c), p.hline(x - 4, 27, 9, np.minimum(rgb(c) * 1.8, 255))
    p.dot(286, 31, 0xf0e4b0), p.dot(287, 30, 0xf0e4b0)
    # the desk
    p.shadow(176, 122, 74, 8)
    p.box(116, 94, 120, 5, 0x8c5030, 1.6, tex=STREAK), p.wood(120, 99, 112, 24, 0x6c3a20, True)
    for x in (124, 204):
        for k in range(3):
            p.panel(x, 101 + k * 7, 24, 6, 0, False), p.fill(p.rect(x + 10, 103 + k * 7, 4, 1), BRASS)
    p.panel(152, 102, 48, 18, 0)
    p.box(128, 82, 24, 12, 0x24242c, 1.9), p.fill(p.rect(126, 79, 28, 4), 0x34343e), p.fill(p.rect(132, 72, 16, 8), 0xf0ecdc), p.hline(134, 75, 10, 0x8c8c94), p.hline(134, 77, 7, 0x8c8c94)     # the typewriter
    for k in range(3):
        for i in range(8):
            p.dot(130 + i * 3 - k % 2, 86 + k * 2, 0xe8e4d8)
    p.fill(p.rect(172, 91, 12, 3), 0xf0ead8), p.fill(p.rect(192, 88, 6, 6), 0x207848), p.fill(p.rect(193, 86, 4, 2), BRASS), p.line(197, 87, 203, 78, 0xf0f0f0)      # green ink
    tablelamp(p, 218, 95)
    p.front(p.rect(116, 94, 120, 30) | p.rect(126, 72, 28, 22) | p.rect(172, 91, 12, 3) | p.rect(192, 86, 7, 8) | p.rect(208, 76, 21, 19) & (p.px.sum(2) > 250), 122)
    m = p.poly((4, 18), (22, 26), (22, 101), (4, 121))
    p.fill(m, 0x5c3018, .05, STREAKV, .2), p.fill(p.poly((7, 30), (19, 34), (19, 60), (7, 62)), 0xa8a488), p.line(3, 18, 23, 26, 0x9c6440, 3), p.line(24, 26, 24, 101, 0x9c6440, 2), p.fill(p.rect(18, 66, 2, 4), BRASS)
    p.lamp(218, 84, 130, 0xffe8a8, 1.35), p.lamp(160, 40, 80, 0x5878b8, .6), p.lamp(80, 30, 120, 0xd8b080, .6), p.lamp(150, 130, 120, 0x8c7c68, .4), p.shine(218, 82, 28, 0xffe8a0, .25)
    return p


def station():
    """Victoria, the boat train side: Tessel's idea of heaven."""
    p = Pic(0x505c78)
    p.ramp(p.rect(0, 0, W, 90), 0x1c2844, 0x5c6c88)
    for k in range(5):                  # the roof: ribs going away
        y, w = 2 + k * 6, 190 - k * 26
        ring = np.abs(np.hypot((XX - 206) / w, (YY - 78 + k * 2) / (76 - k * 7)) - 1)
        p.fill((ring < .022 + k * .003) & (YY < 80), [0x202838, 0x2c3448, 0x384258, 0x465068, 0x545f78][k])
    for a in range(-7, 8):
        p.line(206 + a * 27, -8 + abs(a) * 5, 206 + a * 8, 44 + abs(a) * 2, 0x34405c)
    p.fill(p.rect(110, 66, 200, 24), 0x64708c, .05, CLOUD, .3)
    # the train, coming out of the steam
    p.box(196, 38, 124, 44, 0x2c5438, 1.5), p.fill(p.rect(196, 34, 124, 5), 0x303844), p.hline(196, 54, 124, 0xd8b048), p.hline(196, 39, 124, 0xd8b048)
    for x in range(202, 320, 20):
        p.box(x, 42, 14, 11, 0x1c3424), p.ramp(p.rect(x + 1, 43, 12, 9), 0xffe0a0, 0xd89848), p.fill(p.rect(x + 1, 43, 3, 9), 0x9c4434), p.fill(p.rect(x + 9, 47, 3, 5), 0x3c2c24), p.vline(x + 17, 40, 40, 0x1c3424)
    p.fill(p.rect(196, 78, 124, 6), 0x181c24)
    p.fill(p.rect(110, 82, 210, 6), 0xc0c0b8), p.fill(p.rect(110, 86, 210, 4), 0x74747c)
    p.fill(YY >= 90, 0x808890, .06, CLOUD, .2)
    u = (XX - 200) * 40 / np.maximum(YY - 52, 1)
    p.mul((YY >= 90) & ((np.abs(u / 12 - np.round(u / 12)) < .03) | np.isin(YY, (94, 100, 109, 122, 138))), .78)
    for x, k in ((176, 1), (300, 1)):   # iron columns
        p.box(x, 0, 6, 92, 0x3c5c54, 1.7), p.box(x - 2, 86, 10, 8, 0x3c5c54, 1.5), p.box(x - 3, 16, 12, 3, 0x4c7468)
    # the office on the left, with its shelves of other people's lives
    p.box(4, 14, 100, 78, 0x7c3c2c, tex=CLOUD), p.mul(p.rect(4, 14, 100, 78) & ((YY % 4 == 0) | ((XX + (YY // 4 % 2) * 4) % 8 == 0)), .85)
    p.box(6, 16, 96, 12, 0x1c3c5c), tiny(p, 13, 19, "LEFT LUGGAGE", 0xf8f0d8)
    p.fill(p.rect(14, 32, 80, 40), 0x2c2018), p.lamp(54, 34, 60, 0xffd890, 1.0)
    r = np.random.RandomState(2)
    for sy in (45, 58):
        x = 16
        while x < 86:
            w, h = 8 + r.randint(9), 6 + r.randint(4)
            w = min(w, 92 - x)
            c = [0x8c5c34, 0x5c3420, 0x34445c, 0x9c7c4c, 0x2c2c34][r.randint(5)]
            p.box(x, sy - h, w, h, c), p.fill(p.rect(x + w // 2 - 1, sy - h - 1, 3, 1), 0x201410), p.vline(x + 2, sy - h, h, rgb(c) * .6), p.vline(x + w - 3, sy - h, h, rgb(c) * .6)
            x += w + 1
        p.hline(14, sy, 80, 0xa87848)
    p.box(10, 72, 88, 5, 0xb07c4c, tex=STREAK), p.box(14, 77, 80, 16, 0x5c3420)
    p.fill(p.rect(76, 66, 5, 6), BRASS), p.fill(p.oval(78.5, 66, 3, 3), BRASS)
    # the board
    p.box(108, 12, 65, 50, 0x20242c, 1.7), tiny(p, 121, 16, "DEPARTURES", 0xf8e070)
    for i, (t, d) in enumerate((("8.45", "BRIGHTON"), ("9.05", "BOAT TRAIN"), ("9.20", "HASTINGS"), ("9.41", "LEWES"))):
        tiny(p, 111, 25 + i * 9, t, 0xffffff), tiny(p, 130, 25 + i * 9, d, 0xf0f0e0 if i != 1 else 0xffb060)
    p.vline(141, 0, 12, 0x20242c), p.vline(140, 0, 12, 0x5c6c80)
    p.vline(238, 0, 10, 0x20242c), p.box(228, 8, 21, 21, 0x20242c, 1.6), dial(p, 238.5, 18.5, 8, 11, 32)
    # a barrow
    p.shadow(268, 128, 26, 4)
    for x in (252, 284):
        p.fill(p.oval(x, 124, 5, 5), 0x201c20), p.fill(p.oval(x, 124, 3, 3), 0x8c6438)
    p.box(244, 114, 50, 4, 0x4c6c5c), p.vline(294, 98, 18, 0x4c6c5c), p.box(248, 102, 24, 12, 0x8c5c34), p.box(274, 105, 16, 9, 0x34445c), p.box(254, 95, 18, 7, 0x5c2c24), p.vline(253, 102, 12, 0x4c2c18), p.vline(266, 102, 12, 0x4c2c18)
    p.front(p.rect(244, 114, 51, 15) & ~((YY > 118) & (np.abs(XX - 268) < 10)) | p.rect(248, 95, 42, 19) & (YY > 101) | p.rect(254, 95, 18, 7), 126)
    p.lamp(54, 36, 90, 0xffe0a0, .7), p.lamp(258, 48, 70, 0xffd080, .5)
    for x in (150, 238):
        p.lamp(x, 30, 130, 0xf0e8d0, .8)
    fogbank(p, 0xc0c8d8, .5, 20, 104, 21, 108)
    return p


FONT3 = {
    "A": "010101111101101", "B": "110101110101110", "C": "011100100100011", "D": "110101101101110", "E": "111100110100111", "F": "111100110100100", "G": "011100101101011", "H": "101101111101101", "I": "111010010010111",
    "J": "001001001101010", "K": "101101110101101", "L": "100100100100111", "M": "101111111101101", "N": "110101101101101", "O": "010101101101010", "P": "110101110100100", "Q": "010101101111011", "R": "110101110101101", "S": "011100010001110",
    "T": "111010010010010", "U": "101101101101111", "V": "101101101101010", "W": "101101111111101", "X": "101101010101101", "Y": "101101010010010", "Z": "111001010100111", "0": "111101101101111", "1": "010110010010111", "2": "110001010100111",
    "3": "110001010001110", "4": "101101111001001", "5": "111100110001110", "6": "011100110101010", "7": "111001010010010", "8": "010101010101010", "9": "010101011001110", ".": "000000000000010", "'": "010010000000000", "-": "000000111000000", "&": "010101010101011", " ": "0" * 15}


def tiny(p, x, y, s, c, step=4):
    for ch in s:
        for k, v in enumerate(FONT3[ch]):
            if v == "1":
                p.dot(x + k % 3, y + k // 3, c)
        x += step


# ---- the places added in the second telling ----
def brickwork(p, m, c, w=12, h=6):
    p.fill(m, c, .08, CLOUD, .3)
    p.mul(m & ((YY % h == 0) | ((XX + (YY // h % 2) * (w // 2)) % w == 0)), .68)


def bedroom():
    p = Pic(0x4c4868)
    b = Box(p, 26, 294, 4, 90)
    p.fill(b.ceil, 0x7c7474, .03)
    b.paper(b.back, 0x6c5468, 0x80647c), b.paper(b.lw, 0x6c5468, 0x74586c, flat=.75), b.paper(b.rw, 0x6c5468, 0x74586c, flat=.6)
    b.boards(0x5c3828), b.skirting(0x3c2418) if hasattr(b, "skirting") else None
    rug(p, b, 96, 226, 102, 136, 0x34506c, 0xb89c60, 0x5c2c3c)
    door(p, 32, 24, 28, 66, 0x5c3020)
    # the shelf of alarm clocks, seven of them
    p.box(72, 40, 62, 3, 0x6c4028)
    for i in range(7):
        x = 77 + i * 9 - (i > 3)
        p.fill(p.oval(x, 35.5, 4.2, 4.4), (0xc8a040, 0x9c3c34, 0x4c7c6c, 0xb8b8c0, 0x4c5c94, 0xc87838, 0x7c7c84)[i]), p.fill(p.oval(x, 35.5, 3, 3.2), 0xf8f0d8)
        p.line(x - .5, 35, x - 2, 34, 0x201820), p.vline(x - 1, 34, 2, 0x201820), p.dot(x - 3, 30, BRASS), p.dot(x + 1, 30, BRASS), p.dot(x - 1, 29, BRASS)
    # washstand
    p.shadow(100, 92, 34, 5), p.wood(76, 66, 48, 26, 0x7c4828), p.box(73, 62, 54, 5, 0xd8d4d0), p.panel(78, 70, 21, 20, 0), p.panel(101, 70, 21, 20, 0)
    p.fill(p.poly((82, 53), (100, 53), (97, 62), (85, 62)), 0xe8ecf4), p.hline(82, 53, 18, 0x5c7cac), p.fill(p.poly((106, 62), (104, 53), (106, 48), (112, 48), (113, 53), (112, 62)), 0xe8ecf4), p.vline(115, 51, 7, 0xe8ecf4), p.hline(105, 54, 8, 0x5c7cac)
    window(p, 142, 20, 28, 44, curtain=0x3c5474)
    # the bed, four-posted
    p.shadow(238, 122, 62, 9)
    p.wood(190, 48, 96, 46, 0x5c2c1c, up=1.5), p.panel(196, 54, 84, 30, 0)
    p.ramp(p.poly((194, 84), (282, 84), (292, 118), (186, 118)), 0x8c3444, 0x5c2030), p.mul(p.poly((194, 84), (282, 84), (292, 118), (186, 118)) & ((XX * 2 + YY) % 13 < 2), 1.35), p.mul(p.poly((194, 84), (282, 84), (292, 118), (186, 118)) & ((XX * 2 - YY) % 13 < 2), .75)
    p.fill(p.rect(186, 114, 107, 8), 0x4c1c28, .08), p.fill(p.poly((195, 84), (281, 84), (283, 92), (193, 92)), 0xe8e4e0, .04)
    p.fill(p.poly((202, 76), (232, 75), (235, 86), (200, 87)), 0xf4f0ec, .04, CLOUD, .15), p.fill(p.poly((242, 75), (273, 76), (276, 87), (240, 86)), 0xf4f0ec, .04, CLOUD, .15)
    for x in (188, 284):
        p.wood(x, 8, 5, 90, 0x6c3420, True, up=1.7), p.fill(p.oval(x + 2.5, 8, 4, 3), 0x8c4c2c)
    for x in (181, 291):
        p.wood(x, 34, 6, 92, 0x7c3c24, True, up=1.7), p.fill(p.oval(x + 3, 34, 4.4, 4), 0x9c5430)
    p.fill(p.rect(188, 8, 100, 8), 0x3c5474), p.mul(p.rect(188, 8, 100, 8) & (XX % 6 < 2), .65), p.hline(188, 15, 100, 0xb89c60)
    # bedside table, a lamp, the diary
    p.shadow(165, 104, 16, 4), p.wood(153, 84, 24, 20, 0x7c4828), p.box(150, 81, 30, 4, 0x8c5430), p.panel(156, 88, 18, 8, 0, False), p.dot(165, 91, BRASS)
    tablelamp(p, 158, 81, 0xd8a860, True, 16), p.fill(p.poly((166, 81), (167, 78), (177, 78), (178, 81)), 0x7c2430), p.hline(168, 78, 9, 0xf0ead8)
    picture(p, 214, 24, 44, 24, "sea", 4)
    p.wood(8, 58, 14, 60, 0x4c2818, True) if False else None
    p.lamp(158, 68, 120, 0xffd090, 1.35), p.shine(158, 68, 32, 0xffc878, .3), p.lamp(156, 42, 60, 0x5070b8, .5), p.lamp(100, 40, 70, 0xc89870, .45), p.lamp(240, 110, 90, 0xa87860, .45)
    p.front(p.rect(180, 30, 8, 97) | p.rect(186, 90, 112, 33), 123)
    return p


def belfry():
    p = Pic(0x4c5478)
    p.fill(p.rect(0, 0, W, 100), 0x6c6870, .08, CLOUD, .3)
    brickwork(p, p.rect(0, 0, W, 100), 0x6c6870, 26, 11)
    p.fill(p.rect(0, 98, W, 46), 0x5c4434, .06, STREAK, .4), p.mul(p.rect(0, 98, W, 46) & (((XX - 160) * 40 // np.maximum(YY - 60, 1)) % 14 == 0), .6)
    # two openings, and London beyond
    for x in (30, 246):
        m = p.rect(x, 26, 46, 58) | p.oval(x + 23, 27, 23, 20)
        p.fill(p.rect(x - 5, 24, 56, 64) | p.oval(x + 23, 27, 28, 25), 0x8c8890, .08), p.ramp(m, 0x101c40, 0x5c6c90)
        r = np.random.RandomState(x)
        for i in range(8):
            h = 8 + r.randint(16)
            p.fill(m & p.rect(x + i * 6, 84 - h, 7, h), 0x1c2844)
            if i % 2:
                p.dot(x + i * 6 + 3, 86 - h, 0xf0b860)
        for k in range(3):
            p.fill(m & (np.abs(YY - (38 + k * 17) - (XX - x) * 0) < 1.5), 0x4c4850)
        p.fill(p.rect(x - 7, 84, 60, 5), 0xa09ca4)
    p.fill(p.oval(60, 22, 6, 6), 0xf4f4e4), p.shine(60, 22, 34, 0x98a8d0, .5)
    # the timbers, and Old Barnaby
    p.wood(92, 0, 9, 100, 0x5c4030, True), p.wood(222, 0, 9, 100, 0x5c4030, True), p.wood(84, 10, 156, 10, 0x6c4c38)
    p.line(97, 44, 120, 20, 0x5c4030, 6), p.line(227, 44, 204, 20, 0x4c3428, 6)
    bell = p.poly((143, 24), (181, 24), (187, 36), (190, 54), (198, 66), (126, 66), (134, 54), (137, 36))
    p.box(146, 18, 32, 7, 0x4c3428)
    p.ramp(bell, 0xd8a858, 0x6c4820, False), p.mul(bell & (np.abs(XX - 147) < 3), 1.35), p.mul(bell & ((YY == 38) | (YY == 40) | (YY == 57) | (YY == 59)), .65), p.mul(bell & (YY == 39), 1.3), p.fill(p.rect(126, 64, 72, 3), 0xe8bc6c), p.mul(p.rect(166, 64, 32, 3), .6), p.fill(p.oval(162, 69, 5, 4), 0x3c3430)
    tiny(p, 146, 46, "BARNABY", 0x5c3c18)
    # the clock's works in their case
    p.shadow(272, 122, 40, 6), p.wood(240, 90, 60, 32, 0x4c3424), p.box(236, 86, 68, 5, 0x6c4c34)
    for x, y, q in ((254, 78, 9), (270, 76, 11), (287, 80, 7)):
        a = np.arctan2(YY - y, XX - x)
        d = np.hypot(XX - x, YY - y)
        p.fill((d < q + (np.sin(a * 12) > 0) * 1.6) & (YY < 87), BRASS if q != 11 else 0xb8b8c0), p.fill((d < q - 3) & (YY < 87), 0x2c2420), p.fill(((np.abs(XX - x) < 1) | (np.abs(YY - y) < 1)) & (d < q - 1) & (YY < 87), BRASS), p.fill(p.oval(x, y, 2, 2), 0xf0d888)
    p.front(p.rect(236, 68, 68, 54) & (p.px.sum(2) > 0) & ((YY > 86) | (np.hypot(XX - 270, YY - 76) < 12) | (np.hypot(XX - 254, YY - 78) < 10) | (np.hypot(XX - 287, YY - 80) < 8)), 121)
    # ropes, a ladder down, a desk with the bell book
    for x in (112, 210):
        p.fill(p.rect(x, 20, 2, 86), 0xc8b088), p.mul(p.rect(x, 20, 2, 86) & ((YY + XX) % 4 < 2), .7), p.fill(p.rect(x - 1, 84, 4, 12), 0xb83c3c)
    p.fill(p.poly((8, 118), (52, 118), (60, 136), (4, 136)), 0x0c0a10), p.line(18, 104, 18, 136, 0x9c7448, 3), p.line(40, 104, 40, 136, 0x8c6840, 3)
    for y in (108, 116, 124, 132):
        p.fill(p.rect(18, y, 23, 2), 0xa87c4c)
    p.shadow(94, 104, 22, 4), p.wood(76, 82, 34, 22, 0x6c4830), p.fill(p.poly((74, 82), (80, 76), (108, 76), (112, 82)), 0x8c6040), p.fill(p.poly((84, 81), (88, 77), (102, 77), (104, 81)), 0xf0e8d0), p.vline(95, 77, 5, 0xa89c84)
    p.box(98, 64, 7, 11, 0x3c3c44), p.fill(p.rect(99, 66, 5, 7), 0xffe098)
    for x, y in ((52, 82), (262, 82), (62, 82)):        # pigeons
        p.fill(p.oval(x, y - 2, 4, 2.6), 0x8c94a8), p.fill(p.oval(x + 3, y - 5, 1.8, 1.8), 0x5c7c7c), p.dot(x + 5, y - 5, 0xe8a040)
    p.lamp(101, 69, 130, 0xffc878, 1.45), p.shine(101, 69, 36, 0xffc070, .5), p.lamp(53, 56, 80, 0x7090d8, .8), p.lamp(269, 56, 80, 0x7090d8, .7), p.lamp(162, 130, 130, 0x787088, .4)
    return p


def studio():
    p = Pic(0x5c5464)
    b = Box(p, 22, 298, 8, 94)
    p.fill(b.ceil, 0x5c5450, .03)
    for m, k in ((b.back, 1), (b.lw, .7), (b.rw, .6)):       # draped from top to bottom, so that nothing echoes
        p.fill(m, rgb(0x9c8464) * k, .04)
        p.px[m] = (p.px * (1 + .3 * np.sin(XX * .75 + 1.6 * np.sin(XX * .11)))[..., None])[m]
    p.fill(p.rect(22, 8, 276, 5), 0x6c4c34), p.mul(b.back & (YY > 89), .6)
    p.fill(b.floor, 0x445c5c, .05, CLOUD, .2), p.mul(b.floor & ((XX // 6 + YY // 4) % 7 == 0), 1.2)
    door(p, 30, 28, 28, 66, 0x6c4c34), p.box(34, 14, 20, 11, 0x30282c), p.fill(p.rect(36, 16, 16, 7), 0xc02820), tiny(p, 37, 17, "LIVE", 0xffe0c0)
    # the engineers' window
    p.box(76, 26, 56, 34, 0x5c3c28, 1.4), p.ramp(p.rect(80, 30, 48, 26), 0x1c3038, 0x34545c)
    for x in range(84, 126, 8):
        p.fill(p.oval(x, 47, 2.4, 2.4), 0xd8d0b0), p.dot(x, 46, 0x302420)
    for x in (88, 104, 118):
        p.fill(p.oval(x, 37, 2, 3), 0xffb050), p.shine(x, 37, 8, 0xff9030, .5)
    p.box(76, 60, 56, 3, 0x7c5438)
    wallclock(p, 160, 28, 9, (10, 27), 0x3c3c44)
    # the piano
    p.shadow(248, 112, 52, 7)
    p.fill(p.poly((206, 78), (214, 62), (286, 56), (292, 78)), 0x201c24), p.line(214, 62, 286, 56, 0x6c6470), p.wood(204, 78, 90, 13, 0x2c242c, up=1.8), p.fill(p.rect(206, 84, 40, 4), 0xf4f0e4)
    for x in range(208, 246, 3):
        p.vline(x, 84, 2, 0x18141c)
    for x in (210, 246, 286):
        p.fill(p.rect(x, 91, 4, 20), 0x201820), p.vline(x, 91, 20, 0x5c5058)
    p.front((p.rect(204, 78, 90, 13) | p.rect(210, 91, 4, 20) | p.rect(246, 91, 4, 20) | p.rect(286, 91, 4, 20)), 112)
    # the microphone, in what they call the meat-safe, upon wheels
    p.shadow(168, 124, 16, 4), p.box(158, 74, 20, 22, 0x8c8c94, 1.5), p.fill(p.rect(161, 77, 14, 16), 0x2c2c34), p.mul(p.rect(161, 77, 14, 16) & ((XX + YY) % 2 == 0), 2.6)
    p.fill(p.rect(166, 96, 4, 22), 0x7c7c84), p.vline(166, 96, 22, 0xc8c8d0), p.fill(p.rect(156, 117, 24, 3), 0x5c5c64), p.fill(p.oval(158, 122, 2.4, 2.4), 0x201c20), p.fill(p.oval(178, 122, 2.4, 2.4), 0x201c20)
    p.front(p.rect(156, 74, 25, 51) & ((YY < 96) | (YY > 116) | ((XX > 165) & (XX < 170))), 123)
    # the table of noises: a sheet of thunder, half a coconut and its brother, a tray of gravel
    p.fill(p.rect(100, 66, 3, 40), 0x5c4030), p.fill(p.rect(142, 66, 3, 40), 0x5c4030), p.fill(p.rect(99, 64, 47, 3), 0x6c4c38), p.ramp(p.rect(106, 68, 33, 26), 0xc0c8d4, 0x6c7484, False), p.mul(p.rect(106, 68, 33, 26) & ((XX * 2 + YY) % 17 < 3), 1.3)
    p.shadow(86, 122, 40, 5)
    for x in (58, 114):
        p.wood(x, 104, 4, 18, 0x6c4428, True)
    p.box(54, 100, 68, 5, 0x8c5c38), p.fill(p.oval(66, 98, 5, 4) & (YY < 100), 0x6c4424), p.fill(p.oval(78, 98, 5, 4) & (YY < 100), 0x7c4c28), p.box(100, 96, 18, 4, 0x5c5c64), p.fill(p.rect(101, 95, 16, 2), 0xa89c84, .4)
    p.front(p.rect(54, 93, 68, 29) & ((YY > 99) | (np.hypot(XX - 66, YY - 98) < 5) | (np.hypot(XX - 78, YY - 98) < 5) | (XX > 99)) & ((YY < 105) | (np.abs(XX - 60) < 2.5) | (np.abs(XX - 116) < 2.5)), 121)
    plant(p, 278, 134, 0x7c3c2c, 40, 5), p.front(p.rect(258, 86, 44, 50) & (p.px[..., 1] > p.px[..., 0] * 1.15) | p.rect(270, 122, 18, 13), 134)
    p.lamp(104, 46, 80, 0xffb060, .6), p.lamp(160, 40, 170, 0xfff0d0, 1.05), p.lamp(44, 20, 44, 0xff4030, .9), p.shine(44, 19, 18, 0xff3020, .5), p.lamp(250, 60, 90, 0xffe0b0, .5)
    return p


def shelter():
    """The cabmen's hut: green boards, one table, one stove."""
    p = Pic(0x504c50)
    p.fill(p.rect(0, 0, W, 98), 0x3c6c50, .05, STREAKV, .2), p.mul(p.rect(0, 0, W, 98) & (XX % 9 == 0), .62), p.mul(p.rect(0, 0, W, 98) & (XX % 9 == 1), 1.25)
    p.fill(p.poly((0, 0), (320, 0), (320, 12), (160, 2), (0, 12)), 0x8c7c5c), p.wood(0, 11, 320, 5, 0x6c4c30), p.wood(0, 62, 320, 4, 0x2c5440)
    p.fill(p.rect(0, 98, W, 46), 0x6c5040, .06, STREAK, .4), p.mul(p.rect(0, 98, W, 46) & (YY % 8 == 0), .65)
    door(p, 8, 26, 30, 72, 0x2c5c44, panes=True)
    for x in (58, 196):             # windows, with the fog against them
        p.box(x, 24, 44, 30, 0xd8d0b0, 1.2), p.ramp(p.rect(x + 3, 27, 38, 24), 0x2c3c5c, 0x8c8ca0), p.vline(x + 22, 27, 24, 0xd8d0b0), p.hline(x + 3, 38, 38, 0xd8d0b0), p.fill(p.poly((x - 2, 22), (x + 9, 22), (x + 4, 40), (x - 2, 56)), 0xb84038), p.fill(p.poly((x + 46, 22), (x + 35, 22), (x + 40, 40), (x + 46, 56)), 0x9c3430), p.mul(p.rect(x - 2, 22, 48, 34) & (p.px[..., 0] > 1.8 * p.px[..., 2]) & ((XX // 3 + YY // 3) % 2 == 0), 1.45)
    # the rules of the house
    p.box(112, 22, 32, 34, 0x5c3c24), p.fill(p.rect(115, 25, 26, 28), 0xf0e4c4)
    tiny(p, 117, 27, "RULES", 0x902820), tiny(p, 117, 34, "NO", 0x302820), tiny(p, 117, 40, "BETS", 0x302820)
    p.hline(117, 47, 20, 0x807050), p.hline(117, 50, 16, 0x807050)
    # mugs on hooks, bottles of sauce
    p.wood(148, 24, 40, 3, 0x7c5434)
    for i in range(5):
        x = 151 + i * 8
        p.vline(x + 2, 27, 2, 0x3c3c3c), p.fill(p.rect(x, 29, 5, 6), (0xe8e8e8, 0x5c7cb8, 0xe8e8e8, 0xc85040, 0xe0d0a0)[i]), p.dot(x + 5, 31, 0xc8c8c8), p.dot(x + 5, 32, 0xc8c8c8)
    p.wood(148, 46, 40, 3, 0x7c5434)
    for i in range(6):
        p.fill(p.rect(150 + i * 6, 39, 4, 7), (0x7c3020, 0xb88830, 0x7c3020, 0x3c5c30, 0x5c2c20, 0xc8a040)[i]), p.fill(p.rect(151 + i * 6, 36, 2, 3), 0xd8d0b0)
    # the stove
    p.shadow(282, 106, 32, 6), p.fill(p.rect(280, 0, 9, 56), 0x34343c), p.vline(281, 0, 56, 0x6c6c78), p.box(262, 58, 46, 46, 0x30303a, 1.7), p.box(258, 54, 54, 6, 0x484854), p.box(268, 74, 26, 18, 0x20202a), p.fill(p.rect(271, 77, 20, 12), 0xff9030), p.fill(p.rect(271, 77, 20, 5), 0xffc860)
    for x in range(272, 292, 4):
        p.vline(x, 76, 14, 0x20202a)
    p.fill(p.oval(272, 49, 7, 6) & (YY < 55), 0xb06438), p.fill(p.rect(265, 50, 14, 4), 0xb06438), p.hline(268, 41, 8, 0x3c3438), p.line(279, 49, 283, 45, 0xb06438), p.fill(p.rect(290, 51, 16, 3), 0x20202a), p.line(306, 52, 314, 50, 0x20202a, 2), p.fill(p.rect(292, 49, 5, 3), 0xb86040), p.fill(p.rect(299, 49, 5, 3), 0xb86040)
    # the table all down the middle, with everything on it
    p.shadow(160, 126, 96, 7)
    for x in (72, 240):
        p.wood(x, 104, 6, 22, 0x6c4428, True)
    p.fill(p.poly((74, 92), (238, 92), (250, 101), (62, 101)), 0xd8d4c4, .04), p.mul(p.poly((74, 92), (238, 92), (250, 101), (62, 101)) & ((XX // 5 + YY // 3) % 2 == 0), .82), p.wood(62, 101, 188, 4, 0x8c5c38)
    for x, y, c in ((96, 96, 0xe8e8f0), (222, 97, 0xe8e8f0)):
        p.fill(p.oval(x, y, 8, 2.6), c), p.fill(p.oval(x, y - 1, 5, 1.4), 0xb87040)
    p.fill(p.oval(136, 90, 7, 6), 0x8c5030), p.line(142, 91, 148, 86, 0x8c5030, 2), p.hline(133, 84, 6, 0x5c3020), p.fill(p.rect(116, 91, 5, 6), 0x5c7cb8), p.fill(p.rect(186, 90, 5, 6), 0xe8e8e8)
    for i, x in enumerate((152, 159, 166, 173)):        # dominoes
        p.fill(p.rect(x, 95 + i % 2, 6, 3), 0x18141c), p.dot(x + 1, 96 + i % 2, 0xf8f8f8), p.dot(x + 4, 96 + i % 2, 0xf8f8f8)
    p.front(p.poly((74, 92), (238, 92), (250, 101), (250, 105), (62, 105), (62, 101)) | p.rect(72, 104, 6, 22) | p.rect(240, 104, 6, 22) | p.rect(128, 83, 22, 10) | p.rect(116, 91, 5, 6) | p.rect(186, 90, 5, 6), 124)
    p.vline(160, 12, 8, 0x302c30), p.fill(p.poly((151, 24), (155, 19), (165, 19), (169, 24)), 0x3c6c50), p.fill(p.oval(160, 25, 3, 2), 0xfff0b0)
    p.lamp(160, 26, 190, 0xffd488, 1.35), p.shine(160, 27, 46, 0xffc870, .3), p.lamp(281, 84, 70, 0xff9040, 1.1), p.shine(281, 83, 26, 0xff7020, .3)
    return p


def dressing():
    p = Pic(0x5c4c64)
    b = Box(p, 26, 294, 4, 90)
    p.fill(b.ceil, 0x6c5c5c, .03)
    b.paper(b.back, 0x7c3c54, 0x985068), b.paper(b.lw, 0x7c3c54, 0x8c4860, flat=.75), b.paper(b.rw, 0x7c3c54, 0x8c4860, flat=.6)
    b.boards(0x6c4430)
    rug(p, b, 100, 220, 100, 134, 0x2c5c5c, 0xd8b870, 0x6c2c4c)
    door(p, 34, 22, 28, 68, 0x4c3448)
    # bills
    for x, y, c, d, t in ((70, 16, 0xe8d8a8, 0xb03038, "DOLLY"), (264, 18, 0x9cc8c0, 0x203c54, "JAZZ"), (70, 52, 0xe0a070, 0x3c2454, "GALA")):
        p.box(x, y, 26, 32, c), tiny(p, x + (26 - 4 * len(t)) // 2 + 1, y + 3, t, d), p.fill(p.oval(x + 13, y + 17, 5, 6), d), p.fill(p.oval(x + 13, y + 16, 3, 3.6), 0xf0d0b0), p.hline(x + 5, y + 26, 16, d), p.hline(x + 7, y + 28, 12, d)
    # the glass, with its lamps
    p.shadow(146, 96, 48, 6)
    p.box(116, 14, 60, 50, 0xc8a868, 1.4), p.ramp(p.rect(122, 20, 48, 40), 0x6c7890, 0xa898a0), p.mul(p.rect(122, 20, 48, 40) & ((XX + YY) % 31 < 6), 1.3)
    p.wood(108, 66, 76, 7, 0xd8c8a8), p.wood(110, 73, 20, 23, 0xc0ac88), p.wood(162, 73, 20, 23, 0xc0ac88)
    for x in (113, 165):
        for k in range(3):
            p.panel(x, 75 + k * 7, 14, 6, 0, False), p.dot(x + 7, 78 + k * 7, 0x8c2c3c)
    p.fill(p.rect(130, 73, 32, 22), 0x2c1c24)
    for x, y, c in ((114, 61, 0xd86880), (119, 59, 0x70b8b0), (125, 62, 0xf0d890), (158, 60, 0xe8e8f0), (164, 62, 0xc05068)):
        p.fill(p.rect(x, y, 4, 66 - y), c), p.dot(x + 1, y - 1, 0xf0d080)
    p.fill(p.poly((172, 66), (171, 58), (178, 58), (177, 66)), 0x88b0c8)
    for x, y in ((170, 55), (173, 53), (176, 54), (179, 56), (172, 57), (177, 57), (175, 56)):
        p.fill(p.oval(x, y, 1.8, 1.6), 0x8858c8), p.dot(x, y, 0xc8a0f0)
    p.fill(p.oval(146, 88, 9, 3.4), 0xc04860), p.fill(p.rect(145, 90, 3, 11), 0x4c3028), p.fill(p.rect(139, 100, 15, 2), 0x4c3028)
    # the rail of frocks
    p.shadow(228, 98, 34, 5), p.hline(196, 26, 64, 0xb0b0b8), p.vline(196, 26, 70, 0xb0b0b8), p.vline(259, 26, 70, 0x80808c)
    for i, c in enumerate((0xc84868, 0x3c8c8c, 0xe0c060, 0x4c3c7c, 0xe8e0e8, 0xb83830, 0x5c8c4c)):
        x = 200 + i * 8
        p.fill(p.poly((x, 32), (x + 3, 28), (x + 7, 28), (x + 10, 32), (x + 11, 76 + i * 5 % 11), (x - 1, 76 + i * 5 % 11)), c, .05), p.mul(p.rect(x, 32, 11, 60) & (XX % 4 == 0) & (YY < 87), .8)
        for q in range(3):
            p.dot(x + 2 + q * 3, 77 + i * 5 % 11, 0xf0e0a0)
    # a trunk, a gramophone upon it
    p.shadow(278, 126, 26, 5), p.box(256, 102, 42, 23, 0x5c4430), p.hline(256, 109, 42, 0x3c2c20), p.fill(p.rect(262, 102, 4, 23), 0xa88850), p.fill(p.rect(288, 102, 4, 23), 0xa88850), p.fill(p.rect(274, 107, 5, 5), BRASS)
    p.box(262, 93, 26, 9, 0x7c4428), p.fill(p.oval(274, 92, 10, 2), 0x18141c), p.fill(p.poly((284, 92), (288, 80), (281, 68), (304, 66), (300, 80), (289, 90)), 0xd8a848), p.fill(p.oval(292, 68, 11, 4), 0x6c4c1c), p.shine(286, 72, 8, 0xffe0a0, .3)
    p.front(p.rect(254, 92, 46, 34) | p.poly((284, 92), (288, 80), (281, 65), (304, 63), (300, 80), (289, 90)), 125)
    for x, y in [(119, 17 + k * 11) for k in range(5)] + [(173, 17 + k * 11) for k in range(5)] + [(130 + k * 11, 17) for k in range(4)]:
        p.fill(p.oval(x, y, 2, 2), 0xfff4d0), p.shine(x, y, 9, 0xffd890, .5)
    p.lamp(146, 40, 170, 0xffdca8, 1.45), p.lamp(230, 100, 80, 0xc08890, .4)
    return p


def london(places=None):
    """Miss Bell's map of the town, folded in eight."""
    p = Pic(0xffffff)
    p.fill(p.rect(0, 0, W, H), 0xb8a47c, .05, CLOUD, .22)
    r = np.random.RandomState(12)

    def road(pts, w, c):
        for (a, b), (d, e) in zip(pts, pts[1:]):
            p.line(a, b, d, e, c, w)
    for i in range(90):             # blocks of houses
        x, y = r.randint(0, 316), r.randint(0, 140)
        p.fill(p.rect(x, y, r.randint(5, 15), r.randint(4, 9)), 0xa08a64, .05)
    p.fill(p.poly((0, 38), (34, 34), (44, 62), (40, 92), (0, 100)), 0x7c9860, .06, CLOUD, .3), p.fill(p.poly((92, 104), (118, 100), (120, 112), (94, 116)), 0x7c9860, .06, CLOUD, .3), p.fill(p.poly((60, 0), (84, 0), (80, 14), (56, 16)), 0x7c9860, .06)       # the parks
    p.fill(p.oval(20, 66, 11, 3), 0x7098b0)
    minor = [[(r.randint(320), r.randint(144)) for _ in range(2)] for _ in range(26)]
    for q in minor:
        road(q, 1, 0xd0bf96)
    main = [[(0, 32), (90, 36), (180, 34), (320, 40)], [(0, 104), (52, 100), (110, 88), (170, 70), (250, 62), (320, 66)], [(46, 0), (52, 60), (56, 144)], [(112, 0), (112, 60), (120, 100)], [(190, 0), (190, 40), (168, 70), (156, 98)], [(250, 0), (248, 62), (262, 100)], [(56, 126), (120, 116), (150, 98)]]
    for q in main:
        road(q, 4, 0x8c744c)
    for q in main:
        road(q, 2, 0xf0e0b0)
    th = [(128, 144), (150, 126), (164, 110), (186, 104), (214, 110), (250, 112), (290, 104), (320, 108)]
    road(th, 17, 0x5c7488), road(th, 14, 0x7ca0b4)
    for a, b in th:
        p.fill(p.oval(a, b, 6, 6), 0x7ca0b4)
    for x0, y0, x1, y1 in ((148, 112, 164, 124), (184, 94, 190, 114), (250, 102, 252, 122), (290, 94, 294, 114)):
        p.line(x0, y0, x1, y1, 0x6c5438, 4), p.line(x0, y0, x1, y1, 0xe8d8a8, 2)
    tiny(p, 200, 119, "THAMES", 0x3c5868, 5), tiny(p, 8, 52, "HYDE", 0x4c6438), tiny(p, 8, 58, "PARK", 0x4c6438)
    for k in range(1, 4):           # folds
        p.mul(p.rect(k * 80, 0, 1, H), .72), p.mul(p.rect(k * 80 + 1, 0, 1, H), 1.15)
    p.mul(p.rect(0, 72, W, 1), .72), p.mul(p.rect(0, 73, W, 1), 1.15)
    p.fill(p.oval(302, 18, 12, 12) & ~p.oval(302, 18, 10, 10), 0x8c5c38), p.fill(p.poly((302, 4), (305, 18), (302, 32), (299, 18)), 0x9c3428), p.fill(p.poly((290, 18), (302, 16), (314, 18), (302, 20)), 0x6c4c30), tiny(p, 301, 0, "N", 0x6c2c20)
    for i, (x, y, what) in enumerate(places or PLACES):
        pin(p, x, y, what)
    p.fill(p.rect(5, 125, 47, 15), 0x6c4c30), p.fill(p.rect(6, 126, 45, 13), 0xe8d8ac, .04), p.panel(8, 128, 41, 9, 0, True), tiny(p, 17, 130, "LONDON", 0x7c2c20)
    for a, c in ((1, 0x7c5838), (3, 0xa08058)):     # a printed edge, as maps have
        p.hline(a, a, W - 2 * a, c), p.hline(a, H - 1 - a, W - 2 * a, c), p.vline(a, a, H - 2 * a, c), p.vline(W - 1 - a, a, H - 2 * a, c)
    for k in range(0, 40, 2):
        p.fill(p.rect(k * 8, 2, 8, 1) | p.rect(k * 8, H - 3, 8, 1), 0x5c3c28)
    # the cab at the edge, with its lamps lit
    p.lamp(160, 72, 220, 0x504030, .6), p.mul(np.hypot((XX - 160) / 190, (YY - 72) / 100) > 1, .8)
    return p


PLACES = [(84, 6, "chemist"), (146, 6, "flat"), (212, 10, "clocks"), (40, 38, "belfry"), (106, 40, "club"), (194, 42, "office"), (6, 72, "shelter"), (58, 68, "square"),
          (164, 72, "studio"), (222, 80, "river"), (58, 106, "station"), (116, 102, "lab")]


def pin(p, x, y, what):
    """A little building, 34 by 24, for the map."""
    p.fill(p.oval(x + 17, y + 22, 18, 4), 0x7c6848)
    ink = 0x30241c

    def b(a, c, w, h, col):
        p.fill(p.rect(x + a - 1, y + c - 1, w + 2, h + 2), ink), p.box(x + a, y + c, w, h, col, 1.3, .6)

    def roof(a, c, w, h, col):
        p.fill(p.poly((x + a - 2, y + c + h), (x + a + w / 2, y + c - 1), (x + a + w + 1, y + c + h)), ink), p.fill(p.poly((x + a, y + c + h - 1), (x + a + w / 2, y + c + 1), (x + a + w - 1, y + c + h - 1)), col)

    def win(*q):
        for a, c in q:
            p.fill(p.rect(x + a, y + c, 2, 3), 0xffdc80)
    if what in ("theatre", "tube", "works", "bank", "tower", "aerodrome"):
        import rooms5
        rooms5.pin5(p, x, y, what, b, roof, win, ink)
    elif what in ("flat", "square", "office"):
        c = {"flat": 0x8c5844, "square": 0xd8ccb0, "office": 0x9c4c3c}[what]
        b(5, 6, 24, 16, c), roof(4, 0, 26, 6, 0x54545c), win((8, 9), (14, 9), (20, 9), (25, 9), (8, 15), (25, 15)), p.fill(p.rect(x + 15, y + 15, 4, 7), 0x2c5c44)
    elif what == "belfry":
        b(16, 9, 14, 13, 0x9c94a0), b(6, 4, 9, 18, 0xaca4b0), roof(5, -5, 11, 9, 0x54647c), win((9, 8), (20, 13), (25, 13))
    elif what == "club":
        b(5, 5, 24, 17, 0x4c3464), p.fill(p.rect(x + 7, y + 7, 20, 6), 0xe85888), p.fill(p.rect(x + 9, y + 9, 16, 2), 0xffe0a0), p.fill(p.rect(x + 14, y + 15, 6, 7), 0xffc060)
    elif what == "clocks":
        b(5, 6, 24, 16, 0x6c7c58), p.fill(p.oval(x + 17, y + 6, 6, 6), ink), p.fill(p.oval(x + 17, y + 6, 5, 5), 0xf8f0d8), p.vline(x + 17, y + 3, 4, ink), p.hline(x + 17, y + 6, 3, ink), win((8, 14), (24, 14))
    elif what == "chemist":
        b(5, 5, 24, 17, 0xe0dcd0), p.fill(p.rect(x + 7, y + 13, 20, 7), 0x3c3c4c), p.fill(p.oval(x + 11, y + 16, 2.5, 3), 0xe04040), p.fill(p.oval(x + 17, y + 16, 2.5, 3), 0x40b060), p.fill(p.oval(x + 23, y + 16, 2.5, 3), 0x4070e0), p.fill(p.rect(x + 15, y + 6, 4, 6), 0x2c8c5c)
    elif what == "shelter":
        b(6, 10, 22, 12, 0x3c7c54), roof(4, 3, 26, 7, 0x8c7450), win((9, 13), (14, 13), (22, 13)), p.fill(p.rect(x + 22, y - 1, 3, 6), ink)
    elif what == "studio":
        b(5, 8, 24, 14, 0xc8b898), win((8, 11), (14, 11), (24, 11)), p.line(x + 10, y + 7, x + 14, y - 5, ink), p.line(x + 18, y + 7, x + 14, y - 5, ink), p.line(x + 11, y + 3, x + 17, y + 3, ink), p.fill(p.oval(x + 14, y - 5, 2, 2), 0xe03020)
    elif what == "river":
        p.line(x + 2, y + 18, x + 32, y + 18, ink, 3), p.fill(p.oval(x + 9, y + 20, 5, 5) & (YY > y + 14) & (YY < y + 20), 0x7ca0b4), p.fill(p.oval(x + 24, y + 20, 5, 5) & (YY > y + 14) & (YY < y + 20), 0x7ca0b4), p.fill(p.rect(x + 1, y + 11, 32, 4), ink), p.hline(x + 1, y + 11, 32, 0xb8a888)
        for a in (4, 16, 28):
            p.vline(x + a, y + 6, 5, ink), p.fill(p.oval(x + a, y + 6, 1.5, 1.5), 0xffe080)
    elif what == "station":
        b(3, 9, 28, 13, 0xb08c60), p.fill(p.oval(x + 17, y + 12, 12, 10) & (YY < y + 13), ink), p.fill(p.oval(x + 17, y + 13, 10, 9) & (YY < y + 13), 0x88a8b8), p.fill(p.rect(x + 9, y + 15, 16, 7), 0x3c2c24), p.fill(p.oval(x + 17, y + 18, 3, 3), 0xf0f0e0)
    elif what == "lab":
        b(4, 8, 26, 14, 0xb86048), p.mul(p.rect(x + 4, y + 8, 26, 14) & (YY % 4 == 0), 1.35), roof(2, 1, 10, 7, 0x54647c), roof(22, 1, 10, 7, 0x54647c), win((8, 12), (15, 12), (24, 12))


# ---- rooms seen another way ----
def noharm():
    return study(harm=False)


def chair_dead():
    return study(chair="dead")


def chair_empty():
    return study(chair="empty")


def morning():
    p = drawing((8, 35))
    p.lamp(66, 40, 110, 0xb8c8e0, .7), p.lamp(254, 40, 110, 0xb8c8e0, .7)
    return p


ROOMS = [flat, square, hall, study, drawing, kitchen, club, clocks, chemist, lab, river, office, station, bedroom, belfry, studio, shelter, dressing, london, morning]


def look(out, names):
    ims = []
    for f in ROOMS + [noharm, chair_dead, chair_empty] * bool(names):
        if names and f.__name__ not in names:
            continue
        i, pal = quantise(f().finish(), 160)
        ims.append(Image.fromarray(pal[i]).resize((W * 3, H * 3), Image.Resampling.NEAREST))
    c = 2 if len(ims) > 1 else 1
    s = Image.new("RGB", (W * 3 * c, H * 3 * ((len(ims) + c - 1) // c)))
    for k, im in enumerate(ims):
        s.paste(im, (k % c * W * 3, k // c * H * 3))
    s.save(out)


if __name__ == "__main__":
    look(sys.argv[1], sys.argv[2:])
