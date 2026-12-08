#!/usr/bin/env python3
"""Read the resource file test_resource.c wrote (w-out.rsrc) with
tools/rsrc.py, a separate reader, and check what is in it."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from rsrc import ResourceFork, PROTECTED

b = open(os.path.join(sys.argv[1], "w-out.rsrc"), "rb").read()
data_off, map_off, data_len, map_len = struct.unpack(">IIII", b[:16])
assert data_off == 256 and map_off == data_off + data_len and map_off + map_len == len(b), "layout"
assert b[map_off:map_off + 16] == b[:16], "the map starts with a copy of the header"
rf = ResourceFork.parse(b)
got = {(r.type, r.id): r for r in rf.resources}

def pstr(s):
    return bytes([len(s)]) + s.encode()

want = {
    (b"STR ", 301): (pstr("keep me"), "Renamed", 0),
    (b"STR ", 129): (pstr("changed!"), None, 0),
    (b"PROT", 1): (b"protected", None, PROTECTED),
    (b"TEXT", 9): (bytes((i * 13 + 1) & 0xff for i in range(30000)), "unchanged", 0),
    (b"NEW ", 200): (pstr("FRESH"), "Fresh", 0),
    (b"BIG ", 1): (bytes((i * 3 + 5) & 0xff for i in range(100000)), None, 0),
}
assert set(got) == set(want), "resources: %s" % sorted(got)
for k, (data, name, attrs) in want.items():
    r = got[k]
    assert r.data == data, "%r: data" % (k,)
    assert r.name == name, "%r: name %r" % (k, r.name)
    assert r.attrs == attrs, "%r: attributes %d" % (k, r.attrs)
print("check_rsrc_written: w-out.rsrc reads back with rsrc.py as expected")
