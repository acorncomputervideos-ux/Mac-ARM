#!/usr/bin/env python3
"""A small card with an old Ninefold on it, and an update beside it, for test_update.c."""
import os
import random
import struct
import subprocess
import sys

out = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
tools = os.path.join(here, "../../tools")
rnd = random.Random(97)


def side(loc, label, rsrc):         # an AppleDouble file: Finder info and a resource fork
    fi = struct.pack(">4s4sHhhH", b"APPL", b"Test", 0x100 | label << 1, *loc, 0) + bytes(16)
    return struct.pack(">II16xHIIIIII", 0x51607, 0x20000, 2, 9, 50, 32, 2, 82, len(rsrc)) + fi + rsrc


def tree(which):
    r = lambda n: rnd.randbytes(n)
    t = {"kernel8.img": r(90000 if which else 70000), "ninefold/System.rsrc": r(30000), "Applications/One": r(5000),
         "Applications/._One": side((0, 0), 0, b"new" if which else b"old") if which else side((40, 70), 5, b"old"),
         "Applications/Test Programs/Two": r(9000), "Applications/Small": b"" if which else b"it was",
         "ninefold/Desktop Pictures/Hill.jpg": r(20000)}
    if which:
        t["Applications/New Folder/Added with the update"] = r(12000)
        t["Applications/New Folder/._Added with the update"] = side((0, 0), 0, b"x")
    return t


old, new = tree(0), tree(1)
new["ninefold/Dictionary"] = old["ninefold/Dictionary"] = b"the same in both\n" * 50
os.makedirs(out + "/none")
adds = {}
for name, t in (("old", old), ("new", new)):
    adds[name] = []
    for f, d in t.items():
        p = "%s/%s/%s" % (out, name, f)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(d)
        if name == "old" or f != "kernel8.img":
            adds[name] += ["--add", p + "=" + f]
notes = out + "/notes.txt"
open(notes, "w").write("First thing\n\nSecond thing\n")
subprocess.run([sys.executable, tools + "/mkupdate.py", out + "/update.zip", "--kernel", out + "/new/kernel8.img", "--version", "9.75",
                "--notes", notes, "--pictures", out + "/none"] + adds["new"], check=True)
with open(out + "/allow-writes", "w") as f:
    f.write("yes\n")
subprocess.run([sys.executable, tools + "/mksdimg.py", out + "/card.img", "--add", out + "/allow-writes=ninefold/allow-writes",
                "--add", out + "/update.zip=Documents/Ninefold-9.75-Update (1).zip"] + adds["old"], check=True, stdout=subprocess.DEVNULL)
