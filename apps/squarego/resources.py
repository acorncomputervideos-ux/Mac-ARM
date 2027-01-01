"""Square Go's resources (original); tools/mkapp.py runs it."""
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSG"
NAME = "Square Go"
TAU = 2 * math.pi

_s = importlib.util.spec_from_file_location("tennis_resources", os.path.join(HERE, "..", "tennis", "resources.py"))     # the same crowd, and the same cat
_t = importlib.util.module_from_spec(_s)
_s.loader.exec_module(_t)
tune, slide, crowd, ooh, meow, bell = _t.tune, _t.slide, _t.crowd, _t.ooh, _t.meow, _t.bell


def swish(secs, loud):
    return lambda t: loud * math.sin(math.pi * min(t / secs, 1)) ** 2 * _noise() * (.6 + .4 * math.sin(TAU * (240 + 900 * t) * t))


def thump(f, d, loud, smack):                   # a dull weight, and the slap on top of it
    return lambda t: loud * (_env(t, .001, d) * math.sin(TAU * (f + f * 1.6 * math.exp(-t * 60)) * t) + smack * _env(t, .0005, .018) * _noise() + .3 * smack * _env(t, .001, .06) * _noise())


def block(t):
    return .55 * _env(t, .0008, .03) * math.sin(TAU * 520 * t) + .4 * _env(t, .0008, .05) * math.sin(TAU * 190 * t) + .3 * _env(t, .0005, .01) * _noise()


def splat(t):
    return .5 * _env(t, .003, .07) * _noise() * (.6 + .4 * math.sin(TAU * 34 * t)) + .4 * _env(t, .002, .08) * math.sin(TAU * (260 - 900 * t) * t)


def fall(t):                                    # down; and a small bounce
    a = .9 * _env(t, .001, .12) * math.sin(TAU * (78 + 70 * math.exp(-t * 40)) * t) + .3 * _env(t, .001, .05) * _noise()
    u = t - .2
    return a + (0 if u < 0 else .4 * _env(u, .001, .07) * math.sin(TAU * 96 * u) + .12 * _env(u, .001, .03) * _noise())


def huff(t):                                    # breath, let out through the nose
    d = .5
    return .4 * min(t / .06, 1) * max(0, 1 - t / d) ** .7 * _noise() * (.7 + .3 * math.sin(TAU * 21 * t)) + .1 * max(0, 1 - t / d) * math.sin(TAU * (190 - 90 * t) * t)


def flash(t):
    return .2 * min(t / .3, 1) * max(0, 1 - t / .75) * sum(math.sin(TAU * f * (1 + .55 * t) * t) for f in (220, 277, 330, 440)) + .12 * _env(t, .3, .2) * _noise()


def wheels(t):
    e = min(t / .25, 1) * min(max(0, 1.3 - t) / .35, 1)
    v = .34 * e * sum(math.sin(TAU * (62 + 34 * min(t, .8)) * m * t) / m for m in (1, 2, 3, 4, 5)) + .1 * e * _noise()
    if .15 < t < .42 or .5 < t < .85:            # a horn: two notes that do not get on
        v += .16 * (math.sin(TAU * 392 * t) + math.sin(TAU * 494 * t) + .4 * math.sin(TAU * 784 * t))
    return v


def dizzy(t):                                   # birds
    k = int(t / .11)
    u = t - k * .11
    return .22 * math.sin(math.pi * u / .11) * math.sin(TAU * ((1500, 1900, 1650, 2100)[k % 4] + 2600 * u) * u) * max(0, 1 - t)


def taunt(t):                                   # naa, na-na naa naa
    for s, d, f in ((0, .15, 392), (.16, .15, 330), (.32, .1, 440), (.43, .13, 392), (.57, .2, 330)):
        if s <= t < s + d:
            u = t - s
            e = min(u / .015, 1) * min((d - u) / .03, 1)
            return .22 * e * sum(math.sin(TAU * f * m * u) * g for m, g in ((1, 1), (2, .8), (3, .7), (4, .2), (5, .25)))
    return 0


C, E, G, C2, D2, E2 = 523.25, 659.25, 783.99, 1046.5, 1174.7, 1318.5


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import music
    appres.standard(rf, r, NAME, CREATOR, "1.3",
                    "Eight people of Fife fall out, one with another, over nothing at all. One of them is a cat.",
                    [("Game", ["Title", "New Fight\u2026/N", "-", "Pause", "How to Play\u2026", "Keys\u2026", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.squarego_app(), (768, 480), 16384,
                    snds=[(200, swish(.1, .4), .11), (201, swish(.2, .55), .21), (202, thump(190, .05, .7, .7), .2), (203, thump(110, .1, .9, .8), .34), (204, thump(70, .2, 1, 1), .6), (205, block, .2),
                          (206, slide(240, 520, .13, .2, .3), .14), (207, thump(120, .04, .4, .2), .14), (208, fall, .5), (209, swish(.16, .5), .17), (210, splat, .3), (211, tune([(0, E2), (.18, E2), (.36, E2)], .35, .3), 1.2),
                          (212, huff, .5), (213, flash, .75), (214, wheels, 1.3), (215, dizzy, 1), (216, tune([(0, D2)], .04, .22), .1), (217, tune([(0, E), (.08, C2)], .1, .26), .3), (218, ooh, .76), (219, crowd(2.2, 240, .035), 2.2),
                          (220, meow, .5), (221, taunt, .78)])
    rf.add(b"NfNa", 128, art.blob()[0])
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (156, 320, 176, 400), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 150, 404), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(188, 420, 129))
