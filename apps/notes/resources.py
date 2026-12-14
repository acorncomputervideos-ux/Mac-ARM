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
                                                  "-", "Select All/A", "-", "Find…/F", "Find Again/G"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Font", []))      # filled with the font families at launch
    rf.add(b"MENU", 132, r.menu_res(132, "Size", ["9", "10", "12", "14", "18", "24"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131, 132]))
    rf.add(b"WIND", 128, r.wind_res(90, 300, 330, 700, 4, "Note 1"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384),
         "Notes 1.4, a native Ninefold application: notes typed with TextEdit, "
         "saved as text files, with Find. Original code, in apps/notes."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(122, 400, 128))
    # Save changes? 1 Save, 2 Cancel, 3 Don't Save (^0 the note, ^1 closing or quitting)
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (90, 310, 110, 380), "Save"),
        (r.BUTTON, (90, 224, 110, 294), "Cancel"),
        (r.BUTTON, (90, 74, 110, 174), "Don’t Save"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "Save changes to the note “^0” before ^1?"),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    # Find: 1 Find, 2 Cancel, 3 the label, 4 the text to find
    rf.add(b"DITL", 130, r.ditl_res([
        (r.BUTTON, (70, 250, 90, 320), "Find"),
        (r.BUTTON, (70, 164, 90, 234), "Cancel"),
        (r.STATTEXT | r.DISABLED, (14, 16, 30, 60), "Find:"),
        (r.EDITTEXT, (14, 64, 30, 320), ""),
        (r.STATTEXT | r.DISABLED, (40, 64, 56, 320), "Upper and lower case match alike."),
    ]))
    rf.add(b"DLOG", 130, r.dlog_res(104, 336, 1, "Find", 130))
    # SIZE -1: isHighLevelEventAware (it takes the required Apple events),
    # a 1 MB heap (512 KB at least)
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 1024 * 1024, 512 * 1024))
    rf.add(b"vers", 1, bytes([1, 0x40, 0x80, 0, 0, 0]) + r.pstr("1.4") + r.pstr("1.4, a native Ninefold application"))
    # the Finder's bundle: the application (local ID 0) and its notes, TEXT files (local ID 1)
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhhhh", b"ICN#", 1, 0, 128, 1, 129) +
           struct.pack(">4shhhhh", b"FREF", 1, 0, 128, 1, 129))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(b"FREF", 129, b"TEXT" + struct.pack(">h", 1) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Notes, a native Ninefold application"))
    icons.add_family(rf, 128, icons.notes_app())
    icons.add_family(rf, 129, icons.notes_doc())
