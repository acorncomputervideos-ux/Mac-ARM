"""Edwin (original): black, a white spot under his neck, and never sorry. The
desktop's poses three quarters as big with a rounder head, and what he only
does here. Every picture is CW x CH dots; he stands on its last row, in the
middle."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "..", "tools"), os.path.join(HERE, "..", "common")]
import edwin  # noqa: E402
from pen import Pen, Z  # noqa: E402

CW, CH, K = 72, 52, 0.75
KEY = {"k": 0x23212f, "d": 0x343147, "r": 0x9a98cc, "e": 0x55527a, "w": 0xfdfdf8, "y": 0xf2e94a, "Y": 0xb8a020, "p": 0x0a0a10, "n": 0xd8808c, "i": 0xa06070, "g": 0xd8d8e4, "m": 0xf09aa4, "s": 0xd4dce8, "b": 0x5f8fc4}


class Cat(Pen):
    KEY = KEY

    def __init__(self, dx=12.0, dy=25.0):       # the desktop's 64 x 44, standing where he should
        super().__init__(CW, CH, K)
        self.dx, self.dy, self.heads = dx, CH / K - 43.4, None

    def shape(self, letter, draw, over=None, need=0.5):
        me = self
        if letter in "sb":                      # whatever he eats is drawn by the room
            return

        class Moved:
            def __init__(s, d):
                s.d = d

            def polygon(s, pts, fill):
                s.d.polygon([(x + me.dx * Z, y + me.dy * Z * K) for x, y in pts], fill=fill)

            def ellipse(s, b, fill):
                s.d.ellipse([b[0] + me.dx * Z, b[1] + me.dy * Z * K, b[2] + me.dx * Z, b[3] + me.dy * Z * K], fill=fill)
        ov = None if over is None or "." in over else [KEY[c] for c in over]
        Pen.shape(self, KEY.get(letter, letter), lambda d: draw(Moved(d)), ov, need)

    def put(self, c, *dots):                    # the desktop's own small dots are not for this size
        pass

    def light(self):
        self.rim(KEY["r"], KEY["e"], [KEY["k"], KEY["d"]])

    def at(self, x, y):
        return round(x * K + self.dx), round((y + self.dy) * K)

    def dots(self, c, *d):
        Pen.put(self, KEY.get(c, c), *d)


def eye(p, x, y, how, look=1):                  # x, y: its left, top; four wide
    d = p.dots
    if how == "shut":
        d("r", (x, y + 2), (x + 1, y + 3), (x + 2, y + 3), (x + 3, y + 2))
    elif how == "happy":
        d("y", (x, y + 3), (x + 1, y + 2), (x + 2, y + 2), (x + 3, y + 3))
    elif how == "half":
        d("y", *[(x + a, y + 2) for a in range(4)], *[(x + a, y + 3) for a in (1, 2)])
        d("p", (x + 1 + look, y + 2)), d("r", *[(x + a, y + 1) for a in range(4)])
    elif how == "big":                          # butter would not melt
        d("y", *[(x + a, y + b) for a in range(-1, 5) for b in range(-1, 5) if not (a in (-1, 4) and b in (-1, 4))])
        d("p", *[(x + a, y + b) for a in range(0, 4) for b in range(0, 4) if not (a in (0, 3) and b in (0, 3))])
        d("w", (x + 1, y), (x + 2, y + 2)), d("Y", *[(x + a, y + 4) for a in range(0, 4)])
    else:
        wide = how == "wide"
        d("y", *[(x + a, y + b) for a in range(4) for b in range(0 if wide else 1, 4) if not (a in (0, 3) and b in (0 if wide else 1, 3))])
        d("Y", (x + 1, y + 3), (x + 2, y + 3))
        d("p", *[(x + 1 + look, y + b) for b in range(1, 4 if not wide else 3)])
        d("w", (x + 1 + look - (1 if look else -1), y + 1))


def head(p, x, y, how="open", tilt=0):          # looking right, turned a little to us; x, y as the desktop has it
    y -= 1.5
    p.poly("k", [(x - 10, y - 3), (x - 9.4, y - 16), (x + 0.6, y - 7)])
    p.poly("k", [(x + 1.4, y - 7), (x + 9.4, y - 16), (x + 11, y - 2)])
    p.ball("k", x + 0.6, y, 11.4, 9)
    p.ball("k", x + 4, y + 3.4, 7.4, 5.2)
    p.light()
    p.poly("i", [(x - 8, y - 6), (x - 7.8, y - 12), (x - 3.2, y - 7.4)], over="kde")
    p.poly("i", [(x + 4.2, y - 7.4), (x + 8, y - 12), (x + 8.6, y - 6)], over="kde")
    ix, iy = p.at(x, y)
    eye(p, ix - 5, iy - 2, how), eye(p, ix + 3, iy - 2, how)
    p.dots("n", (ix + 1, iy + 2), (ix + 2, iy + 2)), p.dots("i", (ix + 1, iy + 3), (ix + 2, iy + 3))
    p.dots("e", (ix, iy + 5), (ix + 1, iy + 4), (ix + 2, iy + 4), (ix + 3, iy + 5))
    p.dots("g", (ix - 8, iy + 2), (ix - 9, iy + 2), (ix - 8, iy + 4), (ix - 9, iy + 5), (ix + 9, iy + 2), (ix + 10, iy + 2), (ix + 9, iy + 4), (ix + 10, iy + 5))
    p.head = (ix, iy)


def face(p, x, y, how="open", look=0, mouth=0):  # full on, in dots
    q = [(-10, -2), (-9, -13), (-2, -8), (2, -8), (9, -13), (10, -2)]
    p.shape_px("k", q, x, y)
    p.oval_px("k", x, y, 11, 8)
    p.light()
    p.tri_px("i", [(-8, -6), (-7.6, -10), (-4, -7)], x, y), p.tri_px("i", [(8, -6), (7.6, -10), (4, -7)], x, y)
    eye(p, x - 7, y - 3, how, 0 if look <= 0 else 1), eye(p, x + 4, y - 3, how, 1 if look >= 0 else 0)
    p.dots("n", (x - 1, y + 2), (x, y + 2), (x + 1, y + 2), (x, y + 3))
    if mouth:
        p.dots("i", *[(x + a, y + 4 + b) for a in (-1, 0, 1) for b in range(mouth)]), p.dots("m", (x, y + 3 + mouth))
    else:
        p.dots("e", (x - 2, y + 5), (x - 1, y + 4), (x + 1, y + 4), (x + 2, y + 5))
    for s in (-1, 1):
        p.dots("g", *[(x + s * a, y + 2) for a in (10, 11, 12)], *[(x + s * a, y + 4 + (a > 11)) for a in (10, 11, 12)])
    p.head = (x, y)


def _px(self, letter, pts, x, y, over=None):
    Pen.shape(self, KEY.get(letter, letter), lambda d: d.polygon([((x + .5 + a) * Z, (y + .5 + b) * Z) for a, b in pts], fill=255), over)


def _oval(self, letter, x, y, rx, ry, over=None, turn=0):
    s, c = math.sin(math.radians(turn)), math.cos(math.radians(turn))
    _px(self, letter, [(rx * math.cos(a) * c - ry * math.sin(a) * s, rx * math.cos(a) * s + ry * math.sin(a) * c) for a in (i * math.tau / 60 for i in range(60))], x, y, over)


Cat.shape_px, Cat.oval_px = _px, _oval
Cat.tri_px = lambda s, c, pts, x, y: _px(s, c, pts, x, y, [KEY["k"], KEY["d"], KEY["e"]])


def borrowed(fn, *a):
    was = edwin.Pose, edwin.side_head
    edwin.Pose, edwin.side_head = Cat, head
    try:
        return fn(*a)
    finally:
        edwin.Pose, edwin.side_head = was


def paw(n):                                     # up on three legs, the fourth at whatever is in front
    p = Cat()
    y = 27
    p.line("k", [(17, y - 2), (9, y - 4), (6, y - 12), (9, y - 19 + n)], 3.8, 3.2)
    edwin.leg(p, 20, y + 3, (1, 43), -1.5, "d"), edwin.leg(p, 38, y + 3, (-1, 43), 1, "d")
    p.ball("k", 29, y, 14, 7), p.ball("k", 20, y + 0.6, 7, 7.2), p.ball("k", 38, y, 6.5, 7)
    p.line("k", [(38, y - 1), (46, y - 6)], 11, 9)
    edwin.leg(p, 19, y + 4, (-3, 43), -1.5)
    p.light()
    head(p, 48, y - 10, ("open", "wide", "half")[n])
    a = ((50, 34), (60, 24), (65, 29))[n]
    p.line("d", [(41, y + 1), ((41 + a[0]) / 2, (y + a[1]) / 2 + 4), a], 6, 4.6), p.ball("k", a[0], a[1], 3.2, 2.8)
    ax, ay = p.at(*a)
    p.dots("m", (ax + 1, ay), (ax + 1, ay + 1)), p.dots("r", (ax - 1, ay - 2), (ax, ay - 2), (ax + 1, ay - 2))
    p.ball("w", 44.4, y + 1.6, 3.2, 3.4, 25, over="kdre")
    return p


def loaf(how="big", up=0):                      # no paws, no tail, no idea what you mean
    p = Cat()
    x, g = CW // 2, CH - 1
    p.oval_px("k", x, g - 8 - up * .5, 17, 10 + up * .5), p.oval_px("k", x, g - 4, 18, 5.5)
    Pen.box(p, KEY["k"], x - 16, g - 4, 33, 4)
    p.light()
    Pen.box(p, KEY["d"], x - 13, g - 1, 27, 1)
    p.oval_px("w", x, g - 5, 4, 3.4)
    face(p, x, g - 17 - up, how)
    return p


def box(how="big", n=0):                        # it says 'Small'
    p = Cat()
    x, g = CW // 2, CH - 1
    p.oval_px("k", x, g - 13, 17, 9)
    p.light()
    c, l, s = 0xc99a5e, 0xe6bf84, 0x8f6638
    p.shape_px(s, [(-14, -13), (14, -13), (14, -9), (-14, -9)], x, g)
    p.oval_px("k", x - 11, g - 11, 6, 5), p.oval_px("k", x + 11, g - 11, 6, 5)     # over the edge
    Pen.box(p, c, x - 14, g - 10, 29, 11)
    Pen.box(p, l, x - 14, g - 10, 29, 1), Pen.box(p, s, x - 14, g, 29, 1), Pen.box(p, s, x + 14, g - 9, 1, 10), Pen.box(p, l, x - 14, g - 9, 1, 9)
    p.shape_px(l, [(-14, -10), (-20, -7 + n), (-19, -5 + n), (-14, -8)], x, g), p.shape_px(s, [(14, -10), (20, -6 - n), (19, -4 - n), (14, -8)], x, g)
    Pen.box(p, 0xa87a44, x - 2, g - 9, 4, 9)
    Pen.put(p, s, *[(x + a, g - 4 + b) for a, b in ((-10, 0), (-9, 0), (-8, 0), (-10, 1), (-10, 2), (-9, 2), (-8, 2), (-8, 3), (-10, 4), (-9, 4), (-8, 4))])
    for q in (-10, 10):
        p.oval_px("k", x + q, g - 9, 4, 3)
        p.dots("r", *[(x + q + a, g - 12) for a in (-1, 0, 1)])
    p.oval_px("w", x, g - 12, 4, 2)
    face(p, x, g - 21, how)
    return p


def sitting(how="open", tail=0, mouth=0):       # facing us
    p = Cat()
    x, g = CW // 2, CH - 1
    t = [(8, -3), (17, -1.6), (22, -5 - tail), (21 - tail, -12 - tail)]
    for i in range(3):
        for j in range(12):
            u = j / 12
            p.oval_px("k", x + t[i][0] + (t[i + 1][0] - t[i][0]) * u, g + t[i][1] + (t[i + 1][1] - t[i][1]) * u, 2, 2)
    p.oval_px("k", x, g - 7, 13, 8.4), p.oval_px("k", x, g - 13, 9, 11)
    p.light()
    for s in (-1, 1):
        p.oval_px("d", x + s * 9, g - 1.4, 4, 2.2)
        Pen.box(p, KEY["k"], x + s * 4 - 2, g - 9, 4, 9), p.dots("e", (x + s * 6, g - 6), (x + s * 6, g - 5), (x + s * 6, g - 4))
        p.dots("r", *[(x + s * 4 + a, g - 1) for a in (-1, 0)])
    p.dots("p", *[(x, g - b) for b in range(0, 8)])
    p.oval_px("w", x, g - 15, 4.4, 4)
    face(p, x, g - 26, how, 0, mouth)
    return p


def halo(p):
    x, y = p.head
    for a in range(24):
        q = a / 24 * math.tau
        Pen.put(p, 0xffe88c if math.sin(q) > 0 else 0xd8a43c, (round(x + 7 * math.cos(q)), round(y - 17 + 2 * math.sin(q))))
    return p


def scratch(n):                                 # up against the sofa
    p = Cat()
    p.line("k", [(20, 40), (12, 41), (7, 37), (6, 30 + n * 3)], 4, 3.2)
    p.ball("k", 27, 35, 9.5, 8.4), p.line("k", [(28, 32), (34, 22), (40, 13)], 15, 11), p.line("k", [(29, 41.7), (36, 41.7)], 3.6)
    a, b = ((58, 2 + n * 9), (57, 14 - n * 8))
    p.line("d", [(42, 16), (50, (16 + b[1]) / 2), b], 5.4, 4.4)
    p.light()
    head(p, 41, 6, "happy" if n else "half")
    p.line("k", [(40, 19), (49, (19 + a[1]) / 2 + 2), a], 5.6, 4.6)
    p.ball("w", 43.5, 17, 3, 3.2, over="kdre")
    return p


def hair(n):                                    # hhhk. hhhk.
    p = Cat()
    y = 30 - n * 2
    p.line("k", [(14, 33), (7, 36), (3, 40)], 3.8, 3)
    for x, c in ((20, "d"), (38, "d"), (17, "k"), (35, "k")):
        edwin.leg(p, x, y + 4, (0, 43), 0, c)
    p.line("k", [(17, y + 2), (27, y - 3 - n * 2), (38, y + 2)], 14, 12)
    p.light()
    head(p, 48, 33 + n, "shut")
    p.ball("w", 42, y + 6, 2.6, 2.6, over="kdre")
    return p


def every():
    w = [borrowed(edwin.walk, n) for n in range(8)]
    r = [borrowed(edwin.walk, n, True) for n in range(8)]
    b = borrowed
    return [("STAND", [w[0], w[0]]), ("WALK", w), ("RUN", r), ("LEAP", [b(edwin.leap)]), ("DROP", [b(edwin.leap, True)]), ("PAW", [paw(n) for n in range(3)]),
            ("SIT", [sitting("open", 0), sitting("open", 2), sitting("shut", 0)]), ("MEOW", [sitting("wide", 0, 2), sitting("shut", 0, 4)]),
            ("STARE", [sitting("wide", 0)]), ("SMUG", [sitting("half", 0), sitting("half", 2)]), ("ANGEL", [halo(sitting("big", 0)), halo(sitting("big", 2))]),
            ("LOAF", [halo(loaf("big")), halo(loaf("big", 1))]), ("NAP", [b(edwin.nap, 0), b(edwin.nap, 1)]),
            ("BOX", [box("big", 0), box("big", 1), box("half", 0)]), ("EAT", [b(edwin.eat, 3), b(edwin.eat, 2)]), ("FLOP", [b(edwin.flop, 0), b(edwin.flop, 1)]),
            ("SCRATCH", [scratch(0), scratch(1)]), ("WASH", [b(edwin.sit, 0, "shut", 1), b(edwin.sit, 0, "shut", 2)]), ("STRETCH", [b(edwin.stretch)]), ("HAIR", [hair(0), hair(1)])]


if __name__ == "__main__":
    import numpy as np
    from PIL import Image
    ps = [p for _, q in every() for p in q]
    n = 9
    im = np.zeros((-(-len(ps) // n) * (CH + 6), n * CW, 3), np.uint8)
    im[:] = (30, 52, 84)
    im[:, n * CW // 2:] = (47, 122, 116)
    for i, p in enumerate(ps):
        y, x = i // n * (CH + 6) + 3, i % n * CW
        m = p.a[:, :, 3] > 0
        im[y:y + CH, x:x + CW][m] = p.a[:, :, :3][m]
    im = Image.fromarray(im)
    im.resize((im.width * 3, im.height * 3), 0).save(sys.argv[1])
