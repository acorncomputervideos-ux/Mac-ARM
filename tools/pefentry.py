#!/usr/bin/env python3
"""Name a PEF container's init and term routines (original code; the
layout is from "Mac OS Runtime Architectures", chapter 8).

    pefentry.py FILE [--init NAME] [--term NAME]

Retro68's MakePEF leaves a fragment's init and term entry points empty.
This points them at exported routines (transition vectors) of the same
fragment, as the Mac OS linkers' -init and -term options did, and
rewrites FILE in place.
"""
import struct
import sys


def main(argv):
    if len(argv) < 3 or len(argv) % 2 == 0:
        sys.exit(__doc__)
    path, opts = argv[0], dict(zip(argv[1::2], argv[2::2]))
    if not set(opts) <= {"--init", "--term"}:
        sys.exit(__doc__)
    d = bytearray(open(path, "rb").read())
    if d[:12] != b"Joy!peffpwpc":
        sys.exit("pefentry: %s is not a PowerPC PEF container" % path)
    nsect, = struct.unpack(">H", d[32:34])
    ld = None
    for i in range(nsect):
        h = 40 + 28 * i
        clen, coff = struct.unpack(">II", d[h + 16:h + 24])
        if d[h + 24] == 4:                                  # the loader section
            ld = coff
    if ld is None:
        sys.exit("pefentry: no loader section")
    stro, hasho, power, nexp = struct.unpack(">IIII", d[ld + 40:ld + 56])
    keys = ld + hasho + 4 * (1 << power)
    table = keys + 4 * nexp
    exports = {}
    for k in range(nexp):
        key, = struct.unpack(">I", d[keys + 4 * k:keys + 4 * k + 4])
        w, val, sect = struct.unpack(">IIh", d[table + 10 * k:table + 10 * k + 10])
        at = ld + stro + (w & 0xffffff)
        exports[d[at:at + (key >> 16)].decode("mac_roman")] = ((w >> 24) & 15, sect, val)
    for opt, slot in (("--init", 8), ("--term", 16)):
        if opt not in opts:
            continue
        name = opts[opt]
        if name not in exports:
            sys.exit("pefentry: %s doesn't export %s" % (path, name))
        cls, sect, val = exports[name]
        if cls != 2 or sect < 0:
            sys.exit("pefentry: %s's %s isn't a routine (a transition vector)" % (path, name))
        struct.pack_into(">iI", d, ld + slot, sect, val)
    open(path, "wb").write(bytes(d))


if __name__ == "__main__":
    main(sys.argv[1:])
