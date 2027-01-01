#!/usr/bin/env python3
"""Build Ninefold's system resource file (original code).

    mksystem.py OUT.rsrc [--preview OUT.png]

The file plays the role of the classic System file's resources: the kernel
opens it at boot as the bottom of the resource chain. For now it holds the
font families, as 'FOND' + 'NFNT' resources built from the BDF fonts in
third_party/fonts/ (formats: "Inside Macintosh: Text", chapter 4).

The fonts are 4-bit greymaps (anti-aliased, made by tools/makefonts.sh).
Each strike becomes an 'NFNT' (the greymap thresholded to one bit, for
1-bit ports and old code that reads NFNTs) and an 'NGRY' resource with the
same ID: the greymap, which the Font Manager blends into colour ports.
'NGRY' is Ninefold's own format (src/toolbox/fonts.c describes it).

Font family IDs follow the classic numbering apps ask for, with our own
fonts and names:
      0  Ninefold System      system font (menus, titles)  ~ role of Chicago
      2  Ninefold Book        serif for documents          ~ role of New York
      3  Ninefold Sans        application font             ~ role of Geneva
      4  Ninefold Mono        fixed width                  ~ role of Monaco
     20  Ninefold Serif       Times-metric serif           ~ role of Times
     21  Ninefold Grotesque   Helvetica-metric sans        ~ role of Helvetica
     22  Ninefold Typewriter  Courier-metric fixed width   ~ role of Courier
    240  Ninefold Rounded     \
    241  Ninefold Casual       | other system fonts to choose in Appearance
    242  Ninefold Future       | (0.74): one 12-point strike each
    243  Ninefold Pixel       |
    244  Ninefold Arcade      /  (2.2.3)
"""
import glob, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrc import ResourceFork

FONTDIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "fonts")
BOLD, ITALIC = 1, 2
THRESHOLD = 7            # grey level (of 15) from which the 1-bit NFNT sets a pixel


def faces(stem):
    """All strikes ninefold-STEM-SIZE[b|i].bdf -> [(file, size, style)]."""
    out = []
    for path in sorted(glob.glob(os.path.join(FONTDIR, "ninefold-%s-*.bdf" % stem))):
        m = re.match(r"ninefold-%s-(\d+)(b|i)?\.bdf$" % stem, os.path.basename(path))
        if m:
            out.append((os.path.basename(path), int(m.group(1)), {"b": BOLD, "i": ITALIC}.get(m.group(2), 0)))
    return out


# (family ID, name, fixed width, strikes)
FAMILIES = [
    (0, "Ninefold System", False, faces("system")),
    (2, "Ninefold Book", False, faces("book")),
    (3, "Ninefold Sans", False, faces("sans")),
    (4, "Ninefold Mono", True, faces("mono")),
    (20, "Ninefold Serif", False, faces("serif")),
    (21, "Ninefold Grotesque", False, faces("grotesque")),
    (22, "Ninefold Typewriter", True, faces("typewriter")),
    (240, "Ninefold Rounded", False, faces("rounded")),
    (241, "Ninefold Casual", False, faces("casual")),
    (242, "Ninefold Future", False, faces("future")),
    (243, "Ninefold Pixel", False, faces("pixel")),
    (244, "Ninefold Arcade", False, faces("arcade")),
]


def parse_bdf(path):
    """-> ascent, descent, bpp, {code: (advance, xoff, yoff, w, h, rows)}
    rows: 1 bpp: int bitmasks (MSB = left); 4 bpp: lists of levels 0-15."""
    ascent = descent = None
    bpp = 1
    glyphs = {}
    lines = iter(open(path).read().splitlines())
    for line in lines:
        p = line.split()
        if not p:
            continue
        if p[0] == "SIZE" and len(p) > 4:
            bpp = int(p[4])
        elif p[0] == "FONT_ASCENT":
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
                        t = line.strip()
                        if t == "ENDCHAR":
                            break
                        if bpp == 4:
                            rows.append([int(c, 16) for c in t[:bbx[0]]])
                        else:
                            rows.append(int(t, 16) >> (len(t) * 4 - bbx[0]) if bbx[0] else 0)
                    break
            w, h, xoff, yoff = bbx
            glyphs[code] = (adv, xoff, yoff, w, h, rows)
    return ascent, descent, bpp, glyphs


def threshold(glyphs):
    """Greymap glyphs -> 1-bit glyphs (same metrics)."""
    out = {}
    for code, (adv, xoff, yoff, w, h, rows) in glyphs.items():
        bits = []
        for r in rows:
            v = 0
            for lv in r:
                v = (v << 1) | (lv >= THRESHOLD)
            bits.append(v)
        out[code] = (adv, xoff, yoff, w, h, bits)
    return out


def build_ngry(ascent, descent, glyphs):
    """'NGRY': u16 version 1, i16 first, i16 last, i16 ascent, i16 descent,
    u16 count (= last - first + 1); then count records {u32 offset of the
    pixels (0xFFFFFFFF: no glyph), u8 width, u8 height, i8 left bearing,
    i8 rows above the baseline}; then the pixels: 4 bits each, high nibble
    first, rows padded to a byte. Advances come from the NFNT."""
    first, last = min(glyphs), max(glyphs)
    n = last - first + 1
    head = struct.pack(">Hhhhh H", 1, first, last, ascent, descent, n)
    recs, data = b"", b""
    base = len(head) + 8 * n
    for c in range(first, last + 1):
        g = glyphs.get(c)
        if g is None:
            recs += struct.pack(">IBBbb", 0xFFFFFFFF, 0, 0, 0, 0)
            continue
        adv, xoff, yoff, w, h, rows = g
        recs += struct.pack(">IBBbb", base + len(data), w, h, xoff, yoff + h)
        for r in rows:
            r = r + [0] * (w & 1)
            data += bytes((r[i] << 4) | r[i + 1] for i in range(0, len(r), 2))
    return head + recs + data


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
    for fam_id, name, fixed, strikes in families or FAMILIES:
        sizes = []
        metrics = None
        for fname, size, style in strikes:
            asc, desc, bpp, glyphs = parse_bdf(os.path.join(FONTDIR, fname))
            rid = fam_id * 128 + size + (64 if style & BOLD else 0) + (32 if style & ITALIC else 0)
            label = "%s %d%s%s" % (name, size, " Bold" if style & BOLD else "", " Italic" if style & ITALIC else "")
            bits = threshold(glyphs) if bpp == 4 else glyphs
            rf.add("NFNT", rid, build_nfnt(asc, desc, bits, fixed=fixed), name=label)
            if bpp == 4:
                rf.add("NGRY", rid, build_ngry(asc, desc, glyphs), name=label)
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


# 'dnrp': the code that MacTCP applications' resolver glue (dnr.c) loads
# with GetIndResource('dnrp', 1) and calls as a C function, (selector,
# arguments...). Ninefold's own: it passes the caller's stack to the .IPP
# driver (reference number -65) in a _Control with Ninefold's csCode
# 0x4E44, whose answer comes back in D0; src/mac68k/mactcp.inc answers.
#     move.l sp,a1 ; lea -50(sp),sp ; move.l sp,a0 ; clr.l 12(a0)
#     move.w #-65,24(a0) ; move.w #$4E44,26(a0) ; move.l a1,28(a0)
#     _Control ; lea 50(sp),sp ; rts
DNRP = bytes.fromhex("224f4fefffce204f42a8000c317cffbf0018317c4e44001a2149001ca0044fef00324e75")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    rf = ResourceFork()
    add_fonts(rf)
    rf.add("dnrp", 128, DNRP, "Ninefold resolver")
    open(argv[1], "wb").write(rf.to_bytes())
    if "--preview" in argv:
        render_preview(rf, argv[argv.index("--preview") + 1])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
