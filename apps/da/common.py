"""What the Indigo menu items' resource scripts share (original): the
menu bar, the About box, the 'SIZE', 'vers' and bundle resources and the
icon family. Each item's script (notepad.py and the others) calls
`standard` from its resources(rf, r)."""
import struct

import icons


def standard(rf, r, name, creator, version, about, menus, icon, heap_kb=512):
    """menus: [(title, items)], after the Indigo menu (ID 128); IDs 129 on."""
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About %s…" % name]))
    ids = [128]
    for k, (title, items) in enumerate(menus):
        rf.add(b"MENU", 129 + k, r.menu_res(129 + k, title, items))
        ids.append(129 + k)
    rf.add(b"MBAR", 128, r.mbar_res(ids))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (90, 300, 110, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 80, 384),
         "%s %s, an Indigo menu item of Ninefold's. %s Original code, in apps/da." % (name, version, about)),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(122, 400, 128))
    # SIZE -1: isHighLevelEventAware (Quit Application when the Finder shuts down)
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, heap_kb * 1024, 256 * 1024))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr(version) +
           r.pstr("%s, an Indigo menu item of Ninefold's" % version))
    rf.add(b"BNDL", 128, struct.pack(">4shh", creator, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) +
           struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(creator, 0, r.pstr("%s, an Indigo menu item of Ninefold's" % name))
    icons.add_family(rf, 128, icon)
