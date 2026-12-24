#!/usr/bin/env python3
"""Puts files and folders in a .zip under the paths they have (original):
    tools/zipsource.py OUT.zip PATH...
The same files make the same zip, byte for byte."""
import os
import sys
import zipfile

files = set()
for p in sys.argv[2:]:
    if os.path.isdir(p):
        for d, dirs, names in os.walk(p):
            dirs[:] = [x for x in dirs if x not in (".git", "__pycache__")]
            files.update(os.path.join(d, n) for n in names)
    else:
        files.add(p)
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in sorted(files):
        i = zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0))
        i.compress_type = zipfile.ZIP_DEFLATED
        i.external_attr = (0o755 if os.access(f, os.X_OK) else 0o644) << 16
        z.writestr(i, open(f, "rb").read())
