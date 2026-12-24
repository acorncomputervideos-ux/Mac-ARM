"""Midnight at Marrow Hall: the board, a house seen from above (original). 208 x 160 dots, 200 colours."""
import sys

import numpy as np
from PIL import Image

W, H, Q = 208, 160, 8
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - 0.47
YY, XX = np.mgrid[0:H, 0:W]
RND = np.random.RandomState(1926)
GRAIN = RND.rand(H, W)
# the same places as in parlour.h
ROOMS = [("MAP ROOM", 0, 0, 5, 6), ("MUSIC", 7, 0, 5, 6), ("NURSERY", 14, 0, 5, 6), ("AVIARY", 21, 0, 5, 6), ("PANTRY", 0, 8, 5, 5), ("TROPHIES", 21, 8, 5, 5),
         ("BOOTS", 0, 15, 5, 5), ("CELLAR", 7, 15, 5, 5), ("CHAPEL", 14, 15, 5, 5), ("STARS", 21, 15, 5, 5), ("DRAWING ROOM", 7, 8, 12, 5)]
DOORS = [(2, 5, "d"), (9, 5, "d"), (16, 5, "d"), (23, 5, "d"), (4, 10, "r"), (21, 10, "l"), (2, 15, "u"), (9, 15, "u"), (16, 15, "u"), (23, 15, "u"),
         (10, 8, "u"), (15, 8, "u"), (10, 12, "d"), (15, 12, "d")]
CLOCKS = [(5, 0), (13, 0), (19, 0), (6, 19), (12, 19), (20, 19)]


def rgb(v):
    return np.array([v >> 16 & 255, v >> 8 & 255, v & 255], float)


class Plan:
    def __init__(self):
        self.p = np.zeros((H, W, 3))

    def fill(self, m, c, k=None):
        v = np.ones((H, W, 3)) * rgb(c)
        if k is not None:
            v = v * k[..., None]
        self.p[m] = np.clip(v, 0, 255)[m]

    def rect(self, x, y, w, h):
        return (XX >= x) & (XX < x + w) & (YY >= y) & (YY < y + h)

    def oval(self, cx, cy, rx, ry):
        return ((XX + .5 - cx) / rx) ** 2 + ((YY + .5 - cy) / ry) ** 2 <= 1

    def mul(self, m, k):
        self.p[m] = np.clip(self.p[m] * k, 0, 255)

    def shade(self, x, y, w, h):            # what stands here throws a shadow, down and to the right
        self.mul(self.rect(x + 1, y + 1, w + 1, h + 1), .55)

    def block(self, x, y, w, h, c, wood=False):      # a piece of furniture from above
        self.shade(x, y, w, h)
        k = 1 + (np.repeat(GRAIN[:, ::9], 9, 1)[:, :W] - .5) * .3 if wood else 1 + (GRAIN - .5) * .08
        self.fill(self.rect(x, y, w, h), c, k)
        self.mul(self.rect(x, y, w, 1), 1.4), self.mul(self.rect(x, y, 1, h), 1.2)
        self.mul(self.rect(x, y + h - 1, w, 1), .6), self.mul(self.rect(x + w - 1, y, 1, h), .7)

    def round(self, cx, cy, r, c, ry=None):
        ry = ry or r
        self.mul(self.oval(cx + 1.2, cy + 1.2, r, ry), .55)
        self.fill(self.oval(cx, cy, r, ry), c)
        self.mul(self.oval(cx, cy, r, ry) & ~self.oval(cx + .8, cy + .8, r, ry), 1.35)
        self.mul(self.oval(cx, cy, r, ry) & ~self.oval(cx - .8, cy - .8, r, ry), .65)

    def dot(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.p[int(y), int(x)] = rgb(c)

    def dots(self, x, y, art, pal):
        for j, row in enumerate(art.split("|")):
            for i, ch in enumerate(row):
                if ch in pal:
                    self.dot(x + i, y + j, pal[ch])


def boards(p, m, c, upright=False):
    a, b = (XX, YY) if upright else (YY, XX)
    line = a // 4
    k = 1 + (RND.rand(80)[line % 80] - .5) * .26 + (np.repeat(GRAIN[:, ::7], 7, 1)[:, :W] - .5) * .1
    k = np.where(a % 4 == 3, k * .72, k)
    k = np.where((b + line * 13) % 27 == 0, k * .75, k)
    p.fill(m, c, k)


def tiles(p, m, a, b, n=6):
    k = 1 + (GRAIN - .5) * .08
    p.fill(m, a, k)
    p.fill(m & ((XX // n + YY // n) % 2 == 0), b, k)
    p.mul(m & ((XX % n == 0) | (YY % n == 0)), .86)


def rug(p, x, y, w, h, c, d, e=None):
    p.shade(x, y, w, h)
    p.fill(p.rect(x, y, w, h), d, 1 + (GRAIN - .5) * .15)
    p.fill(p.rect(x + 1, y + 1, w - 2, h - 2), c, 1 + (GRAIN - .5) * .15)
    p.fill(p.rect(x + 3, y + 3, w - 6, h - 6) & ~p.rect(x + 4, y + 4, w - 8, h - 8), d)
    m = p.rect(x + 5, y + 5, w - 10, h - 10)
    p.fill(m & ((XX + YY) % 6 == 0) & ((XX - YY) % 6 == 0), e or d)


def books(p, x, y, w):
    p.block(x, y, w, 5, 0x5c3420, True)
    for i in range(x + 1, x + w - 1):
        c = [0xa03830, 0x386048, 0x304878, 0xb08840, 0x70405c][RND.randint(5)]
        p.dot(i, y + 1, c), p.dot(i, y + 2, c), p.dot(i, y + 3, int(c) >> 1 & 0x7f7f7f)


def chair(p, x, y, c):
    p.block(x, y, 7, 7, c), p.mul(p.rect(x + 2, y + 2, 4, 4), 1.25)


def furnish(p):
    # map room: shelves, a table with a chart, a globe
    books(p, 3, 4, 34)
    p.block(7, 21, 22, 13, 0x70482c, True), p.fill(p.rect(9, 23, 18, 9), 0xe0d0a0)
    for x, y in ((11, 25), (12, 26), (13, 26), (14, 25), (15, 27), (16, 28), (17, 27), (18, 28), (19, 29), (12, 29), (13, 30), (22, 25), (23, 25), (23, 26), (24, 27)):
        p.dot(x, y, 0x4c7850)
    p.dot(21, 28, 0xc03030), p.round(33, 17, 4.5, 0x3870a0), p.dots(31, 14, ".gg.|gg..|.ggg|..g.", {"g": 0x60a058})
    # music room: a grand piano, a harp of sorts, music on the floor
    m = p.rect(62, 8, 20, 11) | p.oval(77, 19, 7, 7) & (XX < 84)
    p.mul(np.roll(np.roll(m, 1, 0), 1, 1), .5), p.fill(m, 0x241c24), p.mul(m & ~np.roll(np.roll(m, 1, 0), 1, 1), 2.2)
    p.fill(p.rect(60, 8, 3, 11), 0xf0ece0)
    for y in range(9, 19, 2):
        p.dot(61, y, 0x201820), p.dot(60, y, 0x201820)
    p.round(64, 26, 3.5, 0x8c3838), p.dots(84, 26, "ww.|wkw|wwk|.ww", {"w": 0xf0ece0, "k": 0x403840})
    p.round(89, 11, 3, 0xc89838), p.dot(89, 11, 0x5c3c18)
    # nursery: a rug, blocks, a bed, a rocking horse
    rug(p, 118, 21, 24, 14, 0x4878a0, 0xe0c870, 0xf0e8d0)
    p.block(115, 5, 12, 14, 0xe0dcd0), p.fill(p.rect(116, 11, 10, 7), 0xc86878), p.fill(p.rect(117, 6, 8, 3), 0xffffff)
    for x, y, c in ((132, 8, 0xd04840), (137, 9, 0x40a058), (134, 13, 0x4068c0)):
        p.block(x, y, 4, 4, c)
    p.dots(126, 24, ".bb....b|.bbbbbbb|..bbbbb.|r.b...b.|.rrrrrr.", {"b": 0xd8b080, "r": 0xa03830})
    # aviary: a cage with birds, and plants
    p.round(187, 17, 11, 0x486848)
    for a in range(0, 24):
        t = a * np.pi / 12
        p.dot(187 + 10.5 * np.cos(t), 17 + 10.5 * np.sin(t), 0xe0c060)
    for k in range(-9, 10, 3):
        p.mul(p.rect(187 + k, 8, 1, 19) & p.oval(187, 17, 10, 10), 1.35)
    for x, y, c in ((183, 13, 0xf0d040), (190, 18, 0x50b0e0), (185, 21, 0xe05840), (192, 11, 0x60c860)):
        p.dots(x, y, "cc.|ccc|.c.", {"c": c}), p.dot(x, y, 0x181418)
    for x, y in ((173, 8), (202, 30), (173, 30), (202, 7)):
        for i in range(9):
            t = i * .7
            p.dots(int(x - 1 + 3 * np.cos(t)), int(y + 3 * np.sin(t)), "g|h", {"g": 0x3c8848, "h": 0x286038})
    # pantry: shelves of jars, a table with a pie
    p.block(3, 68, 28, 5, 0x8c6c48, True)
    for i, x in enumerate(range(4, 30, 4)):
        p.dots(x, 69, "ww|cc|cc", {"w": 0xf0e8d0, "c": [0xc04030, 0xd89030, 0x588038, 0x7c3860][i % 4]})
    p.block(5, 79, 16, 11, 0xa88058, True), p.round(12, 84, 4, 0xd8a050), p.dot(12, 84, 0x6c3818), p.dot(10, 83, 0x9c6830), p.dot(14, 85, 0x9c6830)
    p.block(17, 81, 3, 5, 0xe8e4dc)
    # trophies: heads on the wall, a glass case, a tiger on the floor
    p.dots(181, 86, "..oo........oo..|.ooooooooooooo..|oookookookookooo|owoookookookoooo|oookookookookooo|.ooooooooooooo..|..oo........oo..", {"o": 0xd88838, "k": 0x2c1c18, "w": 0xf0ece0})
    p.block(172, 68, 32, 5, 0x5c3420, True)
    for x in (175, 183, 191, 199):
        p.dots(x - 2, 68, "b...b|.bnb.|.nnn.|..n..", {"b": 0xe8dcb8, "n": 0x8c5c38})
    p.block(180, 77, 20, 5, 0x90b8c0), p.dots(183, 78, "yy..ww..yy|yy..ww..yy", {"y": 0xe8c048, "w": 0xf0f0f0})
    # boots: racks, umbrellas, a bench
    p.block(4, 139, 32, 5, 0x70482c, True)
    for x in range(6, 34, 6):
        p.dots(x, 139, "kk|kk|kb", {"k": 0x241c20, "b": 0x8c5c38}), p.dots(x + 3, 139, "k|k|b", {"k": 0x3c2820, "b": 0x5c3828})
    p.block(4, 126, 9, 9, 0x8c6c48, True), p.round(32, 129, 4, 0x586068)
    for x, y, c in ((31, 127, 0x202028), (34, 129, 0x803838), (31, 131, 0x305040)):
        p.dots(x, y, "cc|c.", {"c": c})
    # cellar: barrels, bottles
    for x, y in ((63, 136), (63, 146), (73, 150)):
        p.round(x, y, 5, 0x8c5c30), p.mul(p.oval(x, y, 3.4, 3.4) & ~p.oval(x, y, 2.6, 2.6), .6), p.dot(x, y, 0x301810)
    p.block(80, 130, 13, 24, 0x4c3020, True)
    for y in range(132, 153, 4):
        for x in range(82, 92, 4):
            p.dots(x, y, "gg|gd", {"g": 0x488058, "d": 0x203828})
    # chapel: a carpet, pews, the altar, coloured light
    p.fill(p.rect(130, 122, 5, 21), 0x8c2c38, 1 + (GRAIN - .5) * .2)
    p.block(122, 142, 21, 5, 0xe8e4dc), p.dots(130, 142, ".y.|yyy|.y.|.y.", {"y": 0xe0b040}), p.dot(124, 144, 0xffe080), p.dot(140, 144, 0xffe080)
    for y in (125, 131, 137):
        p.block(116, y, 12, 3, 0x6c4428, True), p.block(137, y, 11, 3, 0x6c4428, True)
    # stars: a telescope, a chart of the sky
    p.round(188, 137, 11, 0x283460)
    for x, y in ((181, 133), (184, 142), (190, 129), (194, 140), (188, 145), (179, 138), (196, 134), (192, 144)):
        p.dot(x, y, 0xfff0c0)
    for k in range(14):
        p.fill(p.rect(180 + k, 142 - k * .7, 4, 4 if k < 9 else 5), 0xc89838), p.mul(p.rect(180 + k, 142 - k * .7, 4, 1), 1.3)
    p.round(182, 143, 2.5, 0x604020), p.block(171, 141, 6, 6, 0x70482c, True)
    # the drawing room: a great rug, a fire, sofas, a long clock
    rug(p, 78, 75, 52, 20, 0x8c2c38, 0xd8a850, 0x305078)
    p.block(97, 66, 14, 5, 0xd8d0c0), p.fill(p.rect(100, 67, 8, 4), 0x301818), p.dots(101, 68, ".y.y..|yoyoyo|oooooo", {"y": 0xffe070, "o": 0xf07828})
    p.block(66, 78, 8, 17, 0x386050), p.mul(p.rect(69, 80, 4, 13), 1.25), p.block(134, 78, 8, 17, 0x386050), p.mul(p.rect(135, 80, 4, 13), 1.25)
    p.round(104, 85, 5.5, 0x70482c), p.dots(102, 83, ".w.|www|.w.", {"w": 0xf0ece0})
    chair(p, 60, 67, 0x7c3040), chair(p, 141, 67, 0x7c3040), p.block(145, 96, 5, 5, 0x5c3018), p.dot(147, 98, 0xf0e0b0), p.dot(146, 98, 0xf0e0b0), p.dot(147, 97, 0xf0e0b0)


def plan():
    p = Plan()
    all_ = p.rect(0, 0, W, H)
    tiles(p, all_, 0xb8a888, 0x8c7c68, 8)                   # the corridors: each square of it a step
    floors = [lambda m: boards(p, m, 0x9c6c40), lambda m: boards(p, m, 0xa8784c, True), lambda m: boards(p, m, 0xb88c60), lambda m: tiles(p, m, 0x88a080, 0xa8b898, 5),
              lambda m: tiles(p, m, 0xd8d0b8, 0x788c98, 5), lambda m: boards(p, m, 0x7c5030), lambda m: tiles(p, m, 0x90786c, 0x7c685c, 6),
              lambda m: tiles(p, m, 0x68606c, 0x5c5460, 7), lambda m: tiles(p, m, 0xa8a49c, 0x908c88, 6), lambda m: boards(p, m, 0x5c4c6c), lambda m: boards(p, m, 0xa06c3c)]
    import rooms
    for (name, x, y, w, h), f in zip(ROOMS, floors):
        x, y, w, h = x * Q, y * Q, w * Q, h * Q
        p.mul(p.rect(x + 2, y + 2, w + 1, h + 1) & ~p.rect(x, y, w, h), .6)
        f(p.rect(x, y, w, h))
        p.mul(p.rect(x + 3, y + 3, w - 6, 3), .7), p.mul(p.rect(x + 3, y + 3, 3, h - 6), .8)       # the walls' own shadow
    furnish(p)
    for name, x, y, w, h in ROOMS:                          # the walls, cut through
        x, y, w, h = x * Q, y * Q, w * Q, h * Q
        wall = p.rect(x, y, w, h) & ~p.rect(x + 3, y + 3, w - 6, h - 6)
        p.fill(wall, 0x443848, 1 + (GRAIN - .5) * .1)
        p.fill(p.rect(x, y, w, h) & ~p.rect(x + 1, y + 1, w - 2, h - 2), 0x181220)
        p.fill(p.rect(x + 2, y + 2, w - 4, h - 4) & ~p.rect(x + 3, y + 3, w - 6, h - 6), 0x6c5c70)
    for x, y, d in DOORS:                                   # a doorway, and its mat
        x, y = x * Q, y * Q
        if d in "ud":
            top = y if d == "u" else y + Q - 3
            p.fill(p.rect(x - 1, top, Q + 2, 3), 0x181220), p.fill(p.rect(x, top, Q, 3), 0xd8a058)
            p.fill(p.rect(x, top + (0 if d == "u" else 2), Q, 1), 0xf0d090)
        else:
            left = x if d == "l" else x + Q - 3
            p.fill(p.rect(left, y - 1, 3, Q + 2), 0x181220), p.fill(p.rect(left, y, 3, Q), 0xd8a058)
    for x, y in CLOCKS:
        cx, cy = x * Q + 4, y * Q + 4
        p.fill(p.rect(x * Q, y * Q, Q, Q), 0x543050), p.fill(p.oval(cx, cy, 4, 4), 0xc89838), p.fill(p.oval(cx, cy, 3, 3), 0xf8f0d8)
        for i, j in ((0, 0), (0, -1), (0, -2), (1, 0)):
            p.dot(cx - .5 + i, cy + j - .5, 0x281820)
    v = p.p.copy()
    ink = Plan()
    ink.p = v
    for name, x, y, w, h in ROOMS:                          # the names, on little plates at the foot
        n = len(name) * 4 + 3
        a, b = x * Q + (w * Q - n) // 2, y * Q + h * Q - 11
        ink.fill(ink.rect(a, b, n, 8), 0x281c30), ink.fill(ink.rect(a, b, n, 1), 0xb08848), ink.fill(ink.rect(a, b + 7, n, 1), 0xb08848)
        rooms.tiny(ink, a + 2, b + 2, name, 0xf8e8c0)
    return v


def blob():
    v = plan()
    im = Image.fromarray(np.clip(v, 0, 255).astype(np.uint8))
    pal = np.array(im.quantize(200, Image.Quantize.MEDIANCUT, kmeans=3).getpalette()[:600], float)
    pal = np.concatenate([pal, np.zeros(600 - len(pal))]).reshape(-1, 3)
    want = (v + BAYER[YY % 4, XX % 4][..., None] * 7).reshape(-1, 1, 3)
    out = np.concatenate([(((want[i:i + 4096] - pal[None]) * (.9, 1.2, .8)) ** 2).sum(2).argmin(1) for i in range(0, W * H, 4096)]).astype(np.uint8)
    return pal.round().astype(np.uint8).tobytes() + out.tobytes()


if __name__ == "__main__":
    b = blob()
    pal, d = np.frombuffer(b[:600], np.uint8).reshape(-1, 3), np.frombuffer(b[600:], np.uint8).reshape(H, W)
    Image.fromarray(pal[d]).resize((W * 4, H * 4), Image.Resampling.NEAREST).save(sys.argv[1])
