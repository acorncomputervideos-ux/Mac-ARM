"""The Fleapit's resources (original); tools/mkapp.py runs it."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfFp"
NAME = "Fleapit"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "A small cinema for the films on the card and on USB sticks. Please do not feed the cat in the front row.",
                    [("File", ["Open a Film…/O", "(Back to the Foyer/B", "Look for Films Again/L", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Film", ["Play/P", "From the Beginning/0", "-", "Back Ten Seconds/[", "On Ten Seconds/]", "-", "Louder/=", "Quieter/-", "-",
                               "Subtitles/T", "Fill the Window"])],
                    icons.fleapit_app(), (960, 600), 40960, docs=[(b"NfFM", icons.fleapit_document())])
    rf.add(b"DITL", 200, r.ditl_res([
        (r.BUTTON, (86, 300, 106, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (14, 74, 78, 384), "^0"),
    ]))
    rf.add(b"ALRT", 200, r.alrt_res(122, 400, 200))
