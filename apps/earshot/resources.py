"""Earshot's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfEs"
NAME = "Earshot"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "Podcasts: find shows, follow them, and carry on where you left off. Shows are found with gpodder.net and fyyd.de.",
                    [("File", ["Find Shows/F", "Read a List of Shows…/O", "Save a List of Shows…", "-", "Look for New Episodes/R", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V"]),
                     ("Play", ["Play/P", "Back 15 Seconds/[", "Forward 30 Seconds/]", "Next/N", "Show What Is Playing/L", "-",
                               "0.8 of Its Speed", "Its Own Speed", "1.25 Times", "1.5 Times", "1.75 Times", "Twice", "-",
                               "Sleep in 15 Minutes", "Sleep in 30 Minutes", "Sleep in 45 Minutes", "Sleep in an Hour", "Sleep When This Ends"]),
                     ("Episode", ["Play", "Up Next/U", "Download/D", "Played/M", "-", "Delete Downloads I've Heard"]),
                     ("Show", ["Follow/K", "Download New Ones by Itself", "Mark All as Played", "-", "Open Its Website/B", "Copy Its Address"])],
                    icons.earshot_app(), (1000, 690), 40960)
