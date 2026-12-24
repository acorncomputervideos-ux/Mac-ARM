"""Skirting Board Grand Prix's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSB"
NAME = "Skirting Board Grand Prix"
TAU = 2 * math.pi


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2.76, .45, .5), (5.4, .2, .25))) * min(t / 0.001, 1)


def tune(notes, d, loud=.34):
    return lambda t: loud * sum(bell(t - s, h, d) for s, h in notes if t >= s)


def slide(f0, f1, secs, loud=.45, shape=1.0):           # a voice that goes from one note to another
    def f(t):
        u = min(t / secs, 1)
        ph = TAU * (f0 * t + (f1 - f0) * t * u / 2)
        return loud * min(t / .004, 1) * min(max(0, secs - t) / .03, 1) * (math.sin(ph) + .3 * shape * math.sin(2 * ph) + .12 * shape * math.sin(3 * ph))
    return f


def thud(t):
    return .5 * _env(t, .001, .02) * math.sin(TAU * (150 - 500 * t) * t) + .18 * _env(t, .001, .008) * _noise()


def splash(t):
    return .6 * _env(t, .004, .13) * _noise() + .3 * _env(t - .08, .01, .09) * math.sin(TAU * (500 - 900 * t) * t) if t > .08 else .6 * _env(t, .004, .13) * _noise()


def spring(t):
    return .45 * math.exp(-t / .12) * min(t / .002, 1) * math.sin(TAU * (190 + 700 * t) * t + 3 * math.sin(TAU * 27 * t))


def bonk(t):
    return .6 * _env(t, .001, .05) * math.sin(TAU * (420 - 1500 * t) * t) + .35 * _env(t, .0008, .012) * _noise()


def skid(t):
    return .34 * min(t / .02, 1) * max(0, 1 - t / .5) * (math.sin(TAU * (1500 - 500 * t) * t + 4 * math.sin(TAU * 60 * t)) * .7 + _noise() * .5)


def twang(t):
    return .5 * math.exp(-t / .1) * min(t / .002, 1) * (math.sin(TAU * (260 + 260 * math.exp(-t / .03)) * t) + .4 * math.sin(TAU * (520 + 520 * math.exp(-t / .03)) * t))


def clatter(t):
    return sum(.4 * _env(t - s, .0006, .02) * math.sin(TAU * f * t) for s, f in ((0, 2900), (.05, 3400), (.08, 2600), (.13, 3100), (.2, 2800), (.29, 3300)) if t >= s)


def whoomp(t):                                          # sixteen stone of cat, or a slice of toast
    return .8 * _env(t, .002, .09) * math.sin(TAU * (92 - 120 * t) * t) + .35 * _env(t, .001, .02) * _noise()


def whoosh(t):
    return .42 * math.sin(math.pi * min(t / .5, 1)) ** .6 * (.7 * _noise() + .4 * math.sin(TAU * (180 + 900 * t) * t))


C, D, E, G, A, C2, D2, E2, G2, A2 = 523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1174.7, 1318.5, 1568.0, 1760.0


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import music
    import tracks
    where = os.path.join(HERE, "..", "..", "build", "skirting")
    tracks.make(where)
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "Eight very small cars, eight tracks round the house, and one cat. Race for the cup, against the clock, or two of you at one keyboard.",
                    [("Game", ["Title", "Begin Again/R", "-", "Pause", "How to Play\u2026", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.skirting_app(), (768, 480), 12288,
                    snds=[(200, bonk, .16), (201, skid, .5), (202, slide(900, 120, .7, .3), .72), (203, whoosh, .5), (204, spring, .4), (205, thud, .09), (206, tune([(0, E2), (.06, A2), (.12, 2093)], .08, .24), .4),
                          (207, tune([(0, C2), (.1, E2)], .2, .26), .6), (208, tune([(0, C2), (.12, C2), (.24, E2), (.36, G2), (.5, 2093)], .3, .26), 1.4), (209, splash, .5), (210, whoomp, .3), (211, tune([(0, A)], .22, .32), .45),
                          (212, tune([(0, A2)], .5, .32), .9), (213, tune([(0, D2)], .04, .25), .1), (214, clatter, .42), (215, twang, .34), (216, tune([(0, G), (.06, C)], .06, .22), .2)])
    rf.add(b"NfSa", 128, art.blob(where)[0])
    for i in range(8):
        rf.add(b"NfSk", 128 + i, open("%s/track%d.bin" % (where, i + 1), "rb").read())
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"NfTm", 160, music.motor())
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
