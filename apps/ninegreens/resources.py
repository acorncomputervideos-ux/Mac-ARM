"""Nine Greens's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"Nf9G"
NAME = "Nine Greens"
TAU = 2 * math.pi


def knock(t):                                   # ball on wood
    return 0.5 * _env(t, 0.0006, 0.012) * (math.sin(TAU * 620 * t) + 0.5 * math.sin(TAU * 1490 * t) + 0.3 * _noise())


def putt(t):
    return 0.6 * _env(t, 0.0006, 0.016) * (math.sin(TAU * 980 * t) + 0.4 * math.sin(TAU * 2350 * t))


def splash(t):
    return 0.45 * _env(t, 0.01, 0.12) * _noise() + (0.4 * _env(t - 0.12, 0.004, 0.05) * math.sin(TAU * (300 + 1500 * (t - 0.12)) * t) if t > 0.12 else 0)


def pipe(t):                                    # rattling down a drain
    return 0.4 * sum(_env(t - s, 0.001, 0.02) * math.sin(TAU * (240 + 60 * k) * (t - s))
                     for k, s in enumerate((0, 0.07, 0.13, 0.18, 0.22, 0.25)) if t >= s)


def cup(t):                                     # it drops, and settles
    return 0.55 * sum(g * _env(t - s, 0.0008, 0.03) * math.sin(TAU * f * (t - s))
                      for s, f, g in ((0, 360, 1), (0.08, 410, .7), (0.14, 440, .5), (0.18, 460, .3)) if t >= s)


def boing(t):
    return 0.45 * _env(t, 0.002, 0.1) * math.sin(TAU * (180 + 40 * math.sin(TAU * 22 * t)) * t)


def sand(t):
    return 0.2 * _env(t, 0.004, 0.02) * _noise()


def squeak(t):
    return 0.35 * _env(t, 0.006, 0.05) * math.sin(TAU * (1500 + 900 * math.sin(TAU * 9 * t)) * t)


def cheer(t):
    a = 0.0
    for s, f in ((0, 659.25), (0.1, 783.99), (0.2, 1046.5), (0.38, 783.99), (0.48, 1318.5)):
        if t >= s:
            a += _env(t - s, 0.004, 0.16) * (math.sin(TAU * f * (t - s)) + 0.3 * math.sin(2 * TAU * f * (t - s)))
    return 0.33 * a


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Miniature golf for one to four. Pull back from the ball and let go; the further, the harder.",
                    [("Game", ["New Round/N", "New Round for Two", "New Round for Three", "New Round for Four", "-",
                               "Give Up This Hole", "Sounds", "Forget the Best Round", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Practice", ["Straight and Narrow/1", "Round the Bend/2", "The Windmill/3", "The Duck Pond/4", "Up and Over/5",
                                   "Down the Pipes/6", "Dodgems/7", "Hedgehog Crossing/8", "The Volcano/9"])],
                    icons.ninegreens_app(), (800, 616), 7168,
                    snds=[(200, knock, 0.08), (201, splash, 0.5), (202, pipe, 0.35), (203, cup, 0.3), (204, boing, 0.4),
                          (205, sand, 0.08), (206, squeak, 0.2), (207, putt, 0.09), (208, cheer, 1.0)])
