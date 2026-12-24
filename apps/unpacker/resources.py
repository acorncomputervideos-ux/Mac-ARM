"""Unpacker's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfZp"
NAME = "Unpacker"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Unpacks .zip archives beside themselves. Double-click an archive in the Finder, or choose Open.",
                    [("File", ["Open…/O", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"])],
                    icons.unpacker_app(), (440, 150), 1024, docs=[(b"ZIP ", icons.unpacker_doc())], top=150, grow=False)
