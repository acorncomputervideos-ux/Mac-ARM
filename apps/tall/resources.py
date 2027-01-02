"""Must Be This Tall's resources (original); tools/mkapp.py runs it. The sounds
are made here, each a function of time; the pictures are art/tall's."""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfMt"
NAME = "Must Be This Tall"
TAU = 2 * math.pi


def tin(t, f=1700, k=.09):                      # something enamelled is put down
    return sum(a * math.exp(-t / (k * d)) * math.sin(TAU * f * m * t) for m, a, d in ((1, .5, 1), (2.76, .3, .6), (5.4, .2, .3)))


def bell(t, f, k=.3):
    return math.exp(-t / k) * (math.sin(TAU * f * t) + .35 * math.exp(-t / .08) * math.sin(TAU * f * 3.01 * t)) * min(t / .002, 1)


def notes(ns, k=.3, loud=.3):
    return lambda t: sum(loud * bell(t - s, f, k) for s, f in ns if t >= s)


def click(t):
    return .4 * tin(t, 2100, .02) + .2 * _env(t, .0005, .004) * _noise()


def build(t):                                   # two knocks of a hammer, and it is up
    return sum(a * (_env(t - s, .0006, .05) * math.sin(TAU * (f - 200 * (t - s)) * (t - s)) + .4 * _env(t - s, .0005, .014) * _noise()) for s, f, a in ((0, 320, .5), (.12, 260, .6), (.24, 180, .8)) if t >= s)


def till(t):
    return .3 * _env(t, .001, .03) * _noise() + (.3 * bell(t - .07, 2637, .2) + .12 * bell(t - .07, 5274, .1) if t > .07 else 0)


def failed(t):                                  # a horn with its hand over its mouth
    w = 0
    for s, f, d in ((0, 233, .24), (.26, 220, .24), (.52, 208, .6)):
        if s <= t < s + d:
            u = t - s
            g = f * (1 + .02 * math.sin(TAU * 6 * u) * (d > .3))
            m = .5 + .5 * math.sin(TAU * 3.2 * u - 1)
            w += .24 * min(u / .02, 1, (d - u) / .06) * sum(math.sin(TAU * g * k * t) / k * (1 if k < 3 else m) for k in range(1, 9))
    return w


def honk(t):
    w = 0
    for s, d, f in ((0, .17, 430), (.24, .26, 400)):
        if s <= t < s + d:
            u = (t - s) / d
            g = f * (1 + .22 * math.sin(math.pi * u) - .1 * u)
            w += .34 * min(u / .08, 1, (1 - u) / .2) * sum(math.sin(TAU * g * k * t) * a for k, a in ((1, .5), (2, .9), (3, 1), (4, .6), (5, .5), (6, .25)))
    return w * .6


def bang(t):
    return .8 * _env(t, .001, .1) * math.sin(TAU * (140 * t - 150 * t * t)) + .6 * _env(t, .0005, .1) * _noise() + sum(.2 * tin(t - s, f, .1) for s, f in ((.16, 900), (.25, 1400), (.31, 700), (.4, 1150)) if t > s)


def no(t):                                      # two soft knocks on wood
    return sum(.5 * _env(t - s, .001, .045) * math.sin(TAU * f * (t - s)) for s, f in ((0, 220), (.1, 165)) if t >= s)


def pop(t):
    return .6 * _env(t, .001, .05) * math.sin(TAU * (380 * t + 2600 * t * t))


def purr(t):
    beat = .5 + .5 * math.sin(TAU * 24 * t)
    swell = math.sin(math.pi * min(t / 1.1, 1)) ** .6
    return .5 * swell * beat * (.6 * math.sin(TAU * 62 * t) + .4 * math.sin(TAU * 124 * t) + .3 * math.sin(TAU * 186 * t) + .18 * _noise())


def scream(t):                                  # several people going down something, a little way off
    w = 0
    for s, f, d, k in ((0, 880, 1.1, 1), (.05, 1040, 1., .8), (.09, 740, 1.2, .9), (.14, 1240, .9, .5)):
        if s <= t < s + d:
            u = (t - s) / d
            g = f * (1.18 - .5 * u * u + .12 * math.sin(math.pi * min(u * 3, 1)))
            v = 1 + .018 * math.sin(TAU * (6.5 + k) * t)
            ph = TAU * f * (t - s) * (1.18 - .1667 * u * u) + 3 * math.sin(TAU * (6.5 + k) * t) * .3
            w += .12 * k * min(u / .08, 1) * (1 - u) ** .7 * (math.sin(ph) + .5 * math.sin(2 * ph) + .3 * math.sin(3 * ph) * v + .12 * _noise())
    return w


def gong(t):                                    # the bell at the top of the hammer thing
    return .3 * sum(a * math.exp(-t / k) * math.sin(TAU * f * t) for f, a, k in ((988, 1, .5), (2370, .5, .3), (3900, .25, .12), (1480, .3, .2))) * min(t / .001, 1)


def sick(t):
    w = 0
    for s, f, d in ((0, 150, .2), (.24, 120, .34)):
        if s <= t < s + d:
            u = (t - s) / d
            g = f * (1 + .5 * math.sin(math.pi * u))
            w += .5 * math.sin(math.pi * u) ** .5 * (.5 + .5 * math.sin(TAU * 31 * t)) * (sum(math.sin(TAU * g * k * t) / k for k in range(1, 6)) * .5 + .35 * _noise())
    for s in (.5, .56, .65):
        if t > s:
            w += .3 * _env(t - s, .002, .03) * math.sin(TAU * (700 - 900 * (t - s)) * (t - s))
    return w * .7


def gull(t):
    w = 0
    for s, d, f in ((0, .34, 1250), (.4, .2, 1350), (.64, .18, 1300), (.86, .16, 1220)):
        if s <= t < s + d:
            u = (t - s) / d
            ph = TAU * f * ((t - s) - .12 * d * u * u * u + .1 * d * math.sin(math.pi * u) / math.pi)
            w += .16 * min(u / .12, 1, (1 - u) / .25) * (math.sin(ph) + .7 * math.sin(2 * ph) + .5 * math.sin(3 * ph) + .15 * _noise())
    return w


def rail(t):                                    # a length of it is dropped on, and bolted
    return .7 * tin(t, 620, .1) + .5 * _env(t, .0006, .05) * math.sin(TAU * 130 * t) + (.35 * tin(t - .13, 1500, .03) if t > .13 else 0) + (.35 * tin(t - .2, 1600, .03) if t > .2 else 0)


def rocket(t):                                  # up, and bang, and bits
    w = .22 * min(t / .05, 1) * max(0, 1 - t / .5) * (math.sin(TAU * (900 * t + 1100 * t * t) + 2 * math.sin(TAU * 23 * t)) + .4 * _noise()) if t < .5 else 0
    if t > .55:
        u = t - .55
        w += .8 * _env(u, .001, .13) * _noise() + .7 * _env(u, .001, .16) * math.sin(TAU * (80 * u - 60 * u * u * (u < .5)))
        w += .5 * math.exp(-u / .5) * (_noise() if _noise() > .93 else 0)
    return w


def boing(t):
    return .45 * math.exp(-t / .22) * math.sin(TAU * 170 * t + 5 * math.sin(TAU * 15 * t) * math.exp(-t / .15)) * min(t / .004, 1)


SOUNDS = [(click, .09), (build, .5), (till, .5), (scream, 1.35), (gong, 1.), (notes([(0, 1319), (.14, 1047)], .3, .26), .8), (honk, .52), (bang, .8),
          (notes([(0, 1047), (.07, 1319), (.14, 1568), (.21, 2093), (.35, 2637)], .3, .2), 1.), (no, .3), (pop, .12), (purr, 1.1), (sick, .8),
          (notes([(0, 523), (0, 659), (.16, 659), (.16, 784), (.32, 784), (.32, 1047), (.52, 1047), (.52, 1319), (.52, 784), (.52, 2093)], .55, .15), 1.9), (boing, .6), (gull, 1.05), (rail, .5), (rocket, 1.7), (failed, 1.15)]


def resources(rf, r):
    version = re.search(r'VERSION_ "([0-9.]+)"', open(os.path.join(HERE, "edition.h")).read()).group(1)
    appres.standard(rf, r, NAME, CREATOR, version,
                    "A seaside park, and everybody who was sick in it. \xa9 2027 Indigo Computers.",
                    [("Game", ["Title Screen", "-", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.tall_app(), (960, 540), 24576, snds=[(200 + k, f, s) for k, (f, s) in enumerate(SOUNDS)])
    rf.add(b"MtPi", 128, open(os.path.join(HERE, "..", "..", "art", "tall", "pics.bin"), "rb").read())
    for k, n in enumerate(("front", "prom")):
        rf.add(b"MtTm", 128 + k, open(os.path.join(HERE, "music", n + ".mp3"), "rb").read())
