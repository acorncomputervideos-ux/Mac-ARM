#!/usr/bin/env python3
"""Make the BDF bitmap fonts in third_party/fonts/ (run once; needs Pillow).

    makebdf.py outline FONT.otf SIZE THRESHOLD OUT.bdf "Family Name" [bold]
        Render an outline font at SIZE pixels and threshold it to one bit
        per pixel (hinted FreeType rendering through Pillow).
    makebdf.py pcf FONT.pcf[.gz] OUT.bdf "Family Name" [bold]
        Convert an X11 PCF bitmap font.
    makebdf.py grey FONT SIZE OUT.bdf "Family Name" STYLE [px=N] [fit] [crisp] [fill=FONT]
        Render an outline font at SIZE pixels as an anti-aliased greymap
        with 4 bits per pixel (BDF 2.3 "SIZE p x y 4", as FontForge writes
        greymaps). STYLE is plain, bold, italic or bolditalic (a label: the
        weight comes from FONT). tools/mksystem.py stores these as an 'NFNT'
        (thresholded) plus an 'NGRY' greymap resource. tools/makefonts.sh
        lists every greymap Ninefold ships. Options (0.74, for the system
        font choices): px=N renders at N pixels but labels the strike SIZE
        (a font whose letters are small for its size); fit takes the ascent
        and descent from the glyphs' ink instead of the font's line spacing
        (some fonts leave a wide gap); crisp keeps only full or empty pixels,
        for a font drawn on a pixel grid that N pixels fits exactly;
        fill=FONT draws the characters the font lacks from FONT, at 12 px.

Glyphs are stored by their Mac OS Roman code (0x20-0xFF, without 0x7F), so
the fonts can go straight into NFNT resources (tools/mksystem.py).
The generated .bdf files are committed, so building Ninefold itself does
not need Pillow or the source fonts.
"""
import gzip, io, sys
from PIL import Image, ImageDraw, ImageFont, PcfFontFile

CODES = [c for c in range(0x20, 0x100) if c != 0x7F]


def mac_char(c):
    return bytes([c]).decode("mac_roman")


def write_bdf(path, family, bold, size, ascent, descent, glyphs, source, notice=()):
    """glyphs: {code: (advance, xoff, rows[list of str '01'])}, rows cover ascent+descent."""
    with open(path, "w") as f:
        f.write("STARTFONT 2.1\n")
        f.write("COMMENT %s\n" % source)
        for line in notice:
            f.write("COMMENT %s\n" % line)
        f.write("FONT -ninefold-%s-%s-r-normal--%d-%d-75-75-p-0-apple-roman\n" % (
            family.lower().replace(" ", ""), "bold" if bold else "medium", size, size * 10))
        f.write("SIZE %d 75 75\n" % size)
        maxw = max([len(g[2][0]) if g[2] else 0 for g in glyphs.values()] + [1])
        f.write("FONTBOUNDINGBOX %d %d 0 %d\n" % (maxw, ascent + descent, -descent))
        f.write("STARTPROPERTIES 5\nFAMILY_NAME \"%s\"\nWEIGHT_NAME \"%s\"\nFONT_ASCENT %d\nFONT_DESCENT %d\n"
                "CHARSET_REGISTRY \"Apple\"\nENDPROPERTIES\n" % (family, "Bold" if bold else "Medium", ascent, descent))
        f.write("CHARS %d\n" % len(glyphs))
        for code in sorted(glyphs):
            adv, xoff, rows = glyphs[code]
            w = len(rows[0]) if rows else 0
            f.write("STARTCHAR mac%02X\nENCODING %d\nSWIDTH %d 0\nDWIDTH %d 0\n" % (code, code, adv * 1000 // size, adv))
            f.write("BBX %d %d %d %d\nBITMAP\n" % (w, len(rows) if w else 0, xoff, -descent))
            if w:
                for r in rows:
                    bits = r + "0" * (-len(r) % 8)
                    f.write("".join("%02X" % int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)) + "\n")
            f.write("ENDCHAR\n")
        f.write("ENDFONT\n")


def crop(rows):
    """Remove empty columns left and right; return (xoff, rows)."""
    cols = [i for i in range(len(rows[0])) if any(r[i] == "1" for r in rows)]
    if not cols:
        return 0, []
    a, b = cols[0], cols[-1] + 1
    return a, [r[a:b] for r in rows]


def outline(src, size, threshold, out, family, bold):
    font = ImageFont.truetype(src, size)
    ascent, descent = font.getmetrics()
    h = ascent + descent
    glyphs = {}
    for code in CODES:
        ch = mac_char(code)
        if ch == "":              # Apple logo (private use): no glyph in a free font
            continue
        adv = int(round(font.getlength(ch)))
        pad = size
        im = Image.new("L", (adv + 2 * pad, h), 0)
        ImageDraw.Draw(im).text((pad, ascent), ch, font=font, fill=255, anchor="ls")
        px = im.load()
        rows = ["".join("1" if px[x, y] >= threshold else "0" for x in range(im.size[0])) for y in range(h)]
        xoff, rows = crop(rows)
        if rows or ch == " " or ch == " ":
            glyphs[code] = (adv, xoff - pad if rows else 0, rows)
    write_bdf(out, family, bold, size, ascent, descent, glyphs,
              "Rendered from %s at %d px, threshold %d, by tools/makebdf.py" % (src.split("/")[-1], size, threshold),
              ["Derived from Inter, Copyright (c) 2016-2023 The Inter Project Authors.",
               "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL.txt)."])


# Licence notices of the outline fonts we render (see third_party/README.md).
NOTICES = {
    "Inter": ["Derived from Inter, Copyright (c) 2016-2023 The Inter Project Authors.",
              "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL.txt)."],
    "Liberation": ["Derived from Liberation 2.1, Digitized data copyright (c) 2010 Google Corporation,",
                   "Copyright (c) 2012 Red Hat, Inc., with Reserved Font Name Liberation.",
                   "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-Liberation.txt)."],
    "Caladea": ["Derived from Caladea 1.001, Copyright 2012 The Caladea Project Authors.",
                "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-Caladea.txt)."],
    "nunito": ["Derived from Nunito (Fontsource 5.3.1), Copyright 2014 The Nunito Project Authors.",
               "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-Nunito.txt)."],
    "comic-neue": ["Derived from Comic Neue (Fontsource 5.3.1), Copyright 2014 The Comic Neue Project Authors.",
                   "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-ComicNeue.txt)."],
    "exo-2": ["Derived from Exo 2 (Fontsource 5.3.1), Copyright 2013 The Exo 2 Project Authors.",
              "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-Exo2.txt)."],
    "jersey-10": ["Derived from Jersey 10 (Fontsource 5.3.1), Copyright 2023 The Soft Type Project Authors.",
                  "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-Jersey10.txt)."],
    "JetBrains": ["Derived from JetBrains Mono 2.304, Copyright 2020 The JetBrains Mono Project Authors.",
                  "Licensed under the SIL Open Font License 1.1 (third_party/fonts/OFL-JetBrainsMono.txt)."],
}

GAMMA = 0.75          # coverage ** GAMMA: dark text on light grounds keeps its weight


def grey(src, size, out, family, style, rpx=None, fit=False, crisp=False, fill=None):
    font = ImageFont.truetype(src, rpx or size)
    ascent, descent = font.getmetrics()
    if fit:                         # the ink of the letters this file will hold
        tops = bots = 0
        for code in CODES:
            ch = mac_char(code)
            if ch.isspace() or ch == "\uf8ff" or not any(bytes(font.getmask(ch))):
                continue
            b = font.getbbox(ch, anchor="ls")
            tops, bots = max(tops, -b[1]), max(bots, b[3])
        ascent, descent = min(ascent, tops), min(descent, bots)
    h = ascent + descent
    glyphs = {}
    notdef = bytes(font.getmask("\ue000"))   # what a character the font lacks looks like
    other = ImageFont.truetype(fill, 12) if fill else None
    other_notdef = bytes(other.getmask("\ue000")) if other else b""
    filled = 0
    main = font
    for code in CODES:
        font = main
        ch = mac_char(code)
        if ch == "\uf8ff":         # Apple logo (private use): no glyph in a free font
            continue
        mask = bytes(font.getmask(ch))
        if ch.isspace() or ch == "\u00a0":
            pass                    # blank by design
        elif mask == notdef or not any(mask):
            m2 = bytes(other.getmask(ch)) if other else b""
            if not any(m2) or m2 == other_notdef:
                continue            # not in this font (its .notdef may be a box or blank)
            font = other            # from the fill font
            filled += 1
        adv = int(round(font.getlength(ch)))
        pad = rpx or size
        im = Image.new("L", (adv + 2 * pad, h), 0)
        ImageDraw.Draw(im).text((pad, ascent), ch, font=font, fill=255, anchor="ls")
        px = im.load()
        if crisp:
            lv = [[15 if px[x, y] >= 128 else 0 for x in range(im.size[0])] for y in range(h)]
        else:
            lv = [[round(((px[x, y] / 255.0) ** GAMMA) * 15) for x in range(im.size[0])] for y in range(h)]
        cols = [x for x in range(im.size[0]) if any(lv[y][x] for y in range(h))]
        used = [y for y in range(h) if any(lv[y])]
        if cols:
            a, b = cols[0], cols[-1] + 1
            t, u = used[0], used[-1] + 1
            rows = [r[a:b] for r in lv[t:u]]
            glyphs[code] = (adv, a - pad, ascent - u, rows)
        else:
            glyphs[code] = (adv, 0, 0, [])
    font = main
    name = src.split("/")[-1]
    notice = list(next((v for k, v in NOTICES.items() if name.startswith(k)), []))
    if filled:
        fname = fill.split("/")[-1]
        notice.append("%d characters it lacks are from %s:" % (filled, fname))
        notice += next((v for k, v in NOTICES.items() if fname.startswith(k)), [])
    bold = "bold" in style
    with open(out, "w") as f:
        f.write("STARTFONT 2.3\n")
        f.write("COMMENT Rendered from %s at %d px (4-bit greymap, gamma %.2f%s) by tools/makebdf.py\n" % (
            name, rpx or size, GAMMA, ", crisp" if crisp else ""))
        for line in notice:
            f.write("COMMENT %s\n" % line)
        f.write("FONT -ninefold-%s-%s-%s-normal--%d-%d-72-72-p-0-apple-roman\n" % (
            family.lower().replace(" ", ""), "bold" if bold else "medium", "i" if "italic" in style else "r", size, size * 10))
        f.write("SIZE %d 72 72 4\n" % size)
        maxw = max([len(g[3][0]) if g[3] else 0 for g in glyphs.values()] + [1])
        f.write("FONTBOUNDINGBOX %d %d 0 %d\n" % (maxw, h, -descent))
        f.write("STARTPROPERTIES 6\nFAMILY_NAME \"%s\"\nWEIGHT_NAME \"%s\"\nSLANT \"%s\"\nFONT_ASCENT %d\nFONT_DESCENT %d\n"
                "CHARSET_REGISTRY \"Apple\"\nENDPROPERTIES\n" % (family, "Bold" if bold else "Medium",
                                                                  "I" if "italic" in style else "R", ascent, descent))
        f.write("CHARS %d\n" % len(glyphs))
        for code in sorted(glyphs):
            adv, xoff, yoff, rows = glyphs[code]
            w = len(rows[0]) if rows else 0
            f.write("STARTCHAR mac%02X\nENCODING %d\nSWIDTH %d 0\nDWIDTH %d 0\n" % (code, code, adv * 1000 // size, adv))
            f.write("BBX %d %d %d %d\nBITMAP\n" % (w, len(rows), xoff, yoff))
            if w:
                for r in rows:
                    r = r + [0] * (w & 1)
                    f.write("".join("%X" % v for v in r) + "\n")
            f.write("ENDCHAR\n")
        f.write("ENDFONT\n")


def pcf(src, out, family, bold):
    data = open(src, "rb").read()
    if src.endswith(".gz"):
        data = gzip.decompress(data)
    p = PcfFontFile.PcfFontFile(io.BytesIO(data))
    props = p.properties if hasattr(p, "properties") else {}
    ascent = int(props.get(b"FONT_ASCENT", props.get("FONT_ASCENT", 11)))
    descent = int(props.get(b"FONT_DESCENT", props.get("FONT_DESCENT", 2)))
    h = ascent + descent
    glyphs = {}
    for code in CODES:
        u = ord(mac_char(code))
        if u >= 256 or p.glyph[u] is None:       # misc-fixed ISO 8859-1 has no other glyphs
            continue
        (dx, dy), (x0, y0, x1, y1), _, gim = p.glyph[u]
        gim = gim.convert("1")
        w = gim.size[0]
        rows = ["0" * w for _ in range(h)]
        for y in range(gim.size[1]):
            ty = ascent + y0 + y                 # Pillow: y0 is the glyph top relative to the baseline
            if 0 <= ty < h:
                rows[ty] = "".join("1" if gim.getpixel((x, y)) else "0" for x in range(w))
        xoff, rows = crop(rows) if w else (0, [])
        glyphs[code] = (dx, x0 + xoff if rows else 0, rows)
    write_bdf(out, family, bold, h, ascent, descent, glyphs,
              "Converted from %s by tools/makebdf.py" % src.split("/")[-1],
              ['X.Org misc-fixed: "Public domain font. Share and enjoy."'])


if __name__ == "__main__":
    a = sys.argv
    if len(a) >= 7 and a[1] == "outline":
        outline(a[2], int(a[3]), int(a[4]), a[5], a[6], len(a) > 7)
    elif len(a) >= 7 and a[1] == "grey":
        opt = a[7:]
        px = next((int(o[3:]) for o in opt if o.startswith("px=")), None)
        fill = next((o[5:] for o in opt if o.startswith("fill=")), None)
        grey(a[2], int(a[3]), a[4], a[5], a[6], px, "fit" in opt, "crisp" in opt, fill)
    elif len(a) >= 5 and a[1] == "pcf":
        pcf(a[2], a[3], a[4], len(a) > 5)
    else:
        print(__doc__)
        sys.exit(2)
