#!/usr/bin/env python3
"""Read and write classic Mac resource forks (original code).

Format: "Inside Macintosh: More Macintosh Toolbox", chapter 1.

As a module:
    from rsrc import ResourceFork
    rf = ResourceFork()
    rf.add(b"STR ", 128, b"\\x05Hello", name="greeting", attrs=0)
    open("x.rsrc", "wb").write(rf.to_bytes())
    rf = ResourceFork.parse(open("x.rsrc", "rb").read())

From the command line:
    rsrc.py dump FILE.rsrc          list types, ids, names, sizes, attributes
"""
import struct, sys

# attributes
SYS_HEAP, PURGEABLE, LOCKED, PROTECTED, PRELOAD, CHANGED = 64, 32, 16, 8, 4, 2


class Resource:
    def __init__(self, rtype, rid, data, name=None, attrs=0):
        if isinstance(rtype, str):
            rtype = rtype.encode("mac_roman")
        assert len(rtype) == 4, rtype
        self.type, self.id, self.data, self.name, self.attrs = rtype, rid, bytes(data), name, attrs


class ResourceFork:
    def __init__(self):
        self.resources = []

    def add(self, rtype, rid, data, name=None, attrs=0):
        r = Resource(rtype, rid, data, name, attrs)
        if any(x.type == r.type and x.id == rid for x in self.resources):
            raise ValueError("duplicate resource %r %d" % (r.type, rid))
        self.resources.append(r)
        return r

    def get(self, rtype, rid):
        if isinstance(rtype, str):
            rtype = rtype.encode("mac_roman")
        for r in self.resources:
            if r.type == rtype and r.id == rid:
                return r
        return None

    def to_bytes(self):
        data_off = 256
        data = bytearray()
        offsets = {}
        for r in self.resources:
            offsets[id(r)] = len(data)
            data += struct.pack(">I", len(r.data)) + r.data
            while len(data) % 4:
                data += b"\0"
        types = []
        for r in self.resources:
            if r.type not in types:
                types.append(r.type)
        names = bytearray()
        name_off = {}
        for r in self.resources:
            if r.name is not None:
                n = r.name.encode("mac_roman") if isinstance(r.name, str) else r.name
                name_off[id(r)] = len(names)
                names += bytes([len(n)]) + n
        type_list_off = 28
        type_list = bytearray(struct.pack(">h", len(types) - 1))
        ref_lists = bytearray()
        ref_base = 2 + 8 * len(types)
        for t in types:
            rs = [r for r in self.resources if r.type == t]
            type_list += t + struct.pack(">hH", len(rs) - 1, ref_base + len(ref_lists))
            for r in rs:
                doff = offsets[id(r)]
                ref_lists += struct.pack(">hHI I", r.id, name_off.get(id(r), 0xFFFF),
                                         (r.attrs << 24) | doff, 0)
        map_body = type_list + ref_lists
        name_list_off = type_list_off + len(map_body)
        map_len = name_list_off + len(names)
        map_off = data_off + len(data)
        header = struct.pack(">IIII", data_off, map_off, len(data), map_len)
        rmap = header + struct.pack(">IhHHH", 0, 0, 0, type_list_off, name_list_off) + map_body + names
        assert len(rmap) == map_len
        return header + bytes(256 - 16) + bytes(data) + rmap

    @classmethod
    def parse(cls, b):
        rf = cls()
        data_off, map_off, data_len, map_len = struct.unpack(">IIII", b[:16])
        m = b[map_off:map_off + map_len]
        tl, nl = struct.unpack(">HH", m[24:28])
        ntypes = struct.unpack(">h", m[tl:tl + 2])[0] + 1
        for i in range(ntypes):
            t = m[tl + 2 + 8 * i: tl + 6 + 8 * i]
            n, roff = struct.unpack(">hH", m[tl + 6 + 8 * i: tl + 10 + 8 * i])
            for j in range(n + 1):
                e = tl + roff + 12 * j
                rid, noff, ad = struct.unpack(">hHI", m[e:e + 8])
                doff = data_off + (ad & 0xFFFFFF)
                ln = struct.unpack(">I", b[doff:doff + 4])[0]
                name = None
                if noff != 0xFFFF:
                    s = nl + noff
                    name = m[s + 1:s + 1 + m[s]].decode("mac_roman")
                rf.resources.append(Resource(t, rid, b[doff + 4:doff + 4 + ln], name, ad >> 24))
        return rf


def main(argv):
    if len(argv) != 3 or argv[1] != "dump":
        print(__doc__)
        return 2
    rf = ResourceFork.parse(open(argv[2], "rb").read())
    for r in rf.resources:
        print("%-6s %6d  %7d bytes  attrs 0x%02x  %s" % (
            r.type.decode("mac_roman"), r.id, len(r.data), r.attrs, r.name or ""))
    print("%d resource(s)" % len(rf.resources))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
