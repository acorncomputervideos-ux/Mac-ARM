"""VECTOR's resources (original); tools/mkapp.py runs it.

VECTOR has no words, so it has these: each thing it says is a few syllables,
and each syllable a note that slides, sung by something between a whistle and
a kazoo. Everything else in the four worlds is tuned to go with the music."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfVE"
NAME = "VECTOR"
TAU = 2 * math.pi


def says(parts, loud=.42, wob=0, rate=24):
    """What VECTOR says. parts: (when, how long, from this note, to that one, how open its mouth is)."""
    def at(t):
        v = 0
        for s, d, a, b, w in parts:
            u = t - s
            if not 0 <= u < d:
                continue
            q, k = u / d, math.log(b / a)
            ph = TAU * a * (d / k * (math.exp(k * q) - 1) if abs(k) > 1e-6 else u)
            if wob:
                ph += wob * math.sin(TAU * rate * u)
            e = min(u / .008, 1) * min((d - u) / .025, 1) * (1 - .3 * q)
            m = w * math.sin(math.pi * min(q * 1.2, 1))            # wah
            v += e * (math.sin(ph) + m * .5 * math.sin(2 * ph) + m * .42 * math.sin(3 * ph) + m * m * .2 * math.sin(5 * ph))
        return loud * v / 1.5
    return at


def notes(ns, d, loud, bright=.3):              # small bells
    def at(t):
        v = 0
        for s, f in ns:
            if t >= s:
                u = t - s
                v += _env(u, .002, d) * (math.sin(TAU * f * u) + bright * _env(u, .001, d * .4) * math.sin(TAU * f * 3.01 * u) + .12 * math.sin(TAU * f * 2 * u))
        return loud * v
    return at


def thump(f, d, loud, smack):
    return lambda t: loud * (_env(t, .001, d) * math.sin(TAU * (f * t + f * 1.5 / 50 * (1 - math.exp(-t * 50)))) + smack * _env(t, .0005, .02) * _noise() + .3 * smack * _env(t, .001, .07) * _noise())


def also(*fs):
    return lambda t: sum(f(t) for f in fs)


def after(s, f):
    return lambda t: f(t - s) if t >= s else 0


def servo(a, b, d, loud):                       # a small motor, going from here to there
    def at(t):
        if t >= d:
            return 0
        ph = TAU * (a * t + (b - a) * t * t / (2 * d))
        return loud * min(t / .01, 1) * min((d - t) / .02, 1) * (math.sin(ph) + .5 * math.sin(2 * ph) + .35 * math.sin(3 * ph)) * (.75 + .25 * math.sin(TAU * 55 * t))
    return at


def rush(d, loud, f0, f1):
    return lambda t: 0 if t >= d else loud * math.sin(math.pi * t / d) * (_noise() * .7 + .3 * math.sin(TAU * (f0 + (f1 - f0) * t / d / 2) * t))


def swish(at, loud, d=.018):                    # blades and grains: noise without its top or its bottom
    held = [0., 0.]

    def f(t):
        n = _noise()
        held[0] += (n - held[0]) * .5
        held[1] += (held[0] - held[1]) * .12
        return loud * sum(_env(t - s, .006, d) for s in at if t >= s) * (held[0] - held[1]) * 1.6
    return f


def clank(f, d, loud):
    return lambda t: loud * sum(_env(t, .0008, d / (1 + k * .5)) * math.sin(TAU * f * m * t) * g for k, (m, g) in enumerate(((1, 1), (2.76, .6), (5.4, .4), (8.9, .2)))) + loud * .4 * _env(t, .0005, .01) * _noise()


def grind(f, d, loud, wob=9):
    return lambda t: 0 if t >= d else loud * min(t / .03, 1) * min((d - t) / .1, 1) * (sum(math.sin(TAU * f * m * t) / m for m in range(1, 7)) * (.7 + .3 * math.sin(TAU * wob * t)) + .3 * _noise())


def rolling(d, loud, f, bumps):                 # iron on iron, coming up and going away again, so that one runs into the next
    held = [0., 0.]

    def at(t):
        if t >= d:
            return 0
        n = _noise()
        held[0] += (n - held[0]) * .09
        held[1] += (n - held[1]) * .4
        v = held[0] * 1.9 + .22 * math.sin(TAU * f * t + 1.3 * math.sin(TAU * 7.3 * t)) + .05 * math.sin(TAU * f * 5.1 * t) * held[1]
        for s in bumps:
            if t >= s:
                v += .5 * _env(t - s, .001, .022) * (held[1] + math.sin(TAU * 210 * (t - s))) + .10 * _env(t - s, .001, .05) * math.sin(TAU * 1240 * (t - s))
        return loud * v * math.sin(math.pi * t / d) ** .8
    return at


def pulse(t):                                   # its own light, let out
    d = .55
    if t >= d:
        return 0
    f = 1250 * math.exp(-t * 3.4)
    return .4 * min(t / .006, 1) * (1 - t / d) ** 1.3 * (math.sin(TAU * 1250 / 3.4 * (1 - math.exp(-t * 3.4))) + .5 * math.sin(TAU * f * 1.5 * t) * .4 + .15 * _noise())


def splash(t):
    return .5 * _env(t, .004, .12) * _noise() + .2 * _env(t, .002, .1) * math.sin(TAU * (300 + 1400 * t) * t) + (.16 * _env(t - .14, .002, .05) * math.sin(TAU * (700 + 2600 * (t - .14)) * (t - .14)) if t > .14 else 0)


def null(t):                                    # it speaks, politely, from a long way down
    return .2 * min(t / .006, 1) * max(0, 1 - t / .07) * (math.sin(TAU * 118 * t) + .6 * math.sin(TAU * 177.5 * t) + .3 * math.sin(TAU * 354 * t) * math.sin(TAU * 31 * t))


C4, D4, E4, F4, G4, A4, B4 = 261.63, 293.66, 329.63, 369.99, 392., 440., 493.88     # the scale of D, which VECTOR's tune is in
D5, E5, F5, G5, A5, B5, C6, D6, E6, F6, A6, D7 = 587.33, 659.26, 739.99, 783.99, 880., 987.77, 1108.7, 1174.7, 1318.5, 1480., 1760., 2349.3

SOUNDS = [                                      # in the order of game.h
    (says([(0, .13, 420, 1050, .5)], .34), .14),                                                             # jump: hup
    (also(says([(0, .07, 620, 900, .4), (.075, .13, 800, 1750, .6)], .34)), .21),                            # and again: hup-pip
    (also(thump(150, .04, .32, .5), servo(520, 340, .07, .1)), .12),                                         # down
    (also(thump(260, .012, .14, .9), after(.012, servo(760, 900, .035, .045))), .055),                       # a step: tick, zz
    (also(rush(.26, .36, 300, 900), servo(300, 760, .25, .12)), .27),                                        # spin
    (also(rush(.3, .42, 200, 1200), says([(0, .16, 500, 1500, .7)], .24)), .31),                             # dash
    (also(thump(72, .16, .75, .7), clank(196, .12, .16)), .42),                                              # pound
    (pulse, .56),
    (notes([(0, D6), (.045, A6)], .09, .24), .26),                                                           # crystal
    (notes([(0, D5), (.07, F5), (.14, A5), (.21, D6)], .16, .24), .6),                                       # cell
    (notes([(0, D5), (.09, A5), (.22, F5), (.35, A5), (.44, B5), (.53, D6)], .3, .24, .5), 1.2),             # record: its tune
    (also(notes([(0, D5), (.1, F5), (.2, A5), (.3, D6), (.42, A5), (.52, D6), (.62, F6)], .32, .2, .4), after(.62, notes([(0, D5), (0, A5)], .4, .13))), 1.6),
    (notes([(0, A5), (.09, D6), (.18, E6)], .2, .24), .6),                                                   # beacon
    (also(notes([(0, D5), (.12, A5), (.3, F5), (.48, A5), (.6, B5), (.72, D6), (.72, F5)], .35, .22, .4), after(.1, rush(.9, .1, 300, 1500))), 1.5),
    (also(clank(330, .09, .36), rush(.16, .3, 800, 200)), .26),                                              # hurt
    (servo(900, 130, .6, .16), .62),                                                                         # fall
    (lambda t: .42 * _env(t, .002, .2) * math.sin(TAU * (190 * t + 620 * t * t) + 3.2 * math.sin(TAU * 21 * t) * math.exp(-t * 7)), .5),           # spring: boing
    (also(thump(340, .05, .5, .6), clank(740, .06, .18)), .2),                                               # bonk
    (clank(420, .16, .42), .4),
    (also(thump(170, .06, .5, 1), after(.04, thump(230, .04, .3, 1)), after(.09, thump(140, .04, .2, 1))), .3),      # crate
    (also(clank(620, .04, .3), after(.07, notes([(0, A5)], .1, .2))), .3),                                   # switch
    (also(grind(74, .6, .13), after(.52, thump(90, .1, .6, .5))), .85),                                      # gate
    (notes([(0, D4), (.13, C4)], .14, .3, .8), .42),                                                         # wrong
    (lambda t: .5 * sum(_env(t - s, .0006, .02) * _noise() for s in (0, .05, .08, .15, .18, .25) if t >= s), .32),   # cracking
    (splash, .4),
    (lambda t: .34 * math.sin(math.pi * min(t / .2, 1)) ** 2 * _noise() * (.5 + .5 * math.sin(TAU * 17 * t)), .21),  # swimming
    (also(servo(1300, 380, .14, .2), rush(.12, .2, 900, 300)), .16),                                         # shot
    (also(grind(52, .9, .24, 13), grind(77.5, .9, .1, 7)), .92),                                             # something large
    (also(clank(130, .3, .4), after(.2, clank(98, .4, .5)), grind(49, .9, .1)), 1.1),                        # ... and here it is
    (also(thump(56, .3, .8, 1), lambda t: .4 * _env(t, .002, .25) * _noise()), .8),
    (lambda t: .26 * math.sin(math.pi * min(t / .7, 1)) * (math.sin(TAU * (160 * t + 260 * t * t)) + math.sin(TAU * (240 * t + 390 * t * t)) * .7), .71),       # up is somewhere else
    (notes([(0, D6)], .03, .16), .07),
    (notes([(0, A5), (.06, D6)], .09, .2), .24),
    (notes([(0, E4), (.08, D4)], .1, .26, .7), .26),
    (says([(0, .08, 1180, 1760, .3), (.1, .07, 1480, 1480, .3), (.19, .14, 1760, 2350, .4)], .34), .34),     # chirp: hello
    (says([(0, .22, 880, 700, .5), (.25, .4, 740, 415, .8)], .36, .35, 7), .66),                             # sad: aww
    (says([(0, .08, 590, 880, .7), (.09, .08, 740, 1110, .7), (.18, .08, 880, 1320, .7), (.28, .3, 1175, 2350, .9)], .38, .3, 18), .6),              # cheer: wah-ha-ha-heee
    (says([(0, .1, 640, 600, .8), (.13, .22, 620, 1500, .9)], .34), .36),                                    # huh?
    (says([(0, .06, 1300, 1900, 1), (.07, .24, 1500, 520, 1)], .4, .6, 31), .32),                            # ow!
    (says([(0, .5, 500, 2100, .7), (.5, .16, 2100, 1700, .5)], .32, .5, 13), .67),                           # wheeee
    (says([(k * .085, .06, f, f * 1.28, .6) for k, f in enumerate((1100, 1320, 1180, 1480, 1320))], .32), .43),      # giggle
    (null, .075),
    (notes([(0, A6)], .02, .13), .045),
    (also(notes([(0, D5), (0, A5), (.11, D6), (.11, F5)], .4, .19, .4), thump(110, .06, .3, .3)), .8),       # and the verdict
    (also(thump(44, .42, .95, .8), clank(82, .5, .34), clank(123, .3, .2), rush(.5, .22, 90, 40)), 1.1),     # a name, in letters of iron
    (also(rush(.2, .3, 1500, 700), servo(980, 640, .19, .1)), .21),                                          # heels
    (says([(0, .42, 420, 900, .9), (.42, .6, 900, 300, .7)], .3, .4, 5), 1.04),                              # yawn
    (also(says([(0, .5, 150, 215, .3)], .26, .8, 24), after(.62, says([(0, .5, 620, 380, .1)], .13))), 1.15),        # snore: grr, wheee
    (also(says([(0, .5, 700, 760, .5)], .26, 2.4, 15), rush(.5, .18, 500, 900)), .52),                       # brrrr
    (swish((0, .024, .05), .30), .12), (swish((0, .03, .062), .26), .13),                                    # on grass
    (also(thump(310, .010, .30, .9), swish((.012, .03), .07)), .075), (also(thump(270, .012, .30, .8), swish((.016, .035), .07)), .08),      # stone, with grit on it
    (also(thump(196, .034, .42, .35), thump(420, .014, .16, .2)), .13), (also(thump(172, .038, .42, .35), thump(380, .014, .16, .2)), .14),  # planks, hollow underneath
    (also(thump(240, .012, .2, .6), clank(523, .05, .13)), .16), (also(thump(220, .012, .2, .6), clank(466, .055, .13)), .17),               # iron
    (also(thump(500, .008, .16, .5), notes([(0, A5)], .05, .1, .6)), .13), (also(thump(460, .008, .16, .5), notes([(0, F5)], .05, .1, .6)), .13),    # glass, in tune
    (swish((0, .045), .3, .035), .15), (swish((0, .055), .28, .04), .16),                                    # sand
    (rolling(1.15, .3, 58, (.09, .31, .37, .62, .88)), 1.16), (rolling(1.2, .3, 52, (.17, .44, .7, .76, 1.0)), 1.21),       # wheels, never twice the same
    (also(thump(120, .06, .42, .8), clank(392, .16, .2), after(.045, clank(587, .1, .1)), swish((0, .05), .12)), .42),      # and down on the rails
] + [(notes([(0, f), (.045, f * 1.5)], .09, .24), .26) for f in (1318.5, 1480., 1568., 1760., 1975.5, 2217.5, 2349.3)]      # crystals and bonks, one after another: up the scale


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import levels
    import music
    import re
    version = re.search(r'VECTOR_VERSION "([0-9.]+)"', open(os.path.join(HERE, "edition.h")).read()).group(1)
    appres.standard(rf, r, NAME, CREATOR, version,
                    "VECTOR: Beyond the Grid. \xa9 2026 Indigo Computers. All rights reserved.",
                    [("Game", ["Title Screen", "Pause", "-", "How to Play\u2026", "Keys\u2026", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.vector_app(), (768, 480), 24576, snds=[(200 + k, f, s) for k, (f, s) in enumerate(SOUNDS)])
    rf.add(b"NfNa", 128, art.blob()[0])
    rf.add(b"NfLv", 128, levels.blob())
    rf.add(b"NfDm", 128, open(os.path.join(HERE, "demo.bin"), "rb").read())
    rf.add(b"NfFm", 128, open(os.path.join(HERE, "film.bin"), "rb").read())
    for k, layer, path in music.files():
        rf.add(b"NfTm", 128 + 4 * (k + 1) + layer, open(path, "rb").read())
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (156, 320, 176, 400), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 150, 404), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(188, 420, 129))
