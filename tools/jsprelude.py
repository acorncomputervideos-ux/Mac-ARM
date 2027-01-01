#!/usr/bin/env python3
"""apps/browser/jslib.js or live.js (the browser's JavaScript library, the part
written in JavaScript) as a C string: comments and indentation go, nothing else."""
import sys

out = []
for line in open(sys.argv[1], encoding="utf-8"):
    line = line.strip()
    if line and not line.startswith("//"):
        line = line.replace("\\", "\\\\").replace('"', '\\"').replace("??", "?\\?")
        out.append('    "%s\\n"' % "".join(c if ord(c) < 128 else "".join("\\%03o" % b for b in c.encode()) for c in line))
name = sys.argv[3] if len(sys.argv) > 3 else "jsprelude"
open(sys.argv[2], "w").write("/* made by tools/jsprelude.py */\nstatic const char %s[] =\n" % name + "\n".join(out) + ";\n")
