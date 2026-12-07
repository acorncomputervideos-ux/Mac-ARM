#!/usr/bin/env python3
"""Check, with mtools, the files test_vfs copied between volumes (original
code). The "._" files Ninefold wrote must be the AppleDouble files that
tools/macfile.py writes for the same Finder info, and the forks must be
where the format (RFC 1740) puts them.

    check_copies.py IMAGE
"""
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
import macfile  # noqa: E402

img = sys.argv[1]
env = dict(os.environ, MTOOLS_SKIP_CHECK="1")
fails = 0


def read(path):
    return subprocess.run(["mtype", "-i", img, "::" + path], env=env, check=True,
                          capture_output=True).stdout


def pattern(n, seed):
    return bytes((i * 7 + i // 251 + seed) & 0xFF for i in range(n))


def check(ok, what):
    global fails
    if not ok:
        print("  FAIL:", what)
        fails += 1


# Finder info only: byte for byte what macfile.py writes (the plain layout)
want = macfile.appledouble(b"TEXT", b"ttxt", b"", loc=(150, 260), macos=False)
check(read("/Copies/._Read Me") == want, "._Read Me")
check(read("/Copies/Read Me") == b"Hello from HFS Plus.\n", "Read Me")

# a resource fork after the header
ad = read("/Copies/Big/._fragmented.bin")
magic, ver, n = struct.unpack(">II16xH", ad[:26])
entries = {}
for k in range(n):
    i, o, ln = struct.unpack(">III", ad[26 + 12 * k:38 + 12 * k])
    entries[i] = (o, ln)
check(magic == 0x00051607 and ver == 0x00020000 and set(entries) == {2, 9}, "AppleDouble header")
o, ln = entries.get(2, (0, 0))
check(ad[o:o + ln] == pattern(5000, 2), "resource fork")
check(read("/Copies/Big/fragmented.bin") == pattern(200000, 1), "data fork")
check(read("/Copies/Apps/._Tiny App")[50:58] == b"APPLTINY", "type and creator")

print("mtools: copied files read back" if not fails else "mtools: copies FAILED")
sys.exit(1 if fails else 0)
