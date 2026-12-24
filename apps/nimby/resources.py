"""Nimby's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
sys.path.insert(0, HERE)
import appres  # noqa: E402
import art  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfNi"
NAME = "Nimby"
TAU = 2 * math.pi


def square(f, t):
    """A square wave with its corners off, as the chips of the time had it."""
    s = math.sin(TAU * f * t)
    return max(-1.0, min(1.0, s * 4))


def put(t):
    return 0.4 * _env(t, 0.001, 0.03) * (square(150 - 300 * t, t) + 0.7 * _noise())


def clear(t):
    return 0.5 * _env(t, 0.004, 0.13) * _noise() * (0.55 + 0.45 * square(31, t))


def no(t):
    return 0.25 * _env(t, 0.002, 0.09) * square(110 if t > 0.09 else 147, t)


def news(t):
    return 0.22 * sum(_env(t - s, 0.002, 0.05) * square(f, t - s) for s, f in ((0, 1046.5), (0.07, 1318.5)) if t >= s)


def alarm(t):
    return 0.24 * (1 if t < 1.3 else max(0, (1.45 - t) / 0.15)) * square(660 if int(t * 5) % 2 else 880, t)


def meow(t):
    """Two buzzing notes through a mouth that opens and shuts."""
    f = 420 + 330 * math.sin(math.pi * min(t / 0.75, 1)) - 90 * t
    meow.p = 0.0 if t == 0 else meow.p + f / 22050
    mouth = math.sin(math.pi * min(t / 0.8, 1))
    v = sum(math.sin(TAU * k * meow.p) * (1.0 / k) * math.exp(-((k * f - 700 - 1500 * mouth) / 900) ** 2 * 0.6) for k in range(1, 9))
    return 0.8 * mouth ** 0.7 * v


meow.p = 0.0


def wind(t):
    a = min(t / 0.5, 1) * min(max((2.0 - t) / 0.8, 0), 1)
    wind.v += (0.05 + 0.04 * math.sin(TAU * 0.9 * t)) * (_noise() - wind.v)
    return 2.2 * a * wind.v


wind.v = 0.0


def fanfare(t):
    a = 0.0
    for s, f, d in ((0, 523.25, .1), (.12, 659.25, .1), (.24, 783.99, .1), (.36, 1046.5, .16), (.56, 783.99, .1), (.68, 1046.5, .45)):
        if t >= s:
            a += _env(t - s, 0.003, d) * (square(f, t - s) + 0.6 * square(f / 2, t - s))
    return 0.17 * a


def click(t):
    return 0.3 * _env(t, 0.0005, 0.006) * square(1400, t)


def coin(t):
    return 0.2 * _env(t, 0.002, 0.12) * square(987.77 if t < 0.07 else 1318.5, t)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "A town to build: roads, homes, shops, works and power, the rates to set, and now and then a visitor.",
                    [("File", ["New Town…/N", "Open…/O", "-", "Save/S", "Save As…", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z"]),
                     ("Town", ["Money…/B", "What People Think…/P", "Graphs…/G", "-", "Borrow 5,000"]),
                     ("Speed", ["Pause", "Steady/1", "Quick/2", "Very Quick/3"]),
                     ("Map", ["The Town/0", "-", "Power", "Traffic", "Smoke", "Crime", "Land Value", "Police Cover", "Fire Cover", "Schools"]),
                     ("View", ["Night", "Seasons", "-", "Go to Trouble"]),
                     ("Trouble", ["Start a Fire", "Call a Whirlwind", "Let the Cat Out"])],
                    icons.nimby_app(), (952, 616), 6144,
                    snds=[(200, put, 0.12), (201, clear, 0.4), (202, no, 0.2), (203, news, 0.2), (204, alarm, 1.45), (205, meow, 0.85), (206, wind, 2.0),
                          (207, fanfare, 1.3), (208, click, 0.03), (209, coin, 0.35)],
                    docs=[(b"NfNT", icons.nimby_document())])
    rf.add(b"NfAr", 128, art.blob())
    with open(os.path.join(HERE, "..", "..", "art", "towns", "Edwinton.nim"), "rb") as f:
        rf.add(b"NfCt", 128, f.read())
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save this town first?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
