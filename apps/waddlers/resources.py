"""Waddlers' resources (original): its menus, window, About box and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfWd"
NAME = "Waddlers"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Waddlers…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "Game", ["Restart Level/R", "Pause/P", "-", "Faster", "Slower", "-",
                                                  "Everyone Out", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Level", ["First Steps/1", "Mind the Gap/2", "Underground/3",
                                                   "Wall to Wall/4", "Long Drop/5", "Odd Jobs/6"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131]))
    # zoomDocProc (8): 640 x 384, the field at twice its size and the panel
    rf.add(b"WIND", 128, r.wind_res(60, 40, 60 + 384, 40 + 640, 8, "Waddlers"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (120, 300, 140, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 110, 384),
         "Waddlers 1.1, a native Ninefold game. Little builders drop from "
         "a hatch: give them jobs (keys 1-5 pick one, then click a walker) "
         "so enough of them reach the hut. Original code and pictures, in "
         "apps/waddlers."),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(152, 400, 128))
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 8192 * 1024, 4096 * 1024))
    rf.add(b"vers", 1, bytes([1, 0x10, 0x80, 0, 0, 0]) + r.pstr("1.1") + r.pstr("1.1, a native Ninefold game"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Waddlers, a native Ninefold game"))
    icons.add_family(rf, 128, icons.waddlers_app())
