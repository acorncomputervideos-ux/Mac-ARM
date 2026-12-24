#!/usr/bin/env python3
"""All the pictures of Death Keeps Time in one piece for play.h (original;
docs/TESSEL.md).    python3 apps/tessel/art.py OUT.bin"""
import os
import re
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cast    # noqa: E402
import props   # noqa: E402

PICTURES = "flat london square hall study drawing kitchen club clocks chemist lab river office station bedroom belfry studio shelter dressing morning cell theatre tube works bank aerodrome clockworks behind london5 title".split()
PROPS = "watch_p flask_p glass_p cake_p mono_p card_p trumpet_p cab_p parrot_p case_p chair_dead chair_empty noharm".split()
ITEMS = "watch telegram cocoa glass cake monocle drops report revolver key carbon harmonia order bbc sample blotter ticket bonds trumpet waybill card diary handbill hairpin penny plan pass".split()
FIGURES = ["t_side", "t_front", "t_back"] + cast.PEOPLE


def picture(name):
    """palette, dots, and for each dot the line in front of which it stands."""
    import rooms
    if name == "title":
        import title
        p = title.title()
    else:
        import rooms5
        p = getattr(rooms if hasattr(rooms, name) else rooms5, name)()
    v = p.finish()
    i, pal = rooms.quantise(v, 200)
    front = np.zeros(i.shape, np.uint8)
    for m, base in p.fronts:
        front[m] = np.maximum(front[m], int(base))
    more = bytes([max(int(p.polish[2] * 255) if p.polish else 0, p.wet), 0, 0, 0]) + p.lightmap().tobytes() + np.packbits(p.bare | (p.wet > 0), axis=1, bitorder="little").tobytes()       # how the floor shines, how the room lights people, and which dots of it are bare floor
    return i.astype(np.uint8), pal, front, v, getattr(p, "chair", None), more


def sprite(a, pal):
    """x, y, w, h and the dots, 0 for nothing, cut to size."""
    on = a[..., 3] > 0
    ys, xs = np.nonzero(on.any(1))[0], np.nonzero(on.any(0))[0]
    y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
    out = bytearray()
    for y in range(y0, y1):
        for x in range(x0, x1):
            out.append(pal[tuple(int(v) & 0xfc for v in a[y, x, :3])] if on[y, x] else 0)
    return struct.pack("<4h", x0, y0, x1 - x0, y1 - y0) + bytes(out)


def pack(sets):
    """One palette for a set of pictures: 255 colours at the most."""
    cols = sorted({tuple(int(v) & 0xfc for v in c[:3]) for a in sets for c in a.reshape(-1, 4) if c[3]})
    if len(cols) > 255:             # the nearest of 255
        from PIL import Image
        im = Image.fromarray(np.array(cols, np.uint8)[None])
        q = im.quantize(255, 0, kmeans=2)
        qp = np.array(q.getpalette()[:765]).reshape(-1, 3)
        pal = {c: 1 + int(k) for c, k in zip(cols, np.array(q).reshape(-1))}
        table = [tuple(v) for v in qp]
    else:
        pal, table = {c: 1 + k for k, c in enumerate(cols)}, cols
    head = bytes(3) + b"".join(bytes(int(v) for v in c) for c in table)
    head += bytes(768 - len(head))
    parts = [sprite(a, pal) for a in sets]
    at, offs = 768 + 2 + 4 * len(parts), []
    for q in parts:
        offs.append(at)
        at += len(q)
    return head + struct.pack("<H", len(parts)) + b"".join(struct.pack("<I", o) for o in offs) + b"".join(parts)


def cut(v, m):
    a = np.zeros(v.shape[:2] + (4,), np.uint8)
    a[..., :3] = np.clip(v, 0, 255)
    a[..., 3] = m * 255
    return a


# Letters that were hard to tell apart at this size, drawn again.
CLEAR = {
    "0": ".####.|##..##|##..##|##..##|##..##|##..##|##..##|.####.", "1": "..##|.###|####|..##|..##|..##|..##|..##", "2": ".####.|##..##|....##|...##.|..##..|.##...|##....|######",
    "3": ".####.|##..##|....##|..###.|....##|....##|##..##|.####.", "4": "...###|..####|.##.##|##..##|######|....##|....##|....##", "5": "######|##....|##....|#####.|....##|....##|##..##|.####.",
    "6": "..###.|.##...|##....|#####.|##..##|##..##|##..##|.####.", "7": "######|....##|....##|...##.|...##.|..##..|..##..|..##..", "8": ".####.|##..##|##..##|.####.|##..##|##..##|##..##|.####.",
    "9": ".####.|##..##|##..##|##..##|.#####|....##|...##.|.###..",
    "A": "..##..|.####.|##..##|##..##|######|##..##|##..##|##..##", "B": "#####.|##..##|##..##|#####.|##..##|##..##|##..##|#####.", "C": ".####.|##..##|##....|##....|##....|##....|##..##|.####.", "D": "####..|##.##.|##..##|##..##|##..##|##..##|##.##.|####..",
    "E": "#####|##...|##...|####.|##...|##...|##...|#####", "F": "#####|##...|##...|####.|##...|##...|##...|##...", "G": ".####.|##..##|##....|##....|##.###|##..##|##..##|.#####", "H": "##..##|##..##|##..##|######|##..##|##..##|##..##|##..##",
    "I": "##|##|##|##|##|##|##|##", "J": "...##|...##|...##|...##|...##|...##|##.##|.###.", "K": "##..##|##.##.|####..|###...|####..|##.##.|##..##|##..##", "L": "##...|##...|##...|##...|##...|##...|##...|#####",
    "M": "##...##|###.###|#######|##.#.##|##.#.##|##...##|##...##|##...##", "N": "##..##|###.##|######|######|##.###|##..##|##..##|##..##", "O": ".####.|##..##|##..##|##..##|##..##|##..##|##..##|.####.", "P": "#####.|##..##|##..##|##..##|#####.|##....|##....|##....",
    "Q": ".####.|##..##|##..##|##..##|##..##|##.###|.####.|....##", "R": "#####.|##..##|##..##|#####.|####..|##.##.|##..##|##..##", "S": ".####.|##..##|##....|.###..|...##.|....##|##..##|.####.", "T": "######|..##..|..##..|..##..|..##..|..##..|..##..|..##..",
    "U": "##..##|##..##|##..##|##..##|##..##|##..##|##..##|.####.", "V": "##..##|##..##|##..##|##..##|##..##|##..##|.####.|..##..", "W": "##...##|##...##|##...##|##.#.##|##.#.##|#######|###.###|##...##", "X": "##..##|##..##|.####.|..##..|..##..|.####.|##..##|##..##",
    "Y": "##..##|##..##|##..##|.####.|..##..|..##..|..##..|..##..", "Z": "######|....##|...##.|..##..|.##...|##....|##....|######",
    "a": "......|......|.####.|....##|.#####|##..##|##..##|.#####", "b": "##....|##....|#####.|##..##|##..##|##..##|##..##|#####.", "c": ".....|.....|.####|##...|##...|##...|##...|.####", "d": "....##|....##|.#####|##..##|##..##|##..##|##..##|.#####",
    "e": "......|......|.####.|##..##|######|##....|##...#|.####.", "f": ".###|##..|####|##..|##..|##..|##..|##..", "g": "......|......|.#####|##..##|##..##|##..##|.#####|....##|.####.", "h": "##....|##....|#####.|##..##|##..##|##..##|##..##|##..##",
    "i": "##|..|##|##|##|##|##|##", "j": "..##|....|..##|..##|..##|..##|..##|..##|###.", "k": "##...|##...|##.##|####.|###..|####.|##.##|##.##", "l": "##|##|##|##|##|##|##|##", "m": "........|........|#######.|##.##.##|##.##.##|##.##.##|##.##.##|##.##.##",
    "n": "......|......|#####.|##..##|##..##|##..##|##..##|##..##", "o": "......|......|.####.|##..##|##..##|##..##|##..##|.####.", "p": "......|......|#####.|##..##|##..##|##..##|#####.|##....|##....", "q": "......|......|.#####|##..##|##..##|##..##|.#####|....##|....##",
    "r": ".....|.....|##.##|####.|##...|##...|##...|##...", "s": ".....|.....|.####|##...|####.|..###|...##|####.", "t": ".##.|.##.|####|.##.|.##.|.##.|.##.|..##", "u": "......|......|##..##|##..##|##..##|##..##|##..##|.#####", "v": "......|......|##..##|##..##|##..##|##..##|.####.|..##..",
    "w": "........|........|##.##.##|##.##.##|##.##.##|##.##.##|#######.|.##.##..", "x": "......|......|##..##|.####.|..##..|..##..|.####.|##..##", "y": "......|......|##..##|##..##|##..##|##..##|.#####|....##|.####.", "z": ".....|.....|#####|..##.|.##..|##...|##...|#####",
    ".": "..|..|..|..|..|..|##|##", ",": "..|..|..|..|..|..|##|##|#.", ":": "..|..|##|##|..|..|##|##", "'": "##|##|#.", '"': "##.##|##.##|#..#.", "!": "##|##|##|##|##|..|##|##", "?": ".####.|##..##|....##|...##.|..##..|......|..##..|..##..",
    "-": "....|....|....|....|####", "(": ".##|##.|##.|##.|##.|##.|##.|.##", ")": "##.|.##|.##|.##|.##|.##|.##|##.",
}


def font():
    """96 letters, up to 16 dots wide and 14 high, from Ninefold Pixel."""
    out = {}
    for g in open(os.path.join(HERE, "../../third_party/fonts/ninefold-pixel-12.bdf"), encoding="latin-1").read().split("STARTCHAR")[1:]:
        c = int(re.search(r"ENCODING (-?\d+)", g)[1])
        if 32 <= c < 127:
            w, h, x, y = map(int, re.search(r"BBX (-?\d+) (-?\d+) (-?\d+) (-?\d+)", g).groups())
            d = int(re.search(r"DWIDTH (\d+)", g)[1])
            rows = [0] * 14
            for k, line in enumerate(g.split("BITMAP\n")[1].split("\n")[:h]):
                r = 10 - (y + h) + k
                for q in range(w):
                    if 0 <= r < 14 and 0 <= q + x < 16 and int(line[q], 16) > 7:
                        rows[r] |= 1 << (q + x)
            if chr(c) in CLEAR:
                g = CLEAR[chr(c)].split("|")
                rows = [0, 0] + [sum(1 << k for k, q in enumerate(row) if q == "#") for row in g]
                rows += [0] * (14 - len(rows))
                d = len(g[0]) + 1
            out[c] = struct.pack("<H14H", d, *rows)
    return b"".join(out[c] for c in range(32, 127))


def blob():
    with ProcessPoolExecutor(min(4, os.cpu_count() or 1)) as ex:
        made = dict(zip(PICTURES + ["chair_dead", "chair_empty", "noharm"], ex.map(picture, PICTURES + ["chair_dead", "chair_empty", "noharm"])))
    parts = []
    for n in PICTURES:
        i, pal, front, _, _, more = made[n]
        parts.append(bytes(pal.tobytes()) + bytes(600 - pal.size) + i.tobytes() + front.tobytes() + more)
    pr = props.props()
    base = made["study"][3]
    for n in PROPS:
        if n in pr:
            a = pr[n]
        elif n == "noharm":
            i, pal, _, v, _, _ = made[n]
            m = np.zeros(i.shape, bool)
            m[0:46, 188:232] = True
            a = cut(pal[i], m & (np.abs(v - base).sum(2) > 2))
        else:
            i, pal, _, v, m, _ = made[n]
            a = cut(pal[i], m)
        parts.append(pack([a]))
    it = props.items()
    parts.append(pack([it[n] for n in ITEMS]))
    fr = cast.frames()
    parts += [pack(fr[n]) for n in FIGURES]
    parts.append(font())
    import title
    parts.append(pack(title.alphabet()))
    import hall
    parts.append(hall.blob())       # the board of the parlour game: after everything, so that nothing else moves
    at, offs = 20 + 4 * len(parts), []
    out = b""
    for q in parts:
        q += b"\0" * (-len(q) % 4)
        offs.append(at)
        at += len(q)
        out += q
    return b"DKTA" + struct.pack("<IIII", len(parts), len(PICTURES), len(PROPS), len(FIGURES)) + b"".join(struct.pack("<I", o) for o in offs) + out


if __name__ == "__main__":
    b = blob()
    open(sys.argv[1], "wb").write(b)
    print(len(b), "bytes")
