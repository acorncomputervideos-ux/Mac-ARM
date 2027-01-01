"""Pocket Post's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPp"
NAME = "Pocket Post"


def bell(t, f, d):
    return 0 if t < 0 else _env(t, .002, d) * (.5 * math.sin(2 * math.pi * f * t) + .2 * math.sin(2 * math.pi * f * 2.01 * t) * math.exp(-t * 9) + .08 * math.sin(2 * math.pi * f * 3.9 * t) * math.exp(-t * 22))


def come(t):                                    # a letter on the mat, and the bell
    return .5 * _env(t, .002, .04) * _noise() + .5 * _env(t, .002, .05) * math.sin(2 * math.pi * 120 * t) + .7 * bell(t - .09, 880, .18) + .7 * bell(t - .2, 1174.7, .34)


def sent(t):                                    # away it goes
    f = 380 + 900 * (t / .22) ** 2
    return .35 * _env(t, .03, .09) * math.sin(2 * math.pi * f * t) + .12 * _env(t, .05, .07) * _noise()


def hello(t):                                   # somebody is here
    return .7 * bell(t, 659.3, .15) + .7 * bell(t - .1, 880, .3)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Photos, files and words to and from your phone. The phone needs nothing but its camera.",
                    [("File", ["Send a File…/O", "Show What Has Come", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "-", "Send the Clipboard/D"]),
                     ("Phone", ["New Code…", "Clear the List", "-", "Open When the Computer Starts", "Sounds"])],
                    icons.pocketpost_app(), (800, 560), 8192, snds=[(201, come, .6), (202, sent, .25), (203, hello, .5)], top=90)
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (82, 286, 102, 380), "New Code"), (r.BUTTON, (82, 190, 102, 270), "Cancel"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 74, 384), "Every phone that has the old code is locked out, and has to point its camera at the new one.")]))
    rf.add(b"ALRT", 130, r.alrt_res(114, 400, 130))
    with open(os.path.join(HERE, "page.html"), "rb") as f:
        rf.add(b"HTML", 128, f.read())
    with open(os.path.join(HERE, "icon.png"), "rb") as f:       # for a phone's Home Screen: tools/icons.py's drawing, by icon.py
        rf.add(b"PNG ", 128, f.read())
