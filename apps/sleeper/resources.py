"""Death Takes the Sleeper's resources (original); tools/mkapp.py runs it."""
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import tell  # noqa: E402  (which finds the first case's tools)
import paint  # noqa: E402
import band  # noqa: E402
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

at = importlib.util.spec_from_file_location("first_case", os.path.join(HERE, "..", "tessel", "resources.py"))
first = importlib.util.module_from_spec(at)
at.loader.exec_module(first)

TYPE, CREATOR = b"APPL", b"NfTz"
NAME = "Death Takes the Sleeper"
TAU = 2 * math.pi


def tap(t):                         # a long hammer on four wheels; and the last of them rings
    a = 0.0
    for k in range(3):
        u = t - k * .42
        if u >= 0:
            a += .34 * _env(u, .0005, .05) * (math.sin(TAU * 620 * u) + .5 * math.sin(TAU * 1490 * u)) + .12 * _env(u, .0003, .006) * _noise()
    return a + (.5 * first.ring(t - 1.26, 1174, ((1, .6, .6), (2.7, .35, .3), (5.2, .12, .1))) if t > 1.26 else 0)


def lever(t):
    a = .3 * _env(t, .002, .05) * _noise() + .3 * _env(t, .001, .06) * math.sin(TAU * 240 * t)
    if t > .22:
        u = t - .22
        a += .6 * _env(u, .001, .11) * math.sin(TAU * 92 * u) + .2 * _env(u, .0005, .03) * _noise() + .14 * _env(u, .001, .3) * math.sin(TAU * 710 * u)
    return a


def resources(rf, r):
    f = first
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Hogmanay, 1927: the Night Mail is fast in the snow, there is a dead man in Number Four, and Mr. Anatole Tessel is counting windows.",
                    [("File", ["New Case\u2026/N", "Open\u2026/O", "-", "Save/S", "Save As\u2026", "-", "Quit/Q"]),
                     ("Case", ["Notebook/B", "Deduction Board/D", "Show What Can Be Clicked/K", "-", "Slow Talk", "Normal Talk", "Quick Talk", "-", "Music/M", "Sounds", "Voices", "-", "Opening Titles", "What Has Been Said/R"])],
                    icons.sleeper_app(), (960, 600), 16384,
                    snds=[(200, f.click, .04), (201, f.chime, 1.3), (202, tap, 2.2), (203, f.phone, 1.2), (204, f.typing, 1.1), (205, f.glass, .6),
                          (206, f.whistle, .9), (207, f.note, .7), (208, f.bell, 2.6), (209, f.bong, 3.6), (210, lever, .8)],
                    docs=[(b"NfTZ", icons.sleeper_document())])
    rf.add(b"NfTs", 128, tell.pack().blob())
    rf.add(b"NfTa", 128, paint.blob())
    for k, b in enumerate(band.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    f.alerts(rf, r)
