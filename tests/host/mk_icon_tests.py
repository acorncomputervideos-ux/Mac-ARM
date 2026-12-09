#!/usr/bin/env python3
"""Make the files for test_icons (original code).

    mk_icon_tests.py OUTDIR

  app.rsrc     an application's resource fork: 'BNDL' (owner 'TEST') with
               'FREF's for APPL, TDOC and TOLD, and icon families in all
               three depths (128: ICN#+icl4+icl8, 129: ICN#+icl4,
               130: ICN# only), a custom icon (-16455)
  nobndl.rsrc  icons but no bundle
  badbndl.rsrc a truncated bundle
  fuzz*.rsrc   300 bundles with random damage
               and 131: il32 + l8mk (with an ICN#)
  *.expect     the expected pixels of each family, decoded here in Python
               (tools/icons.py), as 32x32 big-endian 0xTTRRGGBB words
               (TT: transparency, 0xFF000000 where the mask is clear)
"""
import os, random, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import icons
from rsrc import ResourceFork


def expect(path, fam, depth):
    with open(path, "wb") as f:
        for row in icons.render(fam, depth):
            for c in row:
                f.write(struct.pack(">I", 0xFF000000 if c is None else c[0] << 16 | c[1] << 8 | c[2]))


def expect32(path, fam):
    d, planes, pos = fam[b"il32"], [], 0
    for _ in range(3):
        ch, used = icons.decode_channel(d[pos:])
        planes.append(ch)
        pos += used
    with open(path, "wb") as f:
        for i, a in enumerate(fam[b"l8mk"]):
            f.write(struct.pack(">I", 0xFF000000 if a == 0 else
                                (255 - a) << 24 | planes[0][i] << 16 | planes[1][i] << 8 | planes[2][i]))


def main(out):
    os.makedirs(out, exist_ok=True)
    fams = {128: icons.family(icons.sample_app()), 129: icons.family(icons.sample_doc()),
            130: icons.family(icons.picture()), -16455: icons.family(icons.custom_icon()),
            131: icons.family(icons.notes_app())}
    rf = ResourceFork()
    # BNDL: owner, owner ID 0, 2 types; ICN#: local 0->128, 1->129, 2->130;
    # FREF: local 0->128, 1->129, 2->130
    bndl = struct.pack(">4shh", b"TEST", 0, 1)
    bndl += struct.pack(">4sh", b"ICN#", 2) + struct.pack(">6h", 0, 128, 1, 129, 2, 130)
    bndl += struct.pack(">4sh", b"FREF", 2) + struct.pack(">6h", 0, 128, 1, 129, 2, 130)
    rf.add(b"BNDL", 128, bndl)
    rf.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    rf.add(b"FREF", 129, b"TDOC" + struct.pack(">h", 1) + b"\0")
    rf.add(b"FREF", 130, b"TOLD" + struct.pack(">h", 2) + b"\0")
    rf.add(b"TEST", 0, b"\x0bowner rsrc")
    for rid, fam in fams.items():
        keep = {128: (b"ICN#", b"icl4", b"icl8"), 129: (b"ICN#", b"icl4"), 130: (b"ICN#",),
                -16455: (b"ICN#", b"icl8"), 131: (b"ICN#", b"icl8", b"il32", b"l8mk")}[rid]
        for t in keep:
            rf.add(t, rid, fam[t])
    open(os.path.join(out, "app.rsrc"), "wb").write(rf.to_bytes())
    expect(os.path.join(out, "128.expect"), fams[128], 8)
    expect(os.path.join(out, "129.expect"), fams[129], 4)
    expect(os.path.join(out, "130.expect"), fams[130], 1)
    expect(os.path.join(out, "custom.expect"), fams[-16455], 8)
    expect32(os.path.join(out, "131.expect"), fams[131])
    for rid, draw in icons.GENERIC:
        expect32(os.path.join(out, "generic%d.expect" % rid), icons.family(draw()))

    rf = ResourceFork()
    for t in (b"ICN#", b"icl8"):
        rf.add(t, 128, fams[128][t])
    open(os.path.join(out, "nobndl.rsrc"), "wb").write(rf.to_bytes())

    rf = ResourceFork()
    rf.add(b"BNDL", 128, bndl[:20])
    rf.add(b"FREF", 128, b"APPL\0\0\0")
    open(os.path.join(out, "badbndl.rsrc"), "wb").write(rf.to_bytes())

    # damaged bundles (and FREFs) for test_icons to look up
    rnd = random.Random(9)
    for i in range(300):
        b = bytearray(bndl)
        for _ in range(rnd.randint(1, 4)):
            b[rnd.randrange(len(b))] = rnd.choice((0, 0xFF, 0x7F, 0x80, rnd.randrange(256)))
        if i % 5 == 0:
            b = b[:rnd.randrange(len(b))]
        rf = ResourceFork()
        rf.add(b"BNDL", 128, bytes(b))
        fref = bytearray(b"APPL" + struct.pack(">h", 0))
        if i % 3 == 0:
            fref = fref[:rnd.randrange(len(fref))]
        rf.add(b"FREF", 128, bytes(fref))
        rf.add(b"FREF", 129, b"TDOC" + struct.pack(">h", 1))
        open(os.path.join(out, "fuzz%03d.rsrc" % i), "wb").write(rf.to_bytes())


if __name__ == "__main__":
    main(sys.argv[1])
