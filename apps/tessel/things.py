"""The furniture of Death Keeps Time (original); brush.py paints it."""
import math

import numpy as np

from brush import CLOUD, GRAIN, H, STREAK, STREAKV, W, XX, YY, rgb

BRASS, BRASS2, BRASS3 = 0xf0c858, 0xb88428, 0x6c4818
MAHOG, OAK, DARKW, EBONY = 0x7c3c22, 0x94643a, 0x4e2c1c, 0x2a1c1a


def dial(p, cx, cy, r, hh, mm, face=0xf4ecd0, rim=BRASS2):
    """A clock's face, at a time."""
    p.fill(p.oval(cx, cy, r + 1.5, r + 1.5), rim)
    p.fill(p.oval(cx - .4, cy - .4, r + .8, r + .8), BRASS)
    p.fill(p.oval(cx, cy, r, r), face)
    if r >= 4:
        for k in range(12):
            a = k * math.pi / 6
            if r >= 7 or k % 3 == 0:
                p.dot(cx + math.sin(a) * (r - 1.2), cy - math.cos(a) * (r - 1.2), 0x54402c)
    a, b = (hh % 12 + mm / 60) * math.pi / 6, mm * math.pi / 30
    for ang, ln in ((a, r * .5), (b, r * .82)):
        n = max(2, int(r * 2))
        for k in range(n):
            q = ln * k / (n - 1)
            p.dot(cx + math.sin(ang) * q, cy - math.cos(ang) * q, 0x18100c)


def longcase(p, x, base, h, c=MAHOG, t=(9, 0)):
    """A tall clock, 18 wide."""
    y = base - h
    p.shadow(x + 11, base, 14, 4)
    p.wood(x, y + 6, 18, 20, c, True)                       # hood
    p.fill(p.poly((x - 1, y + 6), (x + 9, y - 1), (x + 18, y + 6)), rgb(c) * 1.2, .05)
    p.hline(x - 1, y + 6, 20, rgb(c) * 1.6), p.hline(x - 1, y + 7, 20, rgb(c) * .5)
    p.fill(p.oval(x + 9, y + 1, 1.6, 1.6), BRASS)
    dial(p, x + 9, y + 16.5, 6.5, *t)
    p.wood(x + 3, y + 26, 12, h - 44, c, True)
    p.fill(p.rect(x + 6, y + 30, 6, h - 53), 0x1c1210)
    p.vline(x + 9, y + 30, h - 60, BRASS2), p.fill(p.oval(x + 9, y + h - 28, 2.4, 2.4), BRASS), p.dot(x + 8, y + h - 29, 0xfff4c0)
    p.wood(x, base - 18, 18, 18, c, True), p.panel(x + 3, base - 15, 12, 11, c)


def wallclock(p, cx, cy, r, t=(9, 0), c=MAHOG, tail=0):
    p.shadow(cx + 1.5, cy + 2, r + 5, r + 5, .6)
    if tail:
        p.wood(cx - 3, cy + r, 7, tail, c, True), p.fill(p.rect(cx - 1, cy + r + 2, 3, tail - 4), 0x1c1210), p.fill(p.oval(cx + .5, cy + r + tail - 5, 1.6, 1.6), BRASS)
    p.fill(p.oval(cx, cy, r + 3, r + 3), c, .08), p.fill(p.oval(cx - .6, cy - .6, r + 2.2, r + 2.2), rgb(c) * 1.3, .08)
    dial(p, cx, cy, r, *t)


def mantelclock(p, x, base, t=(9, 0), c=0x2c2a30, w=16):
    p.box(x, base - 14, w, 12, c), p.box(x - 1, base - 3, w + 2, 3, rgb(c) * 1.2)
    p.fill(p.poly((x, base - 14), (x + w / 2, base - 19), (x + w - 1, base - 14)), rgb(c) * 1.4)
    dial(p, x + w / 2, base - 8, 4.2, *t)


def cuckoo(p, cx, y, t=(9, 0)):
    p.fill(p.poly((cx - 9, y + 7), (cx, y - 1), (cx + 9, y + 7)), 0x5c3418, .1), p.wood(cx - 6, y + 6, 13, 13, 0x7c4a24, True)
    p.fill(p.rect(cx - 1, y + 4, 3, 3), 0x20100a)
    dial(p, cx + .5, y + 12.5, 3.8, *t)
    for dx, n in ((-3, 16), (3, 11)):
        for k in range(n):
            p.dot(cx + dx, y + 19 + k, 0x8c7040 if k % 2 else 0x4c3820)
        p.fill(p.rect(cx + dx - 1, y + 19 + n, 3, 5), 0x4a3420)


def books(p, x, y, w, h, seed=1):
    """A shelf's worth."""
    r = np.random.RandomState(seed)
    cols = [0x7c2c24, 0x2c4a3c, 0x2c3c64, 0x8c6430, 0x5c2c44, 0x3c3430, 0xa08458, 0x4c5c34, 0x6c2018]
    p.fill(p.rect(x, y, w, h), 0x1c1210)
    at = x
    while at < x + w:
        bw, bh = r.randint(2, 5), h - r.randint(0, max(2, h // 3))
        c = rgb(cols[r.randint(len(cols))]) * (0.8 + r.rand() * .5)
        bw = min(bw, x + w - at)
        if r.rand() < .06:
            at += bw + 1
            continue
        p.fill(p.rect(at, y + h - bh, bw, bh), c, .06)
        p.vline(at, y + h - bh, bh, np.minimum(c * 1.4, 255))
        if bw > 2:
            p.hline(at, y + h - bh + 2, bw, BRASS2 if r.rand() < .6 else c * .6)
            if bh > 8:
                p.hline(at, y + h - 3, bw, c * .6)
        at += bw


def bookcase(p, x, y, w, h, rows, c=MAHOG, seed=1):
    p.shadow(x + w / 2 + 2, y + h, w / 2 + 5, 4)
    p.wood(x, y, w, h, c, True)
    p.box(x - 2, y - 3, w + 4, 4, rgb(c) * 1.15), p.box(x - 1, y + h - 4, w + 2, 4, rgb(c) * .9)
    sh = (h - 8) / rows
    for i in range(rows):
        yy = int(y + 2 + i * sh)
        books(p, x + 3, yy, w - 6, int(sh) - 3, seed * 31 + i)
        p.hline(x + 2, yy + int(sh) - 3, w - 4, rgb(c) * 1.5), p.hline(x + 2, yy + int(sh) - 2, w - 4, rgb(c) * .7)


def picture(p, x, y, w, h, kind="land", seed=3, frame=BRASS2):
    p.shadow(x + w / 2 + 2, y + h / 2 + 3, w * .72, h * .72, .62)
    p.box(x, y, w, h, frame, 1.5, .5), p.box(x + 1, y + 1, w - 2, h - 2, rgb(frame) * .8, .6, 1.4)
    m = p.rect(x + 3, y + 3, w - 6, h - 6)
    r = np.random.RandomState(seed)
    if kind == "land":
        p.ramp(m, 0xb8c4b0, 0xe0c890)
        hz = y + 3 + (h - 6) * .5
        p.fill(m & (YY > hz + 2 * np.sin(XX * .3 + seed)), 0x5c7040, .15), p.fill(m & (YY > hz + 4 + 2 * np.sin(XX * .2 + 1)), 0x3c4c28, .15)
        p.fill(m & p.oval(x + w * .3, hz, w * .13, h * .2), 0x2c3c20, .2)
    elif kind == "sea":
        p.ramp(m, 0x8094a4, 0xd8c8a0), horizon(p, m, y + h * .55)
        bx = x + w * .5
        p.fill(m & p.poly((bx - 5, y + h * .6), (bx + 6, y + h * .6), (bx + 4, y + h * .68), (bx - 4, y + h * .68)), 0x34201a)
        p.fill(m & p.poly((bx, y + h * .25), (bx + 6, y + h * .55), (bx, y + h * .55)), 0xe8dcc0), p.fill(m & p.poly((bx - 1, y + h * .3), (bx - 5, y + h * .55), (bx - 1, y + h * .55)), 0xc0b090)
    else:                           # somebody's forebear
        p.ramp(m, 0x3c3020, 0x1c1610)
        cx, cy = x + w / 2, y + h * .42
        p.fill(m & p.poly((cx - w * .3, y + h), (cx - w * .24, cy + h * .2), (cx + w * .24, cy + h * .2), (cx + w * .3, y + h)), kind if not isinstance(kind, str) else 0x26222c, .1)
        p.fill(m & p.rect(cx - 1, cy + h * .1, 3, h * .24), 0xe8e0d0)
        p.fill(m & p.oval(cx, cy, w * .12, h * .14), 0xd09870), p.fill(m & p.oval(cx, cy - h * .1, w * .13, h * .07), 0x8c7c6c if seed % 2 else 0x40281a)
        if seed % 2:
            p.fill(m & p.rect(cx - 2, cy + h * .06, 5, 2), 0x8c7c6c)


def horizon(p, m, y):
    p.fill(m & (YY > y), 0x4c6470, .1, STREAK, .3)


def window(p, x, y, w, h, cols=2, rows=3, sky=(0x0c1428, 0x2c3c58), curtain=0x7c2430, frame=0xd8d0bc, fog=True):
    """A sash window on a November night."""
    p.shadow(x + w / 2, y + h / 2 + 2, w * .75, h * .65, .7)
    p.box(x - 3, y - 3, w + 6, h + 6, frame), p.box(x - 5, y + h + 2, w + 10, 3, frame)
    m = p.rect(x, y, w, h)
    p.ramp(m, *sky)
    if fog:
        p.px[m] = (p.px * (0.75 + .6 * CLOUD[..., None]))[m]
        p.fill(m & p.oval(x + w * .7, y + h * .55, 2, 2), 0xf8e0a0)
        for r in (4, 7, 10):
            p.px[m & p.oval(x + w * .7, y + h * .55, r, r)] += rgb(0x241c10)
    for i in range(1, cols):
        p.vline(int(x + w * i / cols), y, h, frame)
    for i in range(1, rows):
        p.hline(x, int(y + h * i / rows), w, frame)
    p.hline(x, int(y + h * (rows // 2) / rows) + 1, w, rgb(frame) * .5)
    if curtain is not None:
        for side in (-1, 1):
            cw = max(7, w // 3)
            x0 = x - cw + 1 if side < 0 else x + w - 1
            for i in range(cw):
                xx = x0 + i
                fold = 0.62 + .5 * abs(math.sin(i * 1.15 + (side > 0)))
                pinch = 3 * math.exp(-((i - (cw - 1 if side < 0 else 0)) / 3.0) ** 2)
                for yy in range(y - 5, y + h + 14):
                    tie = y + h * .62
                    d = abs(yy - tie)
                    if d < 9 and (cw - 1 - i if side < 0 else i) < 0 + 3 - d / 3:
                        continue
                    p.dot(xx, yy, np.minimum(rgb(curtain) * fold * (1.15 - (yy - y) / h * .35), 255))
            p.hline(x0 + (0 if side < 0 else 1), int(y + h * .62), cw - 1, BRASS)
        m = p.rect(x - w // 3 - 3, y - 11, w + 2 * (w // 3) + 6, 8)
        p.fill(m, rgb(curtain) * .9)
        for xx in range(x - w // 3 - 3, x + w + w // 3 + 3):
            k = (xx - x) % 9
            p.vline(xx, y - 11, 8 + (2 if 2 < k < 7 else 0), rgb(curtain) * (0.75 + .4 * abs(math.sin(k * .7))))
        p.hline(x - w // 3 - 3, y - 11, w + 2 * (w // 3) + 6, BRASS2)


def door(p, x, y, w, h, c=MAHOG, frame=None, knob=1, panes=False):
    f = rgb(frame if frame is not None else c) * (1 if frame is not None else 1.2)
    p.box(x - 4, y - 5, w + 8, h + 5, f), p.box(x - 6, y - 8, w + 12, 4, f * 1.1)
    p.fill(p.rect(x - 1, y - 1, w + 2, h + 1), 0x100a0a)
    p.wood(x, y, w, h, c, True)
    ph = [(3, int(h * .36)), (int(h * .36) + 7, int(h * .22)), (int(h * .58) + 10, h - int(h * .58) - 14)]
    for yy, hh in ph:
        for k in range(2):
            px, pw = x + 3 + k * ((w - 3) // 2), (w - 9) // 2
            if panes and yy == 3:
                p.ramp(p.rect(px, y + yy, pw, hh), 0xb8b48c, 0x706c5c), p.panel(px, y + yy, pw, hh, c)
            else:
                p.panel(px, y + yy, pw, hh, c), p.panel(px + 2, y + yy + 2, pw - 4, hh - 4, c, False)
    kx = x + w - 4 if knob > 0 else x + 2
    p.fill(p.rect(kx, y + int(h * .52), 2, 3), BRASS), p.dot(kx, y + int(h * .52), 0xfff4c0), p.dot(kx, y + int(h * .52) + 5, BRASS3)


def tablelamp(p, x, base, shade=0x2c7c54, lit=True, h=18):
    """A desk lamp with a glass shade; its light is the room's business."""
    p.fill(p.rect(x - 1, base - h + 6, 3, h - 7), BRASS2), p.vline(x - 1, base - h + 6, h - 7, BRASS)
    p.fill(p.oval(x + .5, base - 1, 6, 2), BRASS2), p.hline(x - 4, base - 2, 6, BRASS)
    m = p.poly((x - 4, base - h), (x + 5, base - h), (x + 10, base - h + 8), (x - 9, base - h + 8))
    p.fill(m, shade), p.hline(x - 4, base - h, 10, np.minimum(rgb(shade) * 1.6, 255)), p.hline(x - 9, base - h + 8, 20, 0xfff0b0 if lit else rgb(shade) * .6)
    if lit:
        p.px[m] = np.minimum(p.px[m] * 1.5 + 20, 255)


def standard(p, x, base, h=66, shade=0xe8a860):
    p.shadow(x, base, 9, 3)
    p.fill(p.rect(x - 1, base - h + 10, 2, h - 11), BRASS2), p.vline(x - 1, base - h + 10, h - 11, BRASS), p.fill(p.oval(x, base - 1, 6, 2), BRASS3)
    m = p.poly((x - 7, base - h), (x + 6, base - h), (x + 12, base - h + 17), (x - 13, base - h + 17))
    p.ramp(m, np.minimum(rgb(shade) * 1.2, 255), 0xfff0b8), p.hline(x - 7, base - h, 14, shade)
    for i in range(-13, 13, 2):
        p.vline(x + i, base - h + 17, 3, rgb(shade) * .8)


def sconce(p, x, y, shade=0xffe8b0):
    p.fill(p.rect(x - 1, y + 5, 3, 6), BRASS2), p.fill(p.rect(x - 2, y + 10, 5, 2), BRASS)
    p.fill(p.poly((x - 3, y + 5), (x - 5, y), (x + 5, y), (x + 3, y + 5)), shade), p.hline(x - 5, y, 11, 0xffffff)


def wingchair(p, x, base, c=0x7c2c28, w=30, h=46):
    """An armchair with ears, seen from the front."""
    c = rgb(c)
    p.shadow(x + w / 2, base - 1, w * .7, 6)
    p.fill(p.rect(x + 3, base - 5, 3, 5), DARKW), p.fill(p.rect(x + w - 6, base - 5, 3, 5), DARKW)
    b = p.poly((x + 4, base - h + 5), (x + 8, base - h), (x + w - 9, base - h), (x + w - 5, base - h + 5), (x + w - 3, base - 14), (x + 2, base - 14))
    p.fill(b, c, .06, CLOUD, .25), p.mul(b & (YY < base - h + 2), 1.4)
    for k in range(3):
        for j in range(3):
            xx, yy = x + 9 + k * (w - 19) // 2, base - h + 7 + j * 7
            p.dot(xx, yy, c * .45), p.dot(xx + 1, yy, c * 1.4)
    for s in (0, 1):
        e = [(x, base - h + 9), (x + 5, base - h + 4), (x + 6, base - 18), (x, base - 20)]
        if s:
            e = [(2 * x + w - 1 - a, b2) for a, b2 in e]
        p.fill(p.poly(*e), c * (1.15 if not s else .75), .06)
        ax = x - 2 if not s else x + w - 6
        p.fill(p.rect(ax, base - 21, 8, 17), c * (1.05 if not s else .8), .06), p.fill(p.oval(ax + 4, base - 21, 4.4, 3), c * 1.3, .05)
    p.fill(p.rect(x + 5, base - 16, w - 10, 6), c * 1.25, .06), p.hline(x + 5, base - 16, w - 10, c * 1.6), p.hline(x + 5, base - 10, w - 10, c * .4)
    p.fill(p.rect(x + 5, base - 9, w - 10, 5), c * .85, .06)


def rug(p, box, u0, u1, y0, y1, c=0x7c2430, d=0xc89850, e=0x24304c):
    """On the floor of a Box, from y0 to y1 of the picture, u0 to u1 across at y1."""
    vx, vy = box.vx, box.vy
    def at(u, y):
        return vx + (u - vx) * (y - vy) / (y1 - vy)
    m = p.poly((at(u0, y0), y0), (at(u1, y0), y0), (at(u1, y1), y1), (at(u0, y1), y1)) & box.floor
    if box.floor[y1 - 1:y1 + 1].any():
        p.mul(np.roll(np.roll(m, 1, 0), 1, 1) & ~m & box.floor, .6)
    s = (XX - vx) * (y1 - vy) / np.maximum(YY - vy, 1) + vx
    U = (s - u0) / (u1 - u0)
    zz = 1 / np.maximum(YY - vy, 1)
    V = (zz - 1 / (y0 - vy)) / (1 / (y1 - vy) - 1 / (y0 - vy))
    p.fill(m, c, .08)
    edge = np.minimum(np.minimum(U, 1 - U) * (u1 - u0) / 60, np.minimum(V, 1 - V) * 1.4)
    p.fill(m & (edge < .22), e, .08), p.fill(m & (edge < .1), d, .08), p.fill(m & (edge > .22) & (edge < .26), d, .08), p.fill(m & (edge < .035), c, .08)
    k = (np.floor(U * 22) + np.floor(V * 12)) % 4
    p.fill(m & (edge > .26) & (k == 0), rgb(c) * 1.35, .08)
    q = np.abs(U - .5) * 2.4 + np.abs(V - .5) * 2.2
    p.fill(m & (q < .62), d, .08), p.fill(m & (q < .5), e, .08), p.fill(m & (q < .28), d, .08), p.fill(m & (q < .16), c, .08)


def fireplace(p, x, base, w=60, h=44, stone=0xd8d0c0, lit=True):
    p.box(x, base - h, w, h, stone, tex=CLOUD, amt=.15), p.box(x - 4, base - h - 4, w + 8, 5, rgb(stone) * 1.1)
    p.panel(x + 2, base - h + 3, w - 4, 6, stone)
    for s in (x + 2, x + w - 9):
        p.panel(s, base - h + 12, 7, h - 16, stone), p.panel(s + 2, base - h + 14, 3, h - 20, stone, False)
    ix, iw, iy, ih = x + 11, w - 22, base - h + 12, h - 12
    p.fill(p.rect(ix, iy, iw, ih), 0x241c1c), p.fill(p.rect(ix, iy, iw, 2), BRASS2)
    p.ramp(p.rect(ix + 3, iy + 3, iw - 6, ih - 3), 0x0c0808, 0x3c1810)
    for i in range(ix + 5, ix + iw - 5):
        hh = 3 + int(3 * abs(math.sin(i * .9)) + 2 * GRAIN[7, i])
        p.vline(i, base - 4 - hh, hh, 0x2c1c1c), p.dot(i, base - 4 - hh, 0xf07828 if lit else 0x3c3030)
        if lit and i % 2:
            p.dot(i, base - 5, 0xffc040)
    for i in range(ix + 4, ix + iw - 3, 3):
        p.vline(i, base - 10, 8, 0x100c10)
    p.hline(ix + 3, base - 10, iw - 6, 0x4c4850), p.hline(ix + 3, base - 3, iw - 6, 0x4c4850)
    if lit:
        cx = ix + iw / 2
        for k in range(5):
            fx = cx - 9 + k * 4.5
            fh = 6 + 5 * abs(math.sin(k * 1.9 + 1))
            p.fill(p.poly((fx - 2, base - 7), (fx, base - 7 - fh), (fx + 2, base - 7)), 0xf88030), p.fill(p.poly((fx - 1, base - 6), (fx, base - 6 - fh * .6), (fx + 1, base - 6)), 0xffe070)
    p.box(x - 5, base - 1, w + 10, 4, 0x8c8478)


def plant(p, x, base, pot=0x2c5c7c, h=34, seed=2):
    """An aspidistra, of course."""
    r = np.random.RandomState(seed)
    p.shadow(x, base, 11, 3)
    p.fill(p.poly((x - 7, base - 10), (x + 7, base - 10), (x + 5, base), (x - 5, base)), pot, .05), p.fill(p.rect(x - 8, base - 12, 17, 3), rgb(pot) * 1.3), p.vline(x - 5, base - 9, 7, rgb(pot) * 1.7)
    for k in range(13):
        a = -1.25 + 2.5 * k / 12 + r.rand() * .15
        ln = h * (.75 + .3 * r.rand()) * (1 - .22 * abs(a))
        c = rgb([0x2c6438, 0x3c7c40, 0x204c30, 0x58944c][k % 4])
        for s in range(int(ln)):
            t = s / ln
            px, py = x + math.sin(a) * s * (0.55 + .5 * t), base - 11 - math.cos(a) * s * (1 - .28 * t * t * abs(a))
            wd = 2.2 * math.sin(math.pi * min(t + .12, 1)) + .4
            for q in range(int(-wd), int(wd) + 1):
                p.dot(px + q * math.cos(a), py + q * math.sin(a) * .5, c * (1.35 if q < 0 else .8))


def table(p, x, top, w, base, c=MAHOG, th=3, cloth=None):
    p.shadow(x + w / 2, base, w * .55, 5)
    for lx in (x + 2, x + w - 5):
        p.fill(p.rect(lx, top + th, 3, base - top - th), rgb(c) * .8), p.vline(lx, top + th, base - top - th, rgb(c) * 1.3)
    p.wood(x, top, w, th, c)
    p.fill(p.rect(x + 1, top + th, w - 2, 4), rgb(c) * .7)
    if cloth is not None:
        p.fill(p.rect(x - 1, top - 1, w + 2, 10), cloth, .03)
        for i in range(w + 2):
            p.vline(x - 1 + i, top + 1, 8 + (i * 7 % 5 < 2) + abs(i % 10 - 5) // 2, rgb(cloth) * (.75 + .25 * abs(math.sin(i * .6))))
        p.hline(x - 1, top - 1, w + 2, np.minimum(rgb(cloth) * 1.15, 255))
