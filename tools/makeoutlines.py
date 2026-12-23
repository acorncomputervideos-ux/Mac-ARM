#!/usr/bin/env python3
"""Make Galley's outline fonts (original code; docs/GALLEY.md):

    makeoutlines.py [FOLDER OF fontTools]

third_party/fonts/ninefold-outline-*.ttf are the Latin and Greek letters and
common signs of the Liberation fonts (SIL Open Font License 1.1, see
OFL-Liberation.txt), without hinting, under other names because "Liberation"
is reserved. Run once; needs fontTools and the Liberation 2 fonts.
"""
import io
import os
import sys

if len(sys.argv) > 1:
    sys.path.insert(0, sys.argv[1])
from fontTools import subset  # noqa: E402
from fontTools.ttLib import TTFont  # noqa: E402

FROM = "/usr/share/fonts/truetype/liberation/Liberation"
TO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "fonts")
SIGNS = """192 2c6 2c7 2d8 2d9 2da 2db 2dc 2dd 3d1 3d2 3d5 3d6 2013 2014 2018 2019 201a 201c 201d 201e 2020 2021 2022 2026 2030 2032 2033
2039 203a 2044 20ac 2122 2126 2190 2191 2192 2193 2194 2202 2206 220f 2211 2212 2219 221a 221e 2229 222b 2248 2260 2261 2264 2265 25a0
25a1 25aa 25b2 25bc 25ca 25cb 25cf 2660 2663 2665 2666 fb01 fb02"""
WANTED = set(range(0x20, 0x7f)) | set(range(0xa0, 0x180)) | set(range(0x391, 0x3ca)) | {int(x, 16) for x in SIGNS.split()}

for old, new in (("Serif", "Serif"), ("Sans", "Grotesque"), ("Mono", "Typewriter")):
    for style in ("Regular", "Bold", "Italic", "BoldItalic"):
        f = TTFont(FROM + old + "-" + style + ".ttf")
        o = subset.Options()
        o.hinting = False
        o.layout_features = []
        o.name_IDs = ["*"]
        o.drop_tables += ["GDEF", "GPOS", "GSUB", "kern", "OS/2", "gasp", "FFTM", "DSIG", "LTSH", "VDMX", "hdmx"]
        o.notdef_outline = True
        s = subset.Subsetter(o)
        s.populate(unicodes=WANTED)
        s.subset(f)
        n = f["name"]
        n.names = [r for r in n.names if r.nameID in (0, 13, 14) and r.platformID == 3]
        for i, t in ((1, "Ninefold %s Outline" % new), (2, style), (4, "Ninefold %s Outline %s" % (new, style)), (6, "Ninefold%sOutline-%s" % (new, style))):
            n.setName(t, i, 3, 1, 0x409)
        b = io.BytesIO()
        f.save(b)
        name = "ninefold-outline-%s-%s.ttf" % (new.lower(), "plain" if style == "Regular" else style.lower())
        with open(os.path.join(TO, name), "wb") as out:
            out.write(b.getvalue())
        print(name, len(b.getvalue()))
