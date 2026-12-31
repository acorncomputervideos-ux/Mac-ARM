#!/usr/bin/env python3
"""Make a package for Ninefold's Installer (docs/INSTALLER.md). Original.

    tools/mkpackage.py "Name 1.0.nfapp" --name N --version V [--by WHO] [--needs V] [--notes FILE] --add SRC=DEST...

A .zip with each file at the place it has on the card, and a list with
their SHA-256s. The first file is the program itself. Files may go into
Applications, ninefold/Apple Menu Items and ninefold/Desktop Pictures.
"""
import argparse
import hashlib
import os
import sys
import zipfile

OURS = ("Applications/", "ninefold/Apple Menu Items/", "ninefold/Indigo Menu Items/", "ninefold/Desktop Pictures/")
INTRO = """
This is an application for Ninefold OS. Don't unpack it: put the file on the
start-up disk or a USB disk, and open it there. The Installer does the rest.
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--name", required=True)
    ap.add_argument("--version", required=True)
    ap.add_argument("--by", default="Indigo Computers")
    ap.add_argument("--needs", default="1.0")
    ap.add_argument("--notes")
    ap.add_argument("--add", action="append", default=[], metavar="SRC=DEST", required=True)
    a = ap.parse_args()
    if len(a.name) > 60 or any(c in '/:\\*?"<>|' or c < " " for c in a.name) or a.name[0] in ". " or len(a.version) > 15:
        sys.exit("mkpackage: that name or version can't be used")
    files = {}
    for add in a.add:
        src, dest = add.split("=", 1)
        if not dest.startswith(OURS) or len(dest.encode()) > 199:
            sys.exit("mkpackage: %s isn't a place for a package's files" % dest)
        files[dest] = open(src, "rb").read()
        # Corner Shop compares its list with the version a program itself says ('vers' 1)
        v = a.version.encode()
        if "/._" in dest and len(files) < 3 and b"vers" in files[dest] and bytes([len(v)]) + v not in files[dest]:
            sys.exit("mkpackage: %s doesn't say it is version %s: change its 'vers', or the shop will never offer it" % (src, a.version))
    said = ["Ninefold Application 1", "name " + a.name, "version " + a.version, "by " + a.by, "needs " + a.needs]
    if a.notes:
        said += ["* " + l.strip() for l in open(a.notes, encoding="utf-8") if l.strip()]
    said += INTRO.split("\n")
    said += ["file %s %d %s" % (hashlib.sha256(d).hexdigest(), len(d), f) for f, d in files.items()]
    with zipfile.ZipFile(a.out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f, d in [("Ninefold Application.txt", ("\n".join(said) + "\n").encode("utf-8"))] + list(files.items()):
            i = zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0))
            i.compress_type = zipfile.ZIP_DEFLATED
            i.external_attr = 0o644 << 16
            z.writestr(i, d)
    print("%s: %s %s, %d files, %d KB" % (a.out, a.name, a.version, len(files), os.path.getsize(a.out) // 1024))


if __name__ == "__main__":
    main()
