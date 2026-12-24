"""Stuck's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfSk"
NAME = "Stuck"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0", "Stops answering on purpose, for trying Force Quit.",
                    [("File", ["Quit/Q"])], icons.gauges_app(), (420, 170), 2560, grow=False)
