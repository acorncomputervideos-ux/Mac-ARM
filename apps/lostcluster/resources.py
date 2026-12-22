"""Lost Cluster's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfLc"
NAME = "Lost Cluster"


def printer(t):                                 # line after line after line
    if t < 0.25:
        return 0.4 * _env(t, 0.01, 0.06) * math.sin(2 * math.pi * 95 * t) + 0.1 * _noise() * _env(t, 0.01, 0.1)
    u = (t - 0.35) % 0.62
    if t < 0.35 or u > 0.48:
        return 0.0
    return 0.16 * (math.sin(2 * math.pi * 820 * t) + 0.8 * math.sin(2 * math.pi * 1240 * t)) * (0.6 + 0.4 * math.sin(2 * math.pi * 47 * t)) + 0.08 * _noise()


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "A mystery inside an old computer, told in words. Type what you would like to do.",
                    [("Story", ["New Story/N", "-", "Keep This Place/S", "Go Back to the Kept Place/R", "-", "Hint/H", "Read Aloud", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"])],
                    icons.lostcluster_app(), (760, 520), 4096, snds=[(201, printer, 2.6)])
