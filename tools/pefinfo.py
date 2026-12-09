#!/usr/bin/env python3
"""List a PEF container's sections, entry points and imports (original
code; a development aid for docs/PPC.md, from the layout in "Mac OS
Runtime Architectures", chapter 8).

    pefinfo.py FILE              the data fork holding the container
    pefinfo.py --missing FILE    only the imports Ninefold's InterfaceLib
                                 doesn't have (src/mac68k/ppcglue_gen.inc
                                 and powerpc.inc's native calls)
"""
import os
import re
import struct
import sys

KINDS = {0: "code", 1: "data", 2: "pattern data", 3: "constant", 4: "loader", 5: "debug",
         6: "executable data", 7: "exception", 8: "traceback"}
CLASSES = {0: "code", 1: "data", 2: "tvect", 3: "toc", 4: "glue"}


def cstr(b, at):
    return b[at:b.index(b"\0", at)].decode("mac_roman")


def read(path):
    d = open(path, "rb").read()
    if d[:12] != b"Joy!peffpwpc":
        sys.exit("pefinfo: %s is not a PowerPC PEF container" % path)
    nsect, ninst = struct.unpack(">HH", d[32:36])
    sects = []
    for i in range(nsect):
        h = d[40 + 28 * i:68 + 28 * i]
        _, _, total, unp, clen, coff, kind, share, align, _ = struct.unpack(">iIIIIIBBBB", h)
        sects.append((i, KINDS.get(kind, kind), total, unp, clen, coff, align, i < ninst))
    ld = next((d[s[5]:s[5] + s[4]] for s in sects if s[1] == "loader"), None)
    if ld is None:
        sys.exit("pefinfo: no loader section")
    (ms, mo, is_, io, ts, to, nlibs, nsyms, nrel, relo, stro, hasho, power, nexp) = struct.unpack(">iIiIiIIIIIIIII", ld[:56])
    imports = []
    for l in range(nlibs):
        nameoff, _, _, cnt, first, opts, _, _ = struct.unpack(">IIIIIBBH", ld[56 + 24 * l:80 + 24 * l])
        lib = cstr(ld, stro + nameoff)
        for k in range(first, first + cnt):
            w, = struct.unpack(">I", ld[56 + 24 * nlibs + 4 * k:60 + 24 * nlibs + 4 * k])
            imports.append((lib, cstr(ld, stro + (w & 0xffffff)), CLASSES.get((w >> 24) & 15, "?"),
                            bool(w >> 24 & 0x80) or bool(opts & 0x40)))
    return sects, (ms, mo), (is_, io), (ts, to), imports, nrel


def ninefold_names():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.dirname(here)
    names = set(re.findall(r'\{ "(\w+)", \d+ \}', open(os.path.join(root, "src/mac68k/ppcglue_gen.inc")).read()))
    inc = open(os.path.join(root, "src/mac68k/powerpc.inc")).read()
    m = re.search(r"native_names\[N_NATIVE\] = \{(.*?)\};", inc, re.S)
    names |= set(re.findall(r'"(\w+)"', m.group(1)))
    return names


def main():
    args = sys.argv[1:]
    missing = args and args[0] == "--missing"
    if missing:
        args = args[1:]
    if len(args) != 1:
        sys.exit(__doc__)
    sects, main_, init, term, imports, nrel = read(args[0])
    if missing:
        have = ninefold_names()
        for lib, name, cls, weak in imports:
            if lib != "InterfaceLib" or name not in have:
                print("%s %s (%s%s)" % (lib, name, cls, ", weak" if weak else ""))
        return
    for i, kind, total, unp, clen, coff, align, inst in sects:
        print("section %d: %-16s %7d bytes in memory, %7d in the file%s" %
              (i, kind, total, clen, "" if inst else " (not instantiated)"))
    for what, (s, o) in (("main", main_), ("init", init), ("term", term)):
        if s >= 0:
            print("%s: section %d + 0x%x" % (what, s, o))
    print("%d imports, relocations for %d sections" % (len(imports), nrel))
    for lib, name, cls, weak in imports:
        print("  %s %s (%s%s)" % (lib, name, cls, ", weak" if weak else ""))


if __name__ == "__main__":
    main()
