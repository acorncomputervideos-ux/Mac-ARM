"""Corner Pocket's resources (original); tools/mkapp.py runs it."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "common"), HERE]
import appres  # noqa: E402
import cueres  # noqa: E402
import icons  # noqa: E402
import wordmark  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfCP"
NAME = "Corner Pocket"


def resources(rf, r):
    rf.add(b"NfNm", 128, wordmark.pocket())
    appres.standard(rf, r, NAME, CREATOR, "1.2", "Eight ball and nine ball, from above, against six people or a friend.",
                    [("Game", ["New Game/N", "Give Up This Frame", "-", "See It Again/R", "-", "How to Play…", "-", "Quit/Q"]),
                     ("Edit", ["Take Back the Stroke/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Table", ["Lines to Aim By/L", "Sounds", "-", "Green Cloth", "Blue Cloth", "Claret Cloth", "Purple Cloth"])],
                    icons.pocket_app(), (1000, 640), 16384, snds=cueres.SOUNDS)
    cueres.how_box(rf, r)
