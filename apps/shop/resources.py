"""Corner Shop's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import front  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfCs"
NAME = "Corner Shop"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.2",
                    "Games, applications and new versions of them, fetched from Ninefold's own shelf on the Internet.",
                    [("Shop", ["Look Again/R", "Show Updates/U", "-", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"])],
                    icons.shop_app(), (760, 520), 14336)
    rf.add(b"NfPi", 128, front.resource())
