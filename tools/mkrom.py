#!/usr/bin/env python3
"""Build Ninefold's built-in resources (original code).

    mkrom.py OUT.rsrc

The kernel carries this resource file inside its image and opens it at
boot, below everything else in the resource chain, the way a Mac's ROM
resources sit below the System file. It holds what the built-in shell
needs before any disk is mounted: its menus ('MENU', 'MBAR') and window
templates ('WIND').

Formats: "Inside Macintosh: Macintosh Toolbox Essentials", chapters 3
(MENU, MBAR) and 4 (WIND).
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrc import ResourceFork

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


def wind_res(top, left, bottom, right, proc_id, title, visible=False, go_away=True, ref_con=0, position=0):
    return (struct.pack(">hhhhhhhhi", top, left, bottom, right, proc_id, int(visible), 0, int(go_away), ref_con)
            + pstr(title) + (struct.pack(">H", position) if position else b""))


# The shell's menus.
MENUS = [
    (128, APPLE_TITLE, ["About Ninefold…", "-", "Desktop Settings…", "(Chooser"]),
    (129, "File", ["New Folder/N", "Open Volume/O", "-", "Get Info/I", "-", "Close Window/W"]),
    (130, "Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V", "(Clear", "(Select All/A"]),
    (131, "View", ["(as Icons", "(as List", "-", "Clean Up"]),
    (132, "Special", ["(Empty Bin…", "Memory Test", "CPU Monitor", "Parallel Demo",
                      "QuickDraw Demo", "-", "Restart", "Shut Down"]),
    (133, "Help", ["Ninefold Help/?"]),
]

# The shell's windows: ID = 128 + kind (the kind is also the refCon).
# Bounds are the content area in global coordinates, for a 1024x768 screen.
ZOOM_NO_GROW = 12
WINDOWS = [
    (1, "About Ninefold", (111, 258, 414, 766)),
    (2, "Ninefold Help", (161, 288, 404, 736)),
    (3, "Volume", (121, 66, 444, 694)),
    (4, "CPU Monitor", (101, 248, 494, 776)),
    (5, "Parallel Demo", (81, 298, 434, 726)),
    (6, "Files", (85, 46, 498, 674)),
    (7, "Text", (71, 76, 544, 704)),
    (8, "Picture", (71, 66, 544, 714)),
    (9, "Desktop Settings", (141, 228, 414, 796)),
    (10, "QuickDraw Demo", (77, 212, 434, 812)),
]


def build():
    rf = ResourceFork()
    for mid, title, items in MENUS:
        rf.add(b"MENU", mid, menu_res(mid, title, items))
    rf.add(b"MBAR", 128, mbar_res([m[0] for m in MENUS]))
    for kind, title, (t, l, b, r) in WINDOWS:
        rf.add(b"WIND", 128 + kind, wind_res(t, l, b, r, ZOOM_NO_GROW, title, ref_con=kind), name=title)
    return rf


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as f:
        f.write(build().to_bytes())
