#!/usr/bin/env python3
"""List a PEF container's sections, entry points and imports (original
code; a development aid for docs/PPC.md, from the layout in "Mac OS
Runtime Architectures", chapter 8).

    pefinfo.py FILE              the data fork holding the container
    pefinfo.py --missing FILE    only the imports from Ninefold's own
                                 libraries (InterfaceLib, MathLib, ...) that
                                 they don't have (src/mac68k/ppcglue_gen.inc,
                                 powerpc.inc's native calls, src/ppc/mathlib.c);
                                 a library that isn't one of those must be
                                 found beside the application (9f)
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
    exports = []
    keys = hasho + 4 * (1 << power)
    table = keys + 4 * nexp
    for k in range(nexp):
        key, = struct.unpack(">I", ld[keys + 4 * k:keys + 4 * k + 4])
        w, val, sect = struct.unpack(">IIh", ld[table + 10 * k:table + 10 * k + 10])
        name = ld[stro + (w & 0xffffff):stro + (w & 0xffffff) + (key >> 16)].decode("mac_roman")
        exports.append((name, CLASSES.get((w >> 24) & 15, "?"), sect, val))
    return sects, (ms, mo), (is_, io), (ts, to), imports, nrel, exports


def ninefold_names():
    """Ninefold's own libraries: {name: the symbols it exports}."""
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.dirname(here)
    src = lambda p: open(os.path.join(root, p)).read()
    toolbox = set(re.findall(r'\{ "(\w+)", \d+ \}', src("src/mac68k/ppcglue_gen.inc")))
    toolbox |= set(re.findall(r'\{ 0x[0-9a-fA-F]+,[^"\n]*"(\w+)" \}', src("src/mac68k/traps_gen.inc")))
    inc = src("src/mac68k/powerpc.inc")
    m = re.search(r"native_names\[N_MATH\] = \{(.*?)\};", inc, re.S)
    native = re.findall(r'"(\w+)"', m.group(1))
    cfm = set(native[native.index("GetSharedLibrary"):])
    toolbox |= set(native) - cfm
    m = re.search(r"mathlib_fns\[\] = \{(.*?)\};", src("src/ppc/mathlib.c"), re.S)
    math = set(re.findall(r'"(\w+)"', m.group(1)))
    def xmacro(text, macro):            # the names in an X-macro list: #define M(X) X(a) X(b)...
        body = re.search(r"#define %s\(X\)((?:[^\n]*\\\n)*[^\n]*)" % macro, text).group(1)
        return set(re.findall(r"X\((\w+)\)", body))
    stdc = xmacro(src("src/ppc/stdclib.c"), "FUNCS")
    lowmem = set(re.findall(r'\{ "(\w+)", 0x', src("src/mac68k/lowmem_gen.inc")))
    groups = {"G_TOOLBOX": toolbox, "G_CFM": cfm, "G_MATH": math, "G_STDC": stdc, "G_LOWMEM": lowmem,
              "G_THREADS": xmacro(inc, "THREAD_FUNCS"), "G_OT": xmacro(inc, "OT_FUNCS")}
    m = re.search(r"builtin_libs\[\] = \{(.*?)\};", inc, re.S)
    libs = {}
    for name, g in re.findall(r'\{ "(\w+)", ([\w| ]+) \}', m.group(1)):
        libs[name] = set().union(*(groups[x.strip()] for x in g.split("|")))
    return libs


def main():
    args = sys.argv[1:]
    missing = args and args[0] == "--missing"
    if missing:
        args = args[1:]
    if len(args) != 1:
        sys.exit(__doc__)
    sects, main_, init, term, imports, nrel, exports = read(args[0])
    if missing:
        have = ninefold_names()
        for lib, name, cls, weak in imports:
            if lib in have and name not in have[lib]:
                print("%s %s (%s%s)" % (lib, name, cls, ", weak" if weak else ""))
        return
    for i, kind, total, unp, clen, coff, align, inst in sects:
        print("section %d: %-16s %7d bytes in memory, %7d in the file%s" %
              (i, kind, total, clen, "" if inst else " (not instantiated)"))
    for what, (s, o) in (("main", main_), ("init", init), ("term", term)):
        if s >= 0 and o != 0xffffffff:         # MakePEF writes "none" as offset -1
            print("%s: section %d + 0x%x" % (what, s, o))
    print("%d imports, relocations for %d sections" % (len(imports), nrel))
    for lib, name, cls, weak in imports:
        print("  %s %s (%s%s)" % (lib, name, cls, ", weak" if weak else ""))
    if exports:
        print("%d exports" % len(exports))
        for name, cls, sect, val in sorted(exports):
            where = "section %d + 0x%x" % (sect, val) if sect >= 0 else "absolute 0x%x" % val
            print("  %s (%s, %s)" % (name, cls, where))


if __name__ == "__main__":
    main()
