"""Jotter's resources (original): menus, window, alerts, icons, a picture
for the About box, and the
bundle that tells the Finder its documents ('TEXT' files with creator
'NfJt') are Jotter's. Run by tools/link68k.py, which gives it `rf` (a
ResourceFork) and `r` (the resource helpers from tools/mkrom.py)."""
import struct

import icons

TYPE, CREATOR = b"APPL", b"NfJt"
PICITEM = 64


def about_picture():
    """'PICT' 128: a notepad and a pencil, 64 x 64, drawn here as an extended
    version 2 picture (opcodes from Inside Macintosh: Imaging With QuickDraw,
    appendix A)."""
    out = bytearray()

    def op(o, data=b""):
        if len(out) & 1:
            out.append(0)
        out.extend(struct.pack(">H", o) + data)

    def rect(t, l, b, r):
        return struct.pack(">hhhh", t, l, b, r)

    def pt(v, h):
        return struct.pack(">hh", v, h)

    def fg(rgb):                                # RGBFgCol, from 0xRRGGBB
        r, g, b = rgb >> 16, rgb >> 8 & 255, rgb & 255
        op(0x001A, struct.pack(">HHH", r * 257, g * 257, b * 257))

    frame = rect(0, 0, 64, 64)
    op(0x0011, b"\x02\xff")                      # version 2
    op(0x0C00, struct.pack(">hhII", -2, 0, 0x480000, 0x480000) + frame + b"\0\0\0\0")
    op(0x001E)                                  # DefHilite
    op(0x0001, struct.pack(">h", 10) + frame)   # clip: the frame
    fg(0x808080); op(0x0031, rect(8, 12, 62, 56))       # shadow
    fg(0xFFF4B0); op(0x0031, rect(6, 10, 60, 54))       # the paper
    fg(0xC03030); op(0x0031, rect(6, 10, 14, 54))       # its binding
    fg(0x80A8E0)
    for y in range(22, 58, 6):                  # ruled lines
        op(0x0020, pt(y, 14) + pt(y, 50))
    fg(0xD02020); op(0x0020, pt(15, 18) + pt(59, 18))   # the margin
    fg(0x000000); op(0x0030, rect(6, 10, 60, 54))       # outline
    for x in range(16, 52, 8):                  # rings
        op(0x0050, rect(3, x, 10, x + 4))
    op(0x0007, pt(5, 5))                        # pencil: a thick orange stroke
    fg(0xF0A020); op(0x0020, pt(44, 26) + pt(14, 56))
    fg(0xF4C8A0); op(0x0020, pt(48, 22) + pt(45, 25))   # the wood
    op(0x0007, pt(2, 2))
    fg(0x303030); op(0x0020, pt(50, 20) + pt(49, 21))   # the lead
    fg(0xE08080); op(0x0007, pt(5, 5)); op(0x0020, pt(13, 57) + pt(11, 59))  # eraser
    op(0x00FF)
    return struct.pack(">H", (10 + len(out)) & 0xFFFF) + frame + bytes(out)


def resources(rf, r):
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About Jotter…"]))
    rf.add(b"MENU", 129, r.menu_res(129, "File", ["New/N", "Open…/O", "-", "Close/W", "Save/S",
                                                  "Save As…", "-", "Quit/Q"]))
    rf.add(b"MENU", 130, r.menu_res(130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "Clear",
                                                  "-", "Select All/A"]))
    rf.add(b"MBAR", 128, r.mbar_res([128, 129, 130]))
    rf.add(b"WIND", 128, r.wind_res(60, 80, 460, 600, 4, "untitled", visible=True))
    rf.add(b"PICT", 128, about_picture())
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (96, 300, 116, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 84, 88, 384),
         "Jotter 1.0, a small text editor in 68k code, compiled from C with clang. It opens and saves "
         "plain text through Standard File and the File Manager. Original code, in apps68k/jotter."),
        (PICITEM | r.DISABLED, (12, 10, 76, 74), 128),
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
