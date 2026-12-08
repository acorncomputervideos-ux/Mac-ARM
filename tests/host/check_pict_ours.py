#!/usr/bin/env python3
"""Read the picture test_picture.c recorded (ours.pic, pixels drawn into a
picture: a DirectBitsRect) with ImageMagick, a separate PICT reader, and
check its pixels against ours.ppm.

    check_pict_ours.py DIR
"""
import os
import shutil
import subprocess
import sys

d = sys.argv[1]
if not shutil.which("convert"):
    print("check_pict_ours: ImageMagick not installed: skipped")
    sys.exit(0)
pic = open(os.path.join(d, "ours.pic"), "rb").read()
r = subprocess.run(["convert", "PICT:-", "-depth", "8", "ppm:-"], input=bytes(512) + pic, capture_output=True)
if r.returncode:
    sys.exit("check_pict_ours: ImageMagick could not read it: " + r.stderr.decode(errors="replace"))


def pixels(b):
    parts, i = [], 0
    while len(parts) < 4:                       # P6, width, height, maxval
        while b[i:i + 1].isspace():
            i += 1
        j = i
        while not b[j:j + 1].isspace():
            j += 1
        parts.append(b[i:j])
        i = j
    return int(parts[1]), int(parts[2]), b[i + 1:]


got, want = pixels(r.stdout), pixels(open(os.path.join(d, "ours.ppm"), "rb").read())
assert got[:2] == want[:2], "size %r, want %r" % (got[:2], want[:2])
assert got[2] == want[2], "the pixels differ"
print("check_pict_ours: ImageMagick reads Ninefold's picture (%dx%d) as drawn" % want[:2])
