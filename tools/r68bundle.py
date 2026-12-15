#!/usr/bin/env python3
"""Give a Retro68-built application its Finder icon (original code).

    r68bundle.py APP.ad CREATOR ICON

APP.ad is the AppleDouble file Retro68 writes (Finder info and resource
fork). This sets the creator code and the hasBundle flag, and adds a
bundle: the signature resource, 'BNDL' 128, 'FREF' 128 (APPL) and the icon
family 128 drawn by tools/icons.py's function ICON, and the same icon as a
colour icon, 'cicn' 128, unless the program has its own (for GetCIcon and
PlotCIcon). The file is rewritten
in place. Formats: "Inside Macintosh: Macintosh Toolbox Essentials",
chapter 7, and the AppleDouble specification.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icons, macfile
from rsrc import ResourceFork

HAS_BUNDLE = 0x2000


def entries(d):
    n = struct.unpack(">H", d[24:26])[0]
    out = {}
    for i in range(n):
        eid, off, ln = struct.unpack(">III", d[26 + 12 * i:38 + 12 * i])
        out[eid] = d[off:off + ln]
    return out


def main(path, creator, icon):
    d = open(path, "rb").read()
    e = entries(d)
    fi, rsrc = e.get(9, bytes(32)), e.get(2, b"")
    ftype, _, flags = struct.unpack(">4s4sH", fi[:10])
    sig = creator.encode("mac_roman")
    assert len(sig) == 4, "a creator code is four characters"
    rf = ResourceFork.parse(rsrc) if rsrc else ResourceFork()
    ours = (b"BNDL", b"FREF", b"ICN#", b"icl4", b"icl8", b"il32", b"l8mk")
    rf.resources = [r for r in rf.resources                      # replace any earlier bundle
                    if r.type != sig and not (r.type in ours and r.id == 128)]
    rf.add(sig, 0, b"\0")                                        # the signature resource
    rf.add(b"BNDL", 128, struct.pack(">4shh", sig, 0, 1) +
           struct.pack(">4shhh", b"ICN#", 0, 0, 128) + struct.pack(">4shhh", b"FREF", 0, 0, 128))
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    art = getattr(icons, icon)()
    icons.add_family(rf, 128, art)
    if not any(r.type == b"cicn" and r.id == 128 for r in rf.resources):
        rf.add(b"cicn", 128, icons.cicn(art))
    open(path, "wb").write(macfile.appledouble(ftype, sig, rf.to_bytes(), flags | HAS_BUNDLE))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:])
