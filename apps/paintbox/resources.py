"""Paintbox's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPb"
NAME = "Paintbox"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "Brushes, a spray can, fills, patterns, shapes, stamps, words and effects. Paintings are PNG files.",
                    [("File", ["New/N", "Open…/O", "Save/S", "Save As…", "-", "Use as Desktop Picture", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut/X", "Copy/C", "Paste/V", "Clear", "-", "Select All/A", "Let Go/D",
                               "See-Through Selection"]),
                     ("Picture", ["Flip Across", "Flip Down", "Turn Right/R", "Turn Left/L", "-", "Crop to Selection", "-", "Card: 400 x 300",
                                  "Postcard: 640 x 400", "Paper: 800 x 540", "Screen: 1024 x 768", "Wide: 1280 x 720"]),
                     ("Effects", ["Invert/I", "Lighter", "Darker", "More Contrast", "Greys", "Old Photograph", "Fewer Colours", "-", "Blur/B",
                                  "Sharpen", "Mosaic", "Emboss"]),
                     ("Font", []),
                     ("Style", ["12", "14", "18", "24", "36", "48", "72", "-", "Bold", "Italic", "Underline"]),
                     ("View", ["Zoom In/=", "Zoom Out/-", "Actual Size/1", "-", "Pixel Grid"])],
                    icons.paintbox_app(), (960, 660), 55296)
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save the changes to this painting first?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
