"""Puzzle's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPz"
NAME = "Puzzle"


def resources(rf, r):
    common.standard(rf, r, NAME, CREATOR, "1.0",
                    "Fifteen tiles to slide back into order.",
                    [("File", ["Close/W", "-", "Quit/Q"]),
                     ("Puzzle", ["Shuffle/S", "Put in Order"])],
                    icons.puzzle_app(), heap_kb=256)
    # the tray is 4 x 44 + 8 square, with 10 around it and a footer of 22
    rf.add(b"WIND", 128, r.wind_res(90, 120, 90 + 214, 120 + 204, 4, "Puzzle"))
