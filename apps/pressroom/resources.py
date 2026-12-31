"""Press Room's resources (original; the outline fonts are
third_party/fonts/'s, SIL Open Font License); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfPr"
NAME = "Press Room"
FONTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "third_party", "fonts")


def done(t):
    """Two soft bells, a fourth apart."""
    v = 0.0
    for at, f in ((0.0, 659.3), (0.16, 880.0)):
        if t >= at:
            u = t - at
            v += 0.4 * math.exp(-u * 6) * (math.sin(2 * math.pi * f * u) + 0.3 * math.sin(4 * math.pi * f * u) * math.exp(-u * 9))
    return v


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "It finds the printers on your network, and prints on them.",
                    [("File", ["Print a File…/O", "Print a Test Page/T", "-", "Close/W", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Printer", ["Use This Printer", "Use PDF Files Instead", "-", "Look Again/R", "Type an Address…"])],
                    icons.pressroom_app(), (680, 470), 57344, snds=[(128, done, 0.9)], docs=[(b"PJob", icons.galley_document())], grow=False)
    i = 128
    for family in ("serif", "grotesque", "typewriter"):
        for style in ("plain", "bold", "italic", "bolditalic"):
            with open(os.path.join(FONTS, "ninefold-outline-%s-%s.ttf" % (family, style)), "rb") as f:
                rf.add(b"sfnt", i, f.read())
            i += 1
