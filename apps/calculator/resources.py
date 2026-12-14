"""Calculator's resources (original): its menus, window, About box and icon.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfCa"
NAME = "Calculator"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Calculator…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["Close/W", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130]))
    # noGrowDocProc (4); main() sizes it to the keypad
    rf.add(b"WIND", 128, r.wind_res(70, 700, 400, 940, 4, "Calculator"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (100, 300, 120, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 90, 384),
         "Calculator 2.0, a native Ninefold application. Decimal arithmetic, so "
         "0.1 + 0.2 is exactly 0.3. Keys: digits, + - x / = %, Esc clears, "
         "M adds to the memory and R recalls it. Original code, in apps/calculator."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(132, 400, 128))
    # SIZE -1: isHighLevelEventAware; a small heap is plenty
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 256 * 1024, 128 * 1024))
    rf.add(b"vers", 1, bytes([2, 0x00, 0x80, 0, 0, 0]) + r.pstr("2.0") + r.pstr("2.0, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Calculator, a native Ninefold application"))
    icons.add_family(rf, 128, icons.calculator_app())
