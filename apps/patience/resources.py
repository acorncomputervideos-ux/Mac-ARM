"""Patience's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPt"
NAME = "Patience"


def flick(t):                                   # a card laid down
    return 0.55 * _env(t, 0.0008, 0.009) * (0.8 * _noise() + 0.5 * math.sin(2 * math.pi * 420 * t))


def riffle(t):                                  # a shuffle: quickening flicks
    a = 0.0
    for k in range(11):
        s = 0.33 * (1 - (1 - k / 11) ** 1.6)
        if t >= s:
            a += _env(t - s, 0.0008, 0.007)
    return 0.4 * a * _noise()


def home(t):                                    # a card home: two soft notes
    return 0.4 * (_env(t, 0.003, 0.07) * math.sin(2 * math.pi * 880 * t) +
                  (0.8 * _env(t - 0.06, 0.003, 0.1) * math.sin(2 * math.pi * 1318.5 * t) if t > 0.06 else 0))


def no(t):
    return 0.35 * _env(t, 0.004, 0.06) * math.sin(2 * math.pi * 150 * t)


def fanfare(t):
    a = 0.0
    for s, f in ((0, 523.25), (0.12, 659.25), (0.24, 783.99), (0.36, 1046.5), (0.62, 783.99), (0.74, 1046.5)):
        if t >= s:
            a += _env(t - s, 0.005, 0.22) * (math.sin(2 * math.pi * f * t) + 0.35 * math.sin(4 * math.pi * f * t))
    return 0.35 * a


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "The card game: build each suit from ace to king. Double-click a card to send it home, "
                    "press H for a hint.",
                    [("Game", ["New Game/N", "Same Cards Again", "-", "Hint/H", "Send Cards Home/F", "-",
                               "Turn One Card", "Turn Three Cards", "-", "Sounds", "Scores…", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Cards", ["Nines", "Hedgehogs", "Tide", "Night Sky", "Tartan"])],
                    icons.patience_app(), (780, 590), 7168,
                    snds=[(200, riffle, 0.4), (201, flick, 0.06), (202, home, 0.3), (203, no, 0.15), (204, fanfare, 1.3)])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
