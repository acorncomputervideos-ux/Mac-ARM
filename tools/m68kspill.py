#!/usr/bin/env python3
"""Work around a second code generation bug in clang's m68k target
(original code; docs/MAC68K.md).

    m68kspill.py IN.s OUT.s

clang 18's m68k back end spills a 16-bit value (a `short` held in a data
register) to a 2-byte stack slot, but writes and reads it with
`movem.l`, four bytes. The two extra bytes land on the next slot up the
frame: when that holds something else, a saved pointer say, its high
half is overwritten with the short's sign. Jotter met it: a pointer kept
across calls came back as $FFFFxxxx.

This script reads the assembly clang writes for one file and, in each
function, finds the single-register spills and reloads to the frame
(`movem.l %dN,(off,%a6)`, `movem.l (off,%a6),%dN`). A slot with another
frame object starting 2 or 3 bytes above it can only be a 2-byte slot
(the frame layout never overlaps objects), so its spills and reloads
become `movem.w`: the same instruction for two bytes. MOVEM, unlike MOVE,
leaves the condition codes alone, so this changes nothing else. (A word
reload sign-extends into the register; a 16-bit value only uses the low
half, so that is fine.) A slot with an object 1 byte above it would be a
1-byte spill, which MOVEM cannot write: the script stops with an error
rather than guess.

And a third: clang sign-extends a word in an address register with
`ext.l %aN`, which the 68k does not have (EXT takes data registers). Its
object output encodes it as `ext.l %dN`, the data register with the same
number, silently; its assembler refuses it. `movea.w %aN,%aN` is the
instruction meant (LLVM spells it `move.w %aN,%aN`): it sign-extends
the register's low word into all of it, and, unlike EXT, leaves the
condition codes alone, which nothing after these depends on (they are
followed by moves and calls).
"""
import re
import sys

SPILL = re.compile(r"^(\s*)movem\.l\s+%(d[0-7]),\s*\((-?\d+),%a6\)(.*)$")
RELOAD = re.compile(r"^(\s*)movem\.l\s+\((-?\d+),%a6\),\s*%(d[0-7])(\s.*)?$")
FRAME_REF = re.compile(r"\((-?\d+),%a6\)")
FUNC_END = re.compile(r"^\s*\.size\s")
EXT_A = re.compile(r"^(\s*)ext\.l\s+%(a[0-7])(\s.*)?$")


def fix_function(lines, name):
    slots = set()
    refs = set()
    for ln in lines:
        code = ln.split(";")[0]
        for m in FRAME_REF.finditer(code):
            refs.add(int(m.group(1)))
        m = SPILL.match(code) or None
        if m:
            slots.add(int(m.group(3)))
        m = RELOAD.match(code)
        if m:
            slots.add(int(m.group(2)))
    short = set()
    for off in slots:
        if off + 1 in refs:
            sys.exit("m68kspill: %s: a 1-byte spill slot at %d(a6), which this script can't fix" % (name, off))
        if off + 2 in refs or off + 3 in refs:
            short.add(off)
    if not short:
        return lines, 0
    out, n = [], 0
    for ln in lines:
        m = SPILL.match(ln)
        if m and int(m.group(3)) in short:
            ln = "%smovem.w\t%%%s, (%s,%%a6)%s" % (m.group(1), m.group(2), m.group(3), m.group(4))
            n += 1
        m = RELOAD.match(ln)
        if m and int(m.group(2)) in short:
            ln = "%smovem.w\t(%s,%%a6), %%%s%s" % (m.group(1), m.group(2), m.group(3), m.group(4) or "")
            n += 1
        out.append(ln)
    return out, n


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    lines = open(argv[1]).read().split("\n")
    out, func, name, total = [], [], "?", 0
    for i, ln in enumerate(lines):
        m = EXT_A.match(ln)
        if m:
            lines[i] = ln = "%smove.w\t%%%s, %%%s%s" % (m.group(1), m.group(2), m.group(2), m.group(3) or "")
            total += 1
        m = re.match(r"^([A-Za-z_.$][\w.$]*):", ln)
        if m and not m.group(1).startswith(".L"):
            name = m.group(1)
        func.append(ln)
        if FUNC_END.match(ln):
            fixed, n = fix_function(func, name)
            out += fixed
            total += n
            func = []
    out += func
    with open(argv[2], "w") as f:
        f.write("\n".join(out))
    if total:
        print("m68kspill: %s: %d instructions fixed" % (argv[1], total))


if __name__ == "__main__":
    main(sys.argv)
