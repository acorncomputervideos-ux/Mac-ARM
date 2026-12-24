"""Chess's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfCh"
NAME = "Chess"


def wood(t, f=1.0, a=1.0):                      # wood on wood: a few short, uneven tones and a click
    return a * (0.5 * _env(t, 0.0006, 0.022) * math.sin(2 * math.pi * 520 * f * t) + 0.35 * _env(t, 0.0006, 0.014) * math.sin(2 * math.pi * 1330 * f * t) +
                0.25 * _env(t, 0.0004, 0.035) * math.sin(2 * math.pi * 210 * f * t) + 0.3 * _env(t, 0.0003, 0.003) * _noise())


def take(t):
    return wood(t, 1.25, 0.7) + (wood(t - 0.075, 0.9) if t > 0.075 else 0)


def check(t):
    return wood(t) + (0.22 * _env(t - 0.05, 0.004, 0.16) * (math.sin(2 * math.pi * 740 * t) + 0.4 * math.sin(2 * math.pi * 1480 * t)) if t > 0.05 else 0)


def tune(notes, decay):
    def f(t):
        a = 0.0
        for s, hz in notes:
            if t >= s:
                a += _env(t - s, 0.005, decay) * (math.sin(2 * math.pi * hz * t) + 0.3 * math.sin(4 * math.pi * hz * t))
        return 0.28 * a
    return f


won = tune(((0, 392), (0.14, 523.25), (0.28, 659.25), (0.42, 783.99), (0.56, 1046.5)), 0.3)
lost = tune(((0, 440), (0.22, 349.23), (0.44, 293.66), (0.7, 220)), 0.35)


def no(t):
    return 0.3 * _env(t, 0.004, 0.05) * math.sin(2 * math.pi * 160 * t)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "Play the computer at six strengths, or a friend. Click or drag a man to move it; press H for a hint. "
                    "A click while it thinks hurries it.",
                    [("Game", ["New Game/N", "Open…/O", "Save As…/S", "-", "Hint/H", "Turn Board/T", "-", "First Move", "Back a Move/[",
                               "On a Move/]", "Last Move", "-", "Sounds", "-", "Quit/Q"]),
                     ("Edit", ["Take Back/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Players", ["You Are White", "You Are Black", "Two Players", "Computer Against Itself"]),
                     ("Level", ["Pawn (easiest)", "Knight", "Bishop", "Rook", "Queen", "King (hardest)"])],
                    icons.chess_app(), (832, 600), 7168,
                    snds=[(200, wood, 0.12), (201, take, 0.2), (202, check, 0.45), (203, won, 1.4), (204, lost, 1.5), (205, no, 0.14)])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
