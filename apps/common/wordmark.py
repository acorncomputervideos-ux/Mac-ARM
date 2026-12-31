"""Names of games, as they would be on a box (original): flat solid letters with
a hard edge and one hard shadow, each game in a face and colours of its own;
and the line that says whose it is. The faces are the outline fonts in
third_party/fonts (OFL-Liberation.txt), cut wider, narrower or heavier here."""
import os
import re
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from pen import Pen, rgb

FONTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "third_party", "fonts")
FACE = {"sans": "grotesque-bold", "slant": "grotesque-bolditalic", "serif": "serif-bold", "type": "typewriter-bold"}
Z = 8


def mask(text, face, high, wide=1.0, fat=0.0, gap=0.0, lean=0.0):
    """The word as a mask, Z times too large: capitals `high` dots tall, `wide` times their width, `fat` dots heavier all round."""
    f = ImageFont.truetype(os.path.join(FONTS, "ninefold-outline-%s.ttf" % FACE[face]), 400)
    k = high * Z / (f.getbbox("H", anchor="ls")[1] * -1)
    x, parts = 0, []
    for c in text:
        parts.append((c, x))
        x += f.getlength(c) * k * wide * (.45 if face == "type" and c == " " else 1) + (gap + 2 * fat) * Z
    pad = int((fat + 2) * Z + lean * high * Z)
    im = Image.new("L", (int(x) + 2 * pad, int(high * Z * 1.5) + 2 * pad), 0)
    base = pad + int(high * Z)
    for c, at in parts:
        n = int(f.getlength(c) * k * wide) + 1
        g = Image.new("L", (int(f.getlength(c)) + 160, 640), 0)
        ImageDraw.Draw(g).text((80, 440), c, font=f, fill=255, anchor="ls")
        g = g.resize((max(1, int(g.width * k * wide)), max(1, int(640 * k))), Image.LANCZOS)
        im.paste(255, (int(pad + fat * Z + at - 80 * k * wide), int(base - 440 * k)), g)
        del n
    a = np.asarray(im) > 127
    if fat:
        a = grow(a, fat * Z)
    if lean:
        out = np.zeros_like(a)
        for y in range(a.shape[0]):
            out[y] = np.roll(a[y], int((base - y) * lean))
        a = out
    cols = np.flatnonzero(a.any(0))
    return a[pad - int(fat * Z):base + int((fat + high * .3) * Z), cols[0]:cols[-1] + 1]


def grow(a, r):
    """Fatter by r on every side, with the corners kept square."""
    r = int(round(r))
    for ax in (0, 1):
        c = np.cumsum(np.pad(a.astype(int), [(r + 1, r) if k == ax else (0, 0) for k in (0, 1)]), ax)
        n = a.shape[ax]
        hi = np.take(np.concatenate([c, np.repeat(np.take(c, [-1], ax), r, ax)], ax), np.arange(2 * r + 1, 2 * r + 1 + n), ax)
        a = hi - np.take(c, np.arange(n), ax) > 0
    return a


class Board:
    def __init__(self, w, h):
        self.p = Pen(w, h)

    def _down(self, a, x, y):
        """A large mask as dots of the picture, its corner at x, y."""
        w, h = self.p.w, self.p.h
        big = np.zeros(((h + 80) * Z, (w + 80) * Z), bool)
        x0, y0 = int((x + 40) * Z), int((y + 40) * Z)
        big[y0:y0 + a.shape[0], x0:x0 + a.shape[1]] = a[:max(0, big.shape[0] - y0), :max(0, big.shape[1] - x0)]
        return (big.reshape(h + 80, Z, w + 80, Z).mean((1, 3)) >= .5)[40:-40, 40:-40]

    def paint(self, m, c):
        self.p.a[m] = rgb(c) + (255,)

    def word(self, a, x, y, face, edge=None, thick=2, deep=0, side=None, right=1.0):
        """x None: in the middle. deep: how far the shadow falls, in `side`, with the edge round all of it."""
        if x is None:
            x = (self.p.w - a.shape[1] / Z - deep * right) / 2
        m = self._down(a, x, y)

        def moved(q, dx, dy):
            o = np.zeros_like(q)
            h, w = q.shape
            o[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = q[max(-dy, 0):h - max(dy, 0), max(-dx, 0):w - max(dx, 0)]
            return o
        body = m.copy()
        for d in range(1, deep + 1):
            body |= moved(m, int(round(d * right)), d)
        if edge is not None:
            o = np.zeros_like(m)
            for dy in range(-thick, thick + 1):
                for dx in range(-thick, thick + 1):
                    if abs(dx) + abs(dy) <= thick + (thick > 1):
                        o |= moved(body, dx, dy)
            self.paint(o, edge)
        if deep:
            self.paint(body, side if side is not None else edge)
            if edge is not None:
                near = np.zeros_like(m)
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    near |= moved(m, dx, dy)
                self.paint(near & body & ~m, edge)
        self.paint(m, face)
        return m


def owner(text="\xa9 2026 Indigo Computers", col=0xffffff, edge=0x000000):
    """Whose it is, in the letters of the pixel games."""
    got, src = {}, open(os.path.join(FONTS, "ninefold-pixel-12.bdf"), encoding="latin-1").read()
    for g in src.split("STARTCHAR")[1:]:
        c = int(re.search(r"ENCODING (-?\d+)", g)[1])
        if c in map(ord, text):
            box = tuple(map(int, re.search(r"BBX (-?\d+) (-?\d+) (-?\d+) (-?\d+)", g).groups()))
            got[c] = (int(re.search(r"DWIDTH (\d+)", g)[1]), box, g.split("BITMAP\n")[1].split("\n"))
    p, x = Pen(sum(got[ord(c)][0] for c in text) + 2, 14), 1
    for c in text:
        adv, (w, h, dx, dy), rows = got[ord(c)]
        for k in range(h):
            p.put(col, *[(x + dx + q, 11 - (dy + h) + k) for q in range(w) if int(rows[k][q], 16) > 7])
        x += adv
    if edge is not None:
        p.outline(edge)
    return p


# ---- each game's own ----
def nightout():                                 # the last film of the evening
    b = Board(300, 96)
    a = mask("EDWIN'S", "sans", 25, .8, .7, .8)
    b.word(a, None, 5, 0xfff4d0, 0x1a1030, 2, 3, 0xc83c50)
    b.word(mask("NIGHT OUT", "sans", 43, .66, 1.1, 1.2), None, 39, 0xffc83c, 0x1a1030, 2, 4, 0xc83c50)
    return b.p


def tennis():                                   # a club that has had the same sign since 1928
    b = Board(330, 88)
    b.word(mask("NEW BALLS", "serif", 40, .84, .5, .6), None, 5, 0xfffcf0, 0x123c28, 2, 4, 0x1c6a40)
    p = b.p
    for q, c in ((0, 0x123c28), (2, 0xe8f060)):
        p.box(c, 88 + q, 57 + q, 154 - 2 * q, 25 - 2 * q)
    b.word(mask("PLEASE", "serif", 13, 1.05, .2, 6), None, 63, 0x123c28)
    return p


def squarego():                                 # as pasted on a wall in Methil
    b = Board(300, 118)
    b.word(mask("SQUARE", "sans", 40, .82, 1.4, 1.6), None, 5, 0xfff6dc, 0x181018, 2, 4, 0x181018)
    b.word(mask("GO!", "sans", 52, 1.2, 1.7, 2.5), None, 56, 0xe02c24, 0x181018, 2, 5, 0x181018)
    return b.p


def slime():                                    # a long and serious novel
    b = Board(300, 92)
    p = b.p
    p.box(0x101408, 18, 0, 264, 90), p.box(0xc4e858, 21, 3, 258, 84), p.box(0x101408, 23, 5, 254, 80)
    m = b.word(mask("SLIME", "serif", 34, 1.15, .6, 3), None, 11, 0x9be03c)
    ys, xs = np.nonzero(m)
    for x, n in ((88, 7), (118, 10), (205, 5)):    # it is still wet
        col = ys[np.abs(xs - x) < 2]
        y = int(col.max()) if len(col) else 44
        p.line(0x9be03c, [(x + .5, y - 2), (x + .5, y + n)], 3), p.ball(0x9be03c, x + .5, y + n, 2.4)
    b.word(mask("AND", "serif", 7, 1.1, 0, 4), None, 53, 0xf4f0dc)
    b.word(mask("PUNISHMENT", "serif", 16, 1.02, .2, 2.4), None, 65, 0xf4f0dc)
    return p


def quiznight():                                # the board outside
    b = Board(330, 52)
    p = b.p
    p.box(0x14100c, 20, 0, 290, 52), p.box(0xe0b050, 22, 2, 286, 48), p.box(0x123024, 24, 4, 282, 44)
    p.box(0xe0b050, 27, 7, 276, 1), p.box(0xe0b050, 27, 44, 276, 1), p.box(0xe0b050, 27, 7, 1, 38), p.box(0xe0b050, 302, 7, 1, 38)
    b.word(mask("QUIZ NIGHT", "serif", 24, 1, .5, 1.6), None, 14, 0xffe49c, 0x081812, 1, 2, 0x9c6420)
    return p


def skirting():                                 # stickers, on a very small car
    b = Board(312, 92)
    b.word(mask("SKIRTING BOARD", "slant", 27, .78, .9, .8), None, 3, 0xffffff, 0x14142c, 2, 3, 0x14142c)
    b.word(mask("GRAND PRIX", "slant", 36, .83, 1.1, .6), None, 37, 0xf03824, 0x14142c, 2, 3, 0x14142c)
    for i in range(312 // 6):
        for j in range(2):
            b.p.box((0x14142c, 0xf8f8f8)[(i + j) & 1], i * 6, 82 + j * 5, 6, 5)
    return b.p


def nimby(ink, white):                  # a street's name, as the council puts them up
    b = Board(212, 62)
    for q, c in ((0, 1), (2, 2), (5, 1), (6, 2)):
        b.p.box((0, 0x000001, 0x000002)[c], q, q, 212 - 2 * q, 62 - 2 * q)
    b.word(mask("NIMBY", "sans", 33, 1.12, .9, 2.6), None, 14.5, 0x000001)
    a = b.p.a
    return [[0 if not a[y, x, 3] else (0, ink, white)[a[y, x, 2]] for x in range(b.p.w)] for y in range(b.p.h)]


def likethat():                                 # the last letter is on its way off
    b = Board(420, 70)
    a = mask("IT WAS LIKE THA", "type", 36, .74, 1.3, -.6)
    m = mask("T", "type", 36, .74, 1.3, 0)
    t = np.asarray(Image.fromarray((m * 255).astype("uint8")).rotate(-19, expand=True, resample=Image.BILINEAR)) > 127
    b.word(a, 6, 6, 0xffd880, 0x2a1020, 2, 4, 0xb84830)
    b.word(t, 9 + a.shape[1] / Z, 14, 0xffd880, 0x2a1020, 2, 4, 0xb84830)
    return b.p


# ---- for the programs that paint in 32 bits: the same, but smooth ----
def smooth(w, h, words):
    """words: (mask, x or None, y, face, edge, thick, deep, side). A picture as runs: count, red, green, blue, how solid."""
    big = np.zeros((h * Z, w * Z, 4), np.uint8)
    for a, x, y, face, edge, thick, deep, side in words:
        x = (w * Z - a.shape[1]) // 2 - deep * Z // 2 if x is None else int(x * Z)
        m = np.zeros(big.shape[:2], bool)
        m[int(y * Z):int(y * Z) + a.shape[0], x:x + a.shape[1]] = a[:h * Z - int(y * Z), :w * Z - x]
        body = m.copy()
        for d in range(1, deep * Z + 1):
            body[d:, d:] |= m[:-d, :-d]
        for q, c in ((grow(body, thick * Z), edge), (body, side), (m, face)):
            big[q] = rgb(c) + (255,)
    f = big.reshape(h, Z, w, Z, 4).astype(float)
    al = f[..., 3:].sum((1, 3))
    col = (f[..., :3] * f[..., 3:] / 255).sum((1, 3)) / np.maximum(al / 255, 1e-9)
    px = np.concatenate([np.where(al > 0, col, 0).round(), (al / Z / Z).round()], 2).astype(np.uint8).reshape(-1, 4)
    out, at = [], 0
    while at < len(px):
        n = 1
        while n < 255 and at + n < len(px) and (px[at + n] == px[at]).all():
            n += 1
        out.append(bytes([n]) + bytes(px[at]))
        at += n
    return struct.pack("<HH", w, h) + b"".join(out)


def nightout3d():
    return smooth(640, 170, [(mask("EDWIN'S", "sans", 42, .8, 1, 1.5), 110, 8, 0xfff4d0, 0x1a1030, 3, 5, 0xc83c50),
                             (mask("NIGHT OUT", "sans", 74, .66, 1.6, 2), 6, 68, 0xffc83c, 0x1a1030, 3, 7, 0xc83c50),
                             (mask("3D", "sans", 92, .8, 2.5, 2), 478, 48, 0xffffff, 0x1a1030, 3, 10, 0x4a58d0)])


def paperwings():
    return smooth(560, 92, [(mask("PAPER WINGS", "slant", 58, .82, 1, 1.5, .0), None, 6, 0xffffff, 0x14305c, 3, 6, 0xe8583c)])


def pocket():
    return smooth(560, 62, [(mask("CORNER POCKET", "sans", 40, .82, .8, 2.5), None, 5, 0xf8ecd0, 0x04140c, 2, 4, 0xb02c28)])


def baize():
    return smooth(560, 62, [(mask("GREEN BAIZE", "serif", 40, 1, .2, 5), None, 5, 0xf0cc78, 0x04140c, 2, 3, 0x7c4c14)])


# ---- whose it is, for programs with letters of their own ----
def header():
    out = ["#pragma once", "/* Made by apps/common/wordmark.py from third_party/fonts/ninefold-pixel-12.bdf (OFL-1.1): do not edit. */"]
    a = owner(edge=None).a[..., 3] > 0
    a = a[:, :np.flatnonzero(a.any(0))[-1] + 1]
    w = (a.shape[1] + 31) // 32
    out.append("enum { OWNER_W = %d, OWNER_H = %d };" % (a.shape[1], a.shape[0]))
    out.append("static const uint32_t owner_bits[%d][%d] = {" % (a.shape[0], w))
    for r in a:
        out.append("    { " + ", ".join("0x%08x" % sum(1 << i for i, v in enumerate(r[k * 32:k * 32 + 32]) if v) for k in range(w)) + " },")
    return "\n".join(out + ["};", "static bool owner_at(int x, int y) { return x >= 0 && y >= 0 && x < OWNER_W && y < OWNER_H && owner_bits[y][x >> 5] >> (x & 31) & 1; }", ""])


if __name__ == "__main__":
    import sys
    if sys.argv[1].endswith(".h"):
        open(sys.argv[1], "w").write(header())
        sys.exit()
    o = Image.new("RGB", (1010, 1500), (96, 100, 140))
    for i, f in enumerate((nightout, tennis, squarego, slime, quiznight, skirting, likethat, owner)):
        q = f().a
        im = Image.fromarray(q, "RGBA")
        im = im.resize((int(im.width * 1.5), int(im.height * 1.5)), 0)
        o.paste(im, (5 + i % 2 * 505, 5 + i // 2 * 190), im)
    y = 760
    for f in (nightout3d, paperwings, pocket, baize):
        d = f()
        w, h = struct.unpack("<HH", d[:4])
        px = b"".join(d[k + 1:k + 5] * d[k] for k in range(4, len(d), 5))
        im = Image.frombytes("RGBA", (w, h), px)
        o.paste(im, (5, y), im)
        y += h + 6
        print(f.__name__, len(d))
    o.save(sys.argv[1])
