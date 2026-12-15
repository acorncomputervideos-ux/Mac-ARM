#!/usr/bin/env python3
"""'ppat' resources for test_quickdraw's GetPixPat checks (original).

The layout is the one Inside Macintosh: Imaging With QuickDraw gives for
the pixel pattern resource: the PixPat record, a PixMap record, the
pixels, then the colour table; patMap, patData and the PixMap's pmTable
hold offsets from the start of the resource.

  128: 8 x 8, 4-bit indexed: red where (x + y) is even, blue elsewhere
  129: 4 x 2, 32-bit direct: a row of red, green, blue, white; then black
  130: cut short (its pixels run past the end)
"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
import rsrc


def pixmap(rowbytes, w, h, pixel_size, ctab_off, direct):
    return struct.pack(">IH4hhhIiihhhhIII",
                       0, rowbytes | 0x8000, 0, 0, h, w,
                       0, 0, 0, 72 << 16, 72 << 16,
                       16 if direct else 0, pixel_size, 3 if direct else 1, 8 if direct else pixel_size,
                       0, ctab_off, 0)


def ppat(w, h, pixel_size, rows, colours, pat1, direct=False):
    rowbytes = (w * pixel_size + 7) // 8
    rowbytes += rowbytes & 1
    data = b"".join(r.ljust(rowbytes, b"\0") for r in rows)
    pm_off = 28
    data_off = pm_off + 50
    ct_off = data_off + len(data) if colours else 0
    rec = struct.pack(">hIIIhI", 1, pm_off, data_off, 0, -1, 0) + pat1
    out = rec + pixmap(rowbytes, w, h, pixel_size, ct_off, direct) + data
    if colours:
        out += struct.pack(">IHh", 0, 0, len(colours) - 1)
        for i, (r, g, b) in enumerate(colours):
            out += struct.pack(">HHHH", i, r, g, b)
    return out


def main(out):
    os.makedirs(out, exist_ok=True)
    f = rsrc.ResourceFork()
    rows = []
    for y in range(8):
        nib = [0 if (x + y) % 2 == 0 else 1 for x in range(8)]
        rows.append(bytes(nib[i] << 4 | nib[i + 1] for i in range(0, 8, 2)))
    f.add("ppat", 128, ppat(8, 8, 4, rows, [(0xFFFF, 0, 0), (0, 0, 0xFFFF)], bytes([0xAA, 0x55] * 4)))
    px = lambda r, g, b: bytes([0, r, g, b])
    rows32 = [px(255, 0, 0) + px(0, 255, 0) + px(0, 0, 255) + px(255, 255, 255), px(0, 0, 0) * 4]
    f.add("ppat", 129, ppat(4, 2, 32, rows32, None, bytes([0xFF] * 8), direct=True))
    f.add("ppat", 130, ppat(8, 8, 4, rows, [(0xFFFF, 0, 0)], bytes(8))[:90])
    with open(os.path.join(out, "ppat.rsrc"), "wb") as fh:
        fh.write(f.to_bytes())


if __name__ == "__main__":
    main(sys.argv[1])
