#!/usr/bin/env python3
"""Ninefold's icons (original artwork) and icon family encoding.

Each icon is drawn from simple shapes on a 32x32 canvas, then encoded as a
Mac icon family ("Inside Macintosh: More Macintosh Toolbox", ch. 5):

  ICN#  128 bytes of 1-bit icon + 128 bytes of mask (rows of 4 bytes)
  icl4  512 bytes, 4 bits a pixel, the standard 16-colour table
  icl8  1024 bytes, 8 bits a pixel, the standard 256-colour table

    icons.py preview OUT.ppm      all icons side by side, for looking at
"""
import sys

N = 32

# ---- the standard colour tables (as in src/toolbox/icons.c) ----
RAMP = [0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11]


def clut8(i):
    if i < 215:
        return (0xFF - 0x33 * (i // 36), 0xFF - 0x33 * (i // 6 % 6), 0xFF - 0x33 * (i % 6))
    if i == 255:
        return (0, 0, 0)
    k, which = (i - 215) % 10, (i - 215) // 10
    v = RAMP[k]
    return [(v, 0, 0), (0, v, 0), (0, 0, v), (v, v, v)][which]


CLUT4 = [0xFFFFFF, 0xFCF305, 0xFF6402, 0xDD0806, 0xF20884, 0x4600A5, 0x0000D4, 0x02ABEA,
         0x1FB714, 0x006411, 0x562C05, 0x90713A, 0xC0C0C0, 0x808080, 0x404040, 0x000000]


def clut4(i):
    c = CLUT4[i]
    return (c >> 16, c >> 8 & 0xFF, c & 0xFF)


def nearest(c, table, n):
    return min(range(n), key=lambda i: sum((a - b) ** 2 for a, b in zip(c, table(i))))


# ---- a tiny rasteriser ----
class Canvas:
    def __init__(self):
        self.p = [[None] * N for _ in range(N)]

    def set(self, x, y, c):
        if 0 <= x < N and 0 <= y < N:
            self.p[y][x] = c

    def rect(self, x0, y0, x1, y1, fill, edge=(0, 0, 0)):
        """Inclusive corners."""
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                on_edge = edge is not None and (x in (x0, x1) or y in (y0, y1))
                self.set(x, y, edge if on_edge else fill)

    def line(self, x0, y0, x1, y1, c=(0, 0, 0)):
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        err = dx + dy
        while True:
            self.set(x0, y0, c)
            if (x0, y0) == (x1, y1):
                break
            e2 = 2 * err
            if e2 >= dy:
                err += dy
                x0 += sx
            if e2 <= dx:
                err += dx
                y0 += sy

    def poly(self, pts, fill, edge=(0, 0, 0)):
        """Fill (pixel centres, even-odd), then outline."""
        if fill is not None:
            for y in range(N):
                cy = y + 0.5
                xs = []
                for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
                    if (ay <= cy) != (by <= cy):
                        xs.append(ax + (cy - ay) * (bx - ax) / (by - ay))
                xs.sort()
                for a, b in zip(xs[::2], xs[1::2]):
                    for x in range(N):
                        if a <= x + 0.5 < b:
                            self.set(x, y, fill)
        if edge is not None:
            for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
                self.line(int(ax), int(ay), int(bx), int(by), edge)

    def disc(self, cx, cy, r, c):
        for y in range(N):
            for x in range(N):
                if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                    self.set(x, y, c)


WHITE, BLACK = (255, 255, 255), (0, 0, 0)
LGRAY, GRAY, DGRAY = (221, 221, 221), (170, 170, 170), (85, 85, 85)


# ---- the icons ----
def page(c, fold=LGRAY):
    c.poly([(5, 1), (20, 1), (26, 7), (26, 30), (5, 30)], WHITE)
    c.poly([(20, 1), (20, 7), (26, 7)], fold)


def document():
    c = Canvas()
    page(c)
    return c


def text_document():
    c = document()
    for y in range(11, 28, 3):
        c.line(8, y, 23 if y < 25 else 16, y, GRAY)
    return c


def picture():
    c = document()
    c.rect(8, 10, 23, 26, (153, 204, 255), BLACK)
    c.poly([(9, 25), (13, 18), (16, 21), (19, 16), (22, 25)], (51, 153, 51), None)
    c.disc(12.5, 13.5, 2, (255, 204, 0))
    return c


def application():
    c = Canvas()
    c.rect(5, 5, 28, 28, (51, 0, 102), None)                               # shadow
    c.rect(3, 3, 26, 26, (102, 51, 204))                                     # a tile
    c.line(4, 4, 25, 4, (153, 102, 255))
    c.line(4, 4, 4, 25, (153, 102, 255))
    for d in range(-6, 7):                                                    # a white spark
        c.set(15 + d, 15, WHITE)
        c.set(15, 15 + d, WHITE)
    for d in (-3, -2, -1, 1, 2, 3):
        c.set(15 + d, 15 + d, WHITE)
        c.set(15 + d, 15 - d, WHITE)
    return c


def folder(c=None):
    c = c or Canvas()
    c.poly([(2, 7), (4, 5), (12, 5), (14, 7)], (204, 204, 255))              # the tab
    c.poly([(1, 8), (30, 8), (30, 27), (1, 27)], (153, 153, 255))
    c.line(2, 9, 29, 9, (204, 204, 255))
    c.line(2, 26, 29, 26, (102, 102, 204))
    return c


def enclosing_folder():
    c = folder()
    c.poly([(16, 11), (22, 17), (18, 17), (18, 24), (14, 24), (14, 17), (10, 17)], WHITE)
    return c


def hard_disk():
    c = Canvas()
    c.poly([(1, 12), (5, 8), (31, 8), (31, 21), (27, 25), (1, 25)], (204, 204, 204))
    c.poly([(1, 12), (27, 12), (27, 25), (1, 25)], (187, 187, 187))
    c.line(27, 12, 31, 8)
    c.rect(4, 20, 10, 22, DGRAY, None)
    c.disc(23.5, 21.5, 1.2, (0, 204, 0))
    return c


def sd_card():
    c = Canvas()
    c.poly([(7, 1), (21, 1), (26, 6), (26, 30), (7, 30)], (51, 51, 102))
    for x in (9, 12, 15, 18, 21):
        c.rect(x, 3, x + 1, 7, (255, 204, 0), None)
    c.rect(10, 13, 23, 26, WHITE, None)
    for y in (16, 19, 22):
        c.line(12, y, 21, y, GRAY)
    return c


def disk_image():
    c = document()
    c.poly([(8, 17), (10, 15), (23, 15), (23, 22), (21, 24), (8, 24)], (204, 204, 204))
    c.line(21, 17, 21, 24)
    c.line(8, 17, 21, 17)
    c.disc(18.5, 21.5, 1, (0, 204, 0))
    return c


def kernel():
    c = Canvas()
    for y in range(9, 24, 3):
        c.line(4, y, 27, y, GRAY)
    c.rect(8, 6, 23, 26, (34, 34, 34), BLACK)
    c.rect(11, 9, 20, 13, (0, 153, 255), None)
    return c


def sample_app():
    """The sample application on the test card."""
    c = Canvas()
    c.poly([(3, 6), (28, 6), (28, 27), (3, 27)], (255, 204, 102))
    c.rect(3, 6, 28, 10, (204, 102, 0), BLACK)
    for x in range(6, 26, 4):
        c.disc(x + 1.5, 19.5, 1.5, (204, 51, 0))
    return c


def sample_doc():
    """Its documents."""
    c = document()
    c.rect(8, 10, 23, 13, (204, 102, 0), None)
    for x in range(9, 23, 4):
        c.disc(x + 1.5, 20.5, 1.5, (204, 51, 0))
    return c


def sketch_app():
    """Sketch, the native sample application: a sheet with a squiggle and
    a pencil."""
    c = Canvas()
    c.poly([(4, 3), (24, 3), (24, 28), (4, 28)], (255, 255, 255))
    pts = [(7, 20), (9, 14), (12, 11), (14, 15), (15, 20), (18, 17), (20, 11)]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        c.line(x0, y0, x1, y1, (204, 34, 34))
        c.line(x0, y0 + 1, x1, y1 + 1, (204, 34, 34))
    c.poly([(21, 26), (29, 10), (31, 11), (23, 27)], (255, 204, 51))
    c.poly([(21, 26), (23, 27), (21, 29)], (240, 200, 150))
    return c


def notes_app():
    """Notes, the second native sample application: a yellow pad with
    ruled lines."""
    c = Canvas()
    c.poly([(5, 4), (27, 4), (27, 29), (5, 29)], (255, 238, 136))
    c.poly([(5, 4), (27, 4), (27, 8), (5, 8)], (204, 68, 51))
    for y in (13, 17, 21, 25):
        c.line(8, y, 24, y, (102, 119, 170))
    return c


def notes_doc():
    """A Notes document: a page with a folded corner, Notes's red band at
    the top and blue ruled lines."""
    c = Canvas()
    page(c)
    c.rect(6, 2, 19, 5, (204, 68, 51))
    for y in range(11, 28, 3):
        c.line(8, y, 23 if y < 25 else 17, y, (102, 119, 170))
    return c


def hello68k_app():
    """Hello 68k, the sample 68k application: a processor chip with pins,
    and on it one of the purple marks the application leaves."""
    c = Canvas()
    for y in range(7, 27, 4):                   # pins, left and right
        c.rect(3, y, 8, y + 2, (204, 204, 204))
        c.rect(24, y, 29, y + 2, (204, 204, 204))
    c.rect(7, 4, 25, 29, (68, 68, 85))          # the package
    c.disc(16, 16, 6, (255, 255, 255))
    c.disc(16, 16, 5, (102, 35, 151))
    c.set(9, 6, (255, 255, 255))                # pin 1
    return c


def jotter_app():
    """Jotter, the 68k text editor: a yellow note pad with ruled lines and
    a pencil across it."""
    c = Canvas()
    c.rect(5, 3, 24, 29, (255, 238, 136))           # the pad
    c.rect(5, 3, 24, 6, (204, 68, 68))              # its binding
    for y in range(10, 28, 3):
        c.line(8, y, 21, y, (136, 153, 204))
    for i in range(14):                             # the pencil, top right to bottom left
        x, y = 28 - i, 6 + i
        c.set(x, y, (0, 0, 0)), c.set(x - 1, y, (255, 170, 0)), c.set(x - 2, y, (255, 170, 0))
        c.set(x - 3, y, (0, 0, 0))
    c.set(14, 20, (0, 0, 0)), c.set(13, 21, (0, 0, 0)), c.set(12, 22, (0, 0, 0))
    return c


def jotter_doc():
    """A Jotter document: a page with a folded corner and lines of text,
    a yellow band at the top."""
    c = Canvas()
    c.rect(6, 1, 25, 30, (255, 255, 255))
    for i in range(6):                              # the folded corner
        for j in range(6 - i):
            c.set(25 - j, 1 + i, None)
    c.line(19, 1, 25, 7)
    c.line(19, 1, 19, 7), c.line(19, 7, 25, 7)
    c.rect(7, 9, 24, 11, (255, 238, 136), None)
    for y in range(14, 29, 3):
        c.line(9, y, 22 if y % 2 else 18, y, (85, 85, 85))
    return c


def custom_icon():
    """A file's own icon (kHasCustomIcon)."""
    c = Canvas()
    c.disc(16, 16, 15, BLACK)
    c.disc(16, 16, 14, (255, 102, 153))
    c.disc(16, 16, 9, (255, 255, 153))
    c.disc(16, 16, 4, (255, 51, 51))
    return c


# ---- encoding ----
def family(canvas):
    """{'ICN#', 'icl4', 'icl8': bytes} for a canvas."""
    icon, mask = bytearray(128), bytearray(128)
    l4, l8 = bytearray(512), bytearray(1024)
    for y in range(N):
        for x in range(N):
            c = canvas.p[y][x]
            i, bit = y * 4 + x // 8, 0x80 >> (x % 8)
            if c is None:
                continue
            mask[i] |= bit
            if 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2] < 110:
                icon[i] |= bit
            k = y * N + x
            l8[k] = nearest(c, clut8, 256)
            l4[k // 2] |= nearest(c, clut4, 16) << (0 if k % 2 else 4)
    return {b"ICN#": bytes(icon + mask), b"icl4": bytes(l4), b"icl8": bytes(l8)}


def add_family(rf, rid, canvas):
    for t, data in family(canvas).items():
        rf.add(t, rid, data)


# The built-in generic icons: (resource ID, drawing). The negative IDs are
# the standard ones (Icons.h); 9000 up are Ninefold's own.
GENERIC = [
    (-4000, document), (-3999, folder), (-3996, application), (-3995, hard_disk),
    (9000, text_document), (9001, picture), (9002, disk_image), (9003, sd_card),
    (9004, enclosing_folder), (9005, kernel),
]


def render(fam, depth):
    """Decode a family the way icons.c does: rows of (r, g, b) or None."""
    icn, mask = fam[b"ICN#"][:128], fam[b"ICN#"][128:]
    out = []
    for y in range(N):
        row = []
        for x in range(N):
            i, bit, k = y * 4 + x // 8, 0x80 >> (x % 8), y * N + x
            if not mask[i] & bit:
                row.append(None)
            elif depth == 8:
                row.append(clut8(fam[b"icl8"][k]))
            elif depth == 4:
                row.append(clut4(fam[b"icl4"][k // 2] >> (0 if k % 2 else 4) & 15))
            else:
                row.append(BLACK if icn[i] & bit else WHITE)
        out.append(row)
    return out


def preview(path):
    draws = [d for _, d in GENERIC] + [sample_app, sample_doc, hello68k_app, custom_icon]
    scale, pad = 3, 4
    w, h = len(draws) * (N + pad) * scale, 3 * (N + pad) * scale
    px = [[(200, 200, 230)] * w for _ in range(h)]
    for i, d in enumerate(draws):
        fam = family(d())
        for row, depth in enumerate((8, 4, 1)):
            img = render(fam, depth)
            for y in range(N):
                for x in range(N):
                    if img[y][x]:
                        for sy in range(scale):
                            for sx in range(scale):
                                px[(row * (N + pad) + y) * scale + sy][(i * (N + pad) + x) * scale + sx] = img[y][x]
    with open(path, "wb") as f:
        f.write(b"P6 %d %d 255\n" % (w, h))
        f.write(bytes(v for r in px for p in r for v in p))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "preview":
        preview(sys.argv[2])
    else:
        sys.exit(__doc__)
