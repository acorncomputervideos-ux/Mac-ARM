"""Letterbox's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfLt"
NAME = "Letterbox"


def post(t):                                    # the flap, the flap again, and something on the mat
    def flap(u, f):
        return 0 if u < 0 else _env(u, 0.001, 0.05) * (0.5 * math.sin(2 * math.pi * f * u) + 0.3 * math.sin(2 * math.pi * f * 2.6 * u) + 0.35 * _noise())
    thud = 0 if t < 0.34 else _env(t - 0.34, 0.004, 0.07) * (0.6 * math.sin(2 * math.pi * 95 * (t - 0.34)) + 0.25 * _noise())
    return flap(t, 620) + 0.7 * flap(t - 0.16, 540) + thud


def sent(t):                                    # paper going away on the wind
    f = 300 + 1500 * min(t / 0.4, 1) ** 2
    return _env(t, 0.12, 0.22) * (0.4 * _noise() + 0.16 * math.sin(2 * math.pi * f * t))


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.3",
                    "Electronic mail: read with IMAP and sent with SMTP, always over a secure line.",
                    [("File", ["Write a Letter/N", "Get New Mail/G", "-", "Save Attachment…/S", "Save Letter as Text…", "-", "Account…/;", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Select All/A", "-", "Find/F", "-", "Check Spelling As You Type"]),
                     ("Letter", ["Reply/R", "Reply to All", "Forward", "-", "Mark as Unread/U", "Add Star/L", "-", "Delete/D", "-", "Fetch Older Letters"])],
                    icons.letterbox_app(), (940, 650), 13312, snds=[(201, post, 0.6), (202, sent, 0.6)])
    ask = {130: ("Delete", "This letter will be deleted for good. You can't undo this."),
           131: ("Throw Away", "There is a letter you haven't finished. Throw it away?"),
           132: ("Quit", "A letter is still being sent. If you quit now, it may not arrive.")}
    for n, (yes, text) in ask.items():
        rf.add(b"DITL", n, r.ditl_res([(r.BUTTON, (70, 286, 90, 380), yes), (r.BUTTON, (70, 190, 90, 270), "Cancel"),
                                       (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), text)]))
        rf.add(b"ALRT", n, r.alrt_res(102, 400, n))
