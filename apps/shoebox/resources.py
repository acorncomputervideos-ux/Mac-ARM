"""Shoebox's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
import jingles  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSb"
NAME = "Shoebox"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Boxes of cards that you make yourself, with buttons, words, pictures and drawings that do things when they are clicked.",
                    [("File", ["New Box/N", "Open…/O", "-", "Save/S", "Save As…", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut/X", "Copy/C", "Paste/V", "Delete", "Select All/A", "-", "Find…/F", "Find Again/G"]),
                     ("Card", ["Change the Box/E", "-", "New Card/K", "Another Like This", "Delete Card", "Move It Earlier", "Move It Later", "-",
                               "Card's Script…", "Box's Script…", "-", "Next Card/]", "Previous Card/["]),
                     ("Thing", ["Button/1", "Field/2", "Words/3", "Picture/4", "Shape/5", "Draw/6", "-", "Duplicate/D", "Bring to Front",
                                "Send to Back", "-", "Script…/R"])],
                    icons.shoebox_app(), (880, 494), 8192,
                    snds=jingles.all_ten(),
                    docs=[(b"NfSB", icons.shoebox_doc())])
