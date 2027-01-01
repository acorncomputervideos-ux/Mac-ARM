"""Paper Wings' resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
import wordmark  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPW"
NAME = "Paper Wings"
TAU = 2 * math.pi


def chime(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2, .3, .7), (3.01, .16, .4))) * min(t / 0.002, 1)


def tune(notes, d, level=0.32):
    def f(t):
        return level * sum(chime(t - s, h, d) for s, h in notes if t >= s)
    return f


class Air:                                      # noise with its top taken off: wind, and paper
    def __init__(self, soft, shape):
        self.y, self.soft, self.shape = 0.0, soft, shape

    def __call__(self, t):
        self.y += (_noise() - self.y) * self.soft(t)
        return self.shape(t) * self.y


def crumple(t):                                 # paper: little snaps, thinning out
    snap = 1.0 if math.sin(TAU * 31 * t) * math.sin(TAU * 47 * t + 1) > 0.25 else 0.15
    return 0.75 * snap * math.exp(-t / 0.16) * min(t / 0.002, 1) * _noise() + 0.4 * _env(t, 0.002, 0.05) * math.sin(TAU * 90 * t)


def missed(t):
    f = 330 if t < 0.13 else 247
    return 0.24 * min(t / 0.005, 1) * math.exp(-t / 0.2) * (math.sin(TAU * f * t) + 0.4 * math.sin(TAU * 2 * f * t))


SCALE = [523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1174.7, 1318.5]


def resources(rf, r):
    rf.add(b"NfNm", 128, wordmark.paperwings())
    rings = [(200 + i, tune([(0, f), (0.07, f * 1.5)], 0.16), 0.5) for i, f in enumerate(SCALE)]
    appres.standard(rf, r, NAME, CREATOR, "1.3",
                    "Fly a paper plane through the rings, over four little worlds. The arrows steer; Space is a puff of wind.",
                    [("Game", ["Fly the Course/N", "Just Fly/J", "End This Flight/E", "-", "How to Play…", "Forget the Best Times", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("World", ["Paper Island/1", "Red Canyon/2", "Snow Peaks/3", "Night Harbour/4"]),
                     ("Options", ["Full Screen/F", "From the Nose", "Map", "-", "Fly with the Mouse", "Up Arrow Dives", "-", "Sounds", "-", "Use the 3D Chip"])],
                    icons.paperwings_app(), (800, 520), 9216,
                    snds=rings + [(208, tune([(0, 1568.0), (0.05, 2093.0), (0.1, 2637.0)], 0.14, 0.22), 0.45),
                                  (209, Air(lambda t: 0.08 + 0.35 * min(t / 0.3, 1), lambda t: 1.3 * min(t / 0.08, 1) * math.exp(-max(t - 0.15, 0) / 0.18)), 0.8),
                                  (210, crumple, 0.6), (211, missed, 0.5),
                                  (212, tune([(0, 523.25), (0.12, 659.25), (0.24, 783.99), (0.36, 1046.5), (0.52, 783.99), (0.64, 1046.5)], 0.32, 0.3), 1.7),
                                  (213, Air(lambda t: 0.1 + 0.1 * math.sin(TAU * 3 * t), lambda t: 1.4 * math.sin(math.pi * min(t / 0.9, 1))), 0.9)])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (134, 300, 154, 380), "OK"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 128, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(166, 400, 129))
