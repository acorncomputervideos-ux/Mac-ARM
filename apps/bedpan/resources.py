"""Bedpan Alley's resources (original); tools/mkapp.py runs it. The sounds
are made here, each a function of time; the pictures are art/bedpan's."""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfBp"
NAME = "Bedpan Alley"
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


def machine(t):                                 # it hums, it bubbles, it goes ding
    w = .1 * math.sin(TAU * (90 + 50 * min(t, .6)) * t) * min(t / .05, 1, max(0, .9 - t) / .1)
    for s, f in ((.1, 500), (.22, 640), (.31, 420), (.43, 760), (.56, 560), (.66, 820)):
        if t >= s:
            u = t - s
            w += .2 * _env(u, .002, .03) * math.sin(TAU * (f * u + 2400 * u * u))
    return w + (.22 * bell(t - .85, 1976, .2) if t > .85 else 0)


def boing(t):
    return .45 * math.exp(-t / .22) * math.sin(TAU * 170 * t + 5 * math.sin(TAU * 15 * t) * math.exp(-t / .15)) * min(t / .004, 1)


SOUNDS = [(click, .09), (build, .5), (till, .5), (notes([(0, 784), (.09, 988), (.18, 1175), (.27, 1568)], .22, .22), .8), (failed, 1.15), (notes([(0, 1319), (.14, 1047)], .3, .26), .8), (honk, .52), (bang, .8),
          (notes([(0, 1047), (.07, 1319), (.14, 1568), (.21, 2093), (.35, 2637)], .3, .2), 1.), (no, .3), (pop, .12), (purr, 1.1), (machine, 1.3),
          (notes([(0, 523), (0, 659), (.16, 659), (.16, 784), (.32, 784), (.32, 1047), (.52, 1047), (.52, 1319), (.52, 784), (.52, 2093)], .55, .15), 1.9), (boing, .6)]


def resources(rf, r):
    version = re.search(r'VERSION_ "([0-9.]+)"', open(os.path.join(HERE, "edition.h")).read()).group(1)
    appres.standard(rf, r, NAME, CREATOR, version,
                    "Hospitals, and everything that is the matter with them. \xa9 2027 Indigo Computers.",
                    [("Game", ["Title Screen", "-", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds", "-", "Low Walls"])],
                    icons.bedpan_app(), (960, 540), 24576, snds=[(200 + k, f, s) for k, (f, s) in enumerate(SOUNDS)])
    rf.add(b"BpPi", 128, open(os.path.join(HERE, "..", "..", "art", "bedpan", "pics.bin"), "rb").read())
    for k, n in enumerate(("front", "rounds")):
        rf.add(b"BpTm", 128 + k, open(os.path.join(HERE, "music", n + ".mp3"), "rb").read())
