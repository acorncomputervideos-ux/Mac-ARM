"""Sketch's resources (original): its menus, window, About box and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfSk"
NAME = "Sketch"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Sketch…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New/N", "Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Clear"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Pen", ["Thin", "Thick", "-", "Black", "Red", "Blue"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    # an 8-pixel-a-side margin under the menu bar; noGrowDocProc (4)
    rf.add(b"WIND", 128, r.wind_res(60, 40, 400, 520, 8, "Sketch"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384),
         "Sketch 1.0, a native Ninefold application. Draw with the mouse; "
         "the Pen menu changes the pen. Original code, in apps/sketch."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(122, 400, 128))
    # SIZE -1: isHighLevelEventAware (it takes the required Apple events), a 1 MB heap
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 1024 * 1024, 512 * 1024))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr("1.0") + r.pstr("1.0, a native Ninefold application"))
    # the Finder's bundle: owner 'NfSk', FREF 128 (APPL) uses icon family 128
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Sketch, a native Ninefold application"))
    icons.add_family(rf, 128, icons.sketch_app())
