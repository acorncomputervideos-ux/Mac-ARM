"""Lightbox's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfLx"
NAME = "Lightbox"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "2.1",
                    "Looks at PNG, JPEG, GIF, WebP, SVG and BMP pictures, a folder at a time. Double-click for the real size, "
                    "drag to move about, Return for a slideshow.",
                    [("File", ["Open…/O", "Close/W", "-", "Use as Desktop Picture", "-", "Print…/P", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("View", ["Next Picture", "Previous Picture", "-", "Bigger/+", "Smaller/-", "Actual Size/1",
                               "Fit in Window/0", "-", "Turn/R", "-", "Slideshow/L", "Shuffle the Slideshow"])],
                    icons.lightbox_app(), (900, 640), 40960)
