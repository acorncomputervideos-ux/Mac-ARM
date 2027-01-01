"""New Balls Please's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfNB"
NAME = "New Balls Please"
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


def hit(f, loud, buzz=.3):                      # strings, and what is on them
    return lambda t: loud * (_env(t, .0008, .045) * math.sin(TAU * (f - f * 2.2 * t) * t) + .5 * _env(t, .0008, .09) * math.sin(TAU * f * .52 * t) + buzz * _env(t, .0005, .01) * _noise())


def slice_(t):
    return .5 * _env(t, .002, .05) * _noise() * .8 + .4 * _env(t, .001, .05) * math.sin(TAU * (620 - 900 * t) * t)


def bounce(t):
    return .5 * _env(t, .001, .035) * math.sin(TAU * (210 - 700 * t) * t) + .16 * _env(t, .0006, .008) * _noise()


def net(t):
    return .3 * _env(t, .004, .09) * _noise() + .35 * _env(t, .003, .1) * math.sin(TAU * (120 - 150 * t) * t)


def crowd(secs, hands, voices):
    """clapping: a great many small claps, and a few who shout"""
    import random
    rnd = random.Random(int(secs * 100) + hands)
    beats = sorted((rnd.random() ** 1.3 * (secs - .06), .1 + .2 * rnd.random()) for _ in range(hands))

    def f(t):
        v = 0
        for s, g in beats:
            if s > t:
                break
            if t - s < .035:
                v += g * math.exp(-(t - s) / .007)
        v = min(v, 1.2) * _noise()
        if voices:
            e = math.sin(math.pi * min(t / secs, 1)) ** .7
            for k in range(7):
                h = 330 + 47 * k + 60 * math.sin(math.pi * min(t / secs * 1.4, 1)) + 5 * math.sin(TAU * (4 + k * .37) * t + k)
                v += voices * e * (math.sin(TAU * h * t + k) + .5 * math.sin(TAU * 2 * h * t) + .3 * _noise())
        return v * min(1, (secs - t) / .15)
    return f


def ooh(t):                                     # so close
    e = min(t / .08, 1) * max(0, 1 - t / .75) ** .8
    return .075 * e * sum(math.sin(TAU * (f * (1 + .10 * math.sin(math.pi * min(t / .5, 1)))) * t + f) + .4 * math.sin(TAU * 2 * f * t) for f in (196, 208, 247, 262, 294, 330)) + .04 * e * _noise()


def whiff(t):
    return .5 * math.sin(math.pi * min(t / .16, 1)) ** 2 * _noise()


def meow(t):
    d = .5
    if t > d:
        return 0
    u = t / d
    ph = TAU * (520 * t + 260 * d / math.pi * (1 - math.cos(math.pi * u)))
    m = math.sin(math.pi * u)
    return .34 * min(t / .03, 1) * min((d - t) / .12, 1) * (math.sin(ph) + (.25 + .6 * m) * math.sin(2 * ph) + .5 * m * math.sin(3 * ph) + .2 * m * math.sin(4 * ph))


C, E, G, C2, D2, E2, G2, A2 = 523.25, 659.25, 783.99, 1046.5, 1174.7, 1318.5, 1568.0, 1760.0


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import music
    appres.standard(rf, r, NAME, CREATOR, "1.2",
                    "Tennis for one or two, on five courts, with eight players. One of them is a cat.",
                    [("Game", ["Title", "New Match\u2026/N", "-", "Pause", "How to Play\u2026", "Keys\u2026", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds"])],
                    icons.tennis_app(), (768, 480), 14336,
                    snds=[(200, hit(430, .8), .22), (201, hit(330, 1, .6), .26), (202, slice_, .22), (203, hit(560, .55, .15), .22), (204, bounce, .16), (205, net, .34), (206, crowd(1.3, 110, 0), 1.3), (207, ooh, .76),
                          (208, tune([(0, D2), (.13, C2 * .75)], .1, .3), .4), (209, slide(420, 760, .09, .2, .3), .1), (210, whiff, .17), (211, tune([(0, D2)], .04, .22), .1), (212, tune([(0, E), (.08, C2)], .1, .26), .3),
                          (213, tune([(0, C), (.12, E), (.24, G), (.36, C2), (.6, G), (.72, C2), (.72, E2)], .4, .26), 1.5), (214, crowd(2.4, 260, .035), 2.4), (215, tune([(0, G), (.12, G)], .06, .28), .3), (216, meow, .5)])
    rf.add(b"NfNa", 128, art.blob()[0])
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (136, 300, 156, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 130, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(168, 400, 129))
