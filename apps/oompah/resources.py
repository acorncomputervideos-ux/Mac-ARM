"""Oompah's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfOm"
NAME = "Oompah"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Makes tunes: notes on a grid, four players, a drummer, and a song put together from parts, for Jukebox to play.",
                    [("File", ["New/N", "Open…/O", "Save/S", "Save As…", "-", "Send to Jukebox/J", "Save as Sound…", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut Part/X", "Copy Part/C", "Paste Part/V", "Clear Part", "-", "Add Part to Song/A",
                               "Take Out of Song"]),
                     ("Tune", ["Play/P", "Play from the Start", "Play the Whole Song", "Record/R", "-", "Make Up a Tune/T", "Make Up Drums/D", "-",
                               "Up a Half-Step", "Down a Half-Step", "Up an Octave", "Down an Octave"]),
                     ("Key", ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "-", "Every Note", "Major", "Minor", "Five Notes",
                              "Blues"]),
                     ("Player", [])],
                    icons.oompah_app(), (952, 616), 8192, docs=[(b"NfOT", icons.oompah_document())])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save the changes to this tune first?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
