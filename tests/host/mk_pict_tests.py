#!/usr/bin/env python3
"""Pictures made by other programs, for test_picture.c: Netpbm's ppmtopict
and ImageMagick each write a PICT from an image made here, and the C test
draws them with DrawPicture and compares the pixels with the image.

    mk_pict_tests.py OUTDIR

Writes, in OUTDIR: c.ppm (many colours), p.ppm (a 40-colour palette),
b.pbm (black and white), and for each picture NAME.pic (the picture
itself, without a PICT file's 512-byte header) with NAME.ppm/.pbm its
source:
    p_ppmtopict.pic   ppmtopict, from p.ppm
    c_im.pic          ImageMagick, from c.ppm
    b_im.pic          ImageMagick, from b.pbm
A program that is missing is skipped (the C test then skips its pictures).
"""
import os
import shutil
import struct
import subprocess
import sys

W, H = 37, 23
out = sys.argv[1]
os.makedirs(out, exist_ok=True)


def write_ppm(name, pixel):
    with open(os.path.join(out, name), "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (W, H))
        for y in range(H):
            for x in range(W):
                f.write(bytes(pixel(x, y)))


write_ppm("c.ppm", lambda x, y: ((x * 7) & 0xFF, (y * 11) & 0xFF, ((x + y) * 5) & 0xFF))
palette = [((i * 37) & 0xFF, (i * 91) & 0xFF, (i * 53 + 17) & 0xFF) for i in range(40)]
write_ppm("p.ppm", lambda x, y: palette[(x + 3 * y) % 40])
with open(os.path.join(out, "b.pbm"), "wb") as f:
    f.write(b"P4\n%d %d\n" % (W, H))
    rb = (W + 7) // 8
    for y in range(H):
        row = bytearray(rb)
        for x in range(W):
            if (x * x + y * 3) % 7 < 3:
                row[x // 8] |= 0x80 >> (x % 8)
        f.write(bytes(row))


def ops(pic):
    """The opcodes of a version 2 picture, for the log (a rough walk)."""
    names = []
    i = 10
    while i + 2 <= len(pic):
        op = struct.unpack(">H", pic[i:i + 2])[0]
        names.append("%04X" % op)
        i += 2
        if op == 0x00FF:
            break
        if op == 0x0011:
            i += 2
        elif op == 0x0C00:
            i += 24
        elif op == 0x0001:
            i += struct.unpack(">H", pic[i:i + 2])[0]
        elif op == 0x001E:
            pass
        elif op == 0x00A0:
            i += 2
        elif op == 0x00A1:
            i += 4 + struct.unpack(">H", pic[i + 2:i + 4])[0]
        else:
            names.append("...")
            break
        i += i & 1
    return " ".join(names)


def make(name, cmd, src):
    if not shutil.which(cmd[0]):
        print("mk_pict_tests: %s not installed: %s skipped" % (cmd[0], name))
        return
    with open(os.path.join(out, src), "rb") as f:
        r = subprocess.run(cmd, stdin=f, capture_output=True)
    if r.returncode or len(r.stdout) < 512 + 12:
        print("mk_pict_tests: %s failed: %s" % (cmd[0], r.stderr.decode(errors="replace").strip()))
        return
    pic = r.stdout[512:]
    with open(os.path.join(out, name + ".pic"), "wb") as f:
        f.write(pic)
    print("mk_pict_tests: %s.pic (%d bytes): %s" % (name, len(pic), ops(pic)))


make("p_ppmtopict", ["ppmtopict"], "p.ppm")
make("c_im", ["convert", "ppm:-", "PICT:-"], "c.ppm")
make("b_im", ["convert", "pbm:-", "PICT:-"], "b.pbm")
