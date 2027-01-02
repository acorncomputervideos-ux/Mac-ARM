"""The rides of Must Be This Tall. Each stands on w by d squares with its
back corner at 0, 0; u goes from 0 to 1 once round, full: with people on."""
import math
import paint
from kit import Model, V, C, rx, ry, rz
import numpy as np

TAU = math.tau
SHIRTS = ["RED", "BLUE", "YELLOW", "GREEN", "PURPLE", "ORANGE", "AQUA", "PINK", "WHITE", "LIME"]
HAIRS = ["HAIR", "BLOND", "GINGER", "INK", "HAIR", "WOOD"]
SKINS = ["SKIN1", "SKIN2", "SKIN1", "SKIN3", "SKIN1", "SKIN1"]


def sin(u): return math.sin(u * TAU)
def cos(u): return math.cos(u * TAU)


def rider(m, x, y, z, i, up=False, k=1., lean=0., look=0.):
    """somebody, from the waist; their seat at z. look: the way they face, 0 is +x"""
    s, h, f = SHIRTS[i * 7 % 10], HAIRS[i * 5 % 6], SKINS[i * 3 % 6]
    c, q = cos(look), sin(look)
    lx, ly = c * lean, q * lean
    m.rod((x, y, z + .05 * k), (x + lx * .2, y + ly * .2, z + .24 * k), .11 * k, s, .1 * k)
    hx, hy, hz = x + lx * .3, y + ly * .3, z + .46 * k
    m.ball(hx, hy, hz, .14 * k, f), m.ball(hx - .04 * c * k, hy - .04 * q * k, hz + .04 * k, .145 * k, h)
    for e in (1, -1):
        a, b = x - q * .12 * e * k + lx * .15, y + c * .12 * e * k + ly * .15
        if up:
            m.rod((a, b, z + .24 * k), (a - q * .07 * e * k, b + c * .07 * e * k, z + .62 * k), .04 * k, s), m.ball(a - q * .07 * e * k, b + c * .07 * e * k, z + .66 * k, .045 * k, f)
        else:
            m.rod((a, b, z + .22 * k), (a + c * .16 * k, b + q * .16 * k, z + .12 * k), .04 * k, s)
    m.dot(hx + c * .14 * k - q * .05 * k, hy + q * .14 * k + c * .05 * k, hz + .01, "INK", 0, .2), m.dot(hx + c * .14 * k + q * .05 * k, hy + q * .14 * k - c * .05 * k, hz + .01, "INK", 0, .2)


def stage(m, w, d, a="CREAM", b="RED", h=.12):
    """a deck, with a striped skirt"""
    def stripes(p):
        return np.where(np.floor((p[:, 0] - p[:, 1]) / .25) % 2 > 0, C[a], C[b])
    return m.box(.08, .08, 0, w - .16, d - .16, h, stripes, "PINE", stripes)


def round_stage(m, x, y, r, a="CREAM", b="RED", h=.14, top="PINE"):
    def stripes(p):
        t = np.arctan2(p[:, 1] - y, p[:, 0] - x)
        return np.where(np.floor(t / TAU * 24) % 2 > 0, C[a], C[b])
    return m.drum(x, y, 0, r, h, stripes, top)


def bulbs(m, pts, t, c="LAMP"):
    for i, p in enumerate(pts):
        m.dot(*p, c, 5 if (i + t) % 3 else 1, .4)


def ring(x, y, z, r, n, u=0.):
    return [(x + r * cos(i / n + u), y + r * sin(i / n + u), z) for i in range(n)]


def cone(m, x, y, z, r, h, a, b, n=12, u=0., eave=0.):
    def stripes(p):
        t = np.arctan2(p[:, 1] - y, p[:, 0] - x) / TAU - u
        return np.where(np.floor(t * n) % 2 > 0, C[a], C[b])
    if eave:
        m.drum(x, y, z - eave, r, eave, stripes)
    return m.drum(x, y, z, r, h, stripes, None, .04)


# ---- the gentle ones ----
def cuddies(u, full, t=0):
    """a roundabout, with donkeys"""
    m = Model()
    round_stage(m, 1.5, 1.5, 1.36)
    m.rod((1.5, 1.5, .1), (1.5, 1.5, 2.0), .22, lambda p: np.where(np.floor((p[:, 2] * 3 + np.arctan2(p[:, 1] - 1.5, p[:, 0] - 1.5) / TAU) * 2) % 2 > 0, C["YELLOW"], C["RED"]))
    for i in range(7):
        v = i / 7 - u
        x, y = 1.5 + .98 * cos(v), 1.5 + .98 * sin(v)
        z = .42 + .14 * sin(u * 3 + i * .29)
        m.rod((x, y, .1), (x, y, 1.95), .022, "YELLOW")
        fx, fy = sin(v), -cos(v)
        g = ("GREY", "WOOD", "WHITE", "GREY", "CREAM", "WOOD", "GREY")[i]
        m.rod((x - fx * .2, y - fy * .2, z), (x + fx * .18, y + fy * .18, z), .12, g)
        m.rod((x + fx * .2, y + fy * .2, z + .04), (x + fx * .31, y + fy * .31, z + .26), .07, g), m.rod((x + fx * .31, y + fy * .31, z + .27), (x + fx * .44, y + fy * .44, z + .2), .065, g)
        for e in (1, -1):
            m.rod((x + fx * .29 - fy * .05 * e, y + fy * .29 + fx * .05 * e, z + .33), (x + fx * .25 - fy * .09 * e, y + fy * .25 + fx * .09 * e, z + .5), .03, g)
            for o in (.16, -.18):
                m.rod((x + fx * o - fy * .06 * e, y + fy * o + fx * .06 * e, z - .06), (x + fx * (o + .07 * e) - fy * .06 * e, y + fy * (o + .07 * e) + fx * .06 * e, z - .27), .03, g)
        m.ball(x, y, z + .1, .1, ("RED", "BLUE", "GREEN")[i % 3], .05)
        if full and i != 4:
            rider(m, x, y, z + .12, i + 2, k=.85, look=math.atan2(fy, fx) / TAU)
    cone(m, 1.5, 1.5, 2.02, 1.42, .62, "RED", "CREAM", 16, -u, .14)
    m.ball(1.5, 1.5, 2.72, .1, "YELLOW")
    bulbs(m, ring(1.5, 1.5, 1.95, 1.43, 24, -u), t)
    return m


def cosies(u, full, t=0):
    """teapots, in their cosies, going round each other"""
    m = Model()
    round_stage(m, 1.5, 1.5, 1.38, "AQUA", "CREAM", .12, lambda p: np.where((np.hypot(p[:, 0] - 1.5, p[:, 1] - 1.5) * 3.3).astype(int) % 2 > 0, C["AQUA"], C["CREAM"]))
    for i in range(5):
        v = i / 5 + u
        x, y, s = 1.5 + .85 * cos(v), 1.5 + .85 * sin(v), i * .2 - u * 3
        c = ("PINK", "BLUE", "YELLOW", "GREEN", "PURPLE")[i]
        wool = lambda p, c=c, z0=.12: np.where(np.floor((p[:, 2] - z0) / .11) % 2 > 0, C[c], C["WHITE"])
        m.drum(x, y, .12, .33, .36, wool, "INK", .38)
        m.rod((x + .33 * cos(s), y + .33 * sin(s), .24), (x + .56 * cos(s), y + .56 * sin(s), .46), .055, "WHITE", .04)
        a, b = (x - .36 * cos(s), y - .36 * sin(s)), (x - .54 * cos(s), y - .54 * sin(s))
        m.rod((*a, .22), (*b, .28), .035, "WHITE"), m.rod((*b, .28), (*b, .42), .035, "WHITE"), m.rod((*b, .42), (*a, .46), .035, "WHITE")
        if full:
            for e in (0, .5):
                rider(m, x + .17 * cos(s + e), y + .17 * sin(s + e), .34, i * 2 + int(e * 2), k=.85, look=s + e + .5, up=i == 1)
    m.drum(1.5, 1.5, .12, .24, .3, "CREAM", r1=.3), m.ball(1.5, 1.5, .5, .3, "RED", .2), m.ball(1.5, 1.5, .74, .07, "YELLOW")
    bulbs(m, ring(1.5, 1.5, .1, 1.4, 22), t)
    return m


def slidey(u, full, t=0):
    """a tower with a slide round it"""
    m = Model()
    m.drum(1, 1, 0, .62, 2.5, lambda p: np.where(np.floor(np.arctan2(p[:, 1] - 1, p[:, 0] - 1) / TAU * 14) % 2 > 0, C["YELLOW"], C["RED"]), r1=.4)
    for i in range(150):
        q = i / 149
        a, z = .13 + 1.75 * q, 2.2 - 2.1 * q
        r = .5 + .28 * q
        x, y = 1 + (r + .05) * cos(a), 1 + (r + .05) * sin(a)
        m.ball(x, y, z, .13, "BLUE", .035), m.ball(1 + (r + .2) * cos(a), 1 + (r + .2) * sin(a), z + .07, .045, "CREAM")
    m.drum(1, 1, 2.5, .46, .1, "CREAM"), cone(m, 1, 1, 2.9, .5, .5, "RED", "CREAM", 10)
    for i in range(6):
        m.rod((1 + .4 * cos(i / 6), 1 + .4 * sin(i / 6), 2.6), (1 + .4 * cos(i / 6), 1 + .4 * sin(i / 6), 2.95), .03, "WHITE")
    m.ball(1, 1, 3.44, .07, "YELLOW"), m.box(.8, 1.5, 0, .4, .1, .6, "INK")
    if full:
        for i in range(4):
            q = (u + i / 4) % 1
            a, z, r = .13 + 1.75 * q, 2.25 - 2.1 * q, .55 + .28 * q
            rider(m, 1 + r * cos(a), 1 + r * sin(a), z, i + 3, True, .8, look=a + .27)
    bulbs(m, ring(1, 1, 2.9, .52, 12), t)
    return m


def wheel(u, full, t=0):
    """the big wheel: across x, on 4 by 2"""
    m = Model()
    stage(m, 4, 2, "CREAM", "BLUE")
    cx, cy, cz, r = 2, 1, 2.15, 1.62
    for y in (.5, 1.5):
        for x in (.9, 3.1):
            m.rod((x, y, .1), (cx, y, cz), .075, "WHITE")
    for i in range(10):
        v = i / 10 + u
        a, b = (cx + r * cos(v), cz + r * sin(v)), (cx + r * cos(v + .1), cz + r * sin(v + .1))
        for y in (.72, 1.28):
            m.rod((a[0], y, a[1]), (b[0], y, b[1]), .045, "RED"), m.rod((cx, y, cz), (a[0], y, a[1]), .022, "WHITE")
        m.rod((a[0], .72, a[1]), (a[0], 1.28, a[1]), .03, "STEEL")
        c = SHIRTS[i % 7]
        z = a[1] - .42
        m.box(a[0] - .22, .8, z, .44, .4, .2, c), m.rod((a[0], 1, a[1]), (a[0], 1, z + .3), .02, "STEEL")
        if full and i % 5 != 2:
            rider(m, a[0], 1.0, z + .1, i, k=.72, look=.25, up=i % 4 == 1)
        cone(m, a[0], 1, a[1] - .02, .26, .13, c, "CREAM", 8)
    m.rod((cx, .4, cz), (cx, 1.62, cz), .14, "YELLOW")
    bulbs(m, [(cx + r * cos(i / 30 + u), 1.34, cz + r * sin(i / 30 + u)) for i in range(30)], t), bulbs(m, [(cx + r * k / 4 * cos(i / 10 + u), 1.34, cz + r * k / 4 * sin(i / 10 + u)) for i in range(10) for k in (1, 2, 3)], t, "NEON")
    return m


# ---- the household ones ----
def washing(u, full, t=0):
    """a rotary clothes line, and people pegged to it"""
    m = Model()
    round_stage(m, 1.5, 1.5, .5, "GREEN", "CREAM", .14, "GREEN")
    m.rod((1.5, 1.5, .1), (1.5, 1.5, 2.75), .07, "STEEL")
    top = 2.5
    for i in range(4):
        v = i / 4 + u
        m.rod((1.5, 1.5, 1.9), (1.5 + 1.3 * cos(v), 1.5 + 1.3 * sin(v), top + .12), .045, "STEEL")
        for r in (.5, .9, 1.28):
            a, b = (1.5 + r * cos(v), 1.5 + r * sin(v), 1.9 + (top + .12 - 1.9) * r / 1.3), (1.5 + r * cos(v + .25), 1.5 + r * sin(v + .25), 1.9 + (top + .12 - 1.9) * r / 1.3)
            m.line(a, b, "WHITE", 5)
    for i in range(12):
        v = (i + .5) / 12 + u
        k = abs(((i % 3) + .5) / 3 - .5)
        r = 1.28 * (1 - .28 * (1 - 2 * k))
        x, y, z = 1.5 + r * cos(v), 1.5 + r * sin(v), top + .08
        out = .42 if full else .08
        ex, ey, ez = x + out * .8 * cos(v), y + out * .8 * sin(v), z - .85 + .2 * out
        if i % 3 == 1 or not full:              # a shirt or a sheet on the line
            c = ("WHITE", "PINK", "BLUE", "YELLOW")[i % 4]
            p, q = V(-sin(v), cos(v), 0) * .17, V(ex - x, ey - y, ez - z) * .75
            m.quad(V(x, y, z) - p, p * 2, q, (cos(v) * .8, sin(v) * .8, .4), c), m.quad(V(x, y, z) - p, p * 2, q, (.3, .5, .6), c)
            m.dot(x - p[0], y - p[1], z + .03, "YELLOW", 3, .4), m.dot(x + p[0], y + p[1], z + .03, "YELLOW", 3, .4)
        else:
            d = V(ex - x, ey - y, ez - z)
            n = d / np.linalg.norm(d)
            a = V(x, y, z)
            e = V(-sin(v), cos(v), 0)
            s, f = SHIRTS[i * 7 % 10], SKINS[i % 6]
            for g in (1, -1):
                m.rod(a + e * .1 * g, a + n * .24 + e * .1 * g, .035, s), m.rod(a + n * .56 + e * .05 * g, a + n * .86 + e * (.05 + .05 * sin(u * 2 + i * .3)) * g, .05, "LEGS" if i % 2 else "BLUE"), m.dot(*(a + e * .1 * g + V(0, 0, .05)), "YELLOW", 3, .4)
            m.rod(a + n * .28, a + n * .56, .1, s), m.ball(*(a + n * .16 + V(0, 0, .03)), .12, f), m.ball(*(a + n * .12 + V(0, 0, .07)), .12, HAIRS[i % 6])
    m.ball(1.5, 1.5, 2.8, .1, "RED")
    bulbs(m, ring(1.5, 1.5, .13, .5, 12), t)
    return m


def bath(u, full, t=0):
    """a bath, swinging: along x, on 4 by 2"""
    m = Model()
    stage(m, 4, 2, "AQUA", "WHITE")
    a = sin(u) * 62 * math.pi / 180
    cx, cz, L = 2, 2.45, 1.75
    b = Model()
    for s in np.linspace(-1, 1, 21):            # the tub: slices across
        e = 1 - .25 * abs(s) ** 4
        b.rod((s * .95, -.36 * e, .36), (s * .95, -.26 * e, .03), .06, "WHITE"), b.rod((s * .95, .36 * e, .36), (s * .95, .26 * e, .03), .06, "WHITE"), b.rod((s * .95, -.24 * e, .0), (s * .95, .24 * e, .0), .06, "WHITE")
    for s in (1, -1):
        for y in np.linspace(-.3, .3, 7):
            b.rod((s * .98, y, .02), (s * 1.08, y, .4), .06, "WHITE")
        for y in (.22, -.22):
            b.rod((s * .7, y, -.02), (s * .78, y, -.14), .06, "YELLOW")
        b.rod((-.96 * s, .36, .4), (.96 * s, .36, .4), .05, "CREAM"), b.rod((-.96 * s, -.36, .4), (.96 * s, -.36, .4), .05, "CREAM")
    b.rod((1.0, .0, .4), (1.0, 0, .62), .04, "YELLOW"), b.rod((1.0, 0, .62), (.84, 0, .6), .04, "YELLOW")
    for i in range(16):                         # suds
        b.ball(-.85 + .113 * i, .2 * math.sin(i * 2.4), .36 + .03 * math.sin(i * 1.7 + u * 12), .11, "WHITE" if i % 3 else "AQUA")
    if full:
        for i in range(8):
            rider(b, -.72 + .48 * (i // 2), .17 if i % 2 else -.17, .28, i + 1, abs(sin(u)) > .5, .85, look=0 if i < 4 else .5)
    b.ball(-.2, .0, .5, .09, "YELLOW"), b.ball(-.13, 0, .6, .06, "YELLOW"), b.dot(-.05, 0, .6, "ORANGE", 3, .5)
    b.move(0, 0, -L)
    for s in (1, -1):
        b.rod((0, .44 * s, 0), (.7 * s * 1, .4 * s, -L + .4), .035, "STEEL"), b.rod((0, .44 * s, 0), (-.7 * s, .4 * s, -L + .4), .035, "STEEL")
    b.turn(ry(a)).move(cx, 1, cz)
    for y in (.34, 1.66):
        m.rod((1.0, y, .1), (cx, y, cz), .08, "BLUE"), m.rod((3.0, y, .1), (cx, y, cz), .08, "BLUE")
    m.put(b), m.rod((cx, .3, cz), (cx, 1.72, cz), .1, "YELLOW")
    bulbs(m, [(1 + k / 8, 1.76, .1 + (cz - .1) * k / 8) for k in range(8)] + [(3 - k / 8, 1.76, .1 + (cz - .1) * k / 8) for k in range(8)], t)
    return m


def toaster(u, full, t=0):
    """it pops them up"""
    m = Model()
    stage(m, 3, 2, "ORANGE", "CREAM")
    m.box(.35, .35, .12, 2.3, 1.3, .95, "STEEL", "INK", "STEEL")
    for y in (.35, .88, 1.41):
        m.box(.35, y, 1.0, 2.3, .24, .1, "STEEL")
    m.box(.35, .35, 1.0, .16, 1.3, .1, "STEEL"), m.box(2.49, .35, 1.0, .16, 1.3, .1, "STEEL")
    m.box(2.66, .9, .2, .02, .14, .7, "INK")
    down = u > .62 or u < .02 or not full
    m.box(2.66, .84, .22 if down else .78, .14, .26, .1, "RED")
    m.drum(.9, 1.66, .5, .01, .01, "INK"), m.ball(.95, 1.66, .5, .13, "CREAM", .13, .04), m.line((.95, 1.72, .5), (1.0, 1.72, .58), "RED", 3)
    for i in range(3):
        m.ball(1.5 + .3 * i, 1.66, .5, .06, ("LAMP" if not down else "RED"), .06, .03)
    if full:
        for i in range(6):
            x, y = .85 + .65 * (i % 3), .74 if i < 3 else 1.27
            q = (u - .012 * (i % 3) - .02 * (i // 3)) / .6
            z = .55 + (4 * 1.75 * q * (1 - q) if 0 < q < 1 else 0)
            m.box(x - .24, y - .05, z - .05, .48, .1, .5, "ORANGE", "PINE", "PINE"), rider(m, x, y + .1, z + .1, i + 4, z > 1, .85, look=.25)
        if u > .7:
            for i in range(5):
                m.dot(.8 + .35 * i, .9, 1.25 + .5 * ((u * 3 + i * .37) % 1), "GREY", 4, 1)
    bulbs(m, [(.35 + .23 * k, 1.68, .98) for k in range(11)], t)
    return m


def drum_(u, full, t=0):
    """a washing machine, with them in it: on 3 by 2"""
    m = Model()
    stage(m, 3, 2, "BLUE", "WHITE")
    m.box(.3, .3, .12, 2.4, 1.35, 2.4, "WHITE", "WHITE", "GREY")
    m.box(.38, 1.652, 2.1, 2.24, .01, .34, "GREY"), m.ball(.75, 1.66, 2.27, .11, "STEEL", .11, .05), m.ball(1.1, 1.66, 2.27, .08, "STEEL", .08, .05), m.box(1.4, 1.663, 2.17, .5, .01, .2, "INK"), m.box(2.05, 1.663, 2.17, .45, .01, .2, "BLUE")
    for i in range(3):
        m.dot(1.5 + .12 * i, 1.7, 2.27, "LAMP" if (i + t) % 3 else "RED", 5, .3)
    n = 40
    for i in range(n):
        m.rod((1.5 + .88 * cos(i / n), 1.68, 1.12 + .88 * sin(i / n)), (1.5 + .88 * cos((i + 1) / n), 1.68, 1.12 + .88 * sin((i + 1) / n)), .085, "STEEL")
    k = 1500
    i = np.arange(k) + .5
    r, th = .84 * np.sqrt(i / k), math.pi * (1 + 5 ** .5) * i
    pts = np.stack([1.5 + r * np.cos(th), np.full(k, 1.60), 1.12 + r * np.sin(th)], 1)
    fill = lambda p: np.where(p[:, 2] < .78 + .05 * np.sin(p[:, 0] * 9 + u * TAU * 2), C["WATER"] + 0, C["DARK"])
    m.add(np.repeat(pts, 6, 0) + np.random.default_rng(1).uniform(-.012, .012, (k * 6, 3)) * (1, 0, 1), V(0, 1, 0), fill)
    for j in range(5):
        v = j / 5 - u * 2
        x, z = 1.5 + .52 * cos(v), 1.12 + .52 * sin(v)
        if full:
            f, s = SKINS[j % 6], SHIRTS[j * 3 % 10]
            o = V(cos(v), 0, sin(v))
            e = V(-sin(v), 0, cos(v))
            a = V(x, 1.72, z)
            m.rod(a, a + o * .2, .1, s), m.ball(*(a - o * .15), .12, f), m.ball(*(a - o * .2 + V(0, -.02, 0)), .12, HAIRS[j]), m.rod(a + e * .08, a + e * .25 - o * .05, .035, s), m.rod(a - e * .08, a - e * .25 - o * .05, .035, s)
        m.ball(1.5 + .3 * cos(v * 1.5), 1.7, .62 + .08 * sin(v), .09, "WHITE")
    m.box(2.38, 1.68, .95, .1, .06, .3, "CREAM")
    return m


def lift(u, full, t=0):
    """a lift that stops for nobody: on 2 by 2"""
    m = Model()
    m.box(.3, .3, 0, 1.4, 1.4, .3, "RED", "GREY", "RED")
    if not full:
        h = .35
    elif u < .5:
        h = .35 + 3.0 * (u / .5) ** .8
    elif u < .62:
        h = 3.35
    else:
        q = (u - .62) / .2
        h = max(.35, 3.35 - 3.0 * q * q) if q < 1 else .35 + .5 * abs(math.sin((q - 1) * 3 * math.pi)) * max(0, 1 - (q - 1) / .9) * .6
    for x in (.7, 1.3):
        for y in (.7, 1.3):
            m.rod((x, y, .3), (x, y, 4.3), .045, "STEEL")
    for i in range(9):
        z = .4 + .45 * i
        for a, b in (((.7, 1.3), (1.3, 1.3)), ((1.3, .7), (1.3, 1.3))):
            m.line((*a, z), (*b, z + .45), "STEEL", 3), m.line((*b, z), (*a, z + .45), "STEEL", 2)
    m.box(.6, .6, 4.3, .8, .8, .3, "RED", "RED"), m.box(.85, 1.41, 4.36, .3, .01, .18, "INK"), m.dot(1.0, 1.44, 4.45, "LAMP", 5 if t % 2 else 2, .3)
    m.box(.42, .42, h, 1.16, 1.16, .1, "YELLOW"), m.box(.55, .55, h + .1, .9, .9, .5, "WOOD", "WOOD")
    for i in range(6):
        x, y, l = ((.72 + .28 * i, 1.55, .25) if i < 3 else (1.55, .72 + .28 * (i - 3), 0))
        m.box(x - .1, y - .1, h + .1, .2, .2, .08, "RED")
        if full:
            rider(m, x, y, h + .16, i + 5, u > .6, .8, look=l)
    bulbs(m, [(1.33, 1.33, .5 + .35 * k) for k in range(11)], t, "NEON")
    return m


def haggis(u, full, t=0):
    """a bouncy one"""
    m = Model()
    q = .05 * sin(u * 2) if full else 0
    m.box(.15, .15, 0, 2.7, 2.7, .28 + q, "GREEN", lambda p: np.where(np.floor(p[:, 0] / .45) % 2 > 0, C["LIME"], C["GREEN"]), "GREEN")
    for x, y in ((.3, .3), (2.7, .3), (.3, 2.7), (2.7, 2.7)):
        m.rod((x, y, .2), (x, y, .95 - q), .17, "YELLOW"), m.ball(x, y, 1.1 - q, .17, "RED")
    for a, b in (((.3, .3), (2.7, .3)), ((.3, .3), (.3, 2.7)), ((2.7, .3), (2.7, 2.7))):
        m.rod((*a, .55), (*b, .55), .1, "ORANGE")
    hairy = lambda p: np.where(np.sin(p[:, 0] * 31 + p[:, 2] * 17) * np.sin(p[:, 1] * 27 - p[:, 2] * 23) > .25, C["PINE"], C["WOOD"])
    m.ball(1.25, 1.2, 1.05 + q * 2, .82, hairy, .66 - q, .78)
    m.rod((1.25, 1.2, 1.6), (1.18, 1.1, 1.98 + q), .16, "WOOD", .05)
    for s in (1, -1):
        m.ball(1.5 + .17 * s, 1.72 - .17 * s, 1.34 + q * 2, .15, "WHITE"), m.dot(1.63 + .17 * s, 1.85 - .17 * s, 1.38 + q * 2, "INK", 0, .4), m.dot(1.66 + .17 * s, 1.82 - .17 * s, 1.38 + q * 2, "INK", 0, .4)
        m.rod((1.25 + .55 * s, 1.2 - .55 * s, .6), (1.3 + .75 * s, 1.3 - .7 * s, .3), .11, "WOOD")
    for k in range(7):
        m.dot(1.72 - .06 * k + .18, 1.5 + .06 * k + .1, .98 + .02 * abs(k - 3) + q * 2, "INK", 0, .5)
    if full:
        for i, (x, y) in enumerate(((.6, 2.3), (1.2, 2.45), (1.9, 2.3), (2.35, 1.7), (2.35, 1.0), (1.6, 2.0))):
            z = .3 + .8 * abs(sin(u + i * .17))
            e = .06
            for g in (1, -1):
                m.rod((x + e * g, y - e * g, z + .05), (x + e * g * 1.8, y - e * g * 1.8, z - .12 + .3), .05, "LEGS")
            rider(m, x, y, z + .2, i + 3, True, .85, look=.12)
    return m


def granny(u, full, t=0):
    """the haunted house is your granny's: on 4 by 3"""
    m = Model()
    brick = lambda p: np.where((np.floor(p[:, 2] / .12) + 0) % 2 > 0, C["ROOF"] if "ROOF" in C else C["RED"], C["ORANGE"])
    m.box(.2, .2, 0, 3.6, 2.2, 1.7, "GREY", "GREY", "GREY")
    for i in range(20):                         # the roof
        q = i / 19
        m.box(.1, .1 + 1.15 * q, 1.7 + 1.0 * q, 3.8, .09, .07, "PURPLE"), m.box(.1, 2.42 - 1.15 * q, 1.7 + 1.0 * q, 3.8, .09, .07, "PURPLE")
    for i in range(40):
        q = i / 39
        m.box(3.79, .2 + 1.07 * q, 1.7 + .9 * q, .01, 2.2 - 2.14 * q, .03, "GREY", right="GREY")
    m.box(.7, .8, 2.3, .4, .4, .8, "ORANGE", "INK"), m.ball(.85 + .05 * sin(u), 1.0, 3.25 + .12 * u, .1 + .04 * u, "GREY"), m.ball(.95 - .08 * sin(u + .3), 1.0, 3.5 + .12 * u, .13 + .05 * u, "GREY")
    lit = "LAMP" if (t // 2) % 5 else "INK"
    for x in (.55, 2.75):
        m.box(x, 2.402, .55, .7, .01, .75, "WHITE"), m.box(x + .06, 2.412, .61, .58, .01, .63, lit), m.box(x + .32, 2.422, .61, .05, .01, .63, "WHITE"), m.box(x - .06, 2.41, .47, .82, .1, .08, "CREAM")
        m.quad(V(x + .06, 2.43, 1.0), (.2, 0, 0), (0, 0, .24), (0, 1, 0), "PINK"), m.quad(V(x + .44, 2.43, 1.0), (.2, 0, 0), (0, 0, .24), (0, 1, 0), "PINK")
    m.box(3.801, .8, .6, .01, .7, .7, "WHITE", right="WHITE"), m.box(3.811, .86, .66, .01, .58, .58, lit, right=lit)
    # granny, at the window
    gx = 2.95 + .2 * sin(u)
    m.ball(gx, 2.46, .82, .14, "SKIN1", .14, .05), m.ball(gx, 2.45, .95, .15, "WHITE", .09, .05), m.dot(gx - .05, 2.55, .84, "INK", 0, .4), m.dot(gx + .05, 2.55, .84, "INK", 0, .4)
    m.box(1.55, 2.402, .1, .85, .01, 1.25, "INK"), m.box(1.5, 2.41, 1.3, .95, .25, .08, "CREAM"), m.box(1.5, 2.41, .0, .08, .06, 1.3, "CREAM"), m.box(2.38, 2.41, .0, .08, .06, 1.3, "CREAM")
    for x in (1.68, 2.2):
        m.line((x, 2.5, .05), (x, 2.95, .05), "STEEL", 2)
    # an armchair comes out on rails
    y = 2.15 + .5 * max(0, sin(u)) if full else 2.5
    m.box(1.68, y, .08, .56, .4, .22, "MOSS"), m.box(1.68, y, .3, .56, .1, .36, "MOSS"), m.box(1.64, y, .3, .1, .4, .14, "MOSS"), m.box(2.18, y, .3, .1, .4, .14, "MOSS")
    if full:
        rider(m, 1.96, y + .22, .3, 2, sin(u) > .3, .85, look=.25)
    for x in (.35, .95, 2.75, 3.4):
        m.ball(x, 2.62, .12, .17, "GREEN", .15), m.dot(x, 2.75, .25, "RED", 3, .5), m.dot(x + .08, 2.75, .18, "YELLOW", 4, .5)
    return m


def trolleys(u, full, t=0):
    """shopping trolleys with a mind of their own: on 4 by 4"""
    m = Model()
    m.box(.1, .1, 0, 3.8, 3.8, .12, "RED", lambda p: np.where((np.floor(p[:, 0] / .48 - .2) + np.floor(p[:, 1] / .48 - .2)) % 2 > 0, C["GREY"], C["STEEL"]), "RED")
    for a, b in (((.15, .15), (3.85, .15)), ((.15, .15), (.15, 3.85)), ((3.85, .15), (3.85, 3.85)), ((.15, 3.85), (3.85, 3.85))):
        m.rod((*a, .2), (*b, .2), .075, "INK")
    for i in range(7):
        p = i / 7
        x, y = 2 + 1.3 * sin(u + p) + .25 * sin(u * 3 + p * 5), 2 + 1.3 * cos(u * 2 + p * 1.3) * .95
        dx, dy = 1.3 * cos(u + p) + .75 * cos(u * 3 + p * 5), -2.6 * sin(u * 2 + p * 1.3)
        v = math.atan2(dy, dx) / TAU
        b = Model()
        c = SHIRTS[i]
        for s in (1, -1):
            for z in (.24, .34, .44, .54):
                b.line((-.28, .2 * s, z), (.32, .17 * s, z + .03), "STEEL", 4)
            for q in range(5):
                b.line((-.28 + .15 * q, .2 * s, .2), (-.28 + .15 * q, .2 * s, .56), "STEEL", 3)
            b.ball(.22, .14 * s, .05, .05, "INK"), b.ball(-.22, .14 * s, .05, .05, "INK")
        for z in (.24, .34, .44, .54):
            b.line((.32, -.17, z + .03), (.32, .17, z + .03), "STEEL", 4)
        b.box(-.28, -.18, .17, .58, .36, .03, "STEEL"), b.rod((-.36, -.2, .62), (-.36, .2, .62), .04, c), b.ball(.33, 0, .2, .06, c, .05, .2)
        if full:
            rider(b, -.05, 0, .2, i, i % 3 == 1, .9)
        m.put(b.turn(rz(v * TAU)).move(x, y, .12))
    for x, y in ((.2, .2), (3.8, .2), (.2, 3.8), (3.8, 3.8)):
        m.rod((x, y, .1), (x, y, 2.0), .06, "WHITE"), m.ball(x, y, 2.06, .09, "RED")
    L = [(.2 + .36 * k, .2, 1.95 - .18 * math.sin(k / 10 * math.pi)) for k in range(11)] + [(.2, .2 + .36 * k, 1.95 - .18 * math.sin(k / 10 * math.pi)) for k in range(11)]
    for a, b in zip(L[:10] + L[11:21], L[1:11] + L[12:22]):
        m.line(a, b, "INK", 1)
    bulbs(m, L, t)
    return m


def paddock(u, full, t=0):
    """the geese may be met: on 3 by 3"""
    import folk
    m = Model()
    m.box(.1, .1, 0, 2.8, 2.8, .05, "GRASS"), m.ball(1.0, 1.1, .03, .75, "WATER", .05, .6)
    for i in range(7):
        for a in ((.15 + .45 * i, .15), (.15, .15 + .45 * i), (2.85, .15 + .45 * i), (.15 + .45 * i, 2.85)):
            m.rod((*a, 0), (*a, .48), .045, "WHITE")
    for z in (.2, .38):
        for a, b in (((.15, .15), (2.85, .15)), ((.15, .15), (.15, 2.85)), ((2.85, .15), (2.85, 2.85)), ((.15, 2.85), (2.85, 2.85))):
            m.rod((*a, z), (*b, z), .03, "WHITE")
    m.box(.35, .3, .05, .7, .5, .45, "WOOD", "RED"), m.box(.6, .802, .05, .22, .01, .3, "INK")
    for i in range(4):
        v = -u + i * .07 if full else i / 4 + .1
        r = .95 if full else .8
        g = folk.goose(int(u * 16 + i) % 4, full and i == 0)
        g.turn(rz((v * TAU - math.pi / 2) - math.pi / 2)).move(1.55 + r * cos(v), 1.6 + r * sin(v), .05)
        m.put(g)
    if full:
        for i in range(3):
            v = -u - .17 - .09 * i
            x, y = 1.55 + .98 * cos(v), 1.6 + .98 * sin(v)
            b = .06 * abs(sin(u * 8 + i * .3))
            lk = v - .25
            for g in (1, -1):
                q = .15 * sin(u * 8 + i * .3) * g
                m.rod((x, y, .36 + b), (x + q * cos(lk), y + q * sin(lk), .1), .055, "LEGS")
            rider(m, x, y, .32 + b, i + 6, True, .9, .3, lk)
    return m


# name, squares, frames, can it be turned
RIDES = [("CUDDIES", cuddies, 3, 3, 14, 0), ("COSIES", cosies, 3, 3, 15, 0), ("SLIDEY", slidey, 2, 2, 12, 0), ("WHEEL", wheel, 4, 2, 10, 1), ("WASHING", washing, 3, 3, 12, 0), ("BATH", bath, 4, 2, 16, 1),
         ("TOASTER", toaster, 3, 2, 16, 1), ("DRUM", drum_, 3, 2, 10, 1), ("LIFT", lift, 2, 2, 20, 0), ("HAGGIS", haggis, 3, 3, 12, 0), ("GRANNY", granny, 4, 3, 16, 1), ("TROLLEYS", trolleys, 4, 4, 24, 0), ("PADDOCK", paddock, 3, 3, 16, 0)]
