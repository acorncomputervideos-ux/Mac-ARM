#!/usr/bin/env python3
"""Ninefold Arcade, a system font (original): apps/common/eightbit.py's alphabet,
a point to a dot and two rows taller. The accents and signs which that lacks
are Ninefold Pixel's (Jersey 10, SIL Open Font License 1.1).
    arcadefont.py OUT.bdf"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "apps", "common"))
import eightbit  # noqa: E402

pixel = open(os.path.join(HERE, "..", "third_party", "fonts", "ninefold-pixel-12.bdf")).read()
old = {int(re.search(r"ENCODING (\d+)", g).group(1)): g for g in re.findall(r"STARTCHAR.*?ENDCHAR\n", pixel, re.S)}


def glyph(code, rows):
    rows = [rows[i] for i in (0, 1, 1, 2, 3, 4, 5, 5, 6, 7)] + ([rows[7]] if chr(code) in "pq" else [])
    on = [x for r in rows for x in range(8) if r[x]]
    lo, hi = (0, 6) if chr(code) in "0123456789" else (min(on), max(on)) if on else (0, 2)
    box = "".join("".join("F" if r[x] else "0" for x in range(lo, hi + 1)) + "\n" for r in rows)
    return "STARTCHAR mac%02X\nENCODING %d\nSWIDTH 500 0\nDWIDTH %d 0\nBBX %d %d 0 %d\nBITMAP\n%sENDCHAR\n" % (code, code, hi - lo + 2, hi - lo + 1, len(rows), 9 - len(rows), box)


new = {ord(c): glyph(ord(c), g) for c, g in eightbit.glyphs().items()}
all_ = {**old, **new}
head = pixel[:pixel.index("CHARS ")]
head = "STARTFONT 2.3\nCOMMENT Made by tools/arcadefont.py: letters original to Ninefold; those past 126 are from Ninefold Pixel:\n" + head.split("\n", 1)[1]
head = head.replace("ninefoldpixel", "ninefoldarcade").replace('"Ninefold Pixel"', '"Ninefold Arcade"')
open(sys.argv[1], "w").write(head + "CHARS %d\n" % len(all_) + "".join(all_[k] for k in sorted(all_)) + "ENDFONT\n")
