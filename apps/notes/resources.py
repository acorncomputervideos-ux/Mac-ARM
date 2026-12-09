"""Notes's resources (original): its menus, window, About box and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfNt"
NAME = "Notes"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Notes…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New/N", "Open…/O", "-", "Close/W", "Save/S",
                                                  "Save As…", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear",
                                                  "-", "Select All/A"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130]))
    rf.add(b"WIND", 128, r.wind_res(90, 300, 330, 700, 4, "Note 1"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384),
         "Notes 1.1, a native Ninefold application: notes typed with TextEdit, "
         "saved as text files. Original code, in apps/notes."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(122, 400, 128))
    rf.add(b"vers", 1, bytes([1, 0x10, 0x80, 0, 0, 0]) + r.pstr("1.1") + r.pstr("1.1, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Notes, a native Ninefold application"))
    icons.add_family(rf, 128, icons.notes_app())
