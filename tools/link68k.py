#!/usr/bin/env python3
"""Link a 68k Macintosh application from clang's m68k ELF objects (original
code; docs/MAC68K.md).

    link68k.py OUT RESOURCES.py OBJ...

OUT gets an empty data fork; OUT's folder gets "._" + its name, an
AppleDouble file with the Finder info (type APPL, the creator from
RESOURCES.py) and the resource fork: what RESOURCES.py adds (as for
tools/mkapp.py) plus the program as classic Segment Loader resources
(Inside Macintosh: Processes, "Segment Manager"; Inside Macintosh II,
"The Segment Loader"):

  CODE 0   the jump table: above-A5 size, below-A5 size, jump table size,
           its offset from A5 (32), then 8-byte entries. One entry, in
           the unloaded form: routine offset 0, MOVE.W #1,-(SP), _LoadSeg.
  CODE 1   a 4-byte header (first jump table entry 0, 1 entry), then the
           whole program: code, read-only data, data, zeroed bss, the
           global offset table, __reloc_base and __reloc_table.

The first object must define _start at its very beginning (sdk68k/crt0.c):
the jump table entry points there. Absolute addresses in the program
(R_68K_32, the GOT) are written as offsets from _start and listed in
__reloc_table, which _start applies to itself (see crt0.c).

Relocations handled: R_68K_32, PC32/16/8, PLT32/16/8 (no PLT: calls go
straight to the routine) and GOTPCREL32/16/8. A PC-relative reference to
writable data is refused (see tools/m68kfix.py).
"""
import os
import runpy
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import macfile  # noqa: E402
import mkrom  # noqa: E402
import rsrc  # noqa: E402

HAS_BUNDLE = 0x2000
R_32, R_16, R_8, R_PC32, R_PC16, R_PC8 = 1, 2, 3, 4, 5, 6
R_GOTPCREL = {7: 4, 8: 2, 9: 1}
R_PLT = {13: 4, 14: 2, 15: 1}
SHN_UNDEF, SHN_ABS, SHN_COMMON = 0, 0xFFF1, 0xFFF2


def fail(msg):
    sys.exit("link68k: " + msg)


class Obj:
    def __init__(self, path):
        self.path = path
        d = open(path, "rb").read()
        if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 2:
            fail("%s is not a 32-bit big-endian ELF file" % path)
        (etype, machine) = struct.unpack(">HH", d[16:20])
        if etype != 1 or machine != 4:
            fail("%s is not a 68k relocatable object" % path)
        shoff, = struct.unpack(">I", d[32:36])
        shentsize, shnum, shstrndx = struct.unpack(">HHH", d[46:52])
        self.sh = []
        for i in range(shnum):
            name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack(
                ">IIIIIIIIII", d[shoff + i * shentsize: shoff + i * shentsize + 40])
            self.sh.append(dict(name=name, type=typ, flags=flags, off=off, size=size, link=link,
                                info=info, align=max(align, 1), data=d[off:off + size] if typ != 8 else b""))
        strtab = self.sh[shstrndx]["data"]
        for s in self.sh:
            s["name"] = strtab[s["name"]:strtab.index(b"\0", s["name"])].decode()
        self.syms = []
        for s in self.sh:
            if s["type"] == 2:                               # SHT_SYMTAB
                names = self.sh[s["link"]]["data"]
                for k in range(0, s["size"], 16):
                    nm, value, size, info, other, shndx = struct.unpack(">IIIBBH", s["data"][k:k + 16])
                    self.syms.append(dict(name=names[nm:names.index(b"\0", nm)].decode(), value=value,
                                          size=size, bind=info >> 4, type=info & 15, shndx=shndx))


def kind(sec):
    if not sec["flags"] & 2:                                 # SHF_ALLOC
        return None
    if sec["type"] == 8:                                     # SHT_NOBITS
        return "bss"
    if sec["flags"] & 4:                                     # SHF_EXECINSTR
        return "text"
    if sec["flags"] & 1:                                     # SHF_WRITE
        return "data"
    return "rodata"


def link(objs):
    image = bytearray()
    base = {}                                                # (obj index, section index) -> offset
    writable = []                                            # [start, end) of data and bss

    def place(oi, si, sec):
        a = max(sec["align"], 2)
        while len(image) % a:
            image.append(0)
        base[(oi, si)] = len(image)
        image.extend(sec["data"] if sec["type"] != 8 else bytes(sec["size"]))

    # _start first
    start = None
    for oi, o in enumerate(objs):
        for s in o.syms:
            if s["name"] == "_start" and s["shndx"] not in (SHN_UNDEF, SHN_ABS, SHN_COMMON):
                start = (oi, s["shndx"], s["value"])
    if not start or start[2] != 0:
        fail("_start must begin a section of the first object (sdk68k/crt0.c)")
    place(start[0], start[1], objs[start[0]].sh[start[1]])
    for k in ("text", "rodata", "data", "bss"):
        if k == "data":
            data_start = len(image)
        for oi, o in enumerate(objs):
            for si, sec in enumerate(o.sh):
                if kind(sec) == k and (oi, si) not in base:
                    place(oi, si, sec)
    # global symbols; COMMON ones get room in bss
    glob = {}
    for oi, o in enumerate(objs):
        for s in o.syms:
            if s["bind"] in (1, 2) and s["shndx"] != SHN_UNDEF:   # GLOBAL, WEAK
                if s["shndx"] == SHN_COMMON:
                    if s["name"] in glob:
                        continue
                    a = max(s["value"], 2)
                    while len(image) % a:
                        image.append(0)
                    glob[s["name"]] = len(image)
                    image.extend(bytes(s["size"]))
                    continue
                v = s["value"] if s["shndx"] == SHN_ABS else base[(oi, s["shndx"])] + s["value"]
                if s["name"] in glob and s["bind"] == 1:
                    fail("%s is defined twice" % s["name"])
                glob.setdefault(s["name"], v)
    writable.append((data_start, len(image)))

    def value(oi, sym):
        s = objs[oi].syms[sym]
        if s["shndx"] == SHN_UNDEF:
            if s["name"] in ("__reloc_base", "__reloc_table"):
                return ("late", s["name"])
            if s["name"] not in glob:
                fail("%s: undefined: %s" % (objs[oi].path, s["name"]))
            return glob[s["name"]]
        if s["shndx"] == SHN_ABS:
            return ("abs", s["value"])
        if s["shndx"] == SHN_COMMON:
            return glob[s["name"]]
        return base[(oi, s["shndx"])] + s["value"]

    # the GOT: one entry per symbol a GOTPCREL relocation names
    relocs = []
    for oi, o in enumerate(objs):
        for sec in o.sh:
            if sec["type"] == 4 and (oi, sec["info"]) in base:       # SHT_RELA
                for k in range(0, sec["size"], 12):
                    off, info, add = struct.unpack(">IIi", sec["data"][k:k + 12])
                    relocs.append((oi, sec["info"], off, info >> 8, info & 0xff, add))
    while len(image) % 4:
        image.append(0)
    got = {}
    for oi, si, off, sym, typ, add in relocs:
        if typ in R_GOTPCREL:
            key = (oi, sym) if objs[oi].syms[sym]["bind"] == 0 else objs[oi].syms[sym]["name"]
            if key not in got:
                got[key] = (len(image), value(oi, sym))
                image.extend(bytes(4))
    absolute = []
    for slot, v in got.values():
        if isinstance(v, tuple):
            if v[0] == "abs":
                struct.pack_into(">I", image, slot, v[1] & 0xffffffff)
                continue
            fail("the GOT cannot hold %s" % v[1])
        struct.pack_into(">I", image, slot, v)
        absolute.append(slot)
    reloc_base = len(image)
    image.extend(bytes(4))
    late = {"__reloc_base": reloc_base}

    def put(where, width, v, signed, what):
        lo, hi = (-(1 << (8 * width - 1)), (1 << (8 * width - 1)) - 1) if signed else (0, (1 << 8 * width) - 1)
        if width < 4 and not lo <= v <= hi:
            fail("%s does not fit in %d bits (the program is too large for 16-bit PC-relative "
                 "addressing, or the reference is out of range)" % (what, 8 * width))
        struct.pack_into({1: ">B", 2: ">H", 4: ">I"}[width], image, where, v & ((1 << 8 * width) - 1))

    deferred = []
    for oi, si, off, sym, typ, add in relocs:
        p = base[(oi, si)] + off
        sy = objs[oi].syms[sym]
        name = sy["name"] or (objs[oi].sh[sy["shndx"]]["name"] if sy["shndx"] < len(objs[oi].sh) else "?")
        what = "%s: a reference to %s" % (objs[oi].path, name)
        if typ in R_GOTPCREL:
            key = (oi, sym) if objs[oi].syms[sym]["bind"] == 0 else objs[oi].syms[sym]["name"]
            put(p, R_GOTPCREL[typ], got[key][0] + add - p, True, what)
            continue
        v = value(oi, sym)
        if isinstance(v, tuple) and v[0] == "late":
            deferred.append((p, typ, v[1], add, what))
            continue
        if typ in (R_PC32, R_PC16, R_PC8) or typ in R_PLT:
            if isinstance(v, tuple):
                fail("%s: PC-relative to an absolute symbol" % what)
            if typ in (R_PC32, R_PC16, R_PC8) and any(a <= v < b for a, b in writable) \
                    and not name.startswith("__reloc"):
                fail("%s: a PC-relative reference to writable data (tools/m68kfix.py should have "
                     "prevented it; clang would have stored through it, which the 68k cannot)" % what)
            width = {R_PC32: 4, R_PC16: 2, R_PC8: 1}.get(typ) or R_PLT[typ]
            put(p, width, v + add - p, True, what)
        elif typ == R_32:
            if isinstance(v, tuple):
                put(p, 4, v[1] + add, False, what)
            else:
                put(p, 4, v + add, False, what)
                absolute.append(p)
        elif typ in (R_16, R_8) and isinstance(v, tuple):
            put(p, 2 if typ == R_16 else 1, v[1] + add, True, what)
        else:
            fail("%s: relocation type %d is not supported" % (what, typ))
    while len(image) % 2:
        image.append(0)
    late["__reloc_table"] = len(image)
    for p, typ, nm, add, what in deferred:
        if typ in (R_PC32, R_PC16, R_PC8) or typ in R_PLT:
            width = {R_PC32: 4, R_PC16: 2, R_PC8: 1}.get(typ) or R_PLT[typ]
            put(p, width, late[nm] + add - p, True, what)
        else:
            fail("%s: %s must be reached PC-relative" % (what, nm))
    image.extend(struct.pack(">I", len(absolute)))
    for p in sorted(absolute):
        image.extend(struct.pack(">I", p))
    return bytes(image), len(absolute), len(got)


def code_resources(program):
    jt = struct.pack(">HHHH", 0, 0x3F3C, 1, 0xA9F0)         # unloaded: offset 0, MOVE.W #1,-(SP), _LoadSeg
    code0 = struct.pack(">IIII", 32 + len(jt), 0, len(jt), 32) + jt
    code1 = struct.pack(">HH", 0, 1) + program
    return code0, code1


def main(argv):
    if len(argv) < 4:
        sys.exit(__doc__)
    out, script = argv[1], argv[2]
    objs = [Obj(p) for p in argv[3:]]
    program, nrel, ngot = link(objs)
    code0, code1 = code_resources(program)
    spec = runpy.run_path(script, init_globals={})
    rf = rsrc.ResourceFork()
    rf.add(b"CODE", 0, code0)
    rf.add(b"CODE", 1, code1)
    spec["resources"](rf, mkrom)
    open(out, "wb").close()
    d, name = os.path.split(out)
    with open(os.path.join(d, "._" + name), "wb") as f:
        f.write(macfile.appledouble(spec["TYPE"], spec["CREATOR"], rf.to_bytes(), flags=HAS_BUNDLE))
    print("link68k: %s: CODE 1 is %d bytes (%d absolute addresses, %d GOT entries), %d resources"
          % (out, len(code1), nrel, ngot, len(rf.resources)))


if __name__ == "__main__":
    main(sys.argv)
