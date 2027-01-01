"""Over the Fence's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfOF"
NAME = "Over the Fence"


def knock(t):                                   # on a gate: three
    def tap(u, f):
        return 0 if u < 0 else _env(u, .001, .045) * (.7 * math.sin(2 * math.pi * f * u) + .3 * math.sin(2 * math.pi * f * 2.7 * u) * math.exp(-u * 60) + .2 * _noise() * math.exp(-u * 90))
    return tap(t, 236) + tap(t - .16, 236) + tap(t - .32, 262)


def bell(t, f, d):
    return 0 if t < 0 else _env(t, .002, d) * (.5 * math.sin(2 * math.pi * f * t) + .22 * math.sin(2 * math.pi * f * 2.01 * t) * math.exp(-t * 8) + .1 * math.sin(2 * math.pi * f * 3.9 * t) * math.exp(-t * 20))


def talk(t):                                    # somebody says something
    return .8 * bell(t, 784, .12) + .8 * bell(t - .09, 1046.5, .2)


def home(t):                                    # a bicycle bell up the path
    return .7 * sum(bell(t - k * .07, 1568 if k % 2 else 1318.5, .25) for k in range(4))


def sent(t):                                    # up and over
    f = 420 + 520 * math.sin(math.pi * min(t / .2, 1))
    return .3 * _env(t, .02, .1) * math.sin(2 * math.pi * f * t)


def taken(t):                                   # it lands in the long grass
    return .5 * _env(t, .002, .05) * math.sin(2 * math.pi * 130 * t) + .25 * _env(t, .01, .09) * _noise() + .6 * bell(t - .16, 1046.5, .2) + .6 * bell(t - .26, 1318.5, .3)


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "The Ninefolds next door: talk, hand files over, and play games together. Sealed from house to house.",
                    [("File", ["Hand Something Over…/O", "Show What They Gave Me", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V"]),
                     ("Neighbour", ["Say Hello…/K", "-", "Play New Balls Please", "Play Square Go", "Play Skirting Board Grand Prix", "Play Chess", "-", "Forget This Neighbour…"]),
                     ("Street", ["Anybody Here Can See Me", "Open When the Computer Starts", "Sounds"])],
                    icons.fence_app(), (800, 570), 12288, snds=[(201, knock, .5), (202, talk, .5), (203, home, .6), (204, sent, .25), (205, taken, .7)], top=90)
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 286, 90, 380), "Forget"), (r.BUTTON, (70, 190, 90, 270), "Cancel"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "You won't be neighbours any more, and what the two of you have said is thrown away.")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
