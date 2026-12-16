"""Key Caps' resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfKC"
NAME = "Key Caps"


def resources(rf, r):
    common.standard(rf, r, NAME, CREATOR, "1.0",
                    "What each key types in the keyboard layout in use.",
                    [("File", ["Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "Copy/C", "(Paste/V", "Clear"])],
                    icons.key_caps_app(), heap_kb=256)
    # 15 keys of 30 and the case, 12 either side; strip, keyboard, footer
    rf.add(b"WIND", 128, r.wind_res(400, 200, 400 + 240, 200 + 483, 4, "Key Caps"))
