"""Safety Net's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSN"
NAME = "Safety Net"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Keeps a copy of your files on a USB stick, and what they were like before.",
                    [("File", ["Back Up Now/B", "Stop/.", "-", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Backups", ["Look at It/O", "Put Back/R", "Put Everything Back…", "-", "Back Up Each Hour", "Applications Too", "-", "Use Another Stick…"])],
                    icons.safetynet_app(), (680, 460), 9216)
