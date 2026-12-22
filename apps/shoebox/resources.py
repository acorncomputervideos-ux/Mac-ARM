"""Shoebox's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSb"
NAME = "Shoebox"
TAU = 2 * math.pi


def bell(t, f, d):
    return sum(g * math.exp(-t / (d * k)) * math.sin(TAU * f * m * t) for m, g, k in ((1, 1, 1), (2.76, .4, .5), (5.4, .15, .25))) * min(t / 0.001, 1)


def tune(notes, d):
    return lambda t: 0.34 * sum(bell(t - s, h, d) for s, h in notes if t >= s)


def pop(t):
    return 0.6 * _env(t, 0.001, 0.03) * math.sin(TAU * (300 + 3000 * t) * t)


def boop(t):
    return 0.45 * min(t / 0.005, 1) * math.exp(-t / 0.09) * math.sin(TAU * 330 * t)


def buzz(t):
    return 0.3 * min(t / 0.004, 1) * (1 if t < 0.35 else max(0, 1 - (t - 0.35) / 0.05)) * (1 if (t * 118) % 1 < 0.5 else -1)


def splash(t):
    return 0.6 * min(t / 0.01, 1) * math.exp(-t / 0.16) * _noise() + 0.2 * _env(t, 0.02, 0.1) * math.sin(TAU * (900 - 1200 * t) * t)


def quack(t):                                   # a buzz through a mouth that opens and shuts
    f = 270 - 140 * t
    wah = math.sin(math.pi * min(t / 0.24, 1))
    return 0.5 * wah * sum(math.sin(TAU * f * k * t) * math.exp(-((f * k - 700 - 700 * wah) / 420) ** 2) for k in range(1, 9))


def drum(t):
    return 0.7 * _env(t, 0.001, 0.09) * math.sin(TAU * (70 + 90 * math.exp(-t / 0.03)) * t) + 0.25 * _env(t, 0.0006, 0.012) * _noise()


def click(t):
    return 0.6 * _env(t, 0.0004, 0.006) * _noise()


C, E, G, C2, E2, G2 = 523.25, 659.25, 783.99, 1046.5, 1318.5, 1568.0


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Boxes of cards that you make yourself, with buttons, words, pictures and drawings that do things when they are clicked.",
                    [("File", ["New Box/N", "Open…/O", "-", "Save/S", "Save As…", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut/X", "Copy/C", "Paste/V", "Delete", "Select All/A", "-", "Find…/F", "Find Again/G"]),
                     ("Card", ["Change the Box/E", "-", "New Card/K", "Another Like This", "Delete Card", "Move It Earlier", "Move It Later", "-",
                               "Card's Script…", "Box's Script…", "-", "Next Card/]", "Previous Card/["]),
                     ("Thing", ["Button/1", "Field/2", "Words/3", "Picture/4", "Shape/5", "Draw/6", "-", "Duplicate/D", "Bring to Front",
                                "Send to Back", "-", "Script…/R"])],
                    icons.shoebox_app(), (880, 494), 8192,
                    snds=[(300, tune([(0, C2)], 0.35), 1.0), (301, pop, 0.12), (302, boop, 0.35),
                          (303, tune([(0, E2), (0.22, C2), (0.44, G)], 0.4), 1.4), (304, tune([(0, C), (0.1, E), (0.2, G), (0.34, C2)], 0.3), 1.1),
                          (305, buzz, 0.42), (306, splash, 0.6), (307, quack, 0.26), (308, drum, 0.35), (309, click, 0.03)],
                    docs=[(b"NfSB", icons.shoebox_doc())])
