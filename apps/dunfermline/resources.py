"""Dunfermline Manager's resources (original); tools/mkapp.py runs it."""
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfDf"
NAME = "Dunfermline Manager"
TAU = 2 * math.pi


def load(path, name):
    s = importlib.util.spec_from_file_location(name, os.path.join(HERE, path))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def held(t, d, up=0.01, down=0.03):
    return max(0.0, min(1.0, t / up, (d - t) / down))


def blast(t, d):
    """A referee's whistle: two notes close together and the pea."""
    return held(t, d) * (0.3 * math.sin(TAU * 2780 * t + 0.9 * math.sin(TAU * 38 * t)) + 0.24 * math.sin(TAU * 2950 * t + 1.6 * math.sin(TAU * 38 * t)) + 0.05 * _noise())


def whistle(t):
    return blast(t, 0.42)


def long_whistle(t):
    for s, d in ((0, .22), (.32, .22), (.64, .8)):
        if s <= t < s + d:
            return blast(t - s, d)
    return 0.0


def kick(t):
    return 0.8 * _env(t, 0.001, 0.035) * math.sin(TAU * (150 - 500 * t) * t) + 0.25 * _env(t, 0.0005, 0.006) * _noise()


class Crowd:
    """Many voices at once: noise through two mouths' worth of resonance."""

    def __init__(self, shape, f0, f1, level):
        self.shape, self.f0, self.f1, self.level = shape, f0, f1, level
        self.a = self.b = self.c = self.d = 0.0

    def __call__(self, t):
        n = _noise()
        out = 0.0
        for i, k in enumerate((1.0, 1.9)):
            f = 2 * math.sin(math.pi * (self.f0 + (self.f1 - self.f0) * min(t / 1.2, 1)) * k / 22050)
            lo, bp = (self.a, self.b) if i == 0 else (self.c, self.d)
            lo += f * bp
            bp += f * (n - lo - 0.22 * bp)
            if i == 0:
                self.a, self.b = lo, bp
            else:
                self.c, self.d = lo, bp
            out += bp / k
        return self.level * self.shape(t) * out * (1 + 0.16 * math.sin(TAU * 5.3 * t) + 0.1 * math.sin(TAU * 8.9 * t))


roar = Crowd(lambda t: min(t / 0.12, 1) * max(0, 1 - max(0, t - 0.9) / 1.6) ** 1.4, 560, 720, 0.34)
groan = Crowd(lambda t: min(t / 0.18, 1) * max(0, 1 - max(0, t - 0.4) / 0.9) ** 1.3, 480, 270, 0.3)


def clap(t):
    clap.v *= 0.86
    if math.sin(t * 917.3) * math.sin(t * 2311.7 + 1) > 0.965:
        clap.v = 1.0
    return 0.5 * min(t / 0.15, 1) * max(0, 1 - max(0, t - 0.8) / 0.8) * (clap.v + 0.12) * _noise()


clap.v = 0.0


def click(t):
    return 0.4 * _env(t, 0.0005, 0.005) * math.sin(TAU * 1150 * t) + 0.12 * _env(t, 0.0003, 0.002) * _noise()


def cash(t):
    a = 0.3 * _env(t, 0.001, 0.02) * _noise()
    if t > 0.07:
        a += 0.24 * _env(t - 0.07, 0.001, 0.22) * (math.sin(TAU * 2093 * t) + 0.6 * math.sin(TAU * 3322 * t))
    return a


def no(t):
    return 0.22 * _env(t, 0.002, 0.1) * max(-1, min(1, 4 * math.sin(TAU * (110 if t > 0.09 else 147) * t)))


def paper(t):
    return 0.45 * (_env(t, 0.03, 0.05) + (_env(t - 0.12, 0.02, 0.06) if t > 0.12 else 0)) * _noise() * (0.6 + 0.4 * math.sin(TAU * 61 * t))


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "5.1",
                    "The football of 1996-97 in England and Scotland: pick the team, buy and sell, and keep the board happy. Players' ratings are our own guesses.",
                    [("File", ["New Game…/N", "Open…/O", "-", "Save/S", "Save As…", "-", "Quit/Q"]),
                     ("Pages", ["News/1", "Team/2", "Squad/3", "Training/4", "Games/5", "Tables/6", "Cups/7", "Statistics/8", "Market/9", "Staff", "Money", "Ground", "Clubs", "Manager", "Office/0", "Today"]),
                     ("Match", ["Kick Off/K", "Tactics…/T", "To the End/E", "-", "Slow", "Normal", "Fast", "-", "Follow the Ball", "Goal Replays", "-", "Sounds"])],
                    icons.dunfermline_app(), (952, 616), 8192,
                    snds=[(200, whistle, 0.45), (201, kick, 0.12), (202, roar, 2.5), (203, groan, 1.3), (204, click, 0.03), (205, cash, 0.6),
                          (206, no, 0.25), (207, clap, 1.6), (208, long_whistle, 1.5), (209, paper, 0.3)],
                    docs=[(b"NfDS", icons.dunfermline_document())])
    rf.add(b"NfDl", 128, load("art.py", "dunfermline_art").letters())
    rf.add(b"NfDc", 128, load("data.py", "dunfermline_data").blob())
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save this game first?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
