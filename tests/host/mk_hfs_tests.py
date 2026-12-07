#!/usr/bin/env python3
"""Make the disk images for test_hfs (original code).

    mk_hfs_tests.py OUTDIR

  hfsplus.img  HFS Plus, by tools/mkhfsplus.py: resource forks, a name with
               a combining accent, a name containing '/', a file
               fragmented into 20 extents (two extents overflow records),
               and a folder of 2000 items (a three-level catalog B-tree).
  hfsx.img     HFSX (case-sensitive): README and readme, non-Latin names,
               a name outside the BMP (a surrogate pair).
  hfs.img      classic HFS, made by hfsutils (hformat, hmkdir, hcopy,
               hdel), so independently of Ninefold: a Mac Roman name, a
               resource fork (copied in as MacBinary), 150 files, and a
               file spread over the holes left by deleted files (extents
               overflow).
  wrapped.img  an HFS Plus volume inside an HFS wrapper, made by
               mkfs.hfsplus -w.

The HFS Plus images are checked with fsck.hfsplus when it is installed.
File contents follow formulas that test_hfs.c recomputes.
"""
import os, shutil, struct, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import mkhfsplus
from mkhfsplus import Entry


def pattern(n, seed):
    return bytes(((i * 7 + i // 251 + seed) & 0xFF) for i in range(n))


def crc16_xmodem(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xFFFF
    return crc


def macbinary(name, ftype, creator, data, rsrc):
    """A MacBinary II file (the published format), for hcopy -m."""
    h = bytearray(128)
    h[1] = len(name)
    h[2:2 + len(name)] = name
    h[65:69], h[69:73] = ftype, creator
    struct.pack_into(">II", h, 83, len(data), len(rsrc))
    h[122] = h[123] = 129
    struct.pack_into(">H", h, 124, crc16_xmodem(bytes(h[:124])))
    pad = lambda b: b + bytes(-len(b) % 128)
    return bytes(h) + pad(data) + pad(rsrc)


def run(*args, **kw):
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL, **kw)


def fsck(img):
    if shutil.which("fsck.hfsplus"):
        r = subprocess.run(["fsck.hfsplus", "-fn", img], capture_output=True, text=True)
        if r.returncode:
            sys.exit("fsck.hfsplus rejects %s:\n%s" % (img, r.stdout))


def main(out):
    os.makedirs(out, exist_ok=True)

    # ---- HFS Plus ----
    e = [
        Entry("Read Me", b"Hello from HFS Plus.\n", ftype=b"TEXT", creator=b"ttxt", loc=(150, 260)),
        Entry("Cafe\u0301 Menu", b"croissant\n"),
        Entry("Either:Or", b"slash\n"),
        Entry("Apps/Tiny App", b"", rsrc=pattern(20000, 3), ftype=b"APPL", creator=b"TINY"),
        Entry("Big/fragmented.bin", pattern(200000, 1), rsrc=pattern(5000, 2), fragments=20),
        Entry("Empty Folder", folder=True),
    ]
    for i in range(2000):
        e.append(Entry("Many/file%04d" % i, pattern(100 + i, i & 0xFF) if i % 100 == 0 else b""))
    info = mkhfsplus.build(os.path.join(out, "hfsplus.img"), "Ninefold HD", e, size_mb=16)
    fsck(os.path.join(out, "hfsplus.img"))

    # ---- HFSX ----
    e = [
        Entry("README", b"upper\n"),
        Entry("readme", b"lower\n"),
        Entry("\u00dcnic\u00f6de \u65e5\u672c", b"unicode\n"),
        Entry("Smile \U0001F600", b"emoji\n"),
    ]
    mkhfsplus.build(os.path.join(out, "hfsx.img"), "Case Sensitive", e, size_mb=4, hfsx=True)
    fsck(os.path.join(out, "hfsx.img"))

    # ---- classic HFS, with hfsutils ----
    hfs = os.path.join(out, "hfs.img")
    if shutil.which("hformat"):
        with open(hfs, "wb") as f:
            f.truncate(4 * 1024 * 1024)
        env = dict(os.environ, HOME=out)              # hfsutils keeps its state in ~/.hcwd
        tmp = os.path.join(out, "hfs-tmp")
        os.makedirs(tmp, exist_ok=True)
        run("hformat", "-l", "Classic Disk", hfs, env=env)
        run("hmkdir", ":Stuff", env=env)
        run("hmkdir", ":Stuff:Lots", env=env)
        with open(os.path.join(tmp, "hello"), "wb") as f:
            f.write(b"Hello from HFS.\n")
        run("hcopy", "-r", os.path.join(tmp, "hello"), ":Hello", env=env)
        with open(os.path.join(tmp, "app.bin"), "wb") as f:
            f.write(macbinary(b"Classic App", b"APPL", b"CLAP", pattern(300, 4), pattern(3000, 5)))
        run("hcopy", "-m", os.path.join(tmp, "app.bin"), ":Stuff:Classic App", env=env)
        # a Mac Roman name: "Caf\x8e" is "Café"
        run("hcopy", "-r", os.path.join(tmp, "hello"), b":Caf\x8e", env=env)
        for i in range(150):
            p = os.path.join(tmp, "f%d" % i)
            with open(p, "wb") as f:
                f.write(pattern(600, i))                  # two 512-byte allocation blocks
            run("hcopy", "-r", p, ":Stuff:Lots:f%03d" % i, env=env)
        # fill what is left, then delete every other small file: the only
        # free space is now 2-block holes
        run("humount", env=env)
        with open(hfs, "rb") as f:
            f.seek(1024)
            mdb = f.read(64)
        free_blocks, block = struct.unpack(">H", mdb[34:36])[0], struct.unpack(">I", mdb[20:24])[0]
        with open(os.path.join(tmp, "filler"), "wb") as f:
            f.write(bytes((free_blocks - 8) * block))
        run("hmount", hfs, env=env)
        run("hcopy", "-r", os.path.join(tmp, "filler"), ":Filler", env=env)
        for i in range(0, 150, 2):                        # leave holes...
            run("hdel", ":Stuff:Lots:f%03d" % i, env=env)
        with open(os.path.join(tmp, "spread"), "wb") as f:
            f.write(pattern(40000, 9))                    # ...for this file to fill
        run("hcopy", "-r", os.path.join(tmp, "spread"), ":Spread", env=env)
        run("humount", env=env)
        shutil.rmtree(tmp)
    else:
        print("(hfsutils not installed: no HFS image)")

    # ---- HFS wrapper ----
    if shutil.which("mkfs.hfsplus"):
        w = os.path.join(out, "wrapped.img")
        with open(w, "wb") as f:
            f.truncate(8 * 1024 * 1024)
        run("mkfs.hfsplus", "-w", "-v", "Wrapped", w)
    print("hfs test images:", info)


if __name__ == "__main__":
    main(sys.argv[1])
