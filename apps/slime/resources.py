"""Slime and Punishment's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSP"
NAME = "Slime and Punishment"
TAU = 2 * math.pi


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2.76, .45, .5), (5.4, .2, .25))) * min(t / 0.001, 1)


def tune(notes, d, loud=.32):
    return lambda t: loud * sum(bell(t - s, h, d) for s, h in notes if t >= s)


def slide(f0, f1, secs, loud=.45, buzz=1.0):
    def f(t):
        u = min(t / secs, 1)
        ph = TAU * (f0 * t + (f1 - f0) * t * u / 2)
        return loud * min(t / .004, 1) * min(max(0, secs - t) / .03, 1) * (math.sin(ph) + .3 * buzz * math.sin(2 * ph) + .12 * buzz * math.sin(3 * ph))
    return f


def boom(low, long, loud):
    def f(t, s=[0.0, 0.0]):                     # a rumble: noise with the top taken off
        s[0] += (_noise() - s[0]) * (.5 * math.exp(-t / (long * .4)) + .07)
        return loud * min(t / .002, 1) * (1.5 * s[0] * math.exp(-t / long) + .8 * math.exp(-t / (long * .7)) * math.sin(TAU * (low * t + 9 * (1 - math.exp(-t * 14)))))
    return f


def launch(t):
    return .5 * _env(t, .002, .05) * math.sin(TAU * (140 + 900 * t) * t) + .4 * math.sin(math.pi * min(t / .3, 1)) ** 2 * _noise() * .6


def splash(t):
    return .6 * _env(t, .004, .16) * _noise() + (.3 * _env(t - .1, .01, .1) * math.sin(TAU * (480 - 800 * t) * t) if t > .1 else 0)


def ouch(t):                                    # a small voice, put out
    f = 520 + 240 * math.sin(math.pi * min(t / .2, 1)) - 300 * t
    return .4 * min(t / .012, 1) * max(0, 1 - t / .28) * sum(math.sin(TAU * f * k * t) * g for k, g in ((1, .7), (2, .5), (3, .25)))


def giggle(t):
    k = int(t / .1)
    u = t - k * .1
    return .35 * (k < 5) * min(u / .008, 1) * max(0, 1 - u / .085) * math.sin(TAU * (760 + 60 * k - 1400 * u) * u)


def squelch(t):
    return .4 * min(t / .004, 1) * math.exp(-t / .07) * math.sin(TAU * (220 + 1700 * t) * t + 2 * math.sin(TAU * 60 * t)) + .15 * _env(t, .004, .03) * _noise()


def gull(t):
    v = 0
    for s, d in ((0, .3), (.36, .2), (.6, .2), (.84, .26)):
        u = t - s
        if 0 <= u < d:
            f = 1250 - 900 * u + 160 * math.sin(math.pi * u / d)
            v += .3 * math.sin(math.pi * u / d) * (math.sin(TAU * f * u) + .5 * math.sin(TAU * f * 2 * u) + .3 * math.sin(TAU * f * 3 * u))
    return v


def snuffle(t):
    return .5 * max(0, math.sin(TAU * 6.5 * t)) * _noise() * .7 + .15 * max(0, math.sin(TAU * 6.5 * t)) * math.sin(TAU * 170 * t)


def shake(t):
    return .45 * abs(math.sin(TAU * 7 * t)) ** 3 * max(0, 1 - t / .5) * _noise()


def whack(t):
    return .7 * _env(t, .0008, .05) * math.sin(TAU * (520 - 1200 * t) * t) + .5 * _env(t, .0006, .012) * _noise()


def dig(t):
    return .45 * _env(t, .01, .05) * _noise() + .15 * _env(t, .002, .03) * math.sin(TAU * 900 * t)


def munch(t):
    return sum(.5 * _env(t - s, .002, .03) * _noise() for s in (0, .16, .32) if t >= s)


C, E, G, C2, D2, E2, G2, A2 = 523.25, 659.25, 783.99, 1046.5, 1174.7, 1318.5, 1568.0, 1760.0


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import music
    appres.standard(rf, r, NAME, CREATOR, "1.2",
                    "Two to four teams of snails lob dreadful things over a garden that falls to bits. Mind the wind.",
                    [("Game", ["Title", "Who's Crawling?", "Begin Again/R", "-", "Pause", "How to Play\u2026", "Keys\u2026", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.slime_app(), (768, 480), 14336,
                    snds=[(200, launch, .32), (201, boom(48, .32, .8), .8), (202, slide(260, 420, .07, .28), .08), (203, splash, .55), (204, ouch, .3), (205, giggle, .5), (206, tune([(0, A2)], .03, .24), .09),
                          (207, squelch, .22), (208, tune([(0, C), (.12, E), (.24, G), (.36, C2), (.54, G), (.66, C2), (.66, E2)], .35, .28), 1.4), (209, gull, 1.12), (210, snuffle, .5), (211, shake, .5), (212, whack, .22),
                          (213, tune([(0, G2), (.1, E2), (.2, C2), (.34, G2)], .2, .24), .7), (214, tune([(0, D2)], .04, .25), .1), (215, slide(900, 300, .09, .4), .1), (216, dig, .16), (217, slide(300, 1500, .28, .3), .29),
                          (218, munch, .46), (219, boom(36, .6, .95), 1.5), (220, tune([(0, E), (.1, C2)], .16, .26), .4), (221, slide(300, 900, .06, .4), .07), (222, tune([(0, G2)], .02, .2), .06)])
    rf.add(b"NfSa", 128, art.blob()[0])
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (136, 300, 156, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 130, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(168, 400, 129))
