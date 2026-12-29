"""Edwin's Night Out's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfEN"
NAME = "Edwin's Night Out"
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


def mew(t):                                             # not pleased
    f = 620 + 260 * math.sin(math.pi * min(t / .34, 1))
    e = min(t / .02, 1) * max(0, 1 - t / .36)
    return .4 * e * sum(math.sin(TAU * f * k * t) * g for k, g in ((1, .6), (2, .5), (3, .32), (4, .16)))


def splash(t):
    return .6 * _env(t, .004, .13) * _noise() + .3 * _env(t - .08, .01, .09) * math.sin(TAU * (500 - 900 * t) * t) if t > .08 else .6 * _env(t, .004, .13) * _noise()


def spring(t):
    return .45 * math.exp(-t / .12) * min(t / .002, 1) * math.sin(TAU * (190 + 700 * t) * t + 3 * math.sin(TAU * 27 * t))


def swipe(t):
    return .5 * math.sin(math.pi * min(t / .16, 1)) * _noise()


def bonk(t):
    return .6 * _env(t, .001, .05) * math.sin(TAU * (420 - 1500 * t) * t) + .35 * _env(t, .0008, .012) * _noise()


def coo(t):
    f, a = 420 + 40 * math.sin(TAU * 21 * t), math.sin(math.pi * min(t / .4, 1)) * (.6 + .4 * math.sin(TAU * 21 * t))
    return .42 * a * math.sin(TAU * f * t) + .12 * max(0, 1 - t / .4) * (1 if (t * 26) % 1 < .4 else .2) * _noise()


def bark(t):
    v = 0
    for s in (0, .2):
        u = t - s
        if 0 <= u < .15:
            v += .5 * min(u / .006, 1) * max(0, 1 - u / .15) * sum(math.sin(TAU * (330 - 700 * u) * k * u) * g for k, g in ((1, .7), (2, .5), (3, .4), (5, .2))) + .12 * _env(u, .004, .03) * _noise()
    return v


def crack(t):
    return sum(.5 * _env(t - s, .0005, .009) * _noise() for s in (0, .05, .09, .15) if t >= s)


def caw(t):                                             # a magpie's rattle
    return .4 * max(0, 1 - t / .5) * (1 if (t * 17) % 1 < .55 else .08) * (.5 * _noise() + .6 * math.sin(TAU * 900 * t + 5 * math.sin(TAU * 310 * t)))


def swoop(t):
    return .3 * math.sin(math.pi * min(t / .5, 1)) ** 2 * (_noise() * .5 + math.sin(TAU * (700 - 500 * t) * t) * .4)


C, D, E, G, A, C2, D2, E2, G2, A2 = 523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1174.7, 1318.5, 1568.0, 1760.0


def snds():                                             # Edwin's Night Out 3D has the same ones
    return [(200, slide(300, 620, .13, .3), .14), (201, thud, .08), (202, tune([(0, E2), (.05, A2)], .05, .22), .18), (203, tune([(0, C2), (.09, E2), (.18, G2), (.3, 2093)], .3), 1.1),
            (204, tune([(0, G), (.1, C2), (.2, E2), (.3, G2)], .2), .8), (205, tune([(k * .06, n) for k, n in enumerate((C, E, G, C2, E, G, C2, E2, G, C2, E2, G2))], .08, .28), 1.0),
            (206, mew, .38), (207, splash, .5), (208, spring, .42), (209, swipe, .17), (210, bonk, .2), (211, tune([(0, A), (.12, E2)], .35, .26), .9), (212, coo, .42), (213, bark, .38),
            (214, tune([(0, C), (.14, E), (.28, G), (.42, C2), (.6, G), (.74, C2), (.74, E2)], .4, .3), 1.8), (215, crack, .22), (216, caw, .52), (217, swoop, .52), (218, tune([(0, D2)], .04, .25), .1)]


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import levels
    import music
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "A magpie has stolen Edwin's bell, and the chase is on across the rooftops of London. Fifteen levels, nine lives and one very cross cat.",
                    [("Game", ["Title", "The Street", "Begin Again/R", "-", "Pause", "How to Play\u2026", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds", "-", "Santa Hat"])],
                    icons.nightout_app(), (768, 480), 14336,
                    snds=snds())
    rf.add(b"NfNa", 128, art.blob()[0])
    rf.add(b"NfNl", 128, levels.blob())
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
