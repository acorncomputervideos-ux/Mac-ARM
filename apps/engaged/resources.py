"""Engaged Tone's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfET"
NAME = "Engaged Tone"
TAU = 2 * math.pi


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2.76, .45, .5), (5.4, .2, .25))) * min(t / 0.001, 1)


def two(a, b, loud=.3):
    return lambda t: loud * min(t / .004, 1) * (math.sin(TAU * a * t) + math.sin(TAU * b * t))


def engaged(t):                                 # 400 Hz, three eighths of a second on, the same off
    return .42 * (t % .75 < .375) * math.sin(TAU * 400 * t)


def ring(t):                                    # ring ring, and wait
    u = t % 3
    return .3 * (u < .4 or .6 < u < 1) * (math.sin(TAU * 400 * t) + math.sin(TAU * 450 * t))


ROWS, COLS = (697, 770, 852, 941), (1209, 1336, 1477)


def digit(n):                                   # what the buttons play
    k = 10 if n == 0 else n - 1
    f = two(ROWS[k // 3], COLS[k % 3])
    return lambda t: f(t) * (t < .12)


class Screech:
    """Two modems saying hello. The answering one whistles, with a twist every .45 s;
    they trade warbles; they try the line with a comb of tones; and then it is all
    just noise to us, first in lumps, then in one long hiss."""
    def __init__(self):
        self.a = self.b = 0.0

    def noise(self, k):                         # with a telephone's narrow voice
        n = _noise()
        self.a += (n - self.a) * k
        self.b += (self.a - self.b) * .06
        return self.a - self.b

    def __call__(self, t):
        s = math.sin
        hiss = .03 * self.noise(.5)
        if t < .35:
            return hiss + (.7 * math.exp(-t / .01) * _noise() if t < .05 else 0)
        if t < 1.1:                             # click, clunk, a short warble
            u = t - .35
            return hiss + .22 * (u < .4) * (s(TAU * 1375 * u) + s(TAU * 2002 * u)) + .3 * (.45 < u < .6) * s(TAU * 1650 * u)
        if t < 3.4:                             # the whistle
            u = t - 1.1
            return hiss + .42 * min(u / .01, 1) * (1 + .2 * s(TAU * 15 * u)) * s(TAU * 2100 * u + math.pi * int(u / .45))
        if t < 4.3:                             # warbles, back and forth
            u = t - 3.4
            low = int(u / .3) % 2 == 0
            f = (980 if int(u * 300) * 7 % 5 < 2 else 1180) if low else (1650 if int(u * 300) * 11 % 7 < 3 else 1850)
            return hiss + (.4 if low else .3) * s(TAU * f * u)
        if t < 5.2:                             # bong! bong!
            u = (t - 4.3) % .45
            return hiss + .3 * (s(TAU * 1200 * u) + s(TAU * 2400 * u)) * (u < .28) + (.5 * self.noise(.7) if u >= .28 else 0)
        if t < 6.1:                             # the comb
            u = t - 5.2
            return .085 * sum(s(TAU * 150 * k * u + k * k * .7) for k in range(2, 24, 2 if u > .45 else 1)) * (1 if u < .45 else 1.3)
        if t < 7.0:                             # kshh kshh
            u = t - 6.1
            return 1.0 * self.noise(.8) * (.35 + .65 * (u % .22 < .15)) + .12 * s(TAU * 1800 * u)
        u = t - 7.0                             # and off they go
        return (.9 * self.noise(.75) + .10 * s(TAU * 1829 * u) * (u < .5)) * (1 if u < 1.7 else max(0, 1 - (u - 1.7) / .6))


def pickup(t):                                  # somebody has picked up the phone
    return (.9 * math.exp(-t / .012) * _noise() if t < .09 else 0) + .5 * (t > .09) * _noise() * abs(math.sin(TAU * 5.3 * t)) * (1 if t < 1.1 else max(0, 1.5 - t) / .4) + .12 * (t > .2) * math.sin(TAU * (900 + 500 * math.sin(TAU * 7 * t)) * t) * max(0, 1.5 - t)


def drop(t):                                    # click, and the long tone of nobody
    return (.8 * math.exp(-t / .008) * _noise() if t < .08 else 0) + (.25 * math.sin(TAU * 400 * t) * min(1, (1.6 - t) / .02) if t > .25 else 0)


def key(t):
    return .5 * _env(t, .0006, .008) * _noise() + .2 * _env(t, .001, .014) * math.sin(TAU * 190 * t)


def boing(t):
    return .35 * _env(t, .003, .07) * math.sin(TAU * (380 + 1500 * t) * t)


def tune(notes, d, loud=.3):
    return lambda t: loud * sum(bell(t - s, h, d) for s, h in notes if t >= s)


def meow(t):
    d = .5
    if t > d:
        return 0
    u = t / d
    ph = TAU * (520 * t + 260 * d / math.pi * (1 - math.cos(math.pi * u)))
    m = math.sin(math.pi * u)
    return .34 * min(t / .03, 1) * min((d - t) / .12, 1) * (math.sin(ph) + (.25 + .6 * m) * math.sin(2 * ph) + .5 * m * math.sin(3 * ph) + .2 * m * math.sin(4 * ph))


def resources(rf, r):
    sys.path.insert(0, HERE)
    import art
    import music
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "The internet of 1997, by telephone. All of it is pretend: no number is ever rung. Mind the bill.",
                    [("Line", ["Connect/K", "Open Browser/B", "-", "What Is This?\u2026", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Music/M", "Modem Speaker", "Redial If Engaged"])],
                    icons.engaged_app(), (456, 446), 14336,
                    snds=[(200, two(350, 440, .26), 1.32)] + [(201 + n, digit(n), .13) for n in range(10)] +
                         [(211, engaged, 3.2), (212, ring, 3.0), (213, Screech(), 9.4), (214, lambda t: .5 * _env(t, .0005, .01) * _noise(), .05), (215, key, .07),
                          (216, tune([(0, 783.99), (.13, 1046.5), (.26, 1318.5), (.4, 1568)], .3, .26), 1.0), (217, tune([(0, 1318.5), (.1, 1318.5)], .12, .3), .4), (218, pickup, 1.5), (219, drop, 1.6), (220, boing, .2), (221, meow, .5)])
    rf.add(b"NfEa", 128, art.blob()[0])
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (136, 300, 156, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 130, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(168, 400, 129))
