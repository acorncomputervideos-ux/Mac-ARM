"""The people of Bedpan Alley: a jointed figure, dressed, posed, and given
whatever is the matter with it. It faces the way y goes (down and to the
left); the other ways are that one turned or mirrored."""
import math
from kit import Model, V, rx, ry, rz
import numpy as np

D = math.pi / 180
MAN, WOMAN, DOCTOR, NURSE, PORTER, CLERK, GUEST = range(7)
STAND, WALK, SIT, WORK, HELD, HAPPY, LIE, SWEEP = range(8)
FRAMES = {STAND: 2, WALK: 8, SIT: 2, WORK: 4, HELD: 2, HAPPY: 4, LIE: 1, SWEEP: 4}
WELL = 18


def figure(who, pose, f, ill=WELL, back=False):
    """facing +y; feet about 0, 0"""
    m = Model()
    lean, bob, hips, arms, head = 2, 0., [(0, 4, 0), (0, 4, 0)], [(4, 12, 16), (4, 12, 16)], 0      # forward, out, bend; degrees
    a = f * math.pi / 4
    slow = ill in (9, 14)
    if pose == STAND:
        bob = .02 * f
        if slow:
            lean, head, arms = 13, 24, [(14, 4, 6)] * 2
    elif pose == WALK:
        s, c = math.sin(a), math.cos(a)
        g = 27 if not slow else 17
        hips = [(g * s, 3, 10 + 34 * max(0, c)), (-g * s, 3, 10 + 34 * max(0, -c))]
        arms = [(-26 * s, 10, 22), (26 * s, 10, 22)]
        lean, bob = 6, .045 * abs(c)
        if slow:
            lean, head, arms = 17, 26, [(16 - 6 * s, 4, 6), (16 + 6 * s, 4, 6)]
    elif pose == SIT:
        hips, arms, lean = [(84, 7, 84)] * 2, [(28, 8, 50)] * 2, 0
        head = 14 * f + (16 if slow else 0)
    elif pose == WORK:
        k = (0, 14, 26, 14)[f]
        arms, lean = [(52 + k, 2, 42 - k), (74 - k, 2, 30 + k // 2)], 8
    elif pose == HELD:
        w = (1, -1)[f]
        hips, arms, lean = [(18 * w, 12, 20), (-14 * w, 12, 30)], [(160 + 12 * w, 52, 10), (160 - 12 * w, 52, 10)], 0
    elif pose == HAPPY:
        bob = (0, .12, .2, .1)[f]
        arms = [(165, 46 + 12 * (f & 1), 8)] * 2
        hips = [(10 * (f == 2), 10, 24 * (f == 2))] * 2
        head = -8
    elif pose == SWEEP:
        k = (-1, 0, 1, 0)[f]
        arms, lean = [(46 + 16 * k, 2, 28), (30 + 16 * k, 2, 50)], 14
    nurse, lady = who == NURSE, who in (WOMAN, NURSE, CLERK)
    top = {MAN: "SHIRT", WOMAN: "SHIRT", DOCTOR: "WHITE", NURSE: "BLUE", PORTER: "MOSS", CLERK: "PURPLE", GUEST: "DARK"}[who]
    leg = {MAN: "LEGS", WOMAN: "SKIN", DOCTOR: "DARK", NURSE: "WHITE", PORTER: "MOSS", CLERK: "SKIN", GUEST: "DARK"}[who]
    skin = "SKIN"
    if ill == 14:
        skin = "BLUE"
    # he faces +x here, and is turned at the end
    T = ry(lean * D)
    hipz = .56
    P = V(0, 0, hipz + bob)
    chest = P + T @ V(0, 0, .34)
    ankles = []
    for s, (fw, o, k) in ((1, hips[0]), (-1, hips[1])):
        L = rx(s * o * D) @ ry(-fw * D)
        hip = P + V(0, s * .085, 0)
        knee = hip + L @ V(0, 0, -.25)
        S = L @ ry(k * D)
        an = knee + S @ V(0, 0, -.24)
        m.rod(hip, knee, .088, leg, .075), m.rod(knee, an, .07, leg, .058)
        ankles.append((an, S, knee, s))
        if ill == 4:                            # cold feet: in ice
            c = an + S @ V(.03, 0, -.02)
            m.box(c[0] - .14, c[1] - .1, c[2] - .09, .3, .2, .22, "AQUA", "TILE")
        elif ill == 15:                         # two left feet
            m.rod(an + V(0, 0, -.02), an + S @ V(.24, .09, -.03), .085, "RED", .1)
        else:
            m.rod(an + S @ V(-.02, 0, -.03), an + S @ V(.1, 0, -.045), .066, "WOOD" if who in (MAN, WOMAN) else "WHITE" if nurse else "INK", .062)
        if ill == 0:                            # kettle knees
            m.ball(*(knee + V(.05, 0, 0)), .1, "RED")
            for q in range(3):
                u = ((f * .37 + q * .33 + (s > 0) * .5) % 1)
                m.ball(knee[0] + .1 + .1 * u, knee[1] + s * (.06 + .14 * u), knee[2] + .08 + .38 * u, .05 + .05 * u, "WHITE")
    # body
    wide = 1.18 if who != PORTER else 1.34
    for t in np.linspace(0, 1, 9):
        c = P + T @ V(0, 0, -.02 + .38 * t)
        r = .145 + .035 * math.sin(math.pi * min(t * 1.1, 1)) * (1 if who != PORTER else 1.3)
        m.ball(c[0], c[1], c[2], r * .88, top, .1, r * wide)
    if lady or who == DOCTOR:                   # a skirt, or the tails of a coat
        for t in np.linspace(0, 1, 6):
            z = .02 - .25 * t
            sw = 0 if pose != WALK else .02 * math.sin(a * 2) * t
            sit = .12 * t if pose == SIT else 0
            m.ball(sit + sw, 0, P[2] + z + sit * .9, .15 + .05 * t, top if who != WOMAN else "SHIRT", .07, .19 + .045 * t)
    for s, (fw, o, e) in ((1, arms[0]), (-1, arms[1])):
        A = T @ rx(s * o * D) @ ry(-fw * D)
        sh = chest + T @ V(0, s * .2, .01)
        el = sh + A @ V(0, 0, -.19)
        B = A @ ry(-e * D)
        wr = el + B @ V(0, 0, -.17)
        m.rod(sh, el, .072, top, .062), m.rod(el, wr, .055, top if who not in (MAN, NURSE, PORTER) else skin, .05)
        m.ball(*(wr + B @ V(0, 0, -.045)), .062 if ill != 10 else .11, skin if ill != 10 else "YELLOW")
        if ill == 10:
            m.rod(wr + B @ V(0, 0, -.08), wr + B @ V(0, 0, -.1) + V(0, 0, -.13 - .05 * (f & 1)), .035, "YELLOW", .03)
        if ill == 16 and s > 0:                 # a heart upon the sleeve
            c = (sh + el) / 2 + V(0, .09, .03)
            b = .085 + .012 * (f & 1)
            m.ball(c[0] + .06, c[1], c[2] + .05, b, "RED"), m.ball(c[0] - .06, c[1], c[2] + .05, b, "RED"), m.rod(c + V(0, 0, .03), c + V(0, 0, -.1), b, "RED", .02)
        if pose == SWEEP and s > 0:
            broom = wr
    if pose == SWEEP:
        k = (-1, 0, 1, 0)[f]
        m.rod(broom + V(-.1, -.1, .25), (.5 + .14 * k, 0, .1), .02, "PINE"), m.box(.42 + .14 * k, -.13, .0, .12, .26, .1, "YELLOW")
    # head
    H = T @ ry(head * D)
    hc = chest + T @ V(.02, 0, .17) + H @ V(.03, 0, .13)
    w = lambda x, y, z: hc + H @ V(x, y, z)
    r = .2
    sub = Model()
    sub.ball(0, 0, 0, r, skin, .205, .195)
    sub.ball(.2, 0, -.03, .042, skin)           # a nose
    hair = {DOCTOR: "HAIR", PORTER: "HAIR"}.get(who, "HAIR")
    n = Model()
    n.ball(0, 0, 0, r + .018, hair, .224, .214)
    p, nn, mm = n.p[0], n.n[0], n.m[0]
    keep = (p[:, 2] > .125 + .2 * np.maximum(p[:, 0], 0)) | (p[:, 0] < -.02 - .0 * p[:, 2]) & (p[:, 2] > (-.13 if not lady else -.22)) | (abs(p[:, 1]) > .17) & (p[:, 0] < .06) & (p[:, 2] > -.04)
    if ill == 17:                               # hair-raising
        for i in range(15):
            th, ph = i * 2.4, .25 + .085 * i
            d = V(math.cos(th) * math.sin(ph) * .8 - .15, math.sin(th) * math.sin(ph), math.cos(ph))
            sub.rod(d * .17, d * (.43 + .03 * ((i + f) % 3)), .038, hair, .012)
    sub.add(p[keep], nn[keep], mm[keep])
    if lady and who != NURSE:
        sub.ball(-.17, 0, .1, .1, hair) if who == CLERK else [sub.ball(-.08, s * .18, -.1, .09, hair, .13) for s in (1, -1)]
    if nurse:
        sub.box(-.1, -.13, .17, .17, .26, .1, "WHITE"), sub.dot(.08, .0, .22, "RED", 2, .3), sub.ball(-.16, 0, -.04, .1, hair)
    if who == PORTER:
        sub.ball(0, 0, .1, .21, "MOSS", .12), sub.box(.1, -.13, .1, .17, .26, .03, "MOSS")
    if who == GUEST:
        sub.ball(0, 0, .13, .19, "INK", .15), sub.drum(0, 0, .11, .27, .02, "INK")
    # a face: dots of the finished picture
    eye = .075
    if ill == 11:                               # square eyes
        for s in (1, -1):
            sub.box(.15, s * .085 - .07, -.01, .08, .14, .14, "DARK"), sub.quad(V(.235, s * .085 - .05, .01), (0, .1, 0), (0, 0, .1), (1, 0, 1), "AQUA" if (f + (s > 0)) & 1 else "TILE")
    else:
        for s in (1, -1):
            sub.dot(.19, s * eye, .035, "INK", 0, .3)
            if who in (DOCTOR, CLERK):
                sub.dot(.19, s * (eye + .05), .035, "STEEL", 4, .3)
    if who == DOCTOR:
        sub.dot(.19, 0, .05, "STEEL", 4, .3)
    if who in (GUEST,):
        sub.line((.2, -.06, -.06), (.2, .06, -.06), "HAIR", 0, .3)
    if ill == 8:                                # the smile is in upside down
        for y, z in ((-.1, -.13), (-.06, -.09), (-.02, -.075), (.02, -.075), (.06, -.09), (.1, -.13)):
            sub.dot(.19, y, z, "RED", 1, .3)
    elif ill == 12:                             # a stiff upper lip
        sub.box(.13, -.11, -.105, .12, .22, .065, "PINK")
    elif ill == 13:                             # a tongue in a knot
        sub.rod((.17, 0, -.09), (.27, .05, -.12), .045, "RED"), sub.rod((.27, .05, -.12), (.28, -.05, -.17), .045, "RED"), sub.rod((.28, -.05, -.17), (.27, .03, -.26 - .03 * (f & 1)), .045, "RED", .05)
    elif ill == 1:                              # the frog looks out
        sub.ball(.2, 0, -.06, .1, "GREEN", .085, .12)
        for s in (1, -1):
            sub.ball(.2, s * .07, .04, .045, "GREEN"), sub.dot(.25, s * .07, .05, "YELLOW", 5, .3)
    elif pose == HAPPY:
        for y, z in ((-.06, -.08), (-.02, -.1), (.02, -.1), (.06, -.08)):
            sub.dot(.19, y, z, "RED", 1, .3)
    elif ill != WELL and who < 2:
        sub.dot(.19, .03, -.1, "SKIN", 0, .3), sub.dot(.19, -.02, -.1, "SKIN", 0, .3)
    if ill == 5:                                # head in the clouds
        for i, (x, y, z, q) in enumerate(((0, 0, .2, .2), (.05, .2, .15, .16), (.05, -.2, .14, .17), (-.18, .07, .17, .16), (.18, .03, .22, .13), (-.05, .32, .12, .1), (0, -.33, .11, .1))):
            sub.ball(x, y, z + .06 + .012 * ((i + f) % 3), q, "WHITE" if i % 3 else "GREY", q * .8)
        for i in range(5):
            sub.dot(.12, -.28 + i * .14, .0 - ((f * 2 + i * 3) % 8) * .05, "BLUE", 3, 1)
    if ill == 3:                                # marbles
        for i in range(5):
            th = i * 1.26 + f * .4
            m.ball(.34 * math.cos(th), .34 * math.sin(th), .055 + .1 * abs(math.sin(f * .8 + i * 2)), .055, ("BLUE", "RED", "GREEN", "YELLOW", "AQUA")[i])
        sub.ball(-.02, .2, .03, .05, "BLUE"), sub.ball(.0, -.2, .05, .05, "RED")
    if ill == 7:                                # a bonnet, and what is in it
        sub.ball(-.02, 0, .09, .215, "YELLOW", .17), sub.drum(0, 0, .09, .29, .03, "YELLOW"), sub.line((.24, -.12, .12), (.24, .12, .12), "RED", 2, .4)
        for i in range(5):
            th = i * 1.256 + f * .8
            x, y, z = .36 * math.cos(th), .36 * math.sin(th), .2 + .1 * math.sin(th * 2 + i)
            sub.dot(x, y, z, "INK", 0, 2), sub.dot(x, y + .05, z, "YELLOW", 4, 2), sub.dot(x, y, z + .05, "WHITE", 5, 2)
    sub.turn(rz((-30 if not back else 8) * D)).turn(H).move(*hc)          # he looks round at us
    m.put(sub)
    if ill == 2:                                # pins, and needles
        for i in range(17):
            th, z = i * 2.4, .18 + i * .068
            r0 = .15 if z < 1.0 else .19
            d = V(math.cos(th), math.sin(th), .12)
            a0 = V(P[0], P[1], z) + d * r0
            m.line(a0, a0 + d * .15, "STEEL", 4, .3), m.dot(*(a0 + d * .17), "RED" if i % 2 else "WHITE", 3, .4)
    if ill == 6:                                # a chip
        c = chest + T @ V(0, .2, .09)
        m.box(c[0] - .16, c[1] - .07, c[2], .32, .14, .13, "YELLOW", "YELLOW")
    if ill == 9:                                # a battery, flat
        c = chest + T @ V(-.2, 0, -.08)
        m.box(c[0] - .11, c[1] - .13, c[2] - .15, .13, .26, .34, "DARK", "STEEL")
        m.box(c[0] - .115, c[1] - .13, c[2] - .15, .136, .262, .07, "RED")
    if who == DOCTOR:
        for s in (1, -1):
            m.line(chest + T @ V(.1, s * .09, .1), chest + T @ V(.17, s * .05, -.04), "INK", 1, .3)
        m.dot(*(chest + T @ V(.18, 0, -.08)), "STEEL", 5, .3)
    if nurse:
        for t in np.linspace(0, 1, 6):
            m.ball(.055 + .02 * t + T[0, 2] * .3 * (1 - t), 0, P[2] + .27 - .46 * t, .12 + .035 * t, "WHITE", .06, .115 + .05 * t)
        m.dot(*(chest + T @ V(.2, .04, -.02)), "RED", 2, .4)
    if who == PORTER:
        m.line(P + V(.15, -.16, .0), P + V(.15, .16, .0), "WOOD", 1, .3)
    if who == GUEST:
        m.line(chest + T @ V(.19, 0, .06), chest + T @ V(.19, 0, -.16), "RED", 3, .3)
        if pose in (WALK, STAND):
            m.box(.2, -.2, .62 + bob, .03, .24, .28, "WOOD", right="CREAM")
    if who == CLERK:
        m.dot(*(chest + T @ V(.19, .06, -.02)), "YELLOW", 4, .3)
    if pose == LIE:
        m.move(0, 0, -hipz), m.turn(ry(-90 * D)), m.move(0, 0, .0)
        return m.turn(rz(90 * D if not back else -90 * D))
    if pose == SIT:
        m.move(0, 0, -.3 + .06)
    return m.turn(rz((90 if not back else -90) * D))


def goose(f, honk=False, back=False):
    m = Model()
    a = f * math.pi / 2
    for s in (1, -1):
        q = .09 * math.sin(a) * s
        m.rod((0, s * .07, .2), (q, s * .07, .03), .022, "ORANGE"), m.box(q - .02, s * .07 - .045, .0, .13, .09, .025, "ORANGE")
    b = .015 * abs(math.cos(a))
    m.ball(0, 0, .32 + b, .25, "WHITE", .17, .17), m.rod((-.18, 0, .36 + b), (-.32, 0, .46 + b), .07, "WHITE", .02)
    for s in (1, -1):
        m.ball(-.04, s * .14, .35 + b, .18, "GREY", .11, .06)
    n = V(.34, 0, .62 + b) if honk else V(.2, 0, .82 + b)
    m.rod((.17, 0, .38 + b), n, .065, "WHITE", .052), m.ball(*(n + V(.02, 0, .03)), .085, "WHITE")
    m.rod(n + V(.09, 0, .02), n + V(.2, 0, .03 if honk else 0), .035, "ORANGE", .02)
    if honk:
        m.rod(n + V(.09, 0, -.03), n + V(.17, 0, -.07), .025, "ORANGE", .015)
    for s in (1, -1):
        m.dot(*(n + V(.06, s * .07, .06)), "INK", 0, .3)
    return m.turn(rz((90 if not back else -90) * D))


def cat(f, pose="walk", back=False):
    """Edwin: black, with a white spot under his neck"""
    m = Model()
    a = f * math.pi / 3
    if pose == "sleep":
        b = .012 * f
        m.ball(0, 0, .11, .24, "INK", .13 + b, .2), m.ball(.16, .1, .13, .11, "INK"), m.ball(.1, -.16, .07, .1, "INK", .06)
        for s in (1, -1):
            m.rod((.15 + s * .05, .1, .2), (.15 + s * .06, .1, .27), .035, "INK", .01)
        m.dot(.24, .14, .08, "WHITE", 5, .5)
        return m.turn(rz((90 if not back else -90) * D))
    for x, s, k in ((.15, 1, 0), (.15, -1, math.pi), (-.16, 1, math.pi), (-.16, -1, 0)):
        q = .09 * math.sin(a + k) if pose == "walk" else 0
        m.rod((x, s * .065, .2), (x + q, s * .065, .03), .04, "INK", .035)
    b = .01 * math.sin(a * 2)
    m.rod((-.17, 0, .25 + b), (.16, 0, .26 + b), .1, "INK", .095)
    m.rod((-.24, 0, .28), (-.36, 0, .42), .035, "INK"), m.rod((-.36, 0, .42), (-.33 + .03 * math.sin(a), .03 * math.cos(a), .6), .035, "INK", .025)
    m.ball(.27, 0, .4 + b, .115, "INK")
    for s in (1, -1):
        m.rod((.26, s * .06, .47 + b), (.25, s * .08, .56 + b), .04, "INK", .01), m.dot(.38, s * .05, .42 + b, "YELLOW", 4, .3)
    m.ball(.25, 0, .27 + b, .055, "WHITE")
    return m.turn(rz((90 if not back else -90) * D))
