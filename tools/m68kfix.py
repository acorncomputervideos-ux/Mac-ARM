#!/usr/bin/env python3
"""Work around a code generation bug in clang's m68k target (original code;
docs/MAC68K.md).

    m68kfix.py IN.ll OUT.ll TAG

clang 18's m68k back end (an experimental LLVM target) stores to static
variables with PC-relative destination operands, `move.l d0,(s,pc)`,
which the 68000 family does not have: the processor takes an illegal
instruction exception. It does this for variables it can reach directly
(file-scope `static` ones, and any with hidden visibility). Variables it
reaches through the global offset table, as it does for ordinary
external variables in position-independent code (-fpic), are stored
through an address register, which is fine.

So the SDK compiles C to LLVM IR, and this script turns every writable
variable the IR keeps to itself (internal or private linkage) into an
ordinary external one with a name no other file uses (TAG is the source
file's name), before the IR is compiled to 68k code. Read-only data
(`constant`) is left alone: PC-relative reads are legal. The variables
become visible to the linker but not to C code, so the program means the
same. tools/link68k.py then refuses any PC-relative reference to writable
data, so a case this misses is caught at link time, not at run time.
"""
import re
import sys

IDCHARS = r"[-a-zA-Z$._0-9]"
GLOBAL = re.compile(r'^@("[^"]*"|[-a-zA-Z$._][-a-zA-Z$._0-9]*) = (.*?)\b(global|constant)\b(.*)$')
DROP = {"internal", "private", "dso_local", "hidden", "protected"}


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    src, dst, tag = argv[1:]
    tag = re.sub(r"[^A-Za-z0-9_]", "_", tag)
    lines = open(src).read().split("\n")
    renames = {}
    for i, line in enumerate(lines):
        m = GLOBAL.match(line)
        if not m or m.group(3) != "global":
            continue
        name, attrs, rest = m.group(1), m.group(2).split(), m.group(4)
        if "external" in attrs or "extern_weak" in attrs:
            continue                    # a declaration: defined elsewhere (crt0's linker symbols)
        local = any(a in ("internal", "private") for a in attrs)
        if not local and not any(a in DROP for a in attrs):
            continue
        attrs = [a for a in attrs if a not in DROP]
        new = name
        if local:
            bare = name.strip('"')
            new = '"__nf.%s.%s"' % (tag, bare) if not re.fullmatch(r"[-a-zA-Z$._][-a-zA-Z$._0-9]*",
                                                                  "__nf.%s.%s" % (tag, bare)) \
                else "__nf.%s.%s" % (tag, bare)
            renames[name] = new
        lines[i] = "@%s = %sglobal%s" % (new, " ".join(attrs) + " " if attrs else "", rest)
    text = "\n".join(lines)
    for old, new in renames.items():
        if old.startswith('"'):
            text = text.replace("@" + old, "@" + new)
        else:
            text = re.sub(r"@%s(?!%s)" % (re.escape(old), IDCHARS), lambda _m: "@" + new, text)
    with open(dst, "w") as f:
        f.write(text)


if __name__ == "__main__":
    main(sys.argv)
