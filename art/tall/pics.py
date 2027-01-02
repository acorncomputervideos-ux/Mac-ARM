"""Draws all of Must Be This Tall and packs it: pics.bin, kept beside this
file because numpy is wanted to make it, and apps/tall/pics.gen.h, which
says where everything is.
  python3 art/tall/pics.py"""
import math
import os
import struct
import zlib
from multiprocessing import Pool

os.environ["OMP_NUM_THREADS"] = "1"
import numpy as np  # noqa: E402
import paint  # noqa: E402,F401
import crowd  # noqa: E402
import folk  # noqa: E402
import rides  # noqa: E402
import stalls  # noqa: E402
import things  # noqa: E402
from kit import C, PAL, Model, V, rz  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
GRASS, SAND, WATER, PATH, QUEUE, ROAD, OUT = range(7)


def tile(kind, v):
    """a square of ground, 32 by 16"""
    a, r = np.zeros((16, 32), np.uint8), np.random.RandomState(kind * 31 + v)
    for y in range(16):
        n = 2 * (y + 1) if y < 8 else 2 * (16 - y)
        for x in range(16 - n, 16 + n):
            p, q = (x + .5 - 16) / 32 + (y + .5) / 16, (y + .5) / 16 - (x + .5 - 16) / 32
            p, q = min(max(p, 0), .999), min(max(q, 0), .999)
            edge = p < .05 or q < .05
            if kind in (GRASS, OUT):
                c = C["GRASS"] + (2 if kind == GRASS else 1) + (r.rand() < .2) - (r.rand() < .1)
                if kind == GRASS and v == 3 and abs(p - .5) < .09 and abs(q - .5) < .09:
                    c = C[("YELLOW", "WHITE")[x & 1]] + 4
            elif kind == SAND:
                c = C["SAND"] + 3 + (r.rand() < .16) - (r.rand() < .12) - (v == 3 and abs(p - .6) < .08 and abs(q - .3) < .1)
            elif kind == WATER:                 # four of these make it move
                w = math.sin((p * 2 + q) * math.tau + v * math.tau / 4) + math.sin((p - q * 2) * math.tau - v * math.tau / 4)
                c = C["WATER"] + (4 if w > 1.55 else 3 if w > .7 else 2 if w > -1.2 else 1)
            elif kind == PATH:                  # slabs, laid by somebody's cousin
                j = (p * 2 % 1 < .09) or (q * 2 % 1 < .09)
                c = C["STONE"] + 4 - j + (r.rand() < .05) - (r.rand() < .07)
            elif kind == QUEUE:
                c = C["ROSE"] if "ROSE" in C else C["RED"]
                c = C["ORANGE"] + 4 - ((p * 4 % 1 < .14) or ((q * 2 + (int(p * 4) & 1) * .5) % 1 < .09)) - (r.rand() < .06)
            else:
                c = C["DARK"] + 2 + (r.rand() < .1) - (r.rand() < .1)
                if v == 1 and .44 < q < .56 and .2 < p < .8:
                    c = C["WHITE"] + 3
            a[y, x] = c
    return a, None, 16, 0


def shore(k):
    """the lip of the water, along y = 0 or x = 0"""
    m = Model().box(0, 0, -.16, 1, .03, .2, "SAND")
    return m


def fence(sort):
    """along y = 0, from 0 to 1. 0: round the park; 1: beside a queue"""
    m = Model()
    if sort == 0:
        for i in range(4):
            m.box(.06 + .25 * i, -.03, 0, .12, .05, .42, "WHITE"), m.ball(.12 + .25 * i, 0, .43, .05, "WHITE")
        return m.box(0, -.05, .14, 1, .04, .07, "WHITE").box(0, -.05, .3, 1, .04, .07, "WHITE")
    for x in (0, 1):
        m.rod((x, 0, 0), (x, 0, .34), .035, "YELLOW"), m.ball(x, 0, .37, .05, "YELLOW")
    for i in range(8):
        a, b = i / 8, (i + 1) / 8
        z = lambda t: .32 - .1 * math.sin(t * math.pi)
        m.rod((a, 0, z(a)), (b, 0, z(b)), .025, "RED")
    return m


def front():
    """over the way in: two striped poles, a board, and how tall one must be"""
    m = Model()
    f = lambda p: np.where(np.floor(p[:, 2] / .3) % 2 > 0, C["RED"], C["CREAM"])
    for x in (-.28, 2.28):
        m.rod((x, 0, 0), (x, 0, 2.5), .13, f), m.ball(x, 0, 2.68, .17, "LAMP")
    m.box(-.5, -.06, 1.72, 3., .16, .62, "RED", "RED").box(-.42, .11, 1.79, 2.84, .01, .48, "CREAM")
    for i in range(13):
        m.dot(-.45 + .24 * i, .13, 2.31, "LAMP", 4, 1), m.dot(-.45 + .24 * i, .13, 1.75, "LAMP", 4, 1)
    return m


def station():
    """four squares of platform, with the rails through the middle and half a roof"""
    m = Model()
    f = lambda p: np.where(np.floor(p[:, 0] / .25) % 2 > 0, C["BLUE"], C["CREAM"])
    m.box(.02, .0, 0, 3.96, .26, .42, "CREAM", "PINE"), m.box(.02, .74, 0, 3.96, .24, .42, f, "PINE", "BLUE")
    for x in (.1, 2, 3.9):
        m.rod((x, .1, .4), (x, .1, 1.72), .05, "WHITE")
    m.quad(V(-.1, -.1, 1.9), (4.2, 0, 0), (0, .75, -.25), (0, .3, 1), f), m.box(-.1, .62, 1.56, 4.2, .05, .1, "BLUE")
    for i in range(18):
        m.dot(-.05 + .24 * i, .7, 1.56, "LAMP", 4, 1)
    return m


def litter(k):
    m = Model()
    m.ball(.4, .5, .03, .06, "WHITE", .05), m.ball(.6, .4, .03, .05, "YELLOW", .03)
    if k:
        m.rod((.55, .65, .04), (.7, .66, .04), .04, "RED"), m.ball(.3, .3, .03, .06, "BLUE", .03)
    if k == 2:
        m.ball(.7, .3, .04, .08, "PINK", .04), m.rod((.2, .65, .03), (.33, .74, .03), .03, "YELLOW"), m.ball(.45, .75, .03, .06, "WHITE", .04)
    if k == 3:                                  # somebody has been on Bath Night
        m = Model()
        for x, y, r in ((.5, .5, .2), (.38, .6, .12), (.64, .42, .12), (.62, .62, .09)):
            m.ball(x, y, 0, r, "LIME", .025)
        for x, y in ((.5, .48), (.42, .6), (.6, .55)):
            m.ball(x, y, .03, .03, "ORANGE", .02)
    return m


def bus():
    m = Model()
    f = lambda p: np.where((p[:, 2] > .75) & (p[:, 2] < 1.15) & (p[:, 0] % .55 > .1), C["WATER"], np.where(p[:, 2] < .6, C["GREEN"], C["CREAM"]))
    for x in (.55, 2.5):
        m.rod((x, .05, .18), (x, 1.08, .18), .2, "INK")
    m.box(0, .1, .2, 3.1, .95, 1.15, f, "CREAM", lambda p: np.where((p[:, 2] > .75) & (p[:, 2] < 1.15) & (abs(p[:, 1] - .57) < .38), C["WATER"], np.where(p[:, 2] < .6, C["GREEN"], C["CREAM"])))
    for s in (.25, .88):
        m.ball(3.1, s, .42, .07, "LAMP")
    return m


def press(k):
    """what is on the buttons"""
    m = Model()
    if k == 0:
        pic, dep, ox, oy = rides.cuddies(.1, False, 0).scale(.33).draw()
    elif k == 1:
        pic, dep, ox, oy = stalls.STALLS[1][1](0).scale(.62).draw()
    elif k == 2:
        m.box(0, 0, 0, .6, .25, .05, "STONE"), m.box(.05, .3, 0, .6, .25, .05, "STONE"), m.box(0, .6, 0, .6, .25, .05, "ORANGE")
        m.rod((.5, .5, .1), (.78, .3, .62), .035, "PINE"), m.box(.36, .5, .05, .2, .16, .05, "STEEL")
        pic, dep, ox, oy = m.draw()
    elif k == 3:
        pic, dep, ox, oy = crowd.suit(0, False).scale(.85).draw()
        pic = pic[:21]
    elif k == 4:
        m.box(0, 0, 0, 1.1, .85, .16, "WHITE", "RED", "WHITE"), m.box(.1, .1, .17, .9, .7, .14, "WHITE", "GREEN", "WHITE"), m.box(.4, .3, .315, .4, .25, .01, "YELLOW")
        pic, dep, ox, oy = m.scale(.85).draw()
    else:                                       # the stick one is measured against
        m.box(.1, 0, 0, .25, .1, 1.05, "WHITE", right="CREAM")
        for i in range(5):
            m.line((.12, .11, .15 + .19 * i), (.22 if i % 2 else .28, .11, .15 + .19 * i), "INK", 0, .4)
        m.box(.1, .1, .72, .62, .08, .1, "RED")
        pic, dep, ox, oy = m.draw()
    return pic, None, pic.shape[1] // 2, pic.shape[0]


ICONS = dict(
    HAPPY="""
.yyyyy.
yyyyyyy
yyoyoyy
yyyyyyy
yoyyyoy
yyoooyy
.yyyyy.""", CROSS="""
r..r..r
.r...r.
..r.r..
r..r..r
..r.r..
.r...r.
r..r..r""", SICK="""
.lllll.
lllllll
lololll
lllllll
llooool
lolllll
.lllll.""", FOOD="""
.y.y.y.
.yyyyy.
.yyyyy.
wwwwwww
.wwwww.
.wwwww.
..www..""", DRINK="""
..s.s..
.s.s...
wwwwww.
wnnnww.
wwwww.w
wwwwww.
.www...""", LOO="""
.oo....
.ww....
.ww....
.wwwww.
.wbbbw.
..www..
..ww...""", TIRED="""
ooooo..
...o...
..o....
.o.....
ooooo..
....ooo
.....oo""", MONEY="""
..ggg..
.g...g.
.g.....
gggg...
.g.....
.g.....
ggggggg""", HEART="""
.rr.rr.
rrrrrrr
rrrrrrr
rrrrrrr
.rrrrr.
..rrr..
...r...""", BROKEN="""
.ss..ss
.s....s
.ss..ss
..ssss.
...ss..
...ss..
...ss..""", TALL="""
ooooooo
...b...
..bbb..
.b.b.b.
...b...
...b...
ooooooo""", RAIN="""
..rrr..
.rrwrr.
rrrwrrr
...o...
...o...
.o.o...
.ooo...""", NOTE="""
..ooooo
..o...o
..o...o
..o...o
.oo..oo
ooo.ooo
.o...o.""", LOST="""
..ooo..
.o...o.
.....o.
...oo..
...o...
.......
...o...""", IDEA="""
......s
.....ss
s...ss.
ssyss..
.sss...
sssss..
ss.s...""")
INKS = dict(o=C["INK"], r=C["RED"] + 2, y=C["YELLOW"] + 3, w=C["AQUA"] + 2, b=C["BLUE"] + 2, n=C["WOOD"] + 1, s=C["GREY"] + 2, g=C["GREEN"] + 2, l=C["LIME"] + 2)


def icon(name):
    rows = ICONS[name].strip("\n").split("\n")
    return np.array([[INKS.get(c, 0) for c in row] for row in rows], np.uint8), None, 0, 0


def bubble():
    a = np.zeros((16, 13), np.uint8)
    for y in range(13):
        for x in range(13):
            e = min(x, 12 - x) + min(y, 12 - y)
            a[y, x] = 0 if e < 2 else C["INK"] if e == 2 or x in (0, 12) or y in (0, 12) else C["WHITE"] + 4
    a[12, 5:8] = a[13, 6] = C["WHITE"] + 4
    a[12, 4] = a[12, 8] = a[13, 5] = a[13, 7] = a[14, 6] = C["INK"]
    return a, None, 6, 15


def near(a):
    pal = np.array(PAL[1:], int)
    out = np.zeros(a.shape[:2], np.uint8)
    seen = {}
    for y, x in zip(*np.nonzero(a[:, :, 3])):
        k = tuple(a[y, x, :3])
        if k not in seen:
            d = pal - np.array(k, int)
            seen[k] = 1 + int((d * d * (2, 4, 3)).sum(1).argmin())
        out[y, x] = seen[k]
    return out


def logo():
    """between two arms of the stick"""
    from wordmark import Board, mask
    col = lambda n, k: int("%02x%02x%02x" % PAL[C[n] + k], 16)
    b = Board(340, 132)
    p = b.p
    for q, c in ((0, ("INK", 0)), (2, ("CREAM", 4))):           # the stick
        p.box(col(*c), 10 + q, 1 + q, 30 - 2 * q, 129 - 2 * q)
    for i in range(15):
        p.box(col("INK", 0), 12, 10 + i * 8, 14 if i % 2 else 9, 2)
    w = Board(290, 132)
    w.word(mask("MUST BE THIS", "sans", 23, 1.04, 1.4, .6), None, 3, col("CREAM", 5), col("INK", 0), 2, 4, col("RED", 2))
    w.word(mask("TALL", "sans", 62, 1.06, 2.4, 1.2), None, 53, col("YELLOW", 4), col("INK", 0), 3, 6, col("RED", 2))
    on = w.p.a[:, :, 3] > 0
    p.a[:, 46:336][on] = w.p.a[on]
    for q, c in ((0, ("INK", 0)), (2, ("RED", 3))):             # and its arm, which whoever it is just fits under
        p.box(col(*c), 4 + q, 39 + q, 330 - 2 * q, 13 - 2 * q)
    p.box(col("RED", 4), 7, 42, 324, 2), p.box(col("CREAM", 5), 21, 43, 5, 5)
    return near(p.a), None, 170, 0


def job(j):
    what, a = j[0], j[1:]
    flat = False
    if what == "none": return None
    if what == "tile": return tile(*a)
    if what == "icon": return icon(a[0])
    if what == "bubble": return bubble()
    if what == "press": return press(a[0])
    if what == "logo": return logo()
    if what == "owner":
        from wordmark import owner
        g = near(owner("\xa9 1992 Indigo Computers", 0xffffff, 0x14101c).a)
        return g, None, g.shape[1] // 2, 0
    if what == "crowd":
        pic, dep, ox, oy = crowd.someone(*a)
        return pic, None, ox, oy
    if what == "ride":
        n, f, full = a
        r = rides.RIDES[n]
        m = r[1](f / r[4], full, f)
    elif what == "stall": m = stalls.STALLS[a[0]][1](a[1])
    elif what == "goose": m, flat = folk.goose(*a).scale(.85), True
    elif what == "cat": m, flat = folk.cat(*a).scale(.85), True
    elif what == "held": m, flat = crowd.held(a[0]), True
    elif what == "gull": m, flat = crowd.gull(a[0]), True
    elif what == "car": m = stalls.car(*a).scale(.8)
    elif what == "fence": m = fence(a[0])
    elif what == "litter": m = litter(a[0])
    elif what == "decor": m = [lambda: things.tree(0), lambda: things.tree(1), lambda: things.bush(0), lambda: things.bush(1), lambda: things.bush(2), stalls.rock, bus, station, front, stalls.booth, stalls.height_hand][a[0]]()
    elif what == "shore": m = shore(0)
    pic, dep, ox, oy = m.draw(ink=what not in ("shore",))
    return pic, None if flat else dep, ox, oy


def jobs():
    L, at = [], {}
    def group(name, js):
        at[name] = len(L)
        L.extend(js)
    group("CROWD", [("crowd", w, k, b) if not (w > 3 and (k > 15 or 9 < k < 12)) else ("none",) for w in range(8) for b in (0, 1) for k in range(crowd.SHAPE)])
    group("GOOSE", [("goose", f, h, b) for b in (0, 1) for h in (0, 1) for f in range(4)])
    group("CAT", [("cat", f, p, b) for b in (0, 1) for p, n in (("walk", 6), ("sleep", 2)) for f in range(n)])
    group("HELD", [("held", k) for k in range(12)])
    group("GULL", [("gull", k) for k in range(4)])
    for i, r in enumerate(rides.RIDES):
        group("R_" + r[0], [("ride", i, 0, False)] + [("ride", i, f, True) for f in range(r[4])])
    group("STALL", [("stall", i, f) for i in range(len(stalls.STALLS)) for f in (0, 1)])
    group("CAR", [("car", k, y / 16, p / 16, 3 * f) for k in range(3) for f in (0, 1) for y in range(16) for p in (-2, -1, 0, 1, 2)])
    group("LOOPER", [("car", k, y / 4, p / 16, 3 * f) for k in range(3) for f in (0, 1) for y in range(4) for p in range(16)])
    group("TILE", [("tile", k, v) for k in range(7) for v in range(4)])
    group("FENCE", [("fence", k) for k in range(2)])
    group("LITTER", [("litter", k) for k in range(4)])
    group("DECOR", [("decor", k) for k in range(11)])
    group("PRESS", [("press", k) for k in range(6)])
    group("LOGO", [("logo",)])
    group("OWNER", [("owner",)])
    group("BUBBLE", [("bubble",)])
    group("ICON", [("none",)] + [("icon", k) for k in ICONS])
    return L, at


def main():
    L, at = jobs()
    with Pool(3) as p:
        pics = p.map(job, L, 8)
    from pen import font
    at["FONT"] = len(pics)
    letters = font(True)
    for g in letters:
        a = (g[:, :, 3] > 0).astype(np.uint8)
        if len(pics) - at["FONT"] == ord(",") - 32:
            a = (letters[ord(";") - 32][:, :, 3] > 0).astype(np.uint8)
            a[:7] = 0
        if len(pics) - at["FONT"] == 64:        # ` is a pound sign here
            a = np.zeros((14, 7), np.uint8)
            for y, row in enumerate(("..###.", ".##.##", ".##...", "#####.", "#####.", ".##...", ".##...", "######", "######")):
                for x, c in enumerate(row):
                    a[1 + y, x] = c == "#"
        pics.append((a, None, 0, 0))
    head, body, start = b"", [], 4 + 4 * len(pics)
    size = 0
    for p in pics:
        if p is None:
            head += struct.pack(">I", 0)
            continue
        pic, dep, ox, oy = p
        head += struct.pack(">I", start + size)
        b = struct.pack(">HHhhH", pic.shape[1], pic.shape[0], ox, oy, dep is not None) + pic.tobytes() + (dep.tobytes() if dep is not None else b"")
        b += b"\0" * (-len(b) % 2)
        body.append(b)
        size += len(b)
    data = struct.pack(">I", len(pics)) + head + b"".join(body)
    z = zlib.compress(data, 9)
    open(os.path.join(HERE, "pics.bin"), "wb").write(z)
    with open(os.path.join(HERE, "..", "..", "apps", "tall", "pics.gen.h"), "w") as f:
        f.write("/* made by art/tall/pics.py */\nenum { " + ", ".join("P_%s = %d" % i for i in at.items()) + ", P_COUNT = %d, P_BYTES = %d, P_SHAPE = %d };\n" % (len(pics), len(data), crowd.SHAPE))
        f.write("enum { " + ", ".join("K_%s = %d" % i for i in C.items()) + ", K_COUNT = %d };\n" % len(PAL))
        f.write("static const uint32_t pal_rgb[K_COUNT] = {" + ", ".join("0x%02x%02x%02x" % c for c in PAL) + "};\n")
        f.write("static const uint8_t ride_frames[] = { 0, " + ", ".join(str(r[4]) for r in rides.RIDES) + " };\n")
        f.write("static const uint16_t ride_pic[] = { 0, " + ", ".join("P_R_" + r[0] for r in rides.RIDES) + " };\n")
    print(len(pics), "pictures,", len(data), "bytes,", len(z), "packed")


if __name__ == "__main__":
    main()
