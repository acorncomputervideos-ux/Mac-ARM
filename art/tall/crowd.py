"""Who comes, and who works there: Bedpan Alley's jointed figure made smaller
(so that a ride is a big thing), with what they carry drawn apart."""
import math
import paint  # noqa: F401
import folk
from kit import C, Model, V, rx, ry, rz
import numpy as np

D = math.pi / 180
MAN, WOMAN, BOY, GIRL, FIXER, SWEEPER, INSPECTOR, GOOSEY = range(8)
# stand 2, walk 8, sit 2, then 4 of joy (or of work), then 2 of feeling ill
SHAPE = 18
SIZE = [.72, .70, .56, .54, .74, .74, .74]


def recolour(pic, pairs):
    out = pic.copy()
    for a, b in pairs:
        for k in range(6):
            out[pic == C[a] + k] = C[b] + k
    return out


def someone(who, k, back):
    if who == GOOSEY:
        return suit(k, back).draw()
    kind = [folk.MAN, folk.WOMAN, folk.MAN, folk.WOMAN, folk.PORTER, folk.PORTER, folk.GUEST][who]
    ill = folk.WELL
    if k < 2: pose, f = folk.STAND, k
    elif k < 10: pose, f = folk.WALK, k - 2
    elif k < 12: pose, f = folk.SIT, k - 10
    elif k < 16: pose, f = (folk.HAPPY if who <= GIRL else folk.SWEEP if who == SWEEPER else folk.WORK), k - 12
    else: pose, f, ill = folk.STAND, k - 16, 14
    m = folk.figure(kind, pose, f, ill, back).scale(SIZE[who])
    pic, dep, ox, oy = m.draw()
    if ill == 14:
        pic = recolour(pic, [("BLUE", "LIME")])
    if who == FIXER:
        pic = recolour(pic, [("MOSS", "ORANGE")])
    return pic, None, ox, oy


def suit(k, back):
    """somebody in a goose: a big egg, a neck, a face, and somebody's shoes"""
    m = Model()
    walk, dance = 2 <= k < 10, 12 <= k < 16
    a = (k - 2) * math.pi / 4 if walk else 0
    d = (k - 12) * math.pi / 2 if dance else 0
    for s in (1, -1):
        q = .12 * math.sin(a) * s if walk else 0
        up = max(0, .07 * math.cos(a) * s) if walk else max(0, .1 * math.sin(d) * s) if dance else 0
        m.rod((q, s * .1, .28), (q, s * .11, .06 + up), .045, "ORANGE"), m.box(q - .05, s * .11 - .09, up, .25, .18, .05, "ORANGE")
    b = .02 * abs(math.cos(a)) + (.04 * abs(math.sin(d)) if dance else .01 * (k & 1))
    w = .05 * math.sin(a) if walk else .09 * math.sin(d)
    m.ball(0, w * .3, .56 + b, .29, "WHITE", .33, .28), m.rod((-.22, 0, .56 + b), (-.4, 0, .72 + b), .1, "WHITE", .03)
    for s in (1, -1):
        up = .5 + .5 * math.sin(d + s) if dance else .06 * math.sin(a)
        m.rod((0, s * .25, .68 + b), (-.02, s * (.42 + .12 * up), .5 + b + .4 * up), .09, "WHITE", .06)
    m.rod((.06, w * .5, .78 + b), (.1, w, 1.1 + b), .11, "WHITE", .09), m.ball(.12, w, 1.2 + b, .16, "WHITE")
    m.rod((.24, w, 1.19 + b), (.42, w, 1.16 + b), .065, "ORANGE", .04)
    for s in (1, -1):
        m.ball(.21, w + s * .09, 1.27 + b, .04, "WHITE"), m.dot(.26, w + s * .09, 1.27 + b, "INK", 0, .3)
    m.rod((.07, w - .12, .98 + b), (.07, w + .12, .98 + b), .045, "RED"), m.ball(.17, w, .97 + b, .06, "RED")
    return m.turn(rz((90 if not back else -90) * D))


# ---- carried. At 0, 0, 0 is the hand, or the top of the head ----
def held(k):
    m = Model()
    if k == 0:                                  # chips
        m.box(-.07, -.05, 0, .14, .1, .13, "WHITE", "YELLOW", "WHITE")
        for i in range(4):
            m.rod((-.05 + .035 * i, 0, .12), (-.06 + .04 * i, 0, .19 + .02 * (i & 1)), .018, "YELLOW")
    elif k == 1:                                # an ice cream
        m.drum(0, 0, 0, .015, .13, "PINE", None, .06), m.ball(0, 0, .17, .08, "PINK"), m.ball(0, 0, .25, .05, "WHITE")
    elif k == 2:                                # tea
        m.drum(0, 0, 0, .05, .13, "WHITE", "WOOD", .06)
    elif k == 3:                                # candy floss
        m.rod((0, 0, 0), (0, 0, .16), .015, "WHITE"), m.ball(0, 0, .27, .14, "NEON", .13), m.ball(.03, 0, .36, .08, "NEON")
    elif k < 8:                                 # a balloon
        c = ("RED", "YELLOW", "BLUE", "LIME")[k - 4]
        m.line((0, 0, 0), (.05, -.05, .95), "WHITE", 2, 9), m.ball(.05, -.05, 1.12, .16, c, .19), m.dot(.1, -.02, 1.2, "WHITE", 5, 9)
    elif k == 8:                                # a tall hat
        m.drum(0, 0, 0, .2, .025, "INK"), m.drum(0, 0, .02, .125, .3, "INK", None, .14), m.drum(0, 0, .03, .132, .05, "RED")
    else:                                       # a brolly, over the head
        a, b = (("RED", "WHITE"), ("BLUE", "YELLOW"), ("GREEN", "LIME"))[k - 9]
        m.rod((0, 0, -.45), (0, 0, .2), .015, "INK")
        f = lambda p: np.where(np.floor(np.arctan2(p[:, 1], p[:, 0]) / math.tau * 8) % 2 > 0, C[a], C[b])
        q = Model().ball(0, 0, .08, .36, f, .2)
        keep = q.p[0][:, 2] > .08
        m.add(q.p[0][keep], q.n[0][keep], q.m[0][keep]), m.ball(0, 0, .29, .025, "INK")
    return m


def gull(f):
    """overhead, and looking down"""
    m = Model()
    up = (.16, .02, -.1, .02)[f]
    m.ball(0, 0, 0, .15, "WHITE", .07, .07), m.ball(.16, 0, .03, .06, "WHITE"), m.rod((.2, 0, .03), (.28, 0, .0), .02, "YELLOW"), m.dot(.2, .04, .05, "INK", 0, .4)
    for s in (1, -1):
        m.rod((.02, s * .05, .02), (.0, s * .24, .04 + up), .05, "GREY", .04), m.rod((0, s * .24, .04 + up), (-.08, s * .44, .02 + up * .6), .035, "GREY", .015)
    return m.turn(rz(20 * D))
