"""Square Go's pictures (original): eight fighters, eight places, what flies,
and the title. "python3 art.py FILE HEADER" writes the file the program
carries and its art.gen.h; "--sheet DIR" pictures to look at."""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "common"), HERE]
import fighters  # noqa: E402
import places  # noqa: E402
from fighters import INK, OX, OY, Fast, head, prop, shades  # noqa: E402
from pen import bundle, cv, rgb  # noqa: E402
from places import BAYER, between, few, ramp, solid  # noqa: E402


def lit(p, c, x, y, rx, ry=None, turn=0):
    ry = ry or rx
    lo, _, hi = shades(c)
    p.ball(INK, x, y, rx + 1.2, ry + 1.2, turn), p.ball(lo, x, y, rx, ry, turn), p.ball(c, x - rx * .12, y - ry * .16, rx * .84, ry * .8, turn), p.ball(hi, x - rx * .34, y - ry * .42, rx * .34, ry * .26, turn)


def flying():
    out = []
    for f in range(2):                          # a mint
        p = Fast(20, 14)
        lit(p, 0xffffff, 10, 7, 5.4)
        for i in range(3):
            a = i * 2.09 + f
            p.line(0xe83850, [(10, 7), (10 + 5 * math.cos(a), 7 + 5 * math.sin(a))], 1.8)
        p.poly(INK, [(4, 7), (0, 2), (0, 12)]), p.poly(0xc0e8f8, [(4, 7), (1, 3.6), (1, 10.4)]), p.poly(INK, [(16, 7), (20, 2), (20, 12)]), p.poly(0xc0e8f8, [(16, 7), (19, 3.6), (19, 10.4)])
        out.append(p)
    for c, d in ((0xf0e4a8, 0xfff8d8), (0xa8a8b4, 0xd0d0dc)):              # mash; cement
        for f in range(2):
            p = Fast(26, 24)
            for a, b, r in ((13, 12, 8), (7, 9 + f * 3, 5), (19, 10 - f * 2, 5), (12, 18 - f, 5), (16, 5 + f, 3.4)):
                p.ball(INK, a, b, r + 1.2)
            for a, b, r in ((13, 12, 8), (7, 9 + f * 3, 5), (19, 10 - f * 2, 5), (12, 18 - f, 5), (16, 5 + f, 3.4)):
                p.ball(cv(c, INK, .25), a, b, r)
            for a, b, r in ((13, 11, 7), (7, 8 + f * 3, 4), (19, 9 - f * 2, 4), (12, 16 - f, 4)):
                p.ball(c, a, b, r)
            p.ball(d, 10, 8, 3, 2), p.ball(d, 18, 8 - f, 1.6)
            out.append(p)
    for f in range(2):                          # WHEESHT
        p = Fast(74, 32)
        for g, c in ((1.2, INK), (0, 0xffffff)):
            p.ball(c, 37, 13, 34 + g + f, 11 + g), p.poly(c, [(12 - g, 18), (26 + g, 20), (7 - g, 31 + g)])
        q = places.wide("WHEESHT!")
        places.say(p, 37 - q // 2, 6, "WHEESHT!", 0xc02040)
        out.append(p)
    for f in range(2):                          # a haggis, at speed
        p = Fast(28, 22)
        lit(p, 0xa87850, 14, 11, 10.4, 7.6, f * 50)
        for i in range(5):
            a = i * 1.3 + f * .9
            p.ball(0x704828, 14 + 5.6 * math.cos(a), 11 + 4 * math.sin(a), 1)
        a = f * .87
        p.ball(INK, 14 + 10.6 * math.cos(a), 11 + 9 * math.sin(a), 2.8), p.ball(0xe8d0a0, 14 + 10.6 * math.cos(a), 11 + 9 * math.sin(a), 1.7)
        out.append(p)
    for f in range(2):                          # a hairball
        p = Fast(22, 20)
        rs = np.random.RandomState(f)
        for i in range(22):
            a = i * math.tau / 22 + f * .1
            p.line(INK, [(11, 10), (11 + rs.uniform(7, 9.6) * math.cos(a), 10 + rs.uniform(6, 9) * math.sin(a))], 1.6)
        p.ball(0x484058, 11, 10, 6.6), p.ball(0x6c6480, 9.6, 8.4, 4), p.ball(0x98c868, 12, 12, 2.4, 1.6), p.ball(0x9890b0, 8.4, 7, 1.4)
        out.append(p)
    for f in range(2):                          # a small car, in a hurry
        p = Fast(74, 44)
        p.poly(INK, [(1, 20), (15, 18), (23, 5), (49, 5), (57, 18), (71, 21), (73, 36), (1, 36)]), p.poly(0xe03840, [(2.4, 21), (16, 19), (24, 6.4), (48, 6.4), (56, 19.4), (70, 22), (71.6, 34.6), (2.4, 34.6)])
        p.poly(0xa81c30, [(2.4, 29), (71, 29), (71.6, 34.6), (2.4, 34.6)]), p.line(0xf87870, [(4, 22), (16, 20.4)], 1.4), p.line(0xf87870, [(56, 20.6), (69, 23)], 1.4), p.line(0xf87870, [(25, 7.4), (47, 7.4)], 1.4)
        p.poly(INK, [(21, 19), (27, 9), (35, 9), (35, 19)]), p.poly(0xa8e0f8, [(22.6, 18), (27.6, 10), (34, 10), (34, 18)]), p.poly(INK, [(37, 19), (37, 9), (46, 9), (52, 19)]), p.poly(0xa8e0f8, [(38, 18), (38, 10), (45.4, 10), (50.4, 18)])
        p.ball(0xf8f0a0, 69, 26, 3, 3.6), p.box(0xf0f0f8, 66, 32, 8, 3), p.box(0xf0f0f8, 0, 32, 6, 3), p.ball(INK, 44, 15, 3, 4), p.ball(0xf4c8a0, 44, 14, 2, 2.6)
        for x in (17, 56):
            p.ball(INK, x, 35, 8), p.ball(0x484858, x, 35, 6.4), p.ball(0xd0d4e4, x, 35, 3.6)
            for i in range(3):
                a = i * 2.09 + f * .9
                p.line(INK, [(x, 35), (x + 3.4 * math.cos(a), 35 + 3.4 * math.sin(a))], 1)
        out.append(p)
    for f in range(2):                          # a barrow, full, let go of
        p = Fast(70, 44)
        for i, (a, b) in enumerate(((20, 12), (30, 8), (40, 11), (48, 14), (26, 15), (36, 16))):
            p.poly(INK, [(a - 8, b - 4), (a + 7, b - 5.4), (a + 8, b + 4), (a - 7, b + 5)]), p.poly((0xc86040, 0xd87850)[i % 2], [(a - 6.6, b - 3), (a + 6, b - 4.2), (a + 6.8, b + 3), (a - 6, b + 3.8)])
        p.poly(INK, [(8, 13), (62, 13), (52, 33), (20, 33)]), p.poly(0x389858, [(10, 14.4), (60, 14.4), (51, 31.6), (21, 31.6)]), p.poly(0x60c078, [(10, 14.4), (60, 14.4), (59, 17), (11.4, 17)]), p.poly(0x286c44, [(42, 17), (59, 17), (51, 31.6), (42, 31.6)])
        p.line(INK, [(0, 20), (22, 30), (58, 36)], 3.6), p.line(0x9098ac, [(0, 20), (22, 30), (58, 36)], 1.6)
        p.ball(INK, 58, 34, 8.4), p.ball(0x585868, 58, 34, 6.4), p.ball(0xd0d4e4, 58, 34, 2.6), p.line(INK, [(58, 34), (58 + 5 * math.cos(f), 34 + 5 * math.sin(f))], 1.4)
        out.append(p)
    # what comes down: bags, dumplings, books, cabers
    for f in range(2):
        p = Fast(44, 44)
        prop(p, "bag", (22 - 16 * math.cos(1.2 + f * 1.4), 22 - 16 * math.sin(1.2 + f * 1.4)), math.degrees(1.2 + f * 1.4), 1)
        out.append(p)
    for f in range(2):
        p = Fast(26, 24)
        lit(p, 0xf0dca8, 13, 13, 10, 8.6, f * 20), p.line(0xb89058, [(8, 14), (12, 16 - f * 2), (17, 13)], 1), p.ball(0x68a048, 15, 9 + f * 3, 1), p.ball(0x68a048, 9, 17 - f * 2, 1)
        out.append(p)
    for f in range(2):
        p = Fast(34, 34)
        prop(p, "book", (17 - 7 * math.cos(.5 + f), 17 - 7 * math.sin(.5 + f)), math.degrees(.5 + f), 1.2)
        out.append(p)
    for f in range(2):
        p = Fast(36, 92)
        a = .06 if f else -.06
        x0, x1 = 18 - 40 * a, 18 + 40 * a
        p.line(INK, [(x0, 11), (x1, 81)], 19), p.line(0x5c3820, [(x0, 11), (x1, 81)], 16.6), p.line(0x8c5c38, [(x0 + 1.4, 10), (x1 + 1.4, 80)], 13), p.line(0xb88050, [(x0 + 4, 9), (x1 + 4, 78)], 3)
        for i in range(6):
            p.line(0x5c3820, [(x0 - 4 + i % 3 * 3, 16 + i * 11), (x0 - 4 + i % 3 * 3, 23 + i * 11)], 1.2)
        p.ball(INK, x1, 81, 9.4, 6), p.ball(0xe8c088, x1, 81.4, 8, 4.6), p.ball(0xb88850, x1, 81.4, 5, 2.8), p.ball(0xe8c088, x1, 81.4, 3, 1.6)
        out.append(p)
    return out


def star(r, n, c0, c1, c2, turn, inner=.42):
    m = int(r * 2 + 8)
    p = Fast(m, m)
    for k, c in ((1.16, INK), (1, c0), (.72, c1), (.42, c2)):
        p.poly(c, [(m / 2 + (r if i % 2 == 0 else r * inner) * k * math.cos(turn + i * math.pi / n), m / 2 + (r if i % 2 == 0 else r * inner) * k * math.sin(turn + i * math.pi / n)) for i in range(2 * n)])
    return p


def bangs():
    out = [star(r, 6, 0xf87020, 0xf8d030, 0xffffff, .2 + i * .4) for i, r in enumerate((8, 12, 10))]
    out += [star(r, 8, 0xe82840, 0xf8a020, 0xfff8c0, i * .3, .5) for i, r in enumerate((14, 22, 18))]
    out += [star(r, 4, 0x3878e0, 0x90d0ff, 0xffffff, .4 + i * .5, .34) for i, r in enumerate((9, 13, 11))]
    for f in range(3):                          # dust
        p = Fast(30, 16)
        for a, b, r in ((8, 10, 5), (15, 7, 5.4), (22, 10, 4.4)):
            r = r * (1, .9, .55)[f]
            b -= f * 2
            p.ball(0xb8a898, a + (a - 15) * f * .16, b, r), p.ball(0xe8dccc, a + (a - 15) * f * .16 - .8, b - 1, r * .7)
        out.append(p)
    for f in range(2):                          # what goes round his head
        p = star(4.6, 5, 0xf8b020, 0xf8e860, 0xffffff, -math.pi / 2 + f * .6, .45)
        out.append(p)
    return out


def splats():
    """what is left of the things thrown"""
    out = []
    for c in (0xf0e4a8, 0xa8a8b4, 0xffffff, 0x6c6480):
        for f in range(2):
            p = Fast(36, 36)
            rs = np.random.RandomState(5)
            for g, cc in ((1.2, INK), (0, c)):
                rs = np.random.RandomState(5)
                for i in range(9):
                    a, r = i * .7, rs.uniform(5, 9) + f * 5
                    p.ball(cc, 18 + r * math.cos(a), 18 + r * math.sin(a), max(rs.uniform(2, 4.4) - f * 1.4, .8) + g)
                if not f:
                    p.ball(cc, 18, 18, 7 + g)
            out.append(p)
    return out


TINT = (0xa03868, 0xd8b020, 0x3c80b0, 0x486838, 0x9c3848, 0xc06820, 0x286878, 0x58489c)


def face(w):
    """a portrait, 44 x 44"""
    p = Fast(44, 44)
    ramp(p, 0, 0, 44, 44, between(cv(TINT[w], 0xffffff, .45), cv(TINT[w], INK, .4), 6))
    q = Fast(44, 44)
    d = fighters.WHO[w]
    sh = shades(d["top"])
    q.ball(INK, 19, 47, 21, 13.4), q.ball(sh[0], 19, 47, 19.6, 12), q.ball(sh[1], 22, 47.6, 17, 11)
    if d["style"] == "cat":
        q.ball(0xffffff, 24, 41, 6, 6)
    head(q, d, 19, 23 + (2 if d["style"] in ("flowers", "plait", "cat") else 0), 1.42, "calm" if w != 7 else "smug", 0)
    see = q.a[:, :, 3] > 0
    p.a[see] = q.a[see]
    p.a[0], p.a[-1], p.a[:, 0], p.a[:, -1] = [rgb(INK) + (255,)] * 4
    return few(p, 120)


def bust(w, how):
    """who meets whom: 116 x 126"""
    n, m = 116, 126
    pose = ("idle1", "huff0", "hurt0")[how]
    p, _ = fighters.fighter(w, pose, 2.0, (260, 330, 118, 268))
    top = int(268 - 2 * 92 * fighters.WHO[w]["tall"] - 8)
    a = p.a[top:top + m, 60:60 + n].copy()
    p = Fast(n, m)
    p.a = a
    return few(p, 160)


GLYPHS = {"S": [[(10, 3), (8, 1), (3, 1), (1, 3), (1, 5.4), (3, 7), (8, 7), (10, 8.8), (10, 11), (8, 13), (3, 13), (1, 11)]], "Q": [[(3, 1), (8, 1), (10, 3), (10, 11), (8, 13), (3, 13), (1, 11), (1, 3), (3, 1)], [(6.4, 9), (11.6, 15)]],
          "U": [[(1, 1), (1, 11), (3, 13), (8, 13), (10, 11), (10, 1)]], "A": [[(1, 13), (1, 5), (5.5, 1), (10, 5), (10, 13)], [(1, 9), (10, 9)]], "R": [[(1, 13), (1, 1), (8, 1), (10, 3), (10, 5.6), (8, 7.4), (1, 7.4)], [(5.4, 7.4), (10.4, 13)]],
          "E": [[(9, 1), (1, 1), (1, 13), (9, 13)], [(1, 7), (7.4, 7)]], "G": [[(10, 3), (8, 1), (3, 1), (1, 3), (1, 11), (3, 13), (8, 13), (10, 11), (10, 7.4), (6, 7.4)]], "O": [[(3, 1), (8, 1), (10, 3), (10, 11), (8, 13), (3, 13), (1, 11), (1, 3), (3, 1)]],
          "!": [[(2, 1), (2, 8)], [(2, 12.6), (2, 13)]]}


def logo():
    """SQUARE, and a very large GO!, leaning into it"""
    w, h = 300, 118
    p = Fast(w, h)

    def word(text, k, x, y0, slant):
        out = []
        for c in text:
            for st in GLYPHS[c]:
                out.append([((x + a) * k + (13 - b) * k * slant, y0 + b * k) for a, b in st])
            x += 14.4 if c != "!" else 6
        return out

    def straight(c, pts, t, over=None):
        for a, b in zip(pts, pts[1:]):
            p.line(c, [a, b], t, None, over)

    def paint(lines, t, cols, edge):
        for d in range(7):
            for s in lines:
                straight(INK, [(x + d * .7, y + d) for x, y in s], t + 6)
        for d in range(5, 0, -1):
            for s in lines:
                straight(edge, [(x + d * .7, y + d) for x, y in s], t)
        for s in lines:
            straight(cols[0], s, t)
        ys, xs = np.mgrid[0:h, 0:w]
        m = np.all(p.a[:, :, :3] == rgb(cols[0]), 2) & (p.a[:, :, 3] > 0)
        y0, y1 = ys[m].min(), ys[m].max()
        q = np.clip(np.floor((ys - y0) / (y1 - y0) * (len(cols) - 1) + BAYER[ys % 4, xs % 4]), 0, len(cols) - 1).astype(int)
        p.a[m, :3] = np.array([rgb(c) for c in cols], np.uint8)[q][m]
        up = m & ~np.vstack([np.zeros((2, w), bool), m[:-2]])
        p.a[up, :3] = 255
    paint(word("SQUARE", 2.55, 3.4, 8, .16), 8.4, between(0xf8f8ff, 0x58a8f0, 7), 0x204898)
    paint(word("GO!", 4.5, 17.6, 50, .16), 14, between(0xfff080, 0xf03018, 9), 0x8c1428)
    return p


def crowd():
    return [places.watcher(k, u).a for k in range(6) for u in (0, 1)]


def every():
    figs, off, hits = [], [], []
    for w in range(8):
        for nm in fighters.NAMES:
            p, hit = fighters.fighter(w, nm)
            a, x, y = fighters.cropped(p)
            figs.append(a), off.append((x - OX, y - OY)), hits.append(tuple(int(round(v)) for v in hit))
    named = [("FIG", figs), ("BACK", [few(f(), 220).a for f in places.PLACES]), ("FLOOR", [few(places.floor(k), 80).a for k in range(8)]), ("CROWD", crowd()), ("FLY", [q.a for q in flying()]), ("BANG", [q.a for q in bangs()]),
             ("SPLAT", [q.a for q in splats()]), ("FACE", [face(w).a for w in range(8)]), ("BUST", [bust(w, h).a for w in range(8) for h in range(3)]), ("LOGO", [logo().a]), ("FONT", places.FONT)]
    return named, off, hits


def blob():
    return bundle(every()[0])


if __name__ == "__main__":
    named, off, hits = every()
    if sys.argv[1] == "--sheet":
        d = sys.argv[2]
        for name, ps in named:
            if name in ("FONT", "FIG", "BACK", "FLOOR"):
                continue
            cols = min(12 if name != "BUST" else 9, len(ps))
            w, h = max(q.shape[1] for q in ps) + 2, max(q.shape[0] for q in ps) + 2
            im = Image.new("RGB", (cols * w, -(-len(ps) // cols) * h), (90, 160, 90))
            for i, q in enumerate(ps):
                a = Image.fromarray(q, "RGBA")
                im.paste(a, (i % cols * w, i // cols * h), a)
            im.save("%s/%s.png" % (d, name))
    else:
        data, names = bundle(named)
        open(sys.argv[1], "wb").write(data)
        n = len(fighters.NAMES)
        s = "/* Made by apps/squarego/art.py: do not edit. */\nenum { " + ", ".join("P_%s = %d" % q for q in names) + ", P_COUNT = %d };\n" % struct.unpack(">I", data[:4])[0]
        s += "enum { " + ", ".join("F_" + q.upper() for q in fighters.NAMES) + ", POSES };\n"
        for nm, t in (("fig_at", off), ("fig_hit", hits)):              # from the feet, looking right
            s += "static const int16_t %s[8][POSES][2] = {\n" % nm
            for w in range(8):
                s += "    { " + ", ".join("{ %d, %d }" % v for v in t[w * n:w * n + n]) + " },\n"
            s += "};\n"
        if len(sys.argv) > 2:
            open(sys.argv[2], "w").write(s)
        print("square go art: %d KB" % (len(data) // 1024))
