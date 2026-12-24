"""Night Fair's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfNF"
NAME = "Night Fair"
TAU = 2 * math.pi


def bell(t, f, d):                              # a struck chime: partials that die at their own rates
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t)
               for m, g, k in ((1, 1, 1), (2.76, .45, .5), (5.4, .2, .25))) * min(t / 0.001, 1)


def tune(notes, d):
    def f(t):
        return 0.34 * sum(bell(t - s, h, d) for s, h in notes if t >= s)
    return f


def flip(t):                                    # a solenoid: a clack and its thump
    return 0.6 * _env(t, 0.0006, 0.007) * _noise() + 0.5 * _env(t, 0.001, 0.02) * math.sin(TAU * 130 * t)


def bumper(t):
    return 0.5 * _env(t, 0.0008, 0.012) * _noise() + 0.6 * _env(t, 0.001, 0.05) * math.sin(TAU * (330 - 1400 * t) * t) + 0.2 * bell(t, 1568, 0.05)


def sling(t):
    return 0.5 * _env(t, 0.0006, 0.008) * _noise() + 0.5 * _env(t, 0.001, 0.03) * math.sin(TAU * (240 - 900 * t) * t)


def target(t):
    return 0.45 * _env(t, 0.0006, 0.01) * _noise() + 0.35 * bell(t, 880, 0.08)


def spin(t):
    return 0.35 * _env(t, 0.0005, 0.006) * (_noise() + math.sin(TAU * 1900 * t))


def launch(t):                                  # the spring lets go, and the ball rolls away
    return 0.5 * _env(t, 0.001, 0.03) * math.sin(TAU * (90 + 500 * t) * t) + 0.16 * _env(t, 0.05, 0.16) * _noise()


def drain(t):                                   # down it goes
    f = 392 * 2 ** (-t * 1.1)
    return 0.4 * min(t / 0.01, 1) * math.exp(-t / 0.4) * (math.sin(TAU * f * t) + 0.3 * math.sin(TAU * 2 * f * t))


def tilt(t):
    return 0.35 * min(t / 0.004, 1) * (1 if t < 0.45 else max(0, 1 - (t - 0.45) / 0.05)) * (1 if (t * 97) % 1 < 0.5 else -1)


def kick(t):
    return 0.6 * _env(t, 0.0008, 0.014) * _noise() + 0.6 * _env(t, 0.001, 0.05) * math.sin(TAU * 105 * t)


C, D, E, G, A, C2, E2, G2 = 523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1318.5, 1568.0
bank = tune([(0, G), (0.09, C2), (0.18, E2), (0.32, G2)], 0.16)
jackpot = tune([(0, C2), (0.08, E2), (0.16, G2), (0.28, C2), (0.36, E2), (0.44, G2), (0.6, 2093)], 0.2)
saucer = tune([(0, E), (0.1, A), (0.2, C2)], 0.14)
lane = tune([(0, C2), (0.05, G2)], 0.09)
highbell = tune([(0, 1174.7), (0.02, 1174.7 * 2.01)], 0.3)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "2.0",
                    "Pinball at the fairground, after dark, in 32 colours. Z and / work the flippers; hold Space and let go to send the ball up.",
                    [("Game", ["New Game/N", "-", "Sounds", "How to Play…", "Forget the Best Scores", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"])],
                    icons.nightfair_app(), (640, 690), 7168, top=46,
                    snds=[(200, flip, 0.09), (201, bumper, 0.2), (202, sling, 0.12), (203, target, 0.25), (204, lane, 0.35),
                          (205, spin, 0.03), (206, launch, 0.5), (207, drain, 1.0), (208, saucer, 0.6), (209, bank, 0.9),
                          (210, jackpot, 1.3), (211, highbell, 0.8), (212, tilt, 0.5), (213, kick, 0.2)])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
