"""Galley's resources (original; the outline fonts are third_party/fonts/'s,
SIL Open Font License); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfGy"
NAME = "Galley"
FONTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "third_party", "fonts")


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.2",
                    "It shows PDF files: what you print, and other people's.",
                    [("File", ["Open…/O", "-", "About This Document…/I", "-", "Print…/P", "-", "Quit/Q"]),
                     ("Edit", ["Copy/C", "Select All/A", "-", "Find/F", "Find Next/G", "Find Previous"]),
                     ("View", ["Fit Width/1", "Whole Page/2", "Actual Size/0", "-", "Larger/+", "Smaller/-"]),
                     ("Go", ["Next Page", "Previous Page", "-", "First Page", "Last Page", "-", "Back/["])],
                    icons.galley_app(), (920, 700), 57344, docs=[(b"PDF ", icons.galley_document())])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    i = 128
    for family in ("serif", "grotesque", "typewriter"):
        for style in ("plain", "bold", "italic", "bolditalic"):
            with open(os.path.join(FONTS, "ninefold-outline-%s-%s.ttf" % (family, style)), "rb") as f:
                rf.add(b"sfnt", i, f.read())
            i += 1
