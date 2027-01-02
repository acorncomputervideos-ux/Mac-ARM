"""Route One's resources (original); tools/mkapp.py runs it."""
import math
import os
import re
import struct
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfRo"
NAME = "Route One"
TAU, RATE = 2 * math.pi, 22050


def voices(secs, n, vowel, low, high, glide, seed, rough=.25, loop=False):
    """a crowd: n people with a throat each. vowel: (hertz, width, how much); glide: how each one's note moves, 0 to 1"""
    rng, m = np.random.RandomState(seed), int(secs * RATE)
    t, out = np.arange(m) / RATE, np.zeros(m)
    for _ in range(n):
        f0, at = np.exp(rng.uniform(math.log(low), math.log(high))), rng.exponential(.07)
        if loop:                                # whole turns only, so that the end meets the start
            f, wob = round(f0 * secs) / secs, round(rng.uniform(.4, 2) * secs) / secs
            ph, hz, loud = TAU * f * t + rng.uniform(1, 4) * np.sin(TAU * wob * t + rng.uniform(0, TAU)), np.full(m, f), .6 + .4 * np.sin(TAU * round(rng.uniform(.3, 1.6) * secs) / secs * t + rng.uniform(0, TAU))
        else:
            hz = f0 * glide(np.maximum(t - at, 0)) * (1 + .012 * np.sin(TAU * rng.uniform(4, 6.5) * t + rng.uniform(0, TAU)))
            ph, loud = TAU * np.cumsum(hz) / RATE, np.clip((t - at) / rng.uniform(.03, .12), 0, 1)
        k = 1
        mean, v = float(hz.mean()), np.zeros(m)
        while mean * k < 4200 and k < 22:
            a = sum(g * math.exp(-((mean * k - c) / w) ** 2) for c, w, g in vowel)
            if a > .01:
                v += a * np.sin(k * ph + rng.uniform(0, TAU))
            k += 1
        out += v * loud * rng.uniform(.4, 1)
    out /= np.abs(out).max()
    spec = np.fft.rfft(rng.normal(size=m))      # and everybody else, too far off to tell apart
    f = np.fft.rfftfreq(m, 1 / RATE)
    spec *= sum(g * np.exp(-((f - c) / (w * 2)) ** 2) for c, w, g in vowel) + .05 * (f < 6000)
    far = np.fft.irfft(spec, m)
    return out * (1 - rough) + far / np.abs(far).max() * rough * 1.6


AAH, OOH, EHH = ((720, 160, 1), (1180, 200, .6), (2600, 400, .2)), ((340, 110, 1), (850, 150, .5), (2300, 300, .06)), ((560, 140, 1), (1700, 260, .5), (2500, 350, .25))
_made = {}


def crowd(name, make, shape):
    def f(t):
        if name not in _made:
            a = make()
            _made[name] = a / np.abs(a).max()
        a = _made[name]
        return float(a[min(int(t * RATE), len(a) - 1)]) * shape(t)
    return f


def whistle(ts):                                # the pea goes round and round
    def f(t):
        a = 0.
        for s, d in ts:
            u = t - s
            if 0 <= u < d + .05:
                pea = math.sin(TAU * 38 * u)
                a += min(u / .012, 1) * min(1, max(0, d + .05 - u) / .05) * (1 + .5 * pea) * (math.sin(TAU * 2310 * u + 1.3 * pea) + .7 * math.sin(TAU * 2735 * u + 1.3 * pea) + .12 * _noise())
        return .3 * a
    return f


def boot(t, hard=0):
    return .9 * _env(t, .0008, .035 + .02 * hard) * math.sin(TAU * (150 + 40 * hard) * t * (1 - 1.6 * t)) + (.3 + .25 * hard) * _env(t, .0004, .009) * _noise()


def bounce(t):
    return .5 * _env(t, .001, .045) * math.sin(TAU * (205 * t - 500 * t * t)) + .12 * _env(t, .0005, .01) * _noise()


def post(t):                                    # four inches of painted pipe
    return sum(g * _env(t, .0006, d) * math.sin(TAU * f * t) for f, g, d in ((412, .5, .22), (1034, .35, .16), (1897, .22, .1), (2890, .12, .05))) + .4 * _env(t, .0005, .012) * _noise()


_low = [0.]


def net(t):                                     # swish
    _low[0] += .45 * (_noise() - _low[0])
    return 1.1 * _low[0] * (_env(t, .02, .09) + .35 * _env(max(0, t - .12), .03, .08))


def gloves(t):
    return .9 * _env(t, .0006, .025) * _noise() + .6 * _env(t, .001, .05) * math.sin(TAU * 130 * t)


def tackle(t):
    _low[0] += .25 * (_noise() - _low[0])
    return boot(t) * .8 + 1.4 * _low[0] * _env(max(0, t - .03), .03, .11)


def head(t):
    return .9 * _env(t, .0008, .03) * math.sin(TAU * (260 * t - 900 * t * t)) + .2 * _env(t, .0005, .006) * _noise()


def clapping(t):
    return 0 if t <= 0 else .9 * _noise() * (.25 + .75 * abs(math.sin(TAU * 4.1 * t)) ** 6) * min(t / .05, 1) * min(1, max(0, 1.6 - t) / .7) * .6


def miaow(t):
    u = t / .5
    f = 520 + 260 * math.sin(math.pi * min(u, 1)) - 120 * u
    return .3 * min(t / .05, 1) * min(1, max(0, .5 - t) / .15) * sum(a * math.sin(TAU * f * k * t) for k, a in ((1, 1), (2, .5), (3, .55 * math.sin(math.pi * u)), (4, .2)))


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2, .3, .6), (3.01, .18, .3))) * min(t / .002, 1)


def notes(ns, d, loud):
    return lambda t: loud * sum(bell(t - s, f, d) for s, f in ns if t >= s)


flat = np.ones_like
SOUNDS = [
    (200, whistle([(0, .28)]), .36), (201, whistle([(0, .2), (.3, .2), (.6, .8)]), 1.5), (202, boot, .16), (203, lambda t: boot(t, 1), .24), (204, bounce, .16), (205, post, .6), (206, net, .4), (207, gloves, .2), (208, tackle, .35), (209, head, .14),
    (210, crowd("roar", lambda: voices(3.6, 110, AAH, 140, 520, lambda t: 1 + .22 * np.minimum(t / .25, 1) - .1 * np.clip((t - 1) / 2, 0, 1), 3, .45), lambda t: min(t / .12, 1) * min(1, max(0, 3.6 - t) / 2.2)), 3.6),
    (211, crowd("ooh", lambda: voices(1.6, 90, OOH, 110, 380, lambda t: 1.12 - .3 * np.minimum(t / 1.1, 1), 4, .3), lambda t: .85 * min(t / .1, 1) * min(1, max(0, 1.6 - t) / .9)), 1.6),
    (212, crowd("boo", lambda: voices(1.8, 70, OOH, 90, 210, lambda t: 1 - .12 * np.minimum(t / 1.5, 1), 5, .2), lambda t: .75 * min(t / .25, 1) * min(1, max(0, 1.8 - t) / .6)), 1.8),
    (213, clapping, 1.6), (214, miaow, .5),
    (220, notes([(0, 880)], .05, .3), .12), (221, notes([(0, 880), (.06, 1318.5)], .08, .26), .26), (222, notes([(0, 659.3), (.05, 440)], .07, .26), .22), (223, clapping, 1.6), (224, notes([(0, 1046.5)], .2, .3), .5)]


def murmur():                                   # thirty thousand people waiting for something to happen, over and over
    secs = 4
    a = .8 * voices(secs, 90, AAH, 110, 330, flat, 8, .6, True) + .5 * voices(secs, 40, EHH, 140, 420, flat, 9, .3, True)
    a = (128 + 100 * np.tanh(1.3 * a / np.abs(a).max() * 1.4) / math.tanh(1.82)).astype(np.uint8)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 60) + a.tobytes()


def resources(rf, r):
    import art
    import music
    where = os.path.join(HERE, "..", "..", "build", "routeone")
    art.make(where)
    version = re.search(r'VERSION_ "([0-9.]+)"', open(os.path.join(HERE, "edition.h")).read()).group(1)
    appres.standard(rf, r, NAME, CREATOR, version,
                    "Football as it was: kick it, chase it, blame somebody. \xa9 1994, 2027 Indigo Computers. All rights reserved.",
                    [("Game", ["Title Screen", "Pause", "-", "How to Play", "Forget Everything", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Full Screen/F", "-", "Music/M", "Sounds", "Commentary"])],
                    icons.routeone_app(), (852, 480), 24576, snds=SOUNDS)
    for k, n in enumerate(("men", "ground", "pics")):
        rf.add(b"NfSa", 128 + k, zlib.compress(open(os.path.join(where, n + ".bin"), "rb").read(), 9))
    for k, n in enumerate(music.NAMES):
        rf.add(b"NfTm", 128 + k, open(os.path.join(HERE, "music", n + ".mp3"), "rb").read())
    rf.add(b"NfTm", 160, murmur())
    names = lambda x: re.search(r"/\* %s: (.*?) \*/" % x, open(os.path.join(HERE, "voices.gen.h")).read()).group(1).split()
    for first, where_ in ((200, "voice"), (300, "songs")):
        for k, n in enumerate(names(where_)):
            f = os.path.join(HERE, where_, n + ".mp3")
            if os.path.exists(f):               # (one that is not recorded yet is not heard)
                rf.add(b"NfTm", first + k, open(f, "rb").read())
