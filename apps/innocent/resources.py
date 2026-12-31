"""It Was Like That's resources (original); tools/mkapp.py runs it."""
import importlib.util
import math
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
import sounds as desk  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfIw"
NAME = "It Was Like That"
TAU = 2 * math.pi


def _load(name):
    s = importlib.util.spec_from_file_location("innocent_" + name, os.path.join(HERE, name + ".py"))
    m = sys.modules["innocent_" + name] = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2.76, .45, .5), (5.4, .2, .25))) * min(t / 0.001, 1)


def tune(notes, d, loud=.34):
    return lambda t: loud * sum(bell(t - s, h, d) for s, h in notes if t >= s)


def pad_(t):                                    # a paw on a board
    return .16 * _env(t, .002, .016) * math.sin(TAU * (210 - 900 * t) * t)


def land(t):
    return .4 * _env(t, .001, .03) * math.sin(TAU * (130 - 400 * t) * t) + .08 * _env(t, .001, .01) * _noise()


def hup(t):
    return .2 * math.sin(math.pi * min(t / .13, 1)) * math.sin(TAU * (330 + 1300 * t) * t)


def swish(t):
    return .32 * math.sin(math.pi * min(t / .12, 1)) * _noise()


def scrape(t):                                  # china on wood, a little nearer the edge
    return .36 * math.sin(math.pi * min(t / .16, 1)) * (.6 * math.sin(TAU * 740 * t + 3 * math.sin(TAU * 63 * t)) + .3 * _noise())


def smash(t):
    v = .8 * _env(t, .0006, .03) * _noise() + .5 * _env(t, .001, .04) * math.sin(TAU * (240 - 700 * t) * t)
    for k, (s, f) in enumerate(((.02, 3100), (.05, 4300), (.08, 2600), (.12, 5200), (.17, 3700), (.24, 4700), (.31, 2900), (.4, 5600), (.52, 4100))):
        if t >= s:
            v += .3 * .86 ** k * bell(t - s, f, .045)
    return v * .9


def clatter(t):
    v = 0
    for k, s in enumerate((0, .11, .19, .25, .295, .33)):
        if t >= s:
            u = t - s
            v += .75 * .72 ** k * (_env(u, .0008, .02) * math.sin(TAU * (520 + 90 * k) * u) + .5 * bell(u, 1240 + 170 * k, .05) + .4 * _env(u, .0006, .008) * _noise())
    return v * .8


def flump(t):
    return .5 * _env(t, .004, .05) * math.sin(TAU * (105 - 160 * t) * t) + .1 * _env(t, .01, .05) * _noise()


def tread(t):                                   # upstairs, and then not upstairs
    return .8 * _env(t, .003, .06) * math.sin(TAU * (78 - 120 * t) * t) + .1 * _env(t - .03, .004, .03) * _noise() if t > .03 else .8 * _env(t, .003, .06) * math.sin(TAU * (78 - 120 * t) * t)


def switch(t):
    return .5 * _env(t, .0004, .006) * _noise() + (.4 * _env(t - .035, .0004, .005) * _noise() if t > .035 else 0)


def creak(t):
    f = 170 + 120 * math.sin(math.pi * t / .5)
    return .3 * math.sin(math.pi * min(t / .5, 1)) * (1 if (t * f * .5) % 1 < .3 else -.3) * (.6 + .4 * math.sin(TAU * 900 * t))


def broom(t):
    return .26 * math.sin(math.pi * min(t / .26, 1)) ** 2 * _noise()


def biscuits(t):
    v = 0
    for k in range(16):
        s = k * .035 + (k * 7 % 5) * .004
        if t >= s:
            v += .4 * (_env(t - s, .0006, .009) * math.sin(TAU * (1500 + (k * 37 % 11) * 130) * (t - s)) + .4 * _env(t - s, .0005, .005) * _noise())
    return v


def munch(t):
    return sum(.42 * _env(t - s, .003, .02) * _noise() for s in (0, .1) if t >= s)


def told(t):                                    # two notes nobody wants to hear
    return .4 * sum(max(0, 1 - (t - s) / d) * min((t - s) / .01, 1) * (math.sin(TAU * f * (t - s)) + .4 * math.sin(TAU * 2 * f * (t - s)) + .25 * math.sin(TAU * 3 * f * (t - s))) for s, d, f in ((0, .22, 233), (.2, .5, 165)) if 0 <= t - s < d)


def off(t):                                     # and he is gone
    f = 300 + 900 * t / .5
    return .3 * min(t / .02, 1) * max(0, 1 - t / .5) * math.sin(TAU * f * t + 2 * math.sin(TAU * 24 * t)) + .1 * max(0, 1 - t / .5) * _noise()


def claws(t):
    return .34 * sum(math.sin(math.pi * (t - s) / .07) * (.7 * _noise() + .3 * math.sin(TAU * 620 * t)) for s in (0, .085) if 0 <= t - s < .07)


def keys(t):
    return sum(.4 * _env(t - s, .0005, .006) * (_noise() + math.sin(TAU * 1900 * (t - s))) for s in (0, .05) if t >= s)


def rolling(t):
    return .2 * math.sin(math.pi * min(t / .2, 1)) * _noise() * (.4 + .6 * abs(math.sin(TAU * 21 * t)))


def bag(t):                                     # heard three rooms away
    v = 0
    for k in range(14):
        s = k * .022 + (k * 5 % 7) * .003
        if t >= s:
            v += .5 * (.6 + (k * 3 % 5) * .1) * _env(t - s, .0005, .006) * _noise()
    return v


def crunch(t):
    return sum(.6 * _env(t - s, .0006, .01) * _noise() for s in (0, .025, .06, .085, .13) if t >= s)


def hup_hup(t):                                 # hhhk
    return .5 * _env(t, .01, .05) * (.5 * _noise() + math.sin(TAU * (190 - 300 * t) * t)) * (.6 + .4 * math.sin(TAU * 38 * t))


def squelch(t):
    return .5 * max(0, 1 - t / .4) * math.sin(TAU * (150 + 420 * abs(math.sin(TAU * 4.2 * t))) * t) * (.6 + .4 * _noise())


C, D, E, G, A, C2, D2, E2, G2 = 523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1174.7, 1318.5, 1568.0


def snds():                                     # 200 and what play.h calls it
    return [(201, pad_, .06), (202, hup, .14), (203, land, .12), (204, swish, .13), (205, scrape, .17), (206, smash, .75), (207, clatter, .55), (208, flump, .2),
            (209, desk.ui_meow, .78), (210, desk.ui_yowl, 1.15), (211, tread, .22), (212, switch, .06), (213, creak, .5), (214, broom, .27), (215, biscuits, .65), (216, munch, .18),
            (217, told, .72), (218, tune([(0, G), (.09, C2), (.18, E2), (.32, G2)], .3), 1.1), (219, off, .5), (220, claws, .17), (221, keys, .08), (222, rolling, .2), (223, bag, .4), (224, crunch, .18),
            (225, hup_hup, .2), (226, squelch, .42), (227, tune([(0, E2), (.05, G2)], .06, .24), .2), (228, tune([(k * .07, n) for k, n in enumerate((C, E, G, C2, E2))], .12, .26), .9),
            (229, tune([(k * .7, n / 2) for k, n in enumerate((E2, C2, D2, G))], .7, .3), 3.4), (230, desk.ui_prrp, .42)]


def packed(b):
    return struct.pack(">I", len(b)) + zlib.compress(b, 9)


def resources(rf, r):
    art, music = _load("art"), _load("music")
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "Three in the morning. You are Edwin, the shelves are full, and the human has work tomorrow. Whatever happens, it was like that when you got here.",
                    [("Game", ["Title", "Begin Again/R", "-", "Pause", "How to Play", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.innocent_app(), (960, 728), 24576, snds=snds())
    rf.add(b"IwPc", 128, art.blob()[0])
    for k, b in enumerate(art.all_rooms()):
        rf.add(b"IwRm", 128 + k, packed(b))
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
