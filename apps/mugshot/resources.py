"""Mugshot's resources (original): its menus, window, alerts and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import os
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfMg"
NAME = "Mugshot"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Mugshot…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New/N", "Open…/O", "-", "Close/W", "Save/S",
                                                  "Save As…", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Clear Face"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Face", ["Random/R", "New Case Number", "-",
                                                  "Move Part Up/U", "Move Part Down/D", "Put Part Back"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    # the photograph on the left, the parts on the right; noGrowDocProc (4)
    rf.add(b"WIND", 128, r.wind_res(48, 60, 472, 702, 4, "Mugshot"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (100, 300, 120, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 92, 384),
         "Mugshot 1.0, a native Ninefold application: put a face together from an "
         "e-fit kit's parts, haircuts, moustaches and all, in front of the height chart. "
         "The parts are pencil drawings from the kit sheet in apps/mugshot."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(132, 400, 128))
    # Save changes? 1 Save, 2 Cancel, 3 Don't Save (^0 the face, ^1 closing or quitting)
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (90, 310, 110, 380), "Save"),
        (r.BUTTON, (90, 224, 110, 294), "Cancel"),
        (r.BUTTON, (90, 74, 110, 174), "Don’t Save"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "Save the face “^0” before ^1?"),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([
        (r.BUTTON, (90, 310, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0"),
    ]))
    rf.add(b"ALRT", 130, r.alrt_res(122, 400, 130))
    # SIZE -1: isHighLevelEventAware, a 1.5 MB heap (1 MB at least)
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 1536 * 1024, 1024 * 1024))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr("1.0") + r.pstr("1.0, a native Ninefold application"))
    # the Finder's bundle: the application (local ID 0) and its faces, 'MUGS' files (local ID 1)
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhhhh", b"ICN#", 1, 0, 128, 1, 129) +
           struct.pack(">4shhhhh", b"FREF", 1, 0, 128, 1, 129))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(b"FREF", 129, b"MUGS" + struct.pack(">h", 1) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Mugshot, a native Ninefold application"))
    icons.add_family(rf, 128, icons.mugshot_app())
    icons.add_family(rf, 129, icons.mugshot_doc())
    # the face parts, cut from the kit sheet and dithered by tools/mugkit.py
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "parts.dat"), "rb") as f:
        data = f.read()
    assert data[:4] == b"MUGP"
    count, at = struct.unpack(">H", data[4:6])[0], 6
    for _ in range(count):
        pid, n = struct.unpack(">hI", data[at:at + 6])
        rf.add(b"MGPT", pid, data[at + 6:at + 6 + n])
        at += 6 + n
