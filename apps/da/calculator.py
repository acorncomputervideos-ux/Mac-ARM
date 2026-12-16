"""Calculator's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfCa"
NAME = "Calculator"


def resources(rf, r):
    common.standard(rf, r, NAME, CREATOR, "1.0",
                    "Twelve digits, in fixed point; type the keys or click them.",
                    [("File", ["Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "Copy/C", "Paste/V", "Clear"])],
                    icons.calculator_app(), heap_kb=256)
    rf.add(b"WIND", 128, r.wind_res(80, 300, 344, 500, 4, "Calculator"))
