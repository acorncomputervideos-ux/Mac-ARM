"""Clock's resources (original): its menus, window, alerts and icon.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfCl"
NAME = "Clock"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Clock…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "(Cut/X", "Copy/C", "(Paste/V", "(Clear"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Clock", ["Second Hand", "24-Hour Time", "-", "Alarm On"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    rf.add(b"WIND", 128, r.wind_res(420, 700, 740, 960, 4, "Clock"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384),
         "Clock 2.0, a native Ninefold application: the time, the date and an alarm. "
         "Set the time itself in the Date & Time control panel. Original code, in apps/clock."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(122, 400, 128))
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (70, 300, 90, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "^0"),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(102, 400, 129))
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 1024 * 1024, 512 * 1024))
    rf.add(b"vers", 1, bytes([2, 0x00, 0x80, 0, 0, 0]) + r.pstr("2.0") + r.pstr("2.0, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Clock, a native Ninefold application"))
    icons.add_family(rf, 128, icons.clock_app())
