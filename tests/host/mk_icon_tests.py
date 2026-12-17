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
               and 131: il32 + l8mk (with an ICN#); small images (0.75):
               128 has 'ics#' + 'ics8', 129 'ics#' + 'ics4', 130 'ics#'
               alone, 131 'is32' + 's8mk'; 132 a small image with no
               large one (not a family)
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


def small_family(seed):
    """Small images made up here: 'ics#' (image and mask, 2 bytes a row),
    'ics4', 'ics8', 'is32' (run-length planes) and 's8mk', with a round
    mask so that some pixels are clear."""
    rnd = random.Random(seed)
    icn, mask = bytearray(32), bytearray(32)
    s4, s8, A = bytearray(128), bytearray(256), bytearray(256)
    R, G, B = (bytes(rnd.choice((0, 40, 40, 200, rnd.randrange(256))) for _ in range(256)) for _ in range(3))
    for y in range(16):
        for x in range(16):
            k, i, bit = y * 16 + x, y * 2 + x // 8, 0x80 >> (x % 8)
            if rnd.random() < 0.5:
                icn[i] |= bit
            if (x - 7.5) ** 2 + (y - 7.5) ** 2 < 56:
                mask[i] |= bit
                A[k] = rnd.choice((255, 255, 128, 1))
            s8[k] = rnd.randrange(256)
            s4[k // 2] |= rnd.randrange(16) << (0 if k % 2 else 4)
    is32 = icons.rle_channel(R) + icons.rle_channel(G) + icons.rle_channel(B)
    return {b"ics#": bytes(icn + mask), b"ics4": bytes(s4), b"ics8": bytes(s8), b"is32": is32, b"s8mk": bytes(A)}


def expect_small(path, fam, depth):
    """Decoded independently of icons.c, as 16x16 0xTTRRGGBB words."""
    with open(path, "wb") as f:
        if depth == 32:
            planes, pos = [], 0
            for _ in range(3):
                ch, used = icons.decode_channel(fam[b"is32"][pos:], 256)
                planes.append(ch)
                pos += used
            for k, a in enumerate(fam[b"s8mk"]):
                f.write(struct.pack(">I", 0xFF000000 if a == 0 else
                                    (255 - a) << 24 | planes[0][k] << 16 | planes[1][k] << 8 | planes[2][k]))
            return
        icn, mask = fam[b"ics#"][:32], fam[b"ics#"][32:]
        for y in range(16):
            for x in range(16):
                k, i, bit = y * 16 + x, y * 2 + x // 8, 0x80 >> (x % 8)
                if not mask[i] & bit:
                    c = 0xFF000000
                else:
                    if depth == 8:
                        r, g, b = icons.clut8(fam[b"ics8"][k])
                    elif depth == 4:
                        r, g, b = icons.clut4(fam[b"ics4"][k // 2] >> (0 if k % 2 else 4) & 15)
                    else:
                        r, g, b = (0, 0, 0) if icn[i] & bit else (255, 255, 255)
                    c = r << 16 | g << 8 | b
                f.write(struct.pack(">I", c))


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
    small = {rid: small_family(rid) for rid in (128, 129, 130, 131, 132)}
    for rid, keep in ((128, (b"ics#", b"ics8")), (129, (b"ics#", b"ics4")), (130, (b"ics#",)),
                      (131, (b"is32", b"s8mk", b"ics#")), (132, (b"ics#", b"ics8"))):
        for t in keep:
            rf.add(t, rid, small[rid][t])
    open(os.path.join(out, "app.rsrc"), "wb").write(rf.to_bytes())
    expect(os.path.join(out, "128.expect"), fams[128], 8)
    expect(os.path.join(out, "129.expect"), fams[129], 4)
    expect(os.path.join(out, "130.expect"), fams[130], 1)
    expect(os.path.join(out, "custom.expect"), fams[-16455], 8)
    expect32(os.path.join(out, "131.expect"), fams[131])
    for rid, depth in ((128, 8), (129, 4), (130, 1), (131, 32)):
        expect_small(os.path.join(out, "small%d.expect" % rid), small[rid], depth)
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
