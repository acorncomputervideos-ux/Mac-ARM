"""Paint's resources (original): its menus, window, alerts and icons.
Run by tools/mkapp.py, which gives it `rf` (a ResourceFork) and `r` (the
resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfPa"
NAME = "Paint"


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Paint…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New/N", "Open…/O", "-", "Close/W", "Save/S",
                                                  "Save As…", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V", "Clear"]))
    rf.add(b"MENU", 131, r.menu_res(131, "Tools", [
        "Pencil", "Brush", "Eraser", "Paint Bucket", "Line", "Spray Can", "Rectangle", "Oval",
        "Filled Rectangle", "Filled Oval", "Colour Picker"]))
    rf.add(b"MENU", 132, r.menu_res(132, "Lines", ["Thin", "Medium", "Thick"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130, 131, 132]))
    rf.add(b"WIND", 128, r.wind_res(48, 14, 470, 660, 4, "untitled"))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (100, 300, 120, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 90, 384),
         "Paint 2.0, a native Ninefold application. Keys: p b e f l s r o R O i choose the "
         "tools, 1 2 3 the line width; Shift draws straight lines, squares and circles. "
         "Pictures are BMP files. Original code, in apps/paint."),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(132, 400, 128))
    # Save changes? 1 Save, 2 Cancel, 3 Don't Save (^0 the picture, ^1 what is happening)
    rf.add(b"DITL", 129, r.ditl_res([
        (r.BUTTON, (90, 310, 110, 380), "Save"),
        (r.BUTTON, (90, 224, 110, 294), "Cancel"),
        (r.BUTTON, (90, 74, 110, 174), "Don’t Save"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "Save changes to the picture “^0” before ^1?"),
    ]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([
        (r.BUTTON, (70, 300, 90, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "^0"),
    ]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
    # two 576 x 432 pictures (the picture and its Undo copy) take about 2 MB
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, 4 * 1024 * 1024, 3 * 1024 * 1024))
    rf.add(b"vers", 1, bytes([2, 0x00, 0x80, 0, 0, 0]) + r.pstr("2.0") + r.pstr("2.0, a native Ninefold application"))
    rf.add(b"BNDL", 128, struct.pack(">4shh", CREATOR, 0, 1) +
           struct.pack(">4shhhhh", b"ICN#", 1, 0, 128, 1, 129) +
           struct.pack(">4shhhhh", b"FREF", 1, 0, 128, 1, 129))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(b"FREF", 129, b"BMPf" + struct.pack(">h", 1) + b"\0")
    rf.add(CREATOR, 0, r.pstr("Paint, a native Ninefold application"))
    icons.add_family(rf, 128, icons.paint_app())
    icons.add_family(rf, 129, icons.paint_doc())
