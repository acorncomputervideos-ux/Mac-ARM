#!/usr/bin/env python3
"""Galley's engine (test_galley.c) on PDF files made here (original code):

    test_galley.py BUILD/tests HOSTCC

the card's sample, and what LibreOffice, Ghostscript and Pillow write when
they are here. Each page is compared with poppler's drawing of it
(pdftoppm), the words with pdftotext's, and damaged copies of each file are
opened under the address sanitizer.
"""
import io
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
FONTS = os.path.join(TOP, "third_party", "fonts")
PS = r"""%!PS
/Times-Roman findfont 24 scalefont setfont 72 700 moveto (Ghost Times, hello) show newpath
/Helvetica-Bold findfont 18 scalefont setfont 72 660 moveto (Helvetica Bold AVA fi) show newpath
0.8 0.1 0.2 setrgbcolor 100 400 80 0 360 arc fill
0 0.4 0.7 setrgbcolor 12 setlinewidth 1 setlinejoin 250 350 moveto 330 480 lineto 410 350 lineto stroke
0 setlinejoin 450 350 moveto 500 480 lineto 550 350 lineto stroke
0 setgray 3 setlinewidth [12 6] 0 setdash 72 300 moveto 540 300 lineto stroke [] 0 setdash
1 setlinecap 10 setlinewidth 100 250 moveto 200 250 300 150 400 250 curveto stroke
<< /ShadingType 2 /ColorSpace /DeviceRGB /Coords [72 0 540 0]
   /Function << /FunctionType 2 /Domain [0 1] /C0 [1 0 0] /C1 [0 0 1] /N 1 >> >>
gsave 72 60 468 60 rectclip shfill grestore
gsave 420 600 translate 100 60 scale 8 2 1 [8 0 0 -2 0 2] {<AA55>} image grestore
showpage
"""
RTF = r"""{\rtf1\ansi{\fonttbl{\f0 Liberation Serif;}{\f1 Liberation Sans;}}\f0\fs28\b The printer's proof\b0\par
\fs24 A {\i proof} is a trial sheet, with accents: caf\'e9, na\'efve, \'c5ngstr\'f6m.\par
\f1 {\cf0 Another face}, and a longer line that has to go round onto the next one because there is so very much of it to read here.\par}"""


def sh(*a, **k):
    return subprocess.run(a, capture_output=True, **k)


def make(d):
    files = [os.path.join(d, "sample.pdf")]
    sys.path.insert(0, os.path.join(TOP, "tools"))
    import proofs
    open(files[0], "wb").write(proofs.welcome())
    files.append(os.path.join(d, "plain.pdf"))
    open(files[-1], "wb").write(proofs.welcome(True))
    if shutil.which("gs"):
        open(os.path.join(d, "g.ps"), "w").write(PS)
        for name, more in (("gs", ["-dCompatibilityLevel=1.4"]), ("gsplain", ["-dCompressPages=false", "-dCompatibilityLevel=1.3"]), ("gsembed", ["-dPDFSETTINGS=/prepress", "-dCompatibilityLevel=1.7"])):
            out = os.path.join(d, name + ".pdf")
            if not sh("gs", "-q", "-dNOPAUSE", "-dBATCH", "-sDEVICE=pdfwrite", *more, "-sOutputFile=" + out, os.path.join(d, "g.ps")).returncode:
                files.append(out)
    if shutil.which("soffice"):
        open(os.path.join(d, "office.rtf"), "w").write(RTF)
        sh("soffice", "-env:UserInstallation=file://" + os.path.join(d, "profile"), "--headless", "--convert-to", "pdf", "--outdir", d, os.path.join(d, "office.rtf"), timeout=120)
        if os.path.exists(os.path.join(d, "office.pdf")):
            files.append(os.path.join(d, "office.pdf"))
    try:
        from PIL import Image
        im = Image.merge("RGB", (Image.linear_gradient("L").rotate(90), Image.linear_gradient("L"), Image.radial_gradient("L")))
        for mode in ("RGB", "L", "P", "1", "CMYK"):
            files.append(os.path.join(d, "picture_%s.pdf" % mode))
            im.convert(mode).save(files[-1], "PDF")
        bw = im.convert("1").resize((301, 200))
        for name, kind, k in (("g4", "group4", -1), ("g3", "group3", 0)):       # as scanners and fax machines write
            b = io.BytesIO()
            bw.save(b, "TIFF", compression=kind, strip_size=1 << 20)
            t = Image.open(io.BytesIO(b.getvalue()))
            at, n = t.tag_v2[273][0], t.tag_v2[279][0]
            data = b.getvalue()[at:at + n]
            if t.tag_v2.get(266, 1) == 2:
                data = bytes(int("{:08b}".format(x)[::-1], 2) for x in data)
            p = proofs.Pdf()
            pic = "/Type /XObject /Subtype /Image /Width 301 /Height 200 /BitsPerComponent 1 /ColorSpace /DeviceGray"
            p.objs += [b"<< /Type /Catalog /Pages 2 0 R >>", b"<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
                       b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 301 200] /Contents 4 0 R /Resources << /XObject << /P 5 0 R >> >> >>"]
            p.add("<< >>", b"301 0 0 200 0 0 cm /P Do")
            p.objs.append(("<< %s /Length %d /Filter /CCITTFaxDecode /DecodeParms << /K %d /Columns 301 /Rows 200 /BlackIs1 %s >> >>\nstream\n" %
                           (pic, len(data), k, "true" if t.tag_v2[262] == 1 else "false")).encode() + data + b"\nendstream")
            files.append(os.path.join(d, "fax_%s.pdf" % name))
            open(files[-1], "wb").write(p.write(1, 1))
    except ImportError:
        pass
    return files


def compare(prog, f, d):
    """How much of the worst page is not as poppler draws it, in percent."""
    from PIL import Image, ImageChops, ImageFilter
    base = os.path.join(d, os.path.basename(f)[:-4])
    r = sh(prog, FONTS, "draw", f, "60", base)
    if r.returncode:
        return 100.0
    sh("pdftoppm", "-r", "60", f, base + "-ref")
    worst = 0.0
    for i, name in enumerate(sorted(x for x in os.listdir(d) if x.startswith(os.path.basename(base) + "-ref-"))):
        a = Image.open("%s-%d.ppm" % (base, i + 1))
        b = Image.open(os.path.join(d, name)).convert("RGB").resize(a.size)
        h = ImageChops.difference(a.filter(ImageFilter.BoxBlur(3)), b.filter(ImageFilter.BoxBlur(3))).convert("L").histogram()
        worst = max(worst, 100.0 * sum(h[40:]) / sum(h))
    return worst


def main():
    tests, cc = sys.argv[1:3]
    d = os.path.join(os.path.abspath(tests), "galley")
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    src = [os.path.join(TOP, x) for x in ("tests/host/test_galley.c", "src/gfx/jpeg.c", "src/media/inflate.c")]
    inc = ["-I" + os.path.join(TOP, x) for x in (".", "src", "src/include")]
    safe = os.path.join(d, "safe")
    subprocess.run(cc.split() + ["-std=gnu11", "-O1", "-g", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"] + inc + src + ["-o", safe], check=True)
    files = make(d)
    bad = subprocess.run([safe, FONTS] + files).returncode != 0
    checks = 0
    if shutil.which("pdftoppm"):
        try:
            import PIL  # noqa: F401
            for f in files:
                if f.endswith("CMYK.pdf"):      # poppler imitates a press's inks, which Galley doesn't
                    continue
                checks += 1
                w = compare(safe, f, d)
                if w > 1.0:
                    print("FAIL %s: %.2f%% is not as poppler draws it" % (os.path.basename(f), w))
                    bad = True
        except ImportError:
            pass
        for f in files:
            want = re.sub(rb"\W+", b" ", sh("pdftotext", "-raw", f, "-").stdout).split()
            got = re.sub(rb"\W+", b" ", sh(safe, FONTS, "words", f).stdout).split()
            checks += 1
            if sorted(want) != sorted(got):
                print("FAIL %s: words" % os.path.basename(f), sorted(set(want) ^ set(got))[:12])
                bad = True
    print("galley: %d comparisons with poppler, %s" % (checks, "FAILED" if bad else "0 failed"))
    return bad


if __name__ == "__main__":
    sys.exit(main())
