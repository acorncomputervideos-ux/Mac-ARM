#!/usr/bin/env python3
"""Build the resource files used by test_resource.c."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from rsrc import ResourceFork, PURGEABLE, LOCKED, PROTECTED

def pstr(s):
    return bytes([len(s)]) + s.encode()

out = sys.argv[1]
a = ResourceFork()
a.add("STR ", 128, pstr("system 128"))
a.add("STR ", 129, pstr("system 129"), name="Second")
a.add("TEXT", 1, bytes((i * 7 + 3) & 0xff for i in range(70000)), name="big")
a.add("PURG", 5, b"purge me", attrs=PURGEABLE)
a.add("LOCK", 6, b"locked", attrs=LOCKED)
a.add("EMPT", 7, b"")
open(os.path.join(out, "a.rsrc"), "wb").write(a.to_bytes())

b = ResourceFork()
b.add("STR ", 128, pstr("app 128"))
b.add("STR ", 200, pstr("app 200"), name="Greeting")
b.add("ICON", 1, bytes(128))
data = b.to_bytes()
open(os.path.join(out, "b.rsrc"), "wb").write(data)
open(os.path.join(out, "bad.rsrc"), "wb").write(data[:len(data) - 10])   # truncated map

# round trip through the parser
again = ResourceFork.parse(data)
assert [(r.type, r.id, r.data, r.name) for r in again.resources] == \
       [(r.type, r.id, r.data, r.name) for r in b.resources]

# for the writing tests: test_resource changes a copy, w-out.rsrc, and
# check_rsrc_written.py reads the result back with rsrc.py
w = ResourceFork()
w.add("STR ", 128, pstr("keep me"), name="Keep")
w.add("STR ", 129, pstr("change me"))
w.add("DATA", 5, b"x" * 5)
w.add("PROT", 1, b"protected", attrs=PROTECTED)
w.add("TEXT", 9, bytes((i * 13 + 1) & 0xff for i in range(30000)), name="unchanged")
open(os.path.join(out, "w.rsrc"), "wb").write(w.to_bytes())
