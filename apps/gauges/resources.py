"""Gauges's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfGa"
NAME = "Gauges"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Shows how busy the processor, memory and network are, how warm the computer is, and what is running.",
                    [("File", ["Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Program", ["Bring to Front/B", "Quit Program", "-", "Show the System's Threads/T"])],
                    icons.gauges_app(), (640, 560), 2560)
