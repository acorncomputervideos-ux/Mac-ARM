"""Installer's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfIn"
NAME = "Installer"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Adds one application, or a newer version of it, from a package (.nfapp), and takes it away again.",
                    [("File", ["Open Package…/O", "Installed Applications/L", "-", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"])],
                    icons.installer_app(), (500, 340), 1024, docs=[(b"NfPK", icons.installer_doc())], top=120)
