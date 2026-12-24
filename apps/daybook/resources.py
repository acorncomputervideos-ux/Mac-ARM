"""Daybook's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfDb"
NAME = "Daybook"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "A calendar. Double-click a day to add something to it; its reminder comes up whatever program is in front.",
                    [("File", ["New Event/N", "Delete Event", "-", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Go", ["Today/T", "Previous Month/[", "Next Month/]"])],
                    icons.daybook_app(), (900, 600), 10240)
