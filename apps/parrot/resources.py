"""Parrot's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSq"
NAME = "Parrot"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Type something and it says it, in one of six voices. It can also read alerts aloud and "
                    "call out the hour.",
                    [("File", ["Open…/O", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear", "-", "Select All/A"]),
                     ("Say", ["Speak/S", "Stop/.", "-", "The Time/T", "A Joke/J", "What's on the Clipboard"])],
                    icons.parrot_app(), (580, 356), 2048, grow=False)
