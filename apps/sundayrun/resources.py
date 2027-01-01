"""The Sunday Run's resources (original); tools/mkapp.py runs it."""
import math
import os
import re
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSu"
NAME = "The Sunday Run"
TAU = 2 * math.pi


def fade(t, a, d, secs):
    return min(t / a, 1) * min(max(0, secs - t) / d, 1)


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2, .3, .6), (3.01, .18, .3))) * min(t / .002, 1)


def notes(ns, d, loud):
    return lambda t: loud * sum(bell(t - s, f, d) for s, f in ns if t >= s)


def screech(t):                                 # rubber, and a good deal of it
    return .30 * fade(t, .03, .25, .62) * (math.sin(TAU * (1180 - 260 * t) * t + 5 * math.sin(TAU * 71 * t)) * .6 + math.sin(TAU * (1540 - 420 * t) * t + 3 * math.sin(TAU * 53 * t)) * .4 + _noise() * .55)


def overdrive(t):                               # it takes a breath, and goes
    u = min(t / .9, 1)
    return fade(t, .01, .5, 1.1) * (.34 * _noise() * (1 - .6 * u) + .34 * math.sin(TAU * (70 * t + 95 * t * t)) + .16 * math.sin(TAU * (210 * t + 420 * t * t)))


def past(t):                                    # somebody else's mirror goes by
    k = math.exp(-((t - .16) / .09) ** 2)
    return k * (.42 * _noise() + .3 * math.sin(TAU * (520 * t - 560 * t * t)))


def thud(t):
    return .75 * _env(t, .001, .07) * math.sin(TAU * (120 * t - 190 * t * t)) + .4 * _env(t, .0006, .018) * _noise()


def crunch(t):
    return .6 * _env(t, .001, .1) * math.sin(TAU * (96 * t - 90 * t * t)) + .4 * _env(t, .001, .12) * _noise() + sum(.2 * _env(t - s, .0008, .03) * math.sin(TAU * f * (t - s)) for s, f in ((.05, 2300), (.12, 1700), (.21, 2700), (.33, 2000)) if t >= s)


def landing(t):                                 # both axles, and the springs after
    return .8 * _env(t, .001, .09) * math.sin(TAU * (78 * t - 70 * t * t)) + .3 * _env(t, .001, .03) * _noise() + (.25 * _env(t - .07, .002, .1) * math.sin(TAU * (210 + 60 * math.sin(TAU * 14 * t)) * t) if t > .07 else 0)


def siren(t):                                   # two notes, by somebody who enjoys it
    f = 740 if t % .5 < .25 else 587
    return .2 * fade(t, .02, .12, 1.0) * (math.sin(TAU * f * t) + .35 * math.sin(TAU * 2 * f * t) + .2 * math.sin(TAU * 3 * f * t))


def fine(t):
    f = (233.1, 220, 207.7, 196)[min(int(t / .16), 3)]
    return .3 * fade(t, .01, .25, .95) * sum(math.sin(TAU * f * k * t + .2 * math.sin(TAU * 6 * t) * (t > .48)) / k for k in range(1, 6)) * .7


def miaow(t):
    u = t / .5
    f = 520 + 260 * math.sin(math.pi * min(u, 1)) - 120 * u
    return .3 * fade(t, .05, .15, .5) * sum(a * math.sin(TAU * f * k * t) for k, a in ((1, 1), (2, .5), (3, .55 * math.sin(math.pi * u)), (4, .2)))


C, E, G, A, B, C2, D2, E2, G2, A2, C3 = 523.25, 659.25, 783.99, 880.0, 987.77, 1046.5, 1174.7, 1318.5, 1568.0, 1760.0, 2093.0
SOUNDS = [(screech, .62), (overdrive, 1.1), (past, .34), (thud, .2), (crunch, .5), (notes([(0, E2), (.05, A2)], .09, .2), .3), (notes([(0, A), (.09, C2 * 1.0595), (.18, E2), (.3, A2)], .22, .24), .9),
          (landing, .35), (siren, 1.0), (notes([(0, E), (.07, A), (.14, C2 * 1.0595), (.21, E2)], .14, .24), .6), (fine, .95), (notes([(0, A)], .07, .34), .16), (notes([(0, D2)], .035, .24), .09),
          (notes([(0, A), (.06, E2)], .08, .24), .26), (miaow, .5), (notes([(0, E2), (.05, G2)], .07, .22), .22)]


def motor():                                    # one turn of a V6, over and over: six bangs, no two alike
    import numpy as np
    rate, n = 22050, 22050 * 6 // 384
    t = np.arange(n * 4) / (n * 4)              # four of its own, so that it burbles
    x = np.zeros(n * 4)
    rng = np.random.RandomState(6)
    for k, a in ((3, .55), (6, 1), (9, .5), (12, .62), (18, .36), (24, .2), (30, .12), (1, .12), (2, .16), (4, .2), (15, .2)):
        x += a * np.sin(TAU * k * t + rng.uniform(0, TAU))
    x = np.tanh(1.5 * x)
    a = np.tile((128 + 84 * x / np.abs(x).max()).astype(np.uint8), 4)
    return struct.pack(">IIIIIBB", 0, len(a), rate << 16, 0, len(a), 0, 47) + a.tobytes()


def resources(rf, r):
    import art
    import music
    where = os.path.join(HERE, "..", "..", "build", "sundayrun")
    art.make(where)
    version = re.search(r'VERSION_ "([0-9.]+)"', open(os.path.join(HERE, "edition.h")).read()).group(1)
    appres.standard(rf, r, NAME, CREATOR, version,
                    "A borrowed sports car, a cat, and five stretches of road before tea. \xa9 2027 Indigo Computers. All rights reserved.",
                    [("Game", ["Title Screen", "Pause", "-", "How to Drive", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.sundayrun_app(), (960, 540), 24576, snds=[(200 + k, f, s) for k, (f, s) in enumerate(SOUNDS)])
    rf.add(b"NfSa", 128, zlib.compress(open(os.path.join(where, "art.bin"), "rb").read(), 9))
    rf.add(b"NfSa", 129, zlib.compress(open(os.path.join(where, "letters.bin"), "rb").read(), 9))
    for k, n in enumerate(music.NAMES):
        rf.add(b"NfTm", 128 + k, open(os.path.join(HERE, "music", n + ".mp3"), "rb").read())
    rf.add(b"NfTm", 160, motor())
