"""Sonar's resources (original): its menus, window, About box and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfSo"
NAME = "Sonar"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Sonar…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["Ping/P", "Stop/.", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Clear Log/K"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Sound", ["Sound On", "-", "Low", "Middle", "High"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    # documentProc (0) with no grow box: noGrowDocProc (4)
    rf.add(b"WIND", 128, r.wind_res(70, 60, 400, 560, 4, "Sonar"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (100, 300, 120, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 90, 384),
         "Sonar 1.0, a native Ninefold application. Type a host name or "
         "address and press Return: it pings four times and sounds a tone "
         "for each reply. Original code, in apps/sonar."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(132, 400, 128))
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 512 * 1024, 256 * 1024))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr("1.0") + r.pstr("1.0, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Sonar, a native Ninefold application"))
    icons.add_family(rf, 128, icons.sonar_app())
