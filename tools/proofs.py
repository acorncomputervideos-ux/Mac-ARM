#!/usr/bin/env python3
"""The sample document for Galley (all original), as a PDF file written by
hand: mksdimg.py puts it on the card and tests/host/test_galley.py draws it.

    proofs.py OUTDIR    writes it there
"""
import math
import os
import sys
import zlib


class Pdf:
    def __init__(self, plain=False):
        self.objs, self.plain = [], plain

    def add(self, body, stream=None):
        if stream is not None:
            data = stream if self.plain else zlib.compress(stream, 9)
            body = body.replace("<<", "<< /Length %d%s" % (len(data), "" if self.plain else " /Filter /FlateDecode"), 1)
            self.objs.append(body.encode("latin-1") + b"\nstream\n" + data + b"\nendstream")
        else:
            self.objs.append(body.encode("latin-1"))
        return len(self.objs)

    def write(self, root, info):
        out, at = b"%PDF-1.4\n%\xe2\xe3\xcf\xd3\n", []
        for i, o in enumerate(self.objs):
            at.append(len(out))
            out += b"%d 0 obj\n" % (i + 1) + o + b"\nendobj\n"
        x = len(out)
        out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(at) + 1) + b"".join(b"%010d 00000 n \n" % a for a in at)
        return out + b"trailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(at) + 1, root, info, x)


def text(x, y, font, size, s, colour="0 0 0"):
    s = s.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
    s = s.replace("’", "\x92").replace("‘", "\x91").replace("“", "\x93").replace("”", "\x94").replace("–", "\x96").replace("•", "\x95")
    return "BT %s rg /%s %g Tf %g %g Td (%s) Tj ET\n" % (colour, font, size, x, y, s)


def lines(x, y, font, size, step, rows, colour="0.12 0.12 0.16"):
    return "".join(text(x, y - i * step, font, size, r, colour) for i, r in enumerate(rows))


def ring(x, y, r):
    k = r * 0.5523
    return ("%g %g m %g %g %g %g %g %g c %g %g %g %g %g %g c %g %g %g %g %g %g c %g %g %g %g %g %g c h\n" %
            (x + r, y, x + r, y + k, x + k, y + r, x, y + r, x - k, y + r, x - r, y + k, x - r, y, x - r, y - k, x - k, y - r, x, y - r, x + k, y - r, x + r, y - k, x + r, y))


def welcome(plain=False):
    p = Pdf(plain)
    fonts = {}
    for key, name in (("S", "Times-Roman"), ("Sb", "Times-Bold"), ("Si", "Times-Italic"), ("G", "Helvetica"), ("Gb", "Helvetica-Bold"), ("T", "Courier")):
        fonts[key] = p.add("<< /Type /Font /Subtype /Type1 /BaseFont /%s /Encoding /WinAnsiEncoding >>" % name)
    f1 = p.add("<< /FunctionType 2 /Domain [0 1] /C0 [0.98 0.78 0.36] /C1 [0.80 0.22 0.30] /N 1 >>")
    f2 = p.add("<< /FunctionType 2 /Domain [0 1] /C0 [0.80 0.22 0.30] /C1 [0.20 0.16 0.42] /N 1 >>")
    f3 = p.add("<< /FunctionType 3 /Domain [0 1] /Bounds [0.5] /Encode [0 1 0 1] /Functions [%d 0 R %d 0 R] >>" % (f1, f2))
    sky = p.add("<< /ShadingType 2 /ColorSpace /DeviceRGB /Coords [0 560 0 842] /Function %d 0 R /Extend [true true] >>" % f3)
    f4 = p.add("<< /FunctionType 2 /Domain [0 1] /C0 [1 1 0.86] /C1 [0.99 0.80 0.40] /N 1.6 >>")
    sun = p.add("<< /ShadingType 3 /ColorSpace /DeviceRGB /Coords [285 640 4 297 628 66] /Function %d 0 R /Extend [true false] >>" % f4)
    tile = p.add("<< /Type /Pattern /PatternType 1 /PaintType 1 /TilingType 1 /BBox [0 0 16 16] /XStep 16 /YStep 16 /Resources << >> >>",
                 (b"0.93 0.95 0.99 rg 0 0 16 16 re f 0.45 0.56 0.86 rg\n" + ring(8, 8, 4).encode() + b"f\n"))
    glass = p.add("<< /Type /ExtGState /ca 0.55 /CA 0.55 >>")
    ink = p.add("<< /Type /ExtGState /BM /Multiply >>")
    res = p.add("<< /Font << %s >> /Shading << /Sky %d 0 R /Sun %d 0 R >> /Pattern << /Dots %d 0 R >> /ExtGState << /Glass %d 0 R /Ink %d 0 R >> >>" %
                (" ".join("/%s %d 0 R" % kv for kv in fonts.items()), sky, sun, tile, glass, ink))

    cover = "q 0 520 595 322 re W n /Sky sh Q\n/Sun sh\n"
    for k, (shade, base, high, step) in enumerate((("0.36 0.18 0.40", 566, 40, 90), ("0.24 0.13 0.32", 548, 30, 61), ("0.13 0.08 0.20", 530, 20, 37))):
        cover += "%s rg 0 520 m " % shade
        for x in range(0, 600, 5):
            cover += "%d %.1f l " % (x, base + high * math.sin(x / step + k * 2) * 0.6 + high * 0.4 * math.sin(x / step * 2.3 + k))
        cover += "595 520 l h f\n"
    cover += text(56, 446, "Sb", 40, "Hot off the press")
    cover += text(58, 418, "Si", 17, "a proof sheet for Galley", "0.45 0.18 0.28")
    cover += "0.80 0.22 0.30 RG 2 w 56 402 m 539 402 l S\n"
    cover += lines(56, 372, "S", 13, 18, [
        "A galley was the long tray that held a printer’s type, and a galley proof the first",
        "sheet pulled from it: rough, inky, and there to have its mistakes found.",
        "",
        "Galley shows PDF files. Whatever you print in Ninefold becomes one, in the",
        "Printouts folder, and most of the world’s other papers are PDFs as well.",
        "",
        "• The buttons at the top turn the pages and make them larger or smaller.",
        "• Drag over words to choose them. Copy, and paste them in Foolscap.",
        "• Type in the Find box and press Return; again for the next place.",
    ])
    cover += "0.95 0.93 0.90 rg 56 118 483 62 re f 0.55 0.50 0.46 RG 0.7 w 56 118 483 62 re S\n"
    cover += text(72, 154, "Gb", 12, "This is a link.", "0.12 0.24 0.62") + text(72, 134, "G", 11, "Click it to go to the pictures on page 3. Command-[ comes back again.", "0.2 0.2 0.24")
    cover += text(292, 40, "S", 10, "1")

    words = text(56, 760, "Sb", 26, "Type, large and small")
    y = 716
    for font, name in (("S", "Serif"), ("Si", "Serif, leaning"), ("Sb", "Serif, bold"), ("G", "Grotesque"), ("Gb", "Grotesque, bold"), ("T", "Typewriter")):
        words += text(56, y, "G", 8, name.upper(), "0.55 0.55 0.6")
        words += text(56, y - 22, font, 19 if font != "T" else 16, "Pack my box with five dozen liquor jugs.")
        y -= 50
    x = 56
    for size in (6, 8, 10, 13, 17, 23, 31, 42, 56):
        words += text(x, y - 40, "Sb", size, "Aa", "0.80 0.22 0.30")
        x += size * 1.2 + 10
    words += text(56, y - 90, "S", 13, "Printers’ marks: “quotes”, 1914–1918, café, naïve, ½ × ¾, £5, §9, ©.")
    words += lines(56, y - 124, "S", 11, 15, [
        "Letters are drawn from their outlines, so they are smooth at any size: try the + button here and look",
        "at the smallest ones. A document may bring its own typefaces with it; when it doesn’t, Galley uses these."])
    words += text(292, 40, "S", 10, "2")

    pics = text(56, 760, "Sb", 26, "Shapes and inks") + "q /Glass gs\n"
    for i, c in enumerate(("0.90 0.20 0.25", "0.20 0.65 0.35", "0.20 0.35 0.90")):
        a = math.radians(90 + 120 * i)
        pics += "%s rg\n%sf\n" % (c, ring(170 + 44 * math.cos(a), 620 + 44 * math.sin(a), 66))
    pics += "Q q /Ink gs\n"
    for i, c in enumerate(("0 1 1", "1 0 1", "1 1 0")):
        a = math.radians(90 + 120 * i)
        pics += "%s rg\n%sf\n" % (c, ring(420 + 40 * math.cos(a), 620 + 40 * math.sin(a), 62))
    pics += "Q\n" + text(118, 490, "Si", 12, "see-through colours") + text(372, 490, "Si", 12, "one ink over another")
    pics += "/Pattern cs /Dots scn 56 330 200 120 re f 0.25 0.32 0.60 RG 3 w [14 7] 0 d 56 330 200 120 re S [] 0 d\n"
    pics += "0.80 0.22 0.30 RG 1 J 1 j 9 w 320 340 m 360 440 l 400 340 l 440 440 l 480 340 l S 0 J 0 j\n"
    pics += "0.13 0.08 0.20 RG 1 w\n"
    for i in range(0, 41):
        t = i / 40.0
        pics += "%.1f 130 m 539 %.1f l S\n" % (330 + 209 * t, 130 + 170 * t)
    pics += "0.98 0.78 0.36 rg 0.6 0.3 0.1 RG 2 w\n"
    star = [(155 + (74 if i % 2 == 0 else 30) * math.cos(math.radians(90 + 36 * i)), 215 + (74 if i % 2 == 0 else 30) * math.sin(math.radians(90 + 36 * i))) for i in range(10)]
    pics += " ".join("%.1f %.1f %s" % (sx, sy, "l" if i else "m") for i, (sx, sy) in enumerate(star)) + " h B\n"
    pics += text(292, 40, "S", 10, "3")

    first = len(p.objs) + 1
    tree = first + 7
    contents = [p.add("<< >>", c.encode("latin-1")) for c in (cover, words, pics)]
    link = p.add("<< /Type /Annot /Subtype /Link /Rect [56 118 539 180] /Border [0 0 0] /Dest [%d 0 R /Fit] >>" % (first + 6))
    for i, c in enumerate(contents):
        p.add("<< /Type /Page /Parent %d 0 R /MediaBox [0 0 595 842] /Resources %d 0 R /Contents %d 0 R%s >>" % (tree, res, c, " /Annots [%d 0 R]" % link if not i else ""))
    assert p.add("<< /Type /Pages /Count 3 /Kids [%d 0 R %d 0 R %d 0 R] >>" % (first + 4, first + 5, first + 6)) == tree
    root = p.add("<< /Type /Catalog /Pages %d 0 R >>" % tree)
    info = p.add("<< /Title (Hot off the press) /Author (Ninefold) /Creator (tools/proofs.py) >>")
    return p.write(root, info)


def proofs():
    return {"Hot off the Press.pdf": welcome()}


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, data in proofs().items():
        with open(os.path.join(sys.argv[1], name), "wb") as f:
            f.write(data)
