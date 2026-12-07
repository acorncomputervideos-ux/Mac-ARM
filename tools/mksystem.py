#!/usr/bin/env python3
"""Build Ninefold's system resource file (original code).

    mksystem.py OUT.rsrc [--preview OUT.png]

The file plays the role of the classic System file's resources: the kernel
opens it at boot as the bottom of the resource chain. For now it holds the
font families, as 'FOND' + 'NFNT' resources built from the BDF fonts in
third_party/fonts/ (formats: "Inside Macintosh: Text", chapter 4).

Font family IDs follow the classic numbering apps ask for, with our own
fonts and names:
      0  Ninefold System   system font (menus, titles)    ~ role of Chicago
      3  Ninefold Sans     application font               ~ role of Geneva
      4  Ninefold Mono     fixed width                    ~ role of Monaco
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrc import ResourceFork

FONTDIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "fonts")
BOLD = 1

FAMILIES = [
    (0, "Ninefold System", [("ninefold-system-12.bdf", 12, 0)]),
    (3, "Ninefold Sans", [("ninefold-sans-9.bdf", 9, 0), ("ninefold-sans-10.bdf", 10, 0),
                          ("ninefold-sans-12.bdf", 12, 0), ("ninefold-system-12.bdf", 12, BOLD)]),
    (4, "Ninefold Mono", [("ninefold-mono-10.bdf", 10, 0), ("ninefold-mono-10b.bdf", 10, BOLD)]),
]


def parse_bdf(path):
    """-> ascent, descent, {code: (advance, xoff, yoff, w, h, rows[int bitmasks, MSB = left])}"""
    ascent = descent = None
    glyphs = {}
    lines = iter(open(path).read().splitlines())
    for line in lines:
        p = line.split()
        if not p:
            continue
        if p[0] == "FONT_ASCENT":
            ascent = int(p[1])
        elif p[0] == "FONT_DESCENT":
            descent = int(p[1])
        elif p[0] == "STARTCHAR":
            code = adv = None
            bbx = (0, 0, 0, 0)
            rows = []
            for line in lines:
                q = line.split()
                if q[0] == "ENCODING":
                    code = int(q[1])
                elif q[0] == "DWIDTH":
                    adv = int(q[1])
                elif q[0] == "BBX":
                    bbx = tuple(int(v) for v in q[1:5])
                elif q[0] == "BITMAP":
                    for line in lines:
                        if line.strip() == "ENDCHAR":
                            break
                        rows.append(int(line.strip(), 16) >> (len(line.strip()) * 4 - bbx[0]) if bbx[0] else 0)
                    break
            w, h, xoff, yoff = bbx
            glyphs[code] = (adv, xoff, yoff, w, h, rows)
    return ascent, descent, glyphs


def build_nfnt(ascent, descent, glyphs, fixed=False):
    first, last = min(glyphs), max(glyphs)
    height = ascent + descent
    kern_max = min(min(g[1] for g in glyphs.values() if g[3]), 0)
    # missing-character symbol: an outlined box
    box_w = max(4, ascent * 5 // 9)
    box = [(1 << (box_w - 1)) | 1] * (ascent - 2)
    box[0] = box[-1] = (1 << box_w) - 1
    missing = (box_w + 2, 1, 0, box_w, ascent - 2, box)
    entries = [glyphs.get(c) for c in range(first, last + 1)] + [missing]

    # glyph images side by side in one bitmap, each in the font rectangle
    loc, ow, x = [], [], 0
    for g in entries:
        loc.append(x)
        if g is None:
            ow.append(0xFFFF)
        else:
            ow.append(((g[1] - kern_max) << 8) | (g[0] & 0xFF))
            x += g[3]
    loc.append(x)
    ow.append(0xFFFF)
    row_words = (x + 15) // 16
    width_bits = row_words * 16
    bitmap_rows = [0] * height
    for g, gx in zip(entries, loc):
        if g is None:
            continue
        adv, xoff, yoff, w, h, rows = g
        top = ascent - (yoff + h)               # glyph's first row in the font rectangle
        for i, r in enumerate(rows):
            if 0 <= top + i < height:
                bitmap_rows[top + i] |= r << (width_bits - gx - w)
    image = b"".join(r.to_bytes(row_words * 2, "big") for r in bitmap_rows)
    wid_max = max(g[0] for g in glyphs.values())
    frect_w = max(g[1] + g[3] for g in glyphs.values() if g[3]) - kern_max
    header_words = 13
    ow_loc = header_words - 8 + row_words * height + len(loc)   # words from the owTLoc field
    head = struct.pack(">HhhhhhhhHhhhh", 0xB000 if fixed else 0x9000, first, last, wid_max, kern_max,
                       -descent, frect_w, height, ow_loc & 0xFFFF, ascent, descent, 0, row_words)
    return head + image + struct.pack(">%dH" % len(loc), *loc) + struct.pack(">%dH" % len(ow), *ow)


def build_fond(fam_id, sizes, ascent, descent, first, last, wid_max, size_for_metrics):
    fx = lambda v: int(round(v * 4096 / size_for_metrics)) & 0xFFFF   # 4.12 fixed, for a 1-point font
    head = struct.pack(">HhhhHHHH III 9h 2h h", 0, fam_id, first, last, fx(ascent), fx(descent), 0, fx(wid_max),
                       0, 0, 0, *([0] * 9), 0, 0, 1)
    assert len(head) == 52
    assoc = struct.pack(">h", len(sizes) - 1)
    for size, style, rid in sorted(sizes):
        assoc += struct.pack(">hhh", size, style, rid)
    return head + assoc


def add_fonts(rf, families=None):
    for fam_id, name, faces in families or FAMILIES:
        sizes = []
        metrics = None
        for fname, size, style in faces:
            asc, desc, glyphs = parse_bdf(os.path.join(FONTDIR, fname))
            rid = fam_id * 128 + size + (64 if style & BOLD else 0)
            rf.add("NFNT", rid, build_nfnt(asc, desc, glyphs, fixed="mono" in fname),
                   name="%s %d%s" % (name, size, " Bold" if style else ""))
            sizes.append((size, style, rid))
            if metrics is None or (style == 0 and size == 12):
                metrics = (asc, desc, min(glyphs), max(glyphs), max(g[0] for g in glyphs.values()), size)
        asc, desc, first, last, widmax, msize = metrics
        rf.add("FOND", fam_id, build_fond(fam_id, sizes, asc, desc, first, last, widmax, msize), name=name)


def render_preview(rf, out):
    """Draw every font from its NFNT bytes (checks the encoding end to end)."""
    from PIL import Image
    lines = []
    for r in rf.resources:
        if r.type != b"NFNT":
            continue
        d = r.data
        ft, first, last, widmax, kern, ndesc, frw, frh, owtloc, asc, desc, lead, rw = struct.unpack(">HhhhhhhhHhhhh", d[:26])
        img = d[26:26 + rw * 2 * frh]
        n = last - first + 3
        loc = struct.unpack(">%dH" % n, d[26 + rw * 2 * frh:26 + rw * 2 * frh + 2 * n])
        owo = 16 + owtloc * 2
        ow = struct.unpack(">%dH" % n, d[owo:owo + 2 * n])
        lines.append((r.name, frh, asc, kern, img, rw, loc, ow, first, last))
    W, H = 760, sum(l[1] + 6 for l in lines) + 8
    im = Image.new("L", (W, H), 255)
    px = im.load()
    y = 4
    for name, frh, asc, kern, img, rw, loc, ow, first, last in lines:
        text = name + ": The quick brown fox jumps. 0123 &%$#@ éüñ •…©"
        x = 4
        for ch in text.encode("mac_roman", "replace"):
            i = ch - first if first <= ch <= last and ow[ch - first] != 0xFFFF else last - first + 1
            o, w = ow[i] >> 8, ow[i] & 0xFF
            gx0, gx1 = loc[i], loc[i + 1]
            for row in range(frh):
                for bx in range(gx0, gx1):
                    if img[row * rw * 2 + bx // 8] & (0x80 >> (bx % 8)):
                        X = x + kern + o + bx - gx0
                        if 0 <= X < W:
                            px[X, y + row] = 0
            x += w
        y += frh + 6
    im.resize((W * 2, H * 2), Image.NEAREST).save(out)


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    rf = ResourceFork()
    add_fonts(rf)
    open(argv[1], "wb").write(rf.to_bytes())
    if "--preview" in argv:
        render_preview(rf, argv[argv.index("--preview") + 1])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
