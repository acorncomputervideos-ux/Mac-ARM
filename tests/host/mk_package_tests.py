#!/usr/bin/env python3
"""A card and packages for test_package.c."""
import os
import random
import subprocess
import sys

out = sys.argv[1]
tools = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tools")
rnd = random.Random(11)
A = "Applications/"
one = {A + "Clockwork": b"1" + rnd.randbytes(9000), A + "._Clockwork": b"1" + rnd.randbytes(3000), A + "Clockwork Files/Old": rnd.randbytes(500)}
two = {A + "Clockwork": b"2" + rnd.randbytes(20000), A + "._Clockwork": b"2" + rnd.randbytes(4000), A + "Clockwork Files/New/Deep": rnd.randbytes(700)}
other = {A + "Other": rnd.randbytes(100)}


def put(which, t):
    adds = []
    for f, d in t.items():
        p = "%s/%s/%s" % (out, which, f)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(d)
        adds += ["--add", p + "=" + f]
    return adds


open(out + "/notes.txt", "w").write("It ticks\nIt tocks\n")
pk = lambda name, title, ver, adds, *more: subprocess.run([sys.executable, tools + "/mkpackage.py", "%s/%s.nfapp" % (out, name), "--name", title,
                                                          "--version", ver, "--notes", out + "/notes.txt", *more] + adds, check=True, stdout=subprocess.DEVNULL)
pk("one", "Clockwork", "1.0", put("one", one))
pk("two", "Clockwork", "2.0", put("two", two))
pk("later", "Clockwork", "3.0", put("two", two), "--needs", "99.0")
base = put("base", other)
with open(out + "/allow-writes", "w") as f:
    f.write("yes\n")
subprocess.run([sys.executable, tools + "/mksdimg.py", out + "/card.img", "--add", out + "/allow-writes=ninefold/allow-writes"] + base +
               sum((["--add", "%s/%s.nfapp=Documents/%s.nfapp" % (out, n, n)] for n in ("one", "two", "later")), []), check=True, stdout=subprocess.DEVNULL)
