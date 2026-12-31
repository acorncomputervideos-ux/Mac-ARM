"""The resources of VECTOR's booklet (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfVB"
NAME = "VECTOR Booklet"


def leaf(slow):
    """A page going over: air, and then the paper coming down flat."""
    was = [0., 0.]

    def at(t):
        q = t / .42
        a = min(1, .1 + .55 * math.sin(math.pi * min(q, 1)))      # brighter while it moves
        was[0] += a * (_noise() - was[0])
        was[1] += .06 * (was[0] - was[1])
        flap = 1 + .5 * math.sin(2 * math.pi * slow * t * (1 + t))
        land = math.exp(-((t - .36) / .018) ** 2) * .5
        return (.2 * math.sin(math.pi * min(q, 1)) ** 2 * flap + land * .55) * (was[0] - was[1])
    return at


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "The booklet of VECTOR: Beyond the Grid. \xa9 2026 Indigo Computers. All rights reserved.",
                    [("File", ["Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Go", ["Next Page", "Previous Page", "-", "Front Cover/1", "Contents/2", "Back Cover/3"])],
                    icons.vectorbook_app(), (1000, 520), 40960, snds=[(200, leaf(9), .46), (201, leaf(12), .46)])
    for n in range(1, 17):
        rf.add(b"NfPg", 128 + n, open(os.path.join(HERE, "pages", "%02d.jpg" % n), "rb").read())
