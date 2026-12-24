"""Flipside's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfFs"
NAME = "Flipside"
TAU = 2 * math.pi


def done(t):                                    # two soft notes, going up
    return 0.3 * sum(min((t - s) / 0.004, 1) * math.exp(-(t - s) / 0.22) * (math.sin(TAU * f * t) + 0.3 * math.sin(TAU * 2 * f * t))
                     for s, f in ((0, 587.33), (0.13, 880.0)) if t >= s)


def word(t):                                    # a tap on a glass
    return 0.3 * min(t / 0.002, 1) * math.exp(-t / 0.12) * (math.sin(TAU * 1318.5 * t) + 0.4 * math.sin(TAU * 1975.5 * t))


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Finds the music that other people share, and fetches it from them (Soulseek).",
                    [("File", ["Sign In…/I", "Sign Out", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "Paste/V"]),
                     ("Show", ["Search/1", "Downloads/2", "Their Things/3", "Words/4", "Sharing/5"]),
                     ("Item", ["Fetch/F", "Fetch the Folder", "See What They Have", "-", "Say Something…", "Don't Hear Them", "-", "Pause/P", "Remove from List", "Show Its Folder", "-",
                               "Clear Those Done"]),
                     ("Limits", ["(Fetch at most", "As fast as it goes", "2 MB a second", "1 MB a second", "500 KB a second", "200 KB a second", "50 KB a second",
                                 "(Give at most", "As fast as it goes", "1 MB a second", "500 KB a second", "200 KB a second", "100 KB a second", "20 KB a second",
                                 "-", "Let Others Call In"])],
                    icons.flipside_app(), (900, 580), 40960, snds=[(300, done, 0.9), (301, word, 0.5)])
