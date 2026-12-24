#!/usr/bin/env python3
"""Edwin, the desktop cat (original artwork): draws every pose of him from
simple shapes and writes src/ui/edwin.h, a picture to a pose, a letter to a
pixel. He is black, with a white spot under his neck.

    edwin.py src/ui/edwin.h      write the header (needs Pillow)
    edwin.py --sheet OUT.png     look at them, enlarged
"""
import math
import sys

from PIL import Image, ImageDraw

W, H, Z = 64, 44, 8                     # a picture; how much finer it is drawn first
GROUND = 43
COLOURS = {                             # letter: colour
    "k": 0x17171d, "d": 0x2b2b37, "r": 0x50506a, "w": 0xf8f8f4, "y": 0xd9d94a, "p": 0x101014, "n": 0xb07880, "i": 0x5e4654, "g": 0xc9c9d2, "m": 0xe89098, "s": 0xd4dce8, "b": 0x5f8fc4,
}


class Pose:
    def __init__(self):
        self.g = [["."] * W for _ in range(H)]

    def shape(self, letter, draw, over=None, need=0.5):
        im = Image.new("L", (W * Z, H * Z), 0)
        draw(ImageDraw.Draw(im))
        a = im.resize((W, H), Image.BOX).load()
        for y in range(H):
            for x in range(W):
                if a[x, y] >= 255 * need and (over is None or self.g[y][x] in over):
                    self.g[y][x] = letter

    def ball(self, c, x, y, rx, ry=None, turn=0, **k):
        ry = ry or rx
        s, t = math.sin(math.radians(turn)), math.cos(math.radians(turn))
        pts = [((x + rx * math.cos(a) * t - ry * math.sin(a) * s) * Z, (y + rx * math.cos(a) * s + ry * math.sin(a) * t) * Z)
               for a in (i * math.tau / 60 for i in range(60))]
        self.shape(c, lambda d: d.polygon(pts, fill=255), **k)

    def line(self, c, pts, w0, w1=None, **k):       # a smooth line through the points, w0 thick to w1
        w1 = w1 or w0
        n = len(pts)
        p = [pts[0]] + list(pts) + [pts[-1]]

        def paint(d):
            for i in range(1, n):
                for j in range(25):
                    t = j / 24
                    q = [0.5 * (2 * p[i][a] + (p[i + 1][a] - p[i - 1][a]) * t + (2 * p[i - 1][a] - 5 * p[i][a] + 4 * p[i + 1][a] - p[i + 2][a]) * t * t
                                + (3 * p[i][a] - p[i - 1][a] - 3 * p[i + 1][a] + p[i + 2][a]) * t ** 3) for a in (0, 1)]
                    r = (w0 + (w1 - w0) * (i - 1 + t) / (n - 1)) / 2 * Z
                    d.ellipse([q[0] * Z - r, q[1] * Z - r, q[0] * Z + r, q[1] * Z + r], fill=255)
        self.shape(c, paint, **k)

    def poly(self, c, pts, **k):
        self.shape(c, lambda d: d.polygon([(x * Z, y * Z) for x, y in pts], fill=255), **k)

    def put(self, c, *dots):
        for x, y in dots:
            if 0 <= x < W and 0 <= y < H:
                self.g[y][x] = c

    def light(self):                    # a rim of light along his back, so that he shows on dark pictures
        g = [r[:] for r in self.g]
        for y in range(H):
            for x in range(W):
                if g[y][x] in "kd" and (y == 0 or g[y - 1][x] == "."):
                    self.g[y][x] = "r"
                elif g[y][x] == "k" and (x == 0 or x == W - 1 or g[y][x - 1] == "." or g[y][x + 1] == "."):
                    self.g[y][x] = "d"

    def rows(self):
        return ["".join(r) for r in self.g]


def side_head(p, x, y, eye="open", tilt=0):
    """Looking right, turned a little to us. x, y: its middle."""
    p.head = int(x), int(y)
    p.poly("k", [(x - 7, y - 3), (x - 6, y - 12), (x + 0, y - 6)])
    p.poly("k", [(x + 1, y - 6), (x + 6.2, y - 12), (x + 7, y - 3)])
    p.ball("k", x, y, 8, 6.8)
    p.ball("k", x + 4, y + 2.4, 5.2, 3.8)
    p.light()
    ix, iy = int(x), int(y)
    p.put("i", (ix - 5, iy - 7), (ix - 5, iy - 8), (ix - 4, iy - 7), (ix + 4, iy - 8), (ix + 4, iy - 7), (ix + 5, iy - 7))
    for ex in (ix - 1, ix + 5):
        if eye == "open":
            p.put("y", (ex - 1, iy - 1), (ex, iy - 2), (ex + 1, iy - 1), (ex - 1, iy), (ex + 1, iy), (ex, iy + 1), (ex - 1, iy - 2), (ex + 1, iy - 2))
            p.put("p", (ex, iy - 1), (ex, iy))
        elif eye == "wide":
            p.put("y", *[(ex + a, iy + b) for a in (-1, 0, 1) for b in (-2, -1, 0, 1)])
            p.put("y", (ex, iy - 3), (ex, iy + 2))
            p.put("p", (ex, iy - 1), (ex, iy))
        elif eye == "happy":
            p.put("y", (ex - 1, iy), (ex, iy - 1), (ex + 1, iy))
        else:
            p.put("r", (ex - 1, iy), (ex, iy + 1), (ex + 1, iy))
    p.put("n", (ix + 2, iy + 2), (ix + 3, iy + 2))
    p.put("r", (ix + 1, iy + 4), (ix + 2, iy + 4), (ix + 4, iy + 4), (ix + 3, iy + 3))
    p.put("g", (ix - 7, iy + 2), (ix - 8, iy + 2), (ix - 7, iy + 4), (ix + 9, iy + 2), (ix + 10, iy + 2), (ix + 9, iy + 4), (ix + 10, iy + 5), (ix - 8, iy + 5))


def leg(p, x, y, a, b, c="k"):           # thigh and shin: the foot is at a, the knee pushed b
    fx, fy = x + a[0], a[1]
    p.line(c, [(x, y), ((x + fx) / 2 + b, (y + fy) / 2), (fx, fy - 1.8)], 5.4, 3.5)
    p.line(c, [(fx - 0.4, fy - 1.5), (fx + 1.8, fy - 1.5)], 3.2)


def walk(n, run=False):
    p = Pose()
    t = n / 8 * math.tau
    bob = 0.7 * math.sin(2 * t)
    y = 27 + bob
    if run:
        s = math.sin(t)
        y = 27 - 2 * max(0, math.cos(t))
        lift = max(0, math.cos(t)) * 5
        feet = [(-9 * s - 2, GROUND - lift), (-9 * s + 1, GROUND - lift), (9 * s + 3, GROUND - lift), (9 * s, GROUND - lift)]
    else:
        feet = []
        for ph in (0, math.pi, math.pi / 2 + math.pi, math.pi / 2):
            a = t + ph
            feet.append((5 * math.cos(a), GROUND - max(0, 3.2 * -math.sin(a))))
    tail = [(17, y - 2), (10, y - 1 + (0 if run else 3)), (5, y - 6 + (3 if run else 0)), (4, y - 14 + (6 if run else 0) + 1.5 * math.sin(t))]
    leg(p, 20, y + 3, feet[1], -1.5, "d")
    leg(p, 38, y + 3, feet[3], 1, "d")
    p.line("k", tail, 3.6, 3.0)
    p.ball("k", 29, y, 14, 7)
    p.ball("k", 20, y + 0.6, 7, 7.2)
    p.ball("k", 38, y + 0.4, 6.5, 7)
    p.line("k", [(38, y - 1), (46, y - 7)], 11, 9)
    leg(p, 19, y + 4, feet[0], -1.5)
    leg(p, 39, y + 4, feet[2], 1)
    p.light()
    side_head(p, 50, y - 9, "wide" if run else "open")
    p.ball("w", 44.4, y + 0.6, 2.7, 3.2, 25, over="kdr")      # the spot
    return p


def sit(tail=0, eye="open", wash=0):
    p = Pose()
    p.line("k", [(24, 40), (14, 41), (9, 37 - tail), (6 + tail, 31 - tail)], 4.0, 3.2)
    p.ball("k", 27, 34.5, 10.5, 8.8)                # haunches
    p.ball("k", 32, 27, 8, 13, -12)                 # back and chest
    p.line("k", [(35, 28), (36, 35), (36.5, 41.5)], 6, 4)
    p.line("k", [(29, 41.7), (24, 41.7)], 3.2)
    if not wash:
        p.line("k", [(38, 28), (40.5, 35), (40.5, 41.5)], 5.6, 4)
        p.line("k", [(40, 41.6), (43, 41.6)], 3.0)
    p.line("k", [(36, 41.6), (39, 41.6)], 3.0)
    p.light()
    p.line("d", [(24, 30), (21, 35), (25, 40)], 1.1, over="k")      # the edge of his thigh
    side_head(p, 39, 13 + (1 if wash else 0), eye)
    p.ball("w", 38.2, 23.9, 3.5, 3.9, 0, over="kdr")
    if wash:                                        # a paw at his mouth
        p.ball("k", 42, 25, 3.4, 5, over=".")
        up = 20 - (wash - 1) * 3
        p.line("d", [(38, 29), (46, 29), (46.5, up + 1)], 4.6, 4.2)
        p.ball("w", 38.2, 23.9, 3.5, 3.9, 0, over="k.")
        p.put("m", (44, up - 1), (45, up - 1), (44, up))
    return p


def bat(n):                             # up on his haunches, a paw at something over him
    p = Pose()
    p.line("k", [(22, 40), (13, 41), (7, 38), (5, 32 + n * 2)], 4.0, 3.2)
    p.ball("k", 26, 35, 10, 8.4)
    p.ball("k", 31, 27, 7.6, 13, 6)
    p.line("k", [(29, 41.7), (37, 41.7)], 3.4)
    p.line("k", [(34, 26), (39, 31), (42, 29)], 5, 3.8)     # the other paw, held in front
    a, b = ((47, 10), (43, 18)) if n == 0 else ((53, 20), (46, 22))
    p.line("k", [(34, 23), b, a], 5.6, 4.2)
    p.light()
    p.line("d", [(21, 31), (19, 36), (23, 40)], 1.1, over="k")
    p.ball("m", a[0], a[1] - 0.5, 1.2, 1.2, over="kdr")
    side_head(p, 33, 11 + n, "wide")
    p.ball("w", 32.5, 22.4, 3.3, 3.8, 0, over="kdr")
    return p


def stretch():
    p = Pose()
    p.line("k", [(16, 24), (10, 18), (9, 10), (13, 6)], 3.8, 3.0)
    leg(p, 20, 28, (1, GROUND), -1.5, "d")
    p.line("k", [(18, 25), (30, 30), (42, 37)], 13, 9)
    p.ball("k", 18, 25, 7.4, 7.6)
    leg(p, 16, 29, (0, GROUND), -1.5)
    p.line("k", [(40, 38), (50, 41.4), (57, 41.4)], 5, 3.4)
    p.light()
    side_head(p, 47, 31, "happy")
    p.ball("w", 41, 37.4, 2.6, 2.6, 20, over="kdr")
    return p


def leap(down=False):
    p = Pose()
    if down:
        p.line("k", [(16, 20), (10, 14), (9, 6), (12, 2)], 3.8, 3.0)
        p.line("k", [(17, 23), (28, 26), (40, 28)], 13, 12)
        for x, c in ((21, "d"), (17, "k")):
            leg(p, x, 26, (-5, 38), -1, c)
        for x, c in ((42, "d"), (39, "k")):
            leg(p, x, 30, (5, 42), 1, c)
        hx, hy, sx, sy = 49, 21, 44.6, 30.4
    else:
        p.line("k", [(14, 30), (8, 33), (3, 38), (2, 42)], 3.8, 3.0)
        for x, c in ((21, "d"), (17, "k")):
            p.line(c, [(x, 30), (x - 6, 35), (x - 12, 40)], 5.4, 3.4)
        p.line("k", [(18, 28), (29, 23), (40, 19)], 13, 12)
        for x, c in ((42, "d"), (39, "k")):
            p.line(c, [(x, 21), (x + 8, 20), (x + 14, 16)], 5, 3.4)
        hx, hy, sx, sy = 46, 12, 43.6, 21.6
    p.light()
    side_head(p, hx, hy, "wide")
    p.ball("w", sx, sy, 2.7, 2.9, over="kdr")
    return p


def nap(breath):
    p = Pose()
    p.ball("k", 31, 34.5 - breath * 0.5, 18, 8.6 + breath * 0.5)
    p.light()
    p.line("d", [(18, 32), (24, 28.5), (33, 28)], 1.1, over="k")
    p.line("d", [(14, 36), (17, 41), (30, 42), (39, 40.6)], 4.0, 3.4)
    p.line("r", [(16, 38.4), (22, 40.0), (30, 40.2), (37, 39)], 1.0, over="d")
    side_head(p, 41, 33, "shut")
    p.ball("w", 37.4, 39.0, 2.4, 1.9, over="kdr")
    return p


def flop(n):                            # on his back, paws in the air
    p = Pose()
    k = 2 if n else -2
    p.line("k", [(14, 38), (7, 40), (3, 37), (2, 32 + k)], 3.8, 3.0)
    p.ball("k", 27, 36, 15, 7)
    for x, a, c in ((18, -4, "d"), (35, 4, "d"), (22, -3, "k"), (32, 3, "k")):
        p.line(c, [(x, 34), (x + a / 2 + k / 2, 27), (x + a + k, 23 + abs(a) / 2)], 5, 3.6)
    p.light()
    p.ball("d", 27, 34, 8, 3, over="k")
    side_head(p, 46, 35, "happy")
    p.ball("w", 38.5, 33.4, 2.8, 2.6, over="kdr")
    return p


def eat(n):                             # at his fish: n bites gone
    p = Pose()
    p.line("k", [(12, 40), (5, 41), (2, 36), (4, 31 - n % 2)], 3.8, 3.0)
    p.ball("k", 17, 33, 11, 9.6)
    p.line("k", [(20, 31), (30, 32), (36, 33)], 14, 9)
    p.line("k", [(31, 33), (32, 41.6), (35, 41.6)], 4.6, 3.2)
    p.line("k", [(14, 41.6), (22, 41.6)], 3.2)
    p.light()
    p.line("d", [(14, 28), (11, 34), (16, 40)], 1.1, over="k")
    side_head(p, 41, 29 + n % 2, "happy" if n == 3 else "shut")
    p.ball("w", 35.2, 36.4, 2.5, 2.6, over="kdr")
    p.line("s", [(50, 38), (58, 41)], 2.2)                          # his fish: bones, then what is left on them
    p.poly("s", [(57, 40.5), (62, 36.5), (61.5, 43.5)])
    for x in (51, 54):
        p.line("s", [(x + 0.5, 37), (x - 0.5, 42)], 1.1)
    if n < 2:
        p.ball("b", 53 + n * 2.5, 40, 6 - n * 2.5, 3.1)
        p.ball("s", 53 + n * 2.5, 41.3, 4.6 - n * 2.2, 1.2)
    if n == 0:
        p.put("p", (49, 39))
    return p


POSES = [("WALK", [walk(n) for n in range(8)]), ("RUN", [walk(n, True) for n in range(8)]), ("SIT", [sit(0), sit(2)]), ("BLINK", [sit(0, "shut"), sit(2, "shut")]),
         ("HAPPY", [sit(0, "happy"), sit(2, "happy")]), ("WASH", [sit(0, "shut", 1), sit(0, "shut", 2)]), ("STRETCH", [stretch()]),
         ("LEAP", [leap()]), ("DROP", [leap(True)]), ("NAP", [nap(0), nap(1)]), ("FLOP", [flop(0), flop(1)]), ("EAT", [eat(n) for n in range(4)]), ("BAT", [bat(0), bat(1)])]


def pack(row):                          # "k5.3": runs, a letter and how many
    out, i = "", 0
    while i < len(row):
        j = i
        while j < len(row) and row[j] == row[i]:
            j += 1
        out += row[i] + (str(j - i) if j - i > 1 else "")
        i = j
    return out


def main(argv):
    if argv[1:2] == ["--sheet"]:
        all_ = [p for _, ps in POSES for p in ps]
        cols = 6
        im = Image.new("RGB", (cols * (W + 4) * 3, (len(all_) + cols - 1) // cols * (H + 4) * 3), (150, 130, 200))
        for i, p in enumerate(all_):
            for y, r in enumerate(p.rows()):
                for x, c in enumerate(r):
                    if c != ".":
                        v = COLOURS[c]
                        im.paste((v >> 16, v >> 8 & 255, v & 255), (((i % cols) * (W + 4) + x) * 3, (i // cols * (H + 4) + y) * 3,
                                                                   ((i % cols) * (W + 4) + x + 1) * 3, (i // cols * (H + 4) + y + 1) * 3))
        im.save(argv[2])
        return
    n, names, body = 0, [], []
    for name, ps in POSES:
        names.append("E_%s = %d" % (name, n))
        for p in ps:
            body.append('    /* %s */\n    "%s",' % (name.lower(), '"\n    "'.join(pack(r) + "|" for r in p.rows())))
            n += 1
    with open(argv[1], "w") as f:
        f.write("/* Edwin's pictures, made by tools/edwin.py: do not edit. A row to a line: a letter and how many, \"|\" ends it. */\n")
        f.write("enum { EW = %d, EH = %d, E_COUNT = %d, %s };\n" % (W, H, n, ", ".join(names)))
        f.write("static uint32_t edwin_colour(char c)\n{\n    switch (c) {\n")
        f.write("".join("    case '%s': return 0xff%06x;\n" % kv for kv in COLOURS.items()))
        f.write("    }\n    return 0;\n}\n")
        f.write("/* the middle of his head in each: for a hat */\nstatic const int8_t edwin_head[E_COUNT][2] = { %s };\n" % ", ".join("{ %d, %d }" % p.head for _, ps in POSES for p in ps))
        f.write("static const char *const edwin[E_COUNT] = {\n%s\n};\n" % "\n".join(body))


if __name__ == "__main__":
    main(sys.argv)
