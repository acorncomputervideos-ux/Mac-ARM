#!/usr/bin/env python3
"""Build Ninefold's built-in resources (original code).

    mkrom.py OUT.rsrc

The kernel carries this resource file inside its image and opens it at
boot, below everything else in the resource chain, the way a Mac's ROM
resources sit below the System file. It holds what the built-in shell
needs before any disk is mounted: its menus ('MENU', 'MBAR'), window
templates ('WIND'), control templates ('CNTL'), alerts and dialogs
('ALRT', 'DLOG', 'DITL'), and two fonts ('FOND', 'NFNT'): the system
font, Ninefold System 12, and Ninefold Mono 10, as a Mac carries its
system font in ROM. The System file on the SD card adds the others. It
also holds the generic icon families ('ICN#', 'icl4', 'icl8'), original
artwork from tools/icons.py, under the standard IDs, and the alert
sounds ('snd '), synthesized by tools/sounds.py.

Formats: "Inside Macintosh: Macintosh Toolbox Essentials", chapters 3
(MENU, MBAR), 4 (WIND), 5 (CNTL) and 6 (ALRT, DLOG, DITL); "Inside
Macintosh: More Macintosh Toolbox", chapter 5 (icon families).
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrc import ResourceFork
import mksystem
import icons
import kchr
import sounds

ROM_FONTS = [
    (0, "Ninefold System", False, [("ninefold-system-12.bdf", 12, 0)]),
    # for Rescue, which comes before the System file is opened (it has these too)
    (3, "Ninefold Sans", False, [("ninefold-sans-12.bdf", 12, 0), ("ninefold-sans-14.bdf", 14, 0), ("ninefold-sans-14b.bdf", 14, mksystem.BOLD), ("ninefold-sans-24b.bdf", 24, mksystem.BOLD)]),
    (4, "Ninefold Mono", True, [("ninefold-mono-10.bdf", 10, 0)]),
]

CHECK_MARK = 0x12
APPLE_TITLE = "\x14"            # a one-character title: the system logo
BOLD = 1


def pstr(s):
    b = s.encode("mac_roman")
    assert len(b) < 256
    return bytes([len(b)]) + b


def menu_res(menu_id, title, items):
    """items: strings; "-" is a divider, a leading "(" disables, "text/K"
    gives a command key."""
    data = b""
    flags = 0xFFFFFFFF
    for i, it in enumerate(items, 1):
        cmd = 0
        if it.startswith("("):
            it = it[1:]
            if i <= 31:
                flags &= ~(1 << i)
        if it == "-" and i <= 31:
            flags &= ~(1 << i)
        if len(it) > 2 and it[-2] == "/":
            cmd = ord(it[-1])
            it = it[:-2]
        data += pstr(it) + bytes([0, cmd, 0, 0])
    # menuID, width, height (calculated at run time), menuProc ('MDEF' 0), enableFlags
    return struct.pack(">hhhII", menu_id, 0, 0, 0, flags) + pstr(title) + data + b"\0"


def mbar_res(ids):
    return struct.pack(">h", len(ids)) + b"".join(struct.pack(">h", i) for i in ids)


def pad_even(b):
    return b + (b"\0" if len(b) & 1 else b"")


def wind_res(top, left, bottom, right, proc_id, title, visible=False, go_away=True, ref_con=0, position=0):
    """'WIND': boundsRect, procID, visible and goAway (a byte each, then a
    fill byte), refCon, title, then (word aligned) the positioning word."""
    d = struct.pack(">hhhhhBxBxi", top, left, bottom, right, proc_id, int(visible), int(go_away), ref_con) + pstr(title)
    return pad_even(d) + struct.pack(">H", position) if position else d


# 'DITL' item types
USER, BUTTON, CHECKBOX, RADIO, RESCTRL, STATTEXT, EDITTEXT, ICON, DISABLED = 0, 4, 5, 6, 7, 8, 16, 32, 128


def ditl_res(items):
    """items: (type, (top, left, bottom, right), data); data is text, or an
    ID (int) for icon and resource-control items."""
    out = struct.pack(">h", len(items) - 1)
    for typ, (t, l, b, r), data in items:
        raw = struct.pack(">h", data) if isinstance(data, int) else data.encode("mac_roman")
        out += pad_even(struct.pack(">Ihhhh", 0, t, l, b, r) + bytes([typ, len(raw)]) + raw)
    return out


def alrt_res(height, width, ditl, stages=0x5555, position=0x300A):
    """'ALRT': boundsRect, itemsID, stages, positioning."""
    return struct.pack(">hhhhhHH", 0, 0, height, width, ditl, stages, position)


def dlog_res(height, width, proc_id, title, ditl, visible=True, go_away=False, position=0x300A):
    """'DLOG': boundsRect, procID, visible, goAway, refCon, itemsID, title, positioning."""
    d = struct.pack(">hhhhhBxBxih", 0, 0, height, width, proc_id, int(visible), int(go_away), 0, ditl) + pstr(title)
    return pad_even(d) + struct.pack(">H", position)


# The shell's menus.
MENUS = [
    (128, APPLE_TITLE, ["About This Computer…"]),        # the rest of the Indigo menu: src/toolbox/indigomenu.c
    (129, "File", ["New Folder/N", "Open/O", "Open Volume", "-", "Get Info/I", "Duplicate/D", "Make Alias/M", "-",
                   "Find…/F", "Find Again/G", "-", "Move to Bin", "Put Away/Y", "-", "Close Window/W"]),
    (130, "Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "(Clear", "Select All/A"]),
    (131, "View", ["as Icons", "as List", "-", "by Name", "by Date", "by Size", "by Kind", "-", "Clean Up", "Peek at Item"]),
    (132, "Special", ["Empty Bin…", "Eject/E", "-", "Edwin the Cat", "Give Edwin a Fish", "Edwin Talks", "Eyes in Menu Bar", "Snow and Lights", "Widgets", "-",
                      "Lock Screen", "Log Out…", "Sleep", "Restart…", "Shut Down…"]),       # with Option, more (desktop.c: special_extras)
    (134, "Label", ["None", "-", "Red", "Orange", "Yellow", "Green", "Blue", "Purple", "Grey"]),
    (133, "Help", ["Show Balloons", "-", "Ninefold Help/?", "Edwin Shows You Round"]),
]

# The shell's alerts and dialogs. An alert's icon comes from the call
# (StopAlert, NoteAlert, CautionAlert), drawn at (10, 20); text starts at 74.
CONFIRM_TEXT = "Are you sure you want to {} now?"
DITLS = {
    -16300: [(BUTTON, (66, 300, 86, 380), "Restart"), (BUTTON, (66, 208, 86, 288), "Cancel"),
          (STATTEXT | DISABLED, (14, 74, 54, 384), CONFIRM_TEXT.format("restart"))],
    -16299: [(BUTTON, (66, 300, 86, 380), "Shut Down"), (BUTTON, (66, 208, 86, 288), "Cancel"),
          (STATTEXT | DISABLED, (14, 74, 54, 384), CONFIRM_TEXT.format("shut down")),
          (BUTTON, (66, 20, 86, 100), "Restart"), (BUTTON, (66, 112, 86, 192), "Sleep")],
    -16293: [(BUTTON, (66, 310, 86, 380), "OK"), (STATTEXT | DISABLED, (14, 74, 54, 384), "^0")],     # a short message
    -16298: [(BUTTON, (90, 310, 110, 380), "OK"), (STATTEXT | DISABLED, (10, 74, 80, 384), "^0")],
    -16297: [(BUTTON, (96, 266, 116, 344), "Create"), (BUTTON, (96, 178, 116, 256), "Cancel"),
          (STATTEXT | DISABLED, (14, 20, 32, 344), "Name of the new folder:"),
          (EDITTEXT, (46, 23, 62, 341), "untitled folder")],
    -16296: [(BUTTON, (90, 300, 110, 380), "Replace"), (BUTTON, (90, 210, 110, 290), "Cancel"),
          (STATTEXT | DISABLED, (10, 74, 80, 384),
           "An item named \"^0\" already exists in this location. Do you want to replace it with the "
           "one you are ^1?")],
    -16295: [(BUTTON, (90, 300, 110, 380), "OK"), (BUTTON, (90, 210, 110, 290), "Cancel"),
          (STATTEXT | DISABLED, (10, 74, 80, 384),
           "The Bin contains ^0. Are you sure you want to permanently remove ^1?")],
    -16294: [(BUTTON, (96, 266, 116, 344), "Find"), (BUTTON, (96, 178, 116, 256), "Cancel"),
          (STATTEXT | DISABLED, (14, 20, 32, 344), "Find items whose names contain:"),
          (EDITTEXT, (46, 23, 62, 341), "")],
    -16292: [(BUTTON, (146, 266, 166, 344), "OK"), (BUTTON, (146, 178, 166, 256), "Cancel"),
          (STATTEXT | DISABLED, (14, 20, 32, 344), "Your town (or nothing, for no weather):"),
          (EDITTEXT, (46, 23, 62, 341), ""),
          (STATTEXT | DISABLED, (76, 20, 136, 344),
           "Its name and rough place are sent to open-meteo.com, a free weather service, and to nobody else.")],
    -16291: [(BUTTON, (90, 290, 110, 380), "Go Back"), (BUTTON, (90, 190, 110, 280), "Keep It"),
          (STATTEXT | DISABLED, (14, 20, 80, 384), "^0")],
    # A program quit badly (2.3): 1 Open Again, 2 OK, 4 Show Report.
    -16290: [(BUTTON, (90, 290, 110, 380), "Open Again"), (BUTTON, (90, 206, 110, 280), "OK"),
          (STATTEXT | DISABLED, (10, 74, 80, 384), "^0"), (BUTTON, (90, 20, 110, 124), "Show Report")],
    # Standard File (src/toolbox/stdfile.c), with the IDs the Mac used: Open, Save, Replace.
    # Items: 1 Open/Save, 2 Cancel, 3 folder pop-up, 4 list (with its scroll bar), 5 Desktop,
    # 6 the volume's name; Save adds 7 the prompt and 8 the name.
    -6042: [(BUTTON, (200, 322, 220, 406), "Open"), (BUTTON, (228, 322, 248, 406), "Cancel"),
            (USER, (10, 14, 30, 302), ""), (USER, (38, 14, 248, 302), ""),
            (BUTTON, (64, 322, 84, 406), "Desktop"), (STATTEXT | DISABLED, (40, 322, 56, 414), "")],
    -6043: [(BUTTON, (206, 322, 226, 406), "Save"), (BUTTON, (234, 322, 254, 406), "Cancel"),
            (USER, (10, 14, 30, 302), ""), (USER, (38, 14, 200, 302), ""),
            (BUTTON, (64, 322, 84, 406), "Desktop"), (STATTEXT | DISABLED, (40, 322, 56, 414), ""),
            (STATTEXT | DISABLED, (208, 14, 224, 302), "Save as:"),
            (EDITTEXT, (233, 17, 249, 299), "")],
    # The Print Manager (src/mac68k/printing.inc): Page Setup and Print, with the IDs
    # printer drivers used. Page Setup: 1 OK, 2 Cancel, 4 US Letter, 5 A4, 7 Portrait,
    # 8 Landscape. Print: 1 Print, 2 Cancel, 5 All, 6 From, 7 first page, 9 last page.
    -8192: [(BUTTON, (130, 266, 150, 344), "OK"), (BUTTON, (130, 178, 150, 256), "Cancel"),
            (STATTEXT | DISABLED, (14, 20, 30, 110), "Paper:"),
            (RADIO, (12, 116, 30, 230), "US Letter"), (RADIO, (12, 236, 30, 344), "A4"),
            (STATTEXT | DISABLED, (44, 20, 60, 110), "Orientation:"),
            (RADIO, (42, 116, 60, 230), "Portrait"), (RADIO, (42, 236, 60, 344), "Landscape"),
            (STATTEXT | DISABLED, (76, 20, 120, 344),
             "Pages have half-inch margins and are printed at 72 dots per inch.")],
    -8191: [(BUTTON, (130, 266, 150, 344), "Print"), (BUTTON, (130, 178, 150, 256), "Cancel"),
            (STATTEXT | DISABLED, (12, 20, 46, 344),
             "Ninefold prints to a PDF file in the Printouts folder on the card."),
            (STATTEXT | DISABLED, (60, 20, 76, 70), "Pages:"),
            (RADIO, (58, 76, 76, 136), "All"), (RADIO, (84, 76, 102, 136), "From:"),
            (EDITTEXT, (86, 142, 100, 182), "1"), (STATTEXT | DISABLED, (86, 192, 102, 212), "to"),
            (EDITTEXT, (86, 218, 100, 258), "")],
    -3996: [(BUTTON, (90, 300, 110, 380), "Replace"), (BUTTON, (90, 210, 110, 290), "Cancel"),
            (STATTEXT | DISABLED, (10, 74, 80, 384),
             "An item named \"^0\" already exists in this location. Do you want to replace it?")],
}
# The Finder's own alerts and dialogs have IDs in the range kept for the
# system (-32768 to 127; programs have 128 and up: "Inside Macintosh: More
# Macintosh Toolbox", ch. 1, resource IDs), so that a program asking for
# an ALRT 128 it lacks finds none, as on a Mac (0.72: csend did, and got
# the Finder's Restart alert with its own items).
FINDER_ID = -16300
ALERTS = [(FINDER_ID, 98, 400, FINDER_ID), (FINDER_ID + 1, 98, 400, FINDER_ID + 1), (FINDER_ID + 6, 98, 400, FINDER_ID + 7), (FINDER_ID + 7, 122, 400, FINDER_ID + 10),
          (FINDER_ID + 2, 122, 400, FINDER_ID + 2), (FINDER_ID + 3, 122, 400, FINDER_ID + 4),
          (FINDER_ID + 4, 122, 400, FINDER_ID + 5), (-3996, 122, 400, -3996),
          (FINDER_ID + 5, 122, 400, FINDER_ID + 2)]                     # +5: a notification (note)
MOVABLE_DBOX = 5
DBOX = 1
DIALOGS = [(FINDER_ID, 128, 364, MOVABLE_DBOX, "New Folder", FINDER_ID + 3), (FINDER_ID + 1, 128, 364, MOVABLE_DBOX, "Find", FINDER_ID + 6), (FINDER_ID + 2, 178, 364, MOVABLE_DBOX, "Weather", FINDER_ID + 8), (FINDER_ID + 3, 122, 400, MOVABLE_DBOX, "Refresh Rate", FINDER_ID + 9),                  # id, height, width, proc, title, DITL
           (-6042, 262, 420, DBOX, "", -6042), (-6043, 268, 420, DBOX, "", -6043),
           (-8192, 160, 364, MOVABLE_DBOX, "Page Setup", -8192), (-8191, 160, 364, MOVABLE_DBOX, "Print", -8191)]                  # id, height, width, proc, title, DITL

# The shell's windows: ID = 128 + kind (the kind is also the refCon).
# Bounds are the content area in global coordinates, for a 1024x768 screen.
ZOOM_NO_GROW = 12
WINDOWS = [
    (1, "About This Computer", (66, 250, 540, 774)),
    (2, "Ninefold Help", (66, 250, 576, 774)),
    (3, "Info", (121, 300, 431, 720)),
    (4, "CPU Monitor", (90, 226, 520, 798)),
    (5, "Parallel Demo", (81, 298, 434, 726)),
    (6, "Files", (85, 46, 498, 674)),
    (7, "Text", (71, 76, 544, 704)),
    (8, "Picture", (71, 66, 544, 714)),
    (9, "Desktop Settings", (111, 228, 534, 796)),
    (10, "QuickDraw Demo", (77, 212, 434, 812)),
    (11, "Keyboard", (161, 292, 461, 732)),
    (12, "Date & Time", (161, 262, 471, 762)),
    (13, "Appearance", (46, 202, 546, 834)),   # themes, pictures and the rest since 1.8
    (14, "Sound", (121, 252, 451, 772)),
    (15, "Network", (141, 242, 431, 782)),
    (16, "Wi-Fi", (121, 252, 481, 772)),
    (17, "Launcher", (101, 150, 261, 690)),
    (18, "Chooser", (141, 232, 411, 792)),
    (20, "Sharing", (131, 262, 391, 782)),    # 19: a drawer, which has no template
    (21, "Force Quit", (171, 322, 451, 702)),
    (22, "Software Update", (121, 262, 471, 762)),
    (23, "Screen Saver", (141, 262, 411, 762)),
    (24, "Bluetooth", (121, 252, 443, 772)),
    (25, "Controllers", (81, 232, 505, 792)),
    (26, "Found Items", (101, 162, 473, 822)),
    (27, "Find Anything", (121, 212, 541, 812)),
]


def cntl_res(top, left, bottom, right, proc_id, title="", value=0, visible=True, mx=0, mn=0, ref_con=0):
    """'CNTL': boundsRect, value, visible, max, min, procID, refCon, title."""
    return struct.pack(">hhhhhhhhhi", top, left, bottom, right, value, int(visible), mx, mn, proc_id, ref_con) + pstr(title)


SCROLL_BAR = 16
# The shell's control templates.
CONTROLS = [
    (128, (0, 0, 100, 16), SCROLL_BAR, ""),      # a vertical scroll bar; the shell places it
]



# The standard cursors, for GetCursor (Inside Macintosh Volume I: iBeamCursor
# 1, crossCursor 2, plusCursor 3, watchCursor 4). Drawn for Ninefold: '#' is
# black; the mask is the drawing grown by a pixel, so each shows on any
# background. Each is (id, hot spot (v, h), rows).
CURSORS = [
    (1, (11, 4), [
        "..##.##.........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "...###..........",
        "....#...........",
        "....#...........",
        "....#...........",
        "....#...........",
        "..##.##.........",
    ]),
    (2, (7, 7), [
        ".......#........",
        ".......#........",
        ".......#........",
        ".......#........",
        ".......#........",
        ".......#........",
        "................",
        "######...######.",
        "................",
        ".......#........",
        ".......#........",
        ".......#........",
        ".......#........",
        ".......#........",
        ".......#........",
        "................",
    ]),
    (3, (7, 7), [
        "......###.......",
        "......###.......",
        "......###.......",
        "......###.......",
        "......###.......",
        "......###.......",
        "###############.",
        "###############.",
        "###############.",
        "......###.......",
        "......###.......",
        "......###.......",
        "......###.......",
        "......###.......",
        "......###.......",
        "................",
    ]),
    (4, (8, 8), [
        "....########....",
        "....########....",
        "....########....",
        "...##########...",
        "..##........##..",
        ".##....#.....##.",
        ".#.....#......#.",
        ".#.....#......##",
        ".#.....####...##",
        ".#............#.",
        ".##..........##.",
        "..##........##..",
        "...##########...",
        "....########....",
        "....########....",
        "....########....",
    ]),
]


def curs_res(hot, rows):
    data = [int(r.replace(".", "0").replace("#", "1"), 2) for r in rows]
    mask = []
    for y in range(16):
        m = 0
        for dy in (-1, 0, 1):
            if 0 <= y + dy < 16:
                d = data[y + dy]
                m |= d | (d << 1) | (d >> 1)
        mask.append(m & 0xFFFF)
    return b"".join(struct.pack(">H", v) for v in data + mask) + struct.pack(">hh", hot[0], hot[1])


def build():
    rf = ResourceFork()
    for mid, title, items in MENUS:
        rf.add(b"MENU", mid, menu_res(mid, title, items))
    rf.add(b"MBAR", 128, mbar_res([m[0] for m in MENUS]))
    for kind, title, (t, l, b, r) in WINDOWS:
        rf.add(b"WIND", 128 + kind, wind_res(t, l, b, r, ZOOM_NO_GROW, title, ref_con=kind), name=title)
    for did, items in DITLS.items():
        rf.add(b"DITL", did, ditl_res(items))
    for aid, h, w, ditl in ALERTS:
        rf.add(b"ALRT", aid, alrt_res(h, w, ditl))
    for did, h, w, proc, title, ditl in DIALOGS:
        rf.add(b"DLOG", did, dlog_res(h, w, proc, title, ditl), name=title)
    for cid, (t, l, b, r), proc, title in CONTROLS:
        rf.add(b"CNTL", cid, cntl_res(t, l, b, r, proc, title))
    mksystem.add_fonts(rf, ROM_FONTS)
    for rid, draw in icons.GENERIC:             # the Finder's generic icons
        icons.add_family(rf, rid, draw())
    for rid, name, data in kchr.resources():    # keyboard layouts
        rf.add(b"KCHR", rid, data, name=name)
    sounds.add_sounds(rf)                       # alert sounds ('snd ')
    for rid, hot, rows in CURSORS:              # GetCursor's standard cursors
        rf.add(b"CURS", rid, curs_res(hot, rows))
    return rf


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as f:
        f.write(build().to_bytes())
