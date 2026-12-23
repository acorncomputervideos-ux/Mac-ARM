#!/usr/bin/env python3
"""Make test JPEGs for test_jpeg.c, with Pillow (original code).

    mk_jpeg_tests.py OUTDIR [FILE.jpg ...]

Writes OUTDIR/NAME.jpg, the pixels Pillow (libjpeg) decodes from it as
OUTDIR/NAME.rgb (rows of R, G, B bytes), and OUTDIR/list.txt with one
"NAME WIDTH HEIGHT" line each: an original test picture saved every way
the decoder claims to read (baseline and progressive, 4:4:4, 4:2:2,
4:2:0, greyscale, CMYK, restart intervals, odd sizes, low and high quality),
then the FILEs given (the wallpapers) as they are.
"""
import math
import os
import shutil
import sys

from PIL import Image


def picture(w, h):
    """Gradients, hard edges, fine detail and noise."""
    im = Image.new("RGB", (w, h))
    px = im.load()
    seed = 12345
    for y in range(h):
        for x in range(w):
            seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
            n = (seed >> 16) % 24
            r = int(127 + 120 * math.sin(x / 9.0)) if x < w // 2 else (255 if (x // 6 + y // 6) % 2 else 20)
            g = (y * 255) // max(1, h - 1)
            b = (x * y) % 256 if y < h // 2 else 200 - n * 4
            if (x - w // 3) ** 2 + (y - h // 3) ** 2 < (min(w, h) // 5) ** 2:
                r, g, b = 250, 40, 60
            px[x, y] = (min(255, r + n // 3), min(255, g), max(0, min(255, b)))
    return im


def main(out, extra):
    os.makedirs(out, exist_ok=True)
    lines = []

    def add(name, im, **kw):
        path = os.path.join(out, name + ".jpg")
        try:
            im.save(path, "JPEG", **kw)
        except (TypeError, ValueError, OSError):
            kw = {k: v for k, v in kw.items() if not k.startswith("restart")}
            im.save(path, "JPEG", **kw)
        ref = Image.open(path).convert("RGB")
        open(os.path.join(out, name + ".rgb"), "wb").write(ref.tobytes())
        lines.append("%s %d %d" % (name, ref.width, ref.height))

    big, odd, tiny = picture(160, 120), picture(37, 23), picture(1, 1)
    for prog in (False, True):
        p = "prog" if prog else "base"
        for sub, sname in ((0, "444"), (1, "422"), (2, "420")):
            add("%s_%s" % (p, sname), big, quality=85, subsampling=sub, progressive=prog)
            add("%s_%s_odd" % (p, sname), odd, quality=85, subsampling=sub, progressive=prog)
        add(p + "_grey", big.convert("L"), quality=85, progressive=prog)
        add(p + "_q10", big, quality=10, progressive=prog)
        add(p + "_q100", big, quality=100, subsampling=0, progressive=prog)
        add(p + "_restart", big, quality=80, progressive=prog, restart_marker_blocks=3)
        add(p + "_cmyk", big.convert("CMYK"), quality=92, progressive=prog)
        add(p + "_tiny", tiny, quality=90, progressive=prog)
    add("opt_huffman", big, quality=90, optimize=True)
    for f in extra:
        name = "file_" + os.path.splitext(os.path.basename(f))[0].replace(" ", "_")
        shutil.copyfile(f, os.path.join(out, name + ".jpg"))
        ref = Image.open(f).convert("RGB")
        open(os.path.join(out, name + ".rgb"), "wb").write(ref.tobytes())
        lines.append("%s %d %d" % (name, ref.width, ref.height))
    open(os.path.join(out, "list.txt"), "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2:])
