"""Hello 68k's resources (original): menus, window, About alert, icon.
Run by tools/link68k.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"Nf68"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Hello 68k…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Shape", ["Circles", "Squares", "Rings"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    rf.add(b"WIND", 128, r.wind_res(70, 60, 380, 540, 4, "Hello 68k", visible=True))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (96, 300, 116, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 88, 384),
         "Hello 68k 1.0, a classic Macintosh application in 68k code, compiled from C "
         "with clang. Ninefold runs it with its 68k interpreter. Original code, in apps68k/hello."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(128, 400, 128))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr("1.0") + r.pstr("1.0, a 68k application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Hello 68k, a 68k application"))
    icons.add_family(rf, 128, icons.hello68k_app())
