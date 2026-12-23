#!/usr/bin/env python3
"""Package a native Ninefold application (original code; docs/NATIVE.md).

    mkapp.py PROGRAM.elf RESOURCES.py OUT

OUT gets the program (the file's data fork: a position-independent
AArch64 ELF image) and OUT's folder gets "._" + its name: an AppleDouble
file (RFC 1740) with the Finder info (type APPL, the creator from
RESOURCES.py, the bundle bit) and the resource fork RESOURCES.py builds,
the way macOS stores a Mac file on a FAT card. Copy both to the card.

RESOURCES.py defines TYPE, CREATOR and resources(rf, r): rf is a
tools/rsrc.py ResourceFork to fill, r is tools/mkrom.py (menu_res,
wind_res, ditl_res, alrt_res, ...).
"""
import os
import runpy
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import macfile  # noqa: E402
import mkrom  # noqa: E402
import rsrc  # noqa: E402

HAS_BUNDLE = 0x2000


def check_elf(path):
    b = open(path, "rb").read(64)
    if b[:4] != b"\x7fELF" or b[4] != 2 or b[5] != 1:
        sys.exit("mkapp: %s is not a 64-bit little-endian ELF file" % path)
    etype, machine = struct.unpack("<HH", b[16:20])
    if etype != 3 or machine != 183:
        sys.exit("mkapp: %s is not a position-independent AArch64 program" % path)


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    elf, script, out = argv[1:]
    check_elf(elf)
    spec = runpy.run_path(script, init_globals={})
    rf = rsrc.ResourceFork()
    spec["resources"](rf, mkrom)
    data = bytearray(open(elf, "rb").read())
    # Only what is loaded: the debugging sections stay in the .elf.
    phoff, count = struct.unpack_from("<Q", data, 32)[0], struct.unpack_from("<H", data, 56)[0]
    end = phoff + 56 * count
    for i in range(count):
        offset, size = struct.unpack_from("<Q", data, phoff + 56 * i + 8)[0], struct.unpack_from("<Q", data, phoff + 56 * i + 32)[0]
        end = max(end, offset + size)
    struct.pack_into("<Q", data, 40, 0)          # e_shoff
    struct.pack_into("<HHH", data, 58, 64, 0, 0)  # e_shentsize, e_shnum, e_shstrndx
    with open(out, "wb") as f:
        f.write(data[:end])
    d, name = os.path.split(out)
    with open(os.path.join(d, "._" + name), "wb") as f:
        f.write(macfile.appledouble(spec["TYPE"], spec["CREATOR"], rf.to_bytes(), flags=HAS_BUNDLE))
    print("mkapp: %s (%d bytes of code, %d resources)" % (out, os.path.getsize(out), len(rf.resources)))


if __name__ == "__main__":
    main(sys.argv)
