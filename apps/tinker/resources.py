"""Tinker's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
import jingles  # noqa: E402
import tinkerings  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfTk"
NAME = "Tinker"


def resources(rf, r):
    examples = tinkerings.projects()
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Make your own applications: draw the window, say what things do, press Run, and save it as a program with its own icon.",
                    [("File", ["New/N", "Open…/O", "-", "Save/S", "Save As…", "-", "Save as Application…/B", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut/X", "Copy/C", "Paste/V", "Delete", "Select All/A", "-", "Duplicate/D", "-", "Find…/F",
                               "Find Again/G", "-", "Tidy the Code/T"]),
                     ("Show", ["Design/1", "Code/2", "Pictures/3", "-", "Run/R", "Stop/."]),
                     ("Thing", ["Bring to Front", "Send to Back", "-", "Put in the Middle", "As Wide as the Window", "-", "What It Does…/E", "When the App Starts…"]),
                     ("Examples", list(examples))],
                    icons.tinker_app(), (980, 660), 24576,
                    snds=jingles.all_ten(),
                    docs=[(b"TkPr", icons.tinker_doc())])
    for i, data in enumerate(examples.values()):
        rf.add(b"TkEx", 128 + i, data)
