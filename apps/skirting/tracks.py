"""The eight tracks of Skirting Board Grand Prix (original): two on the kitchen
table, two on a desk, two on a bedroom floor and two down the garden path.
Each is painted whole, with a map of what every dot is to drive on.

    tracks.py DIR [N]       write what the game reads (N: only that one)
    tracks.py --look DIR [N]     pictures, to look at
"""
import math
import os
import struct
import sys
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "common")]
from pen import Pen, cv, rgb  # noqa: E402

ROAD, OFF, ROUGH, VOID, WET, SLICK, JAM, BOOST, JUMP, WALL = range(10)
KITCHEN, DESK, BEDROOM, GARDEN = range(4)
SNAIL, TRAIN, PAW, TOAST, MARBLE, MOUSE = range(6)          # what moves: race.h has the same
STEP = 8                                                    # dots between one point of the way round and the next
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def noise(h, w, size, seed):                                # soft lumps about `size` dots across, 0 to 1
    r = np.random.default_rng(seed).random((max(h // size, 1) + 3, max(w // size, 1) + 3))
    im = Image.fromarray((r * 255).astype(np.uint8)).resize((int((w // size + 3) * size), int((h // size + 3) * size)), Image.BICUBIC)
    return np.asarray(im, float)[:h, :w] / 255


def tones(field, cols):                                     # a few colours, the way between them in a pattern of dots
    h, w = field.shape
    f = np.clip(field, 0, 0.9999) * (len(cols) - 1) + np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w] * 0.9
    return np.array([rgb(c) for c in cols], np.uint8)[np.clip(f.astype(int), 0, len(cols) - 1)]


# ---- what lies about, from above; each is (Pen, how tall its shadow is) ----
def ring(p, x, y, r, *cols):                                # one round thing inside another
    for k, c in cols:
        p.ball(c, x, y, r * k)


def mug(c, dark, light, tea=0x8a4a22):
    p = Pen(96, 74)
    p.line(dark, [(60, 24), (86, 22), (88, 46), (62, 50)], 9)
    p.line(c, [(60, 23), (84, 22), (86, 44), (62, 48)], 6)
    ring(p, 36, 37, 34, (1, dark), (.96, c), (.84, light), (.78, dark), (.74, cv(tea, 0, .3)), (.7, tea))
    p.ball(cv(tea, 0xffffff, .22), 30, 30, 12, 6, turn=-30)
    p.ball(tea, 32, 32, 9, 4, turn=-30)
    p.ball(0xf4e0c0, 44, 46, 4, 2)
    return p


def plate(egg=True):
    p = Pen(150, 150)
    ring(p, 75, 75, 73, (1, 0x9aa6c0), (.98, 0xf4f6fc), (.9, 0x4c7ac8), (.87, 0xf4f6fc), (.7, 0xc4cce0), (.68, 0xe8ecf6))
    if egg:
        p.ball(0xffffff, 60, 62, 27, 22, turn=20), p.ball(0xffffff, 74, 74, 16, 14), p.ball(0xd0d6e4, 58, 80, 12, 4)
        p.ball(0xf0a020, 60, 62, 11), p.ball(0xffc838, 58, 60, 9), p.ball(0xfff0a0, 55, 57, 3)
        for x, y in ((92, 50), (104, 66), (86, 38)):
            p.ball(0x8a3a1c, x, y, 13, 6, turn=50), p.ball(0xb85a30, x - 1, y - 1, 11, 4, turn=50), p.ball(0xe08a58, x - 3, y - 3, 5, 1.6, turn=50)
        p.line(0xb03828, [(48, 98), (66, 104), (84, 98), (100, 104)], 9), p.line(0xf0a898, [(48, 96), (66, 102), (84, 96), (100, 102)], 3)
        for k in range(16):
            a = k * 2.4
            p.ball(0xd06018, 98 + 9 * math.cos(a) * (k % 4) / 2.4, 84 + 7 * math.sin(a) * (k % 4) / 2.4, 3.4, 2.6)
    return p


def bowl():
    p = Pen(124, 124)
    ring(p, 62, 62, 60, (1, 0x2c5a4c), (.98, 0x58b090), (.9, 0xa4e4c8), (.84, 0x3c7c68), (.8, 0xf8f6ee))
    r = np.random.default_rng(4)
    for _ in range(46):
        a, d = r.random() * math.tau, 42 * math.sqrt(r.random())
        x, y = 62 + d * math.cos(a), 62 + d * math.sin(a)
        c = (0xe89838, 0xd87830, 0xf0b850)[r.integers(3)]
        p.ball(cv(c, 0, .35), x, y + 1, 6), p.ball(c, x, y, 5.4), p.ball(0xf8f6ee, x, y, 2)
    return p


def toast():
    p = Pen(66, 66)
    for c, k in ((0x8a5020, 0), (0xc07c34, 1.5), (0xeab868, 5)):
        p.poly(c, [(4 + k, 22), (4 + k, 62 - k), (62 - k, 62 - k), (62 - k, 22)]), p.ball(c, 18, 17, 15 - k, 13 - k), p.ball(c, 48, 17, 15 - k, 13 - k), p.ball(c, 33, 15, 16, 12 - k)
    p.poly(0xffe89a, [(22, 24), (42, 20), (46, 38), (26, 42)]), p.poly(0xfff6c8, [(24, 26), (40, 22), (42, 28), (26, 32)])
    for x, y in ((14, 40), (52, 48), (32, 52), (50, 14), (16, 16), (40, 48), (20, 54)):
        p.ball(0xd09848, x, y, 2, 1.4)
    return p


def cutlery(kind, turn=0):
    p = Pen(150, 26)
    p.line(0x74809a, [(4, 14), (90, 14)], 9, 6), p.line(0xccd4e4, [(4, 13), (90, 13)], 7, 4), p.line(0xf8faff, [(6, 11), (80, 12)], 2, 1)
    if kind == "knife":
        p.poly(0x74809a, [(88, 8), (140, 7), (148, 14), (140, 20), (88, 19)]), p.poly(0xdce2f0, [(88, 8), (140, 7), (146, 12), (90, 16)]), p.line(0xf8faff, [(92, 10), (138, 9)], 1.6)
    else:
        p.ball(0x74809a, 118, 14, 30, 12), p.ball(0xccd4e4, 118, 13, 28, 11), p.ball(0x98a4bc, 119, 13, 23, 8), p.ball(0xdce2f0, 124, 16, 14, 4)
    return turned(p, turn)


def turned(p, deg):
    if not deg:
        return p
    im = Image.fromarray(p.a, "RGBA")
    if deg % 90 == 0:
        im = im.rotate(deg, expand=True)
    else:
        im = im.resize((im.width * 4, im.height * 4), Image.NEAREST).rotate(deg, Image.NEAREST, expand=True)
        im = im.resize((im.width // 4, im.height // 4), Image.NEAREST)
    q = Pen(im.width, im.height)
    q.a = np.array(im)
    q.a[q.a[:, :, 3] < 128] = 0
    q.a[q.a[:, :, 3] > 0, 3] = 255
    return q


def jar():
    p = Pen(76, 76)
    ring(p, 38, 38, 37, (1, 0x7a1c1c), (.97, 0xe84840), (.8, 0xb82c2c), (.76, 0xf87060))
    for k in range(20):
        a = k * math.tau / 20
        p.line(0xb82c2c, [(38 + 31 * math.cos(a), 38 + 31 * math.sin(a)), (38 + 36 * math.cos(a), 38 + 36 * math.sin(a))], 1.6)
    p.ball(0xfff4d8, 38, 38, 20, 14), p.ball(0xe07818, 38, 38, 9), p.ball(0xffb038, 36, 36, 7)
    for k in range(6):
        p.line(0xfff0c0, [(38, 38), (38 + 7 * math.cos(k * 1.047), 38 + 7 * math.sin(k * 1.047))], 1)
    return p


def toaster():
    p = Pen(140, 92)
    p.poly(0x5c6880, [(10, 4), (130, 4), (138, 14), (138, 78), (130, 88), (10, 88), (2, 78), (2, 14)])
    p.poly(0xc4cede, [(11, 6), (129, 6), (135, 14), (135, 74), (129, 82), (11, 82), (5, 74), (5, 14)]), p.poly(0xe8eef8, [(11, 6), (129, 6), (133, 12), (7, 12)])
    for y in (24, 52):
        p.box(0x3a3444, 18, y, 104, 15), p.box(0xd8642c, 20, y + 3, 100, 2), p.box(0xffa040, 20, y + 9, 100, 2), p.box(0x8a5020, 34, y + 5, 72, 5)
    return p


def salt(pepper=False):
    p = Pen(48, 48)
    ring(p, 24, 24, 23, (1, 0x5c6880), (.95, 0xb8c4d8), (.78, 0xe8eef8), (.72, 0xc8d2e2) if not pepper else (.72, 0x5a5468))
    for k in range(7):
        a = k * 1.047
        p.ball(0x303040, 24 + (9 * math.cos(a) if k else 0), 24 + (9 * math.sin(a) if k else 0), 2)
    return p


def pencil(c, turn=0, n=230):
    p = Pen(n, 18)
    p.box(cv(c, 0, .35), 14, 2, n - 50, 14), p.box(c, 14, 3, n - 50, 8), p.box(cv(c, 0xffffff, .45), 14, 4, n - 50, 3)
    p.box(0xb87078, 1, 2, 9, 14), p.box(0xf0a8b0, 1, 3, 9, 7), p.box(0x98a0b0, 9, 2, 6, 14), p.box(0xdce2ec, 9, 4, 6, 4)
    p.poly(0xc89860, [(n - 36, 2), (n - 36, 16), (n - 6, 10), (n - 6, 8)]), p.poly(0xf0cc94, [(n - 36, 2), (n - 36, 10), (n - 6, 8)]), p.poly(cv(c, 0, .5), [(n - 13, 6), (n - 13, 12), (n - 1, 9)])
    return turned(p, turn)


def ruler(n=300, turn=0):                                  # flat: it is a bridge
    p = Pen(n, 62)
    p.box(0x9a6a2c, 0, 0, n, 62), p.box(0xecc468, 1, 1, n - 2, 58), p.box(0xf8dc90, 1, 1, n - 2, 3), p.box(0xd4a448, 1, 54, n - 2, 5)
    for k in range(4, n - 2, 6):
        p.box(0x6a4418, k, 1, 1, 13 if (k - 4) % 60 == 0 else 9 if (k - 4) % 30 == 0 else 5), p.box(0x6a4418, k, 53 if (k - 4) % 30 else 48, 1, 6 if (k - 4) % 30 else 11)
    return turned(p, turn)


def rubber():
    p = Pen(70, 40)
    p.poly(0x8a98b8, [(4, 6), (66, 2), (68, 32), (6, 38)]), p.poly(0xf4f4fa, [(4, 4), (66, 0), (67, 26), (5, 32)]), p.poly(0x4a78d0, [(4, 4), (40, 2), (41, 29), (5, 32)]), p.poly(0x78a4f0, [(4, 4), (40, 2), (40, 8), (4, 10)])
    return p


def book(c, w=170, h=126, turn=0):
    p = Pen(w, h)
    p.box(cv(c, 0, .5), 0, 0, w, h), p.box(0xf0ead8, 3, h - 8, w - 6, 5), p.box(0xb8b098, 3, h - 6, w - 6, 1), p.box(c, 1, 1, w - 2, h - 10), p.box(cv(c, 0xffffff, .3), 1, 1, w - 2, 2), p.box(cv(c, 0, .25), 12, 3, 3, h - 12)
    p.box(0xf0d890, 40, 24, w - 66, 34), p.box(cv(c, 0, .3), 44, 28, w - 74, 26), p.box(0xf0d890, 56, 34, w - 98, 4), p.box(0xf0d890, 66, 44, w - 118, 3), p.ball(0xf0d890, w / 2 + 6, h - 38, 14), p.ball(c, w / 2 + 6, h - 38, 10)
    return turned(p, turn)


def lamp():                                                 # a desk lamp's foot, and its pool of light is the painter's
    p = Pen(110, 110)
    ring(p, 55, 55, 54, (1, 0x123c2c), (.97, 0x2c8a5c), (.84, 0x1c6844), (.8, 0x349a68), (.3, 0x123c2c), (.26, 0xf0c860), (.16, 0xfff4c0))
    p.ball(0x6cc898, 36, 34, 14, 6, turn=-45)
    return p


def stapler(turn=0):
    p = Pen(150, 48)
    p.poly(0x3a1414, [(2, 8), (140, 4), (148, 14), (148, 36), (140, 46), (2, 42)]), p.poly(0xd83830, [(4, 8), (138, 4), (145, 14), (145, 32), (138, 40), (4, 36)]), p.poly(0xf87868, [(6, 10), (136, 7), (140, 12), (8, 16)]), p.box(0xb8c4d8, 118, 18, 22, 10), p.box(0x701c1c, 8, 34, 128, 2)
    return turned(p, turn)


def calculator():
    p = Pen(104, 146)
    p.box(0x24242e, 0, 0, 104, 146), p.box(0x50505e, 2, 2, 100, 138), p.box(0x747486, 2, 2, 100, 2), p.box(0x1c2c20, 10, 10, 84, 26), p.box(0xa8c898, 12, 12, 80, 22)
    for k, on in enumerate("07734"):
        p.box(0x2c4428, 26 + 12 * k, 16, 6, 13), p.box(0xa8c898, 28 + 12 * k, 18, 2, 4), p.box(0xa8c898, 28 + 12 * k, 24, 2, 3)
    for j in range(5):
        for i in range(4):
            c = 0xe8783c if i == 3 else 0xd8dce8 if j else 0x5c8ad8
            p.box(0x24242e, 11 + 22 * i, 45 + 19 * j, 18, 15), p.box(c, 11 + 22 * i, 44 + 19 * j, 17, 13), p.box(cv(c, 0xffffff, .5), 11 + 22 * i, 44 + 19 * j, 17, 2)
    return p


def bottle(c=0x2848a0):                                     # of ink
    p = Pen(80, 80)
    p.poly(0x18243c, [(10, 2), (70, 2), (78, 10), (78, 70), (70, 78), (10, 78), (2, 70), (2, 10)]), p.poly(0x8cb0d8, [(11, 4), (69, 4), (75, 11), (75, 66), (69, 73), (11, 73), (4, 66), (4, 11)]), p.poly(c, [(15, 10), (65, 10), (69, 15), (69, 62), (65, 67), (15, 67), (10, 62), (10, 15)])
    ring(p, 40, 39, 23, (1, 0x101420), (.94, 0x383c50), (.6, 0x505670), (.5, 0x282c3c))
    p.line(0xe4f2ff, [(9, 16), (9, 40)], 2)
    return p


def brick(c, nx=4, ny=2, turn=0):                          # one of those you step on at night
    p = Pen(nx * 16 + 2, ny * 16 + 6)
    w, h = nx * 16, ny * 16
    p.box(cv(c, 0, .55), 0, 0, w + 2, h + 6), p.box(cv(c, 0, .28), 1, h, w, 5), p.box(c, 1, 1, w, h), p.box(cv(c, 0xffffff, .4), 1, 1, w, 1), p.box(cv(c, 0xffffff, .25), 1, 1, 1, h)
    for j in range(ny):
        for i in range(nx):
            x, y = 9 + 16 * i, 9 + 16 * j
            p.ball(cv(c, 0, .35), x, y + 1.6, 5.4), p.ball(cv(c, 0xffffff, .22), x, y, 5), p.ball(cv(c, 0xffffff, .5), x - 1.6, y - 1.6, 1.8)
    return turned(p, turn)


def block(letter, c):                                       # a wooden one, with a letter on it
    p = Pen(54, 60)
    p.box(0x8a5c28, 0, 0, 54, 60), p.box(0xc89850, 1, 50, 52, 8), p.box(0xf0cc88, 1, 1, 52, 49), p.box(c, 5, 5, 44, 41), p.box(0xf8e0ac, 8, 8, 38, 35)
    rows = {"A": ("0110", "1001", "1111", "1001", "1001"), "B": ("1110", "1001", "1110", "1001", "1110"), "C": ("0111", "1000", "1000", "1000", "0111"), "E": ("1111", "1000", "1110", "1000", "1111"),
            "Z": ("1111", "0010", "0100", "1000", "1111")}[letter]
    for j, r in enumerate(rows):
        for i, on in enumerate(r):
            if on == "1":
                p.box(cv(c, 0, .2), 15 + 6 * i, 11 + 6 * j, 6, 6)
    return p


def bear():
    p = Pen(130, 150)
    D, M, L = 0x7a4a20, 0xb87838, 0xe0aa68
    for x, y, a, b, t in ((28, 78, 26, 13, 50), (102, 78, 26, 13, -50), (34, 126, 16, 22, 20), (96, 126, 16, 22, -20)):
        p.ball(D, x, y, a + 1.5, b + 1.5, turn=t), p.ball(M, x, y - 1, a, b, turn=t)
    p.ball(L, 30, 134, 9), p.ball(L, 100, 134, 9)
    p.ball(D, 65, 100, 35, 38), p.ball(M, 65, 98, 34, 37), p.ball(L, 65, 102, 20, 24)
    for x in (36, 94):
        p.ball(D, x, 16, 15), p.ball(M, x, 15, 14), p.ball(L, x, 16, 8)
    p.ball(D, 65, 42, 37, 33), p.ball(M, 65, 40, 36, 32), p.ball(L, 65, 52, 17, 13), p.ball(0x2c1a14, 65, 46, 6, 4), p.line(0x2c1a14, [(65, 50), (65, 56), (58, 59)], 1.6), p.line(0x2c1a14, [(65, 56), (72, 59)], 1.6)
    for x in (50, 80):
        p.ball(0x2c1a14, x, 36, 4), p.ball(0xffffff, x - 1, 35, 1.3)
    p.poly(0xd83840, [(44, 74), (62, 80), (44, 88)]), p.poly(0xd83840, [(86, 74), (68, 80), (86, 88)]), p.ball(0xf86868, 65, 80, 5)
    return p


def slipper(c, turn=0):
    p = Pen(160, 70)
    p.ball(cv(c, 0, .55), 80, 36, 78, 32), p.ball(0xd8c8b0, 82, 34, 73, 27), p.ball(0xa89880, 104, 36, 44, 18), p.ball(0xc0b098, 106, 34, 42, 16)
    p.ball(cv(c, 0, .4), 44, 36, 43, 32), p.ball(c, 44, 34, 41, 30), p.ball(cv(c, 0xffffff, .3), 38, 24, 26, 12)
    for k in range(4):
        p.line(cv(c, 0, .4), [(16 + 17 * k, 10), (20 + 17 * k, 60)], 1.6), p.line(0xf0d060, [(8, 18 + 11 * k), (80, 18 + 11 * k)], 1)
    return turned(p, turn)


def crayon(c, turn=0):
    p = Pen(120, 22)
    p.poly(cv(c, 0, .4), [(96, 2), (96, 20), (118, 13), (118, 9)]), p.poly(c, [(96, 2), (96, 12), (118, 10), (118, 9)]), p.box(cv(c, 0, .35), 2, 1, 95, 20), p.box(c, 2, 2, 95, 11), p.box(cv(c, 0xffffff, .5), 2, 4, 95, 3), p.box(0x20202c, 10, 1, 3, 20), p.box(0x20202c, 84, 1, 3, 20)
    return turned(p, turn)


def drum():
    p = Pen(110, 110)
    ring(p, 55, 55, 54, (1, 0x5a1420), (.98, 0xd83848), (.9, 0xf0c848), (.85, 0x8a6a28), (.82, 0xf8f0dc), (.6, 0xeae0c8))
    for k in range(12):
        p.ball(0xf8e890, 55 + 50 * math.cos(k * .5236), 55 + 50 * math.sin(k * .5236), 2.4)
    for a in (((20, 92), (72, 44)), ((92, 88), (46, 50))):
        p.line(0x7a4a20, a, 6), p.line(0xe0aa68, a, 4), p.ball(0x7a4a20, *a[1], 6), p.ball(0xf0c888, a[1][0] - 1, a[1][1] - 1, 5)
    return p


def cat():                                                  # Edwin, asleep, and much bigger than you
    p = Pen(230, 190)
    K, H, S = 0x17141f, 0x2c2838, 0x413a52
    p.line(S, [(160, 172), (200, 150), (222, 104), (206, 54)], 25, 15), p.line(K, [(160, 172), (200, 151), (221, 105), (206, 55)], 22, 12)
    p.ball(S, 112, 100, 97, 82), p.ball(K, 112, 102, 95, 80), p.ball(H, 128, 80, 66, 48, turn=20), p.ball(K, 124, 90, 62, 46, turn=20)
    for k in range(5):
        p.line(H, [(150 + 7 * k, 52 + 14 * k), (164 + 5 * k, 74 + 13 * k)], 2)
    p.ball(S, 62, 126, 47, 41), p.ball(K, 62, 127, 45, 39)
    for ear, inner in ((((24, 106), (20, 66), (54, 90)), ((28, 98), (26, 78), (44, 90))), (((70, 88), (100, 66), (102, 108)), ((78, 90), (94, 78), (95, 100)))):
        p.poly(S, ear), p.poly(K, [(x + 1, y + 2) for x, y in ear]), p.poly(0x7a4a5c, inner)
    p.line(0xb8c04a, [(34, 124), (42, 129), (51, 125)], 2.6), p.line(0xb8c04a, [(72, 125), (81, 129), (89, 124)], 2.6)
    p.ball(0xd88894, 61, 137, 4, 2.6), p.line(S, [(61, 140), (56, 146), (50, 144)], 1.4), p.line(S, [(61, 140), (66, 146), (72, 144)], 1.4)
    for s in (-1, 1):
        for k in range(3):
            p.line(0x9a94b0, [(61 + s * 14, 139 + 2 * k), (61 + s * 48, 132 + 8 * k)], 1)
    p.ball(0xf4f4fc, 74, 170, 14, 8, turn=-14)
    p.ball(S, 112, 164, 25, 13, turn=-8), p.ball(K, 112, 164, 23, 11, turn=-8)
    for k in range(3):
        p.line(S, [(98 + 7 * k, 160 - k), (97 + 7 * k, 170 - k)], 1.2)
    return p


def pot(r=48, plant=True, c=0xc8643c, seed=1):
    p = Pen(2 * r + 8, 2 * r + 8)
    m = r + 4
    ring(p, m, m, r, (1, cv(c, 0, .5)), (.97, c), (.9, cv(c, 0xffffff, .3)), (.84, cv(c, 0, .35)), (.8, 0x4a3020))
    if plant:
        g = np.random.default_rng(seed)
        for k in range(18):
            a, d = k * 2.4, r * (.92 - .045 * k)
            x, y = m + d * math.cos(a) * .7, m + d * math.sin(a) * .7
            for q, s in ((0x1c4c2c, 1.0), (0x3c8c40, .8), (0x78c458, .4)):
                p.ball(q, x - (1 - s) * 2, y - (1 - s) * 3, r * .32 * s, r * .16 * s, turn=math.degrees(a))
        for k in range(5):
            x, y = m + (g.random() - .5) * r, m + (g.random() - .5) * r
            for j in range(5):
                p.ball(0xf05890 if seed % 2 else 0xf8d848, x + 5 * math.cos(j * 1.257), y + 5 * math.sin(j * 1.257), 4)
            p.ball(0xfff0a0, x, y, 3)
    return p


def trowel(turn=0):
    p = Pen(170, 44)
    p.box(0x6a3818, 2, 14, 54, 16), p.box(0xd8703c, 3, 15, 52, 9), p.box(0xf8a878, 4, 16, 50, 3), p.box(0x74809a, 54, 18, 34, 8), p.box(0xccd4e4, 54, 19, 34, 3)
    p.poly(0x5c6880, [(84, 6), (130, 4), (168, 22), (130, 40), (84, 38)]), p.poly(0xa8b4c8, [(86, 8), (130, 6), (164, 21), (88, 22)]), p.poly(0x8492aa, [(86, 23), (164, 22), (130, 37), (86, 36)])
    return turned(p, turn)


def can():                                                  # for watering
    p = Pen(180, 110)
    G, D, L = 0x3c9a78, 0x1c4c3c, 0x84d8b4
    p.line(D, [(100, 54), (166, 54)], 15, 11), p.line(G, [(100, 53), (166, 53)], 11, 7), p.ball(D, 168, 54, 11, 18), p.ball(0xd8c060, 168, 53, 8, 15)
    for y in (45, 53, 61):
        p.ball(D, 168, y, 1.6)
    ring(p, 56, 55, 53, (1, D), (.97, G), (.88, L), (.84, D), (.8, 0x4c94c8))
    p.ball(0x98d0f0, 46, 44, 16, 6, turn=-30), p.line(D, [(56, 4), (62, 55), (56, 106)], 11), p.line(L, [(56, 5), (61, 55), (56, 104)], 6)
    return p


def gnome():                                                # gone fishing, seen from above: mostly hat
    p = Pen(84, 96)
    p.ball(0x1c3c78, 42, 62, 36, 28), p.ball(0x3c6cc8, 42, 60, 34, 26), p.ball(0xf0c8a0, 16, 78, 8), p.ball(0xf0c8a0, 68, 78, 8)
    p.ball(0xd0d4e4, 42, 66, 24, 24), p.ball(0xffffff, 42, 64, 22, 22), p.ball(0xf0c8a0, 42, 50, 16, 12), p.ball(0xf09890, 42, 56, 5, 4)
    p.ball(0x7a1c1c, 42, 34, 28, 26), p.ball(0xe04038, 42, 32, 26, 24), p.ball(0xf87868, 36, 26, 14, 12), p.ball(0xe04038, 38, 28, 11, 9), p.ball(0xffa898, 36, 24, 4)
    return p


def ball(c, r=40):
    p = Pen(2 * r + 4, 2 * r + 4)
    m = r + 2
    p.ball(cv(c, 0, .5), m, m, r), p.ball(c, m - 1, m - 2, r * .93), p.ball(0xf8f8f0, m - 1, m - 2, r * .93, r * .34, turn=-28), p.ball(cv(c, 0xffffff, .4), m - r * .35, m - r * .42, r * .34, r * .2, turn=-40), p.ball(0xffffff, m - r * .42, m - r * .48, r * .1)
    return p


def marrow(turn=0):
    p = Pen(190, 74)
    p.line(0x5c4424, [(172, 37), (188, 30)], 9, 7), p.ball(0x1c4420, 90, 37, 88, 35), p.ball(0x3c8434, 90, 35, 86, 32)
    for y, b in ((-22, 7), (-8, 11), (8, 11), (22, 7)):
        p.ball(0x88c450, 90, 35 + y, 80 - abs(y), 3)
    p.ball(0xc8e890, 60, 18, 30, 3)
    return turned(p, turn)


# ---- the tracks. way: the points it goes through, each with half its width when it is not the last one's ----
def tables(*rs):                                            # x, y, w, h: rounded corners
    return [("table", r) for r in rs]


TRACKS = [
    dict(name="Full English", place=KITCHEN, size=(1300, 940), seed=11, half=32, land=tables((40, 40, 1220, 840)),
         way=[(620, 790), (380, 800), (170, 760), (120, 600), (240, 500), (200, 340), (130, 220), (240, 110), (420, 130), (500, 260), (470, 420), (560, 540), (700, 500), (690, 340), (740, 160), (920, 110), (1120, 140), (1180, 280),
              (1080, 390), (930, 430), (930, 560), (1080, 590), (1170, 690), (1090, 790), (860, 800)],
         props=[(plate, (), 520, 610, 1), (mug, (0x3c78c8, 0x1c3c70, 0x90c0f8), 300, 640, 1), (toast, (), 340, 250, 1), (cutlery, ("knife", 90), 560, 300, 1), (cutlery, ("spoon", 20), 880, 200, 1), (jar, (), 840, 270, 1), (salt, (), 60, 440, 1),
                (salt, (True,), 1200, 480, 1), (bowl, (), 790, 630, 1), (toaster, (), 1000, 455, 1)],
         spots=[(JAM, 206, 420, 26, 18), (SLICK, 1000, 112, 56, 26), (BOOST, 300, 112, 0, 0), (BOOST, 980, 800, 0, 0), (JUMP, 468, 372, 0, 0)],
         parcels=[(180, 690), (490, 200), (735, 250), (1170, 210), (1040, 580)], moves=[(TOAST, 960, 500, 700, 420, 420, 26), (PAW, 1320, 330, 1130, 330, 520, 34)]),
    dict(name="Spilt Milk", place=KITCHEN, size=(1240, 1000), seed=12, half=30, land=tables((40, 40, 700, 900), (820, 240, 380, 700)),
         way=[(380, 860), (200, 840), (110, 700), (200, 580), (380, 600), (480, 500), (400, 380), (220, 400), (110, 290), (170, 130), (380, 110), (600, 130), (670, 300), (690, 350), (780, 360), (900, 330), (1080, 300), (1150, 420), (1060, 540),
              (920, 580), (900, 700), (1040, 740), (1130, 830), (1050, 896), (945, 868), (855, 806), (780, 799), (670, 799), (600, 808), (530, 850)],
         bridges=[("ruler", 690, 325, 200), ("ruler", 670, 768, 210)],
         props=[(bowl, (), 250, 200, 1), (mug, (0xe86048, 0x7a1c1c, 0xf8a898), 520, 220, 1), (cutlery, ("spoon", -20), 230, 470, 1), (toast, (), 560, 620, 1), (salt, (), 330, 690, 1), (mug, (0x58a868, 0x1c4c2c, 0xa8e0b0), 980, 420, 1), (jar, (), 1010, 625, 1), (salt, (True,), 960, 790, 1)],
         spots=[(SLICK, 330, 390, 70, 34), (SLICK, 560, 122, 62, 30), (SLICK, 1140, 460, 30, 50), (JAM, 460, 560, 24, 16), (BOOST, 270, 112, 0, 0), (BOOST, 720, 360, 0, 0), (JUMP, 170, 595, 0, 0)],
         parcels=[(120, 640), (440, 440), (110, 230), (670, 250), (1110, 520), (1090, 790)], moves=[(PAW, -30, 330, 110, 330, 470, 34), (MARBLE, 1160, 660, 830, 700, 360, 13)]),
    dict(name="Homework", place=DESK, size=(1300, 920), seed=13, half=30, land=tables((40, 40, 1220, 820)),
         way=[(700, 780), (480, 790), (260, 780), (130, 680), (160, 520), (320, 470), (440, 380), (360, 260), (180, 260), (110, 160), (220, 90), (440, 110), (600, 200), (640, 360), (600, 520), (700, 640), (860, 600), (860, 430), (800, 280),
              (880, 130), (1070, 100), (1180, 200), (1120, 340), (1060, 470), (1160, 580), (1170, 720), (1040, 790), (880, 790)],
         props=[(book, (0x9a3040,), 380, 560, 1), (lamp, (), 230, 340, 1), (pencil, (0xf0b428, 74), 490, 200, 1), (rubber, (), 700, 90, 1), (calculator, (), 930, 230, 1), (stapler, (-12,), 940, 660, 1), (bottle, (), 690, 430, 1), (pencil, (0x3c78d8, 8), 690, 700, 1), (rubber, (), 1180, 440, 1),
                (salt, (True,), 560, 690, 0)],
         spots=[(SLICK, 640, 560, 42, 30), (BOOST, 340, 100, 0, 0), (BOOST, 600, 785, 0, 0), (JUMP, 850, 500, 0, 0), (JUMP, 180, 262, 0, 0), (JAM, 1130, 640, 22, 24)],
         parcels=[(140, 600), (400, 320), (520, 130), (640, 430), (1130, 140), (1100, 540)], moves=[(MARBLE, 500, 330, 780, 300, 400, 13), (PAW, 1330, 700, 1165, 690, 500, 34)]),
    dict(name="Red Tape", place=DESK, size=(1300, 980), seed=14, half=30, land=tables((40, 40, 520, 900), (700, 40, 560, 420), (700, 560, 560, 380)),
         way=[(860, 866), (770, 869), (690, 869), (570, 869), (480, 869), (380, 862), (170, 850), (110, 710), (240, 620), (420, 640), (480, 520), (360, 430), (170, 440), (110, 300), (200, 130), (400, 128), (480, 135), (570, 135), (690, 135), (770, 135), (880, 130), (1100, 120), (1190, 240), (1080, 350),
              (900, 320), (810, 370), (858, 425), (860, 480), (860, 545), (870, 600), (920, 650), (1080, 640), (1190, 740), (1090, 860)],
         bridges=[("ruler", 510, 104, 240), ("ruler", 510, 838, 240), ("rulerv", 829, 420, 180)],
         props=[(book, (0x2c6c58, 150, 110), 220, 220, 1), (stapler, (80,), 250, 670, 1), (calculator, (), 1000, 180, 0), (lamp, (), 960, 190, 1), (rubber, (), 740, 230, 1), (pencil, (0xd84848, 30, 180), 200, 500, 1), (bottle, (0xb02848,), 980, 710, 1), (rubber, (), 740, 680, 1), (salt, (), 400, 330, 1)],
         spots=[(SLICK, 1000, 126, 60, 28), (JAM, 300, 436, 28, 18), (BOOST, 480, 136, 0, 0), (BOOST, 780, 866, 0, 0), (JUMP, 110, 650, 0, 0)],
         parcels=[(120, 770), (470, 580), (110, 240), (800, 140), (1180, 300), (1150, 690)], moves=[(MARBLE, 60, 380, 500, 470, 420, 13), (PAW, 630, 250, 860, 372, 560, 34)]),
    dict(name="Under the Bed", place=BEDROOM, size=(1320, 940), seed=15, half=32, land=[],
         way=[(640, 820), (420, 830), (190, 820), (100, 680), (180, 540), (360, 560), (500, 640), (640, 560), (600, 420), (420, 380), (240, 390), (110, 280), (170, 120), (380, 100), (560, 200), (720, 260), (860, 160), (1040, 90), (1210, 160), (1210, 330),
              (1060, 420), (900, 420), (820, 540), (940, 660), (1120, 620), (1220, 720), (1120, 830), (880, 830)],
         props=[(cat, (), 250, 160, 1), (slipper, (0x8a4a9a, 16), 240, 650, 1), (block, ("A", 0xd84848), 700, 380, 1), (block, ("B", 0x3c78c8), 770, 350, 1), (block, ("C", 0x3c9a58), 735, 440, 1), (ball, (0xe84848,), 1000, 210, 1), (brick, (0xf0c030, 4, 2, 0), 470, 470, 1), (brick, (0x3c78d8, 2, 2, 0), 560, 720, 1),
                (crayon, (0x48a858, 35), 960, 480, 1), (brick, (0xd83c38, 4, 2, 90), 740, 640, 1), (slipper, (0x8a4a9a, 170), 940, 710, 1), (drum, (), 1190, 440, 1)],
         spots=[(BOOST, 280, 830, 0, 0), (BOOST, 950, 125, 0, 0), (JUMP, 620, 490, 0, 0), (JAM, 330, 384, 26, 16), (SLICK, 1212, 240, 28, 44)],
         parcels=[(110, 740), (560, 610), (110, 220), (490, 150), (1140, 380), (1190, 680)], moves=[(MOUSE, 820, 70, 640, 330, 380, 12), (MOUSE, 1040, 340, 1040, 740, 520, 12)]),
    dict(name="Toy Town", place=BEDROOM, size=(1360, 980), seed=16, half=31, land=[],
         way=[(680, 860), (460, 870), (220, 870), (110, 760), (150, 600), (300, 540), (290, 400), (150, 330), (120, 180), (260, 90), (440, 120), (500, 270), (460, 430), (520, 580), (680, 620), (860, 580), (920, 440), (840, 310), (680, 270), (650, 150), (780, 80),
              (1000, 100), (1190, 110), (1260, 240), (1180, 380), (1090, 480), (1140, 620), (1250, 730), (1170, 860), (920, 870)],
         props=[(bear, (), 190, 640, 0), (bear, (), 350, 640, 1), (brick, (0xd83c38, 6, 2, 0), 180, 210, 1), (brick, (0xf0c030, 3, 2, 0), 212, 176, 1), (drum, (), 330, 220, 1), (block, ("Z", 0x8a4ac0), 560, 420, 1), (block, ("E", 0x3c9a58), 620, 400, 1), (ball, (0x3c78d8, 46), 700, 380, 1), (crayon, (0xe85090, -30), 780, 160, 1),
                (brick, (0x3c9a58, 4, 2, 0), 940, 200, 1), (brick, (0x3c78d8, 4, 4, 0), 1040, 220, 1), (crayon, (0xf08030, 60), 990, 600, 1), (block, ("A", 0xe8a020), 780, 720, 1), (slipper, (0x3c78a8, 0), 560, 730, 1)],
         spots=[(BOOST, 560, 866, 0, 0), (BOOST, 1090, 104, 0, 0), (JUMP, 470, 370, 0, 0), (JUMP, 1100, 540, 0, 0), (JAM, 660, 210, 18, 22), (SLICK, 780, 606, 48, 26)],
         parcels=[(120, 690), (220, 365), (120, 230), (500, 330), (900, 380), (1240, 310), (1200, 670)], moves=[(TRAIN, 20, 470, 1340, 470, 560, 15), (MOUSE, 860, 240, 860, 40, 300, 12)]),
    dict(name="Crazy Paving", place=GARDEN, size=(1340, 960), seed=17, half=33, land=[("pond", (620, 380, 120, 80)), ("pond", (1090, 600, 90, 60))],
         way=[(660, 840), (420, 850), (190, 830), (110, 690), (210, 570), (380, 590), (440, 470), (330, 350), (150, 330), (110, 190), (240, 100), (460, 110), (620, 200), (800, 210), (900, 110), (1080, 90), (1220, 190), (1200, 360), (1040, 430), (880, 440), (860, 590),
              (960, 710), (1140, 730), (1240, 800), (1120, 870), (900, 850)],
         props=[(pot, (50, True, 0xc8643c, 1), 240, 200, 1), (pot, (36, True, 0xc8643c, 2), 350, 200, 1), (gnome, (), 700, 470, 1), (trowel, (25,), 230, 440, 1), (can, (), 960, 210, 1), (ball, (0xf0a028, 34), 540, 640, 1), (pot, (44, True, 0x4c88b8, 3), 1060, 480, 1), (marrow, (-14,), 640, 710, 1), (pot, (32, False), 270, 680, 1)],
         spots=[(WET, 300, 104, 44, 22), (WET, 960, 730, 40, 26), (BOOST, 540, 846, 0, 0), (BOOST, 700, 215, 0, 0), (JUMP, 1150, 385, 0, 0), (JAM, 430, 520, 24, 20)],
         parcels=[(110, 760), (320, 580), (240, 340), (540, 150), (1150, 120), (870, 510), (1180, 760)], moves=[(SNAIL, 380, 40, 350, 180, 1900, 12), (SNAIL, 1010, 380, 930, 490, 1700, 12), (PAW, -30, 640, 130, 650, 540, 34)]),
    dict(name="The Marrow Hour", place=GARDEN, size=(1380, 1000), seed=18, half=31, land=[("pond", (470, 520, 100, 90)), ("pond", (900, 300, 130, 70))],
         way=[(700, 890), (480, 890), (250, 890), (110, 790), (170, 650), (310, 600), (310, 460), (170, 380), (110, 230), (220, 100), (430, 100), (560, 210), (540, 340), (640, 430), (760, 480), (720, 620), (600, 720), (700, 790), (860, 740), (920, 590), (1040, 490),
              (1090, 350), (1080, 180), (1190, 90), (1280, 200), (1260, 400), (1190, 560), (1260, 720), (1200, 870), (960, 890)],
         props=[(marrow, (20,), 210, 700, 1), (marrow, (-60,), 1080, 610, 1), (pot, (52, True, 0xc8643c, 5), 230, 210, 1), (pot, (40, True, 0xc8643c, 4), 350, 190, 1), (gnome, (), 640, 270, 1), (can, (), 690, 90, 1), (trowel, (-20,), 900, 760, 1), (pot, (30, False), 640, 540, 1), (ball, (0x58b0e8, 34), 1150, 230, 1), (pot, (46, True, 0x8a5ab8, 6), 830, 420, 1),
                (gnome, (), 1080, 750, 1)],
         spots=[(WET, 1270, 300, 28, 46), (WET, 420, 890, 48, 24), (JAM, 310, 530, 20, 26), (BOOST, 330, 98, 0, 0), (BOOST, 830, 892, 0, 0), (JUMP, 545, 290, 0, 0), (JUMP, 980, 535, 0, 0), (BOOST, 1088, 270, 0, 0)],
         parcels=[(110, 730), (250, 410), (130, 170), (700, 450), (650, 760), (1240, 130), (1230, 640)], moves=[(SNAIL, 300, 660, 240, 540, 1800, 12), (SNAIL, 1330, 480, 1160, 500, 2100, 12), (MOUSE, 1020, 960, 1040, 820, 330, 12), (PAW, 760, 1040, 640, 890, 600, 34)]),
]


def spline(pts):                                            # closed, a point every STEP dots
    n, fine = len(pts), []
    P = np.array(pts, float)
    for i in range(n):
        a, b, c, d = P[i - 1], P[i], P[(i + 1) % n], P[(i + 2) % n]
        # centripetal: no loops where the points come close together
        t1 = math.dist(a, b) ** .5
        t2 = t1 + math.dist(b, c) ** .5
        t3 = t2 + math.dist(c, d) ** .5
        for k in range(60):
            t = t1 + (t2 - t1) * k / 60
            A1, A2, A3 = (a * (t1 - t) + b * t) / t1, (b * (t2 - t) + c * (t - t1)) / (t2 - t1), (c * (t3 - t) + d * (t - t2)) / (t3 - t2)
            B1, B2 = (A1 * (t2 - t) + A2 * t) / t2, (A2 * (t3 - t) + A3 * (t - t1)) / (t3 - t1)
            fine.append((B1 * (t2 - t) + B2 * (t - t1)) / (t2 - t1))
    fine = np.array(fine + [fine[0]])
    at = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(fine, axis=0).T))])
    m = int(at[-1] / STEP)
    s = np.arange(m) * at[-1] / m
    p = np.stack([np.interp(s, at, fine[:, 0]), np.interp(s, at, fine[:, 1])], 1)
    d = np.roll(p, -1, 0) - np.roll(p, 1, 0)
    return p, d / np.hypot(d[:, 0], d[:, 1])[:, None]


class World:
    def __init__(self, t):
        self.t = t
        self.w, self.h = t["size"]
        self.p, self.d = spline(t["way"])
        self.g = np.zeros((self.h, self.w, 3), np.uint8)
        self.s = np.full((self.h, self.w), OFF, np.uint8)
        self.rng = np.random.default_rng(t["seed"])

    def strip(self, r):                                     # everywhere within r dots of the middle of the way
        im = Image.new("L", (self.w, self.h))
        d = ImageDraw.Draw(im)
        n = len(self.p)
        for i in range(n):
            a, b = self.p[i], self.p[(i + 1) % n]
            for k in (0, .5):
                x, y = a + (b - a) * k
                d.ellipse([x - r, y - r, x + r, y + r], fill=255)
        return np.asarray(im) > 0

    def drawn(self, draw):
        im = Image.new("L", (self.w, self.h))
        draw(ImageDraw.Draw(im))
        return np.asarray(im) > 0

    def dark(self, m, k):
        self.g[m] = (self.g[m] * k).astype(np.uint8)

    def shift(self, m, dx, dy):
        o = np.zeros_like(m)
        o[max(dy, 0):, max(dx, 0):] = m[:self.h - max(dy, 0), :self.w - max(dx, 0)]
        return o

    def put(self, pen, x, y, tall, kind=None):              # with its shadow; kind: what its dots are to drive on
        a = pen.a
        m = np.zeros((self.h, self.w), bool)
        x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + pen.w, self.w), min(y + pen.h, self.h)
        cut = a[y0 - y:y1 - y, x0 - x:x1 - x]
        see = cut[:, :, 3] > 0
        m[y0:y1, x0:x1] = see
        if tall:
            sh = m.copy()
            for k in range(1, tall + 1):
                sh |= self.shift(m, k, k)
            self.dark(sh & ~m, .62)
        self.g[y0:y1, x0:x1][see] = cut[:, :, :3][see]
        if kind is not None:
            self.s[m] = kind

    # ---- the ground of each place ----
    def ground(self):
        w, h, seed, place = self.w, self.h, self.t["seed"], self.t["place"]
        yy, xx = np.mgrid[:h, :w]
        if place in (KITCHEN, DESK):
            # far below: the lino, or the rug, out of focus
            q = ((xx // 52 + yy // 52) & 1) * .5 + noise(h, w, 40, seed) * .4
            self.g[:] = tones(q, (0x1c2434, 0x243044, 0x303e54, 0x3c4c62) if place == KITCHEN else (0x241828, 0x302034, 0x3c2840, 0x48324a))
            self.s[:] = VOID
            table = self.drawn(lambda d: [d.rounded_rectangle([x, y, x + a, y + b], 26, fill=255) for _, (x, y, a, b) in self.t["land"]])
            for k in range(0, 34, 2):
                self.dark(self.shift(table, k, k + 14) & ~table, .985)
            self.dark(self.shift(table, 18, 30) & ~table, .6)
            for k in range(12):
                m = self.shift(table, 0, k + 1) & ~table
                self.g[m & ~(self.shift(table, 0, k))] = rgb((0x8a5430, 0x5c3418)[k > 3] if place == KITCHEN else (0x5c3424, 0x3a2018)[k > 3])
            if place == KITCHEN:
                plank = yy // 44
                grain = noise(h, w // 6, 5, seed + 1).repeat(7, 1)[:h, :w] * .55 + noise(h, w, 90, seed + 2) * .3 + (plank * 37 % 11) / 11 * .3
                c = tones(grain, (0xa8703c, 0xb87e46, 0xc68c50, 0xd29a5c, 0xdca868))
                c[(yy % 44 == 43)] = rgb(0x7c4c26)
                c[(yy % 44 == 0)] = rgb(0xe4b478)
                j = (xx + plank * 211) % 330 == 0
                c[j] = rgb(0x7c4c26)
            else:
                c = tones(noise(h, w, 6, seed + 1) * .5 + noise(h, w, 120, seed + 2) * .5, (0x1c5440, 0x20604a, 0x266c54, 0x2c765c))
                edge = self.drawn(lambda d: [d.rounded_rectangle([x + 22, y + 22, x + a - 22, y + b - 22], 12, fill=255) for _, (x, y, a, b) in self.t["land"]])
                wood = tones(noise(h, w, 7, seed + 3) * .6 + noise(h, w, 60, seed + 4) * .4, (0x5c3020, 0x6c3a26, 0x7c4630, 0x8a523a))
                c[~edge] = wood[~edge]
                line = edge & ~self.drawn(lambda d: [d.rounded_rectangle([x + 26, y + 26, x + a - 26, y + b - 26], 10, fill=255) for _, (x, y, a, b) in self.t["land"]])
                c[line] = rgb(0xd8b058)
            self.g[table] = c[table]
            self.s[table] = OFF
            rim = table & ~self.shift(table, 0, 2)
            self.g[rim] = rgb(0xf0c890 if place == KITCHEN else 0xa87050)
        elif place == BEDROOM:
            f = noise(h, w, 3, seed) * .45 + noise(h, w, 70, seed + 1) * .55
            self.g[:] = tones(f, (0x3a4a86, 0x445696, 0x4e62a6, 0x586eb2))
            u, v = (xx + 40) % 120 - 60, (yy + 40) % 120 - 60
            star = (np.abs(u) + np.abs(v) < 13) | ((np.abs(u) < 3) & (np.abs(v) < 22)) | ((np.abs(v) < 3) & (np.abs(u) < 22))
            self.g[star] = tones(f, (0x6a80c0, 0x7a92d0, 0x8aa2dc))[star]
            self.s[:] = ROUGH
            b = (xx < 26) | (yy < 26) | (xx >= w - 26) | (yy >= h - 26)        # the skirting board itself
            self.g[b] = tones(noise(h, w, 50, seed + 3), (0xd8d0c0, 0xe4dccc, 0xf0eadc))[b]
            for k, c in ((25, 0x8a8474), (24, 0xb8b0a0), (18, 0xb8b0a0), (17, 0xfffcf4), (4, 0xb8b0a0)):
                r = np.minimum(np.minimum(xx, yy), np.minimum(w - 1 - xx, h - 1 - yy)) == k
                self.g[r] = rgb(c)
            self.dark((((xx >= 26) & (xx < 34)) | ((yy >= 26) & (yy < 36))) & ~b, .75)
            self.s[b] = WALL
        else:
            f = noise(h, w, 4, seed) * .5 + noise(h, w, 80, seed + 1) * .5
            self.g[:] = tones(f, (0x2c6c34, 0x347a38, 0x3e8a3e, 0x4c9a46, 0x5ca850))
            self.s[:] = ROUGH
            for _ in range(1500):                           # blades, and a daisy here and there
                x, y = int(self.rng.integers(3, w - 3)), int(self.rng.integers(6, h - 3))
                self.g[y - 4:y, x] = rgb(0x74bc5c)
                self.g[y - 2:y + 1, x + 1] = rgb(0x24582c)
            for _ in range(150):
                x, y = int(self.rng.integers(4, w - 4)), int(self.rng.integers(4, h - 4))
                self.g[y - 1:y + 2, x], self.g[y, x - 1:x + 2] = rgb(0xffffff), rgb(0xffffff)
                self.g[y, x] = rgb(0xf8d040)
            b = (xx < 18) | (yy < 18) | (xx >= w - 18) | (yy >= h - 18)        # a brick edge
            row = np.where((yy < 18) | (yy >= h - 18), xx, yy)
            c = tones(noise(h, w, 9, seed + 5), (0x8a4430, 0xa45238, 0xb86444))
            c[row % 30 < 2] = rgb(0xb8a890)
            self.g[b] = c[b]
            self.dark(((xx == 17) | (yy == 17) | (xx == w - 18) | (yy == h - 18)), .6)
            self.s[b] = WALL
            for _, (x, y, a, b) in self.t["land"]:          # a pond, with stones round it
                self.g[self.drawn(lambda d: d.ellipse([x - a - 7, y - b - 7, x + a + 7, y + b + 7], fill=255))] = rgb(0x7a5c38)
                m = self.drawn(lambda d: d.ellipse([x - a, y - b, x + a, y + b], fill=255))
                self.g[m] = tones(noise(h, w, 22, seed + 7), (0x1c5080, 0x24649a, 0x2c78b0, 0x4c98c8))[m]
                self.s[m] = VOID
                for k in range(26):
                    q = k * math.tau / 26
                    s = Pen(26, 20)
                    e = (0x98a0a8, 0xb0a898, 0x8a94a4)[k % 3]
                    s.ball(cv(e, 0, .45), 13, 11, 12, 8.5), s.ball(e, 12.5, 9.5, 11, 7.5), s.ball(cv(e, 0xffffff, .35), 10, 7, 5, 2.6)
                    self.put(s, int(x + (a + 3) * math.cos(q)) - 13, int(y + (b + 3) * math.sin(q)) - 10, 2, OFF)
                for k in range(5):
                    q = k * 1.9
                    lx, ly = x + a * .55 * math.cos(q), y + b * .55 * math.sin(q)
                    s = Pen(30, 24)
                    s.ball(0x1c5c34, 15, 13, 14, 10), s.ball(0x4ca850, 15, 11.5, 13, 9), s.poly(0x2c78b0, [(15, 12), (30, 4), (30, 14)])
                    if k % 2:
                        for j in range(6):
                            s.ball(0xf8b8d8, 13 + 5 * math.cos(j * 1.047), 11 + 4 * math.sin(j * 1.047), 3)
                        s.ball(0xf8e070, 13, 11, 2.4)
                    self.put(s, int(lx) - 15, int(ly) - 12, 0)

    def road(self):
        w, h, seed, place, half = self.w, self.h, self.t["seed"], self.t["place"], self.t["half"]
        over = self.s != VOID if place != GARDEN else np.ones((h, w), bool)
        for kind, x, y, n in self.t.get("bridges", ()):
            r = ruler(n, 90 if kind == "rulerv" else 0)
            self.put(r, x, y, 0, ROAD)
        r, e, l = self.strip(half) & over, self.strip(half + 3) & over, self.strip(half - 3) & over
        solid = self.s == WALL
        r, e = r & ~solid, e & ~solid
        bridge = np.zeros((h, w), bool)
        for kind, x, y, n in self.t.get("bridges", ()):
            a, b = (n, 62) if kind == "ruler" else (62, n)
            bridge[y:y + b, x:x + a] = True
        if self.t["land"] and place in (KITCHEN, DESK):     # a bridge is one only where there is no table under it
            t = self.drawn(lambda d: [d.rounded_rectangle([x + 14, y + 14, x + a - 14, y + b - 14], 14, fill=255) for _, (x, y, a, b) in self.t["land"]])
            bridge &= ~t
        paint = r & ~bridge
        yy, xx = np.mgrid[:h, :w]
        if place == KITCHEN:                                # a runner of checked cloth
            c = tones(noise(h, w, 5, seed + 8) * .6 + .2, (0xf0e8d8, 0xf6f0e2, 0xfcf8ee))
            a, b = (xx // 12) & 1, (yy // 12) & 1
            c[(a ^ b) > 0] = tones(noise(h, w, 5, seed + 8), (0xd8dce8, 0xc8d4ec, 0xd0dcf2))[(a ^ b) > 0]
            c[(a & b) > 0] = tones(noise(h, w, 5, seed + 8), (0x8cacdc, 0x98b6e2, 0xa4c0e8))[(a & b) > 0]
            self.g[e & ~bridge], hem = rgb(0x7c4c26), 0x5c84c8
        elif place == DESK:                                 # paper, ruled
            c = tones(noise(h, w, 30, seed + 8), (0xece6d4, 0xf4eedc, 0xf8f4e6))
            c[yy % 16 == 0] = rgb(0xb4cce0)
            c[xx % 200 == 60] = rgb(0xe8a0a0)
            self.g[e & ~bridge], hem = rgb(0x123c2e), 0x48506c
        elif place == BEDROOM:                              # a play mat's road
            c = tones(noise(h, w, 4, seed + 8) * .8, (0x5c5c6a, 0x646472, 0x6c6c7a, 0x747482))
            self.g[e], hem = rgb(0xf0f0f4), 0xd8d8e4
        else:                                               # crazy paving
            m = 5200 * w * h // (1340 * 960)
            P = np.stack([self.rng.integers(0, w, m), self.rng.integers(0, h, m)], 1).astype(float)
            c = self.stones(P, seed)
            self.g[e], hem = rgb(0x6a5c44), None
        self.g[paint] = c[paint]
        if hem is not None:
            m = paint & ~l
            self.g[m] = rgb(hem)
        self.s[r] = ROAD
        self.s[bridge] = ROAD
        n = len(self.p)
        if place in (DESK, BEDROOM):                        # a line of dashes down the middle
            m = self.drawn(lambda d: [d.line([tuple(self.p[i]), tuple(self.p[(i + 2) % n])], fill=255, width=3) for i in range(4, n - 3, 5)])
            self.g[m & paint] = rgb(0x6c86c8 if place == DESK else 0xf8f8fc)

    def stones(self, P, seed):                              # each dot belongs to its nearest point; the seams between show
        w, h, C = self.w, self.h, 32
        near = np.full((h, w), 1e9)
        second = near.copy()
        who = np.zeros((h, w), int)
        for i, (x, y) in enumerate(P):
            x0, x1, y0, y1 = max(int(x) - C, 0), min(int(x) + C, w), max(int(y) - C, 0), min(int(y) + C, h)
            yy, xx = np.mgrid[y0:y1, x0:x1]
            d = np.hypot(xx - x, yy - y)
            n, s, k = near[y0:y1, x0:x1], second[y0:y1, x0:x1], who[y0:y1, x0:x1]
            closer = d < n
            s[:] = np.where(closer, n, np.minimum(s, d))
            n[closer], k[closer] = d[closer], i
        shade = np.random.default_rng(seed).random(len(P))[who] * .7 + noise(h, w, 4, seed) * .3
        c = tones(shade, (0xa09484, 0xb0a492, 0xbcb2a2, 0xc8beae, 0xb8a08c, 0xd4ccbe))
        c[second - near < 2.4] = rgb(0x74684e)
        light = (second - near >= 2.4) & ~(self.shift(second - near >= 2.4, 1, 1))
        c[light] = rgb(0xe4dccc)
        return c

    def kerbs(self):                                        # what marks the edge, all the way round
        half, place, n = self.t["half"], self.t["place"], len(self.p)
        every = {KITCHEN: 3, DESK: 4, BEDROOM: 3, GARDEN: 3}[place]
        road = self.strip(half - 4)
        for side in (-1, 1):
            for i in range(0, n - 1, every):
                x, y = self.p[i] + side * (half + 4) * np.array([-self.d[i][1], self.d[i][0]])
                x, y = int(x), int(y)
                if not (12 < x < self.w - 12 and 12 < y < self.h - 12) or road[y, x] or self.s[y, x] not in (OFF, ROUGH, ROAD):
                    continue
                if any(kx - 4 < x < kx + (n2 if k == "ruler" else 62) + 4 and ky - 4 < y < ky + (62 if k == "ruler" else n2) + 4 for k, kx, ky, n2 in self.t.get("bridges", ())):
                    continue
                k = i // every
                s = Pen(14, 14)
                if place == KITCHEN:                        # hoops
                    c = (0xe85848, 0xf0b030, 0x58b058, 0xe88838)[k % 4]
                    s.ball(cv(c, 0, .4), 7, 7.6, 5.6), s.ball(c, 7, 7, 5), s.ball(cv(c, 0xffffff, .45), 5.6, 5.4, 2), s.ball(0x8a5830, 7, 7, 1.8)
                elif place == DESK:                         # paper clips, end to end
                    a = math.atan2(self.d[i][1], self.d[i][0])
                    u, v = math.cos(a), math.sin(a)
                    s.line(0x5c6478, [(7 - 6 * u, 7 - 6 * v), (7 + 6 * u, 7 + 6 * v)], 5), s.line((0xe8ecf6, 0xf0c848, 0xe87878)[k % 3], [(7 - 5 * u, 7 - 5 * v), (7 + 5 * u, 7 + 5 * v)], 3), s.line(0x5c6478, [(7 - 4 * u, 7 - 4 * v), (7 + 4 * u, 7 + 4 * v)], 1)
                elif place == BEDROOM:                      # bricks
                    c = (0xe04038, 0xf8f8f8)[k & 1]
                    s.box(cv(c, 0, .5), 1, 1, 12, 12), s.box(c, 2, 2, 10, 8), s.ball(cv(c, 0xffffff if k & 1 == 0 else 0, .25), 7, 6, 3)
                else:                                       # pebbles
                    c = (0xd8d4cc, 0xb8a894, 0xa4acb4, 0xe4d4bc)[(k * 7 + side) % 4]
                    s.ball(cv(c, 0, .5), 7, 7.8, 6, 5), s.ball(c, 7, 7, 5.4, 4.4), s.ball(cv(c, 0xffffff, .6), 5.4, 5.6, 1.8, 1.2)
                self.put(s, x - 7, y - 7, 2)

    def spots(self):
        for kind, x, y, a, b in self.t["spots"]:
            i = int(np.argmin(np.hypot(*(self.p - (x, y)).T)))
            if kind in (BOOST, JUMP):                       # they sit across the way, wherever that turns out to be
                (x, y), (u, v), half = self.p[i], self.d[i], self.t["half"] - 5
                L = 13 if kind == BOOST else 11
                quad = lambda f0, f1, g0, g1: [(x + u * f - v * g, y + v * f + u * g) for f, g in ((f0, g0), (f1, g0), (f1, g1), (f0, g1))]
                m = self.drawn(lambda d: d.polygon(quad(-L, L, -half, half), fill=255)) & (self.s == ROAD)
                self.s[m] = kind
                if kind == BOOST:
                    self.g[m] = rgb(0x2c3468)
                    for k in range(-2, 3):
                        g = k * half / 2.5
                        for f, c in ((-6, 0xf87828), (2, 0xffc838)):
                            q = self.drawn(lambda d: d.polygon([(x + u * (f + p) - v * (g + s), y + v * (f + p) + u * (g + s)) for p, s in ((-4, -5), (3, 0), (-4, 5), (0, 5), (8, 0), (0, -5))], fill=255))
                            self.g[q & m] = rgb(c)
                else:                                       # a wedge: darker at the foot, a bright lip
                    lip = self.shift(m, 5, 6) & ~m
                    self.dark(lip, .6)
                    for k in range(6):
                        c = (0x9a5c2c, 0xac6a34, 0xbe7a3e, 0xd08a48, 0xe09c56, 0xf0b068)[k]
                        q = self.drawn(lambda d: d.polygon(quad(-L + 2 * L * k / 6, L, -half, half), fill=255))
                        self.g[q & m] = rgb(c)
                    q = self.drawn(lambda d: d.polygon(quad(L - 3, L, -half, half), fill=255))
                    self.g[q & m] = rgb(0xffe8b0)
                continue
            # a splash with a wavy edge
            q = [(x + (a * (1 + .16 * math.sin(3 * t + x) + .1 * math.sin(7 * t + y))) * math.cos(t), y + (b * (1 + .16 * math.sin(3 * t + x) + .1 * math.sin(7 * t + y))) * math.sin(t)) for t in (k * math.tau / 70 for k in range(70))]
            m = self.drawn(lambda d: d.polygon(q, fill=255)) & (self.s != WALL) & (self.s != VOID)
            inner = self.drawn(lambda d: d.polygon([(x + (px - x) * .82, y + (py - y) * .78) for px, py in q], fill=255)) & m
            shine = self.drawn(lambda d: [d.ellipse([x - a * .55, y - b * .6, x - a * .05, y - b * .3], fill=255), d.ellipse([x + a * .2, y - b * .1, x + a * .4, y + b * .06], fill=255)]) & m
            place = self.t["place"]
            c = {JAM: (0x7a1434, 0xb8244c, 0xf0688c), WET: (0x4a7ca0, 0x68a0c4, 0xc8e8f8),
                 SLICK: {KITCHEN: (0xb8c0d8, 0xf4f6fc, 0xffffff), DESK: (0x141c50, 0x24348c, 0x6c84e0), BEDROOM: (0xc87828, 0xf0a038, 0xffe0a0)}.get(place, (0x4a7ca0, 0x68a0c4, 0xc8e8f8))}[kind]
            if kind == JAM and place == GARDEN:
                c = (0x3c2818, 0x5c4028, 0x7c5c3c)
            elif kind == JAM and place == DESK:
                c = (0x8a8a94, 0xe4e4ec, 0xffffff)          # paste
            elif kind == JAM and place == BEDROOM:
                c = (0x2c8a4c, 0x58c870, 0xb8f8c0)          # slime
            self.g[m], self.g[inner], self.g[shine] = rgb(c[0]), rgb(c[1]), rgb(c[2])
            self.s[m] = kind
            for k in range(5):
                t = k * 2.1 + x
                dx, dy = int(x + a * 1.35 * math.cos(t)), int(y + b * 1.5 * math.sin(t))
                self.g[max(dy - 1, 0):dy + 2, max(dx - 1, 0):dx + 2] = rgb(c[1])

    def start(self):
        (x, y), (u, v), half = self.p[0], self.d[0], self.t["half"] - 3
        for i in range(-half, half, 5):
            for k in range(3):
                q = [(x + u * f - v * g, y + v * f + u * g) for f, g in ((k * 5, i), (k * 5 + 5, i), (k * 5 + 5, i + 5), (k * 5, i + 5))]
                self.g[self.drawn(lambda d: d.polygon(q, fill=255)) & (self.s == ROAD)] = rgb((0x16161e, 0xfafafa)[(i // 5 + k) & 1])
        for k in range(6):
            i, side = -(3 + 3 * k), -1 if k & 1 else 1
            (x, y), (u, v) = self.p[i], self.d[i]
            x, y = x - v * side * 13, y + u * side * 13
            for a, b in (((12, -8), (12, 8)), ((12, -8), (4, -8)), ((12, 8), (4, 8))):
                self.g[self.drawn(lambda d: d.line([(x + u * f - v * g, y + v * f + u * g) for f, g in (a, b)], fill=255, width=2)) & (self.s == ROAD)] = rgb(0xffffff if self.t["place"] == BEDROOM else 0x2c3040)

    def light(self):                                        # a soft pool of it, or the evening
        yy, xx = np.mgrid[:self.h, :self.w]
        n = noise(self.h, self.w, 160, self.t["seed"] + 9)
        dither = np.tile(BAYER, (self.h // 4 + 1, self.w // 4 + 1))[:self.h, :self.w]
        self.dark((n < .36) & (n + dither * .06 < .36), .93)

    def paint(self):
        self.ground()
        self.road()
        self.kerbs()
        self.spots()
        self.start()
        self.light()
        keep_off = self.strip(self.t["half"] - 2)
        self.clash = []
        for fn, args, x, y, solid in self.t["props"]:
            if not solid:
                continue
            p = fn(*args)
            m = np.zeros((self.h, self.w), bool)
            m[y:y + p.h, x:x + p.w] = p.a[:min(p.h, self.h - y), :min(p.w, self.w - x), 3] > 0
            if (m & keep_off).sum() > 40:
                self.clash.append((fn.__name__, x, y, int((m & keep_off).sum())))
            self.put(p, x, y, {"pencil": 5, "crayon": 6, "cutlery": 4, "book": 7, "trowel": 5}.get(fn.__name__, 9), WALL)
        return self

    def blob(self):
        im = Image.fromarray(self.g).quantize(250, Image.MEDIANCUT, dither=0) if len(np.unique(self.g.reshape(-1, 3), axis=0)) > 250 else Image.fromarray(self.g).convert("P", palette=Image.ADAPTIVE, colors=250)
        pal = (im.getpalette() + [0] * 768)[:768]
        px = np.asarray(im)
        t = self.t
        # the way round: x, y, and which way it goes (of 256)
        way = b"".join(struct.pack(">hhhh", round(x), round(y), round(u * 256), round(v * 256)) for (x, y), (u, v) in zip(self.p, self.d))
        moves = b"".join(struct.pack(">hhhhhhh", *m) for m in t["moves"])
        at = []
        for x, y in t["parcels"]:                           # on the road, whatever the list says
            q = self.p[int(np.argmin(np.hypot(*(self.p - (x, y)).T)))]
            f = min(1, (t["half"] - 14) / max(math.dist(q, (x, y)), 1))
            at.append((round(q[0] + (x - q[0]) * f), round(q[1] + (y - q[1]) * f)))
        parcels = b"".join(struct.pack(">hh", *q) for q in at)
        z = zlib.compress(px.tobytes() + self.s.tobytes(), 9)
        head = struct.pack(">hhhhhhhh", self.w, self.h, t["place"], t["half"], len(self.p), len(t["moves"]), len(t["parcels"]), 0) + struct.pack(">I", len(z)) + t["name"].encode().ljust(20, b"\0")
        return head + bytes(pal) + way + moves + parcels + z


def one(job):
    how, d, i = job
    w = World(TRACKS[i]).paint()
    if w.clash:
        print("%d %s: in the way: %s" % (i + 1, TRACKS[i]["name"], w.clash))
    if how == "look":
        Image.fromarray(w.g).save("%s/%d.png" % (d, i + 1))
    b = w.blob()
    if how == "make":
        open("%s/track%d.bin" % (d, i + 1), "wb").write(b)
        Image.fromarray(w.g).resize((152, 108), Image.BOX).quantize(60, dither=0).convert("RGB").save("%s/small%d.png" % (d, i + 1))
    return "%d %-16s %5d dots round, %4d KB" % (i + 1, TRACKS[i]["name"], len(w.p) * STEP, len(b) // 1024)


def make(d, which=None, how="make"):
    from multiprocessing import Pool
    os.makedirs(d, exist_ok=True)
    with Pool(4) as p:
        for line in p.imap(one, [(how, d, i) for i in (range(len(TRACKS)) if which is None else [which])]):
            print(line)


if __name__ == "__main__":
    look = sys.argv[1] == "--look"
    a = sys.argv[2 if look else 1:]
    make(a[0], int(a[1]) - 1 if len(a) > 1 else None, "look" if look else "make")
