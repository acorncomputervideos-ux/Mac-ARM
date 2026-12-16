"""Scrapbook's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSb"
NAME = "Scrapbook"


def resources(rf, r):
    common.standard(rf, r, NAME, CREATOR, "1.0",
                    "Pictures and text to use again, kept in Preferences.",
                    [("File", ["Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear"])],
                    icons.scrapbook_app(), heap_kb=1536)
    rf.add(b"WIND", 128, r.wind_res(110, 330, 110 + 300, 330 + 400, 4, "Scrapbook"))
