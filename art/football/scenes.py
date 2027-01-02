"""The pictures behind Dunfermline Manager's pages (original): six small scenes
built out of spheres, boxes and turned shapes, and lit by marching rays.
scenes.py NAME OUT.png makes one; what it makes is kept beside it, because it
takes a minute or so (docs/DUNFERMLINE.md)."""
import sys
import numpy as np
from PIL import Image

W, H = 952, 616
F = np.float32


def v3(*a):
    return np.array(a, F)


def length(a):
    return np.sqrt((a * a).sum(-1))


def unit(a):
    return a / np.maximum(length(a), 1e-6)[..., None]


def sphere(p, c, r):
    return length(p - v3(*c)) - r


def box(p, c, b, r=0.0):
    q = np.abs(p - v3(*c)) - v3(*b) + r
    return length(np.maximum(q, 0)) + np.minimum(q.max(-1), 0) - r


def tube(p, a, b, r):
    a, b = v3(*a), v3(*b)
    pa, ba = p - a, b - a
    h = np.clip((pa @ ba) / (ba @ ba), 0, 1)
    return length(pa - h[..., None] * ba) - r


def ring(p, c, big, small, axis=1):
    q = p - v3(*c)
    o = [i for i in range(3) if i != axis]
    return np.hypot(np.hypot(q[..., o[0]], q[..., o[1]]) - big, q[..., axis]) - small


def turned(p, c, pts, wall=None):
    """A shape off the lathe: pts are heights and radii."""
    q = p - v3(*c)
    r, y = np.hypot(q[..., 0], q[..., 2]), q[..., 1]
    ys, rs = np.array([a for a, _ in pts], F), np.array([b for _, b in pts], F)
    d = (r - np.interp(y, ys, rs)) * 0.55
    d = np.maximum(d, np.maximum(ys[0] - y, y - ys[-1]))
    return d


def noise(p, s, seed=0):
    """Smooth noise, 0 to 1, in three directions."""
    q = p * s
    i = np.floor(q).astype(np.int64)
    f = (q - i).astype(F)
    f = f * f * (3 - 2 * f)
    out = 0
    for k in range(8):
        o = np.array([k & 1, k >> 1 & 1, k >> 2])
        n = (i + o) @ np.array([374761393, 668265263, 1274126177]) + seed * 7919
        n = (n ^ (n >> 13)) * 1103515245 & 0x7fffffff
        w = np.prod(np.where(o, f, 1 - f), -1)
        out = out + w * ((n >> 8) % 1000 / 1000)
    return out.astype(F)


def smin(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


# ---- each scene: how far off things are and what they are, and how those look ----
def ball_colour(n, c1=(.92, .92, .9), c2=(.05, .05, .06)):
    g = (1 + 5 ** .5) / 2
    five = unit(np.array([s for a in (-1, 1) for b in (-g, g) for s in ((0, a, b), (a, b, 0), (b, 0, a))], F))
    a, b = .41, .33
    t = n @ np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]], F) @ np.array([[1, 0, 0], [0, np.cos(b), np.sin(b)], [0, -np.sin(b), np.cos(b)]], F)
    d = np.sort(t @ five.T, -1)
    dark = (d[..., -1] > .935) | ((d[..., -1] - d[..., -2] < .012) & (d[..., -1] < .92))
    return np.where(dark[..., None], v3(*c2), v3(*c1))


class Cup:
    """The cup on the boardroom table, by the window."""
    eye, at, zoom = (-.5, 2.0, -5.6), (-.15, 1.5, 0), 2.35
    sun, sun_c, amb = (-.62, .6, -.5), (2.1, 1.7, 1.2), (.16, .17, .21)

    def d(s, p):
        cup = turned(p, (.35, .18, 0), [(0, .52), (.1, .52), (.16, .34), (.28, .15), (.62, .1), (.74, .17), (.82, .12), (.98, .3), (1.25, .58), (1.7, .72), (2.15, .74), (2.5, .86), (2.56, .88)])
        cup = np.maximum(cup, -turned(p, (.35, 1.4, 0), [(0, .2), (.3, .55), (.9, .66), (1.5, .84)]))
        ears = np.minimum(ring(p * v3(1, .78, 1), (1.16, 1.72 * .78, 0), .43, .06, 2), ring(p * v3(1, .78, 1), (-.46, 1.72 * .78, 0), .43, .06, 2)) * .8
        base = np.minimum(turned(p, (.35, -.25, 0), [(0, .72), (.36, .72), (.43, .6)]), 9)
        table = box(p, (0, -.45, 1), (6, .2, 3.2), .05)
        wall = 4.6 - p[..., 2]
        panel = -np.minimum(np.abs((p[..., 0] + 90) % 1.9 - .95) * 1.0, 9)
        wall = wall + np.where((np.abs(panel) > .82) | (np.abs(p[..., 1] - 1.0) > 1.9), .0, .05)
        book = np.minimum(box(p, (-2.35, -.13, .3), (.62, .1, .8), .02), box(p, (-2.28, .05, .25), (.55, .08, .72), .02))
        glass = np.minimum(turned(p, (2.35, -.25, -.1), [(0, .2), (.75, .27)]), 9)
        return [np.minimum(cup, ears), base, table, wall, book, glass]

    def look(s, k, p, n):
        wood = v3(.23, .1, .045) * (.55 + .9 * noise(p * v3(.6, 7, 7), 1.6))[..., None]
        rib = np.abs(p[..., 0] * 2.6 + p[..., 1] * 1.3 - .2)
        c = {0: np.full_like(p, .9) * v3(.9, .88, .84), 1: v3(.03, .03, .035) * np.ones_like(p), 2: wood, 3: v3(.16, .085, .05) * (.7 + .5 * noise(p * v3(8, .5, 1), 2))[..., None],
             4: np.where((p[..., 1] > -.03)[..., None], v3(.5, .08, .07), v3(.07, .16, .3)), 5: v3(.75, .42, .08) * np.ones_like(p)}[k]
        return c, {0: .82, 1: .25, 2: .2, 3: .03, 4: .04, 5: .35}[k]

    def sky(s, d):                      # the window, seen in the silver
        pane = (d[..., 0] < -.3) & (d[..., 1] > -.05) & (d[..., 1] < .75) & (d[..., 2] < .6) & (np.abs((d[..., 1] * 5) % 1 - .5) < .44) & (np.abs((d[..., 2] * 4 + 9) % 1 - .5) < .44)
        return np.where(pane[..., None], v3(2.3, 2.2, 2.0), v3(.17, .12, .09) * (1 + d[..., 1:2]))


class Net:
    """A ball in the net, under the lights."""
    eye, at, zoom = (-.5, .7, -3.6), (.35, 1.0, 0), 1.75
    sun, sun_c, amb = (.55, .75, -.55), (2.0, 2.1, 2.3), (.05, .07, .12)

    def d(s, p):
        ball = sphere(p, (.95, .62, .35), .62)
        bulge = 1.05 + .75 * np.exp(-((p[..., 0] - 1.0) ** 2 + (p[..., 1] - .8) ** 2) * .9)
        z = (p[..., 2] - bulge) * .7
        u, w = (p[..., 0] + p[..., 1] * .05) / .34, p[..., 1] / .34
        cord = np.minimum(np.abs((u % 1) - .5), np.abs((w % 1) - .5)) * .34
        net = np.hypot(cord, z) - .016
        turf = (p[..., 1] - .06 * noise(p * v3(1, 0, .6), 26) - .03 * noise(p * v3(1, 0, 1), 7)) * .7
        post = np.minimum(tube(p, (-2.3, -.5, .3), (-2.3, 9, .3), .13), tube(p, (-2.3, 0, .3), (-2.3, 0, 3), .05))
        return [ball, net * .8, turf, post]

    def look(s, k, p, n):
        if k == 0:
            mud = noise(p, 7)[..., None]
            return np.where(mud > .68, v3(.16, .1, .05), ball_colour(n)), .06
        grass = v3(.07, .24, .06) * (.45 + 1.1 * noise(p * v3(30, 1, 9), 1))[..., None]
        line = np.abs(p[..., 2] - .3) < .09
        return {1: v3(.75, .78, .82) * np.ones_like(p), 2: np.where(line[..., None], v3(.7, .72, .7), grass), 3: v3(.85, .86, .88) * np.ones_like(p)}[k], {1: 0, 2: 0, 3: .1}[k]

    def sky(s, d):
        c = v3(.012, .02, .05) * np.ones_like(d)
        for x, y in ((-.38, .33), (.5, .42)):
            for i in range(4):
                for j in range(3):
                    q = np.hypot(d[..., 0] / d[..., 2] - x - i * .034, d[..., 1] / np.abs(d[..., 2]) - y - j * .036)
                    c = c + np.where(d[..., 2] > 0, np.exp(-(q / .011) ** 2) * 3 + .0005 / (q * q + .004), 0)[..., None] * v3(.9, .95, 1)
        far = (d[..., 1] < .09 + .012 * np.floor(np.sin(d[..., 0] * 90) + 1)) & (d[..., 2] > 0)
        u, w = np.floor(d[..., 0] * 210), np.floor(d[..., 1] * 190)
        n = ((u * 73 + w * 179 + u * w) % 11) / 11
        return np.where(far[..., None], (v3(.1, .1, .13) * (.25 + n[..., None])), c)


class Boots:
    """Boots, a scarf and a ball on the bench."""
    eye, at, zoom = (.7, 1.5, -5.0), (.28, .55, .1), 2.45
    sun, sun_c, amb = (-.5, .8, -.45), (1.9, 1.65, 1.25), (.13, .15, .19)

    def boot(s, p, x, z):
        sole = box(p, (x, .12, z), (.95, .07, .28), .07)
        toe = length((p - v3(x - .52, .25, z)) / v3(.5, .25, .28)) * .25 - .25
        heel = length((p - v3(x + .52, .38, z)) / v3(.42, .42, .27)) * .27 - .27
        top = tube(p, (x + .5, .4, z), (x + .6, .82, z), .24)
        up = smin(smin(toe, heel, .25), top, .12)
        hole = tube(p, (x + .58, .8, z), (x + .66, 1.4, z), .17)
        studs = np.minimum.reduce([tube(p, (x + i, -.02, z + j), (x + i, .1, z + j), .055) for i in (-.7, -.35, .45, .78) for j in (-.15, .15)])
        return np.maximum(up, -hole), np.minimum(sole, studs)

    def d(s, p):
        a, b = s.boot(p, -.9, -.45)
        c, e = s.boot(p * v3(1, 1, 1) - v3(.35, 0, 0), -.45, .45)
        bench = np.minimum.reduce([box(p, (0, -.16, -.75 + i * .62), (6, .1, .285), .03) for i in range(4)])
        ball = sphere(p, (1.75, .66, .55), .66)
        fold = .06 * np.sin(p[..., 0] * 7) * np.cos(p[..., 2] * 3)
        scarf = np.minimum(box(p, (1.9, -.0 + 0, -.72), (.95, .07, .26), .06), box(p, (1.1, -.62, -1.12), (.27, .62, .05), .04)) + fold * .5
        wall = 2.3 - p[..., 2] - .03 * np.clip(np.minimum(np.abs((p[..., 1] * 1.55) % 1 - .5), np.abs((p[..., 0] * .78 + .5 * (np.floor(p[..., 1] * 1.55) % 2)) % 1 - .5) * 2) * -14 + 1, 0, 1) * -1
        return [np.minimum(a, c), np.minimum(b, e), bench, ball, scarf * .7, wall]

    def look(s, k, p, n):
        if k == 3:
            return ball_colour(n), .07
        bar = np.floor(np.where(p[..., 1] < -.12, p[..., 1] * 5, p[..., 0] * 5.0)) % 2
        mud = noise(p, 9)[..., None]
        return {0: np.where((mud > .6) & (p[..., 1:2] < .4), v3(.22, .14, .07), np.where((np.abs((p[..., 0:1] * 1 + p[..., 1:2] * .7) * 5 % 1 - .5) < .17) & (np.abs(p[..., 1:2] - .34) < .1), v3(.85, .85, .85), v3(.03, .03, .035))),
                1: v3(.1, .08, .06) * np.ones_like(p), 2: v3(.36, .2, .09) * (.5 + .9 * noise(p * v3(.7, 9, 12), 1.5))[..., None],
                4: np.where(bar[..., None] > 0, v3(.85, .85, .82), v3(.04, .04, .05)), 5: v3(.34, .37, .36) * (.75 + .4 * noise(p, 1.2))[..., None]}[k], {0: .14, 1: 0, 2: .06, 4: 0, 5: .04}[k]

    def sky(s, d):
        return v3(.2, .2, .22) * np.ones_like(d)


class Tunnel:
    """The way out to the pitch."""
    eye, at, zoom = (.3, 1.5, -4.2), (.02, 1.4, 0), 1.9
    sun, sun_c, amb = (.1, .55, .9), (2.4, 2.3, 2.0), (.06, .065, .08)

    def d(s, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        inside = np.maximum(np.abs(x) - 1.9, np.abs(y - 1.5) - 1.5)
        rib = .05 * (np.abs((z + 50) % 1.5 - .75) < .09)
        hall = np.maximum(-(inside + rib), z - 6)
        floor = y + .0 * x
        lamp = np.minimum.reduce([box(p, (0, 2.95, q), (.09, .05, .45), .02) for q in (-3.5, -.5, 2.5)])
        rail = np.minimum(tube(p, (-1.78, 1.05, -9), (-1.78, 1.05, 5.8), .045), tube(p, (1.78, 1.05, -9), (1.78, 1.05, 5.8), .045))
        stand = box(p, (0, 2.0 + 0, 42), (60, 4.0, 1), 0)
        men = 99
        for mx, mz, lean in ((-.75, 1.6, .05), (.1, 2.7, -.04), (.85, 3.6, .03)):
            body = tube(p, (mx, 1.02, mz), (mx + lean, 1.42, mz), .2)
            head = sphere(p, (mx + lean, 1.79, mz), .125)
            legs = np.minimum(tube(p, (mx - .1, .1, mz - .12), (mx - .09, .95, mz), .085), tube(p, (mx + .1, .1, mz + .14), (mx + .09, .95, mz), .085))
            arms = np.minimum(tube(p, (mx - .28, 1.48, mz), (mx - .34, .95, mz + .08), .06), tube(p, (mx + .3, 1.48, mz), (mx + .36, .95, mz - .08), .06))
            men = np.minimum(men, np.minimum(np.minimum(smin(body, legs, .08), head), arms))
        return [np.minimum(hall, 99) * .9, floor, lamp, rail, stand, men * .9]

    def look(s, k, p, n):
        grass = v3(.12, .42, .1) * np.where(np.floor(p[..., 2] / 3) % 2, 1, .78)[..., None]
        floor = np.where((p[..., 2] > 6.4)[..., None], grass, v3(.13, .13, .14) * (.7 + .5 * noise(p, 3))[..., None])
        n_ = noise(np.floor(p * v3(1.7, 2.4, 0)), 1.0)[..., None]
        stripe = np.floor(p[..., 0:1] * 11) % 2
        cloth = np.where(p[..., 1:2] > 1.66, v3(.12, .08, .06), np.where(p[..., 1:2] > .98, np.where(stripe > 0, v3(.8, .8, .8), v3(.02, .02, .03)), np.where(p[..., 1:2] > .62, v3(.03, .03, .04), v3(.5, .36, .28))))
        return {0: np.where((p[..., 1] < 1.0)[..., None], v3(.06, .07, .1), v3(.45, .46, .44)), 1: floor, 2: v3(9, 8.5, 7) * np.ones_like(p), 3: v3(.5, .5, .5) * np.ones_like(p), 4: v3(.55, .5, .5) * (.25 + n_), 5: cloth}[k], {0: .03, 1: .16, 3: .3, 2: 0, 4: 0, 5: 0}[k]

    def sky(s, d):
        return v3(.75, .85, 1.0) * (1.1 - .5 * np.clip(d[..., 1:2], 0, 1))


class Rain:
    """Empty terraces on a wet afternoon."""
    eye, at, zoom = (-3.2, 3.4, -6), (1.1, 1.9, 2), 1.3
    sun, sun_c, amb = (-.4, .8, -.3), (.8, .85, .95), (.3, .34, .4)

    def d(s, p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        st = np.floor(np.clip((z + 2) / .9, 0, 9))
        f = (z + 2) / .9 - st
        up = np.where(st < 9, np.hypot((1 - f) * .9, np.maximum(st * .42 + .42 - y, 0) * 0), 99)
        steps = np.minimum(y - st * .42, np.where(y < st * .42 + .42, np.maximum(up, .002), 99)) * .8
        steps = np.where(z > 6.2, np.maximum(steps, 0.02 + 0 * y), steps)
        wall = box(p, (0, 4, 8.2), (30, 4.4, .3))
        bars, cap = 99, 99
        for i, q in ((1, -1.1), (4, 1.6), (7, 4.3)):
            b = i * .42
            m = (x + 50) % 3.4 - 1.7
            posts = np.hypot(np.abs(m) - 1.05, z - q) - .05
            posts = np.maximum(posts, np.maximum(y - b - 1.02, b - .1 - y))
            rail = np.maximum(np.hypot(y - b - 1.0, z - q) - .055, np.abs(m) - 1.1)
            bars = np.minimum(bars, np.minimum(posts, rail))
        roof = box(p, (0, 7.1, 5.2), (30, .12, 3.4))
        pole = np.minimum(tube(p, (3.4, 0, 2.5), (3.4, 7.2, 2.5), .12), tube(p, (-4.6, 0, 2.5), (-4.6, 7.2, 2.5), .12))
        scarf = box(p, (1.18, 1.27, -1.1), (.19, .62, .11), .05)
        scarf = np.maximum(scarf, -box(p, (1.18, .85, -1.1), (.5, .5, .05)))
        return [steps, wall, bars * .9, roof, pole, scarf * .8]

    def look(s, k, p, n):
        wet = (n[..., 1] > .6) & (noise(p * v3(1, 0, 1), 1.3) > .5)
        edge = (n[..., 1] > .6) & ((p[..., 2] + 2) % .9 < .12)
        c = {0: np.where(edge[..., None], v3(.62, .55, .16), v3(.3, .31, .32) * (.55 + .7 * noise(p, 2.5))[..., None]), 1: v3(.22, .1, .08) * (.5 + .8 * noise(p * v3(2, 6, 1), 1))[..., None], 2: v3(.16, .2, .3) * np.ones_like(p),
             3: v3(.1, .11, .13) * np.ones_like(p), 4: v3(.2, .23, .3) * np.ones_like(p), 5: np.where((np.floor(p[..., 1:2] * 6) % 2) > 0, v3(.85, .85, .85), v3(.03, .03, .04))}[k]
        return c, np.where(wet, .45, .05) if k == 0 else .05

    def sky(s, d):
        return v3(.42, .48, .56) * (.8 + .4 * d[..., 1:2])


class Desk:
    """The manager's desk at night: the lamp, the telephone, a mug."""
    eye, at, zoom = (.2, 2.3, -5.0), (.05, .8, .2), 2.15
    sun, sun_c, amb = (-.35, .9, -.1), (1.0, .72, .38), (.05, .06, .1)
    bulb = (-1.55, 1.75, .25)

    def d(s, p):
        desk = box(p, (0, -.2, .8), (6, .2, 2.9), .03)
        shade = np.maximum(np.abs(turned(p, (-1.55, 1.55, .25), [(0, .74), (.55, .28), (.6, .26)])) - .02, -9)
        stem = np.minimum(tube(p, (-1.55, 0, .25), (-1.55, 1.9, .25), .05), turned(p, (-1.55, 0, .25), [(0, .48), (.08, .48), (.14, .1)]))
        phone = box(p, (1.55, .18, .5), (.55, .2, .48), .12)
        rest = np.minimum(tube(p, (1.0, .6, .62), (2.1, .6, .62), .1), np.minimum(sphere(p, (.98, .52, .62), .2), sphere(p, (2.12, .52, .62), .2)))
        dial = np.maximum(length(p - v3(1.55, .33, .18)) - .3, -(length(p - v3(1.55, .33, .18)) - .1))
        paper = np.minimum.reduce([box(p @ np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]], F), (x, .012 + i * .012, z), (.62, .008, .85)) for i, (a, x, z) in enumerate(((.12, .1, -.5), (-.1, -.1, -.35), (.05, .0, -.6)))])
        mug = np.maximum(turned(p, (.75, 0, 1.15), [(0, .27), (.62, .29)]), -turned(p, (.75, .1, 1.15), [(0, .22), (.8, .24)]))
        mug = np.minimum(mug, ring(p, (1.08, .32, 1.15), .15, .045, 2))
        pen = tube(p, (.35, .07, -.9), (1.0, .07, -.45), .03)
        wall = 3.6 - p[..., 2]
        frame = np.minimum.reduce([box(p, (x, 2.55, 3.55), (.62, .5, .06), .01) for x in (-.2, 1.45, 3.1)])
        return [desk, shade, stem, np.minimum(phone, rest), dial, paper, mug, pen, wall, frame]

    def look(s, k, p, n):
        # the sheet on top: a pitch, with crosses and arrows
        x, z = p[..., 0], p[..., 2]
        ink = (np.abs(np.hypot(x - .05, z + .58) - .17) < .012) | (np.abs(z + .58) < .01) | ((np.abs(x - .05) > .5) & (np.abs(x - .05) < .52)) | (np.abs(np.abs(z + .58) - .7) < .012)
        for a, b in ((-.3, -.2), (-.1, -.3), (.15, -.3), (.35, -.2), (-.2, -.75), (.1, -.9), (.3, -.75)):
            u, w = x - a, z - b
            ink = ink | ((np.abs(np.abs(u) - np.abs(w)) < .014) & (np.abs(u) < .045))
        wood = v3(.2, .09, .04) * (.55 + .9 * noise(p * v3(.5, 7, 7), 1.6))[..., None]
        photo = np.where((np.abs(p[..., 1:2] - 2.55) < .38) & (p[..., 2:3] < 3.5), v3(.3, .28, .22) * (.5 + .7 * noise(p * v3(4, 4, 1), 2))[..., None], v3(.35, .22, .08))
        return {0: wood, 1: np.where(n[..., 1:2] < 0, v3(4, 3, 1.4), v3(.05, .24, .12)), 2: v3(.6, .43, .14) * np.ones_like(p), 3: v3(.035, .035, .04) * np.ones_like(p), 4: v3(.7, .7, .66) * np.ones_like(p),
                5: np.where((ink & (p[..., 1] > .03))[..., None], v3(.1, .14, .4), v3(.85, .82, .72)), 6: np.where((np.abs(p[..., 1:2] - .32) < .1), v3(.05, .05, .06), v3(.8, .78, .74)), 7: v3(.5, .05, .05) * np.ones_like(p),
                8: v3(.15, .17, .2) * (.8 + .3 * noise(p * v3(6, .3, 1), 1))[..., None], 9: photo}[k], {0: .12, 1: .1, 2: .4, 3: .2, 4: .1, 5: 0, 6: .1, 7: .1, 8: 0, 9: .04}[k]

    def sky(s, d):
        return v3(.04, .05, .09) * np.ones_like(d)


SCENES = {"cup": Cup, "net": Net, "boots": Boots, "tunnel": Tunnel, "rain": Rain, "desk": Desk}


def march(s, o, d, far=70, n=110):
    t, alive, kind = np.full(len(d), .02, F), np.arange(len(d)), np.full(len(d), -1)
    for _ in range(n):
        if not len(alive):
            break
        e = np.stack(s.d(o[alive] + d[alive] * t[alive, None]), -1)
        m, near = e.argmin(-1), e.min(-1)
        hit = near < .0015 + .0006 * t[alive]
        kind[alive[hit]] = m[hit]
        t[alive] += np.maximum(near * .9, .001) * ~hit
        alive = alive[~hit & (t[alive] < far)]
    return t, kind


def normal(s, p):
    e, out = .002, np.zeros_like(p)
    for a in ((1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)):
        k = v3(*a)
        out += k * np.stack(s.d(p + k * e), -1).min(-1)[..., None]
    return unit(out)


def shade(s, o, d, deep=0):
    t, kind = march(s, o, d)
    p = o + d * t[:, None]
    out = np.asarray(s.sky(d), F).copy()
    hit = np.flatnonzero(kind >= 0)
    if not len(hit):
        return out
    q = p[hit]
    n = normal(s, q)
    col, shiny = np.zeros_like(q), np.zeros(len(hit), F)
    for k in np.unique(kind[hit]):
        w = kind[hit] == k
        c, r = s.look(k, q[w], n[w])
        col[w], shiny[w] = c, r
    sun = unit(v3(*s.sun))
    light = np.clip(n @ sun, 0, 1)
    dark, u = np.ones(len(hit), F), np.full(len(hit), .05, F)
    for _ in range(26):                 # soft shadows
        e = np.stack(s.d(q + n * .01 + sun * u[:, None]), -1).min(-1)
        dark = np.minimum(dark, np.clip(9 * e / u, 0, 1))
        u += np.clip(e, .03, .5)
    near = np.zeros(len(hit), F)        # and corners are darker
    for h, w in ((.06, 1.6), (.18, .8), (.45, .4)):
        near += (h - np.stack(s.d(q + n * h), -1).min(-1)) * w / h * .33
    near = np.clip(1 - near, .15, 1)
    lit = col * (light * dark)[:, None] * v3(*s.sun_c) + col * near[:, None] * v3(*s.amb) * (1.3 + .7 * n[:, 1:2])
    if hasattr(s, "bulb"):
        b = v3(*s.bulb) - q
        r = length(b)
        down = np.clip((b[:, 1] / r - .35) * 3, 0, 1) + .12
        lit += col * (np.clip((n * b).sum(-1) / r, 0, 1) * down * 5.5 / (1 + r * r))[:, None] * v3(1, .74, .4)
    half = unit(sun - d[hit])
    lit += ((np.clip((n * half).sum(-1), 0, 1) ** 60) * dark * np.minimum(shiny * 3, 1))[:, None] * v3(*s.sun_c) * .6
    m = np.flatnonzero(shiny > .05)
    if deep < 1 and len(m):
        r = d[hit][m] - 2 * (d[hit][m] * n[m]).sum(-1, keepdims=True) * n[m]
        f = shiny[m] + (1 - shiny[m]) * np.clip(1 + (d[hit][m] * n[m]).sum(-1), 0, 1) ** 5 * .6
        lit[m] = lit[m] * (1 - f[:, None]) + f[:, None] * shade(s, q[m] + n[m] * .01, unit(r), 1) * np.where(shiny[m, None] > .6, col[m], 1)
    out[hit] = lit
    return out


def picture(name):
    s = SCENES[name]()
    eye, at = v3(*s.eye), v3(*s.at)
    f = unit(at - eye)
    r = unit(np.cross(v3(0, 1, 0), f))
    u = np.cross(f, r)
    y, x = np.mgrid[0:H, 0:W].astype(F)
    d = unit(((x - W / 2) / H * 2 / s.zoom)[..., None] * r - ((y - H / 2) / H * 2 / s.zoom)[..., None] * u + f).reshape(-1, 3)
    out = np.concatenate([shade(s, np.broadcast_to(eye, c.shape), c) for c in np.array_split(d, 12)]).reshape(H, W, 3)
    if name == "rain":
        rng = np.random.default_rng(4)
        for _ in range(900):
            a, b, n = rng.integers(0, W - 12), rng.integers(0, H - 60), rng.integers(14, 52)
            for i in range(n):
                out[b + i, a - i // 7] += .07
    out = out * (1 - .45 * (((x / W - .5) ** 2 + (y / H - .5) ** 2) * 2))[..., None]
    out = np.clip(out, 0, None)
    out = np.clip(out * (2.51 * out + .03) / (out * (2.43 * out + .59) + .14), 0, 1) ** (1 / 2.2)   # as film takes it
    return Image.fromarray((out * 255).astype(np.uint8))


if __name__ == "__main__":
    picture(sys.argv[1]).save(sys.argv[2])
