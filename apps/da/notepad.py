"""Note Pad's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfNP"
NAME = "Note Pad"


def resources(rf, r):
    common.standard(rf, r, NAME, CREATOR, "1.0",
                    "Eight pages of notes, kept in Preferences; click the folded corner to turn the page.",
                    [("File", ["Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear", "-", "Select All/A"]),
                     ("Pad", ["Next Page/]", "Previous Page/[", "-", "First Page"])],
                    icons.note_pad_app())
    # noGrowDocProc (4), a pad's shape
    rf.add(b"WIND", 128, r.wind_res(80, 600, 330, 840, 4, "Note Pad"))
