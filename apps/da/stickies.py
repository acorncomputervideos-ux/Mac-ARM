"""Stickies' resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSt"
NAME = "Stickies"


def resources(rf, r):
    common.standard(rf, r, NAME, CREATOR, "1.0",
                    "Coloured notes for the screen, kept in Preferences.",
                    [("File", ["New Note/N", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear", "-", "Select All/A"]),
                     ("Color", ["Yellow", "Blue", "Green", "Pink", "Purple", "Grey"])],
                    icons.stickies_app())
    # closing a note with writing on it: Delete (1) or Cancel (2)
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (70, 290, 90, 370), "Delete"),
        (r.BUTTON, (70, 200, 90, 280), "Cancel"),
        (r.STATTEXT | r.DISABLED, (10, 74, 60, 374),
         "Delete this note? What is written on it will be gone."),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(100, 390, 129))
