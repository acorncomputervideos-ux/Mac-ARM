"""The rooms of Bedpan Alley: everything that stands in them. A thing has its
back to y = 0 and takes w squares along x and d along y; t: how far through
its turn a machine is (0 to 3), on: whether it is at work."""
import math
from kit import Model, V, C
import numpy as np


def check(a, b, n=.25):
    return lambda p: np.where((np.floor(p[:, 0] / n + 1e-6) + np.floor(p[:, 1] / n + 1e-6) + np.floor(p[:, 2] / n + 1e-6)) % 2 > 0, C[a], C[b])


def bands(a, b, axis, n, duty=.5):
    return lambda p: np.where((p[:, axis] / n) % 1 < duty, C[a], C[b])


def legs(m, x, y, w, d, h, r=.035, c="STEEL"):
    for i in (x + .06, x + w - .06):
        for j in (y + .06, y + d - .06):
            m.rod((i, j, 0), (i, j, h), r, c)


def stool(m, x, y, c="RED"):
    m.drum(x, y, 0, .12, .04, "STEEL"), m.rod((x, y, 0), (x, y, .3), .03, "STEEL"), m.drum(x, y, .3, .15, .07, c)


def desk(t, on):
    """the front desk: whoever works there sits behind it, at y 0 to 1"""
    m = Model()
    m.box(.06, 1.25, 0, 1.88, .5, .62, bands("WOOD", "PINE", 0, .47, .9), "PINE", "WOOD"), m.box(0, 1.2, .62, 2, .6, .06, "CREAM", right="PINE")
    m.box(.75, 1.752, .2, .5, .01, .3, "WHITE"), m.ball(.94, 1.77, .39, .075, "RED", .075, .01), m.ball(1.06, 1.77, .39, .075, "RED", .075, .01), m.rod((1, 1.77, .38), (1, 1.77, .28), .07, "RED", .01)
    m.box(.2, 1.35, .68, .36, .24, .24, "CREAM", right="DARK"), m.box(.16, 1.62, .68, .42, .12, .03, "GREY")
    m.ball(1.25, 1.45, .7, .07, "YELLOW", .06), m.dot(1.25, 1.45, .79, "YELLOW", 5)
    for i in range(3):
        m.box(1.55, 1.35, .68 + i * .035, .28, .2, .035, ("WHITE", "CREAM", "WHITE")[i])
    stool(m, .5, .55, "PURPLE")
    return m


def look(t, on):
    m = Model()
    m.box(.06, 1.2, 0, .5, .55, .6, "WOOD", "PINE"), m.box(1.44, 1.2, 0, .5, .55, .6, "WOOD", "PINE"), m.box(0, 1.12, .6, 2, .68, .06, "PINE", right="WOOD")
    m.rod((1.7, 1.3, .66), (1.7, 1.3, .95), .03, "STEEL"), m.rod((1.7, 1.3, .95), (1.5, 1.4, 1.02), .03, "STEEL"), m.drum(1.47, 1.42, .9, .13, .12, "GREEN", r1=.06)
    m.box(.3, 1.35, .66, .36, .28, .02, "WHITE"), m.box(.8, 1.3, .66, .22, .16, .1, "RED", "RED"), m.dot(.9, 1.35, .85, "WHITE", 5)
    stool(m, .5, .55, "MOSS")
    return m


def couch(t, on):
    m = Model()
    legs(m, .1, .2, 1.8, .6, .4), m.box(.06, .16, .38, 1.88, .68, .1, "MINT", right="MINT"), m.box(.08, .18, .48, .42, .64, .09, "WHITE")
    m.box(1.0, .15, .482, .5, .7, .012, "TILE", right="TILE")
    m.rod((1.85, .12, 0), (1.85, .12, 1.3), .025, "STEEL"), m.ball(1.85, .18, 1.3, .1, "YELLOW" if on else "CREAM")
    return m


def xray(t, on):
    m = Model()
    m.box(.05, .05, 0, .8, .2, 1.62, "STEEL", "STEEL", "DARK"), m.box(.13, .255, .7, .64, .02, .8, "INK")
    if on:                                       # bones
        g = ("AQUA", "TILE")[t & 1]
        m.ball(.45, .29, 1.32, .1, g, .11, .02), m.rod((.45, .29, 1.2), (.45, .29, .82), .022, g)
        for z in (1.1, 1.0, .9):
            m.rod((.3, .29, z), (.6, .29, z), .018, g)
    m.box(1.1, .1, 0, .8, .55, .8, "DARK", "STEEL")
    for s in (0, 1):                             # a great pair of specs on a stalk
        m.drum(1.28 + s * .42, .42, .9, .19, .03, "RED"), m.drum(1.28 + s * .42, .42, .935, .14, .01, bands("WHITE", "RED", 0, .09) if not on or t & 1 else "YELLOW")
    m.rod((1.44, .42, .92), (1.54, .42, .92), .03, "RED"), m.dot(1.2, .655, .5, "GREEN", 4), m.dot(1.35, .655, .5, "RED", 3 + (t & 1) * 2 * on)
    return m


def ear(t, on):
    """a gramophone horn as big as a door"""
    m = Model()
    m.box(.25, .1, 0, 1.5, .7, .6, "WOOD", "PINE"), m.box(.2, .05, .6, 1.6, .8, .06, "PINE")
    w = .03 * math.sin(t * math.pi / 2) * on
    a, b = V(1.35, .35, .75), V(.55, .55, 1.35)
    for i in range(14):
        k = i / 13
        m.rod(a + (b - a) * k + V(0, 0, .12 * math.sin(k * 3)), a + (b - a) * min(k + .08, 1) + V(0, 0, .12 * math.sin(k * 3)), .07 + (.42 + w) * k ** 2.2, "YELLOW" if i % 4 else "ORANGE")
    c = b + V(-.04, .3, .02)
    for i in range(18):                          # the mouth of it
        q = i * math.pi / 9
        m.rod(c + V(.5 * math.cos(q), .02, .5 * math.sin(q)), c + V(.5 * math.cos(q + .36), .02, .5 * math.sin(q + .36)), .05 + w / 2, "YELLOW")
    m.ball(*(c + V(0, .05, 0)), .46, "ORANGE", .46, .14), m.ball(*(c + V(.03, .2, 0)), .3, "WOOD", .3, .04), m.ball(*(c + V(.05, .24, 0)), .15, "INK", .15, .03)
    m.drum(1.35, .4, .66, .2, .05, "INK"), m.dot(.5, .805, .35, "GREEN", 4), m.dot(.65, .805, .35, "YELLOW", 4)
    for i in range(3):
        m.ball(1.0 + i * .18, .8, .35, .05, "CREAM", .05, .03)
    return m


def counter(t, on):
    m = Model()
    m.box(.05, 1.25, 0, 1.9, .5, .62, bands("MINT", "WHITE", 0, .32), "WHITE", "MINT"), m.box(0, 1.2, .62, 2, .6, .05, "WHITE")
    for i, c in enumerate(("GREEN", "RED", "PURPLE", "BLUE", "ORANGE", "PINK")):
        x = .2 + i * .27
        m.drum(x, 1.42 + .1 * (i & 1), .67, .075, .15, c), m.drum(x, 1.42 + .1 * (i & 1), .82, .03, .07, "TILE")
    m.box(.1, .04, 0, 1.8, .22, 1.35, "PINE", "WOOD")       # shelves behind
    for r in range(3):
        m.box(.16, .2, .28 + r * .36, 1.68, .08, .28, "WOOD")
        for i in range(7):
            m.drum(.26 + i * .24, .3, .28 + r * .36, .07, .13 + .05 * ((i + r) % 3), ("RED", "GREEN", "BLUE", "YELLOW", "PURPLE", "AQUA", "PINK")[(i * 3 + r) % 7])
    return m


def bed(t, on):
    m = Model()
    for y in (.06, 1.9):
        m.rod((.12, y, 0), (.12, y, .8 - .25 * (y > 1)), .03, "STEEL"), m.rod((.88, y, 0), (.88, y, .8 - .25 * (y > 1)), .03, "STEEL"), m.rod((.12, y, .78 - .25 * (y > 1)), (.88, y, .78 - .25 * (y > 1)), .03, "STEEL")
    m.box(.08, .08, .3, .84, 1.8, .14, "WHITE"), m.box(.16, .14, .44, .68, .38, .1, "WHITE")
    m.box(.06, .8, .4, .88, 1.08, .07, bands("BLUE", "AQUA", 1, .36), bands("BLUE", "AQUA", 1, .36), "BLUE")
    return m


def blanket():
    """laid over whoever is in the bed"""
    m = Model()
    f = bands("BLUE", "AQUA", 1, .36)
    for i in range(22):
        y = .78 + i * .052
        m.ball(.5, y, .5, .36, f, .16 - .03 * abs(i - 12) / 12, .05)
    return m


def table(t, on):
    m = Model()
    m.drum(1, .5, 0, .22, .1, "DARK"), m.rod((1, .5, 0), (1, .5, .5), .09, "STEEL"), m.box(.06, .16, .5, 1.88, .68, .1, "GREEN", "GREEN"), m.box(.1, .2, .6, .4, .6, .07, "WHITE")
    m.rod((1.8, .08, 0), (1.8, .08, 1.75), .03, "STEEL"), m.rod((1.8, .08, 1.75), (1.05, .35, 1.8), .03, "STEEL"), m.drum(1.0, .42, 1.62, .3, .1, "STEEL", "STEEL", .16)
    if on:
        m.drum(1.0, .42, 1.6, .26, .02, "YELLOW")
    return m


def descale(t, on):
    """a copper boiler that grips one by the knees"""
    m = Model()
    m.drum(.6, .55, .1, .42, 1.1, "ORANGE"), m.ball(.6, .55, 1.2, .42, "ORANGE", .22), m.drum(.6, .55, 1.38, .1, .2, "STEEL")
    for z in (.35, .95):
        m.drum(.6, .55, z, .445, .06, "WOOD")
    m.rod((1.0, .55, .8), (1.45, .55, .8), .07, "STEEL"), m.rod((1.45, .55, .8), (1.45, .55, .1), .07, "STEEL"), m.box(1.15, .2, 0, .7, .7, .22, "DARK", "STEEL")
    a = (t * .5 if on else .3) * math.pi
    m.ball(.6, .99, .72, .15, "WHITE", .15, .03), m.line((.6, 1.03, .72), (.6 + .1 * math.cos(a), 1.03, .72 + .1 * math.sin(a)), "RED", 2, .4)
    m.box(.14, 1.1, 0, .72, .6, .3, "RED", "RED"), m.box(.14, 1.02, .3, .72, .12, .45, "RED")
    if on:
        for q in range(4):
            u = (t / 4 + q / 4) % 1
            m.ball(.6 + .2 * u, .55, 1.6 + .5 * u, .07 + .13 * u, "WHITE")
    return m


def pond(t, on):
    m = Model()
    m.drum(1, 1, 0, .95, .16, "STONE", "STONE"), m.drum(1, 1, .165, .8, .005, lambda p: np.where(np.hypot(p[:, 0] - 1, p[:, 1] - 1) * 5 % 1 < (.25 if (t & 1) else .15), C["AQUA"] + 0, C["BLUE"] + 0), lambda p: np.where((np.hypot(p[:, 0] - 1.1, p[:, 1] - .9) * 4 - t / 4 * on) % 1 < .16, C["AQUA"], C["BLUE"]))
    for x, y, r in ((.6, .7, .2), (1.4, .8, .16), (.9, 1.45, .18), (1.45, 1.3, .13)):
        m.drum(x, y, .175, r, .02, "GREEN")
    m.ball(1.4, .8, .25, .08, "PINK", .07), m.ball(.6, .7, .24, .07, "WHITE", .06)
    z = .12 * (t in (1, 2)) * on
    m.ball(.92, 1.42, .29 + z, .11, "GREEN", .09)
    for s in (1, -1):
        m.ball(.95 + .05 * s, 1.46 - .05 * s, .38 + z, .04, "GREEN"), m.dot(.97 + .06 * s, 1.5 - .06 * s, .39 + z, "YELLOW", 5)
    for i in range(5):
        x, y = .22 + .05 * (i % 2), .45 + i * .08
        m.rod((x, y, .1), (x + .02, y, .9 + .1 * (i % 3)), .018, "MOSS"), m.rod((x + .02, y, .9 + .1 * (i % 3)), (x + .02, y, 1.05 + .1 * (i % 3)), .035, "WOOD")
    return m


def magnet(t, on):
    m = Model()
    m.rod((1.3, .2, 0), (1.3, .2, 2.5), .06, "STEEL"), m.box(1.05, .05, 0, .6, .5, .5, "DARK", "STEEL")
    m.rod((1.3, .2, 2.5), (.55, .6, 2.55), .05, "STEEL")
    c, w = V(.55, .75, 2.1), .02 * ((t & 1) * 2 - 1) * on
    for i in range(13):
        a, b = math.pi * i / 13, math.pi * (i + 1) / 13
        p = lambda q: c + V(.34 * math.cos(q) + w, 0, .28 * math.sin(q) + .05)
        m.rod(p(a), p(b), .115, "RED")
    for s in (1, -1):
        m.rod(c + V(.34 * s + w, 0, .05), c + V(.34 * s + w, 0, -.16), .115, "RED"), m.rod(c + V(.34 * s + w, 0, -.2), c + V(.34 * s + w, 0, -.32), .118, "STEEL")
    if on:
        for s in (-1, 0, 1):
            z = 1.1 - .12 * (t + abs(s)) % .5
            m.line(c + V(.18 * s, .1, -.5 + .1 * (t & 1)), c + V(.22 * s, .1, -.4 + .1 * (t & 1)), "YELLOW", 5, 1)
    m.box(.15, .6, 0, .8, .6, .08, "YELLOW", check("YELLOW", "INK", .2))
    return m


def marble(t, on):
    m = Model()
    for x in (.1, 2.9):
        m.rod((x, .15, 0), (x, .15, 1.9 if x < 1 else 1.5), .05, "WOOD"), m.rod((x, .75, 0), (x, .75, 1.9 if x < 1 else 1.5), .05, "WOOD")
    runs = (((.15, 1.75), (2.7, 1.35)), ((2.8, 1.2), (.35, .85)), ((.2, .7), (2.7, .3)))
    for (x0, z0), (x1, z1) in runs:
        for y in (.33, .57):
            m.rod((x0, y, z0), (x1, y, z1), .035, "PINE")
        m.quad(V(x0, .33, z0 - .02), (x1 - x0, 0, z1 - z0), (0, .24, 0), (0, 0, 1), "YELLOW")
    for i in range(6):
        u = (i / 6 + t / 24 * on) % 1 * 3
        k, u = int(u), u % 1
        (x0, z0), (x1, z1) = runs[k]
        m.ball(x0 + (x1 - x0) * u, .45, z0 + (z1 - z0) * u + .07, .085, ("BLUE", "RED", "GREEN", "AQUA", "PURPLE", "ORANGE")[i])
    m.drum(.3, .45, 1.8, .1, .25, "RED", "INK", .25), m.box(2.45, .2, 0, .45, .5, .2, "BLUE", "INK")
    return m


def toast(t, on):
    m = Model()
    m.box(.06, .08, 0, 1.0, .84, .5, "WOOD", "PINE"), m.box(.1, .5, .5, .9, .4, .32, "STEEL", "STEEL"), m.box(.18, .55, .821, .3, .28, .01, "INK"), m.box(.6, .55, .821, .3, .28, .01, "INK")
    if on:
        m.box(.2, .58, .825, .26, .22, .012, "ORANGE" if t & 1 else "YELLOW"), m.box(.62, .58, .825, .26, .22, .012, "YELLOW" if t & 1 else "ORANGE")
    m.box(1.0, .62, .55 if on else .7, .08, .14, .06, "INK"), m.box(.06, .06, .5, 1.0, .3, .5, "RED", "RED"), m.dot(.3, .905, .6, "RED", 3 + 2 * (t & 1) * on)
    m.box(1.4, .1, 0, .5, .5, .55, "CREAM", "WHITE"), m.box(1.48, .2, .55, .3, .3, .2, "PINE", "WOOD")
    return m


def weather(t, on):
    m = Model()
    m.box(.2, .1, 0, 1.6, .5, .3, "GREY", "GREY"), m.rod((1.5, .35, .3), (1.5, .35, 2.1), .045, "WHITE")
    for z in (.7, 1.1, 1.5):
        m.rod((1.5, .35, z), (1.5, .35, z + .18), .05, "RED")
    a = t * math.pi / 6 if on else .4
    for i in range(3):
        q = a + i * 2 * math.pi / 3
        m.rod((1.5, .35, 2.1), (1.5 + .32 * math.cos(q), .35 + .32 * math.sin(q), 2.1), .02, "STEEL"), m.ball(1.5 + .34 * math.cos(q), .35 + .34 * math.sin(q), 2.1, .08, "RED")
    c = V(.5, .55, .95)                         # and a fan
    m.rod((.5, .4, .3), c, .05, "STEEL"), m.ball(*c, .42, "DARK", .42, .1)
    for i in range(4):
        q = t * math.pi / 8 * on + i * math.pi / 2
        for k in (.12, .2, .28):
            m.ball(c[0] + k * math.cos(q), c[1] + .1, c[2] + k * math.sin(q), .085, "TILE", .085, .03)
    m.ball(c[0], c[1] + .13, c[2], .07, "RED")
    if on:
        for i in range(4):
            x = .1 + .25 * i
            m.line((x, 1.1 + .15 * ((t + i) % 4), .8 + .15 * (i % 2)), (x, 1.4 + .15 * ((t + i) % 4), .8 + .15 * (i % 2)), "WHITE", 5, 2)
    return m


def gull(t, on):
    m = Model()
    m.box(.9, .1, 0, 1.0, .8, .5, bands("BLUE", "WHITE", 0, .2), "PINE", "BLUE"), m.rod((.35, .4, 0), (.35, .4, 1.15), .07, "WOOD"), m.rod((.15, .4, 1.15), (.6, .4, 1.15), .05, "WOOD")
    z = 1.2 + (.0, .05, 0, -.03)[t] * on
    m.ball(.38, .42, z + .19, .2, "WHITE", .15, .17), m.ball(.36, .55, z + .22, .17, "GREY", .1, .07), m.rod((.38, .56, z + .25), (.42, .68, z + .45), .08, "WHITE", .09), m.ball(.42, .7, z + .47, .1, "WHITE")
    o = .05 if on and t & 1 else 0
    m.rod((.42, .78, z + .46 + o), (.42, .95, z + .42 + o), .035, "YELLOW", .02)
    if o:
        m.rod((.42, .78, z + .42), (.42, .92, z + .34), .03, "YELLOW", .02)
    m.dot(.5, .76, z + .52, "INK"), m.dot(.42, .93, z + .42 + o, "RED", 3)
    for i in range(7):                           # chips, in paper
        m.box(1.15 + .08 * (i % 4), .35 + .11 * (i % 3), .55 + .03 * (i % 2), .05, .16, .05, "YELLOW")
    m.box(1.08, .28, .5, .46, .42, .05, "WHITE")
    return m


def hive(t, on):
    m = Model()
    legs(m, .55, .5, .9, .8, .35, c="WOOD"), m.box(.5, .45, .32, 1, .9, .06, "PINE")
    for i in range(6):
        m.ball(1, .9, .5 + i * .16, .47 - .006 * i * i * 2.0, "YELLOW" if i % 2 else "ORANGE", .11)
    m.ball(1, 1.33, .52, .09, "INK", .09, .03)
    for i in range(8 if on else 4):
        q = i * 2.4 + t * math.pi / 2 * (1 if i % 2 else -1)
        x, y, z = 1 + (.6 + .04 * i) * math.cos(q), 1 + (.6 + .04 * i) * math.sin(q), .7 + .1 * i
        m.dot(x, y, z, "INK", 0, 3), m.dot(x, y + .05, z, "YELLOW", 4, 3), m.dot(x, y, z + .05, "WHITE", 5, 3)
    for x, y, c in ((.15, .2, "PINK"), (.3, .1, "PURPLE"), (1.75, .25, "RED"), (1.85, .1, "PINK"), (1.6, .1, "YELLOW")):
        m.rod((x, y, 0), (x, y, .4), .02, "GREEN"), m.ball(x, y, .45, .08, c), m.dot(x + .05, y + .05, .48, "YELLOW", 5)
    return m


def tickle(t, on):
    m = Model()
    m.drum(.5, .7, 0, .35, .1, "DARK"), m.rod((.5, .7, 0), (.5, .7, .3), .1, "STEEL"), m.box(.15, .4, .3, .7, .7, .14, "PINK", "PINK"), m.box(.15, .28, .3, .7, .16, .95, "PINK", "PINK")
    for x in (.1, .8):
        m.box(x, .45, .44, .1, .6, .16, "RED")
    m.box(1.2, .1, 0, .6, .6, 1.0, "PURPLE", "PURPLE"), m.ball(1.5, .71, .7, .15, "YELLOW", .15, .03)
    for i in range(3):
        a = math.sin(t * math.pi / 2 + i * 2) * .18 * on
        z = .35 + .3 * i
        e = V(.88 + a * .3, .75 + .1 * i, z + .15 + a)
        m.rod((1.25, .5, z + .1), e, .025, "STEEL")
        for k in range(5):
            m.ball(*(e + V(-.05 * k, .01, .02 * k)), .07 - .006 * k, ("YELLOW", "AQUA", "RED")[i], .05)
    return m


def jump(t, on):
    m = Model()
    m.box(.06, .1, 0, .8, .8, .3, "WOOD", "PINE")
    m.box(1.1, .15, 0, .8, .6, .75, "YELLOW", "ORANGE"), m.box(1.1, .76, .45, .8, .005, .2, check("INK", "YELLOW", .2))
    for x, c in ((1.3, "RED"), (1.7, "INK")):
        m.drum(x, .4, .75, .09, .14, c)
    for c, y, x in (("RED", .35, 1.3), ("INK", .55, 1.7)):
        for i in range(9):
            a = i / 9
            p = lambda q: V(x + (.45 - x) * q, .4 + (y - .4) * q, .9 - .45 * math.sin(q * math.pi) + .2 * q)
            m.rod(p(a), p(a + 1 / 9), .03, c)
    if on and t & 1:
        for a in range(7):
            m.line((.45, .45, 1.1), (.45 + .3 * math.cos(a * .9), .45, 1.1 + .3 * math.sin(a * .9)), "YELLOW" if a % 2 else "TILE", 5, 3)
    return m


def kettle(t, on):
    m = Model()
    m.box(.04, .06, 0, 1.92, .62, .62, bands("MINT", "WHITE", 0, .48, .92), "WHITE", "MINT"), m.box(0, .04, .62, 2, .7, .06, "PINE")
    m.ball(.45, .35, .84, .17, "STEEL", .15), m.rod((.58, .42, .82), (.72, .5, .95), .04, "STEEL", .025), m.rod((.33, .35, .98), (.57, .35, .98), .025, "INK")
    for i in range(3):
        m.drum(1.0 + i * .18, .5, .68, .06, .1, ("RED", "BLUE", "YELLOW")[i], "WOOD")
    m.drum(1.65, .35, .68, .16, .26, "RED", "RED"), m.drum(1.65, .35, .94, .17, .04, "CREAM")
    m.ball(.47, .35, 1.1 + .05 * (t & 1), .05, "WHITE"), m.ball(.52, .35, 1.22 + .05 * (t & 1), .07, "WHITE")
    return m


def sofa(t, on):
    m = Model()
    m.box(.05, .08, 0, 1.9, .8, .3, "MOSS", "MOSS"), m.box(.05, .06, .3, 1.9, .24, .5, "MOSS", "MOSS")
    for x in (.03, 1.77):
        m.box(x, .1, .3, .2, .8, .2, "MOSS", "MOSS")
    m.box(.25, .32, .3, .74, .56, .07, "ORANGE"), m.box(1.01, .32, .3, .74, .56, .07, "ORANGE"), m.box(.3, .26, .37, .26, .12, .26, "RED")
    return m


def loo(t, on):
    m = Model()
    m.box(.2, .06, .35, .6, .22, .45, "WHITE", "WHITE"), m.drum(.5, .55, 0, .15, .28, "WHITE", r1=.22), m.ball(.5, .55, .3, .27, "WHITE", .08, .31), m.ball(.5, .57, .36, .19, "AQUA", .02, .22)
    m.rod((.5, .1, .8), (.5, .1, 1.5), .03, "STEEL"), m.box(.25, .04, 1.45, .5, .22, .28, "WOOD", "PINE"), m.line((.72, .2, 1.4), (.72, .2, 1.05), "STEEL", 4), m.dot(.72, .2, 1.0, "PINE", 4)
    return m


def basin(t, on):
    m = Model()
    m.drum(.5, .35, 0, .08, .5, "WHITE"), m.ball(.5, .36, .58, .32, "WHITE", .14, .28), m.ball(.5, .38, .68, .23, "AQUA", .03, .19), m.rod((.5, .1, .7), (.5, .1, .88), .03, "STEEL"), m.rod((.5, .1, .88), (.5, .26, .86), .03, "STEEL")
    m.box(.2, .02, 1.05, .6, .04, .5, "STEEL"), m.quad(V(.25, .065, 1.1), (.5, 0, 0), (0, 0, .4), (0, 1, 0), "TILE")
    return m


def benchtop(t, on):
    m = Model()
    legs(m, .1, .1, 2.8, .75, .6, .06, "WOOD"), m.box(.05, .06, .58, 2.9, .84, .1, "PINE", right="WOOD")
    m.box(.05, .02, 1.0, 2.9, .05, .7, "WOOD"), m.ball(.5, .4, .85, .2, "TILE", .2), m.drum(.5, .4, 1.0, .05, .18, "TILE"), m.ball(.5, .42, .8, .16, ("GREEN", "MOSS")[t & 1 if on else 0], .1)
    m.box(1.0, .25, .68, .5, .4, .35, "STEEL", "STEEL"), m.rod((1.25, .45, 1.03), (1.25, .45, 1.35), .02, "STEEL"), m.ball(1.25, .45, 1.4, .07, "RED" if not (on and t & 1) else "YELLOW")
    m.rod((1.8, .6, .7), (2.2, .4, .7), .035, "RED"), m.rod((2.0, .3, .71), (2.05, .7, .71), .03, "STEEL"), m.drum(2.55, .4, .68, .2, .04, "YELLOW"), m.rod((2.55, .4, .72), (2.55, .4, .95), .04, "DARK")
    for i, x in enumerate((.3, .7, 1.7, 2.1, 2.5)):
        m.line((x, .09, 1.6), (x, .09, 1.25), ("STEEL", "RED", "STEEL", "YELLOW", "STEEL")[i], 4), m.line((x - .08, .09, 1.25), (x + .08, .09, 1.25), "STEEL", 3)
    if on:
        m.ball(.5, .4, 1.3 + .1 * t, .06 + .02 * t, "GREEN")
    return m


def chairs(t, on):
    m = Model()
    m.rod((.1, .3, .12), (1.9, .3, .12), .03, "STEEL")
    for x in (.12, 1.1):
        legs(m, x, .15, .78, .62, .3, .025), m.box(x, .14, .3, .78, .66, .07, "ORANGE", "ORANGE"), m.box(x, .08, .34, .78, .09, .5, "ORANGE", "ORANGE")
    return m


def plant(t, on):
    m = Model()
    m.drum(.5, .5, 0, .16, .3, "RED", "WOOD", .22)
    for i in range(13):
        a, b = i * 2.4, .5 + .5 * (i % 4) / 3
        e = V(.5 + .33 * math.cos(a) * b, .5 + .33 * math.sin(a) * b, .75 + .35 * (1 - b) + .05 * (i % 3))
        m.rod((.5, .5, .3), e, .02, "GREEN"), m.ball(*e, .12, "GREEN", .07)
    return m


def wilted(t, on):
    m = Model()
    m.drum(.5, .5, 0, .16, .3, "RED", "WOOD", .22)
    for i in range(7):
        a = i * .9
        k = V(.5 + .15 * math.cos(a), .5 + .15 * math.sin(a), .55)
        e = V(.5 + .3 * math.cos(a), .5 + .3 * math.sin(a), .3)
        m.rod((.5, .5, .3), k, .02, "MOSS"), m.rod(k, e, .02, "MOSS"), m.ball(*e, .07, "WOOD", .05)
    return m


def tea(t, on):
    m = Model()
    m.box(.14, .08, 0, .72, .6, 1.35, "RED", "RED"), m.box(.22, .682, .75, .56, .01, .45, "CREAM"), m.box(.22, .682, .3, .56, .01, .28, "INK")
    m.drum(.5, .78, .3, .07, .11, "WHITE", "WOOD"), m.ball(.38, .7, .98, .08, "WOOD", .08, .02), m.dot(.62, .7, 1.05, "GREEN", 4), m.dot(.62, .7, .95, "RED", 3), m.dot(.62, .7, .85, "YELLOW", 4)
    m.ball(.5, .75, .5 + .04 * (t & 1), .04, "WHITE")
    return m


def bin_(t, on):
    m = Model()
    m.drum(.5, .5, 0, .18, .5, "GREEN", r1=.23), m.drum(.5, .5, .5, .25, .05, "GREEN", "INK"), m.ball(.45, .5, .57, .08, "WHITE", .06), m.ball(.58, .55, .56, .07, "YELLOW", .05)
    return m


def wireless(t, on):
    m = Model()
    legs(m, .15, .1, .7, .5, .5, c="WOOD"), m.box(.1, .06, .5, .8, .56, .05, "PINE"), m.box(.16, .14, .55, .68, .36, .46, "WOOD", "WOOD"), m.quad(V(.22, .505, .6), (.32, 0, 0), (0, 0, .34), (0, 1, 0), bands("YELLOW", "WOOD", 2, .09)), m.ball(.7, .5, .82, .09, "CREAM", .09, .02)
    m.rod((.7, .3, 1.0), (.95, .3, 1.35), .012, "STEEL")
    for i in range(2):
        m.dot(.3 + .25 * i, .5, 1.2 + .12 * ((t + i) % 2), "INK", 0, 3), m.dot(.3 + .25 * i, .5, 1.25 + .12 * ((t + i) % 2), "INK", 0, 3), m.dot(.34 + .25 * i, .5, 1.3 + .12 * ((t + i) % 2), "INK", 0, 3)
    return m


def cabinet(t, on):
    m = Model()
    m.box(.14, .08, 0, .72, .6, 1.2, "GREY", "GREY")
    for z in (.06, .44, .82):
        m.box(.2, .68, z, .6, .02, .32, "GREY"), m.line((.42, .71, z + .2), (.58, .71, z + .2), "INK", 1)
    m.box(.3, .2, 1.2, .35, .3, .12, "CREAM", "WHITE")
    return m


def screen(t, on):
    m = Model()
    for i in range(3):
        y = .3 + .14 * (i % 2)
        m.box(.04 + i * .31, y, .1, .3, .05, 1.1, "PINK", "WOOD"), m.box(.07 + i * .31, y + .052, .18, .23, .005, .94, check("PINK", "WHITE", .12))
    return m


def skeleton(t, on):
    m = Model()
    c = "CREAM"
    m.drum(.5, .5, 0, .2, .05, "DARK"), m.rod((.5, .42, 0), (.5, .42, 1.3), .02, "STEEL")
    for s in (1, -1):
        m.rod((.5 + .08 * s, .5, .62), (.5 + .1 * s, .5, .1), .028, c), m.rod((.5 + .17 * s, .5, 1.0), (.5 + .22 * s, .55, .58), .025, c)
    for z in (.72, .8, .88, .96):
        m.rod((.38, .52, z), (.62, .52, z), .022, c)
    m.rod((.5, .5, .6), (.5, .5, 1.1), .03, c), m.ball(.5, .5, 1.22, .14, c, .15)
    m.dot(.5, .68, 1.24, "INK"), m.dot(.62, .58, 1.24, "INK"), m.dot(.56, .62, 1.14, "INK"), m.drum(.5, .48, 1.33, .24, .02, "INK"), m.drum(.5, .48, 1.34, .15, .2, "INK", r1=.14), m.drum(.5, .48, 1.36, .158, .05, "RED")
    return m


def leaves(m, r, z, n, seed, c="GREEN"):
    """many small leaves on a round crown, so that it is rough and not a heap of balls"""
    q = np.random.RandomState(seed)
    k = np.arange(n) + .5
    ph, th = np.arccos(1 - 2 * k / n), math.pi * (1 + 5 ** .5) * k
    d = np.stack([np.cos(th) * np.sin(ph), np.sin(th) * np.sin(ph), np.cos(ph)], 1)
    for e in d:
        g = r * (.9 + .22 * q.rand())
        p = np.random.RandomState(q.randint(1 << 30)).normal(size=(26, 3)) * .05 * (.6 + r)
        m.add(V(0, 0, z) + e * V(g, g, g * .85) + p, e + q.normal(size=3) * .22, c)
    m.ball(0, 0, z, r * .88, c, r * .76)


def tree(k):
    m = Model()
    m.rod((0, 0, 0), (0, 0, 1.3), .1, "WOOD", .07)
    if k:
        leaves(m, .78, 1.9, 420, 3)
    else:                                        # a tall one
        for i in range(4):
            leaves(m, .68 - .14 * i, 1.15 + .48 * i, 200 - 30 * i, 5 + i, "MOSS")
    return m


def bush(k):
    m = Model()
    leaves(m, .36, .26, 150, 9 + k)
    for i in range(9 if k else 0):
        a = i * 2.4
        m.dot(.33 * math.cos(a), .33 * math.sin(a), .3 + .05 * (i % 4), ("RED", "YELLOW", "PINK")[k % 3], 4, .6)
    return m


def lamp():
    m = Model()
    m.drum(0, 0, 0, .13, .15, "INK"), m.rod((0, 0, 0), (0, 0, 1.9), .04, "INK"), m.drum(0, 0, 1.9, .1, .25, "YELLOW", r1=.15), m.drum(0, 0, 2.15, .18, .1, "INK", r1=.03)
    return m


def ambulance():
    m = Model()
    for x in (.45, 2.0):
        m.ball(x, 1.02, .2, .2, "INK", .2, .06), m.ball(x, 1.07, .2, .09, "STEEL", .09, .04)
    m.box(0, 0, .18, 1.75, 1, 1.15, lambda p: np.where((p[:, 2] > .5) & (p[:, 2] < .66), C["GREEN"], C["CREAM"]), "WHITE", "CREAM")
    m.box(1.75, 0, .18, .75, 1, .5, lambda p: np.where((p[:, 2] > .5) & (p[:, 2] < .66), C["GREEN"], C["CREAM"]), "CREAM", "CREAM"), m.box(1.75, .06, .68, .4, .88, .5, "AQUA", "WHITE", "AQUA")
    m.ball(1.6, .5, 1.4, .1, "BLUE", .09), m.dot(2.52, .2, .45, "YELLOW", 5), m.dot(2.52, .8, .45, "YELLOW", 5), m.box(2.5, .25, .25, .02, .5, .15, "STEEL")
    m.ball(.8, 1.0, .98, .11, "RED", .11, .01), m.ball(.97, 1.0, .98, .11, "RED", .11, .01), m.rod((.885, 1.0, .95), (.885, 1.0, .8), .09, "RED", .01)
    return m


# in the order of T_ in tables.h
ALL = [None, desk, look, couch, xray, ear, counter, bed, table, descale, pond, magnet, marble, toast, weather, gull, hive, tickle, jump, kettle, sofa, loo, basin, benchtop, chairs, plant, tea, bin_, wireless, cabinet, screen, skeleton]
MOVES = {xray, ear, descale, pond, magnet, marble, toast, weather, gull, hive, tickle, jump, table, couch, kettle, tea, wireless, benchtop}
