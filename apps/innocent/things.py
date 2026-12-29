"""What stands on the shelves until he comes by, and who has to sweep it up
(original). Each thing: a picture that stands on its last row, the colours of
its bits, how much it is missed, how loud it is."""
import math
import sys

from scene import Scene

INK = 0x181020


def thing(w, h, draw):
    p = Scene(w + 2, h + 2, True)
    draw(p)
    p.outline(INK)
    return p


def vase(p):
    c = 0x3a74c4
    p.oval(1, 7, 16, 17, c), p.box(6, 3, 6, 6, c), p.box(4, 1, 10, 3, 0xeef4fc), p.box(5, 23, 8, 3, c, -1)
    p.lit(3, 10, 2, 9, 2), p.lit(13, 9, 4, 15, -1.6), p.box(3, 14, 12, 1, 0xeef4fc), p.box(2, 17, 14, 1, 0xeef4fc)
    for x in (4, 8, 12):
        p.dot(0xeef4fc, (x, 15), (x + 1, 16))


def clock(p):
    w = 0x8c5030
    p.poly([(1, 24), (1, 11), (5, 4), (11, 1), (17, 4), (21, 11), (21, 24)], w), p.box(0, 24, 23, 3, w, .8)
    p.lit(1, 11, 1, 13, 1), p.lit(19, 8, 3, 16, -1.4), p.oval(4, 7, 15, 15, 0xd8a43c), p.oval(5, 8, 13, 13, 0xfdf8e4)
    p.line([(11, 14), (11, 10)], INK), p.line([(11, 14), (15, 14)], INK), p.dot(INK, (11, 9), (17, 14), (5, 14), (11, 20))


def plant(p):
    g = 0x3f9a4c
    for a, b, s in ((2, 12, 0), (6, 4, 1), (12, 1, 0), (17, 6, -1), (21, 13, 0), (4, 18, -1.5), (19, 19, -1.5)):
        p.line([(12, 25), ((a + 12) // 2, b + 4), (a, b)], g, s, 3)
        p.oval(a - 2, b - 1, 6, 5, g, s + .5)
    p.poly([(5, 25), (19, 25), (17, 36), (7, 36)], 0xc86438), p.box(4, 23, 17, 4, 0xc86438, .8), p.lit(4, 26, 17, 1, -2), p.lit(15, 27, 4, 9, -1.6)


def mug(p):
    c = 0xe0584c
    p.oval(9, 3, 7, 8, c, -1), p.oval(11, 5, 3, 4, INK)
    p.box(1, 1, 11, 12, c), p.lit(1, 1, 11, 1, 1.6), p.lit(2, 2, 2, 10, 1), p.lit(10, 2, 2, 11, -1.5), p.lit(1, 12, 11, 1, -1.5)
    p.dot(0xfff4e8, (5, 6), (7, 6), (4, 7), (5, 7), (6, 7), (7, 7), (8, 7), (5, 8), (6, 8), (7, 8), (6, 9))


def photo(p):
    p.panel(1, 1, 16, 20, 0xd8a43c, 0), p.box(3, 3, 12, 16, 0x8cc4e8), p.box(3, 13, 12, 6, 0x58a060)
    p.oval(6, 7, 6, 6, 0xf0c8a0), p.box(5, 13, 8, 6, 0xc04858), p.box(6, 6, 6, 2, 0x5a3820), p.dot(INK, (7, 10), (10, 10))


def globe(p):                                   # snow in it
    p.box(3, 17, 13, 5, 0x7a4430), p.lit(3, 17, 13, 1, 1.4), p.box(6, 19, 7, 2, 0xd8a43c)
    p.oval(1, 1, 17, 17, 0x9cd4f0), p.oval(3, 11, 13, 6, 0xf8fcff), p.poly([(9, 4), (5, 12), (13, 12)], 0x2f8a50), p.box(9, 12, 1, 2, 0x7a4430)
    p.dot(0xffffff, (5, 5), (13, 6), (14, 9), (4, 9), (8, 3), (3, 7), (4, 6))


def trophy(p):
    c = 0xf0b838
    p.oval(0, 3, 7, 8, c, -1), p.oval(2, 5, 3, 4, INK), p.oval(14, 3, 7, 8, c, -1), p.oval(16, 5, 3, 4, INK)
    p.box(4, 1, 13, 8, c), p.oval(4, 3, 13, 12, c), p.box(9, 14, 3, 5, c, -1), p.box(6, 19, 9, 2, c, .6), p.box(4, 21, 13, 5, 0x5a3424), p.lit(4, 21, 13, 1, 1.2)
    p.lit(4, 1, 13, 1, 2), p.lit(6, 3, 2, 8, 2), p.lit(14, 2, 3, 10, -1.4), p.box(8, 23, 5, 1, 0xf0e2c4), p.dot(0xfffbe0, (10, 6), (10, 7), (9, 8), (11, 8))


def lamp(p):
    p.poly([(7, 1), (21, 1), (28, 18), (0, 18)], 0xf4d48c, .4), p.lit(0, 16, 29, 2, -1)
    p.poly([(7, 1), (10, 1), (5, 18), (0, 18)], 0xf4d48c, 1.8), p.poly([(19, 1), (21, 1), (28, 18), (24, 18)], 0xf4d48c, -.8)
    p.box(13, 18, 3, 4, 0xd8a43c), p.oval(7, 21, 15, 16, 0x3c8c84), p.lit(9, 24, 2, 8, 2), p.lit(18, 23, 4, 14, -1.4), p.box(8, 36, 13, 3, 0xd8a43c, -.4)


def candle(p):
    for x, y in ((1, 7), (8, 2), (15, 7)):
        p.box(x + 1, y + 3, 3, 9, 0xf8f0dc), p.lit(x + 3, y + 3, 1, 9, -1.4), p.box(x, y + 12, 5, 2, 0xd8a43c, .6), p.dot(0x50404c, (x + 2, y + 2))
    p.line([(3, 21), (3, 24), (10, 26), (17, 24), (17, 21)], 0xd8a43c, 0, 2), p.box(9, 16, 3, 15, 0xd8a43c, .3), p.box(5, 31, 11, 2, 0xd8a43c, -.4)


def dog(p):                                     # a china one: these always come in pairs
    c = 0xf6f0e8
    p.oval(3, 11, 13, 16, c), p.oval(3, 2, 13, 12, c), p.box(4, 24, 13, 4, c, -.6), p.oval(1, 4, 5, 10, 0xc87038), p.oval(13, 4, 5, 10, 0xc87038)
    p.dot(INK, (7, 7), (11, 7), (9, 10), (8, 10), (10, 10), (9, 11)), p.box(6, 14, 7, 2, 0xd8a43c), p.dot(0xfff0b0, (9, 16)), p.lit(13, 14, 3, 12, -1.2)


def teapot(p):
    c = 0xf0ece4
    p.line([(20, 13), (25, 9), (27, 5)], c, -.4, 3), p.oval(0, 7, 9, 11, c, -1), p.oval(2, 9, 5, 7, INK), p.oval(5, 5, 17, 15, c), p.box(9, 19, 9, 2, c, -1.4)
    p.oval(9, 3, 9, 4, c, 1), p.oval(12, 0, 4, 4, 0xd05070), p.lit(8, 8, 2, 7, 1.4), p.lit(18, 7, 4, 12, -1.4)
    p.oval(10, 9, 6, 6, 0xd05070), p.dot(0xf8d070, (12, 11), (13, 12)), p.oval(8, 13, 4, 3, 0x58a060), p.oval(15, 13, 4, 3, 0x58a060)


def jar(p, c=0xd87838, lid=0xc03c40):
    p.box(1, 4, 13, 15, c), p.lit(1, 4, 13, 2, 2.4), p.box(2, 1, 11, 4, lid), p.lit(2, 1, 11, 1, 1.4), p.lit(2, 4, 2, 14, 1.5), p.lit(12, 5, 2, 14, -1.4), p.box(3, 9, 9, 6, 0xfdf6e0), p.box(4, 11, 7, 1, INK, 2), p.box(4, 13, 5, 1, INK, 2)


def radio(p):
    c = 0xb84a3c
    p.line([(5, 6), (17, 0)], 0xb8b8c8, 0), p.round(0, 6, 28, 18, 3, c), p.lit(3, 6, 22, 1, 1.6), p.lit(1, 21, 26, 2, -1.6)
    p.oval(3, 9, 12, 12, 0xe8d8b8), p.oval(5, 11, 8, 8, 0x5a4038), p.box(17, 9, 9, 4, 0xfdf6d8), p.dot(0xe03030, (20, 9), (20, 10), (20, 11), (20, 12)), p.oval(17, 15, 4, 4, 0xe8d8b8), p.oval(22, 15, 4, 4, 0xe8d8b8)


def plate(p):
    p.oval(1, 1, 21, 21, 0xf4f4fc), p.oval(3, 3, 17, 17, 0x5a88cc), p.oval(4, 4, 15, 15, 0xf4f4fc), p.oval(8, 8, 7, 7, 0x5a88cc, .6), p.lit(5, 4, 8, 2, 1), p.box(8, 21, 7, 2, 0x7a4430)


def glass(p):
    p.poly([(1, 1), (12, 1), (11, 14), (2, 14)], 0xb8e0f0), p.box(2, 6, 10, 7, 0x7cc0e8), p.lit(2, 2, 2, 11, 2), p.lit(10, 2, 2, 12, -1), p.lit(1, 1, 12, 1, 2)


def bottle(p):
    c = 0x2f7a4c
    p.box(4, 1, 4, 9, c), p.round(1, 9, 10, 20, 3, c), p.lit(2, 11, 2, 16, 2), p.lit(8, 10, 3, 18, -1.4), p.box(4, 0, 4, 3, 0xa07040), p.box(1, 15, 10, 8, 0xf4ead0), p.box(3, 17, 6, 1, 0xa03040), p.box(3, 20, 6, 1, INK, 2)


def pens(p):
    for x, y, c in ((2, 1, 0xf0c038), (5, 3, 0xd84848), (8, 0, 0x4878d0), (10, 4, 0x50a060)):
        p.box(x, y, 2, 11, c), p.dot(0xf8e8d0, (x, y), (x + 1, y))
    p.box(1, 9, 12, 12, 0x6a5a8c), p.lit(1, 9, 12, 1, 1.6), p.lit(2, 10, 2, 11, 1), p.lit(11, 10, 2, 11, -1.4)


def loo(p):
    p.oval(1, 1, 15, 6, 0xffffff), p.box(1, 4, 15, 10, 0xfafaff), p.oval(1, 10, 15, 6, 0xfafaff, -.6), p.oval(6, 2, 5, 3, 0xa07850, -1), p.lit(12, 5, 4, 10, -1), p.lit(1, 9, 15, 1, -.8)


def brush(p):
    p.line([(4, 12), (2, 1)], 0xe0486c, 0, 2), p.line([(8, 12), (11, 0)], 0x4090d8, 0, 2), p.box(1, 0, 4, 4, 0xffffff), p.box(9, 0, 4, 4, 0xffffff), p.box(1, 9, 11, 12, 0x68c8b8), p.lit(2, 10, 2, 11, 1.6), p.lit(10, 9, 2, 12, -1.4)


def duck(p):
    c = 0xf8d030
    p.oval(0, 8, 21, 12, c), p.oval(9, 0, 12, 12, c), p.poly([(0, 6), (5, 9), (2, 14)], c, .6), p.lit(2, 16, 18, 4, -1.2), p.oval(5, 10, 9, 6, c, -.8), p.box(19, 5, 5, 3, 0xf08030), p.oval(14, 3, 3, 3, INK), p.dot(0xffffff, (15, 3))


def shampoo(p, c=0xa060c8):
    p.round(1, 6, 12, 19, 2, c), p.box(4, 2, 6, 4, 0xf0f0f8), p.lit(2, 8, 2, 15, 1.8), p.lit(10, 7, 3, 18, -1.3), p.box(3, 12, 8, 7, 0xfdf6fc), p.box(4, 14, 6, 1, c, -1), p.box(4, 16, 4, 1, c, -1)


def scent(p):
    p.oval(5, 0, 6, 6, 0xf0b0c8), p.box(6, 5, 4, 3, 0xd8a43c), p.poly([(2, 8), (14, 8), (16, 18), (0, 18)], 0xf0a0b8), p.lit(3, 9, 2, 8, 2), p.lit(12, 9, 4, 9, -1.3), p.box(5, 12, 6, 3, 0xfdf6fc)


def bauble(p, c=0xe03848):
    p.box(5, 0, 4, 3, 0xd8a43c), p.oval(0, 2, 14, 14, c), p.oval(3, 4, 4, 4, c, 2.6), p.box(1, 9, 12, 1, 0xf8d870), p.lit(9, 6, 5, 10, -1.2)


def star(p):
    pts = [((9.5 if i % 2 == 0 else 4) * math.sin(i * math.pi / 5) + 10, 11 - (10 if i % 2 == 0 else 4) * math.cos(i * math.pi / 5)) for i in range(10)]
    p.poly(pts, 0xf8cc38, .5), p.poly([pts[0], pts[1], (10, 11), pts[9]], 0xf8cc38, 2), p.poly([pts[4], pts[5], (10, 11)], 0xf8cc38, -1)


def screen(p):                                  # a computer: a big old one
    p.round(0, 0, 38, 30, 2, 0xe8dcc4), p.sunk(4, 3, 30, 21, 0x20304c), p.box(5, 4, 28, 19, 0x3870b8, 0, .75), p.box(5, 4, 28, 3, 0xe8ecf4, 0, .75), p.box(9, 10, 14, 9, 0xf4f4fc, 0, .8), p.box(9, 10, 14, 2, 0x8890a8, 0, .8)
    p.lit(0, 27, 38, 3, -1), p.dot(0x50e070, (32, 26), glow=1), p.box(12, 30, 14, 3, 0xe8dcc4, -1.6), p.box(8, 33, 22, 3, 0xe8dcc4, -.4)


def cactus(p):
    p.round(5, 2, 8, 18, 3, 0x4ca860), p.round(1, 7, 4, 7, 1, 0x4ca860, -.6), p.box(3, 12, 4, 2, 0x4ca860, -.6), p.round(13, 5, 4, 7, 1, 0x4ca860, -.6), p.box(11, 10, 4, 2, 0x4ca860, -.6), p.lit(6, 4, 1, 14, 1.4), p.lit(11, 4, 2, 15, -1.2)
    p.dot(0xf8f8e0, (8, 6), (10, 9), (7, 12), (10, 15)), p.oval(6, 0, 6, 4, 0xf070a0), p.poly([(3, 19), (15, 19), (13, 27), (5, 27)], 0xd87040), p.lit(3, 19, 12, 1, 1.4)


def world(p):
    p.line([(18, 3), (21, 10), (18, 18), (11, 22)], 0xd8a43c, 0, 2), p.oval(1, 1, 19, 19, 0x4890d0), p.poly([(4, 5), (9, 3), (11, 7), (8, 11), (5, 10)], 0x60b060), p.poly([(12, 10), (17, 8), (18, 13), (13, 16)], 0x60b060)
    p.lit(4, 3, 4, 3, 1.4), p.lit(14, 11, 6, 9, -1.3), p.box(10, 21, 3, 4, 0xd8a43c, -.5), p.box(5, 25, 13, 3, 0x6b3f2c)


def crisps(p):                                  # ridge cut, cheese and onion: he heard that
    c = 0x2f9a5c
    p.poly([(2, 2), (20, 2), (19, 28), (3, 28)], c), p.box(1, 1, 21, 3, c, 1), p.box(2, 26, 19, 3, c, -1)
    for x in range(2, 21, 2):
        p.lit(x, 1, 1, 2, -1.6), p.lit(x, 27, 1, 2, -1.6)
    p.lit(4, 4, 2, 21, 1.6), p.lit(17, 4, 3, 22, -1.4), p.box(3, 6, 17, 8, 0xf8dc48), p.lit(3, 13, 17, 1, -1.5)
    for k, g in enumerate(("101", "111", "101"), 0):          # a cat's face for a name
        for i, b in enumerate(g):
            if b == "1":
                p.box(7 + i * 3, 7 + k * 2, 3 if k == 1 else 2, 2, INK)
    for a, b in ((6, 17), (11, 20), (13, 16)):
        p.oval(a, b, 7, 5, 0xf4c040, .4), p.lit(a + 1, b + 1, 1, 3, -1.4), p.lit(a + 3, b, 1, 4, -1.4), p.lit(a + 5, b + 1, 1, 3, -1.4)


THINGS = [                                      # name, w, h, draw, bits, points / 10, noise, how it lands: 0 smash 1 clatter 2 soft
    ("VASE", 18, 26, vase, (0x3a74c4, 0xeef4fc), 50, 5, 0), ("CLOCK", 23, 27, clock, (0x8c5030, 0xd8a43c), 60, 6, 1), ("PLANT", 25, 37, plant, (0xc86438, 0x5a3820), 40, 4, 0),
    ("MUG", 17, 14, mug, (0xe0584c, 0xfff4e8), 20, 3, 0), ("PHOTO", 18, 22, photo, (0xd8a43c, 0xc0e4f4), 30, 3, 0), ("GLOBE", 19, 23, globe, (0x9cd4f0, 0xf8fcff), 50, 4, 0),
    ("TROPHY", 21, 27, trophy, (0xf0b838, 0xf0b838), 70, 7, 1), ("LAMP", 29, 39, lamp, (0xf4d48c, 0x3c8c84), 80, 6, 0), ("CANDLE", 21, 33, candle, (0xd8a43c, 0xf8f0dc), 40, 5, 1),
    ("DOG", 19, 28, dog, (0xf6f0e8, 0xc87038), 60, 5, 0), ("TEAPOT", 28, 21, teapot, (0xf0ece4, 0xd05070), 60, 5, 0), ("JAR", 15, 19, jar, (0xd87838, 0xfdf6e0), 30, 4, 0),
    ("HONEY", 15, 19, lambda p: jar(p, 0xf0b030, 0x4878d0), (0xf0b030, 0xfdf6e0), 30, 4, 0), ("RADIO", 28, 24, radio, (0xb84a3c, 0xe8d8b8), 60, 6, 1), ("PLATE", 23, 23, plate, (0xf4f4fc, 0x5a88cc), 40, 5, 0),
    ("GLASS", 14, 15, glass, (0xb8e0f0, 0x7cc0e8), 20, 3, 0), ("BOTTLE", 12, 29, bottle, (0x2f7a4c, 0xf4ead0), 40, 5, 0), ("PENS", 14, 21, pens, (0xf0c038, 0x4878d0), 20, 2, 1),
    ("LOO", 17, 16, loo, (0xffffff, 0xe8e8f0), 20, 0, 2), ("BRUSH", 14, 21, brush, (0x68c8b8, 0xe0486c), 20, 2, 1), ("DUCK", 24, 20, duck, (0xf8d030, 0xf08030), 10, 1, 2),
    ("SHAMPOO", 14, 25, shampoo, (0xa060c8, 0xfdf6fc), 20, 2, 1), ("SOAP", 14, 25, lambda p: shampoo(p, 0x48a8d8), (0x48a8d8, 0xfdf6fc), 20, 2, 1), ("SCENT", 17, 18, scent, (0xf0a0b8, 0xfdf6fc), 50, 4, 0),
    ("BAUBLE", 14, 16, bauble, (0xe03848, 0xf8d870), 20, 2, 0), ("BLUE", 14, 16, lambda p: bauble(p, 0x3c80e0), (0x3c80e0, 0xf8d870), 20, 2, 0), ("STAR", 20, 20, star, (0xf8cc38, 0xfff0a0), 90, 3, 1),
    ("SCREEN", 38, 36, screen, (0xe8dcc4, 0x3870b8), 90, 8, 0), ("CACTUS", 18, 27, cactus, (0xd87040, 0x5a3820), 40, 4, 0), ("WORLD", 22, 28, world, (0x4890d0, 0x60b060), 50, 4, 1), ("CRISPS", 22, 29, crisps, (0x2f9a5c, 0xf4c040), 10, 1, 2)]


# ---- the human, who has work in the morning ----
HW, HH = 84, 156
GOWN, PYJ, SKIN, HAIR, SLIP = 0x7c5cb4, 0xa8c8e8, 0xf0c4a0, 0x7a4a30, 0xe07898


def human(step=None, arm="down", mood="sleepy", bend=0):   # walking right, or (step None) facing us
    p = Scene(HW, HH, True)
    g, x = HH - 2, HW // 2
    side = step is not None
    t = (step or 0) / 8 * math.tau
    if side:
        for k, (a, dark) in enumerate(((t + math.pi, -1.2), (t, 0))):
            fx = x + 13 * math.cos(a)
            lift = max(0, -math.sin(a)) * 6
            p.poly([(x - 7, g - 44), (x + 7, g - 44), (fx + 5, g - 6 - lift), (fx - 5, g - 6 - lift)], PYJ, dark)
            p.oval(round(fx - 7), round(g - 8 - lift), 19, 9, SLIP, dark), p.oval(round(fx + 5), round(g - 9 - lift), 6, 6, 0xfff0f4, dark)
        bob = round(abs(math.cos(t)) * 2) - 1
    else:
        for q in (-9, 9):
            p.box(x + q - 6, g - 46, 12, 42, PYJ, -.5), p.lit(x + q + 3, g - 46, 3, 42, -1), p.lit(x + q - 2, g - 46, 1, 42, 1)
            p.oval(x + q - 9, g - 8, 18, 9, SLIP), p.oval(x + q - 4, g - 10, 8, 6, 0xfff0f4)
        bob = 0
    y = g - 46 + bob                            # the hem's top
    w = 19 if side else 23
    p.poly([(x - w + 6, y - 50), (x + w - 6, y - 50), (x + w, y + 18), (x - w, y + 18)], GOWN)
    p.poly([(x + w - 13, y - 50), (x + w - 6, y - 50), (x + w, y + 18), (x + w - 9, y + 18)], GOWN, -1.3)
    p.poly([(x - w + 6, y - 50), (x - w + 9, y - 50), (x - w + 4, y + 18), (x - w, y + 18)], GOWN, 1)
    for k in (-8, 3):
        p.line([(x + k, y - 8), (x + k - 1, y + 17)], GOWN, -1.4)
    p.lit(x - w, y + 15, 2 * w, 3, 1.2)
    if side:
        p.poly([(x + 5, y - 52), (x + 13, y - 50), (x + 9, y - 14), (x + 4, y - 14)], PYJ)
    else:
        p.poly([(x - 8, y - 52), (x + 8, y - 52), (x, y - 16)], PYJ), p.line([(x - 9, y - 51), (x, y - 15)], GOWN, 1.6, 3), p.line([(x + 9, y - 51), (x, y - 15)], GOWN, -.6, 3)
    p.box(x - w + 2, y - 15, 2 * w - 4, 5, 0x5a3f8c), p.lit(x - w + 2, y - 15, 2 * w - 4, 1, 1)
    p.box(x + (2 if side else -4), y - 14, 4, 16, 0x5a3f8c, .6), p.box(x + (6 if side else 2), y - 14, 3, 12, 0x5a3f8c, -.6)

    def limb(a, b, c, s=0):
        p.line([a, b], GOWN, s, 11), p.line([b, c], GOWN, s, 10), p.oval(b[0] - 5, b[1] - 5, 10, 10, GOWN, s), p.oval(a[0] - 6, a[1] - 5, 12, 12, GOWN, s + .3)
        p.oval(round(c[0]) - 5, round(c[1]) - 5, 10, 10, GOWN, s + 1), p.oval(round(c[0]) - 4, round(c[1]) - 4, 8, 8, SKIN, s)
    sh = y - 43
    if side:
        q = 11 * math.cos(t + math.pi)
        if arm == "sweep":
            r = 10 * math.cos(t)
            p.line([(x - 2, sh + 4), (x + 32 + r, g - 6)], 0xc49050, 0, 3), p.poly([(x + 26 + r, g - 12), (x + 36 + r, g - 14), (x + 40 + r, g), (x + 24 + r, g)], 0xe8c060), p.lit(int(x + 26 + r), g - 6, 12, 1, -2)
            limb((x + 2, sh), (x - 2, sh + 16), (x + 6, sh + 24)), limb((x + 4, sh), (x + 12, sh + 14), (x + 14, sh + 34), .4)
        elif arm == "pour":
            limb((x, sh), (x + 12, sh + 14), (x + 27, sh + 18))
            p.panel(x + 25, sh + 8, 13, 17, 0xe04848), p.box(x + 27, sh + 12, 9, 6, 0xfdf6e0), p.dot(INK, (x + 29, sh + 14), (x + 33, sh + 14))
        else:
            limb((x, sh), (x + q * .5, sh + 16), (x + q, sh + 31))
    elif arm == "hips":
        limb((x - 19, sh), (x - 31, sh + 14), (x - 19, sh + 27)), limb((x + 19, sh), (x + 31, sh + 14), (x + 19, sh + 27), -.7)
    elif arm == "point":
        limb((x - 19, sh), (x - 31, sh + 14), (x - 19, sh + 27)), limb((x + 19, sh), (x + 27, sh + 10), (x + 35, sh + 2), -.4), p.box(x + 36, sh - 1, 5, 3, SKIN)
    elif arm == "shrug":
        limb((x - 19, sh), (x - 24, sh + 16), (x - 35, sh + 8)), limb((x + 19, sh), (x + 24, sh + 16), (x + 35, sh + 8), -.7)
    else:
        limb((x - 19, sh), (x - 23, sh + 17), (x - 22, sh + 33)), limb((x + 19, sh), (x + 23, sh + 17), (x + 22, sh + 33), -.7)
    # a head with a pillow's shape in it
    hx, hy = x + (4 if side else 0), y - 72
    p.box(hx - 5, hy + 12, 10, 10, SKIN, -1.4)
    p.oval(hx - 16, hy - 17, 32, 30, HAIR, -.6)
    p.oval(hx - 13, hy - 14, 26 + (3 if side else 0), 30, SKIN)
    p.poly([(hx - 15, hy - 1), (hx - 16, hy - 11), (hx - 10, hy - 18), (hx + 2, hy - 20), (hx + 12, hy - 16), (hx + 16, hy - 7), (hx + 11, hy - 8), (hx + 4, hy - 10), (hx - 5, hy - 7), (hx - 10, hy + 2)], HAIR)
    for a, b, c in ((-14, -14, -20), (-6, -18, -8), (4, -19, 6), (11, -15, 18)):
        p.poly([(hx + a - 3, hy + b + 3), (hx + c, hy + b - 8), (hx + a + 4, hy + b)], HAIR, .4)
    p.line([(hx - 9, hy - 14), (hx + 2, hy - 16), (hx + 8, hy - 13)], HAIR, 1.8)
    ex = (hx + 2, hx + 11) if side else (hx - 6, hx + 6)
    for e in ex:
        if mood == "cross":
            p.oval(e - 3, hy - 3, 6, 6, 0xffffff), p.box(e, hy - 1, 2, 3, INK)
            s = 1 if e == ex[0] else -1
            p.line([(e - 4, hy - 5 - (s > 0) * 2), (e + 4, hy - 5 - (s < 0) * 2)], HAIR, -1.5, 2)
        elif mood == "wide":
            p.oval(e - 4, hy - 5, 8, 9, 0xffffff), p.box(e - 1, hy - 2, 2, 3, INK), p.box(e - 3, hy - 9, 6, 2, HAIR, -1)
        else:
            p.box(e - 3, hy - 1, 6, 1, SKIN, -3.4), p.box(e - 2, hy, 4, 2, 0xffffff), p.box(e, hy, 2, 2, INK), p.box(e - 3, hy + 3, 6, 1, 0xb890a8), p.box(e - 3, hy - 5, 6, 1, HAIR, -1)
    n = hx + (9 if side else 0)
    p.box(n - 1, hy + 2, 4, 4, SKIN, -.8), p.box(n - 1, hy + 5, 4, 1, SKIN, -2)
    if mood == "cross":
        p.oval(n - 4, hy + 8, 9, 6, 0x702838), p.box(n - 2, hy + 8, 5, 1, 0xffffff)
    elif mood == "wide":
        p.oval(n - 2, hy + 8, 5, 5, 0x702838)
    else:
        p.box(n - 3, hy + 9, 7, 1, SKIN, -3.6)
    p.outline(INK)
    return p


def humans():
    return [("HWALK", [human(n) for n in range(8)]), ("HSTAND", [human()]), ("HLOOK", [human(None, "hips")]), ("HSHRUG", [human(None, "shrug", "wide")]),
            ("HCROSS", [human(None, "point", "cross"), human(None, "hips", "cross")]), ("HSWEEP", [human(n * 2, "sweep") for n in range(4)]), ("HPOUR", [human(0, "pour")])]


if __name__ == "__main__":
    import numpy as np
    from PIL import Image
    im = np.zeros((90 + HH, 760, 3), float)
    im[:] = (60, 110, 116)

    def put(p, x, y):
        c = p.day()
        im[y:y + p.h, x:x + p.w][p.a] = c[p.a]
    x, y = 4, 4
    for _, w, h, d, *_r in THINGS:
        if x + w + 4 > 756:
            x, y = 4, y + 44
        put(thing(w, h, d), x, y + 40 - h), None
        x += w + 5
    x = 0
    for _, ps in humans():
        for p in ps[:3]:
            if x + HW <= 760:
                put(p, x, 90)
                x += HW - 4
    i = Image.fromarray(im.astype(np.uint8))
    i.resize((i.width * 5 // 2, i.height * 5 // 2), 0).save(sys.argv[1])
