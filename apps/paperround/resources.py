"""Paper Round's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPR"
NAME = "Paper Round"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "The news from the papers and websites you choose (RSS and Atom), with a front page every morning.",
                    [("File", ["Add a Paper…/N", "Read a List of Papers…/O", "Save a List of Papers…", "-", "Look for News/R", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "-", "Find/F", "-", "Preferences…/;"]),
                     ("Paper", ["Details…/I", "Look Again", "Mark All as Read/K", "-", "Open Its Website", "-", "Remove…"]),
                     ("Story", ["Next/]", "Previous/[", "Next Unread/U", "-", "Open in the Web Browser/B", "What People Say", "Listen", "-", "Save/S", "Mark as Unread/M", "-",
                                "Read Aloud/L", "Copy Address", "-", "Larger Text/+", "Smaller Text/-"])],
                    icons.paperround_app(), (980, 680), 49152)
