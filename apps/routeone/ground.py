"""Where Route One is played (original): one large picture of the pitch, the
boards round it and the people on two sides, seen from the corner. The people
are painted twice, sitting and up, and a colour stands for a pair of the two,
so that they all jump when the colours are changed."""
import math
import os

import numpy as np

import pen

TILT = .36                                      # how far down we look: people.py's
K = 18 * math.sqrt(.5)                          # dots to a metre along either side; TILT of it down
UP = 18 * math.sqrt(1 - TILT * TILT)
PL, PW = 105.0, 68.0
W, H, OX, OY = 2620, 1110, 206, 640             # the picture; where the corner at the left is on it
GRASS, LINE, MUD, RUN, CROWD = 0, 10, 16, 24, 76        # colours: 2 x 5 greens; white mixed in; worn; what is round it; pairs
SYM = ("dark", "step", "skin", "skin2", "hair", "hair2", "a", "ad", "b", "bd", "n1", "n2", "n3", "n4", "n5", "rail")
CLOTHES = [(0, 0, 0), (73, 73, 73), (255, 182, 73), (109, 73, 36), (0, 0, 0), (146, 73, 0), (255, 255, 255), (36, 36, 36), (0, 73, 219), (0, 36, 146), (219, 36, 0), (0, 146, 146), (146, 73, 219), (255, 219, 73), (146, 146, 146), (182, 182, 182)]
ADS = [("INDIGO COMPUTERS", (244, 244, 252), (62, 44, 150)), ("PIES. JUST PIES.", (40, 24, 12), (250, 206, 40)), ("SOGGY BOTTOM LAGER", (250, 250, 240), (26, 92, 48)), ("HAVE YOU TRIED TURNING IT OFF", (20, 24, 40), (230, 232, 240)),
       ("AULD REEKIE FISH BAR", (255, 255, 255), (28, 84, 170)), ("THIS SPACE TO LET", (30, 30, 30), (252, 252, 252)), ("GRANNY'S TABLET", (255, 250, 230), (190, 36, 44)), ("EDWIN FOR PRIME MINISTER", (250, 214, 60), (24, 22, 30)),
       ("BRIDIES BY POST", (250, 244, 220), (122, 46, 110)), ("NUMBER 27 DOUBLE GLAZING", (16, 40, 96), (170, 214, 246)), ("MIND THE GOOSE", (20, 30, 20), (240, 150, 40)), ("DAD'S TAXI 24 HRS", (16, 16, 16), (250, 222, 30))]


def soft(n, cells, seed):
    r = np.random.RandomState(seed)
    g = r.rand(cells, cells)
    x = np.arange(n) * cells / n
    i = x.astype(int)
    f = x - i
    f = f * f * (3 - 2 * f)
    a = g[i % cells][:, i % cells], g[i % cells][:, (i + 1) % cells], g[(i + 1) % cells][:, i % cells], g[(i + 1) % cells][:, (i + 1) % cells]
    return (a[0] * (1 - f) + a[1] * f) * (1 - f[:, None]) + (a[2] * (1 - f) + a[3] * f) * f[:, None]


def tiled(a, h, w):
    return np.tile(a, (h // a.shape[0] + 1, w // a.shape[1] + 1))[:h, :w]


def lines(x, y):                                # how white it is there
    t = .065
    d = np.full(x.shape, 9.)

    def seg(x0, y0, x1, y1):
        nonlocal d
        d = np.minimum(d, np.maximum(np.maximum(x0 - x, x - x1), np.maximum(y0 - y, y - y1)))
    for a in ((0, 0, PL, 0), (0, PW, PL, PW), (0, 0, 0, PW), (PL, 0, PL, PW), (PL / 2, 0, PL / 2, PW)):
        seg(*a)
    m = PW / 2
    for e, s in ((0, 1), (PL, -1)):
        for deep, half in ((16.5, 20.16), (5.5, 9.16)):
            f = e + s * deep
            seg(f, m - half, f, m + half)
            for q in (-half, half):
                seg(min(e, f), m + q, max(e, f), m + q)
        r = np.hypot(x - (e + s * 11), y - m)
        d = np.minimum(d, r - .1)
        d = np.where((x - e) * s > 16.5, np.minimum(d, np.abs(r - 9.15)), d)
        for c in (0, PW):
            r = np.hypot(x - e, y - c)
            d = np.where((x >= 0) & (x <= PL) & (y >= 0) & (y <= PW), np.minimum(d, np.abs(r - 1)), d)
    r = np.hypot(x - PL / 2, y - m)
    d = np.minimum(np.minimum(d, np.abs(r - 9.15)), r - .1)
    return np.clip((t - d) * 14 + .5, 0, 1)


def person(up, hair, arms):
    """9 x 17: sitting in an anorak, or not"""
    a = np.full((17, 9), -1)
    y = 0 if up else 4
    a[y + 1:y + 5, 3:6] = 2
    a[y:y + 2, 3:6] = 4
    a[y + 1, 3] = a[y + 1, 5] = 4
    a[y + 5:y + 13, 1:8] = 6
    a[y + 5, 1] = a[y + 5, 7] = -1
    a[y + 9:y + 13, 2] = a[y + 9:y + 13, 6] = 7
    a[y + 12, 2:7] = 7
    if up and arms:
        a[0:6, 1] = a[0:6, 7] = 6
        a[0:2, 1] = a[0:2, 7] = 2
        a[5, 2] = a[5, 6] = 6
    elif up:
        a[6:10, 1] = a[6:10, 7] = 6
        a[10, 1] = a[10, 7] = 2
    else:
        a[y + 6:y + 9, 1] = a[y + 6:y + 9, 7] = 7
        a[y + 9, 3:6] = 2
    return a


BACKS = ("""
...hhh...
..hhhhh..
..hhhhh..
..shhhs..
...sss...
.cccccdd.
cccccccdd
cccccccdd
cdcccccdd
cdcccccdd
cdcccccdd
cdcccccdd
cdcccccdd
""", """
s..hhh..s
s.hhhhh.s
c.hhhhh.c
c.shhhs.d
cc.sss.dd
cccccccdd
.cccccdd.
.cccccdd.
.cccccdd.
.cccccdd.
.cccccdd.
.cccccdd.
.cccccdd.
""")


def behind(k):
    """somebody from behind, with a black line round: -1 is nothing, else one of SYM's first eight"""
    rows = [".........", ] + BACKS[k].split()
    a = np.array([[{".": -1, "h": 4, "s": 2, "c": 6, "d": 7}[c] for c in "." + row + "."] for row in rows])
    m = a >= 0
    near = np.zeros_like(m)
    near[:-1] |= m[1:]
    near[:, :-1] |= m[:, 1:]
    near[:, 1:] |= m[:, :-1]
    return np.where(~m & near, 0, a)


def make():
    """(picture of colours, [(seen, when up, which third)])"""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    u, v = (xx + .5 - OX) / K, (yy + .5 - OY) / (K * TILT)
    x, y = (u - v) / 2, (u + v) / 2
    n = tiled(.45 * soft(512, 128, 1) + .35 * soft(512, 256, 2) + .2 * soft(512, 32, 3), H, W)
    big = tiled(soft(1024, 23, 8) * .6 + soft(1024, 60, 9) * .4, H, W)
    wave = np.clip(np.sin(x * math.pi / 5.25) * 2.2, -1, 1)
    lv = 1.55 + wave * .72 + (big - .5) * 1.5 + (n - .5) * .8
    chess = (xx + yy).astype(int) & 1           # two colours side by side are a third
    out = GRASS + np.clip(np.floor(lv + chess * .5), 0, 3).astype(int)
    tone = out - GRASS
    worn = np.zeros_like(x)
    for cx, cy, rx, ry, k in ((2.2, PW / 2, 3.6, 6, 1), (PL - 2.2, PW / 2, 3.6, 6, 1), (11, PW / 2, 1.3, 1.3, .8), (PL - 11, PW / 2, 1.3, 1.3, .8), (PL / 2, PW / 2, 3, 3, .8), (PL / 2, -1.4, 60, .9, .55)):
        worn = np.maximum(worn, k * np.clip(1.25 - np.hypot((x - cx) / rx, (y - cy) / ry), 0, 1))
    w = worn + (n - .5) * 1.1
    for k, t in enumerate((.42, .6, .8)):
        out = np.where(w > t, MUD + k * 2 + (tone > 2), out)
    white = np.zeros_like(x)
    for dx, dy in ((-.25, -.25), (.25, -.25), (-.25, .25), (.25, .25)):
        white += lines(x + (dx / K - dy / K / TILT) / 2, y + (dx / K + dy / K / TILT) / 2) / 4
    white *= .82 + .36 * n
    lv = np.clip((white * 5.4).astype(int), 0, 5)
    out = np.where(lv > 0, LINE + lv, out)
    # the track round it
    far = np.maximum(np.maximum(-y - 3.2, x - PL - 3.6), np.maximum(y - PW - 3.2, -x - 3.6))
    out = np.where(far > 0, RUN + np.where(tiled(np.random.RandomState(5).rand(256, 256), H, W) > .965, 2 + chess, chess * (big > .52)), out)
    out = np.where((far > 0) & (far < .16), RUN + 4, out)
    im = out.astype(np.int32)
    a0 = np.full((H, W), -1, np.int32)          # the people, twice
    a1, third = a0.copy(), np.zeros((H, W), np.int32)
    extra = {}

    def put(px, py, c):
        if 0 <= px < W and 0 <= py < H:
            im[py, px] = c
            a0[py, px] = -1

    def spot(X, Y, Z=0.):
        return int(round(OX + (X + Y) * K)), int(round(OY + (Y - X) * K * TILT - Z * UP))
    # ---- the two stands ----
    rng = np.random.RandomState(94)
    shade = (yy - OY) / (K * TILT)
    back = (-y > 5.3) | (x > PL + 5.7)
    a0[back], a1[back] = 0, 0
    kinds = [[person(False, 0, 0)], [person(True, 0, 0), person(True, 0, 1)]]
    rows = 40
    todo = []
    for row in range(rows):
        d, z = 6.3 + row * .62, .7 + row * .54
        for side in (0, 1):
            length = PL if side == 0 else PW
            k = -14.0
            while k < length + d + .2:
                place = (k, -d) if side == 0 else (PL + d + .4, PW - k)
                if side == 1 and PW - k < -d:
                    break
                todo.append((row, side, k, place, z))
                k += .52
    todo.sort(key=lambda t: -t[0])
    for row, side, k, (X, Y), z in todo:
        px, py = spot(X, Y, z)
        if not (-10 < px < W + 10 and -24 < py < H + 10):
            continue
        aisle = k % 15.84 < 1.3
        # a step to stand on
        for i in range(-5, 6):
            for j in range(0, 7):
                qx, qy = px + i, py + j + int(math.floor((-i if side == 0 else i) * TILT))
                if 0 <= qx < W and 0 <= qy < H:
                    c = 1 if j < 2 or aisle else 0
                    a0[qy, qx] = a1[qy, qx] = c
        if aisle or rng.rand() < .035 or (row == 11 or row == 12) and True:
            if row in (11, 12) and not aisle:
                for i in range(-5, 6):
                    qx, qy = px + i, py - 3 + int(math.floor((-i if side == 0 else i) * TILT))
                    if 0 <= qx < W and 0 <= qy < H:
                        a0[qy, qx] = a1[qy, qx] = 15
            continue
        away = side == 1 and k > 36 and row < 24
        r = rng.rand()
        shirt = (8 if away else 6) if r < .42 else 10 + rng.randint(5)
        skin, hair, ph = 2 + (rng.rand() < .22), 4 + (rng.rand() < .22), rng.randint(3)
        bounce = rng.randint(3)
        for f, sheet in ((0, a0), (1, a1)):
            p = kinds[f][(rng.rand() < .55) if f else 0]
            for j in range(17):
                for i in range(9):
                    c = p[j, i]
                    if c < 0:
                        continue
                    c = skin if c == 2 else hair if c == 4 else shirt if c == 6 else (shirt + 1 if shirt in (6, 8) else shirt) if c == 7 else c
                    qx, qy = px + i - 4, py + j - 11
                    if 0 <= qx < W and 0 <= qy < H:
                        sheet[qy, qx] = c
                        third[qy, qx] = ph
    # a few large flags, held by nobody in particular
    for X, Y, z, a, b in ((30, -14, 5.6, 6, 7), (74, -17, 7.6, 6, 10), (PL + 15, 48, 5.9, 6, 7), (PL + 13, 16, 5.0, 8, 9), (8, -16, 6.8, 10, 6)):
        px, py = spot(X, Y, z)
        for i in range(44):
            for j in range(22):
                for f, sheet in ((0, a0), (1, a1)):
                    wave = int(round(2.4 * math.sin(i / 6 + f * 2.4)))
                    qx, qy = px + i, py + j - int(i * TILT) * (1 if X < PL else -1) + wave
                    if 0 <= qx < W and 0 <= qy < H:
                        sheet[qy, qx] = (a if (i // 11 + j // 11) & 1 else b) if a != 10 else (a if j // 7 == 1 else b)
    # ---- the boards ----
    font = pen.font(True)

    def words(t):
        cols = []
        for ch in t:
            g = font[ord(ch) - 32]
            cols.append((np.asarray(g) != 0).any(2) if np.asarray(g).ndim == 3 and np.asarray(g).shape[2] == 3 else np.asarray(g)[..., -1] > 127)
        h = max(c.shape[0] for c in cols)
        return np.concatenate([np.pad(c, ((0, h - c.shape[0]), (0, 0))) for c in cols], 1)
    hi, along = 16, 0
    board = {}

    def panel(px, py, slope, n, ad):
        t, ink, paper = ADS[ad]
        m = words(t)
        rows_ = np.where(m.any(1))[0]
        m = m[rows_[0]:rows_[-1] + 1]
        m = m[:, np.where(m.any(0))[0][0]:np.where(m.any(0))[0][-1] + 1]
        x0, y0 = (n - m.shape[1]) // 2, (hi - m.shape[0]) // 2 + 1
        for i in range(n):
            for j in range(-1, hi):
                on = 0 <= j - y0 < m.shape[0] and 0 <= i - x0 < m.shape[1] and m[j - y0, i - x0]
                c = RUN + 6 + ad * 3 + (0 if on else 1)
                if j == -1:
                    c = RUN + 5
                elif j == hi - 1 or i == 0 or i == n - 1:
                    c = RUN + 6 + ad * 3 + 2
                put(px + i, py - hi + j + int(math.floor(i * slope)), c)
    n = 176
    k, i = -13.0, 0
    while k < PL + 5:
        px, py = spot(k, -5.2)
        room = min(n, int((PL + 5.6 - k) * K))
        if room > 60:
            panel(px, py, -TILT, room, (0, 1, 2, 7, 3, 4, 6, 8, 5, 9, 11, 10)[i % 12])
        k += n / K
        i += 1
    k, i = -5.2, 0
    while k < PW + 14:
        px, py = spot(PL + 5.6, k)
        panel(px, py, TILT, n, (6, 0, 9, 8, 1, 7, 10)[i % 7])
        k += n / K
        i += 1
    # two dugouts, and who sits in them
    for X in (41, 58):
        for i in range(70):
            for j in range(27):
                px, py = spot(X, -3.4)
                c = RUN + 42 if j < 3 else RUN + 43 if (i + int(i * TILT)) % 14 == 0 and j < 10 else RUN + 44 if j < 12 else RUN + 45
                if i in (0, 69):
                    c = RUN + 42
                put(px + i, py - 27 + j - int(i * TILT), c)
        for q in range(5):
            px, py = spot(X + .75 + q * .9, -3.3)
            p = person(False, 0, 0)
            for j in range(17):
                for i in range(9):
                    c = p[j, i]
                    if c >= 0:
                        put(px + i - 4, py - 16 + j, RUN + {2: 46, 4: 47, 6: 48, 7: 49}[int(c)])
    # the near sides: the backs of heads, and of the boards
    near = (y > PW + 5.3) | (x < -5.7)
    im[near], a0[near], a1[near] = RUN + 42, -1, -1
    backs = [behind(0), behind(1)]
    for row in range(16):
        for side in (0, 1):
            k = -8.0 + (row & 1) * .33
            while k < (PW if side else PL) + 12:
                k += .66
                X, Y = (-6.6 - row * .62, k + rng.rand() * .12) if side else (k + rng.rand() * .12, PW + 6.2 + row * .62)
                if (side and Y > PW + 6.2 + row * .62) or (not side and X < -6.6 - row * .62) or rng.rand() < .04:
                    continue
                px, py = spot(X, Y, -.5 - row * .4)
                r_ = rng.rand()
                shirt, hair, ph, up = (6 if r_ < .2 else 8 if r_ < .3 else 10 + rng.randint(5)), 4 + (rng.rand() < .25), rng.randint(3), rng.rand() < .55
                skin = 2 + (rng.rand() < .2)
                py += rng.randint(2)
                for f, sheet in ((0, a0), (1, a1)):
                    p = backs[1 if f and up else 0]
                    for j in range(p.shape[0]):
                        for i in range(p.shape[1]):
                            c = p[j, i]
                            if c < 0:
                                continue
                            c = hair if c == 4 else skin if c == 2 else shirt if c == 6 else (shirt + 1 if shirt in (6, 8) else 0 if (i + j) & 1 else shirt) if c == 7 else 0
                            qx, qy = px + i - 5, py + j - 9 - (f and up)
                            if 0 <= qx < W and 0 <= qy < H:
                                sheet[qy, qx], third[qy, qx] = c, ph
    for side in (0, 1):
        m = int((PL if side == 0 else PW) * K) + 260
        for i in range(m):
            k = i / K - 9
            px, py = spot(k, PW + 5.2) if side == 0 else spot(-5.6, k)
            if (side == 0 and k < -5.6) or (side == 1 and k > PW + 5.2):
                continue
            for j in range(15):
                c = RUN + 5 if j == 0 else RUN + 45 if i % 60 else RUN + 42
                put(px, py - 15 + j, c)
    used = (a0 >= 0) | (near & (a1 >= 0))
    a0[used & (a0 < 0)] = a1[used & (a1 < 0)] = 1       # an arm came up: there was only step there before
    pairs = a0 * 1000 + a1 * 10 + third
    pairs[used & (a0 == a1)] = (a0 * 1000 + a1 * 10)[used & (a0 == a1)]
    ids, count = np.unique(pairs[used], return_counts=True)
    order = ids[np.argsort(-count)]
    room = 256 - CROWD
    keep = list(order[:room])
    like = {}
    for p in order[room:]:                      # the rare ones go to something like them
        a, b, t = p // 1000, p // 10 % 100, p % 10
        like[p] = min(range(len(keep)), key=lambda i: (keep[i] // 1000 != a) * 3 + (keep[i] // 10 % 100 != b) * 2 + (keep[i] % 10 != t))
    table = {p: i for i, p in enumerate(keep)}
    table.update(like)
    flat = np.searchsorted(ids, pairs[used])
    im[used] = CROWD + np.array([table[p] for p in ids])[flat]
    trio = [(int(p // 1000), int(p // 10 % 100), int(p % 10)) for p in keep]
    return im.astype(np.uint8), trio


def nine(c):
    return tuple(int(round(v / 255 * 7) * 255 // 7) for v in c)


def base():
    """the colours that do not change: 0RGB"""
    pal = [(0, 0, 0)] * 256
    for k, c in enumerate(((36, 73, 0), (36, 109, 0), (0, 109, 0), (36, 146, 0))):
        pal[GRASS + k] = c
    for k, c in enumerate(((36, 109, 0), (73, 146, 73), (109, 146, 109), (146, 182, 146), (182, 219, 182), (219, 219, 219))):
        pal[LINE + k] = c
    for k, c in enumerate(((73, 109, 0), (73, 109, 36), (109, 109, 36), (109, 109, 0), (109, 73, 0), (146, 109, 36))):
        pal[MUD + k] = c
    for k, c in enumerate(((146, 73, 36), (109, 73, 36), (182, 109, 0), (73, 73, 73), (219, 219, 219), (219, 219, 219))):
        pal[RUN + k] = c
    for k, (_, ink, paper) in enumerate(ADS):
        pal[RUN + 6 + k * 3], pal[RUN + 7 + k * 3], pal[RUN + 8 + k * 3] = nine(ink), nine(paper), nine([v * .6 for v in paper])
    for k, c in enumerate(((73, 73, 73), (182, 219, 219), (109, 146, 146), (109, 109, 109), (219, 146, 73), (36, 0, 0), (36, 73, 146), (0, 36, 73))):
        pal[RUN + 42 + k] = c
    return pal


if __name__ == "__main__":
    import sys
    from PIL import Image
    im, trio = make()
    pal = base()
    sym = CLOTHES
    for f in (0, 1):
        for i, t in enumerate(trio):
            pal[CROWD + i] = sym[t[f]]
        Image.fromarray(np.array(pal, np.uint8)[im]).save(os.path.join(sys.argv[1], "ground%d.png" % f))
    print(im.shape, len(trio))
