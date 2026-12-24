"""Ledger's resources (original); tools/mkapp.py runs it."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfLg"
NAME = "Ledger"
HELP = ("A formula begins with =  and can use + - * / ^ % & < > = and brackets, cells (B2) and blocks (B2:B9). "
        "Put $ before a part that should stay the same when copied.")
HELP2 = ("SUM  AVERAGE  MIN  MAX  COUNT  MEDIAN  IF  AND  OR  NOT  ROUND  INT  ABS  MOD  SQRT  PI  SUMIF  COUNTIF  LOOKUP  IFERROR  "
         "LEN  LEFT  RIGHT  UPPER  LOWER")


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "A spreadsheet: numbers, words and formulas in rows and columns, with charts.",
                    [("File", ["New/N", "Open…/O", "Save/S", "Save As…", "-", "Save Values as CSV…", "-", "Quit/Q"]),
                     ("Edit", ["Undo/Z", "Redo/Y", "-", "Cut/X", "Copy/C", "Paste/V", "Clear", "-", "Select All/A", "-", "Fill Down/D",
                               "Fill Right/R", "Fill Series"]),
                     ("Cells", ["Insert Rows", "Insert Columns", "Delete Rows", "Delete Columns", "-", "Sort Up", "Sort Down", "-",
                                "Add Up/T", "-", "Formulas…"]),
                     ("Look", ["Plain", "1,000", "1,000.00", "£1,000.00", "$1,000.00", "€1,000.00", "100%", "-", "Bold/B", "-", "Left",
                               "Middle", "Right", "-", "No Colour", "Yellow", "Green", "Blue", "Pink", "Orange", "Purple", "Grey"]),
                     ("Chart", ["Bars", "Lines", "Pie", "-", "No Chart"])],
                    icons.ledger_app(), (900, 620), 12800, docs=[(b"NfLD", icons.ledger_document())])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save the changes to this sheet first?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
    rf.add(b"DITL", 131, r.ditl_res([(r.BUTTON, (200, 380, 220, 460), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 96, 464), HELP),
                                     (r.STATTEXT | r.DISABLED, (100, 74, 190, 464), HELP2), (r.ICON | r.DISABLED, (10, 20, 42, 52), 128)]))
    rf.add(b"ALRT", 131, r.alrt_res(232, 480, 131))
