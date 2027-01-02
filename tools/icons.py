#!/usr/bin/env python3
"""Ninefold's icons (original artwork) and icon family encoding.

Each icon is drawn from simple shapes, then encoded as a Mac icon family ("Inside Macintosh: More Macintosh Toolbox", ch. 5):

  ICN#  128 bytes of 1-bit icon + 128 bytes of mask (rows of 4 bytes)
  icl4  512 bytes, 4 bits a pixel, the standard 16-colour table
  icl8  1024 bytes, 8 bits a pixel, the standard 256-colour table
  il32  32-bit colour: the red, green and blue planes, each compressed
        (see rle_channel), as Mac OS 8.5's Icon Services reads them
  l8mk  1024 bytes: an 8-bit mask (alpha) for il32

The drawings are made at 4x4 samples a pixel (soft edges), with
gradients and a soft shadow, then encoded at every depth.

    icons.py preview OUT.ppm      all icons side by side, for looking at
"""
import math
import struct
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


# ---- the drawing kit: shapes at 4x4 samples a pixel, then averaged ----
SS = 4                      # samples per pixel, each way
M = N * SS


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(len(a)))


def rgba(c):
    return c if len(c) == 4 else (c[0], c[1], c[2], 1.0)


class Linear:
    """A linear gradient from p0 to p1 (icon pixels) through colours,
    evenly spaced."""
    def __init__(self, p0, p1, *stops):
        self.p0, self.d = p0, (p1[0] - p0[0], p1[1] - p0[1])
        self.n2 = self.d[0] ** 2 + self.d[1] ** 2 or 1
        self.stops = [(i / (len(stops) - 1), rgba(c)) for i, c in enumerate(stops)]   # evenly spaced

    def t(self, x, y):
        return ((x - self.p0[0]) * self.d[0] + (y - self.p0[1]) * self.d[1]) / self.n2

    def __call__(self, x, y):
        t = min(max(self.t(x, y), 0.0), 1.0)
        for (t0, c0), (t1, c1) in zip(self.stops, self.stops[1:]):
            if t <= t1:
                return mix(c0, c1, (t - t0) / (t1 - t0) if t1 > t0 else 0)
        return self.stops[-1][1]


class Radial(Linear):
    def __init__(self, centre, radius, *stops):
        Linear.__init__(self, centre, (centre[0] + radius, centre[1]), *stops)
        self.r = radius

    def t(self, x, y):
        return ((x - self.p0[0]) ** 2 + (y - self.p0[1]) ** 2) ** 0.5 / self.r


def lin_v(y0, y1, *stops):
    return Linear((0, y0), (0, y1), *stops)


def lin_h(x0, x1, *stops):
    return Linear((x0, 0), (x1, 0), *stops)


def in_rrect(x, y, x0, y0, x1, y1, r):
    if x < x0 or x >= x1 or y < y0 or y >= y1:
        return False
    if r <= 0:
        return True
    cx = x0 + r if x < x0 + r else x1 - r if x > x1 - r else x
    cy = y0 + r if y < y0 + r else y1 - r if y > y1 - r else y
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def in_poly(x, y, pts):
    inside = False
    for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
        if (ay <= y) != (by <= y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
            inside = not inside
    return inside


def seg_dist2(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy or 1)
    t = min(max(t, 0.0), 1.0)
    return (x - ax - t * dx) ** 2 + (y - ay - t * dy) ** 2


class Art:
    """An icon being drawn: premultiplied RGBA samples, M x M. Coordinates
    are icon pixels (floats); pixel (i, j) covers [i, i+1) x [j, j+1)."""
    def __init__(self):
        self.r, self.g, self.b, self.a = ([0.0] * (M * M) for _ in range(4))

    def paint(self, box, inside, fill):
        """Composite `fill` (colour or gradient) over the samples in box
        (x0, y0, x1, y1) where inside(x, y)."""
        x0, y0, x1, y1 = box
        f = fill if callable(fill) else (lambda c: (lambda x, y: c))(rgba(fill))
        for j in range(max(0, int(y0 * SS)), min(M, int(y1 * SS) + 2)):
            y = (j + 0.5) / SS
            for i in range(max(0, int(x0 * SS)), min(M, int(x1 * SS) + 2)):
                x = (i + 0.5) / SS
                if not inside(x, y):
                    continue
                cr, cg, cb, ca = f(x, y)
                if ca <= 0:
                    continue
                k = j * M + i
                q = 1 - ca
                self.r[k] = cr * ca + self.r[k] * q
                self.g[k] = cg * ca + self.g[k] * q
                self.b[k] = cb * ca + self.b[k] * q
                self.a[k] = ca + self.a[k] * q

    def rect(self, x0, y0, x1, y1, fill, edge=None, r=0, w=1.0):
        """A (rounded) rectangle with edges at x0..x1, y0..y1; the edge
        line, if any, is inside it, w pixels wide."""
        box = (x0, y0, x1, y1)
        if edge is None:
            self.paint(box, lambda x, y: in_rrect(x, y, x0, y0, x1, y1, r), fill)
            return
        self.paint(box, lambda x, y: in_rrect(x, y, x0, y0, x1, y1, r) and
                   not in_rrect(x, y, x0 + w, y0 + w, x1 - w, y1 - w, max(r - w, 0)), edge)
        if fill is not None:
            self.paint(box, lambda x, y: in_rrect(x, y, x0 + w, y0 + w, x1 - w, y1 - w, max(r - w, 0)), fill)

    def ellipse(self, cx, cy, rx, ry, fill, edge=None, w=1.0):
        box = (cx - rx, cy - ry, cx + rx, cy + ry)
        def inn(x, y, sx, sy):
            return sx > 0 and sy > 0 and ((x - cx) / sx) ** 2 + ((y - cy) / sy) ** 2 <= 1
        if edge is not None:
            self.paint(box, lambda x, y: inn(x, y, rx, ry) and not inn(x, y, rx - w, ry - w), edge)
            if fill is not None:
                self.paint(box, lambda x, y: inn(x, y, rx - w, ry - w), fill)
        else:
            self.paint(box, lambda x, y: inn(x, y, rx, ry), fill)

    def poly(self, pts, fill, edge=None, w=1.0):
        """A polygon, filled; the edge line is centred on its outline (put
        the corners on pixel centres, x.5, for crisp 1-pixel lines)."""
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        box = (min(xs) - w, min(ys) - w, max(xs) + w, max(ys) + w)
        if fill is not None:
            self.paint(box, lambda x, y: in_poly(x, y, pts), fill)
        if edge is not None:
            self.line(pts + pts[:1], edge, w)

    def line(self, pts, colour, w=1.0):
        """A polyline of width w with round ends."""
        h2 = (w / 2) ** 2
        segs = list(zip(pts, pts[1:]))
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        box = (min(xs) - w, min(ys) - w, max(xs) + w, max(ys) + w)
        self.paint(box, lambda x, y: any(seg_dist2(x, y, a[0], a[1], b[0], b[1]) <= h2 for a, b in segs), colour)

    def pixels(self, shadow=True):
        """32x32 rows of (r, g, b, a) floats (straight alpha, 0-255 colour),
        with a soft shadow below and to the right."""
        A = [[0.0] * N for _ in range(N)]
        C = [[(0.0, 0.0, 0.0)] * N for _ in range(N)]
        n = SS * SS
        for y in range(N):
            for x in range(N):
                r = g = b = a = 0.0
                for j in range(y * SS, y * SS + SS):
                    k0 = j * M + x * SS
                    for k in range(k0, k0 + SS):
                        r += self.r[k]; g += self.g[k]; b += self.b[k]; a += self.a[k]
                A[y][x] = a / n
                C[y][x] = (r / n, g / n, b / n)               # premultiplied
        if shadow:
            K = [(dx, dy, wt) for dx, dy, wt in
                 [(0, 0, 4), (-1, 0, 2), (1, 0, 2), (0, -1, 2), (0, 1, 2), (-1, -1, 1), (1, -1, 1), (-1, 1, 1), (1, 1, 1)]]
            S = [[0.0] * N for _ in range(N)]
            for y in range(N):
                for x in range(N):
                    v = 0.0
                    for dx, dy, wt in K:
                        sx, sy = x - 1 - dx, y - 2 - dy             # offset 1 right, 2 down
                        if 0 <= sx < N and 0 <= sy < N:
                            v += A[sy][sx] * wt
                    S[y][x] = 0.30 * v / 16
            for y in range(N):
                for x in range(N):
                    a, s = A[y][x], S[y][x]
                    A[y][x] = a + s * (1 - a)                       # shadow under the art
        out = []
        for y in range(N):
            row = []
            for x in range(N):
                a = A[y][x]
                if a <= 1 / 255:
                    row.append(None)
                    continue
                r, g, b = C[y][x]
                row.append((min(r / a * 255, 255), min(g / a * 255, 255), min(b / a * 255, 255), a))
            out.append(row)
        return out


# ---- colours ----
WHITE, BLACK = (1, 1, 1), (0, 0, 0)
INK = (0.16, 0.16, 0.22)                    # outlines: near black, a little cool
GREY_LINE = (0.62, 0.62, 0.68)


def c8(r, g, b, a=1.0):
    return (r / 255, g / 255, b / 255, a)


# ---- the icons (original artwork) ----
def page(c, fold=True, x0=6.5, x1=26.5):
    """A sheet of paper with a folded corner (outline on pixel centres)."""
    f = 6
    pts = [(x0, 1.5), (x1 - f, 1.5), (x1, 1.5 + f), (x1, 29.5), (x0, 29.5)]
    c.poly(pts, lin_v(1, 30, WHITE, c8(236, 236, 244)), INK)
    c.line([(x0 + 1, 2.5), (x1 - f - 0.5, 2.5)], (1, 1, 1, 0.9))
    c.poly([(x1 - f, 1.5), (x1 - f, 1.5 + f), (x1, 1.5 + f)],
           Linear((x1 - f, 1.5 + f), (x1 - f / 2, 1.5 + f / 2), c8(205, 205, 218), c8(250, 250, 255)), INK)
    c.line([(x1 - f + 0.5, 2.5 + f), (x1 - 0.5, 2.5 + f)], (0, 0, 0, 0.12))


def document():
    c = Art()
    page(c)
    return c


def text_lines(c, x0, x1, ys, colour=c8(120, 124, 140), short=()):
    for i, y in enumerate(ys):
        end = x0 + (x1 - x0) * (0.55 if i in short else 1)
        c.line([(x0, y), (end, y)], colour, 1.0)


def text_document():
    c = document()
    text_lines(c, 9.5, 23.5, [11.5, 14.5, 17.5, 20.5, 23.5, 26.5], short=(2, 5))
    return c


def picture():
    c = document()
    c.rect(8.5, 10, 24, 25, lin_v(10, 25, c8(120, 180, 250), c8(200, 228, 255)), c8(60, 70, 100))
    c.ellipse(13, 14.5, 2.2, 2.2, Radial((12.4, 13.9), 2.4, c8(255, 240, 150), c8(255, 190, 30)))
    c.poly([(9.5, 24), (13.5, 18), (16.5, 21), (19.5, 16.5), (23, 24)], lin_v(16, 24, c8(110, 190, 90), c8(40, 120, 50)))
    return c


def tile(c, x0, y0, x1, y1, top, bottom, edge, r=4):
    """A rounded tile with a gradient, a glossy top and an outline."""
    c.rect(x0, y0, x1, y1, lin_v(y0, y1, top, bottom), edge, r=r)
    c.rect(x0 + 1.5, y0 + 1.2, x1 - 1.5, y0 + (y1 - y0) * 0.45,
           lin_v(y0, y0 + (y1 - y0) * 0.45, (1, 1, 1, 0.45), (1, 1, 1, 0.08)), r=r - 1.5)


def spark(c, cx, cy, size, colour=WHITE):
    c.ellipse(cx, cy, size * 0.9, size * 0.9, Radial((cx, cy), size, (1, 1, 1, 0.55), (1, 1, 1, 0.0)))
    c.poly([(cx, cy - size), (cx + size * 0.22, cy - size * 0.22), (cx + size, cy), (cx + size * 0.22, cy + size * 0.22),
            (cx, cy + size), (cx - size * 0.22, cy + size * 0.22), (cx - size, cy), (cx - size * 0.22, cy - size * 0.22)],
           colour)


def application():
    c = Art()
    tile(c, 3, 3, 28, 28, c8(170, 130, 255), c8(80, 30, 170), c8(45, 15, 100))
    spark(c, 15.5, 15.5, 8.5)
    return c


FOLDER_EDGE = c8(62, 62, 140)


def folder(c=None):
    c = c or Art()
    c.poly([(2.5, 9.5), (2.5, 6.5), (4.5, 4.5), (11.5, 4.5), (13.5, 6.5), (28.5, 6.5), (28.5, 9.5)],
           lin_v(4, 10, c8(190, 190, 255), c8(150, 150, 238)), FOLDER_EDGE)
    c.rect(1.5 - 0.5, 8.5 - 0.5, 30, 28, lin_v(8, 28, c8(200, 200, 255), c8(132, 132, 232)), FOLDER_EDGE, r=1.5)
    c.line([(2.5, 9.6), (28.5, 9.6)], (1, 1, 1, 0.75))
    c.line([(2.5, 26.4), (28.5, 26.4)], c8(100, 100, 210, 0.8))
    return c


def enclosing_folder():
    c = folder()
    c.poly([(16, 11.5), (22, 17.5), (18.5, 17.5), (18.5, 24), (13.5, 24), (13.5, 17.5), (10, 17.5)], WHITE, FOLDER_EDGE)
    return c


def drive(c):
    """A hard drive seen from in front and above (0.991): a brushed metal
    lid with a pressed-in panel and screws, and a dark front with slots
    and a glowing green light."""
    lid = [(6.5, 3.5), (25.5, 3.5), (30.5, 20.5), (1.5, 20.5)]
    c.poly(lid, Linear((4, 3), (28, 21), c8(255, 255, 255), c8(206, 209, 220), c8(240, 241, 247), c8(182, 186, 200)), INK)
    for k in range(8):                                                       # brushed
        y = 5.2 + k * 1.9
        e = (y - 3.5) / 17 * 5
        c.line([(7.6 - e, y), (24.4 + e, y)], (1, 1, 1, 0.22) if k & 1 else c8(120, 124, 142, 0.16), 0.7)
    c.line([(7, 4.6), (25, 4.6)], (1, 1, 1, 0.95), 0.9)                      # light along the back
    c.line([(6.4, 5.2), (2.6, 19.2)], (1, 1, 1, 0.75), 0.8)
    c.poly([(8.9, 6.4), (23.1, 6.4), (26.2, 17.9), (5.8, 17.9)],
           Linear((8, 6), (24, 18), c8(196, 200, 213), c8(232, 234, 242), c8(210, 213, 224)), c8(132, 136, 154, 0.9), 0.7)
    c.line([(6.4, 18.7), (25.6, 18.7)], (1, 1, 1, 0.8), 0.7)
    for x, y in ((7.7, 5.7), (24.3, 5.7), (4.2, 18.8), (27.8, 18.8)):
        c.ellipse(x, y, 0.75, 0.6, c8(96, 100, 118))
    c.rect(1, 20, 31, 29, lin_v(20, 29, c8(122, 126, 144), c8(74, 78, 94), c8(44, 46, 58)), INK, r=1.6)
    c.line([(2.4, 21.5), (29.6, 21.5)], (1, 1, 1, 0.55), 0.8)
    for k in range(5):
        x = 4.5 + k * 2.6
        c.rect(x, 23.4, x + 1.3, 26.8, c8(20, 21, 30), r=0.6)
        c.line([(x + 1.55, 23.8), (x + 1.55, 26.6)], (1, 1, 1, 0.25), 0.5)
    c.ellipse(26, 25, 3.4, 3.2, Radial((26, 25), 3.3, c8(120, 255, 120, 0.8), c8(40, 220, 60, 0.0)))
    c.ellipse(26, 25, 1.4, 1.4, Radial((25.5, 24.5), 1.6, c8(230, 255, 220), c8(30, 205, 55)), c8(10, 90, 20, 0.9), 0.5)


def hard_disk():
    """A drive, with a paper label on its lid."""
    c = Art()
    drive(c)
    c.poly([(11, 8.4), (21, 8.4), (22.8, 15.6), (9.2, 15.6)], lin_v(8, 16, WHITE, c8(238, 238, 244)), c8(120, 124, 142), 0.6)
    c.poly([(11, 8.4), (21, 8.4), (21.5, 10.4), (10.5, 10.4)], c8(60, 128, 226))
    c.line([(11.4, 12.2), (20.6, 12.2)], c8(130, 134, 152), 0.7)
    c.line([(11, 13.9), (18, 13.9)], c8(130, 134, 152), 0.7)
    return c


def startup_disk():
    """The disk Ninefold started from: the drive with the 9 on its lid."""
    c = Art()
    drive(c)
    c.poly([(11.4, 7.3), (20.9, 7.3), (22.7, 17), (9.3, 17)],
           Linear((10, 7), (22, 17), c8(150, 92, 232), c8(98, 48, 190), c8(62, 26, 134)), c8(38, 16, 88), 0.9)
    c.line([(12, 8.3), (20.3, 8.3)], (1, 1, 1, 0.45), 0.6)
    cream = c8(255, 246, 224)
    c.ellipse(16, 11, 3.1, 2.7, None, cream, 1.5)
    c.line([(18.3, 11), (18.2, 13), (17, 14.8), (15, 15.7)], cream, 1.5)
    return c


def usb_drive():
    """A USB flash drive lying diagonally, plug to the upper right: a glossy
    blue body with a rounded end and a loop for a key ring, a metal plug
    with its two square windows, and a small activity light."""
    import math
    c = Art()
    a = math.radians(-38)
    cx, cy = 15.2, 16.8
    def at(x, y, k=1.12):
        x, y = x * k, y * k
        return (cx + x * math.cos(a) - y * math.sin(a), cy + x * math.sin(a) + y * math.cos(a))
    def rounded(x0, y0, x1, y1, r, n=6):
        pts = []
        for (px, py, a0) in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
            for k in range(n + 1):
                t = math.radians(a0 + 90 * k / n)
                pts.append(at(px + r * math.cos(t), py + r * math.sin(t)))
        return pts
    # the plug: a metal shell with two windows
    shell = Linear(at(0, -4), at(0, 4), c8(250, 250, 255), c8(214, 216, 228), c8(160, 162, 178))
    c.poly([at(8, -3.6), at(16.5, -3.6), at(16.5, 3.6), at(8, 3.6)], shell, INK)
    for x in (11, 13.8):
        c.poly([at(x, -1.9), at(x + 1.7, -1.9), at(x + 1.7, -0.3), at(x, -0.3)], c8(52, 54, 70), c8(30, 30, 40, 0.8), 0.5)
    c.line([at(8.5, -2.8), at(16, -2.8)], (1, 1, 1, 0.9), 0.7)
    # the body
    body = Linear(at(0, -5.5), at(0, 5.5), c8(110, 180, 255), c8(40, 110, 230), c8(22, 62, 168), c8(16, 40, 120))
    c.poly(rounded(-14, -5.5, 9, 5.5, 3), body, c8(10, 24, 80))
    c.poly(rounded(-12.6, -4.4, 7.6, -0.6, 1.8), Linear(at(0, -4.4), at(0, -0.6), (1, 1, 1, 0.55), (1, 1, 1, 0.08)))
    c.line([at(7.2, -4.6), at(7.2, 4.6)], c8(10, 24, 80, 0.7), 0.8)          # where the cap would end
    # a loop for a key ring, and the light
    c.ellipse(*at(-11.3, 0), 1.7, 1.7, c8(14, 30, 90), (1, 1, 1, 0.5), 0.6)
    lx, ly = at(3.5, 2.6)
    c.ellipse(lx, ly, 2.4, 2.4, Radial((lx, ly), 2.2, c8(140, 255, 140, 0.7), c8(40, 220, 60, 0.0)))
    c.ellipse(lx, ly, 0.9, 0.9, Radial((lx - 0.3, ly - 0.3), 1.0, c8(230, 255, 220), c8(40, 210, 60)))
    return c


def sd_card():
    """A memory card: a dark body with the corner cut off, gold contacts
    along the top, a lock switch on its edge and a printed label."""
    c = Art()
    body = [(5.5, 1.5), (21.5, 1.5), (27.5, 7.5), (27.5, 30.5), (5.5, 30.5)]
    c.poly(body, Linear((5, 2), (28, 30), c8(78, 82, 96), c8(46, 48, 60), c8(28, 30, 38)), c8(12, 12, 20))
    c.line([(6.5, 2.6), (21, 2.6), (26.4, 8)], (1, 1, 1, 0.30), 0.8)        # a highlight on the top edges
    for k, x in enumerate((8, 10.6, 13.2, 15.8, 18.4)):
        c.rect(x, 3.4, x + 1.9, 8.6, lin_v(3.4, 8.6, c8(255, 236, 150), c8(222, 170, 40), c8(176, 124, 18)),
               c8(120, 84, 10, 0.9), r=0.5, w=0.6)
    c.rect(21, 6.6, 22.9, 8.6, lin_v(6.6, 8.6, c8(255, 236, 150), c8(176, 124, 18)), c8(120, 84, 10, 0.9), r=0.5, w=0.6)
    c.rect(4.2, 10, 6.6, 16.5, lin_v(10, 16.5, c8(250, 250, 255), c8(196, 198, 210)), c8(30, 30, 40), r=0.6, w=0.6)  # lock
    label = Linear((8, 11), (25, 28), c8(70, 170, 255), c8(36, 110, 230), c8(28, 70, 180))
    c.rect(8.5, 11, 25, 28, label, c8(14, 40, 110, 0.9), r=1.6, w=0.7)
    c.rect(9.3, 11.8, 24.2, 17.5, lin_v(11.8, 17.5, (1, 1, 1, 0.38), (1, 1, 1, 0.04)), r=1.2)
    s_pts = [(15.6, 15.6), (13.4, 15.2), (12.5, 16.6), (13.5, 18.2), (15.1, 18.8), (15.9, 20.4), (14.9, 21.8), (12.4, 21.4)]
    c.line(s_pts, WHITE, 1.4)                                                # "SD", in white
    c.line([(17.5, 15.5), (17.5, 21.7)], WHITE, 1.4)
    c.line([(17.5, 15.5), (19.2, 15.6), (20.7, 16.9), (21.1, 18.6), (20.7, 20.3), (19.2, 21.6), (17.5, 21.7)], WHITE, 1.4)
    c.line([(11.5, 24.8), (22, 24.8)], (1, 1, 1, 0.55), 0.9)
    return c


def bin_body(c, full, rim=9.5):
    """The Bin: a tapered, ribbed metal can with its lid."""
    body = [(7, rim), (25, rim), (23.2, 29.5), (8.8, 29.5)]
    metal = lin_h(7, 25, c8(150, 152, 166), c8(236, 238, 246), c8(250, 250, 255), c8(206, 208, 220), c8(126, 128, 144))
    c.poly(body, metal, INK)
    for k in range(5):                                   # ribs, closer together at the bottom
        xt = 10 + k * 3
        xb = 11.2 + k * 2.4
        c.line([(xt, rim + 2.2), (xb, 27.4)], c8(100, 102, 118, 0.75), 0.9)
        c.line([(xt + 0.9, rim + 2.2), (xb + 0.8, 27.4)], (1, 1, 1, 0.65), 0.7)
    c.rect(8.5, 27.2, 23.5, 30, lin_h(8.5, 23.5, c8(120, 122, 136), c8(210, 212, 224), c8(110, 112, 126)), INK, r=1)
    if not full:
        c.rect(4.5, 5.5, 27.5, rim + 1, lin_h(4.5, 27.5, c8(140, 142, 158), c8(244, 245, 252), c8(222, 224, 234),
                                             c8(120, 122, 138)), INK, r=1.5)
        c.line([(6, 6.8), (26, 6.8)], (1, 1, 1, 0.9), 0.8)
        c.rect(12.5, 2.5, 19.5, 6, None, INK, r=1.5, w=1.2)          # the handle
        c.line([(13.6, 3.6), (18.4, 3.6)], (1, 1, 1, 0.7), 0.6)


def bin_empty():
    c = Art()
    bin_body(c, False)
    return c


def bin_full():
    """The Bin with things in it: papers piled above the rim and the lid
    hinged open at the right, resting on them."""
    import math
    c = Art()
    c.poly([(6.5, 12.5), (5, 4.5), (11.5, 3.2), (13, 12.5)], lin_v(3, 12, WHITE, c8(224, 226, 236)), c8(90, 92, 110))
    text_lines(c, 7, 11, [6.6, 8.6], c8(140, 144, 165))
    c.ellipse(15.5, 10.2, 3.6, 2.8, Radial((14.6, 9.4), 4, WHITE, c8(208, 212, 226)), c8(90, 92, 110), 0.8)
    c.line([(13.4, 9.6), (15.6, 10.8), (17.6, 9.8)], c8(150, 154, 172), 0.6)   # crumples
    c.ellipse(10.5, 11.6, 2.6, 1.7, Radial((10, 11), 3, c8(255, 246, 170), c8(236, 210, 90)), c8(120, 100, 30), 0.8)
    bin_body(c, True, rim=12)
    a_ = math.radians(24)
    def rot(x, y, cx=28.0, cy=12.3):
        return (cx + (x - cx) * math.cos(a_) - (y - cy) * math.sin(a_),
                cy + (x - cx) * math.sin(a_) + (y - cy) * math.cos(a_))
    lid = [rot(8, 8.6), rot(28.5, 8.6), rot(28.5, 12.3), rot(8, 12.3)]
    c.poly(lid, Linear(rot(8, 10), rot(28.5, 10), c8(140, 142, 158), c8(244, 245, 252), c8(222, 224, 234),
                       c8(120, 122, 138)), INK)
    c.line([rot(9.5, 9.7), rot(27, 9.7)], (1, 1, 1, 0.9), 0.8)
    c.line([rot(15, 8.6), rot(15, 6.6), rot(20.5, 6.6), rot(20.5, 8.6)], INK, 1.2)   # its handle
    return c


def disk_image():
    c = document()
    c.poly([(8.5, 17.5), (10.5, 15.5), (23.5, 15.5), (21.5, 17.5)], c8(235, 235, 242), INK)
    c.poly([(21.5, 17.5), (23.5, 15.5), (23.5, 22.5), (21.5, 24.5)], c8(160, 160, 172), INK)
    c.rect(8, 17, 22, 25, lin_v(17, 25, c8(225, 225, 235), c8(180, 180, 192)), INK)
    c.ellipse(18.5, 21.5, 1.2, 1.2, c8(40, 210, 40))
    return c


def shared_library():
    """A PowerPC shared library: a page holding two jigsaw pieces, one
    fitted into the other."""
    c = document()
    blue = lin_v(12, 22, c8(120, 180, 255), c8(30, 100, 210))
    gold = lin_v(12, 22, c8(255, 222, 120), c8(220, 150, 20))
    c.rect(16, 13, 24.5, 22, gold, c8(130, 80, 0), r=1)
    c.ellipse(16.6, 17.5, 2.3, 2.3, blue, c8(20, 60, 140))    # the blue piece's knob, in the gold one
    c.rect(7.5, 13, 15.5, 22, blue, c8(20, 60, 140), r=1)
    c.rect(8.5, 14, 14.5, 16, (1, 1, 1, 0.4), r=0.8)
    c.rect(19, 14, 23.5, 16, (1, 1, 1, 0.4), r=0.8)
    return c


def chip(c, body_top, body_bottom, pin=c8(205, 205, 215)):
    for y in range(7, 27, 4):                       # pins, left and right
        c.rect(3, y, 8, y + 2, lin_v(y, y + 2, WHITE, pin), c8(110, 110, 120), r=0.5)
        c.rect(24, y, 29, y + 2, lin_v(y, y + 2, WHITE, pin), c8(110, 110, 120), r=0.5)
    c.rect(7, 3.5, 25, 29, lin_v(3, 29, body_top, body_bottom), c8(15, 15, 22), r=2)
    c.line([(8.5, 5), (23.5, 5)], (1, 1, 1, 0.25))
    c.ellipse(10, 7, 0.9, 0.9, (1, 1, 1, 0.5))       # pin 1


def kernel():
    c = Art()
    chip(c, c8(80, 80, 96), c8(30, 30, 40))
    c.rect(11, 11, 21, 21, lin_v(11, 21, c8(90, 190, 255), c8(0, 100, 200)), c8(0, 50, 110), r=1.5)
    c.rect(12, 12, 20, 15.5, (1, 1, 1, 0.35), r=1)
    return c


def sample_app():
    """The sample application on the test card: a little window of dots."""
    c = Art()
    c.rect(3, 5, 29, 28, lin_v(5, 28, c8(255, 236, 190), c8(250, 196, 110)), c8(120, 60, 0), r=2)
    c.rect(3, 5, 29, 11, lin_v(5, 11, c8(240, 140, 40), c8(190, 80, 0)), c8(120, 60, 0), r=2)
    c.line([(5, 6.6), (27, 6.6)], (1, 1, 1, 0.45))
    for x in range(7, 27, 5):
        c.ellipse(x + 1, 19.5, 2, 2, Radial((x + 0.4, 18.9), 2.4, c8(255, 140, 90), c8(180, 30, 0)))
    return c


def sample_doc():
    """Its documents."""
    c = document()
    c.rect(9, 10, 23.5, 13.5, lin_v(10, 14, c8(240, 140, 40), c8(190, 80, 0)), r=1)
    for x in range(9, 23, 4):
        c.ellipse(x + 1.5, 20.5, 1.6, 1.6, Radial((x + 1, 20), 2, c8(255, 140, 90), c8(180, 30, 0)))
    return c


def pencil(c, tip, end, width=3.4):
    """A yellow pencil from its tip to its end, with a pink eraser."""
    (tx, ty), (ex, ey) = tip, end
    L = ((ex - tx) ** 2 + (ey - ty) ** 2) ** 0.5
    ux, uy = (ex - tx) / L, (ey - ty) / L
    nx, ny = -uy * width / 2, ux * width / 2
    at = lambda d, s: (tx + ux * d + nx * s, ty + uy * d + ny * s)
    cone = 4.2
    c.poly([at(cone, -1), at(L - 3, -1), at(L - 3, 1), at(cone, 1)],
           Linear(at(0, -1), at(0, 1), c8(255, 230, 110), c8(255, 190, 30), c8(215, 140, 0)), c8(110, 70, 0))
    c.poly([at(L - 3, -1), at(L, -1), at(L, 1), at(L - 3, 1)], Linear(at(0, -1), at(0, 1), c8(255, 190, 200), c8(220, 110, 130)),
           c8(120, 50, 60))
    c.poly([at(0, 0), at(cone, -1), at(cone, 1)], c8(240, 205, 160), c8(110, 70, 0))
    c.poly([at(0, 0), at(1.6, -0.4), at(1.6, 0.4)], c8(50, 50, 60))


def sketch_app():
    """Sketch, the native sample application: a sheet with a squiggle and
    a pencil."""
    c = Art()
    c.rect(3.5, 2.5, 24.5, 28.5, lin_v(2, 29, WHITE, c8(232, 234, 244)), INK)
    pts = [(7, 21), (9, 15), (12, 11.5), (14, 15.5), (15, 20), (18, 17), (20.5, 11)]
    c.line(pts, c8(205, 35, 45), 1.8)
    pencil(c, (20.5, 27.5), (30, 7.5))
    return c


def mug_face(c, cx, top, k=1.0, card=WHITE):
    """A small face for Mugshot's icons: a head with a quiff and a
    moustache, drawn at scale k from the middle (cx) and top of the hair."""
    skin = c8(250, 250, 250)
    c.ellipse(cx, top + 8.5 * k, 5.6 * k, 7.2 * k, skin, INK, w=0.9)
    c.ellipse(cx - 0.6 * k, top + 2.6 * k, 5.4 * k, 2.8 * k, c8(30, 30, 36), INK, w=0.6)
    c.rect(cx - 5.6 * k, top + 2.4 * k, cx + 5.6 * k, top + 4.4 * k, c8(30, 30, 36))
    c.ellipse(cx - 2.1 * k, top + 7.6 * k, 0.7 * k, 0.7 * k, INK)
    c.ellipse(cx + 2.1 * k, top + 7.6 * k, 0.7 * k, 0.7 * k, INK)
    c.poly([(cx - 3.2 * k, top + 11.2 * k), (cx, top + 10.2 * k), (cx + 3.2 * k, top + 11.2 * k),
            (cx + 2.6 * k, top + 12.2 * k), (cx - 2.6 * k, top + 12.2 * k)], c8(30, 30, 36))


def mugshot_app():
    """Mugshot: an ID photograph: a face in front of height-chart lines,
    holding up a black case-number board."""
    c = Art()
    c.rect(3.5, 1.5, 28.5, 30.5, lin_v(1, 31, c8(236, 236, 240), c8(200, 200, 208)), INK, r=1.5)
    for y in (6, 10, 14, 18, 22, 26):
        c.line([(4.5, y), (27.5, y)], c8(150, 150, 160), 0.6)
    c.poly([(7, 30.5), (9, 24), (14, 22), (18, 22), (23, 24), (25, 30.5)], c8(70, 70, 80), INK, w=0.8)
    mug_face(c, 16, 5.5, 1.0)
    c.rect(9, 23.5, 23, 29, c8(24, 24, 28), WHITE, w=0.6)
    c.line([(11, 26.2), (21, 26.2)], WHITE, 1.0)
    return c


def mugshot_doc():
    """A Mugshot face: a page with a small photograph on it."""
    c = Art()
    page(c)
    c.rect(9.5, 6.5, 22.5, 22.5, c8(220, 220, 226), INK, w=0.6)
    for y in (10, 14, 18):
        c.line([(10, y), (22, y)], c8(160, 160, 170), 0.5)
    mug_face(c, 16, 8.5, 0.75)
    c.rect(12, 19, 20, 22, c8(24, 24, 28))
    text_lines(c, 9.5, 22.5, [25.5], short=())
    return c


def sonar_app():
    """Sonar, the native network and sound sample: a green radar screen
    with rings and a returning blip."""
    c = Art()
    c.ellipse(16, 16, 13.5, 13.5, lin_v(2, 30, c8(30, 90, 60), c8(10, 45, 30)), INK, w=1.2)
    for r in (4.5, 9):
        c.ellipse(16, 16, r, r, None, c8(120, 230, 150, 0.75), w=0.9)
    c.line([(16, 16), (26, 8)], c8(170, 255, 190), 1.4)
    c.ellipse(22.5, 11, 1.9, 1.9, c8(240, 255, 170), c8(60, 120, 40))
    return c


def music_note(c, x, y, k=1.0, colour=INK):
    """A pair of quavers joined by a beam, their heads at (x, y) and
    (x + 7k, y - 2k)."""
    for dx, dy in ((0, 0), (7 * k, -2 * k)):
        c.ellipse(x + dx, y + dy, 2.3 * k, 1.8 * k, colour)
        c.line([(x + dx + 2 * k, y + dy), (x + dx + 2 * k, y + dy - 10 * k)], colour, 1.2 * k)
    c.poly([(x + 2 * k - 0.6, y - 10 * k), (x + 9 * k + 0.6, y - 12 * k), (x + 9 * k + 0.6, y - 9.5 * k),
            (x + 2 * k - 0.6, y - 7.5 * k)], colour)


def jukebox_app():
    """Jukebox: a silver disc catching a rainbow, with a pair of notes in
    front of it at the lower right."""
    c = Art()
    c.ellipse(15, 14, 13, 13, Radial((10, 9), 18, c8(250, 250, 255), c8(200, 205, 225), c8(140, 145, 170)),
              c8(70, 72, 95), w=1.1)
    for r, col in ((10.5, c8(255, 120, 160, 0.55)), (9, c8(255, 210, 90, 0.55)), (7.5, c8(110, 220, 150, 0.55)),
                   (6, c8(110, 170, 255, 0.55))):
        c.ellipse(15, 14, r, r, None, col, w=1.2)
    c.ellipse(15, 14, 3.2, 3.2, c8(235, 236, 245), c8(90, 92, 115), w=0.9)
    c.ellipse(15, 14, 1.2, 1.2, c8(60, 62, 80))
    music_note(c, 19, 28, 1.0, c8(40, 70, 190))
    return c


def mp3_doc():
    """An MP3 file: a page with a pair of notes on it."""
    c = Art()
    page(c)
    music_note(c, 11, 24, 0.95, c8(60, 90, 200))
    return c


def waddlers_app():
    """Waddlers, the game: a little walker in a yellow hard hat and blue
    overalls on a grassy hill, with a lit hut door behind."""
    c = Art()
    c.ellipse(16, 30, 15, 9, lin_v(21, 30, c8(90, 190, 90), c8(40, 120, 50)), c8(30, 80, 35), w=1.0)
    c.rect(20.5, 9.5, 29.5, 20.5, lin_v(9, 21, c8(220, 170, 100), c8(180, 130, 70)), c8(100, 65, 30), r=0.8)
    c.poly([(19, 10), (25, 4.5), (31, 10)], c8(190, 60, 40), c8(120, 35, 20))
    c.rect(23.5, 14, 26.5, 20.5, c8(255, 220, 110))
    # the walker
    c.rect(9.5, 15.5, 15.5, 23.5, lin_v(15, 24, c8(70, 130, 230), c8(40, 90, 190)), INK, r=1.5)
    c.ellipse(12.5, 11.5, 3.6, 3.6, c8(245, 205, 170), INK, w=1.0)
    c.poly([(8.2, 10.2), (12.5, 5.6), (16.8, 10.2)], c8(250, 205, 30), INK)
    c.rect(7.5, 9.5, 17.5, 11.2, c8(250, 205, 30), INK, r=0.6)
    c.line([(10.5, 23.5), (9.5, 27)], INK, 1.6)
    c.line([(14.5, 23.5), (16, 27)], INK, 1.6)
    c.ellipse(13.8, 11.8, 0.7, 0.7, INK)
    return c


def doom_app():
    """Ninefold Doom: a cracked helmet's visor, with fire behind it."""
    c = Art()
    c.rect(2, 2, 30, 30, lin_v(2, 30, c8(250, 150, 40), c8(120, 16, 10)), INK, r=4)
    for x, h in ((5, 11), (9.5, 6), (14, 9.5), (18.5, 4.5), (23, 8.5), (27, 12)):
        c.poly([(x - 2.8, 19), (x, h), (x + 2.8, 19)], c8(255, 214, 92))
    c.poly([(7, 28), (5.5, 17), (9, 9.5), (16, 6.8), (23, 9.5), (26.5, 17), (25, 28), (20, 30), (12, 30)], lin_v(7, 30, c8(126, 150, 104), c8(44, 62, 42)), INK, w=1)
    c.poly([(8, 15.5), (24, 15.5), (22.8, 21), (18, 21.6), (16, 20), (14, 21.6), (9.2, 21)], lin_v(15, 22, c8(150, 220, 255), c8(24, 60, 120)), INK, w=1)
    c.poly([(10, 16.6), (14, 16.6), (12.4, 19.6), (10.6, 19.6)], WHITE)
    c.rect(13, 24.4, 19, 25.6, INK)
    c.rect(13, 26.8, 19, 28, INK)
    return c


def nightfair_app():
    """Night Fair: a silver ball over a flipper, under coloured bulbs."""
    c = Art()
    c.rect(2, 2, 30, 30, lin_v(2, 30, c8(30, 26, 90), c8(90, 44, 130)), INK, r=4)
    for x, y, col in ((6, 9, c8(255, 210, 80)), (10.5, 6.4, c8(255, 110, 120)), (16, 5.4, c8(110, 210, 255)),
                      (21.5, 6.4, c8(255, 210, 80)), (26, 9, c8(255, 110, 120))):
        c.ellipse(x, y, 1.6, 1.6, col)
    c.line([(7, 20.5), (20, 26)], INK, 7.0)
    c.line([(7, 20.5), (20, 26)], c8(255, 244, 224), 5.2)
    c.line([(7, 20.5), (20, 26)], c8(226, 56, 80), 3.0)
    c.ellipse(18.5, 15, 5, 5, lin_v(10, 20, c8(244, 246, 255), c8(106, 112, 136)), INK, w=0.9)
    c.ellipse(16.8, 13, 1.5, 1.2, WHITE)
    return c


def paperwings_app():
    """Paper Wings: a paper plane on its way through a gold ring."""
    c = Art()
    c.ellipse(16, 16, 14.5, 14.5, lin_v(1, 31, c8(70, 150, 232), c8(206, 236, 250)), INK)
    c.ellipse(20, 13, 8.6, 9.4, INK)
    c.ellipse(20, 13, 7.8, 8.6, lin_v(4, 22, c8(255, 226, 96), c8(236, 160, 24)))
    c.ellipse(20, 13, 5.4, 6.2, INK)
    c.ellipse(20, 13, 4.7, 5.5, lin_v(8, 20, c8(120, 184, 240), c8(190, 226, 248)))
    c.poly([(24, 9), (1.5, 18.5), (9.5, 21)], WHITE, INK, w=0.9)
    c.poly([(24, 9), (9.5, 21), (11, 29)], c8(176, 182, 204), INK, w=0.9)
    c.poly([(24, 9), (11, 29), (20.5, 24.5)], c8(240, 242, 250), INK, w=0.9)
    c.poly([(5, 17.6), (2.4, 18.5), (7.6, 20.1), (9.8, 18.7)], c8(224, 72, 72))
    return c


def gamesroom_app():
    """Games Room: a gold cup, and the controller that won it."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 31, c8(74, 52, 168), c8(28, 18, 78)), INK, r=5)
    for s in (-1, 1):
        c.ellipse(16 + s * 7, 8.6, 3.6, 3.4, c8(226, 150, 30), INK, w=0.8)
        c.ellipse(16 + s * 7, 8.6, 1.9, 1.7, c8(56, 40, 132))
    c.poly([(9.4, 4.4), (22.6, 4.4), (21.6, 11), (18.8, 14.4), (17.4, 15), (17.4, 18), (20, 19.4), (12, 19.4), (14.6, 18), (14.6, 15), (13.2, 14.4), (10.4, 11)],
           lin_v(4, 19, c8(255, 236, 150), c8(222, 142, 20)), INK, w=0.9)
    c.ellipse(16, 4.6, 6.6, 1.5, c8(176, 108, 10), INK, w=0.8)
    c.line([(12, 7), (12.6, 10.6)], c8(255, 252, 226), 1.3)
    c.poly([(8, 18.4), (24, 18.4), (27.4, 21), (29.4, 27.6), (27.6, 29.6), (25, 28.6), (22, 25.6), (10, 25.6), (7, 28.6), (4.4, 29.6), (2.6, 27.6), (4.6, 21)],
           lin_v(18, 30, c8(252, 250, 255), c8(188, 182, 214)), INK, w=1)
    c.line([(7.6, 22), (11.6, 22)], c8(60, 50, 96), 1.5)
    c.line([(9.6, 20), (9.6, 24)], c8(60, 50, 96), 1.5)
    for x, y, k in ((22.4, 20.4, c8(250, 190, 50)), (24.4, 22.2, c8(236, 70, 90)), (20.4, 22.2, c8(70, 140, 250)), (22.4, 24, c8(70, 190, 110))):
        c.ellipse(x, y, 1.15, 1.15, k)
    return c


def knickknacks_app():
    """Knick-Knacks: a lava lamp and a snow globe side by side."""
    c = Art()
    c.rect(0.5, 27, 31.5, 31, lin_v(27, 31, c8(214, 150, 92), c8(128, 74, 38)), INK, r=1)
    c.poly([(4.6, 4.5), (9.4, 4.5), (12, 20.5), (2, 20.5)], lin_v(4, 21, c8(110, 30, 96), c8(196, 40, 92)), INK, w=1)
    c.ellipse(7, 17.8, 3.6, 2.7, c8(255, 104, 72))
    c.ellipse(7.2, 11.6, 2.1, 2.5, c8(255, 158, 66))
    c.ellipse(6.6, 7.2, 1.1, 1.3, c8(255, 190, 84))
    c.poly([(5.2, 1.4), (8.8, 1.4), (9.8, 5), (4.2, 5)], lin_v(1, 5, c8(246, 214, 130), c8(180, 132, 50)), INK, w=0.8)
    c.poly([(1.6, 20.5), (12.4, 20.5), (9.6, 24.2), (12.2, 28.4), (1.8, 28.4), (4.4, 24.2)], lin_v(20, 29, c8(246, 214, 130), c8(160, 112, 40)), INK, w=0.9)
    c.ellipse(21.5, 15, 8.6, 8.6, lin_v(6, 24, c8(34, 66, 150), c8(140, 184, 236)), INK, w=1)
    c.poly([(14, 18.6), (18, 17), (22, 16.8), (26, 17.2), (29, 18.6), (27.4, 21.2), (24, 23), (19, 23), (15.6, 21.2)], lin_v(17, 23, WHITE, c8(196, 214, 244)))
    c.poly([(20.4, 17.8), (20.4, 13.2), (23.4, 10.6), (26.4, 13.2), (26.4, 17.8)], c8(226, 160, 100), c8(90, 50, 40), w=0.6)
    c.poly([(19.2, 13.6), (23.4, 9.6), (27.6, 13.6)], WHITE, c8(120, 140, 190), w=0.6)
    c.rect(22.4, 14.6, 24.4, 17, c8(255, 226, 110))
    c.poly([(17.6, 9.6), (20, 17.8), (15.2, 17.8)], c8(40, 128, 84))
    for x, y in ((19, 9), (22.5, 7.6), (26.6, 10), (15.6, 12.4), (28, 14)):
        c.ellipse(x, y, 0.7, 0.7, WHITE)
    c.poly([(15.4, 23), (27.6, 23), (29.6, 28.4), (13.4, 28.4)], lin_v(23, 29, c8(190, 60, 64), c8(96, 22, 30)), INK, w=0.9)
    return c


def quiznight_app():
    """Quiz Night: a question mark in a ring of six colours."""
    c = Art()
    c.ellipse(16, 16.6, 15.2, 14.8, lin_v(1, 31, c8(240, 200, 120), c8(150, 98, 40)), INK, w=1)
    ring = [(47, 127, 208), (201, 138, 30), (47, 154, 88), (194, 64, 143), (122, 82, 196), (217, 83, 47)]
    for k, col in enumerate(ring):
        a, b = math.tau * k / 6 - 1.4, math.tau * (k + 1) / 6 - 1.6
        pts = [(16 + 13.2 * math.cos(a + (b - a) * t / 6), 16.4 + 12.8 * math.sin(a + (b - a) * t / 6)) for t in range(7)]
        c.poly(pts + [(16, 16.4)], c8(*col))
    c.ellipse(16, 16.4, 8.8, 8.6, lin_v(8, 25, c8(42, 106, 88), c8(18, 54, 48)), INK, w=0.8)
    Y = c8(255, 226, 138)
    pts = [(12.9, 13.4), (13.4, 11.6), (15, 10.6), (17, 10.6), (18.7, 11.8), (19, 13.6), (18, 15.2), (16.4, 16.4), (16, 18.6)]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        for t in range(9):
            c.ellipse(x0 + (x1 - x0) * t / 8, y0 + (y1 - y0) * t / 8, 1.25, 1.25, Y)
    c.ellipse(16, 21.8, 1.5, 1.5, Y)
    return c


def routeone_app():
    """Route One: a football on its way up, off the grass."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 24, c8(36, 82, 190), c8(126, 190, 250)), INK, r=5)
    c.poly([(1.2, 21.5), (30.8, 17.5), (30.8, 28.2), (28.2, 30.8), (3.8, 30.8), (1.2, 28.2)], lin_v(18, 31, c8(64, 176, 64), c8(16, 104, 36)))
    c.line([(1.4, 27.4), (30.6, 23.2)], WHITE, 1.1)
    c.ellipse(11.5, 27.6, 7, 1.7, c8(6, 50, 16, 0.5))
    for k, w in ((0, 2.2), (1, 1.6), (2, 1.0)):
        c.line([(5.4 + 2.2 * k, 24.6 - 3.2 * k - k), (8 + 2.2 * k, 21.4 - 3.2 * k - k)], c8(255, 214, 60), w)
    c.ellipse(18.6, 12.4, 9.2, 9.2, lin_v(3, 22, WHITE, c8(198, 206, 222)), INK, w=1)
    import math
    K = c8(26, 26, 36)
    def pent(x, y, r, turn, sx=1., sy=1.):
        return [(x + sx * r * math.sin(turn + k * math.tau / 5), y - sy * r * math.cos(turn + k * math.tau / 5)) for k in range(5)]
    mid = pent(18.2, 12.2, 3.4, .2)
    c.poly(mid, K)
    for k, (x, y) in enumerate(mid):
        dx, dy = x - 18.2, y - 12.2
        c.line([(x, y), (18.2 + dx * 1.85, 12.2 + dy * 1.85)], K, .9)
        a = .2 + k * math.tau / 5
        q = [(18.4 + 8.7 * math.sin(a + d), 12.3 - 8.7 * math.cos(a + d)) for d in (-.3, 0, .3)] + [(18.3 + 6.4 * math.sin(a + d), 12.25 - 6.4 * math.cos(a + d)) for d in (.16, -.16)]
        c.poly(q, K)
    c.ellipse(18.6, 12.4, 9.2, 9.2, None, INK, w=1)
    return c


def sundayrun_app():
    """The Sunday Run: a red sports car, a striped sun, and the road to it."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 20, c8(70, 34, 120), c8(255, 132, 92)), INK, r=6)
    c.ellipse(16, 13.4, 8.4, 8.4, lin_v(5, 21, c8(255, 236, 130), c8(255, 110, 120)))
    for k, y in enumerate((11.6, 14.0, 16.4)):
        c.rect(7, y, 25, y + .5 + .25 * k, c8(214, 84, 108))
    c.poly([(1.2, 19), (30.8, 19), (30.8, 27), (27, 30.8), (5, 30.8), (1.2, 27)], lin_v(19, 31, c8(64, 120, 92), c8(34, 84, 70)))
    c.poly([(14.6, 19), (17.4, 19), (27.6, 30.8), (4.4, 30.8)], c8(70, 66, 86))
    for a, b, w in ((20, 21.2, .25), (22.6, 24.6, .5)):
        c.poly([(16 - w, a), (16 + w, a), (16 + w * 1.4, b), (16 - w * 1.4, b)], c8(250, 246, 236))
    K, R = c8(28, 22, 38), lin_v(18, 28, c8(255, 112, 100), c8(198, 20, 40))
    c.rect(7.4, 25.6, 11, 29.8, K, r=1), c.rect(21, 25.6, 24.6, 29.8, K, r=1)
    c.poly([(10.2, 20.4), (11.6, 17.8), (20.4, 17.8), (21.8, 20.4)], c8(60, 30, 52), INK, w=.8)
    c.ellipse(13.2, 18, 1.7, 1.7, K), c.poly([(11.7, 17.4), (11.7, 15.2), (13, 16.5), (14.7, 15.2), (14.7, 17.4)], K)
    c.ellipse(18.9, 17.6, 1.6, 1.7, c8(244, 200, 170)), c.poly([(17, 17), (17.4, 15.4), (20.6, 15.4), (21, 17)], c8(110, 96, 88))
    c.poly([(6.4, 23.2), (8.4, 20.2), (12, 19.6), (20, 19.6), (23.6, 20.2), (25.6, 23.2), (25.2, 27), (23, 28), (9, 28), (6.8, 27)], R, INK, w=1)
    for x in (9.4, 12.2, 19.8, 22.6):
        c.ellipse(x, 24, 1.15, 1.15, c8(255, 226, 150), c8(120, 10, 30), w=.5)
    c.rect(13.6, 25.2, 18.4, 27, c8(255, 206, 74))
    return c


def bedpan_app():
    """Bedpan Alley: an enamel bedpan with a thermometer in it, looking sorry for itself."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 31, c8(150, 226, 204), c8(40, 146, 132)), INK, r=5)
    for k in range(4):
        c.rect(1 + 8 * k, 21 + (k & 1) * 0, 5 + 8 * k, 26, c8(255, 255, 255, 0.22))
        c.rect(5 + 8 * k, 26, 9 + 8 * k if k < 3 else 31, 31, c8(255, 255, 255, 0.22))
    c.ellipse(16, 27.2, 12.6, 2.6, c8(10, 60, 60, 0.35))
    E = lin_v(9, 27, c8(255, 255, 255), c8(206, 214, 226))
    c.poly([(3.2, 14), (28.8, 14), (26.4, 23), (22.4, 26.8), (9.6, 26.8), (5.6, 23)], E, INK, w=1)
    c.ellipse(16, 13.6, 13.4, 4.6, E, c8(30, 60, 150), w=1.5)
    c.ellipse(16, 13.8, 9.6, 2.7, c8(120, 134, 160), c8(70, 80, 110), w=.6)
    c.line([(20.6, 14), (25.4, 3.2)], INK, 3.6)
    c.line([(20.6, 14), (25.4, 3.2)], WHITE, 2.2)
    c.line([(20.8, 13.6), (23.6, 7.2)], c8(226, 30, 50), 1.0)
    for x in (11.8, 20.2):
        c.ellipse(x, 20, 1.3, 1.7, INK)
        c.ellipse(x - .4, 19.4, .5, .5, WHITE)
    c.line([(13.2, 24.2), (14.4, 23.3), (16, 23), (17.6, 23.3), (18.8, 24.2)], INK, 1.1)
    for x in (8.6, 23.4):
        c.ellipse(x, 22.4, 1.6, 1, c8(250, 120, 130, 0.7))
    return c


def tall_app():
    """Must Be This Tall: the stick, its arm, and somebody who nearly is."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 31, c8(110, 196, 255), c8(206, 238, 255)), INK, r=5)
    c.poly([(1, 25), (31, 25), (31, 28), (28.4, 31), (3.6, 31), (1, 28)], lin_v(25, 31, c8(120, 204, 96), c8(54, 140, 70)))
    for a, b in ((24.6, 5.4), (20.6, 7)):
        c.ellipse(a, b, 2.6, 1.7, c8(255, 255, 255, 0.85))
    c.rect(3.2, 3, 10, 29, lin_h(3, 10, c8(255, 250, 232), c8(224, 210, 172)), INK, r=1)
    for k in range(7):
        c.line([(4, 6 + k * 3.2), (7.6 if k % 2 else 6, 6 + k * 3.2)], INK, .9)
    R = lin_v(8, 13, c8(255, 104, 88), c8(190, 24, 44))
    c.rect(1.8, 8.4, 29.6, 12.8, R, INK, r=1)
    c.ellipse(6.4, 10.6, 1, 1, c8(255, 240, 200))
    c.ellipse(20.4, 29, 6, 1.4, c8(20, 70, 40, 0.4))
    c.rect(17, 25, 19.8, 29, c8(50, 70, 150), INK, r=.8), c.rect(21, 25, 23.8, 29, c8(50, 70, 150), INK, r=.8)
    c.poly([(16.4, 21.4), (24.4, 21.4), (25, 26.4), (15.8, 26.4)], c8(255, 200, 60), INK, w=.9)
    c.ellipse(20.4, 18.4, 4.5, 4.3, c8(250, 206, 168), INK, w=.9)
    c.poly([(15.9, 17.6), (16.6, 14.8), (19, 13.7), (22.4, 13.8), (24.4, 15.2), (24.9, 17.6), (22.6, 16.2), (19, 16.6)], c8(226, 110, 40), INK, w=.6)
    for x in (18.8, 22):
        c.ellipse(x, 18.8, .7, 1, INK)
    c.line([(19, 20.8), (20.4, 21.3), (21.8, 20.8)], INK, .8)
    return c


def nofault_app():
    """No Fault Found: an old monitor with a plaster on it, smiling, and a screwdriver."""
    c = Art()
    c.rect(3, 26.4, 29, 30.6, lin_v(26, 31, c8(232, 222, 196), c8(186, 172, 140)), INK, r=1.6)
    c.rect(1.6, 2, 30.4, 26.4, lin_v(2, 26, c8(246, 238, 214), c8(204, 192, 160)), INK, r=4)
    c.rect(4.6, 4.8, 27.4, 21.4, c8(38, 34, 52), r=3)
    c.rect(5.6, 5.8, 26.4, 20.4, lin_v(5, 21, c8(20, 40, 176), c8(8, 14, 104)), r=2.4)
    G = c8(110, 255, 130)
    for x in (10.4, 18.8):
        c.rect(x, 8.6, x + 2.8, 12.2, G)
    for x, y in ((8.6, 14), (10.2, 15.6), (12.2, 16.8), (14.6, 17), (17, 16.8), (19.4, 15.6), (21, 14)):
        c.rect(x, y, x + 2.4, y + 1.6, G)
    c.ellipse(26, 23.9, 1, 1, c8(255, 70, 60), INK, w=.5)
    for k in range(4):
        c.rect(5 + k * 2.2, 23.2, 6.2 + k * 2.2, 24.8, c8(150, 138, 110))
    c.poly([(21.6, 1.2), (30.9, 7.6), (28.6, 11), (19.3, 4.6)], c8(250, 196, 150), c8(150, 92, 60), w=.8)
    c.poly([(24.4, 3.9), (28.2, 6.5), (26.2, 9.2), (22.5, 6.6)], c8(232, 160, 112))
    c.poly([(14, 31.2), (14, 28.4), (23.4, 28.4), (23.4, 31.2)], c8(214, 220, 230), INK, w=.8)
    c.poly([(22.4, 26.8), (30.6, 26.8), (30.6, 31.6), (22.4, 31.6)], lin_v(26, 32, c8(255, 96, 84), c8(190, 20, 40)), INK, w=.9)
    return c


def skirting_app():
    """Skirting Board Grand Prix: a very small red car on a gingham cloth."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, c8(246, 240, 226), INK, r=5)
    for k in range(4):
        c.rect(1 + 8 * k, 1, 5 + 8 * k, 31, c8(150, 184, 230, 0.6))
        c.rect(1, 1 + 8 * k, 31, 5 + 8 * k, c8(150, 184, 230, 0.6))
    c.poly([(5, 26), (9, 29.5), (29, 13), (26, 9)], c8(40, 40, 70, 0.3))
    K, R = c8(28, 24, 38), lin_v(6, 26, c8(255, 104, 96), c8(206, 24, 40))
    for q in ([(3.6, 17.4), (7.4, 14.2), (10, 17.2), (6.2, 20.6)], [(10.6, 25.4), (14.4, 22.2), (17, 25.2), (13.2, 28.6)], [(15.4, 7.2), (19, 4.2), (21.4, 7), (17.8, 10.2)], [(22.6, 15.4), (26.2, 12.4), (28.6, 15.2), (25, 18.4)]):
        c.poly(q, K)
    c.poly([(5.4, 21), (9, 18), (15, 25), (11.4, 28)], c8(150, 20, 34), INK, w=0.8)
    c.poly([(8.6, 20.4), (15.6, 11.6), (25.4, 6.2), (27.4, 8.6), (21.4, 18.4), (13, 25.4)], R, INK, w=1)
    c.poly([(20.6, 5), (22.4, 3.6), (30, 12.4), (28.2, 14)], c8(150, 20, 34), INK, w=0.8)
    c.ellipse(15.6, 17.6, 3.8, 3.8, K)
    c.ellipse(15.2, 17, 2.6, 2.6, WHITE)
    c.ellipse(22, 11.4, 1.7, 1.7, c8(255, 218, 74))
    return c


def nightout_app():
    """Edwin's Night Out: a cat on a ridge, and the moon."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 30, c8(38, 26, 92), c8(214, 104, 126)), INK, r=5)
    c.ellipse(20.5, 12, 8.6, 8.6, c8(255, 240, 204), c8(255, 250, 236), w=0.6)
    for x, y, r in ((17.4, 9.6, 1.5), (24, 13.6, 2), (21.6, 17.6, 1.2)):
        c.ellipse(x, y, r, r, c8(236, 212, 168))
    for x, y in ((5, 5), (9, 10), (4, 14), (29, 4)):
        c.ellipse(x, y, 0.6, 0.6, WHITE)
    c.poly([(1, 26.4), (31, 23.6), (31, 30), (28, 31), (4, 31), (1, 30)], lin_v(23, 31, c8(96, 108, 160), c8(52, 58, 100)))
    c.line([(1, 26.4), (31, 23.6)], c8(150, 164, 214), 1.1)
    K = c8(20, 18, 30)
    c.line([(12, 24.4), (7, 25.4), (4.6, 22), (6.4, 18.8)], K, 1.9)
    c.poly([(11, 25.2), (12, 19), (16, 15), (20, 16.4), (20.6, 24.6)], K)
    c.ellipse(18.6, 12.6, 4.7, 4.1, K)
    c.poly([(14.4, 11.4), (14.8, 5.6), (18.4, 9.2)], K)
    c.poly([(18.8, 9.2), (22.2, 5.6), (22.8, 11.4)], K)
    c.ellipse(17.2, 12.4, 0.9, 1.1, c8(240, 236, 84))
    c.ellipse(20.8, 12.4, 0.9, 1.1, c8(240, 236, 84))
    c.ellipse(18.4, 17.8, 1.5, 1.4, WHITE)
    return c


def innocent_app():
    """It Was Like That: Edwin at the edge of a shelf, and a vase that has just left it."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 30, c8(28, 60, 92), c8(40, 112, 112)), INK, r=5)
    c.ellipse(25, 6.6, 3.6, 3.6, c8(255, 246, 212), w=0)
    c.rect(1.5, 20.4, 22, 23.6, lin_v(20, 24, c8(226, 168, 104), c8(160, 104, 58)), INK, w=0.7)
    K, P = c8(26, 24, 36), c8(150, 148, 200)
    c.line([(6, 19), (3.2, 17), (3.4, 12)], K, 1.8)
    c.ellipse(9.4, 16.4, 5.4, 4.2, K, P, w=0.5)
    c.line([(12, 17), (18, 15.6), (21.4, 16.4)], K, 2.4)
    c.poly([(8.2, 9), (8.2, 3), (12, 6.4)], K, P, w=0.5)
    c.poly([(13, 6.4), (17, 3), (17, 9)], K, P, w=0.5)
    c.ellipse(12.6, 10, 5, 4.4, K, P, w=0.5)
    c.ellipse(12.6, 10, 4.5, 3.9, K, w=0)
    for x in (10.8, 14.8):
        c.ellipse(x, 9.6, 1.4, 1.5, c8(244, 236, 84), w=0)
        c.ellipse(x + 0.3, 9.7, 0.5, 1.1, K, w=0)
    c.ellipse(12.8, 15.6, 1.8, 1.5, WHITE, w=0)
    c.poly([(23.4, 21.6), (27.6, 20), (28.6, 21.6), (27.6, 23), (30, 27), (26, 30), (22.4, 27.4), (23.6, 23.4)], c8(78, 140, 220), INK, w=0.8)
    c.line([(23.4, 25.6), (28.4, 25)], WHITE, 0.9)
    return c


def nightout3d_app():
    """Edwin's Night Out 3D: the same cat, looking straight at you over a roof's corner."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 30, c8(44, 30, 112), c8(240, 122, 130)), INK, r=5)
    for x, y in ((4, 5), (28, 4), (26, 10), (6, 12)):
        c.ellipse(x, y, 0.6, 0.6, WHITE)
    c.poly([(16, 20.4), (31, 24), (16, 28.4), (1, 24)], c8(150, 164, 224))
    c.poly([(1, 24), (16, 28.4), (16, 31.4), (4, 31.4), (1, 30)], c8(92, 76, 150))
    c.poly([(31, 24), (16, 28.4), (16, 31.4), (28, 31.4), (31, 30)], c8(186, 92, 108))
    K, K2 = c8(28, 26, 42), c8(52, 48, 72)
    c.line([(21.6, 24), (26, 22), (26.4, 17), (24.6, 14.6)], K, 2)
    c.ellipse(16, 21.4, 6, 5, K)
    c.poly([(8, 11.4), (7.6, 2.6), (14.4, 6.8)], K)
    c.poly([(24, 11.4), (24.4, 2.6), (17.6, 6.8)], K)
    c.poly([(9.4, 8.6), (9.2, 5), (12.2, 7)], c8(232, 144, 160))
    c.poly([(22.6, 8.6), (22.8, 5), (19.8, 7)], c8(232, 144, 160))
    c.ellipse(16, 11.8, 8.6, 7.4, lin_v(4, 19, K2, K))
    for x in (12.4, 19.6):
        c.ellipse(x, 11, 2.7, 2.9, c8(255, 226, 76))
        c.ellipse(x, 11, 0.9, 2.4, c8(16, 16, 24))
        c.ellipse(x + .8, 9.8, .6, .6, WHITE)
    c.ellipse(16, 14.8, 1, .7, c8(232, 144, 160))
    c.rect(11, 18.2, 21, 20, c8(224, 60, 80), r=0.9)
    c.ellipse(16, 21.8, 2.1, 1.8, WHITE)
    return c


def slime_app():
    """Slime and Punishment: a snail with a sprout on its way."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 30, c8(74, 158, 242), c8(196, 238, 255)), INK, r=5)
    c.poly([(1, 25), (9, 23.6), (18, 25), (31, 22.6), (31, 30), (28, 31), (4, 31), (1, 30)], lin_v(23, 31, c8(144, 232, 88), c8(48, 134, 44)))
    B = c8(240, 216, 160)
    c.poly([(4, 26.6), (8, 22.6), (17, 21), (18, 15.6), (24, 14.6), (25.4, 18.4), (23, 26.6)], B, INK, w=0.9)
    c.line([(20, 15.4), (18.6, 9.6)], INK, 3)
    c.line([(23.6, 15.4), (24.6, 9.6)], INK, 3)
    c.line([(20, 16.4), (18.6, 9.6)], B, 1.5)
    c.line([(23.6, 16.4), (24.6, 9.6)], B, 1.5)
    for x in (18.6, 24.8):
        c.ellipse(x, 8.6, 2.6, 2.7, WHITE, INK, w=0.9)
        c.ellipse(x + .7, 8.8, 1.1, 1.3, INK)
    c.ellipse(11.4, 17.4, 7.4, 7.4, lin_v(10, 25, c8(255, 126, 110), c8(196, 42, 52)), INK, w=0.9)
    c.line([(6.6, 18.6), (7.6, 14), (11.6, 12.4), (15.6, 15), (15.4, 19.4), (11.8, 21), (9, 18.6), (10.6, 16.2), (12.8, 17.2)], c8(134, 24, 40), 1.2)
    c.line([(21.4, 19.4), (24.4, 18.6)], c8(150, 60, 60), 0.9)
    c.ellipse(5.4, 5.8, 3.4, 3.2, lin_v(3, 9, c8(150, 224, 110), c8(50, 138, 56)), INK, w=0.8)
    c.line([(3, 6.8), (5.4, 5.6), (7.6, 6.6)], c8(36, 104, 44), 0.7)
    return c


def engaged_app():
    """Engaged Tone: a red telephone with the world on the other end."""
    c = Art()
    c.ellipse(20.6, 10.6, 9.4, 9.4, lin_v(1, 20, c8(150, 212, 255), c8(28, 84, 190)), INK, w=0.9)
    c.poly([(14, 7), (18, 3.4), (22, 4.6), (20.4, 8), (16.6, 9.4)], c8(112, 204, 96))
    c.poly([(23, 9), (28, 8), (28.6, 13), (24.6, 16.4), (22.4, 12.6)], c8(92, 184, 84))
    R, D = c8(236, 76, 80), c8(176, 28, 48)
    c.poly([(3, 30.4), (6.6, 20), (23.4, 20), (27, 30.4)], lin_v(20, 31, R, D), INK, w=0.9)
    c.line([(4.6, 19.4), (9, 15.8), (21, 15.8), (25.4, 19.4)], INK, 6)
    c.line([(4.6, 19.4), (9, 15.8), (21, 15.8), (25.4, 19.4)], R, 4.2)
    c.line([(6.4, 16.8), (9.4, 14.8), (20.4, 14.8)], c8(255, 172, 168), 1)
    c.ellipse(15, 25.4, 4.4, 4, c8(255, 246, 228), INK, w=0.7)
    for x, y in ((12.4, 24.4), (13.8, 22.9), (16, 22.8), (17.6, 24.2), (17.6, 26.4), (12.6, 26.6)):
        c.ellipse(x, y, .6, .6, c8(96, 40, 52))
    c.ellipse(15, 25.4, 1.3, 1.2, D)
    return c


def tennis_app():
    """New Balls Please: a racket, and the ball about to meet it."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 31, c8(120, 206, 96), c8(44, 132, 62)), INK, r=5)
    c.line([(1.4, 24), (30.6, 17)], c8(255, 255, 255), 1.4)
    c.line([(5, 28.4), (12.4, 20)], INK, 4.6)
    c.line([(5, 28.4), (12.4, 20)], c8(150, 88, 44), 2.8)
    c.line([(5, 28.4), (7.4, 25.7)], c8(244, 244, 250), 2.8)
    c.ellipse(18, 13.4, 8.6, 9.2, lin_v(4, 23, c8(255, 112, 112), c8(200, 34, 60)), INK, w=0.9)
    c.ellipse(18, 13.4, 6.2, 6.8, c8(86, 168, 84), INK, w=0.6)
    for k in (-3.8, -1.3, 1.3, 3.8):
        c.line([(18 + k, 7.6 + abs(k) * .4), (18 + k, 19.2 - abs(k) * .4)], c8(246, 248, 255), 0.7)
        c.line([(12.6 + abs(k) * .4, 13.4 + k), (23.4 - abs(k) * .4, 13.4 + k)], c8(246, 248, 255), 0.7)
    c.ellipse(24.6, 22.6, 4.8, 4.8, lin_v(18, 27, c8(240, 255, 130), c8(176, 208, 32)), INK, w=0.9)
    c.line([(21.2, 20.4), (23.6, 21.6), (24.6, 24), (24.2, 26.6)], WHITE, 0.9)
    return c


def vectorbook_app():
    """VECTOR's booklet: the robot on a cover, and the pages under it."""
    c = Art()
    c.rect(6, 3.5, 29.5, 30, c8(226, 222, 208), INK, r=1)
    c.rect(4.6, 2.4, 28.4, 29, c8(246, 242, 230), INK, w=0.8, r=1)
    c.rect(2.5, 1, 27, 28, lin_v(1, 28, c8(24, 92, 180), c8(150, 206, 240)), INK, r=1)
    c.rect(3, 1.5, 5.4, 27.5, c8(10, 16, 34), None)
    c.poly([(7.4, 3), (25.6, 3), (24.8, 8), (6.8, 8)], c8(226, 84, 20), INK, w=0.7)
    c.poly([(8.6, 4), (24.4, 4), (24, 6.6), (8.2, 6.6)], c8(250, 250, 244), None)
    c.rect(12.6, 21, 19.6, 27, lin_v(21, 27, WHITE, c8(176, 184, 198)), INK, r=1.8, w=0.8)
    c.ellipse(16.2, 16, 7.2, 6.6, lin_v(9, 23, WHITE, c8(168, 178, 196)), INK, w=0.9)
    c.ellipse(16.2, 16.2, 5.4, 5.1, c8(20, 26, 48), None)
    c.ellipse(16.2, 16.2, 4.1, 4.1, lin_v(12, 20, c8(60, 150, 255), c8(90, 226, 255)), None)
    c.ellipse(16.2, 16.2, 2, 2, c8(8, 12, 30), None)
    c.ellipse(14.7, 14.6, 1.1, 1.1, WHITE, None)
    return c


def vector_app():
    """VECTOR: a small robot, nearly all eye."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 31, c8(246, 126, 40), c8(196, 58, 12)), INK, r=5)
    c.poly([(1, 24), (31, 17), (31, 27), (27, 31), (5, 31), (1, 27)], c8(150, 36, 8), None)
    c.line([(20.5, 5), (22.6, 1.8)], INK, 1.2)
    c.ellipse(23, 2, 1.1, 1.1, c8(255, 236, 130), INK, w=0.6)
    c.rect(11, 22.5, 21, 30.4, lin_v(22, 30, WHITE, c8(176, 184, 198)), INK, r=2.4, w=0.9)
    c.ellipse(16, 26.6, 1.9, 1.9, c8(110, 224, 255), c8(20, 70, 130), w=0.7)
    c.ellipse(4.8, 14.4, 2.4, 3.6, c8(255, 196, 60), INK, w=0.9)
    c.ellipse(27.2, 14.4, 2.4, 3.6, c8(255, 196, 60), INK, w=0.9)
    c.ellipse(16, 13.8, 10.6, 9.6, lin_v(4, 23, WHITE, c8(168, 178, 196)), INK, w=1)
    c.ellipse(16, 14, 8.2, 7.7, c8(20, 26, 48), None)
    c.ellipse(16, 14, 6.4, 6.4, lin_v(8, 20, c8(60, 150, 255), c8(90, 226, 255)), None)
    c.ellipse(16, 14, 3.1, 3.1, c8(8, 12, 30), None)
    c.ellipse(13.6, 11.4, 1.6, 1.6, WHITE, None)
    return c


def squarego_app():
    """Square Go: a handbag, on its way, and the star where it lands."""
    c = Art()
    c.rect(0.5, 0.5, 31.5, 31.5, lin_v(1, 31, c8(74, 128, 226), c8(28, 48, 132)), INK, r=5)
    c.line([(1.6, 25), (11, 30.4)], c8(120, 172, 255), 1.2)
    c.line([(1.6, 19), (8, 24.4)], c8(120, 172, 255), 1.2)
    c.poly([(20.5, 1.6), (22.6, 6.4), (27.4, 3.4), (26.4, 8.8), (31, 10.4), (26.6, 13), (28.8, 18), (23.6, 15.8), (20.4, 20), (18.4, 14.6), (12.6, 15.4), (16, 10.8), (12.4, 6.4), (17.8, 7)],
           lin_v(2, 20, c8(255, 246, 150), c8(255, 142, 32)), INK, w=0.9)
    c.line([(9, 18.6), (9.6, 11.6), (13.4, 9.4), (17, 12.4), (17.6, 18)], INK, 3.4)
    c.line([(9, 18.6), (9.6, 11.6), (13.4, 9.4), (17, 12.4), (17.6, 18)], c8(255, 150, 170), 1.7)
    c.poly([(6, 17), (21, 16.4), (24, 28), (4.4, 28.8)], lin_v(16, 29, c8(240, 66, 88), c8(162, 20, 56)), INK, w=1)
    c.poly([(6, 17), (21, 16.4), (21.8, 20), (13.8, 23), (5.6, 20.4)], c8(255, 112, 126), INK, w=0.8)
    c.ellipse(13.8, 22.4, 1.9, 1.9, lin_v(20, 25, c8(255, 246, 170), c8(230, 168, 40)), INK, w=0.8)
    return c


def ninegreens_app():
    """Nine Greens: a flag in its hole, and the ball nearly there."""
    c = Art()
    c.ellipse(16, 23.5, 14.5, 6.8, lin_v(16, 31, c8(120, 212, 116), c8(48, 150, 74)), INK)
    c.ellipse(19, 23, 3.6, 1.7, c8(16, 40, 22))
    c.line([(19, 23), (19, 2.5)], INK, 2.6)
    c.line([(19, 22.5), (19, 3)], c8(244, 244, 250), 1.3)
    c.poly([(19.5, 2.5), (30, 6.2), (19.5, 10.5)], lin_v(2, 11, c8(255, 110, 116), c8(204, 36, 56)), INK, w=0.9)
    c.ellipse(9.5, 22.5, 3.4, 3.4, lin_v(19, 26, WHITE, c8(190, 194, 206)), INK, w=0.9)
    return c


def lostcluster_app():
    """Lost Cluster: a torn blue letter, and the glass that found it."""
    c = Art()
    c.poly([(5, 2.5), (24, 2.5), (24, 14), (21, 16.5), (18, 14.5), (14.5, 17), (11, 14.5), (8, 16.5), (5, 14.5)],
           lin_v(2, 17, WHITE, c8(196, 216, 250)), INK)
    c.poly([(5, 19), (8, 21), (11, 19), (14.5, 21.5), (18, 19), (21, 21), (24, 18.5), (24, 29.5), (5, 29.5)],
           lin_v(18, 30, c8(236, 242, 255), c8(170, 192, 236)), INK)
    for y in (6, 9, 12, 24.5, 27):
        c.line([(8, y), (21 if y != 12 else 16, y)], c8(112, 60, 168), 1.1)
    c.line([(23, 23), (29.5, 29.5)], INK, 4.2)
    c.line([(23.4, 23.4), (29, 29)], c8(226, 160, 64), 2.2)
    c.ellipse(19, 18.5, 6, 6, c8(214, 236, 255), INK, w=1.6)
    c.ellipse(17.4, 16.6, 1.8, 1.4, WHITE)
    return c


def tincans_app():
    """Tin Cans: two tins and the string between them."""
    c = Art()
    c.line([(9, 18), (12, 25.5), (17, 27.5), (22, 25), (23.5, 19)], INK, 2.6)
    c.line([(9, 18), (12, 25.5), (17, 27.5), (22, 25), (23.5, 19)], c8(222, 176, 104), 1.2)
    for x, y, a, b in ((2, 5, c8(250, 150, 110), c8(206, 82, 56)), (17.5, 2.5, c8(120, 184, 246), c8(48, 104, 190))):
        c.rect(x, y, x + 12.5, y + 15.5, lin_v(y, y + 16, c8(246, 247, 252), c8(168, 172, 190)), INK, r=1.8)
        c.rect(x + 0.6, y + 4, x + 11.9, y + 12.6, lin_v(y + 4, y + 13, a, b))
        c.ellipse(x + 6.25, y + 1.2, 5.6, 1.4, WHITE, INK, w=0.7)
        c.ellipse(x + 4.1, y + 7.2, 0.9, 1.1, INK)
        c.ellipse(x + 8.4, y + 7.2, 0.9, 1.1, INK)
        c.line([(x + 3.8, y + 9.6), (x + 5.4, y + 10.9), (x + 7.2, y + 10.9), (x + 8.8, y + 9.6)], INK, 0.9)
    return c


def _magpie(c, dx=0.0, dy=0.0, s=1.0):
    """A magpie looking left: black and white, with a blue wing and a long
    green tail."""
    p = lambda pts: [(dx + s * x, dy + s * y) for x, y in pts]  # noqa: E731
    ink = c8(16, 18, 30)
    c.poly(p([(19, 15), (31, 25), (29.5, 28), (17, 21)]), lin_v(dy + 15 * s, dy + 28 * s, c8(40, 110, 96), c8(18, 44, 60)), ink, w=0.7)
    c.ellipse(dx + 14.5 * s, dy + 16 * s, 7.6 * s, 6.2 * s, lin_v(dy + 10 * s, dy + 22 * s, c8(44, 48, 70), ink), ink, w=0.7)
    c.ellipse(dx + 13 * s, dy + 19 * s, 5.4 * s, 3.8 * s, lin_v(dy + 15 * s, dy + 23 * s, WHITE, c8(214, 220, 232)))
    c.ellipse(dx + 9.5 * s, dy + 9 * s, 4.7 * s, 4.4 * s, lin_v(dy + 5 * s, dy + 13 * s, c8(56, 60, 84), ink), ink, w=0.7)
    c.poly(p([(5.6, 7.6), (0.6, 10), (5.8, 11)]), c8(64, 66, 78), ink, w=0.6)
    c.poly(p([(13, 12.5), (22, 15.5), (24, 20), (16.5, 18.5)]), lin_v(dy + 12 * s, dy + 20 * s, c8(96, 150, 236), c8(36, 70, 168)), ink, w=0.7)
    c.ellipse(dx + 8.2 * s, dy + 8.2 * s, 1.25 * s, 1.25 * s, WHITE)
    c.ellipse(dx + 7.9 * s, dy + 8.3 * s, 0.65 * s, 0.65 * s, ink)


def magpie_app():
    """Magpie: the bird on a nest, with a bright ring in it."""
    c = Art()
    _magpie(c, 1.0, -1.5, 0.98)
    for x in (12, 16):
        c.line([(x, 20.5), (x, 24)], c8(60, 60, 70), 1.1)
    c.poly([(2, 23), (25, 23), (21, 31), (6, 31)], lin_v(23, 31, c8(196, 146, 84), c8(118, 78, 38)), c8(70, 44, 20), w=0.8)
    for a, b in (((3, 25), (15, 29)), ((12, 24), (22, 28)), ((7, 30), (23, 24.5)), ((4, 27.5), (13, 24)), ((14, 30.5), (21, 29))):
        c.line([a, b], c8(236, 194, 130), 0.8)
    c.ellipse(6.5, 21.5, 2.2, 2.2, None, c8(240, 190, 50), w=1.2)
    return c


def torrent_doc():
    """A .torrent file: a page with the bird on it."""
    c = Art()
    page(c)
    _magpie(c, 6.5, 8, 0.62)
    return c


def flipside_app():
    """Flipside: a record half out of its sleeve, and an arrow each way."""
    c = Art()
    c.ellipse(20, 14, 10.5, 10.5, lin_v(3, 25, c8(70, 70, 84), c8(16, 16, 22)), INK, w=0.9)
    for r in (8.4, 6.6):
        c.ellipse(20, 14, r, r, None, c8(104, 104, 122), w=0.5)
    c.ellipse(20, 14, 4, 4, lin_v(10, 18, c8(255, 196, 80), c8(232, 110, 50)), c8(110, 50, 20), w=0.6)
    c.ellipse(20, 14, 0.9, 0.9, WHITE)
    c.rect(2, 4, 18.5, 24.5, lin_v(4, 25, c8(84, 176, 214), c8(34, 88, 158)), INK, r=1, w=1.0)
    c.poly([(2.6, 17), (8, 11), (12, 15), (15, 12), (18, 15.5), (18, 24), (2.6, 24)], lin_v(11, 24, c8(250, 214, 120), c8(234, 120, 90)))
    c.ellipse(7, 8.5, 1.9, 1.9, c8(255, 246, 214))
    for x, w, a, b in ((21, 1, c8(130, 226, 140), c8(36, 142, 70)), (27, -1, c8(255, 170, 120), c8(212, 74, 44))):
        y = 26 if w > 0 else 25.5
        c.poly([(x - 1.4, y - 5 * w), (x + 1.4, y - 5 * w), (x + 1.4, y), (x + 3.2, y), (x, y + 4.6 * w), (x - 3.2, y), (x - 1.4, y)], lin_v(20, 31, a, b), INK, w=0.7)
    return c


def shoebox_app():
    """Shoebox: cards standing up in an open cardboard box."""
    c = Art()
    c.poly([(7, 16), (9, 3), (22, 5), (21, 18)], lin_v(3, 18, WHITE, c8(214, 230, 250)), INK, w=0.9)
    c.poly([(9, 17), (13, 5.5), (26, 8.5), (24, 19)], lin_v(5, 19, c8(255, 250, 214), c8(248, 226, 150)), INK, w=0.9)
    c.ellipse(18.5, 11.5, 2.6, 2.6, c8(230, 80, 70))
    c.poly([(3, 15), (29, 15), (27, 29), (5, 29)], lin_v(15, 29, c8(222, 164, 104), c8(170, 112, 62)), INK, w=1.0)
    c.poly([(1.5, 14), (30.5, 14), (30, 18), (2, 18)], lin_v(14, 18, c8(240, 188, 128), c8(206, 146, 88)), INK, w=1.0)
    c.rect(11, 21, 21, 26, WHITE, c8(120, 80, 44), w=0.7)
    c.line([(13, 23.5), (19, 23.5)], c8(90, 90, 110), 0.9)
    return c


def shoebox_doc():
    """A box of cards: an index card with a picture and a button."""
    c = Art()
    c.rect(5, 4, 29, 22, c8(236, 220, 180), INK, r=1, w=0.8)
    c.rect(2.5, 8, 27, 28, lin_v(8, 28, WHITE, c8(238, 236, 226)), INK, r=1, w=1.0)
    c.rect(2.9, 11.5, 26.6, 12.3, c8(232, 110, 100))
    c.ellipse(9, 18.5, 3.4, 3.4, lin_v(15, 22, c8(255, 224, 110), c8(240, 176, 40)))
    c.rect(15, 21, 24.5, 25.5, lin_v(21, 26, c8(150, 184, 246), c8(80, 120, 210)), INK, r=1.4, w=0.7)
    for y in (15.5, 18):
        c.line([(15, y), (24, y)], c8(150, 150, 164), 0.8)
    return c


def tinker_app():
    """Tinker: a small window with a button in it, and a screwdriver."""
    c = Art()
    c.rect(2, 3, 26, 24, lin_v(3, 24, WHITE, c8(226, 232, 246)), INK, r=1.4, w=1.0)
    c.rect(2.6, 3.6, 25.4, 8, lin_v(3, 8, c8(120, 168, 244), c8(56, 98, 200)))
    c.rect(4.2, 4.8, 6.6, 7.0, WHITE)
    c.ellipse(9, 14, 3, 3, c8(248, 176, 60), INK, w=0.6)
    c.rect(14, 11.5, 23, 16, lin_v(11, 16, WHITE, c8(200, 204, 218)), INK, r=1.4, w=0.7)
    c.rect(5, 19, 17, 21, c8(150, 160, 184))
    c.poly([(12.6, 13.2), (14.6, 12.2), (23.4, 21.6), (21.6, 23.4)], lin_v(12, 24, c8(244, 246, 250), c8(150, 156, 170)), INK, w=0.7)
    c.poly([(20.4, 22.6), (22.6, 20.4), (30.4, 26.6), (30.6, 29.4), (29.4, 30.6), (26.6, 30.4)], lin_v(20, 31, c8(250, 110, 80), c8(184, 40, 36)), INK, w=1.0)
    c.line([(24.4, 23.6), (28.6, 27.4)], c8(255, 180, 160), 0.9)
    return c


def tinker_doc():
    """A project for Tinker: a sheet with a window drawn on it."""
    c = document()
    c.rect(8, 11, 24, 22, WHITE, c8(60, 90, 180), r=1, w=0.9)
    c.rect(8.4, 11.4, 23.6, 14, c8(90, 140, 230))
    c.ellipse(12, 18, 1.8, 1.8, c8(248, 176, 60))
    c.rect(15.5, 16.5, 21.5, 19.6, c8(214, 220, 234), c8(90, 100, 130), r=0.8, w=0.6)
    return c


def lightbox_app():
    """Lightbox: a slide in its mount, held up to the light."""
    c = Art()
    c.rect(2, 4.5, 30, 28, lin_v(4, 28, WHITE, c8(214, 214, 222)), INK, r=2)
    c.rect(6, 8.5, 26, 24, lin_v(8, 24, c8(90, 170, 240), c8(250, 210, 150)), c8(70, 70, 80), w=0.9)
    c.ellipse(20.5, 13, 2.6, 2.6, c8(255, 236, 130))
    c.poly([(6.5, 23.5), (12.5, 14.5), (17, 20), (20, 17), (25.5, 23.5)], lin_v(14, 24, c8(90, 80, 160), c8(50, 120, 90)))
    c.line([(6, 6.5), (11, 6.5)], c8(140, 140, 150), 1.0)
    return c


def daybook_app():
    """Daybook: an open desk diary with a ribbon and a bell."""
    c = Art()
    c.rect(1.5, 6, 30.5, 28, lin_v(6, 28, c8(170, 60, 60), c8(120, 30, 40)), INK, r=2)
    c.poly([(3.5, 5), (16, 7), (16, 26.5), (3.5, 24.5)], lin_v(5, 26, WHITE, c8(228, 226, 216)), c8(120, 110, 110), w=0.7)
    c.poly([(28.5, 5), (16, 7), (16, 26.5), (28.5, 24.5)], lin_v(5, 26, WHITE, c8(236, 234, 224)), c8(120, 110, 110), w=0.7)
    for k in range(4):
        c.line([(5.5, 9.5 + k * 3.6), (14, 10.9 + k * 3.6)], c8(150, 170, 220), 0.8)
    c.poly([(18, 9), (20.5, 8.6), (20.5, 16), (19.2, 14.6), (18, 16.4)], c8(230, 70, 70))
    c.ellipse(23.5, 20.5, 5, 5, lin_v(15, 25, c8(255, 224, 110), c8(230, 160, 30)), INK, w=0.9)
    c.rect(17.6, 22.6, 29.4, 25, lin_v(22, 25, c8(255, 214, 90), c8(210, 140, 20)), INK, w=0.9, r=1)
    c.ellipse(23.5, 26.3, 1.5, 1.5, INK)
    return c


def gauges_app():
    """Gauges: a round dial with its needle well up."""
    import math
    c = Art()
    c.ellipse(16, 16, 14.2, 14.2, lin_v(2, 30, c8(236, 236, 242), c8(140, 140, 152)), INK)
    c.ellipse(16, 16, 11.4, 11.4, lin_v(4, 28, c8(34, 42, 56), c8(14, 18, 26)), c8(70, 70, 80), w=0.9)
    for k in range(9):
        a = math.radians(150 + k * 30)
        col = c8(90, 224, 130) if k < 5 else c8(255, 200, 80) if k < 7 else c8(250, 90, 80)
        c.line([(16 + 8 * math.cos(a), 16 + 8 * math.sin(a)), (16 + 10 * math.cos(a), 16 + 10 * math.sin(a))], col, 1.4)
    a = math.radians(318)
    c.line([(16 - 2.5 * math.cos(a), 16 - 2.5 * math.sin(a)), (16 + 8 * math.cos(a), 16 + 8 * math.sin(a))], c8(255, 110, 80), 1.7)
    c.ellipse(16, 16, 2.1, 2.1, c8(230, 230, 236), INK, w=0.7)
    return c


def installer_app():
    """Installer: a parcel with an arrow going down into it."""
    c = Art()
    c.poly([(3, 15), (29, 15), (27.5, 30), (4.5, 30)], lin_v(15, 30, c8(120, 170, 240), c8(44, 84, 184)), INK)
    c.poly([(3, 15), (0.6, 19), (5, 20.4), (7, 15)], c8(170, 206, 252), INK, w=0.9)
    c.poly([(29, 15), (31.4, 19), (27, 20.4), (25, 15)], c8(170, 206, 252), INK, w=0.9)
    c.poly([(5, 15), (27, 15), (25, 18.4), (7, 18.4)], c8(24, 44, 104))
    c.poly([(12.6, 1.6), (19.4, 1.6), (19.4, 11), (24.6, 11), (16, 21.4), (7.4, 11), (12.6, 11)],
           lin_v(1, 21, c8(190, 250, 150), c8(50, 164, 60)), INK, w=1.0)
    c.line([(14, 3.2), (14, 12)], c8(236, 255, 220), 0.9)
    return c


def pressroom_app():
    """Press Room: a printer with a printed page coming out of it."""
    c = Art()
    c.poly([(8.6, 1.4), (23.4, 1.4), (24.2, 11), (7.8, 11)], lin_v(1, 11, c8(255, 255, 255), c8(212, 222, 240)), INK, w=0.9)
    c.rect(1.4, 9.4, 30.6, 23.4, lin_v(9, 24, c8(250, 251, 255), c8(158, 172, 204)), INK, r=3)
    c.rect(3.4, 11, 28.6, 12.8, c8(255, 255, 255), r=0.9)
    c.rect(5.4, 16.6, 26.6, 20.4, c8(34, 38, 50), r=1.2)
    c.poly([(7.4, 18.4), (24.6, 18.4), (26, 30.6), (6, 30.6)], lin_v(18, 31, c8(214, 222, 238), c8(255, 255, 255)), INK, w=0.9)
    for k, col in enumerate((c8(224, 72, 56), c8(244, 196, 48), c8(40, 136, 216))):
        c.rect(9.4 + k * 4.6, 21.6, 12.8 + k * 4.6, 24.8, col, r=0.6)
    c.line([(9, 27), (23, 27)], c8(120, 134, 168), 0.8)
    c.line([(8.8, 29), (18, 29)], c8(120, 134, 168), 0.8)
    c.ellipse(27.2, 14.8, 1.1, 1.1, c8(80, 206, 90))
    return c


def safetynet_app():
    """Safety Net: a page caught in a net held out by two posts."""
    c = Art()
    c.poly([(11, 1.6), (19, 1.6), (22.4, 5), (22.4, 16.4), (11, 16.4)], lin_v(1, 17, c8(255, 255, 255), c8(206, 222, 250)), INK, w=1.0)
    c.poly([(19, 1.6), (19, 5), (22.4, 5)], c8(150, 176, 226), INK, w=0.7)
    for y in (6.6, 9, 11.4):
        c.line([(13, y), (20.2, y)], c8(90, 120, 190), 0.9)
    c.rect(1.4, 9, 4.6, 30.6, lin_v(9, 31, c8(255, 206, 90), c8(214, 120, 20)), INK, r=1.4)
    c.rect(27.4, 9, 30.6, 30.6, lin_v(9, 31, c8(255, 206, 90), c8(214, 120, 20)), INK, r=1.4)
    c.poly([(4.6, 12.4), (8, 17.4), (12, 20.2), (16, 21.2), (20, 20.2), (24, 17.4), (27.4, 12.4), (27.4, 18), (24, 23.6), (20, 27), (16, 28.2), (12, 27), (8, 23.6), (4.6, 18)],
           lin_v(12, 29, c8(120, 214, 150), c8(24, 128, 76)), INK, w=1.0)
    for k in (0.33, 0.66):
        c.line([(4.6, 12.4 + 5.6 * k), (8, 17.4 + 6.2 * k), (12, 20.2 + 6.8 * k), (16, 21.2 + 7 * k), (20, 20.2 + 6.8 * k), (24, 17.4 + 6.2 * k), (27.4, 12.4 + 5.6 * k)], c8(226, 255, 232), 0.7)
    for x, y in ((8, 17.4), (12, 20.2), (16, 21.2), (20, 20.2), (24, 17.4)):
        c.line([(x, y), (x, y + 6.4)], c8(226, 255, 232), 0.7)
    return c


def pocket_app():
    """Corner Pocket: the eight at the lip of a corner pocket, from above."""
    c = Art()
    c.rect(1, 1, 31, 31, Linear((1, 1), (31, 31), c8(178, 106, 58), c8(96, 48, 24)), INK, r=5)
    c.rect(6.5, 6.5, 30, 30, Radial((20, 20), 17, c8(60, 176, 214), c8(20, 104, 150)), r=2)
    c.poly([(10.5, 6.5), (30, 6.5), (30, 9.5), (13.5, 9.5)], c8(112, 206, 232))
    c.poly([(6.5, 10.5), (6.5, 30), (9.5, 30), (9.5, 13.5)], c8(112, 206, 232))
    c.ellipse(7.6, 7.6, 5.4, 5.4, c8(62, 34, 22))
    c.ellipse(7.6, 7.6, 4.4, 4.4, c8(0, 0, 0))
    c.ellipse(18.6, 19.4, 8.2, 8.2, (0.0, 0.12, 0.2, 0.45))
    c.ellipse(17, 17, 7.8, 7.8, Radial((14, 13.4), 11, c8(112, 112, 124), c8(34, 34, 40), c8(8, 8, 12)))
    c.ellipse(17.4, 17.4, 4.2, 4.2, c8(252, 250, 240))
    c.ellipse(17.4, 15.9, 1.6, 1.4, c8(20, 20, 24))
    c.ellipse(17.4, 18.9, 1.9, 1.7, c8(20, 20, 24))
    c.ellipse(17.4, 15.9, 0.6, 0.5, c8(252, 250, 240))
    c.ellipse(17.4, 18.9, 0.8, 0.7, c8(252, 250, 240))
    c.ellipse(13.6, 12.6, 1.5, 1.0, (1.0, 1.0, 1.0, 0.85))
    c.ellipse(26, 26, 3.4, 3.4, Radial((25, 24.6), 5, c8(255, 236, 130), c8(232, 164, 20)))
    return c


def baize_app():
    """Green Baize: the red, the black and a colour on the cloth, in perspective, under the lamp."""
    c = Art()
    c.rect(1, 1, 31, 31, lin_v(1, 31, c8(44, 28, 46), c8(18, 12, 26)), INK, r=5)
    c.poly([(8, 4), (24, 4), (27, 8.4), (5, 8.4)], lin_v(4, 8.4, c8(40, 140, 84), c8(18, 78, 48)))
    c.rect(5, 8.4, 27, 9.8, c8(255, 246, 190))
    c.poly([(6, 9.8), (26, 9.8), (31, 16), (1, 16)], (1.0, 0.94, 0.65, 0.16))
    c.poly([(8, 14.5), (24, 14.5), (30, 30), (2, 30)], c8(122, 66, 34))
    c.poly([(9, 15.6), (23, 15.6), (27.8, 29.6), (4.2, 29.6)], lin_v(15, 30, c8(24, 128, 70), c8(54, 184, 104)))
    for x, y, r, hi, lo in ((12.2, 18.3, 2.1, c8(255, 200, 214), c8(214, 92, 126)), (19.8, 18.5, 2.2, c8(110, 110, 124), c8(10, 10, 16)),
                            (15.6, 24, 4.2, c8(255, 120, 110), c8(170, 14, 24))):
        c.ellipse(x + 0.5, y + r * 0.75, r * 1.15, r * 0.55, (0.0, 0.1, 0.04, 0.5))
        c.ellipse(x, y, r, r, Radial((x - r * 0.35, y - r * 0.4), r * 1.35, hi, lo))
        c.ellipse(x - r * 0.35, y - r * 0.5, r * 0.28, r * 0.18, (1.0, 1.0, 1.0, 0.9))
    return c


def shop_app():
    """Corner Shop: the shop in the evening, its sign, awning and lit window."""
    c = Art()
    edge, cream = c8(52, 24, 62), c8(250, 236, 208)
    c.rect(3, 4, 29, 30, lin_v(4, 30, c8(120, 62, 120), c8(76, 34, 86)), edge, w=0.8)
    c.rect(1.5, 1.5, 30.5, 4.4, lin_v(1, 5, WHITE, c8(222, 202, 200)), edge, r=0.8, w=0.7)       # the ledge
    c.rect(5, 5.8, 27, 10.2, lin_v(5, 11, c8(255, 236, 160), c8(222, 164, 62)), r=0.8)           # the sign
    for x0, x1 in ((7, 10), (10.8, 14.6), (15.4, 17.4), (19, 21.6), (22.4, 25)):
        c.rect(x0, 7.3, x1, 8.8, c8(104, 48, 84))
    c.rect(4.6, 15, 18.4, 27, cream)                                                         # the window
    c.rect(5.6, 15, 17.4, 26, lin_v(15, 26, c8(255, 244, 180), c8(255, 196, 92)))
    c.rect(6.4, 21.2, 9.6, 25.2, c8(214, 66, 72))
    c.rect(6.4, 22.4, 9.6, 23.4, c8(255, 236, 214))
    c.ellipse(12, 23.2, 2, 2, c8(70, 150, 96))
    c.rect(14.4, 20.4, 16.8, 25.2, c8(74, 104, 206))
    c.rect(5.6, 25.2, 17.4, 26, c8(150, 92, 56))
    c.rect(20, 15, 27.6, 30, cream)                                                          # the door
    c.rect(21, 15, 26.6, 30, lin_v(15, 30, c8(48, 138, 134), c8(24, 88, 92)))
    c.rect(22.2, 17, 25.4, 23, lin_v(17, 23, c8(255, 244, 180), c8(255, 204, 112)))
    c.ellipse(25.2, 25.4, 0.8, 0.8, c8(255, 220, 110))
    c.rect(3.8, 16.4, 28.2, 18.2, (0.2, 0.06, 0.2, 0.3))                                     # the awning and its shade
    for i in range(7):
        x0, x1 = 0.8 + i * 30.4 / 7, 0.8 + (i + 1) * 30.4 / 7
        t0, t1 = 3.4 + i * 25.2 / 7, 3.4 + (i + 1) * 25.2 / 7
        hi, lo = (c8(134, 112, 240), c8(72, 54, 178)) if i % 2 == 0 else (WHITE, c8(226, 216, 232))
        c.ellipse((x0 + x1) / 2, 15.6, (x1 - x0) / 2, 2.3, mix(lo, c8(26, 13, 51), 0.2), edge, w=0.5)
        c.poly([(t0, 11), (t1, 11), (x1, 15.8), (x0, 15.8)], lin_v(11, 16, hi, lo))
    c.line([(0.9, 15.8), (3.4, 11), (28.6, 11), (31.1, 15.8)], edge, 0.8)
    c.rect(1, 29.4, 31, 31, lin_v(29, 31, c8(196, 180, 206), c8(140, 122, 160)), r=0.6)
    return c


def installer_doc():
    """A package for it: a small parcel, tied up."""
    c = Art()
    c.poly([(16, 3), (30, 9), (16, 15), (2, 9)], lin_v(3, 15, c8(190, 220, 254), c8(140, 184, 246)), INK)
    c.poly([(2, 9), (16, 15), (16, 30), (2, 23.5)], lin_v(9, 30, c8(110, 160, 236), c8(60, 104, 200)), INK)
    c.poly([(30, 9), (16, 15), (16, 30), (30, 23.5)], lin_v(9, 30, c8(84, 134, 220), c8(38, 74, 166)), INK)
    c.poly([(22, 5.6), (24.6, 6.7), (10.4, 12.6), (7.6, 11.4)], c8(250, 212, 90))
    c.poly([(7.6, 11.4), (10.4, 12.6), (10.4, 27.3), (7.6, 26.1)], c8(244, 194, 66))
    return c


def unpacker_app():
    """Unpacker: an open box with papers coming out."""
    c = Art()
    c.poly([(9, 2.5), (18, 4), (16.5, 16), (8, 15)], lin_v(2, 16, WHITE, c8(224, 224, 234)), INK, w=0.9)
    c.poly([(17, 6), (25, 3.5), (26, 15), (17, 17)], lin_v(3, 17, c8(200, 220, 255), c8(130, 160, 230)), INK, w=0.9)
    c.poly([(4, 13), (28, 13), (26.5, 29), (5.5, 29)], lin_v(13, 29, c8(232, 186, 118), c8(180, 124, 60)), INK)
    c.poly([(4, 13), (0.8, 17), (5, 18.5), (6, 13)], c8(244, 208, 148), INK, w=0.9)
    c.poly([(28, 13), (31.2, 17), (27, 18.5), (26, 13)], c8(244, 208, 148), INK, w=0.9)
    c.rect(14.6, 13.5, 17.4, 28.5, c8(140, 90, 40))
    for k in range(5):
        c.rect(14.6 + (k % 2) * 1.4, 15 + k * 2.7, 16 + (k % 2) * 1.4, 16.4 + k * 2.7, c8(250, 246, 230))
    return c


def unpacker_doc():
    """A .zip archive: a page with a zip down it."""
    c = Art()
    page(c)
    c.rect(14.3, 4, 17.7, 27, c8(190, 140, 80))
    for k in range(8):
        c.rect(14.3 + (k % 2) * 1.7, 5 + k * 2.7, 16 + (k % 2) * 1.7, 6.4 + k * 2.7, c8(250, 246, 230))
    return c


def patience_app():
    """Patience: a purple-backed card behind an ace of hearts."""
    import math
    c = Art()
    def card(cx, cy, deg, fill, edge):
        a = math.radians(deg)
        pts = [(cx + x * math.cos(a) - y * math.sin(a), cy + x * math.sin(a) + y * math.cos(a))
               for x, y in ((-7, -10.5), (7, -10.5), (7, 10.5), (-7, 10.5))]
        c.poly(pts, fill, edge, w=1.2)
    card(11.5, 15.5, -14, lin_v(4, 27, c8(150, 100, 230), c8(80, 50, 160)), INK)
    card(19.5, 17, 10, lin_v(5, 28, WHITE, c8(238, 236, 228)), INK)
    red = lin_v(11, 23, c8(236, 60, 70), c8(180, 20, 36))
    c.ellipse(17.4, 14.7, 2.9, 2.9, red)
    c.ellipse(22.2, 15.5, 2.9, 2.9, red)
    c.poly([(14.7, 15.9), (24.9, 17.2), (18.7, 23)], red)
    return c


def chess_app():
    """Chess: a wooden knight's head on a corner of the board."""
    c = Art()
    for j in range(2):
        for i in range(4):
            c.rect(2 + i * 7, 17 + j * 7, 9 + i * 7, 24 + j * 7, lin_v(17, 31, c8(240, 214, 164), c8(214, 172, 112)) if (i + j) % 2 == 0
                   else lin_v(17, 31, c8(158, 100, 56), c8(112, 62, 30)))
    c.rect(1.5, 16.5, 30.5, 31.5, None, INK)
    head = [(16.6, 2.5), (18.2, 5), (22, 7.5), (24.5, 12), (25.2, 18), (24.4, 23), (9.8, 23), (10, 20), (13.8, 16.6), (15.8, 13.6),
            (12.6, 14.6), (10, 17), (7.4, 17), (6, 14.8), (6.6, 12), (9.4, 8.2), (12.4, 5.6), (13.4, 3)]
    c.poly(head, lin_v(2, 24, c8(246, 212, 150), c8(186, 120, 60)), INK, w=1.2)
    c.line([(18.5, 7), (21, 12), (21.4, 19)], c8(130, 74, 30), 1.0)
    c.ellipse(12.8, 9.2, 1.0, 1.0, INK)
    c.rect(7.6, 22.5, 26.6, 26, lin_v(22, 26, c8(236, 196, 130), c8(170, 106, 50)), INK, r=1.2)
    c.rect(6, 25.5, 28.2, 29.5, lin_v(25, 30, c8(236, 196, 130), c8(160, 96, 44)), INK, r=1.4)
    return c


def ledger_sheet(c, x0, y0, x1, y1):
    """A little table with a coloured top and side, and bars growing in it."""
    c.rect(x0, y0, x1, y1, lin_v(y0, y1, WHITE, c8(232, 240, 234)), INK, r=1.2, w=1.0)
    c.rect(x0 + .6, y0 + .6, x1 - .6, y0 + 4.6, lin_v(y0, y0 + 5, c8(120, 206, 140), c8(48, 146, 82)), r=.8)
    c.rect(x0 + .6, y0 + 4.6, x0 + 4.6, y1 - .6, c8(204, 230, 210))
    w = (x1 - x0 - 4.6) / 3
    for i in range(1, 4):
        c.line([(x0 + 4.6 + w * (i - 1), y0 + 1), (x0 + 4.6 + w * (i - 1), y1 - .8)], c8(150, 184, 160), 0.6)
    h = (y1 - y0 - 4.6) / 4
    for i in range(1, 4):
        c.line([(x0 + .8, y0 + 4.6 + h * i), (x1 - .8, y0 + 4.6 + h * i)], c8(150, 184, 160), 0.6)


def foolscap_app():
    """Foolscap: a written page wearing a jester's cap (the old watermark)."""
    c = Art()
    c.rect(6, 9, 26, 30, lin_v(9, 30, WHITE, c8(238, 236, 226)), INK, r=1, w=1.0)
    for i, y in enumerate((16.5, 19.5, 22.5, 25.5)):
        c.line([(9, y), (23 if i < 3 else 17, y)], c8(110, 114, 134), 1.0)
    c.poly([(8, 12.5), (4, 3.5), (12, 6), (16, 1.5), (20, 6), (28, 3.5), (24, 12.5)], lin_v(1, 13, c8(236, 80, 90), c8(180, 30, 60)), INK, w=1.0)
    c.poly([(16, 1.5), (20, 6), (28, 3.5), (24, 12.5), (16, 12.5)], lin_v(1, 13, c8(120, 150, 250), c8(60, 80, 200)))
    c.line([(16, 1.5), (20, 6), (28, 3.5), (24, 12.5), (8, 12.5)], INK, 1.0)
    for x, y in ((4, 3.5), (16, 2), (28, 3.5)):
        c.ellipse(x, y, 1.9, 1.9, Radial((x - .5, y - .5), 2.2, c8(255, 236, 140), c8(226, 160, 20)), INK, w=0.7)
    return c


def foolscap_document():
    c = document()
    c.poly([(11, 13), (9.5, 8), (13, 9.6), (16, 7), (19, 9.6), (22.5, 8), (21, 13)], lin_v(7, 13, c8(236, 80, 90), c8(90, 70, 190)), INK, w=0.8)
    text_lines(c, 9.5, 23.5, [16.5, 19.5, 22.5, 25.5], short=(3,))
    return c


def tuba(c, x, y, s, a=c8(255, 226, 120), b=c8(206, 134, 24)):
    """A tuba: a wide bell at the top, a loop of tube below."""
    c.ellipse(x + 13 * s, y + 18 * s, 8 * s, 7 * s, None, INK, w=4.6 * s)
    c.ellipse(x + 13 * s, y + 18 * s, 8 * s, 7 * s, None, b, w=2.8 * s)
    c.poly([(x + 3 * s, y + 3 * s), (x + 17 * s, y + 3 * s), (x + 12.4 * s, y + 10 * s), (x + 12.4 * s, y + 22 * s), (x + 7.6 * s, y + 22 * s),
            (x + 7.6 * s, y + 10 * s)], lin_v(y, y + 24 * s, a, b), INK, w=1.1 * s)
    c.ellipse(x + 10 * s, y + 3.4 * s, 8.4 * s, 2.7 * s, lin_v(y, y + 6 * s, b, c8(120, 70, 10)), INK, w=1.1 * s)
    for i in range(3):
        c.line([(x + (14.4 + i * 2.6) * s, y + 13 * s), (x + (14.4 + i * 2.6) * s, y + 17 * s)], INK, 2.0 * s)
        c.line([(x + (14.4 + i * 2.6) * s, y + 13 * s), (x + (14.4 + i * 2.6) * s, y + 17 * s)], a, 1.0 * s)


def oompah_app():
    """Oompah: a tuba with a note coming out of it."""
    c = Art()
    tuba(c, 1, 4, 1.05)
    music_note(c, 22, 13, 0.62, c8(200, 50, 50))
    return c


def nimby_block(c, x, y, w, h, top, left, right):
    """A block seen from the corner, as Nimby's are; (x, y): the nearest foot."""
    d = w / 2
    c.poly([(x - w, y - d), (x, y), (x, y - h), (x - w, y - d - h)], left, INK, w=0.8)
    c.poly([(x + w, y - d), (x, y), (x, y - h), (x + w, y - d - h)], right, INK, w=0.8)
    c.poly([(x, y - h), (x - w, y - d - h), (x, y - w - h), (x + w, y - d - h)], top, INK, w=0.8)
    for j in range(int(h / 3.4) - 1):
        for i in (0.3, 0.7):
            z = y - h + 3.2 + j * 3.4
            c.poly([(x - w * i - .7, z - d * i - .3), (x - w * i + .7, z - d * i + .4), (x - w * i + .7, z - d * i + 1.8), (x - w * i - .7, z - d * i + 1.1)], c8(255, 228, 138))
            c.poly([(x + w * i - .7, z - d * i + .4), (x + w * i + .7, z - d * i - .3), (x + w * i + .7, z - d * i + 1.1), (x + w * i - .7, z - d * i + 1.8)], c8(54, 66, 94))


def nimby_town(c, x, y, s):
    c.poly([(x, y - 8 * s), (x - 15 * s, y - .5 * s), (x, y + 7 * s), (x + 15 * s, y - .5 * s)], c8(88, 163, 76), INK, w=1.0)
    nimby_block(c, x + .5 * s, y - 1.5 * s, 5 * s, 18 * s, c8(132, 184, 212), c8(64, 112, 154), c8(42, 66, 98))
    nimby_block(c, x - 7.5 * s, y + 2.2 * s, 4 * s, 8 * s, c8(207, 106, 80), c8(164, 68, 62), c8(116, 48, 58))
    nimby_block(c, x + 7 * s, y + 3 * s, 4.4 * s, 5.5 * s, c8(232, 200, 88), c8(248, 236, 180), c8(216, 176, 140))


def nimby_app():
    """Nimby: a corner of a town."""
    c = Art()
    nimby_town(c, 16, 23, 1.0)
    return c


def nimby_document():
    c = document()
    nimby_town(c, 16, 22, 0.6)
    return c


def football(c, x, y, r):
    """A football of the old black and white kind; (x, y): its middle."""
    c.ellipse(x, y, r, r, WHITE, INK, w=1.0)
    c.poly([(x + r * .36 * math.sin(a), y - r * .36 * math.cos(a)) for a in (i * math.tau / 5 for i in range(5))], INK)
    for i in range(5):
        a = i * math.tau / 5
        c.line([(x + r * .36 * math.sin(a), y - r * .36 * math.cos(a)), (x + r * .7 * math.sin(a), y - r * .7 * math.cos(a))], INK, .8)
        c.poly([(x + r * k * math.sin(a + d), y - r * k * math.cos(a + d)) for k, d in ((.66, 0), (.84, -.34), (.95, -.24), (.95, .24), (.84, .34))], INK)


def dunfermline_shirt(c, x, y, s):
    """A shirt in black and white stripes; (x, y): the middle of its collar."""
    body = [(-4, 0), (4, 0), (12, 4.4), (9.2, 10.4), (6.6, 9), (6.6, 22), (-6.6, 22), (-6.6, 9), (-9.2, 10.4), (-12, 4.4)]
    c.poly([(x + a * s, y + b * s) for a, b in body], WHITE, INK, w=1.0)
    for a in (-4.6, 0, 4.6):
        c.poly([(x + (a - 1.2) * s, y + 1.4 * s), (x + (a + 1.2) * s, y + 1.4 * s), (x + (a + 1.2) * s, y + 21.6 * s), (x + (a - 1.2) * s, y + 21.6 * s)], INK)
    c.poly([(x - 3 * s, y), (x + 3 * s, y), (x, y + 3.4 * s)], c8(196, 44, 44), INK, w=.6)


def dunfermline_app():
    """Dunfermline Manager: the shirt, and a ball at its foot."""
    c = Art()
    dunfermline_shirt(c, 14.5, 2.5, 1.1)
    football(c, 23, 23, 7)
    return c


def dunfermline_document():
    c = document()
    dunfermline_shirt(c, 15.5, 9, 0.62)
    football(c, 20.5, 21.5, 4.2)
    return c


def tessel_clock(c, x, y, r):
    """A clock with a hole in it, at nine minutes to nine."""
    gold = c8(208, 160, 64)
    c.ellipse(x, y, r, r, gold, INK, w=1.0)
    c.ellipse(x, y, r * .78, r * .78, c8(250, 244, 222), c8(130, 90, 36), w=.6)
    for i in range(12):
        a = i * math.tau / 12
        c.line([(x + r * .6 * math.sin(a), y - r * .6 * math.cos(a)), (x + r * .72 * math.sin(a), y - r * .72 * math.cos(a))], INK, .7)
    for h, k, w in ((8.85 / 12, .4, 1.5), (51 / 60, .6, 1.0)):
        c.line([(x, y), (x + r * k * math.sin(h * math.tau), y - r * k * math.cos(h * math.tau))], INK, w)
    hx, hy = x + r * .26, y + r * .3
    for a in (.3, 1.7, 2.9, 4.4, 5.5):
        c.line([(hx, hy), (hx + r * .42 * math.sin(a), hy - r * .42 * math.cos(a))], c8(90, 84, 90), .6)
    c.ellipse(hx, hy, r * .15, r * .15, c8(24, 18, 28), INK, w=.4)


def tessel_app():
    """Death Keeps Time: the clock, and a bowler hat upon it."""
    c = Art()
    tessel_clock(c, 16, 19.5, 11.5)
    hat, light = c8(52, 48, 68), c8(104, 98, 128)
    c.poly([(8.6, 9.6), (9, 5.6), (11, 2.6), (14, 1.2), (18, 1.2), (21, 2.6), (23, 5.6), (23.4, 9.6)], hat, INK, w=1.0)
    c.poly([(8.8, 7.4), (23.2, 7.4), (23.4, 9.6), (8.6, 9.6)], c8(150, 44, 56))
    c.poly([(4, 9), (6, 10), (26, 10), (28, 9), (26.4, 12), (5.6, 12)], hat, INK, w=1.0)
    c.line([(12, 5.6), (13.6, 3.2)], light, 1.1)
    return c


def tessel_document():
    c = document()
    tessel_clock(c, 16, 18.5, 7)
    return c


def sleeper_engine(c, x, y, k):
    """The Night Mail, end on, coming out of the snow."""
    at = lambda px, py: (x + px * k, y + py * k)
    c.poly([at(-11, 10), at(-8.5, 7), at(8.5, 7), at(11, 10)], c8(150, 40, 36), INK, w=1.0)
    c.ellipse(x, y, 9 * k, 9 * k, lin_v(y - 9 * k, y + 9 * k, c8(76, 132, 96), c8(18, 52, 40)), INK, w=1.1)
    c.ellipse(x, y, 6.6 * k, 6.6 * k, c8(24, 30, 36), c8(208, 164, 72), w=.9)
    c.poly([at(-2.6, -8), at(-2.2, -13), at(2.2, -13), at(2.6, -8)], c8(40, 40, 52), INK, w=.9)
    c.poly([at(-3.2, -12.4), at(-3.2, -14), at(3.2, -14), at(3.2, -12.4)], c8(208, 164, 72), INK, w=.7)
    c.ellipse(x, y - 1 * k, 3.4 * k, 3.4 * k, Radial(at(0, -1.4), 3.6 * k, c8(255, 252, 220), c8(248, 190, 80)), INK, w=.8)
    for s in (-1, 1):
        c.ellipse(x + 6.4 * k * s, y + 8.4 * k, 1.9 * k, 1.9 * k, c8(120, 124, 140), INK, w=.8)


def sleeper_app():
    """Death Takes the Sleeper: the engine, the snow, and a bowler hat upon the chimney."""
    c = Art()
    c.ellipse(16, 27.6, 14.6, 3.6, c8(236, 242, 255), c8(140, 156, 196), w=.8)
    sleeper_engine(c, 16, 18.4, 1.0)
    hat = c8(52, 48, 68)
    c.poly([(11.2, 6.4), (11.6, 3.6), (13.4, 1.6), (18.6, 1.6), (20.4, 3.6), (20.8, 6.4)], hat, INK, w=.9)
    c.poly([(11.4, 5), (20.6, 5), (20.8, 6.6), (11.2, 6.6)], c8(150, 44, 56))
    c.poly([(8, 6), (9.6, 6.8), (22.4, 6.8), (24, 6), (22.8, 8.4), (9.2, 8.4)], hat, INK, w=.9)
    for x, y, r in ((3.6, 8, 1.1), (6, 16, .8), (28, 12, 1.1), (26.4, 4.4, .8), (2.8, 21, .9), (29.4, 20.4, .8)):
        c.ellipse(x, y, r, r, c8(255, 255, 255), c8(150, 166, 206), w=.4)
    return c


def sleeper_document():
    c = document()
    sleeper_engine(c, 16.4, 19.6, .62)
    return c


def oompah_document():
    c = document()
    tuba(c, 7.5, 10, 0.68)
    return c


def galley_app():
    """Galley: a page fresh from the press, under a printer's loupe."""
    c = Art()
    c.poly([(3, 6), (20, 2.5), (24.5, 25), (7.5, 28.6)], lin_v(2, 29, WHITE, c8(232, 232, 224)), INK, w=1.0)
    c.poly([(6, 8.4), (18.6, 5.8), (19.3, 9), (6.7, 11.6)], c8(200, 50, 50))
    for i in range(4):
        c.line([(7.4 + i * .55, 14.4 + i * 2.8), (20 + i * .55 - (5 if i == 3 else 0), 11.8 + i * 2.8 + (1 if i == 3 else 0))], c8(110, 114, 134), 1.0)
    c.line([(24.4, 25.4), (29.6, 30.2)], INK, 4.2)
    c.line([(24.4, 25.4), (29.4, 30)], c8(214, 160, 70), 2.4)
    c.ellipse(20, 20.5, 6.4, 6.4, Radial((18, 18), 9, c8(240, 250, 255), c8(150, 196, 236)), INK, w=1.8)
    c.line([(17.6, 23.4), (20, 16.8), (22.4, 23.4)], c8(40, 44, 70), 1.5)
    c.line([(18.6, 21.2), (21.4, 21.2)], c8(40, 44, 70), 1.2)
    return c


def galley_document():
    c = document()
    c.rect(9.5, 11, 23.5, 16, lin_v(11, 16, c8(232, 86, 80), c8(180, 34, 40)), r=.6)
    text_lines(c, 9.5, 23.5, [19, 22, 25], short=(2,))
    return c


def ledger_app():
    """Ledger: a sheet of figures with a chart standing on it."""
    c = Art()
    ledger_sheet(c, 2.5, 3, 29.5, 25)
    for x, top, a, b in ((9, 19, c8(120, 170, 250), c8(50, 100, 210)), (15.5, 14.5, c8(255, 170, 110), c8(226, 100, 50)),
                         (22, 10, c8(250, 220, 110), c8(226, 166, 30))):
        c.rect(x, top, x + 5, 29, lin_v(top, 29, a, b), INK, r=.8, w=0.9)
    return c


def ledger_document():
    c = document()
    ledger_sheet(c, 8.5, 10.5, 24, 25.5)
    return c


def paintbox_app():
    """Paintbox: a tin of watercolours with a brush across it."""
    c = Art()
    c.rect(2.5, 9.5, 29.5, 29.5, lin_v(9, 30, c8(70, 72, 84), c8(34, 34, 44)), INK, r=2.4)
    pans = [(236, 60, 60), (255, 150, 40), (255, 220, 50), (90, 190, 70), (60, 140, 240), (150, 80, 210)]
    for i, col in enumerate(pans):
        x, y = 5 + i % 3 * 7.6, 12 + i // 3 * 8.4
        c.rect(x, y, x + 6.6, y + 7.2, c8(250, 250, 252), INK, r=1)
        c.ellipse(x + 3.3, y + 3.6, 2.5, 2.7, Radial((x + 2.4, y + 2.6), 4, c8(*[min(255, v + 60) for v in col]), c8(*col)))
    c.line([(12, 24), (27.5, 5)], INK, 4.0)
    c.line([(16, 19), (27.5, 5)], c8(230, 170, 70), 2.4)
    c.line([(13.4, 22.3), (16, 19)], c8(200, 204, 216), 2.8)
    c.poly([(8.4, 28.6), (10.6, 22.2), (14.6, 25.2)], c8(60, 140, 240), INK, w=1.0)
    return c


def letterbox_app():
    """Letterbox: a red pillar box with a letter going in."""
    c = Art()
    c.rect(6.5, 27, 25.5, 30.5, lin_v(27, 31, c8(70, 70, 84), c8(30, 30, 40)), INK, r=1.2)
    c.rect(8, 7, 24, 28, lin_v(7, 28, c8(240, 92, 78), c8(176, 34, 34)), INK, r=1.4)
    c.poly([(6.2, 8.6), (7.6, 4.4), (12, 2), (20, 2), (24.4, 4.4), (25.8, 8.6)], lin_v(2, 9, c8(255, 130, 112), c8(206, 52, 46)), INK, w=1.0)
    c.rect(10.4, 11.6, 21.6, 14.6, c8(46, 14, 16), INK, r=0.8)
    c.poly([(11.8, 13.2), (13.4, 5.2), (22.4, 7.0), (20.6, 13.2)], lin_v(5, 13, WHITE, c8(232, 228, 214)), INK, w=0.8)
    c.line([(13.4, 5.2), (17.2, 9.6), (22.4, 7.0)], c8(120, 110, 90), 0.8)
    c.rect(11.4, 17.6, 20.6, 23.6, lin_v(17, 24, WHITE, c8(230, 230, 224)), INK, r=0.6, w=0.7)
    c.line([(13, 19.6), (19, 19.6)], c8(120, 120, 140), 0.7)
    c.line([(13, 21.6), (17.6, 21.6)], c8(120, 120, 140), 0.7)
    return c


def fence_app():
    """Over the Fence: two houses, their windows lit, and the white fence between."""
    c = Art()
    for x, wall, wall2, roof, roof2 in ((1.2, (255, 222, 170), (238, 184, 120), (232, 92, 84), (170, 42, 52)), (16.4, (206, 232, 255), (150, 192, 236), (122, 106, 236), (72, 56, 176))):
        c.rect(x + 9.2, 5.4, x + 12, 12, c8(*roof2), INK, w=0.8)
        c.rect(x + 1.2, 13.4, x + 13.2, 28.6, lin_v(13, 29, c8(*wall), c8(*wall2)), INK, r=0.8)
        c.poly([(x - 0.4, 14.8), (x + 7.2, 5.2), (x + 14.8, 14.8)], lin_v(5, 15, c8(*roof), c8(*roof2)), INK, w=1)
        c.rect(x + 4.8, 15.6, x + 9.6, 20.2, lin_v(15, 21, c8(255, 250, 200), c8(255, 206, 84)), INK, w=0.8)
        c.line([(x + 7.2, 15.8), (x + 7.2, 20)], c8(150, 110, 50), 0.5)
    c.rect(0.8, 24.0, 31.2, 25.6, lin_v(24, 26, WHITE, c8(214, 218, 234)), INK, w=0.7)
    for k in range(6):
        x = 1.6 + k * 5.1
        c.poly([(x, 30.8), (x, 22.6), (x + 1.7, 20.6), (x + 3.4, 22.6), (x + 3.4, 30.8)], lin_v(20, 31, WHITE, c8(220, 224, 238)), INK, w=0.8)
    return c


def pocketpost_app():
    """Pocket Post: a phone with a letter flying out of it."""
    c = Art()
    c.rect(3.0, 2.0, 18.4, 30.2, lin_v(2, 30, c8(74, 70, 110), c8(34, 30, 60)), INK, r=3.2)
    c.rect(4.9, 4.4, 16.5, 27.2, lin_v(4, 27, c8(150, 136, 255), c8(84, 66, 206)), c8(24, 20, 48), r=1.4, w=0.6)
    c.line([(8.9, 3.2), (12.5, 3.2)], c8(140, 136, 180), 0.8)
    c.line([(8.3, 28.8), (13.1, 28.8)], c8(140, 136, 180), 0.8)
    for x0, y0, x1, y1 in ((6.2, 9.4, 10.2, 8.4), (5.9, 13.6, 9.4, 12.8), (6.2, 17.8, 10.4, 16.8)):
        c.line([(x0, y0), (x1, y1)], c8(214, 208, 255), 1.0)
    c.poly([(10.6, 9.6), (29.2, 5.2), (31.2, 18.2), (12.6, 22.6)], lin_v(5, 23, WHITE, c8(226, 228, 244)), INK, w=1.0)
    c.line([(10.9, 10.0), (21.9, 15.2), (29.1, 5.7)], c8(120, 116, 160), 0.9)
    c.line([(12.9, 22.2), (19.2, 14.2)], c8(176, 174, 206), 0.7)
    c.line([(30.9, 17.9), (22.8, 13.9)], c8(176, 174, 206), 0.7)
    c.ellipse(21.7, 15.6, 2.7, 2.7, lin_v(13, 18, c8(255, 120, 104), c8(206, 44, 52)), c8(120, 20, 30), w=0.6)
    return c


def partyline_app():
    """Party Line: an old telephone's receiver over two balloons of talk."""
    c = Art()
    c.rect(1.5, 12.5, 20.5, 24.5, lin_v(12, 25, c8(120, 140, 240), c8(64, 78, 184)), INK, r=3.2)
    c.poly([(5, 23.6), (5, 30.2), (11.4, 23.6)], c8(64, 78, 184), INK, w=0.9)
    c.rect(5, 22, 11.4, 24, c8(66, 80, 188))
    c.rect(12.5, 17, 30.5, 27, lin_v(17, 27, WHITE, c8(224, 228, 240)), INK, r=3.0)
    c.poly([(23, 26.2), (27.6, 31.2), (27.4, 26.2)], c8(226, 230, 240), INK, w=0.9)
    c.rect(22.6, 24.6, 27.8, 26.5, c8(228, 232, 242))
    for x in (17, 21.5, 26):
        c.ellipse(x, 22, 1.35, 1.35, c8(70, 82, 170))
    c.poly([(3.2, 9.4), (4.2, 4.6), (9.6, 1.8), (22.4, 1.8), (27.8, 4.6), (28.8, 9.4), (22.2, 9.8), (21.4, 6.4), (10.6, 6.4), (9.8, 9.8)],
           lin_v(1, 10, c8(255, 190, 90), c8(214, 112, 26)), INK, w=1.1)
    c.line([(9.8, 3.4), (22.2, 3.4)], c8(255, 226, 170), 0.9)
    return c


def paperround_app():
    """Paper Round: a folded newspaper with a picture, in a red paper-boy's bag."""
    c = Art()
    c.poly([(5.4, 4.6), (22.6, 1.2), (27.4, 23.2), (9.8, 26.8)], lin_v(1, 27, WHITE, c8(232, 228, 214)), INK, w=1.0)
    c.line([(8.2, 7.4), (21.8, 4.7)], c8(40, 40, 52), 2.0)
    c.poly([(8.9, 10.6), (15.3, 9.3), (16.6, 15.4), (10.2, 16.7)], lin_v(9, 17, c8(130, 190, 250), c8(60, 120, 210)), c8(60, 64, 90), w=0.6)
    for k in range(3):
        c.line([(17.6 + k * 0.42, 9.0 + k * 2.1), (22.8 + k * 0.42, 7.9 + k * 2.1)], c8(120, 124, 140), 0.8)
    c.rect(2.0, 16.4, 30.0, 30.8, lin_v(16, 31, c8(236, 84, 66), c8(168, 34, 30)), INK, r=3.0)
    c.poly([(2.6, 17.0), (29.4, 17.0), (26.4, 24.0), (5.6, 24.0)], lin_v(17, 24, c8(250, 122, 98), c8(206, 58, 46)), INK, w=0.9)
    c.rect(13.6, 21.8, 18.4, 26.2, lin_v(22, 26, c8(255, 226, 130), c8(220, 160, 40)), INK, r=1.0, w=0.8)
    return c


def earshot_app():
    """Earshot: a pair of headphones on a purple tile, with sound between them."""
    import math
    c = Art()
    c.rect(1.4, 1.4, 30.6, 30.6, lin_v(1, 31, c8(158, 112, 250), c8(78, 40, 176)), c8(48, 24, 110), r=7.0)
    arc = [(16 - 10 * math.cos(math.radians(t)), 17 - 10 * math.sin(math.radians(t))) for t in range(0, 181, 12)]
    c.line(arc, c8(44, 24, 96), 4.0)
    c.line(arc, WHITE, 2.4)
    for x in (3.6, 22.8):
        c.rect(x, 15.6, x + 5.6, 25.4, lin_v(15, 26, c8(255, 190, 96), c8(238, 126, 34)), c8(110, 52, 10), r=2.4)
    for x, h in ((12.2, 2.2), (14.7, 4.8), (17.2, 3.4), (19.7, 1.8)):
        c.line([(x, 20.4 - h), (x, 20.4 + h)], WHITE, 1.5)
    return c


def radio_app():
    """Ninefold Radio: a little indigo wireless, with its aerial up."""
    c = Art()
    c.line([(23.5, 9), (28.5, 1.8)], c8(60, 52, 96), 1.5)
    c.ellipse(28.7, 1.9, 1.3, 1.3, c8(255, 150, 60), c8(120, 50, 20), w=0.6)
    c.rect(1.2, 8.2, 30.8, 29.4, lin_v(8, 30, c8(160, 138, 255), c8(74, 44, 186)), c8(40, 22, 104), r=5.5)
    c.rect(3.2, 10.2, 28.8, 27.4, lin_v(10, 28, c8(255, 255, 255), c8(214, 214, 228)), r=3.8)
    c.ellipse(10.8, 18.8, 6.4, 6.4, c8(52, 38, 104), c8(150, 150, 174), w=0.8)
    for x, y in ((10.8, 18.8), (8, 18.8), (13.6, 18.8), (9.4, 16.3), (12.2, 16.3), (9.4, 21.3), (12.2, 21.3)):
        c.ellipse(x, y, 0.8, 0.8, c8(160, 142, 246))
    c.rect(18.6, 12.4, 27.2, 18.6, lin_v(12, 19, c8(34, 18, 92), c8(70, 44, 168)), r=1.4)
    c.rect(23.2, 12.8, 24.0, 18.2, c8(255, 150, 70))
    c.ellipse(20.8, 23.3, 1.9, 1.9, c8(120, 92, 240), c8(60, 36, 160), w=0.6)
    c.ellipse(25.6, 23.3, 1.9, 1.9, c8(236, 236, 244), c8(120, 120, 146), w=0.6)
    return c


def fleapit_app():
    """The Fleapit: red curtains parting on a lit screen, and the ears of
    somebody in the front row."""
    c = Art()
    c.rect(1.2, 2.2, 30.8, 29.6, lin_v(2, 30, c8(246, 208, 120), c8(150, 96, 30)), c8(70, 38, 10), r=3.5)
    c.rect(3.6, 4.8, 28.4, 27.4, c8(20, 10, 30), r=1.5)
    c.rect(7.5, 7.0, 24.5, 22.5, lin_v(7, 23, c8(255, 255, 255), c8(188, 206, 255)))
    c.poly([(14, 10.6), (20, 14.4), (14, 18.2)], c8(92, 70, 190))
    red, dark = c8(206, 40, 60), c8(128, 12, 34)
    c.poly([(3.6, 4.8), (12.6, 4.8), (11.6, 10), (9.2, 16), (7.6, 23), (7.4, 27.4), (3.6, 27.4)], lin_h(3.6, 12, red, dark))
    c.poly([(28.4, 4.8), (19.4, 4.8), (20.4, 10), (22.8, 16), (24.4, 23), (24.6, 27.4), (28.4, 27.4)], lin_h(20, 28.4, dark, red))
    for x in (5.4, 7.6):
        c.line([(x, 5.4), (x - 0.4 + (x - 5) * 0.3, 26)], c8(150, 18, 42), 0.7)
        c.line([(32 - x, 5.4), (32.4 - x - (x - 5) * 0.3, 26)], c8(150, 18, 42), 0.7)
    c.rect(3.6, 4.8, 28.4, 7.2, lin_v(4, 8, c8(226, 60, 74), c8(140, 16, 40)))
    cat = c8(10, 10, 16)
    c.ellipse(16, 28.2, 5.4, 4.6, cat)
    c.ellipse(16, 23.6, 3.9, 3.3, cat)
    c.poly([(12.4, 23), (12.4, 18.6), (15.2, 21)], cat)
    c.poly([(19.6, 23), (19.6, 18.6), (16.8, 21)], cat)
    c.rect(2.6, 27.4, 29.4, 29.0, lin_v(27, 29, c8(232, 184, 92), c8(140, 88, 26)), r=0.8)
    return c


def fleapit_document():
    """A film: a page with a strip of film across it."""
    c = Art()
    page(c)
    c.rect(8.6, 11, 24.4, 24.6, c8(34, 24, 40), r=1)
    c.rect(11.6, 12.6, 21.4, 23, lin_v(12, 23, c8(255, 214, 120), c8(226, 84, 96)))
    c.poly([(15, 15), (19.4, 17.8), (15, 20.6)], c8(255, 255, 255))
    for i in range(4):
        y = 12.3 + i * 3.1
        c.rect(9.5, y, 10.9, y + 1.6, c8(240, 232, 214)), c.rect(22.1, y, 23.5, y + 1.6, c8(240, 232, 214))
    return c


def parrot_app():
    """Parrot: a green parrot's head with an open beak, and sound coming
    out of it."""
    c = Art()
    c.ellipse(12, 26, 9.5, 11, lin_v(15, 32, c8(70, 180, 90), c8(30, 120, 60)), INK)
    c.ellipse(12.5, 13, 9, 9, lin_v(4, 22, c8(110, 215, 110), c8(50, 160, 80)), INK)
    c.poly([(6, 6), (9, 0.8), (12, 5)], c8(250, 205, 60), INK, w=0.9)
    c.ellipse(15, 11, 3.6, 3.6, WHITE)
    c.ellipse(15.8, 11, 1.6, 1.6, INK)
    c.poly([(18.5, 10), (25.5, 12.5), (24.5, 17), (19, 14.8)], c8(250, 170, 50), INK, w=0.9)
    c.poly([(18.8, 16), (22.5, 18.5), (18.5, 20)], c8(220, 130, 30), INK, w=0.9)
    for r in (3, 6):
        c.line([(26 + r * 0.6, 16.5 - r), (27.4 + r * 0.6, 18), (26 + r * 0.6, 19.5 + r)], c8(80, 90, 200), 1.2)
    return c


def web_browser_app():
    """Ninefold Navigator: a lighthouse on its rock, its beam over the
    evening sea, in front of a round sky."""
    import math
    c = Art()
    edge = c8(24, 18, 70)
    c.ellipse(16, 16, 14, 14, lin_v(2, 30, c8(44, 34, 128), c8(214, 128, 176), c8(214, 128, 176)), edge, w=1.1)

    def chord(y, n=24):                         # the part of the disc under y
        a = math.asin((y - 16) / 13.4)
        return [(16 + 13.4 * math.cos(a + (math.pi - 2 * a) * i / n), 16 + 13.4 * math.sin(a + (math.pi - 2 * a) * i / n)) for i in range(n + 1)]
    c.poly(chord(20.5), lin_v(20, 30, c8(108, 90, 196), c8(36, 34, 120)))
    for y, x0, x1 in ((22.6, 4.6, 11), (25, 6.6, 12.4), (22.4, 24, 27.6)):
        c.line([(x0, y), (x1, y)], c8(190, 176, 244, 0.75), 0.8)
    for x, y in ((8, 7.6), (11.6, 4.8), (25, 6.6), (6, 13.8)):
        c.ellipse(x, y, 0.6, 0.6, (1, 1, 1, 0.9))
    glow = Linear((20, 9), (2, 11), c8(255, 236, 150, 0.95), c8(255, 226, 130, 0.25))
    c.poly([(18.6, 7.6), (18.6, 9.8), (2.9, 14.6), (3.6, 9.6)], glow)
    c.poly([(21, 7.7), (21, 9.7), (28.9, 11.6), (27.6, 8.2)], Linear((20, 9), (30, 10), c8(255, 236, 150, 0.9), c8(255, 226, 130, 0.25)))
    c.poly([(10.5, 28.2), (13.4, 25.4), (15.8, 24.2), (23.6, 24), (26.2, 25.4), (24.6, 26.9), (20.6, 29), (16, 29.6), (12.6, 29)], lin_v(23, 30, c8(92, 82, 150), c8(34, 28, 80)), edge, w=0.7)
    wall = Linear((15.6, 16), (24.2, 16), c8(255, 255, 250), c8(190, 180, 204))
    red = Linear((15.6, 16), (24.2, 16), c8(246, 92, 74), c8(164, 32, 40))

    def half(y):
        return 2.5 + 1.7 * (y - 11.6) / 12.6
    c.poly([(19.8 - half(11.6), 11.6), (19.8 + half(11.6), 11.6), (19.8 + half(24.4), 24.4), (19.8 - half(24.4), 24.4)], wall, edge, w=0.9)
    for y0, y1 in ((14, 17), (20, 22.6)):
        c.poly([(19.8 - half(y0), y0), (19.8 + half(y0), y0), (19.8 + half(y1), y1), (19.8 - half(y1), y1)], red)
    c.rect(18.1, 6.6, 21.5, 11, c8(255, 240, 150), edge, r=0.4, w=0.8)
    c.rect(16.4, 10.4, 23.2, 11.9, c8(70, 62, 140), edge, r=0.5, w=0.6)
    c.poly([(17.2, 6.8), (19.8, 2.9), (22.4, 6.8)], red, edge, w=0.9)
    return c


def speaker():
    """Sound: a speaker cone in a graphite cabinet face, with two sound
    waves to the right (start-up screen)."""
    import math
    c = Art()
    body = lin_v(9, 23, c8(96, 100, 116), c8(40, 42, 54))
    c.rect(3.5, 10.5, 10, 21.5, body, c8(16, 16, 24), r=1.5)
    c.poly([(9.5, 10.5), (17.5, 4.5), (17.5, 27.5), (9.5, 21.5)],
           Linear((9, 4), (18, 28), c8(130, 134, 150), c8(60, 62, 78), c8(30, 32, 42)), c8(16, 16, 24))
    c.line([(10.5, 11.6), (16.5, 7.2)], (1, 1, 1, 0.35), 0.8)
    for r, a in ((6.5, 0.95), (11, 0.7)):
        pts = [(17.5 + r * math.cos(math.radians(t)), 16 + r * math.sin(math.radians(t))) for t in range(-45, 50, 5)]
        c.line(pts, c8(102, 35, 151, a), 2.0)
    return c


def network():
    """Network: a blue globe with meridians and parallels, lit from the
    upper left (start-up screen)."""
    import math
    c = Art()
    c.ellipse(16, 16, 13, 13, Radial((11.5, 10.5), 17, c8(140, 210, 255), c8(40, 130, 230), c8(16, 60, 150)), c8(10, 36, 100), w=1.1)
    grid = (1, 1, 1, 0.55)
    for rx in (5.2, 10):
        pts = [(16 + rx * math.sin(math.radians(t)), 16 - 12.2 * math.cos(math.radians(t))) for t in range(0, 185, 10)]
        c.line(pts, grid, 0.8)
        c.line([(32 - x, y) for x, y in pts], grid, 0.8)
    c.line([(16, 3.6), (16, 28.4)], grid, 0.8)
    for y, half in ((9.5, 10.2), (16, 12.4), (22.5, 10.2)):
        c.line([(16 - half, y), (16 + half, y)], grid, 0.8)
    c.ellipse(11, 9.5, 4.5, 3, Radial((11, 9.5), 5, (1, 1, 1, 0.45), (1, 1, 1, 0.0)))
    return c


def pad(c, x0, y0, x1, y1, lines, paper_top=c8(255, 246, 170), paper_bottom=c8(250, 226, 110)):
    c.rect(x0, y0, x1, y1, lin_v(y0, y1, paper_top, paper_bottom), c8(130, 110, 40), r=1)
    for y in lines:
        c.line([(x0 + 3, y), (x1 - 3, y)], c8(110, 130, 200, 0.85), 1)
    c.rect(x0, y0, x1, y0 + 4.5, lin_v(y0, y0 + 4.5, c8(235, 90, 70), c8(170, 40, 30)), c8(110, 20, 10), r=1)
    c.line([(x0 + 1.5, y0 + 1.5), (x1 - 1.5, y0 + 1.5)], (1, 1, 1, 0.4))


def notes_app():
    """Notes, the second native sample application: a yellow pad with
    ruled lines."""
    c = Art()
    pad(c, 4.5, 3, 27.5, 29.5, [12.5, 16.5, 20.5, 24.5])
    return c


def notes_doc():
    """A Notes document: a page with a folded corner, Notes's red band at
    the top and blue ruled lines."""
    c = Art()
    page(c)
    c.rect(7.5, 2.5, 20, 5.5, lin_v(2, 6, c8(235, 90, 70), c8(170, 40, 30)))
    text_lines(c, 9.5, 23.5, [11.5, 14.5, 17.5, 20.5, 23.5, 26.5], c8(110, 130, 200), short=(5,))
    return c


def note_pad_app():
    """Note Pad: a small pad of pale paper with a folded corner at the
    bottom left, a page turning."""
    c = Art()
    c.rect(4.5, 3.5, 27.5, 28.5, lin_v(3, 29, c8(255, 252, 228), c8(244, 236, 196)), c8(120, 110, 70), r=1)
    for y in (9.5, 13.5, 17.5, 21.5):
        c.line([(7.5, y), (24.5, y)], c8(150, 160, 210, 0.8), 0.9)
    c.poly([(4.5, 21.5), (11.5, 28.5), (4.5, 28.5)], WHITE)
    c.poly([(4.5, 21.5), (11.5, 21.5), (11.5, 28.5)], lin_v(21, 29, c8(225, 215, 170), c8(190, 178, 120)), c8(110, 100, 60))
    c.rect(4.5, 3.5, 27.5, 6.5, lin_v(3, 7, c8(110, 120, 140), c8(70, 78, 96)), c8(50, 55, 70), r=1)
    return c


def stickies_app():
    """Stickies: three coloured notes overlapping."""
    c = Art()
    for x, y, top, bottom in ((3.5, 3.5, c8(170, 215, 255), c8(120, 180, 240)),
                              (9.5, 8.5, c8(190, 245, 170), c8(130, 210, 110)),
                              (14.5, 13.5, c8(255, 248, 150), c8(250, 225, 80))):
        c.rect(x, y, x + 14, y + 14, lin_v(y, y + 14, top, bottom), c8(90, 90, 70), r=0.6)
        c.rect(x, y, x + 14, y + 2.5, (0, 0, 0, 0.12))
    for yy in (20.5, 23.5):
        c.line([(16.5, yy), (26.5, yy)], c8(120, 100, 40, 0.8), 0.8)
    return c


def calculator_app():
    """Calculator: a grey body, a green display and rows of keys."""
    c = Art()
    c.rect(5.5, 2.5, 26.5, 29.5, lin_v(2, 30, c8(214, 214, 222), c8(160, 160, 172)), INK, r=2.5)
    c.rect(8, 5, 24, 11, lin_v(5, 11, c8(170, 210, 160), c8(120, 170, 120)), c8(40, 60, 40), r=1)
    c.line([(17, 8.5), (22.5, 8.5)], c8(30, 50, 30), 1.4)
    for j in range(4):
        for i in range(4):
            x, y = 8 + i * 4.2, 13.5 + j * 3.9
            top, bottom = (c8(250, 170, 90), c8(220, 110, 40)) if i == 3 else (WHITE, c8(200, 200, 212))
            c.rect(x, y, x + 3.4, y + 3.0, lin_v(y, y + 3, top, bottom), c8(80, 80, 96), r=0.8)
    return c


def scrapbook_app():
    """Scrapbook: a bound album with a picture clipped to its page."""
    c = Art()
    c.rect(4.5, 3.5, 27.5, 29.5, lin_v(3, 30, c8(150, 90, 60), c8(100, 55, 35)), c8(60, 30, 20), r=1.5)
    c.rect(7.5, 5.5, 26.5, 27.5, lin_v(5, 28, c8(255, 252, 240), c8(236, 228, 210)), c8(120, 100, 80))
    for y in (7, 11, 15, 19, 23, 27):
        c.ellipse(6, y, 1.1, 1.1, c8(220, 220, 228), c8(80, 80, 90), w=0.5)
    c.rect(11, 9, 24, 20, lin_v(9, 20, c8(120, 180, 250), c8(200, 228, 255)), c8(60, 70, 100))
    c.poly([(11.5, 19.5), (15, 14.5), (17.5, 17), (20, 13.5), (23.5, 19.5)], lin_v(13, 20, c8(110, 190, 90), c8(40, 120, 50)))
    c.ellipse(14.5, 12, 1.5, 1.5, c8(255, 220, 80))
    text_lines(c, 11, 23, [23.5], short=())
    return c


def key_caps_app():
    """Key Caps: a key cap with a letter on it, and a row of keys."""
    c = Art()
    c.rect(2.5, 17.5, 29.5, 27.5, lin_v(17, 28, c8(200, 200, 210), c8(150, 150, 162)), INK, r=1.5)
    for i in range(5):
        x = 4.2 + i * 5
        c.rect(x, 19.5, x + 4, 23.5, lin_v(19, 24, WHITE, c8(214, 214, 224)), c8(90, 90, 104), r=0.8)
    c.rect(8.5, 2.5, 23.5, 16.5, lin_v(2, 17, WHITE, c8(208, 208, 220)), INK, r=2.5)
    c.rect(10.5, 4, 21.5, 13, lin_v(4, 13, c8(250, 250, 255), c8(230, 230, 240)), r=1.5)
    c.line([(13, 12), (16, 5.5), (19, 12)], INK, 1.3)
    c.line([(14.2, 9.6), (17.8, 9.6)], INK, 1.1)
    return c


def puzzle_app():
    """Puzzle: a frame of sliding tiles with one gap."""
    c = Art()
    c.rect(3.5, 3.5, 28.5, 28.5, lin_v(3, 29, c8(120, 90, 60), c8(80, 55, 35)), c8(50, 30, 15), r=1.5)
    for j in range(4):
        for i in range(4):
            if (i, j) == (3, 3):
                continue
            x, y = 5 + i * 5.8, 5 + j * 5.8
            c.rect(x, y, x + 5.2, y + 5.2, lin_v(y, y + 5, c8(255, 236, 190), c8(226, 196, 140)), c8(110, 80, 40), r=0.8)
    c.ellipse(7.6, 7.6, 1.2, 1.2, c8(150, 60, 40))
    return c


def hello68k_app():
    """Hello 68k, the sample 68k application: a processor chip with pins,
    and on it one of the purple marks the application leaves."""
    c = Art()
    chip(c, c8(90, 90, 110), c8(40, 40, 55))
    c.ellipse(16, 16.5, 6.2, 6.2, WHITE)
    c.ellipse(16, 16.5, 5.2, 5.2, Radial((14.5, 15), 6.5, c8(170, 100, 235), c8(80, 20, 140)))
    c.ellipse(14.6, 14.8, 1.8, 1.2, (1, 1, 1, 0.5))
    return c


def jotter_app():
    """Jotter, the 68k text editor: a yellow note pad with ruled lines and
    a pencil across it."""
    c = Art()
    pad(c, 4, 2.5, 24.5, 29.5, [10.5, 13.5, 16.5, 19.5, 22.5, 25.5])
    pencil(c, (13, 23), (29.5, 5))
    return c


def jotter_doc():
    """A Jotter document: a page with a folded corner and lines of text,
    a yellow band at the top."""
    c = Art()
    page(c)
    c.rect(8, 8.5, 24.5, 11.5, lin_v(8, 12, c8(255, 240, 140), c8(240, 200, 60)), r=1)
    text_lines(c, 9.5, 23.5, [14.5, 17.5, 20.5, 23.5, 26.5], c8(85, 85, 95), short=(1, 4))
    return c


# ---- the Retro68 samples (tools/r68bundle.py gives them these) ----
def almanac_app():
    """Almanac: a desk calendar page."""
    c = Art()
    c.rect(4, 5, 28, 29, lin_v(5, 29, WHITE, c8(232, 234, 244)), INK, r=2)
    c.rect(4, 5, 28, 11, lin_v(5, 11, c8(235, 80, 70), c8(170, 30, 30)), c8(110, 20, 20), r=2)
    c.line([(6, 6.5), (26, 6.5)], (1, 1, 1, 0.4))
    for x in (9, 23):                                   # the rings
        c.rect(x - 1, 2.5, x + 1, 8, lin_h(x - 1, x + 1, c8(230, 230, 240), c8(120, 120, 130)), c8(60, 60, 70), r=1)
    for row in range(4):
        for col in range(5):
            x, y = 7 + col * 4.2, 14 + row * 3.6
            hl = row == 2 and col == 3
            c.rect(x, y, x + 2.6, y + 2.2, c8(220, 60, 50) if hl else c8(150, 155, 175), r=0.5)
    return c


def swatches_app():
    """Swatches: a fan of colour cards."""
    c = Art()
    import math
    cols = [c8(230, 60, 60), c8(250, 170, 40), c8(250, 225, 60), c8(70, 180, 80), c8(60, 130, 230), c8(140, 80, 210)]
    px, py = 8, 27
    for i, col in enumerate(cols):
        a = math.radians(-80 + i * 14)
        ux, uy = math.cos(a), math.sin(a)
        nx, ny = -uy, ux
        L, W = 21, 2.6
        pts = [(px - nx * W, py - ny * W), (px + ux * L - nx * W, py + uy * L - ny * W),
               (px + ux * L + nx * W, py + uy * L + ny * W), (px + nx * W, py + ny * W)]
        c.poly(pts, col, c8(40, 40, 50))
        c.line([(px + ux * (L - 5), py + uy * (L - 5)), (px + ux * (L - 1.5), py + uy * (L - 1.5))], (1, 1, 1, 0.45), 1.6)
    c.ellipse(px, py, 1.6, 1.6, c8(200, 200, 210), c8(60, 60, 70))
    return c


def interest_app():
    """Interest: coins and a rising bar chart."""
    c = Art()
    for i, h in enumerate((6, 10, 15, 21)):
        x = 4 + i * 6
        c.rect(x, 27 - h, x + 5, 27, lin_h(x, x + 5, c8(110, 210, 110), c8(30, 130, 50)), c8(20, 80, 30), r=0.8)
    c.line([(3, 27.5), (29, 27.5)], INK, 1)
    for k in range(3):
        y = 21 - k * 2.2
        c.ellipse(24, y, 5.5, 2.4, lin_v(y - 2.4, y + 2.4, c8(255, 230, 120), c8(200, 140, 10)), c8(120, 80, 0))
    c.ellipse(23, 15.9, 2.5, 0.8, (1, 1, 1, 0.5))
    return c


def abacus_app():
    """Abacus: a wooden frame with beads on three rods."""
    c = Art()
    wood = lin_v(3, 29, c8(196, 140, 80), c8(130, 80, 35))
    c.rect(3, 4, 29, 28, wood, c8(80, 45, 15), r=1.5)
    c.rect(6, 7, 26, 25, lin_v(7, 25, c8(255, 248, 230), c8(235, 222, 195)), c8(110, 70, 30))
    beads = ((c8(230, 60, 60), c8(150, 20, 30)), (c8(250, 200, 70), c8(190, 120, 10)),
             (c8(80, 150, 230), c8(30, 80, 160)))
    for k, (hi, lo) in enumerate(beads):
        y = 11 + k * 5.5
        c.line([(6, y), (26, y)], c8(90, 60, 30), 0.9)
        for j, x in enumerate((9, 12.5, 16) if k != 1 else (9, 19.5, 23)):
            c.ellipse(x, y, 1.9, 2.1, lin_v(y - 2, y + 2, hi, lo), c8(60, 30, 20))
            c.ellipse(x - 0.6, y - 0.8, 0.7, 0.5, (1, 1, 1, 0.55))
    return c


def tally_app():
    """Tally: a ruled sheet with tally marks, four and a stroke through."""
    c = Art()
    c.rect(5, 3, 27, 29, lin_v(3, 29, WHITE, c8(240, 236, 220)), INK, r=1.2)
    for k in range(4):
        y = 8 + k * 5.5
        c.line([(7, y), (25, y)], c8(150, 190, 235, 0.7), 0.7)
    c.line([(9.5, 4), (9.5, 28)], c8(230, 120, 120, 0.8), 0.7)
    for k in range(4):
        x = 12.5 + k * 3
        c.line([(x, 11), (x, 22)], c8(40, 60, 140), 1.6)
    c.line([(10.5, 20.5), (24.5, 12.5)], c8(200, 40, 50), 1.6)
    return c


def plotter_app():
    """Plotter: graph paper with a curve."""
    c = Art()
    import math
    c.rect(3, 3, 29, 29, lin_v(3, 29, WHITE, c8(234, 240, 250)), INK, r=1.5)
    for k in range(1, 6):
        v = 3 + k * 26 / 6
        c.line([(v, 4), (v, 28)], c8(150, 190, 235, 0.6), 0.7)
        c.line([(4, v), (28, v)], c8(150, 190, 235, 0.6), 0.7)
    c.line([(16, 4), (16, 28)], c8(90, 90, 110), 0.9)
    c.line([(4, 16), (28, 16)], c8(90, 90, 110), 0.9)
    pts = [(4.5 + t * 23 / 40, 16 - 8.5 * math.sin(t / 40 * 2 * math.pi)) for t in range(41)]
    c.line(pts, c8(220, 40, 60), 1.8)
    return c


def gazette_app():
    """Gazette: a newspaper."""
    c = Art()
    c.poly([(4.5, 4.5), (25.5, 3.5), (27.5, 27.5), (6.5, 28.5)], lin_v(3, 29, c8(250, 248, 238), c8(225, 222, 210)), INK)
    c.poly([(7, 6.5), (24, 5.7), (24.3, 9.5), (7.3, 10.3)], c8(40, 40, 50))
    for k in range(5):
        y = 13 + k * 3
        c.line([(7.5 + k * 0.1, y + 0.35), (15, y)], c8(120, 120, 130), 1)
    c.poly([(16.5, 12.5), (24.5, 12.1), (24.9, 20), (16.9, 20.4)], lin_v(12, 21, c8(150, 190, 235), c8(70, 120, 190)))
    for k in range(2):
        y = 23 + k * 3
        c.line([(8, y + 0.3), (25, y - 0.4)], c8(120, 120, 130), 1)
    return c


def courier_app():
    """Courier: an envelope with a stamp."""
    c = Art()
    c.rect(2, 8, 30, 26, lin_v(8, 26, c8(255, 252, 240), c8(230, 222, 200)), c8(110, 95, 60), r=1)
    c.line([(2.8, 8.8), (16, 18), (29.2, 8.8)], c8(140, 125, 90), 1.1)
    c.line([(2.8, 25.2), (12, 17)], c8(180, 168, 140), 0.9)
    c.line([(29.2, 25.2), (20, 17)], c8(180, 168, 140), 0.9)
    c.rect(22, 10, 28, 16, lin_v(10, 16, c8(120, 90, 230), c8(70, 40, 170)), c8(255, 255, 255), r=0.5)
    c.ellipse(25, 13, 1.4, 1.4, (1, 1, 1, 0.8))
    return c


def poster_app():
    """Poster: a sunset on a sheet, its corner curling."""
    c = Art()
    c.poly([(5, 3), (27, 3), (27, 23), (21, 29), (5, 29)], lin_v(3, 20, c8(30, 50, 140), c8(245, 150, 60)), INK)
    c.ellipse(16, 17, 4.5, 4.5, c8(255, 215, 40))
    c.rect(5.5, 20, 26.5, 28.5, c8(40, 120, 60))
    c.poly([(27, 23), (21, 23), (21, 29)], lin_v(23, 29, WHITE, c8(200, 200, 210)), INK)
    return c


def telegraph_app():
    """Telegraph: a spark of electricity on a blue tile."""
    c = Art()
    tile(c, 3, 3, 28, 28, c8(110, 170, 255), c8(20, 70, 180), c8(10, 40, 110))
    c.poly([(18, 5.5), (9, 17), (15, 17), (12.5, 26), (22, 13.5), (16, 13.5)],
           lin_v(5, 26, c8(255, 250, 180), c8(255, 200, 30)), c8(150, 100, 0))
    return c


def wire_app():
    """Wire: two computers joined by a cable, on a green tile."""
    c = Art()
    tile(c, 3, 3, 28, 28, c8(150, 230, 170), c8(30, 140, 80), c8(15, 90, 45))
    c.line([(9, 21), (9, 24), (23, 24), (23, 21)], c8(255, 220, 60), 1.8)
    for x in (9, 23):
        c.rect(x - 5, 9, x + 4, 17, lin_v(9, 17, c8(250, 250, 250), c8(200, 205, 215)), INK, r=0.8)
        c.rect(x - 3.5, 10.5, x + 2.5, 15.5, lin_v(10.5, 15.5, c8(120, 180, 255), c8(30, 80, 180)))
        c.rect(x - 2, 17, x + 1, 20.5, c8(200, 205, 215), INK)
    return c


def relay_app():
    """Relay: a tower sending rings, on a blue tile."""
    c = Art()
    tile(c, 3, 3, 28, 28, c8(150, 200, 255), c8(40, 90, 190), c8(20, 50, 120))
    c.poly([(16, 9), (11, 25), (13, 25), (16, 15), (19, 25), (21, 25)], c8(235, 235, 245), c8(60, 60, 80))
    c.line([(12.5, 20), (19.5, 20)], c8(60, 60, 80), 0.8)
    c.ellipse(16, 8.5, 1.8, 1.8, c8(255, 80, 60), c8(120, 20, 10))
    for r in (4.5, 7.5):
        c.line([(16 - r * 0.7, 8.5 - r * 0.7), (16 - r, 8.5), (16 - r * 0.7, 8.5 + r * 0.7)], c8(255, 240, 150), 1.1)
        c.line([(16 + r * 0.7, 8.5 - r * 0.7), (16 + r, 8.5), (16 + r * 0.7, 8.5 + r * 0.7)], c8(255, 240, 150), 1.1)
    return c


def loom_app():
    """Loom: three coloured threads woven across a wooden frame."""
    c = Art()
    c.rect(4, 5, 28, 27, lin_v(5, 27, c8(230, 190, 130), c8(170, 115, 60)), c8(100, 60, 25), r=1.5)
    c.rect(7, 8, 25, 24, lin_v(8, 24, c8(255, 250, 235), c8(235, 225, 200)), c8(140, 100, 50))
    for x in (10, 13, 16, 19, 22):
        c.line([(x, 8.5), (x, 23.5)], c8(170, 150, 120), 0.7)
    for y, col in ((11.5, c8(220, 50, 60)), (16, c8(40, 110, 220)), (20.5, c8(40, 160, 80))):
        c.line([(7.5, y), (10, y - 1), (13, y + 1), (16, y - 1), (19, y + 1), (22, y - 1), (24.5, y)], col, 1.6)
    return c


def metronome_app():
    """Metronome: a wooden metronome with its pendulum swung to one side."""
    c = Art()
    c.poly([(11, 4), (21, 4), (27, 28), (5, 28)], lin_v(4, 28, c8(205, 140, 80), c8(140, 80, 35)), c8(90, 50, 20))
    c.poly([(12.5, 8), (19.5, 8), (23, 24), (9, 24)], lin_v(8, 24, c8(255, 245, 220), c8(230, 215, 180)), c8(150, 105, 55))
    for y in (11, 14, 17, 20):
        c.line([(15, y), (17, y)], c8(150, 120, 80), 0.7)
    c.line([(16, 24), (21.5, 6)], c8(60, 60, 70), 1.3)
    c.rect(18.5, 11, 22, 14, c8(200, 170, 60), c8(120, 95, 20))
    c.rect(4, 27, 28, 29, c8(110, 65, 25))
    return c


def herald_app():
    """Herald: a brass trumpet with a red banner hanging from it."""
    c = Art()
    c.poly([(4, 12), (20, 13), (28, 6), (28, 22), (20, 15), (4, 16)],
           lin_v(6, 22, c8(255, 225, 120), c8(200, 150, 30)), c8(120, 85, 10))
    c.rect(2, 11, 5, 17, c8(220, 180, 60), c8(120, 85, 10))
    c.poly([(8, 16), (18, 16), (18, 27), (13, 24), (8, 27)], lin_v(16, 27, c8(235, 60, 60), c8(170, 20, 30)),
           c8(100, 10, 20))
    c.ellipse(13, 20.5, 2, 2, c8(255, 215, 90))
    return c


def porter_app():
    """Porter: a wooden crate with a hand truck's red handle behind it."""
    c = Art()
    c.line([(24, 3), (24, 27)], c8(190, 40, 40), 2)
    c.line([(20, 3), (27, 3)], c8(190, 40, 40), 2)
    c.rect(5, 11, 23, 27, lin_v(11, 27, c8(235, 190, 120), c8(185, 130, 60)), c8(110, 70, 25))
    c.line([(5, 19), (23, 19)], c8(140, 95, 40), 1.2)
    c.line([(6, 12), (22, 26)], c8(150, 100, 45), 1.2)
    c.rect(2, 27, 28, 29, c8(80, 80, 90))
    return c


def custom_icon():
    """A file's own icon (kHasCustomIcon)."""
    c = Art()
    c.ellipse(15.5, 15.5, 14, 14, Radial((12, 11), 19, c8(255, 170, 200), c8(220, 50, 110)), c8(110, 20, 50))
    c.ellipse(15.5, 15.5, 9, 9, Radial((13, 13), 11, c8(255, 255, 200), c8(245, 215, 80)), c8(150, 110, 0, 0.7))
    c.ellipse(15.5, 15.5, 4, 4, Radial((14.5, 14.5), 5, c8(255, 120, 100), c8(200, 20, 20)))
    c.ellipse(11, 9.5, 4.5, 2.6, (1, 1, 1, 0.35))
    return c


# ---- encoding ----
def rle_channel(data):
    """The 32-bit icon compression of 'il32' (as in icns files): a byte
    n < 0x80 is followed by n + 1 literal bytes; n >= 0x80 repeats the next
    byte n - 125 times (3 to 130)."""
    out, i, lit = bytearray(), 0, bytearray()
    def flush():
        while lit:
            chunk = lit[:128]
            out.append(len(chunk) - 1)
            out.extend(chunk)
            del lit[:128]
    while i < len(data):
        j = i
        while j < len(data) and data[j] == data[i] and j - i < 130:
            j += 1
        if j - i >= 3:
            flush()
            out += bytes([j - i + 125, data[i]])
            i = j
        else:
            lit.append(data[i])
            i += 1
    flush()
    return bytes(out)


def family(art):
    """{'ICN#', 'icl4', 'icl8', 'il32', 'l8mk': bytes} for an icon. The
    32-bit image ('il32', with its 8-bit mask 'l8mk', as Mac OS 8.5 added
    them) has the soft edges and shadow; the older ones are for 1-, 4- and
    8-bit programs and screens: their mask is where the art is half
    opaque or more."""
    px = art.pixels() if isinstance(art, Art) else art
    icon, mask = bytearray(128), bytearray(128)
    l4, l8 = bytearray(512), bytearray(1024)
    R, G, B, A = bytearray(1024), bytearray(1024), bytearray(1024), bytearray(1024)
    cache = {}
    for y in range(N):
        for x in range(N):
            p = px[y][x]
            k = y * N + x
            if p is None:
                continue
            r, g, b, a = p
            R[k], G[k], B[k], A[k] = int(r + 0.5), int(g + 0.5), int(b + 0.5), int(a * 255 + 0.5)
            if a < 0.5:
                continue
            i, bit = y * 4 + x // 8, 0x80 >> (x % 8)
            mask[i] |= bit
            c = tuple(int(v * a + 255 * (1 - a) + 0.5) for v in (r, g, b))    # over white
            def solid(xx, yy):
                q = px[yy][xx] if 0 <= xx < N and 0 <= yy < N else None
                return q is not None and q[3] >= 0.5
            edge = not all(solid(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            if edge or 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2] < 135:
                icon[i] |= bit                      # 1-bit: the outline and the darker parts
            if c not in cache:
                cache[c] = (nearest(c, clut8, 256), nearest(c, clut4, 16))
            n8, n4 = cache[c]
            l8[k] = n8
            l4[k // 2] |= n4 << (0 if k % 2 else 4)
    il32 = rle_channel(bytes(R)) + rle_channel(bytes(G)) + rle_channel(bytes(B))
    return {b"ICN#": bytes(icon + mask), b"icl4": bytes(l4), b"icl8": bytes(l8),
            b"il32": il32, b"l8mk": bytes(A)}


def cicn(art):
    """A colour icon resource ('cicn': "Inside Macintosh: Imaging With
    QuickDraw" 4-104) for the art: an 8-bit PixMap with a colour table of
    just the colours it uses, its mask, and the 1-bit icon. Layout: the
    CIcon record (PixMap 50 bytes, mask BitMap 14, BitMap 14, iconData 4),
    the mask's bits, the BitMap's bits, the colour table, the pixels."""
    fam = family(art)
    icon, mask, l8 = fam[b"ICN#"][:128], fam[b"ICN#"][128:], fam[b"icl8"]
    used = sorted(set(l8[k] for k in range(N * N) if mask[k // 8] & 0x80 >> (k % 8)) | {0})
    index = {v: i for i, v in enumerate(used)}
    pixels = bytes(index.get(v, 0) for v in l8)
    pixmap = struct.pack(">IH4hhhIIIhhhhIII", 0, 0x8000 | N, 0, 0, N, N, 0, 0, 0, 0x480000, 0x480000,
                         0, 8, 1, 8, 0, 0, 0)
    bitmap = struct.pack(">IH4h", 0, N // 8, 0, 0, N, N)
    ctab = struct.pack(">IHH", 0, 0, len(used) - 1) + b"".join(
        struct.pack(">HHHH", i, *(c * 257 for c in clut8(v))) for i, v in enumerate(used))
    return pixmap + bitmap + bitmap + bytes(4) + bytes(mask) + bytes(icon) + ctab + pixels


def add_family(rf, rid, art):
    for t, data in family(art).items():
        rf.add(t, rid, data)


# The built-in generic icons: (resource ID, drawing). The negative IDs are
# the standard ones (Icons.h); 9000 up are Ninefold's own.
GENERIC = [
    (-4000, document), (-3999, folder), (-3996, application), (-3995, hard_disk),
    (9000, text_document), (9001, picture), (9002, disk_image), (9003, startup_disk),
    (9004, enclosing_folder), (9005, kernel), (9006, bin_empty), (9007, bin_full), (9008, usb_drive),
    (9009, shared_library), (9010, web_browser_app),
]


def render(fam, depth, bg=(200, 200, 230)):
    """Decode a family the way icons.c does: rows of (r, g, b) or None."""
    icn, mask = fam[b"ICN#"][:128], fam[b"ICN#"][128:]
    if depth == 32:
        d, chans = fam[b"il32"], []
        pos = 0
        for _ in range(3):
            ch, used = decode_channel(d[pos:])
            chans.append(ch)
            pos += used
        A = fam[b"l8mk"]
        return [[None if not A[y * N + x] else
                 tuple((chans[k][y * N + x] * A[y * N + x] + bg[k] * (255 - A[y * N + x])) // 255 for k in range(3))
                 for x in range(N)] for y in range(N)]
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
                row.append(BLACK8 if icn[i] & bit else WHITE8)
        out.append(row)
    return out


def decode_channel(d, n=1024):
    out, i = bytearray(), 0
    while len(out) < n:
        b = d[i]
        if b >= 0x80:
            out += bytes([d[i + 1]]) * (b - 125)
            i += 2
        else:
            out += d[i + 1:i + 2 + b]
            i += 2 + b
    assert len(out) == n
    return bytes(out), i


WHITE8, BLACK8 = (255, 255, 255), (0, 0, 0)
ALL = None


def preview(path):
    draws = [d for _, d in GENERIC] + [sample_app, sample_doc, sketch_app, notes_app, notes_doc, hello68k_app,
                                        jotter_app, jotter_doc, custom_icon, almanac_app, swatches_app,
                                        interest_app, abacus_app, tally_app, plotter_app, gazette_app, courier_app, telegraph_app, poster_app, wire_app, relay_app, loom_app, metronome_app, herald_app, porter_app,
                                        sonar_app]
    scale, pad_ = 3, 4
    bg = (200, 200, 230)
    w, h = len(draws) * (N + pad_) * scale, 4 * (N + pad_) * scale
    px = [[bg] * w for _ in range(h)]
    for i, d in enumerate(draws):
        fam = family(d())
        for row, depth in enumerate((32, 8, 4, 1)):
            img = render(fam, depth, bg)
            for y in range(N):
                for x in range(N):
                    if img[y][x]:
                        for sy in range(scale):
                            for sx in range(scale):
                                px[(row * (N + pad_) + y) * scale + sy][(i * (N + pad_) + x) * scale + sx] = img[y][x]
    with open(path, "wb") as f:
        f.write(b"P6 %d %d 255\n" % (w, h))
        f.write(bytes(v for r in px for p in r for v in p))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "preview":
        preview(sys.argv[2])
    else:
        sys.exit(__doc__)
