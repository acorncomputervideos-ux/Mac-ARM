"""Draws all of Bedpan Alley and packs it: pics.bin, kept beside this file
because numpy is wanted to make it, and apps/bedpan/pics.gen.h, which says
where everything is.
  python3 art/bedpan/pics.py"""
import os
import struct
import sys
import zlib
from multiprocessing import Pool

os.environ["OMP_NUM_THREADS"] = "1"
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "..", "apps", "common")]
import numpy as np  # noqa: E402
import folk  # noqa: E402
import things  # noqa: E402
from kit import C, NAMES, PAL, Model, V  # noqa: E402

POSES = [(folk.STAND, 2), (folk.WALK, 8), (folk.SIT, 2), (folk.WORK, 4), (folk.HELD, 2), (folk.HAPPY, 4), (folk.LIE, 1), (folk.SWEEP, 4)]
SHAPE = sum(n for _, n in POSES)
ENAMEL = ("LINO", "FLOOR", "PINE", "MINT", "ROSE", "TILE", "STONE", "GRASS")


def tile(kind, v):
    """a square of floor, 32 by 16"""
    a, r = np.zeros((16, 32), np.uint8), np.random.RandomState(kind * 31 + v)
    for y in range(16):
        n = 2 * (y + 1) if y < 8 else 2 * (16 - y)
        for x in range(16 - n, 16 + n):
            p, q = (x + .5 - 16) / 32 + (y + .5) / 16, (y + .5) / 16 - (x + .5 - 16) / 32       # along x and along y, 0 to 1
            p, q = min(max(p, 0), .999), min(max(q, 0), .999)
            edge = p < .045 or q < .045
            if kind == 0:                       # lino: big squares
                c = C["LINO"] + (4 if v & 1 else 3) - edge * (v & 1)
            elif kind == 1:                     # small white tiles
                c = C["TILE"] + (4 if int(p * 4) + int(q * 4) & 1 else 3)
            elif kind == 2:                     # boards
                b = int(p * 4) + v * 4
                c = C["PINE"] + (3 if (b * 7 + 3) % 5 < 3 else 4) - (p * 4 % 1 < .17) - (abs(q - (b * 37 % 10) / 10) < .04)
            elif kind == 3:
                c = C["MINT"] + (4 if int(p * 2) + int(q * 2) & 1 else 3)
            elif kind == 4:                     # carpet
                c = C["ROSE"] + (3 if (x + y * 3) % 5 else 2) + ((x // 2 + y) % 6 == 0)
            elif kind == 5:
                c = (C["TILE"] + 4) if int(p * 2) + int(q * 2) & 1 else C["BLUE"] + 4
            elif kind == 6:                     # paving
                c = C["STONE"] + 3 + (r.rand() < .12) - (r.rand() < .08) - edge * 2
            else:
                c = C["GRASS"] + 2 + (r.rand() < .22) - (r.rand() < .12)
                if v == 3 and abs(p - .5) < .08 and abs(q - .5) < .08:
                    c = C[("YELLOW", "WHITE")[x & 1]] + 4
            a[y, x] = c
    return a, None, 16, 0


STYLE = [("CREAM", "MINT"), ("WHITE", "TILE"), ("CREAM", "PINE"), ("WHITE", "MINT"), ("ROSE", "PINE"), ("TILE", "BLUE"), ("YELLOW", "WOOD"), ("PURPLE", "PURPLE")]


def wall(style, high, sort):
    """along y = 0, from x = 0 to 1; sort 1: with a window, 2: with a picture, 3: low, and seen from outside"""
    a, b = STYLE[style]
    m = Model()
    T = .1
    if sort == 3:
        return m.box(0, -T, 0, 1, T, .34, "CREAM", "WHITE", "CREAM")
    dado = .62
    f = lambda p: np.where(p[:, 2] < .07, C["DARK"] + 1, np.where(p[:, 2] < dado, C[b], np.where(p[:, 2] < dado + .07, C["PINE"], C[a])))
    m.box(0, -T, 0, 1, T, high, f, "WHITE", "CREAM")
    if sort == 1:
        m.box(.2, 0, 1.0, .62, .03, .86, "WHITE"), m.quad(V(.26, .035, 1.06), (.5, 0, 0), (0, 0, .74), (0, .6, .8), lambda p: np.where(p[:, 0] + p[:, 2] * .8 % .5 < .62, C["BLUE"], C["TILE"]))
        m.box(.49, .03, 1.06, .045, .02, .74, "WHITE"), m.box(.26, .03, 1.42, .5, .02, .045, "WHITE"), m.box(.16, 0, .96, .7, .12, .05, "WHITE")
    if sort == 2:
        k = style % 3
        m.box(.28, 0, .9 if high < 1.6 else 1.15, .44, .03, .36, "WOOD")
        z = .95 if high < 1.6 else 1.2
        m.quad(V(.33, .035, z), (.34, 0, 0), (0, 0, .26), (0, 1, 0), ("BLUE", "RED", "GREEN")[k]), m.ball(.5, .04, z + .12, .09, ("YELLOW", "WHITE", "PINK")[k], .09, .02)
    return m


def door(f):
    """in the same wall; f: 0 shut to 2 open"""
    m = Model()
    h, c = 1.5, .0
    for x in (0, .9):
        m.box(x, -.1, 0, .1, .12, h, "WHITE", "WHITE")
    m.box(0, -.1, h, 1, .12, .1, "WHITE", "WHITE")
    a = (0, .7, 1.35)[f]
    for i in range(16):                          # the leaf, of upright strips, hinged at x = .1
        u = (i + .5) / 16 * .8
        x, y = .1 + u * np.cos(a), -.04 - u * np.sin(a)
        m.box(x - .03, y - .03, .02, .06, .06, h - .04, lambda p, u=u: np.where((p[:, 2] > .85) & (p[:, 2] < 1.25) & (u > .25) & (u < .6), C["TILE"], C["BLUE"]), "BLUE")
    return m


def front():
    """the two halves of the front door's arch, seen from within the grounds: two squares wide"""
    m = Model()
    for x in (-.12, 1.94):
        m.box(x, 0, 0, .18, .18, 1.9, "CREAM", "WHITE")
    return m.box(-1.2, -.04, 1.9, 4.4, .28, .62, "RED", "RED").box(-1.1, .245, 1.97, 4.2, .01, .48, "CREAM")


ICONS = dict(
    HMM="""
..ooo..
.o...o.
.....o.
...oo..
...o...
.......
...o...""", CROSS="""
r..r..r
.r...r.
..r.r..
r..r..r
..r.r..
.r...r.
r..r..r""", HAPPY="""
.yyyyy.
yyyyyyy
yyoyoyy
yyyyyyy
yoyyyoy
yyoooyy
.yyyyy.""", LOO="""
.oo....
.ww....
.ww....
.wwwww.
.wbbbw.
..www..
..ww...""", TEA="""
..s.s..
.s.s...
wwwwww.
wnnnww.
wwwww.w
wwwwww.
.www...""", ZZZ="""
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
...r...""", LOST="""
...b...
..bbb..
.b.b.b.
bbbobbb
.b.b.b.
..bbb..
...b...""", BROKEN="""
.ss..ss
.s....s
.ss..ss
..ssss.
...ss..
...ss..
...ss..""", NOTE="""
..ooooo
..o...o
..o...o
..o...o
.oo..oo
ooo.ooo
.o...o.""", IDEA="""
..yyy..
.yyyyy.
.ywyyy.
.yyyyy.
..yyy..
..sss..
..sss..""")
INKS = dict(o=C["INK"], r=C["RED"] + 2, y=C["YELLOW"] + 3, w=C["AQUA"] + 2, b=C["BLUE"] + 2, n=C["WOOD"] + 1, s=C["GREY"] + 2, g=C["GREEN"] + 2)


def icon(name):
    rows = ICONS[name].strip("\n").split("\n")
    return np.array([[INKS.get(c, 0) for c in row] for row in rows], np.uint8), None, 0, 0


def bubble():
    a = np.zeros((16, 13), np.uint8)
    for y in range(13):
        for x in range(13):
            e = min(x, 12 - x) + min(y, 12 - y)
            a[y, x] = 0 if e < 2 else C["INK"] if e == 2 or x in (0, 12) or y in (0, 12) else C["WHITE"] + 4
    a[12, 5:8] = C["WHITE"] + 4
    a[12, 4] = a[12, 8] = a[13, 5] = a[13, 7] = a[14, 6] = C["INK"]
    a[13, 6] = C["WHITE"] + 4
    return a, None, 6, 15


def litter(k):
    m = Model()
    if k == 0:
        m.ball(.4, .5, .05, .08, "WHITE", .06), m.ball(.6, .4, .03, .05, "YELLOW", .03)
    elif k == 1:
        m.ball(.4, .5, .05, .08, "WHITE", .06), m.rod((.55, .6, .05), (.7, .6, .05), .05, "RED"), m.ball(.35, .3, .03, .06, "BLUE", .03)
    else:
        m.ball(.4, .5, .05, .08, "WHITE", .06), m.rod((.55, .6, .05), (.7, .6, .05), .05, "RED"), m.ball(.35, .3, .03, .06, "BLUE", .03), m.ball(.65, .35, .04, .09, "MOSS", .04), m.rod((.2, .65, .04), (.35, .75, .04), .035, "YELLOW")
    return m


def press(k):
    """what is on the buttons"""
    from things import bands
    m = Model()
    if k == 0:
        return wall(3, 1.4, 0).put(door(0).move(.7, 0, 0)).scale(.62).draw()
    if k == 1:
        return things.plant(0, 0).scale(.95).draw()
    if k == 2:
        pic, dep, ox, oy = folk.figure(folk.NURSE, folk.STAND, 0).draw()
        return pic[:21], None, pic.shape[1] // 2, 21
    if k == 3:
        m.box(0, 0, 0, 1.1, .85, .16, "WHITE", "RED", "WHITE"), m.box(.0, .0, .16, 1.1, .85, .05, "RED"), m.box(.3, .25, .215, .5, .3, .01, "YELLOW")
        return m.put(Model().box(.1, .1, .25, .9, .7, .16, "WHITE", "GREEN", "WHITE")).draw()
    if k == 4:
        m.box(0, 0, 0, .1, 1.0, 1.05, "WOOD", "PINE", "WOOD"), m.box(.1, .1, .05, .02, .8, .85, "WHITE", "WHITE", "WHITE"), m.box(.1, .35, .9, .06, .3, .16, "STEEL")
        for i in range(4):
            m.line((.14, .2, .75 - .17 * i), (.14, .75 - .2 * (i & 1), .75 - .17 * i), "GREY", 1)
        return m.draw()
    m.box(0, 0, 0, 1.0, .7, .62, "RED", "RED"), m.rod((.2, .35, .62), (.8, .35, .62), .05, "INK")
    plain = m.draw()
    m.line((.5, .71, .32), (.5, .71, .3), "WHITE", 5)
    pic, dep, ox, oy = m.draw()
    y, x = (int(round(v.mean())) for v in np.nonzero(pic != plain[0]))     # the middle of its front
    pic = plain[0].copy()
    for b, row in enumerate((".w.w.", "wwwww", "wwwww", ".www.", "..w..")):
        for a, q in enumerate(row):
            if q == "w":
                pic[y - 2 + b, x - 2 + a] = C["WHITE"] + 5
    return pic, dep, ox, oy


def near(a):
    """colours, as the closest of ours"""
    pal = np.array(PAL[1:], int)
    out = np.zeros(a.shape[:2], np.uint8)
    for y, x in zip(*np.nonzero(a[:, :, 3])):
        d = pal - a[y, x, :3].astype(int)
        out[y, x] = 1 + int((d * d * (2, 4, 3)).sum(1).argmin())
    return out


def logo():
    from wordmark import Board, mask
    col = lambda n, k: int("%02x%02x%02x" % PAL[C[n] + k], 16)
    b = Board(330, 106)
    b.word(mask("BEDPAN", "sans", 47, 1.06, 2.2, 1.2), None, 4, col("CREAM", 5), col("INK", 0), 3, 5, col("RED", 2))
    p = b.p                                     # the second half is the name of the street
    for q, c in ((0, ("INK", 0)), (2, ("WHITE", 4)), (4, ("GREEN", 1))):
        p.box(col(*c), 84 + q, 62 + q, 162 - 2 * q, 38 - 2 * q)
    b.word(mask("ALLEY", "sans", 20, 1.25, .6, 5), None, 71, col("WHITE", 5))
    for x in (92, 237):
        p.box(col("STEEL", 4), x, 80, 2, 2)
    return near(p.a), None, 165, 0


def job(j):
    what, a = j[0], j[1:]
    if what == "tile":
        return tile(*a)
    flat = what in ("folk", "goose", "cat")
    if what == "folk":
        who, pose, f, ill, back = a
        m = folk.figure(who, pose, f, ill, back)
    elif what == "goose":
        m = folk.goose(*a)
    elif what == "cat":
        m = folk.cat(*a)
    elif what == "thing":
        n, face, t, on = a
        m = things.ALL[n](t, on) if n < 32 else (things.wilted(0, 0) if n == 32 else things.blanket())
        m = m.swap() if face else m
    elif what == "wall":
        style, high, sort, way = a
        m = wall(style, high, sort)
        m = m.swap() if way else m
    elif what == "door":
        m = door(a[0])
        m = m.swap() if a[1] else m
    elif what == "front":
        m = front()
    elif what == "litter":
        m = litter(a[0])
    elif what == "press":
        pic, dep, ox, oy = press(a[0])
        return pic, None, pic.shape[1] // 2, pic.shape[0]
    elif what == "logo":
        return logo()
    elif what == "owner":
        from wordmark import owner
        g = near(owner("\xa9 1992 Indigo Computers", 0xffffff, 0x14101c).a)
        return g, None, g.shape[1] // 2, 0
    elif what == "bubble":
        return bubble()
    elif what == "icon":
        return icon(a[0])
    elif what == "decor":
        m = [lambda: things.tree(0), lambda: things.tree(1), lambda: things.bush(0), lambda: things.bush(1), lambda: things.bush(2), things.lamp, things.ambulance][a[0]]()
    elif what == "none":
        return None
    pic, dep, ox, oy = m.draw(ink=what not in ("wall",))
    return pic, None if flat else dep, ox, oy


def jobs():
    L, at = [], {}
    def group(name, js):
        at[name] = len(L)
        L.extend(js)
    for who in (folk.MAN, folk.WOMAN):          # patients: the well one is the last
        group(("MAN", "WOMAN")[who], [("folk", who, p, f, i, b) if not (p in (folk.WORK, folk.HELD, folk.SWEEP) or (p == folk.HAPPY and i < 18)) else ("none",) for i in range(19) for b in (0, 1) for p, n in POSES for f in range(n)])
    group("STAFF", [("folk", w, p, f, 18, b) if p != folk.LIE and (p != folk.SWEEP or w == folk.PORTER) else ("none",) for w in (folk.DOCTOR, folk.NURSE, folk.PORTER, folk.CLERK, folk.GUEST) for b in (0, 1) for p, n in POSES for f in range(n)])
    group("GOOSE", [("goose", f, h, b) for b in (0, 1) for h in (0, 1) for f in range(4)])
    group("CAT", [("cat", f, p, b) for b in (0, 1) for p, n in (("walk", 6), ("sleep", 2)) for f in range(n)])
    group("THING", [("thing", n, face, t, on) if n and (on + t == 0 or things.ALL[n] in things.MOVES) else ("none",) for n in range(32) for face in (0, 1) for on, t in ((0, 0), (1, 0), (1, 1), (1, 2), (1, 3))])
    group("WILTED", [("thing", 32, 0, 0, 0)])
    group("BLANKET", [("thing", 33, face, 0, 0) for face in (0, 1)])
    group("TILE", [("tile", k, v) for k in range(8) for v in range(4)])
    group("WALL", [("wall", s, h, k, w) for s in range(8) for h in (2.2, 1.4) for k in range(3) for w in (0, 1)])
    group("LOW", [("wall", 0, 0, 3, w) for w in (0, 1)])
    group("DOOR", [("door", f, w) for w in (0, 1) for f in range(3)])
    group("FRONT", [("front",)])
    group("LITTER", [("litter", k) for k in range(3)])
    group("DECOR", [("decor", k) for k in range(7)])
    group("PRESS", [("press", k) for k in range(6)])
    group("LOGO", [("logo",)])
    group("OWNER", [("owner",)])
    group("BUBBLE", [("bubble",)])
    group("ICON", [("none",)] + [("icon", k) for k in ICONS])
    return L, at


def main():
    L, at = jobs()
    with Pool(3) as p:
        pics = p.map(job, L, 24)
    from pen import font
    at["FONT"] = len(pics)
    letters = font(True)
    for g in letters:
        a = (g[:, :, 3] > 0).astype(np.uint8)
        if len(pics) - at["FONT"] == ord(",") - 32:     # the tail of the semicolon is the neater
            a = (letters[ord(";") - 32][:, :, 3] > 0).astype(np.uint8)
            a[:7] = 0
        if len(pics) - at["FONT"] == 64:        # ` is a pound sign here
            a = np.zeros((14, 7), np.uint8)
            for y, row in enumerate(("..###.", ".##.##", ".##...", "#####.", "#####.", ".##...", ".##...", "######", "######")):
                for x, c in enumerate(row):
                    a[1 + y, x] = c == "#"
        pics.append((a, None, 0, 0))
    head, body, start = b"", b"", 4 + 4 * len(pics)
    for p in pics:
        if p is None:
            head += struct.pack(">I", 0)
            continue
        pic, dep, ox, oy = p
        head += struct.pack(">I", start + len(body))
        body += struct.pack(">HHhhH", pic.shape[1], pic.shape[0], ox, oy, dep is not None) + pic.tobytes() + (dep.tobytes() if dep is not None else b"")
        body += b"\0" * (-len(body) % 2)
    data = struct.pack(">I", len(pics)) + head + body
    z = zlib.compress(data, 9)
    open(os.path.join(HERE, "pics.bin"), "wb").write(z)
    with open(os.path.join(HERE, "..", "..", "apps", "bedpan", "pics.gen.h"), "w") as f:
        f.write("/* made by art/bedpan/pics.py */\nenum { " + ", ".join("P_%s = %d" % i for i in at.items()) + ", P_COUNT = %d, P_BYTES = %d, P_SHAPE = %d };\n" % (len(pics), len(data), SHAPE))
        f.write("enum { " + ", ".join("K_%s = %d" % i for i in C.items()) + ", K_COUNT = %d };\n" % len(PAL))
        f.write("static const uint32_t pal_rgb[K_COUNT] = {" + ", ".join("0x%02x%02x%02x" % c for c in PAL) + "};\n")
    print(len(pics), "pictures,", len(data), "bytes,", len(z), "packed")


if __name__ == "__main__":
    main()
