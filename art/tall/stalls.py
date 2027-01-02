"""The stalls, the odds and ends and the coaster's cars of Must Be This Tall."""
import math
import paint
from kit import Model, V, C, rx, ry, rz
from rides import sin, cos, TAU, rider, cone, bulbs, SHIRTS
import numpy as np


def awning(m, a, b="CREAM", z=1.12, y0=.55, y1=1.08):
    """striped, over the counter"""
    for i in range(16):
        q = i / 15
        y, zz = y0 + (y1 - y0) * q, z + .26 * (1 - q) + .04 * math.sin(q * math.pi)
        m.quad(V(.02, y, zz), (.96, 0, 0), (0, .05, 0), (0, .5, .86), lambda p: np.where(np.floor(p[:, 0] / .12) % 2 > 0, C[a], C[b]))
    m.quad(V(.02, y1 + .05, z - .07), (.96, 0, 0), (0, 0, .09), (0, 1, .1), lambda p: np.where(np.floor(p[:, 0] / .12) % 2 > 0, C[a], C[b]))


def hut(a, wall="CREAM", keeper=3):
    """one square, its counter to the front; what it sells goes on the roof"""
    m = Model()
    m.box(.06, .06, 0, .88, .1, 1.32, wall), m.box(.06, .06, 0, .1, .8, 1.32, wall), m.box(.84, .06, 0, .1, .8, 1.32, wall, right=wall)
    m.box(.06, .72, 0, .88, .2, .55, a, "PINE", a), m.box(.02, .68, .55, .96, .3, .05, "PINE")
    rider(m, .5, .42, .42, keeper, k=1.0, look=.25)
    m.box(.04, .04, 1.32, .92, .56, .06, a)
    awning(m, a)
    return m


def chips(f=0):
    m = hut("BLUE", "WHITE", 1)
    m.box(.28, .2, 1.38, .44, .24, .3, "RED", "INK", "RED")
    for i in range(9):
        x, y = .32 + .044 * i, .26 + .05 * (i * 3 % 3)
        m.rod((x, y, 1.6), (x + .05 * math.sin(i * 2.1), y, 1.86 + .07 * math.sin(i * 1.7)), .035, "YELLOW")
    return m


def ice(f=0):
    m = hut("PINK", "WHITE", 5)
    m.drum(.5, .32, 1.38, .05, .42, "PINE", r1=.19)
    for z, r in ((1.84, .2), (1.98, .15), (2.1, .09)):
        m.ball(.5, .32, z, r, "WHITE" if z != 1.98 else "PINK", r * .6)
    m.rod((.58, .36, 2.0), (.68, .4, 2.24), .035, "WOOD")
    return m


def tea(f=0):
    m = hut("GREEN", "CREAM", 7)
    m.ball(.5, .32, 1.62, .24, "WHITE", .2), m.rod((.68, .36, 1.6), (.86, .4, 1.78), .045, "WHITE", .03), m.ball(.5, .32, 1.84, .06, "GREEN"), m.rod((.3, .3, 1.7), (.18, .28, 1.62), .03, "WHITE"), m.rod((.18, .28, 1.62), (.3, .3, 1.5), .03, "WHITE")
    for i in range(3):
        m.dot(.9 + .02 * i, .42, 1.9 + .09 * i + .04 * f, "WHITE", 5 - i, 1)
    return m


def floss(f=0):
    m = hut("NEON", "WHITE", 9)
    m.rod((.5, .32, 1.38), (.5, .32, 1.7), .03, "CREAM")
    for i in range(9):
        a = i * 2.4
        m.ball(.5 + .11 * math.cos(a), .32 + .11 * math.sin(a), 1.8 + .035 * i, .14, "NEON" if i % 2 else "PINK")
    return m


def balloons(f=0):
    m = Model()
    m.box(.25, .35, .2, .5, .4, .35, "RED", "WOOD", "RED"), m.drum(.32, .78, .0, .01, .01, "INK")
    for x in (.3, .7):
        m.ball(x, .78, .16, .15, "INK", .15, .03), m.ball(x, .8, .16, .05, "YELLOW")
    rider(m, .5, .2, .42, 4, k=1.0, look=.25)
    for i, c in enumerate(("RED", "YELLOW", "BLUE", "LIME", "NEON", "ORANGE", "PURPLE")):
        a = i * 2.4
        r = .1 + .045 * i
        x, y, z = .6 + r * math.cos(a) * 1.1, .45 + r * math.sin(a), 1.65 + .13 * (i % 3) + .03 * math.sin(f * 1.6 + i)
        m.line((.6, .5, .55), (x, y, z - .16), "GREY", 2, 0), m.ball(x, y, z, .15, c, .18)
    return m


def hats(f=0):
    m = hut("YELLOW", "AQUA", 2)
    m.drum(.5, .32, 1.38, .36, .05, "RED"), m.drum(.5, .32, 1.43, .2, .32, "RED", r1=.17), m.drum(.5, .32, 1.44, .215, .1, "WHITE"), m.ball(.5, .32, 1.78, .06, "YELLOW")
    return m


def brollies(f=0):
    m = hut("PURPLE", "WHITE", 8)
    m.rod((.5, .32, 1.38), (.5, .32, 1.85), .025, "STEEL"), cone(m, .5, .32, 1.72, .42, .28, "PURPLE", "YELLOW", 8), m.ball(.5, .32, 2.02, .035, "STEEL")
    return m


def tuck(f=0):
    """a tent to lie down in: two by two"""
    m = Model()
    def stripes(p): return np.where(np.floor(p[:, 0] / .2) % 2 > 0, C["WHITE"], C["PINK"])
    m.box(.15, .15, 0, 1.7, 1.6, .9, stripes, "WHITE", "WHITE")
    for i in range(24):
        q = i / 23
        for y in (.1 + .85 * q, 1.8 - .85 * q):
            m.box(.1, y, .9 + .7 * q, 1.8, .08, .05, stripes)
    for i in range(20):
        q = i / 19
        m.box(1.84, .15 + .8 * q, .9 + .68 * q, .01, 1.62 - 1.6 * q, .05, "WHITE", right="WHITE")
    m.box(.7, 1.752, 0, .55, .01, .8, "INK"), m.quad(V(.66, 1.77, 0), (.2, .12, 0), (.08, -.1, .85), (0, 1, .2), "PINK")
    m.ball(1.5, 1.77, .62, .1, "RED", .1, .02), m.ball(1.64, 1.77, .62, .1, "RED", .1, .02), m.rod((1.57, 1.77, .6), (1.57, 1.77, .43), .1, "RED", .01)
    m.rod((1, .95, 1.6), (1, .95, 2.05), .025, "STEEL"), m.box(1.0, .95, 1.85, .3, .01, .18, "PINK")
    return m


def loos(f=0):
    m = Model()
    for i, c in enumerate(("BLUE", "PINK")):
        x = .1 + .9 * i
        m.box(x, .15, 0, .8, .75, 1.45, c, c, c), m.box(x - .03, .12, 1.45, .86, .82, .08, "WHITE")
        m.box(x + .12, .902, .06, .56, .01, 1.24, "WHITE"), m.ball(x + .6, .93, .65, .035, "STEEL")
        m.ball(x + .4, .92, 1.03, .06, c, .06, .02), m.rod((x + .4, .92, .92), (x + .4, .92, .72), .05 if i == 0 else .04, c, .05 if i == 0 else .1)
    m.drum(.5, .3, 1.53, .05, .2, "STEEL"), m.drum(1.4, .3, 1.53, .05, .2, "STEEL")
    return m


def bench(f=0):
    m = Model()
    for x in (.18, .82):
        m.rod((x, .3, 0), (x, .3, .62), .03, "INK"), m.rod((x, .62, 0), (x, .62, .3), .03, "INK")
    for y in (.36, .48, .6):
        m.box(.1, y - .045, .28, .8, .09, .04, "WOOD")
    for z in (.4, .54):
        m.box(.1, .27, z, .8, .04, .09, "WOOD")
    return m


def bin_(f=0):
    m = Model()                                 # a seagull with an open mouth
    m.drum(.5, .5, 0, .22, .5, "WHITE", r1=.26), m.ball(.5, .5, .62, .25, "WHITE", .22), m.ball(.62, .68, .6, .15, "INK", .11), m.rod((.6, .66, .7), (.8, .9, .72), .07, "YELLOW", .03), m.rod((.6, .66, .5), (.78, .88, .46), .06, "YELLOW", .03)
    for s in (1, -1):
        m.ball(.5 + .25 * s, .5 - .1 * s, .3, .09, "GREY", .18, .15), m.dot(.6 + .1 * s, .68 - .1 * s, .78, "INK", 0, .4)
    return m


def lamp(f=0):
    m = Model()
    m.rod((.5, .5, 0), (.5, .5, 1.7), .035, "INK"), m.drum(.5, .5, 0, .1, .12, "INK"), m.rod((.3, .5, 1.62), (.7, .5, 1.62), .025, "INK")
    for x in (.3, .7):
        m.ball(x, .5, 1.5, .1, "LAMP")
    return m


def flowers(f=0):
    m = Model()
    m.ball(.5, .5, .04, .42, "GREEN", .14)
    for i in range(20):
        a, r = i * 2.4, .085 * math.sqrt(i)
        x, y = .5 + r * math.cos(a), .5 + r * math.sin(a)
        m.ball(x, y, .21 - r * .25, .06, ("RED", "YELLOW", "PINK", "WHITE")[int(r / .1) % 4])
    return m


def gnome(f=0):
    m = Model()
    m.drum(.5, .5, 0, .2, .1, "STONE"), m.rod((.5, .5, .15), (.5, .5, .42), .15, "BLUE", .12), m.ball(.5, .5, .58, .13, "SKIN1"), m.rod((.55, .55, .5), (.56, .57, .3), .09, "WHITE", .03), m.rod((.5, .5, .64), (.47, .47, 1.02), .14, "RED", .02)
    m.dot(.57, .65, .6, "INK", 0, .3), m.dot(.65, .57, .6, "INK", 0, .3), m.ball(.62, .62, .55, .035, "PINK")
    m.rod((.72, .5, .0), (.72, .5, .8), .02, "WOOD"), m.line((.72, .5, .8), (.9, .7, .3), "WHITE", 4)
    return m


def fountain(f=0):
    """two by two"""
    m = Model()
    m.drum(1, 1, 0, .9, .25, "STONE"), m.drum(1, 1, .25, .8, .01, "WATER"), m.drum(1, 1, .2, .15, .6, "STONE", r1=.1), m.drum(1, 1, .8, .2, .08, "STONE", "WATER", r1=.42), m.drum(1, 1, .85, .08, .35, "STONE", r1=.05)
    m.ball(1, 1, 1.28, .13, "GREY", .1), m.rod((1.06, 1.06, 1.3), (1.2, 1.2, 1.32), .04, "ORANGE")       # a goose, spouting
    for i in range(10):
        for k in range(6):
            q = ((k + f / 4) / 6) % 1
            m.dot(1 + (.1 + .55 * q) * cos(i / 10), 1 + (.1 + .55 * q) * sin(i / 10), .9 + 1.0 * q * (1 - q) * 2.4 - .62 * q * q, "WATER", 5 if k % 2 else 4, .1)
    return m


def topiary(f=0):
    """Edwin, in box hedge"""
    m = Model()
    m.ball(.5, .45, .34, .3, "GREEN", .32, .26), m.ball(.56, .58, .78, .23, "GREEN"), m.rod((.25, .3, .2), (.12, .2, .6), .08, "GREEN")
    for s in (1, -1):
        m.rod((.56 + .12 * s, .58 - .12 * s, .9), (.56 + .17 * s, .58 - .17 * s, 1.12), .09, "GREEN", .02), m.dot(.66 + .07 * s, .7 - .07 * s, .84, "YELLOW", 4, .4)
    m.ball(.66, .68, .52, .07, "WHITE")
    return m


def booth(f=0):
    """where one goes in to a ride, and how tall one has to be"""
    m = Model()
    for x in (.1, .9):
        m.rod((x, .5, 0), (x, .5, 1.5), .05, "RED"), m.ball(x, .5, 1.56, .08, "YELLOW")
    m.rod((.1, .5, 1.38), (.9, .5, 1.38), .05, "CREAM")
    m.box(.12, .56, 0, .14, .05, 1.1, "WHITE", right="CREAM")
    for i in range(5):
        m.line((.13, .63, .2 + .18 * i), (.2 if i % 2 else .25, .63, .2 + .18 * i), "INK", 0, .3)
    return m


def height_hand(f=0):
    m = Model()
    m.rod((.26, .62, 0), (.5, .62, 0), .05, "YELLOW"), m.ball(.52, .62, 0, .06, "SKIN1")
    return m


def sign(f=0):
    m = Model()
    m.rod((.5, .5, 0), (.5, .5, 1.1), .04, "WOOD"), m.box(.2, .5, .75, .6, .05, .18, "YELLOW"), m.box(.25, .5, .5, .55, .05, .18, "AQUA")
    return m


def rock(f=0):
    m = Model()
    m.ball(.5, .5, .15, .35, "STONE", .28), m.ball(.7, .6, .1, .2, "STONE", .16)
    return m


STALLS = [("CHIPS", chips), ("ICE", ice), ("TEA", tea), ("FLOSS", floss), ("BALLOONS", balloons), ("HATS", hats), ("BROLLIES", brollies), ("TENT", tuck), ("LOOS", loos), ("BENCH", bench), ("BIN", bin_), ("LAMPPOST", lamp),
          ("FLOWERS", flowers), ("GNOME", gnome), ("FOUNTAIN", fountain), ("TOPIARY", topiary), ("SIGN", sign)]


# ---- the coaster ----
def car(kind, yaw, pitch, full):
    """on its rails, which are at 0, 0, 0; yaw and pitch in turns; 2 in each"""
    m = Model()
    if kind == 0:                               # a wheelbarrow
        for z, e in ((.14, .26), (.22, .3), (.3, .34)):
            for s in (1, -1):
                m.rod((-e, .2 * s, z), (e, .2 * s, z), .05, "GREEN")
            m.rod((e, -.2, z), (e, .2, z), .05, "GREEN"), m.rod((-e, -.2, z), (-e, .2, z), .05, "GREEN")
        m.box(-.26, -.2, .1, .52, .4, .03, "GREEN"), m.ball(.34, 0, .08, .11, "INK", .11, .05)
        for s in (1, -1):
            m.rod((-.3, .18 * s, .3), (-.52, .2 * s, .36), .03, "PINE")
    elif kind == 1:                             # a slipper
        m.ball(.05, 0, .1, .44, "RED", .1, .24)
        for s in np.linspace(0, 1, 9):
            m.ball(.1 + .33 * s, 0, .22 - .02 * s, .2 - .05 * s, lambda p: np.where((np.floor(p[:, 0] / .09) + np.floor(p[:, 1] / .09)) % 2 > 0, C["RED"], C["BLUE"]), .13)
        m.rod((-.3, -.16, .2), (-.3, .16, .2), .08, "CREAM"), m.rod((-.3, .18, .2), (.08, .2, .24), .07, "CREAM"), m.rod((-.3, -.18, .2), (.08, -.2, .24), .07, "CREAM"), m.ball(.28, 0, .36, .07, "WHITE")
    else:                                       # a tin of something
        for s in (1, -1):
            m.box(-.36, .2 * s - .03, .06, .72, .06, .28, "YELLOW")
        m.box(-.36, -.2, .06, .72, .4, .05, "STEEL"), m.box(.33, -.2, .06, .06, .4, .3, "RED"), m.box(-.38, -.2, .06, .05, .4, .36, "YELLOW"), m.ball(.4, .12, .2, .05, "LAMP"), m.ball(.4, -.12, .2, .05, "LAMP")
    if full:
        rider(m, .12 if kind != 1 else -.08, 0, .16, full, abs(pitch) > .06 or full % 3 == 0, .85), rider(m, -.17 if kind != 1 else -.2, 0, .18, full + 3, pitch < -.05, .85)
    for s in (1, -1):
        m.ball(.2, .15 * s, .04, .05, "INK"), m.ball(-.2, .15 * s, .04, .05, "INK")
    return m.turn(ry(-pitch * TAU)).turn(rz(yaw * TAU))
