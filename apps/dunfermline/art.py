"""Dunfermline Manager's letters: Ninefold Grotesque Bold (third_party/fonts,
from the Liberation fonts, OFL) at 14, 24 and 36 dots, with arrows and the
pound sign (~) among them. In all: length, where each size starts, and for a
size 96 letters from the space on (where, width, height, left, top, step),
then their dots, two to a byte. art.py OUT writes them with the clubs behind
them, for tests/host/dunfermline_look.c."""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "..", "..", "third_party", "fonts")
ARROWS = {"<": 0, ">": 1, "^": 2, "_": 3}


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, path))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def bdf(name):
    """Letters by number: (step, width, height, left, bottom, rows of bytes)."""
    out, rows = {}, None
    for line in open(os.path.join(FONTS, name)):
        w = line.split()
        if not w:
            continue
        if w[0] == "ENCODING":
            at = int(w[1])
        elif w[0] == "DWIDTH":
            step = int(w[1])
        elif w[0] == "BBX":
            size = [int(x) for x in w[1:]]
        elif w[0] == "BITMAP":
            rows = []
        elif w[0] == "ENDCHAR":
            out[at] = (step, *size, rows)
            rows = None
        elif rows is not None:
            rows.append(bytes.fromhex(w[0]))
    return out


def arrow(way, size):
    """A triangle as high as a capital."""
    n = size * 5 // 14 * 2
    def deep(x, y):
        hit = 0
        for a in range(4):
            for b in range(4):
                u, v = (x + (a + .5) / 4) / n * 2 - 1, (y + (b + .5) / 4) / n * 2 - 1
                u, v = (u, v) if way < 2 else (v, u)
                u = u if way in (1, 3) else -u
                hit += -0.55 <= u <= 0.65 and abs(v) <= (0.65 - u) / 1.2 * 0.9
        return hit * 15 // 16
    rows = []
    for y in range(n):
        d = [deep(x, y) for x in range(n)]
        rows.append(bytes(d[i] << 4 | d[i + 1] for i in range(0, n, 2)))
    return (n + 1, n, n, 0, 0, rows)


def letters():
    sizes = []
    for size in (14, 24, 36):
        f = bdf("ninefold-grotesque-%db.bdf" % size)
        head, dots = bytearray(), bytearray()
        for i in range(96):
            c = chr(32 + i)
            step, w, h, x, y, rows = arrow(ARROWS[c], size) if c in ARROWS else f[163 if c == "~" else 32 + i if i < 95 else 63]
            head += len(dots).to_bytes(2, "little") + bytes([w, h, x & 255, y + h & 255, step, 0])
            dots += b"".join(r[:(w + 1) // 2] for r in rows)
        sizes.append(bytes(head + dots))
    out, at = b"", 16
    for s in sizes:
        out, at = out + at.to_bytes(4, "little"), at + len(s)
    return at.to_bytes(4, "little") + out + b"".join(sizes)


if __name__ == "__main__":
    with open(sys.argv[1], "wb") as f:
        f.write(letters() + load("data.py", "dunfermline_data").blob())
