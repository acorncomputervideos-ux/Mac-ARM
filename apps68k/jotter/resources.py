"""Jotter's resources (original): menus, window, alerts, icons, and the
bundle that tells the Finder its documents ('TEXT' files with creator
'NfJt') are Jotter's. Run by tools/link68k.py, which gives it `rf` (a
ResourceFork) and `r` (the resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfJt"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Jotter…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New/N", "Open…/O", "-", "Close/W", "Save/S",
                                                  "Save As…", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear",
                                                  "-", "Select All/A"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130]))
    rf.add(b"WIND", 128, r.wind_res(60, 80, 460, 600, 4, "untitled", visible=True))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (96, 300, 116, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 88, 384),
         "Jotter 1.0, a small text editor in 68k code, compiled from C with clang. It opens and saves "
         "plain text through Standard File and the File Manager. Original code, in apps68k/jotter."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(128, 400, 128))
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "Save"),
        (r.BUTTON, (90, 210, 110, 290), "Cancel"),
        (r.BUTTON, (90, 74, 110, 164), "Don't Save"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "Save changes to the document \"^0\" before closing?"),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0 (error ^1)"),
    ]))
    rf.add(b"ALRT", 130, r.alrt_res(122, 400, 130))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr("1.0") + r.pstr("1.0, a 68k text editor"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhhhh", b"ICN#", 1, 0, 128, 1, 129) +
           struct.pack(">4shhhhh", b"FREF", 1, 0, 128, 1, 129))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(b"FREF", 129, b"TEXT" + struct.pack(">h", 1) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Jotter, a 68k text editor"))
    icons.add_family(rf, 128, icons.jotter_app())
    icons.add_family(rf, 129, icons.jotter_doc())
