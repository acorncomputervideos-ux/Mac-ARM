"""Green Baize's resources (original); tools/mkapp.py runs it."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "common"), HERE]
import appres  # noqa: E402
import cueres  # noqa: E402
import icons  # noqa: E402
import wordmark  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfGB"
NAME = "Green Baize"


def resources(rf, r):
    rf.add(b"NfNm", 128, wordmark.baize())
    appres.standard(rf, r, NAME, CREATOR, "1.3", "Snooker and pool in three dimensions, against six people or a friend.",
                    [("Game", ["New Game/N", "Give Up This Frame", "-", "See It Again/R", "-", "How to Play…", "-", "Quit/Q"]),
                     ("Edit", ["Take Back the Stroke/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("View", ["Whole Screen/F", "-", "Behind the Ball/1", "From Above/2", "Across the Table/3", "-", "Lines to Aim By/L", "Sounds"]),
                     ("Cloth", ["Green", "Blue", "Claret", "Purple"])],
                    icons.baize_app(), (1000, 640), 24576, snds=cueres.SOUNDS)
    cueres.how_box(rf, r)
