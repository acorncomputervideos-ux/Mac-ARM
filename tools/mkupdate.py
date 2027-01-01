#!/usr/bin/env python3
"""Make a file for Ninefold's Software Update (docs/UPDATE.md). Original.

    tools/mkupdate.py OUT.zip --kernel kernel8.img [--version V] [--notes FILE] --add SRC=DEST...

A .zip with everything at the place it has on the card, and a list with
the SHA-256 of each. Only Ninefold's own files may be in it: the kernel
that reads it refuses any other (may_replace in src/kernel/update.c).
"""
import argparse
import hashlib
import os
import re
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
OURS = ("Applications/", "ninefold/Apple Menu Items/", "ninefold/Indigo Menu Items/", "ninefold/Desktop Pictures/")
OURS_TOO = ("kernel8.img", "ninefold/System.rsrc", "ninefold/Dictionary", "ninefold/Dictionary Copyright.txt")
INTRO = """
This is an update for Ninefold OS. Don't unpack it: put the .zip file on the
start-up disk or a USB disk, and choose Software Update in the menu under
the Ninefold logo.

(From a version before 0.997, which has no Software Update: copy kernel8.img
from this file onto the card, start Ninefold, then do as above for the rest.)
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--kernel", required=True)
    ap.add_argument("--version")
    ap.add_argument("--notes")
    ap.add_argument("--pictures", default=os.path.join(HERE, "../art/wallpapers"))
    ap.add_argument("--add", action="append", default=[], metavar="SRC=DEST")
    ap.add_argument("--leave-out", action="append", default=[], metavar="NAME", help="a program that only comes from Corner Shop")
    a = ap.parse_args()
    if not a.version:
        a.version = re.search(r'NINEFOLD_VERSION\s+"([^"]+)"', open(os.path.join(HERE, "../src/include/version.h")).read())[1]
    files = {}
    for add in a.add:
        src, dest = add.split("=", 1)
        if dest.split("/")[-1].removeprefix("._") in a.leave_out:
            continue
        # The Ninefolds before 1.9 take only the folder's old name; the new ones move its items (ami_setup, src/toolbox/indigomenu.c).
        dest = dest.replace("ninefold/Indigo Menu Items/", "ninefold/Apple Menu Items/")
        files[dest] = open(src, "rb").read()
    for f in sorted(os.listdir(a.pictures)):
        if f.endswith(".jpg"):
            files["ninefold/Desktop Pictures/" + f] = open(os.path.join(a.pictures, f), "rb").read()
    files["kernel8.img"] = open(a.kernel, "rb").read()          # the last
    for f in files:
        if not (f.startswith(OURS) or f in OURS_TOO):
            sys.exit("mkupdate: %s isn't for an update to replace" % f)
    said = ["Ninefold Update 1", "version " + a.version]
    if a.notes:
        said += ["* " + l.strip() for l in open(a.notes, encoding="utf-8") if l.strip()]
    said += INTRO.split("\n")
    said += ["file %s %d %s" % (hashlib.sha256(d).hexdigest(), len(d), f) for f, d in files.items()]
    with zipfile.ZipFile(a.out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f, d in [("Ninefold Update.txt", ("\n".join(said) + "\n").encode("utf-8"))] + list(files.items()):
            i = zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0))
            i.compress_type = zipfile.ZIP_DEFLATED
            i.external_attr = 0o644 << 16
            z.writestr(i, d)
    print("%s: Ninefold %s, %d files, %d KB" % (a.out, a.version, len(files), os.path.getsize(a.out) // 1024))


if __name__ == "__main__":
    main()
