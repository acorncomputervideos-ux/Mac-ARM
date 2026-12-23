"""Foolscap's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfFc"
NAME = "Foolscap"


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "A word processor: letters, stories and reports, page by page as they will print.",
                    [("File", ["New/N", "Open…/O", "Save/S", "Save As…", "-", "Save as Plain Text…", "-", "Print/P", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut/X", "Copy/C", "Paste/V", "Clear", "-", "Select All/A", "-", "Find and Replace/F",
                               "Find Next/G", "-", "Put In the Date/D", "Curly Quotes"]),
                     ("Font", ["Serif", "Book", "Grotesque", "Sans", "Typewriter", "Mono"]),
                     ("Size", ["9", "10", "12", "14", "18", "24", "30", "36"]),
                     ("Look", ["Plain/T", "Bold/B", "Italic/I", "Underlined/U", "Struck Out", "-", "Black", "Red", "Orange", "Green", "Blue", "Purple",
                               "Grey", "Pink", "-", "No Highlighter", "Yellow Highlighter", "Green Highlighter", "Pink Highlighter"]),
                     ("Paragraph", ["Body/0", "Title/1", "Heading/2", "Subheading/3", "Quote/4", "-", "Left/L", "Centred/E", "Right/R", "Justified/J", "-",
                                    "Single Spaced", "One and a Half", "Double Spaced", "Space After", "-", "Bullets", "Numbers", "-",
                                    "Indent More/]", "Indent Less/[", "-", "Start on a New Page"]),
                     ("Page", ["A4", "US Letter", "-", "Narrow Margins", "Modest Margins", "Normal Margins", "Wide Margins", "-", "Page Numbers"]),
                     ("Picture", ["Put In a Picture…/K", "-", "Actual Size", "Half Size", "As Wide as the Page", "-", "Save the Picture…"]),
                     ("Spelling", ["Check As You Type", "Next Doubtful Word/;", "-", "British English", "American English"])],
                    icons.foolscap_app(), (880, 690), 45056, docs=[(b"RTF ", icons.foolscap_document())])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save the changes to this document first?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
