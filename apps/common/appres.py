"""The resources Ninefold's newer programs share (original; 0.80): menus,
the window, the About box, 'SIZE', 'vers', the bundle, icons and sounds.
A program's resources(rf, r) calls `standard`."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import icons  # noqa: E402
import sounds  # noqa: E402


def standard(rf, r, name, creator, version, about, menus, icon, size, heap_kb, snds=(), docs=(), top=None, left=None, grow=True):
    """menus: [(title, items)], IDs from 129. size: (width, height) of the
    window; it can be made another (app.h) unless not `grow`. snds: [(id, function, seconds)]. docs: [(type, icon)]."""
    rf.add(b"MENU", 128, r.menu_res(128, r.APPLE_TITLE, ["About %s…" % name]))
    ids = [128]
    for k, (title, items) in enumerate(menus):
        rf.add(b"MENU", 129 + k, r.menu_res(129 + k, title, items))
        ids.append(129 + k)
    rf.add(b"MBAR", 128, r.mbar_res(ids))
    w, h = size
    top = max(44, (768 - h) // 2 - 10) if top is None else top
    left = (1024 - w) // 2 if left is None else left
    rf.add(b"WIND", 128, r.wind_res(top, left, top + h, left + w, 8 if grow else 4, name))
    rf.add(b"DITL", 128, r.ditl_res([
        (r.BUTTON, (120, 300, 140, 380), "OK"),
        (r.STATTEXT | r.DISABLED, (10, 74, 114, 384),
         "%s %s, a native Ninefold program. %s Original code, pictures and sounds, in apps/%s." %
         (name, version, about, os.path.basename(os.path.dirname(os.path.abspath(sys.argv[2]))))),
        (r.ICON | r.DISABLED, (10, 20, 42, 52), 128),
    ]))
    rf.add(b"ALRT", 128, r.alrt_res(152, 400, 128))
    rf.add(b"SIZE", -1, struct.pack(">HII", 0x0040, heap_kb * 1024, heap_kb * 1024))
    rf.add(b"vers", 1, bytes([1, 0, 0x80, 0, 0, 0]) + r.pstr(version) + r.pstr("%s, a native Ninefold program" % version))
    n = 1 + len(docs)
    rf.add(b"BNDL", 128, struct.pack(">4shh", creator, 0, 1) +
           struct.pack(">4sh", b"ICN#", n - 1) + b"".join(struct.pack(">hh", i, 128 + i) for i in range(n)) +
           struct.pack(">4sh", b"FREF", n - 1) + b"".join(struct.pack(">hh", i, 128 + i) for i in range(n)))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    icons.add_family(rf, 128, icon)
    for i, (typ, art) in enumerate(docs):
        rf.add(b"FREF", 129 + i, typ + struct.pack(">h", 1 + i) + b"\0")
        icons.add_family(rf, 129 + i, art)
    rf.add(creator, 0, r.pstr("%s, a native Ninefold program" % name))
    sounds._noise_state[0] = 12345
    for sid, fn, secs in snds:
        rf.add(b"snd ", sid, sounds.snd_resource(fn, secs, level=1.0))
