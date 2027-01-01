#!/usr/bin/env python3
"""No Fault Found's pictures, in one file, and where each is in it (original).
    art.py OUTDIR      writes OUTDIR/art.bin and art.gen.h beside this"""
import os

from ega import *          # noqa: F401,F403
import cases
import eightbit
import people
import scenes

HERE = os.path.dirname(os.path.abspath(__file__))


class Half(Art):                                # the same drawings at half the size, drawn again and not squashed
    def __init__(self, w, h, c=NONE):
        super().__init__(w // 2, h // 2, c)

    def box(self, c, x, y, w, h):
        super().box(c, math.floor(x / 2), math.floor(y / 2), max(1, w / 2), max(1, h / 2))

    def poly(self, c, *p):
        super().poly(c, *[(x / 2, y / 2) for x, y in p])

    def round(self, c, x, y, w, h, r):
        super().round(c, x / 2, y / 2, w / 2, h / 2, r / 2)

    def ball(self, c, x, y, rx, ry=None):
        super().ball(c, x / 2, y / 2, rx / 2, (ry or rx) / 2)

    def line(self, c, *p, w=1):
        super().line(c, *[(x / 2, y / 2) for x, y in p], w=max(1, w / 2))

    def dots(self, *a):
        pass

    def text(self, *a, **k):
        pass


def logo(a, x, y, s, big, top, side):           # thick letters with a slab of shadow under them
    g = eightbit.glyphs()
    for depth in range(big + 2, -1, -1):
        for k, ch in enumerate(s):
            for r, row in enumerate(g[ch]):
                for q, v in enumerate(row):
                    if v:
                        px, py = x + (k * 8 + q) * big + depth, y + r * big + depth
                        a.box(side if depth else top(r), px, py, big, big)
    for k, ch in enumerate(s):                  # light along the top edges
        for r, row in enumerate(g[ch]):
            for q, v in enumerate(row):
                if v and not (r and g[ch][r - 1][q]):
                    a.box(WHITE, x + (k * 8 + q) * big, y + r * big, big, 1)


def title():
    a = Art(640, 400, K)
    a.box((K, NAVY, down(1.1, -.1)), 0, 0, 640, 262)
    for k in range(27):                         # a grid, as was the law
        t = k / 26
        a.line((NAVY, BLUE, .5), (320 + (t - .5) * 700, 262), (320 + (t - .5) * 2600, 400))
    for k in range(9):
        y = 262 + 138 * (k / 8) ** 1.9
        a.line((NAVY, BLUE, .5), (0, y), (640, y))
    top = lambda r: [(CYAN, WHITE, .6), (CYAN, WHITE, .3), CYAN, (CYAN, BLUE, .3), (CYAN, BLUE, .7), BLUE, (BLUE, PURPLE, .5), (MAGENTA, PURPLE, .4)][r]
    logo(a, 90, 22, "NO FAULT", 7, top, (PURPLE, NAVY, .4)), logo(a, 180, 88, "FOUND", 7, top, (PURPLE, NAVY, .4))
    c, _ = cases.mercat()
    c.rim(K)
    a.paste(c, 148, 158)
    a.round(K, 251, 176, 116, 88, 6), a.round((NAVY, K, .5), 253, 178, 112, 84, 5)     # its face
    a.ball(LIME, 285, 206, 6, 8), a.ball(LIME, 333, 206, 6, 8), a.line(LIME, (284, 242), (296, 232), (309, 229), (322, 232), (334, 242), w=4), a.line(LIME, (276, 194), (290, 190), w=3), a.line(LIME, (342, 194), (328, 190), w=3)
    p = Art(640, 400)
    for x, y, r in ((420, 164, 9), (434, 158, 12), (452, 158, 9), (466, 148, 13), (486, 144, 8), (500, 134, 10)):
        p.ball((GREY, WHITE, lit(.3, .3, -1.2, .9)), x, y, r, r * .8)
    a.paste(p, 0, 0)
    a.paste(scenes.cat(2), 486, 318)
    a.line((GREY, WHITE, .4), (70, 372), (128, 346), w=5), a.line(RED, (124, 348), (154, 334), w=10), a.line(YELLOW, (128, 344), (150, 334), w=2)
    return a


def all_art():
    out = [("SHOP", scenes.shop()), ("COUNTER", scenes.counter()), ("TILL", scenes.till()), ("PHONE0", scenes.phone()), ("PHONE1", scenes.phone(True)), ("BENCH", scenes.bench()), ("TITLE", title())]
    out += [("STREET%d" % k, scenes.street(k)) for k in range(3)] + [("CAT%d" % k, scenes.cat(k)) for k in range(5)]
    out += [("CAR%d" % k, scenes.car(c)) for k, c in enumerate(((RED, K, .1), (BLUE, CYAN, .3), (YELLOW, BROWN, .2), (GREEN, K, .2)))]
    spots = []
    for k, f in enumerate(cases.ALL):
        a, s = f()
        a.rim(K)
        spots.append(s)
        out.append(("CASE%d" % k, a))
    keep, cases.Art = cases.Art, Half
    for k, f in enumerate(cases.ALL):
        a, s = f()
        Art.ball(a, K, s[0] / 2 + s[2] / 4, s[1] / 2 + s[3] / 4, 1, 1)
        a.rim(K)
        out.append(("MINI%d" % k, a))
    cases.Art = keep
    out += [("BOARD%d" % k, scenes.board(c, t, k + 1)) for k, (c, t) in enumerate((((GREEN, K, .3), (GREY, WHITE, .4)), ((BROWN, K, .25), (DARK, K, .3)), ((NAVY, K, .1), (GREY, WHITE, .7))))]
    out += [("WHO%d" % k, people.make(n)) for k, n in enumerate(people.ALL)]
    for k in range(12):
        out += [("PART%d_%d" % (k, b), scenes.part(k, b)) for b in range(3)]
    return out, spots


def make(where):
    os.makedirs(where, exist_ok=True)
    art, spots = all_art()
    data, pos = bytearray(), []
    for n, a in art:
        pos.append((len(data), a.w, a.h))
        data += a.a.tobytes()
    open(os.path.join(where, "art.bin"), "wb").write(data)
    g = eightbit.glyphs()
    h = "/* Made by art.py. */\nenum { " + ", ".join("A_" + n for n, _ in art) + ", ARTS, ART_BYTES = %d };\n" % len(data)
    h += "static const struct { uint32_t at; int16_t w, h; } arts[ARTS] = {\n" + "".join("    { %d, %d, %d },\n" % p for p in pos) + "};\n"
    h += "static const int16_t screens[8][4] = { " + ", ".join("{ %d, %d, %d, %d }" % tuple(s) for s in spots) + " };\n"
    h += "static const uint8_t letter8[95][8] = {\n" + "".join("    { " + ", ".join("0x%02x" % sum(v << (7 - q) for q, v in enumerate(r)) for r in g[chr(c)]) + " },\n" for c in range(32, 127)) + "};\n"
    p = os.path.join(HERE, "art.gen.h")
    if not os.path.exists(p) or open(p).read() != h:
        open(p, "w").write(h)
    return dict(art)


if __name__ == "__main__":
    a = make(sys.argv[1])
    print(os.path.getsize(os.path.join(sys.argv[1], "art.bin")))
    if len(sys.argv) > 2:
        a["TITLE"].image().convert("RGB").resize((1280, 800), 0).save(sys.argv[2])
