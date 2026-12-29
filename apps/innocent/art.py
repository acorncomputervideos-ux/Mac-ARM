#!/usr/bin/env python3
"""The pictures and the rooms of It Was Like That, as its program reads them.

    art.py OUT.bin OUT.h [ROOMS_DIR]    write them (needs Pillow and numpy)
"""
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common"), os.path.join(HERE, "..", "..", "tools")]
import bed  # noqa: E402
import cat  # noqa: E402
import rooms  # noqa: E402
import things  # noqa: E402
from pen import bundle, font  # noqa: E402
from scene import Scene, rgb  # noqa: E402

INK = things.INK


def still(p):                                   # a Scene as it is by day, with room round it for its outline
    a = np.zeros((p.h, p.w, 4), np.uint8)
    a[:, :, :3], a[:, :, 3] = np.round(p.day() / 5) * 5 // 1, p.a * 255
    return a


def small(w, h, draw, line=True):
    p = Scene(w, h, True)
    draw(p)
    if line:
        p.outline(INK)
    return still(p)


def bowl(full):
    def f(p):
        p.oval(4, 6, 24, 8, 0x3c70b8, -1.6)
        if full:
            p.oval(5, 3, 22, 9, 0x9a5834), [p.oval(x, y, 5, 4, 0xb87044, s) for x, y, s in ((8, 4, 0), (13, 2, .8), (18, 4, 0), (12, 6, -.5))]
        p.poly([(2, 9), (30, 9), (27, 17), (5, 17)], 0x3c70b8, .2), p.lit(2, 9, 28, 1, 1.6), p.lit(23, 10, 6, 8, -1.2)
        for x, y in ((14, 11), (16, 11), (13, 13), (14, 13), (15, 13), (16, 13), (17, 13), (14, 14), (15, 14), (16, 14), (12, 11), (18, 11)):
            p.dot(0xf4f0e4, (x, y))
    return small(33, 19, f)


def carton(p):                                  # far too small
    c = 0xc99a5e
    p.poly([(6, 4), (30, 4), (30, 9), (6, 9)], c, -3), p.box(4, 8, 29, 12, c), p.lit(4, 8, 29, 1, 1.4), p.lit(4, 19, 29, 1, -1.4), p.box(16, 8, 4, 12, c, -1)
    p.poly([(4, 8), (0, 11), (1, 13), (4, 10)], c, 1), p.poly([(32, 8), (36, 11), (35, 13), (32, 10)], c, -1)
    p.line([(10, 12), (8, 12), (8, 14), (10, 14), (10, 16), (8, 16)], c, -2.4)


def chicken(p):
    c = 0xc87430
    p.oval(0, 16, 42, 8, 0xe8ecf4), p.lit(4, 21, 34, 2, -1.2)
    p.oval(5, 3, 28, 18, c), p.oval(22, 7, 14, 12, c, .3), p.line([(33, 11), (40, 6)], 0xf4ecd8, 0, 3), p.oval(38, 3, 5, 5, 0xf4ecd8), p.oval(10, 10, 14, 9, c, -1), p.lit(9, 5, 14, 2, 1.6), p.dot(0xffe0a8, (12, 6), (13, 6), (26, 9))
    for x in (4, 9, 31):
        p.oval(x, 17, 6, 4, 0x58a048)


def hairball(p):
    p.oval(1, 2, 15, 7, 0x4a4458), p.lit(4, 2, 7, 2, 1.4), p.line([(0, 6), (4, 4), (9, 7), (15, 3)], 0x4a4458, -1.8), p.dot(0x9ac070, (11, 6), (12, 6), (3, 7))


def pawmark(c, s=0):
    def f(p):
        p.oval(4, 6, 8, 7, c, s), p.oval(1, 4, 4, 5, c, s), p.oval(4, 1, 4, 5, c, s), p.oval(8, 1, 4, 5, c, s), p.oval(11, 4, 4, 5, c, s)
        if s >= 0:
            p.dot(0xffffff, (5, 2), (9, 2), (6, 8))
    return small(17, 15, f)


def flakes(p):                                  # what is left of the crisps, and the bag on its side
    p.poly([(2, 5), (24, 3), (26, 15), (3, 16)], 0x2f9a5c, -.2), p.box(9, 5, 9, 10, 0xf8dc48), p.box(1, 4, 3, 12, 0x2f9a5c, 1), p.lit(4, 13, 20, 2, -1.4)
    for x, y in ((26, 11), (31, 13), (36, 11), (41, 13), (33, 9), (29, 14)):
        p.oval(x, y, 7, 4, 0xf4c040, .3), p.lit(x + 2, y, 1, 4, -1.4), p.lit(x + 4, y, 1, 4, -1.4)


def logo():
    glyphs = {"I": ("###", ".#.", ".#.", ".#.", ".#.", ".#.", "###"), "T": ("#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."), "W": ("#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"),
              "A": (".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"), "S": (".####", "#....", "#....", ".###.", "....#", "....#", "####."), "L": ("#....", "#....", "#....", "#....", "#....", "#....", "#####"),
              "K": ("#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"), "E": ("#####", "#....", "#....", "####.", "#....", "#....", "#####"), "H": ("#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#")}
    z = 6
    tilt = dict(enumerate([0, 2, 0, 0, -1, 1, 0, 0, 1, 0, -2, 0, 0, 1, 0, 9]))
    p = Scene(416, 76, True)
    x, k = 6, 0
    for ch in "IT WAS LIKE THAT":
        if ch == " ":
            x, k = x + 14, k + 1
            continue
        g, off = glyphs[ch], tilt.get(k, 0)
        lean = .34 if k == 15 else 0            # the last one is on its way off
        for j, row in enumerate(g):
            for i, c in enumerate(row):
                if c == "#":
                    a, b = x + i * (z - 1) - lean * j * z + (14 if lean else 0), 10 + j * z + off + lean * i * z
                    q = [(a, b), (a + z - 1.6, b + lean * z), (a + z - 1.6 - lean * z, b + z), (a - lean * z, b + z - lean * 2)]
                    p.poly(q, 0xffe070 if j < 3 else 0xffb84c, .8 - j * .28)
        x, k = x + len(g[0]) * (z - 1) + 4, k + 1
    p.outline(0x5a2430), p.outline(0x5a2430)
    s = Scene(p.w, p.h, True)
    s.a[3:, 2:] = p.a[:-3, :-2]
    s.c[s.a] = rgb(0x140c20)
    s.c[p.a], s.s[p.a] = p.c[p.a], p.s[p.a]
    s.a |= p.a
    return still(s)


def every():
    out = [("FONT", font(True))]
    out += [("C_" + n, [p.a for p in ps]) for n, ps in cat.every()]
    out += [("T_" + n, [still(things.thing(w, h, d))]) for n, w, h, d, *_ in things.THINGS]
    out += [(n, [still(p) for p in ps]) for n, ps in things.humans() + bed.beds()]
    out += [("BOWL", [bowl(False), bowl(True)]), ("CARTON", [small(38, 22, carton)]), ("CHICKEN", [small(46, 26, chicken)]), ("HAIRBALL", [small(18, 11, hairball)]),
            ("PAWMARK", [pawmark(0x4c4668, -1), pawmark(0xffc84c)]), ("FLAKES", [small(50, 19, flakes)]), ("LOGO", [logo()])]
    return out


def header(names, total):
    s = "/* Made by apps/innocent/art.py: do not edit. */\n#pragma once\n#include <stdint.h>\nenum { P_COUNT = %d };\n" % total
    s += "enum {\n%s};\n" % "".join("    P_%s = %d,\n" % n for n in names)
    s += "struct thing_info { uint8_t w, h, points, noise, lands; uint32_t bit[2]; };\nenum { %s, KINDS };\n" % ", ".join("K_" + t[0] for t in things.THINGS)
    return s + "static const struct thing_info thing_info[KINDS] = {\n%s};\n" % "".join("    { %d, %d, %d, %d, %d, { 0x%06x, 0x%06x } },\n" % (w, h, pts, n, how, *bits) for _, w, h, _, bits, pts, n, how in things.THINGS)


# ---- a room's file: shorts, words, then dots ----
KINDS = {t[0]: i for i, t in enumerate(things.THINGS)}
SPECIAL = {n: i for i, n in enumerate(("SCRATCH", "STEAL", "UNROLL", "KEYS", "SHAKE"))}
TASK = {n: i for i, n in enumerate(("BREAK", "THING", "SPECIAL", "INNOCENT", "FED", "DOT", "CRISPS", "CHAIN", "HAIR", "ZOOM"))}


def room(p, lamps, d=None):
    """shorts: how many shorts there are, how many bytes of words, w, h, lamps, their colours (r, g, b); then the place"""
    sh, words = [p.w, p.h, len(lamps)], b""
    for _, c in lamps:
        sh += [c >> 16, c >> 8 & 255, c & 255]
    if d:
        sh += [d["door"], d["box"], d["bowl"], *d["crisps"], *d["nap"], SPECIAL[d["special"][0]], *d["special"][1:], len(d["ledges"]), len(d["things"])]
        for q in d["ledges"]:
            sh += q
        for t, x, y in d["things"]:
            sh += [KINDS[t], x, y]
        for k, n, _ in d["tasks"]:
            sh += [TASK[k], KINDS[n] if k == "THING" else n]
        words = b"".join(t.encode("ascii") + b"\0" for t in [d["name"]] + [t for *_, t in d["tasks"]])
    words += b"\0" * (-(len(words) + 2 * (len(sh) + 2)) % 4)
    from scene import BAYER
    yy, xx = np.mgrid[0:p.h, 0:p.w]
    b = BAYER[yy & 3, xx & 3]
    out = struct.pack(">%dh" % (len(sh) + 2), len(sh) + 2, len(words), *sh) + words
    out += np.round(p.day()).astype(np.uint8).tobytes() + np.round(p.g * 255).astype(np.uint8).tobytes()
    for f, _ in lamps:
        out += np.clip(np.floor(np.clip(f, 0, 1) * 7 + b * .55 + .2), 0, 8).astype(np.uint8).tobytes()
    return out


def all_rooms():
    return [room(*rooms.upstairs())] + [room(*f()) for _, f in rooms.ROOMS]


def blob():
    return bundle(every())


if __name__ == "__main__":
    b, names = blob()
    open(sys.argv[1], "wb").write(b)
    open(sys.argv[2], "w").write(header(names, struct.unpack(">I", b[:4])[0]))
    if len(sys.argv) > 3:
        for i, r in enumerate(all_rooms()):
            open(os.path.join(sys.argv[3], "room%d.bin" % i), "wb").write(r)
