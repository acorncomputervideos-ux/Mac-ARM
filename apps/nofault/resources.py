"""No Fault Found's resources (original); tools/mkapp.py runs it. Every sound
is what a computer of 1985 could make: one square wave, and hiss."""
import math
import os
import re
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfNo"
NAME = "No Fault Found"
TAU = 2 * math.pi


def sq(f, t):                                   # a small loudspeaker rounds the corners off
    return sum(math.sin(TAU * f * k * t) / k for k in (1, 3, 5, 7) if f * k < 9000)


def beeps(ns, loud=.2):                         # (from, pitch, for)
    return lambda t: sum(loud * sq(f, t) * min((t - s) / .002, 1, max(0, (s + d - t) / .004)) for s, f, d in ns if s <= t < s + d)


def key(t):
    return .5 * _env(t, .0005, .006) * _noise() + .3 * _env(t, .001, .012) * math.sin(TAU * 210 * t)


def bell(t):                                    # the one over the door
    return sum(.3 * math.exp(-(t - s) / .16) * sum(g * math.sin(TAU * f * (t - s)) for f, g in ((2093, 1), (3340, .6), (5270, .35))) * min((t - s) / .001, 1) for s in (0, .11, .3) if t >= s)


def ring(t):                                    # twice, as British telephones do
    on = t < .4 or .6 <= t < 1.0
    return .26 * on * (math.sin(TAU * 1340 * t) + math.sin(TAU * 1710 * t)) * (.55 + .45 * (1 if t * 20 % 1 < .5 else -1)) * min((t % .6) / .004, 1)


def zap(t):
    return .5 * math.exp(-t / .2) * (1 if int(t * 120) * 7919 % 5 < 3 else .1) * (_noise() * .7 + .6 * sq(100, t))


def bang(t):
    return .9 * _env(t, .001, .09) * math.sin(TAU * (150 * t - 160 * t * t)) + .7 * _env(t, .0005, .12) * _noise() + (.15 * math.exp(-(t - .2) / .3) * _noise() if t > .2 else 0)


def till(t):                                    # the drawer, and the bell
    return (.5 * _env(t, .001, .03) * _noise() + .4 * _env(t, .001, .05) * math.sin(TAU * 130 * t)) + (.34 * math.exp(-(t - .09) / .3) * (math.sin(TAU * 2637 * t) + .5 * math.sin(TAU * 5300 * t)) if t > .09 else 0)


def miaow(t):
    u = t / .5
    f = 520 + 260 * math.sin(math.pi * min(u, 1)) - 120 * u
    return .3 * min(t / .05, 1, (.5 - t) / .15) * sum(a * math.sin(TAU * f * k * t) for k, a in ((1, 1), (2, .5), (3, .55 * math.sin(math.pi * u)), (4, .2)))


def crunch(t):
    return sum(.5 * _env(t - s, .0008, .02) * _noise() + .2 * _env(t - s, .001, .03) * math.sin(TAU * f * (t - s)) for s, f in ((0, 300), (.05, 900), (.11, 260), (.16, 700), (.24, 400)) if t >= s)


def brush(t):
    return .34 * _noise() * max(0, math.sin(TAU * 7 * t)) ** 1.5 * min(1, (.45 - t) / .05)


def solder(t):                                  # a hiss, and a thread of smoke
    return .26 * _noise() * min(t / .03, 1) * math.exp(-max(0, t - .12) / .1)


def drive(t):                                   # it goes looking for the track
    w = .1 * math.sin(TAU * 148 * t) + .04 * _noise()
    for s in (.1, .16, .22, .28, .34, .5, .62, .68, .74):
        if s <= t < s + .045:
            w += .34 * sq(92 + 40 * (int(s * 50) % 3), t) * (1 - (t - s) / .045)
    return w * min(t / .04, 1, (.9 - t) / .1)


def cross(t):                                   # wah, wah
    f = 196 if t < .2 else 165
    return .24 * sq(f * (1 + .012 * math.sin(TAU * 7 * t)), t) * min((t % .2 if t < .2 else t - .2) / .008, 1, (.62 - t) / .1)


SOUNDS = [(key, .06), (beeps([(0, 1200, .018)], .14), .03), (bell, .8), (ring, 1.05), (beeps([(0, 1000, .16)]), .17), (beeps([(0, 180, .2)]), .21), (zap, .5), (bang, .8),
          (beeps([(0, 523, .07), (.08, 659, .07), (.16, 784, .07), (.24, 1047, .2)]), .45), (till, .8), (miaow, .5), (crunch, .34), (brush, .45), (solder, .5), (drive, .9), (cross, .62), (beeps([(0, 2400, .004)], .2), .01)]


def resources(rf, r):
    import art
    where = os.path.join(HERE, "..", "..", "build", "nofault")
    art.make(where)
    version = re.search(r'VERSION_ "([0-9.]+)"', open(os.path.join(HERE, "edition.h")).read()).group(1)
    appres.standard(rf, r, NAME, CREATOR, version,
                    "A computer repair shop, 1985, and a cat. \xa9 2027 Indigo Computers. All rights reserved.",
                    [("Game", ["Title Screen", "-", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.nofault_app(), (960, 600), 20480, snds=[(200 + k, f, s) for k, (f, s) in enumerate(SOUNDS)])
    rf.add(b"NfSa", 128, zlib.compress(open(os.path.join(where, "art.bin"), "rb").read(), 9))
    for k, n in enumerate(("front", "shop")):
        rf.add(b"NfTm", 128 + k, open(os.path.join(HERE, "music", n + ".mp3"), "rb").read())
