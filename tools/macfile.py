#!/usr/bin/env python3
"""Write Mac files for file systems without forks (original code).

  AppleDouble  "._name" beside the data: Finder info and resource fork, in
               the layout macOS uses on FAT (a 3810-byte Finder info entry
               with an empty extended-attributes header), or the plain
               layout older tools use.
  MacBinary    one file: header, data fork, resource fork (II with CRC,
               III with the 'mBIN' signature, or I).

From the published formats: "AppleSingle/AppleDouble Formats for Foreign
Files" (RFC 1740) and the MacBinary I/II/III descriptions.

    macfile.py appledouble FILE TYPE CREATOR [RSRC]   write ._FILE beside FILE
    macfile.py macbinary OUT NAME TYPE CREATOR DATA [RSRC]
"""
import os, struct, sys

AD_MAGIC, AS_MAGIC = 0x00051607, 0x00051600


def crc16_xmodem(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xFFFF
    return crc


def finder_info(ftype, creator, flags=0, loc=(0, 0)):
    """FInfo + FXInfo: 32 bytes. loc: the icon's (v, h) in its window."""
    return struct.pack(">4s4sHhh", ftype, creator, flags, *loc) + bytes(18)


def appledouble(ftype, creator, rsrc=b"", flags=0, macos=True, loc=(0, 0)):
    """The bytes of an AppleDouble header file."""
    fi = finder_info(ftype, creator, flags, loc)
    if macos:
        # macOS: Finder info entry at 50, 3810 bytes long: 32 bytes of Finder
        # info, 2 of padding, then an (empty) extended attributes header.
        attr = bytearray(3810 - 34)
        # magic, debug tag, total size, data start, data length, 3 reserved,
        # flags, number of attributes (none)
        struct.pack_into(">4sIIII3IHH", attr, 0, b"ATTR", 0, 50 + 34 + len(attr), 0, 0, 0, 0, 0, 0, 0)
        fi_entry = fi + bytes(2) + bytes(attr)
        hdr = struct.pack(">II16sH", AD_MAGIC, 0x00020000, b"Mac OS X        ", 2)
        rsrc_off = 26 + 24 + len(fi_entry)
        hdr += struct.pack(">III", 9, 50, len(fi_entry)) + struct.pack(">III", 2, rsrc_off, len(rsrc))
        return hdr + fi_entry + rsrc
    hdr = struct.pack(">II16sH", AD_MAGIC, 0x00020000, bytes(16), 2)
    off = 26 + 24
    hdr += struct.pack(">III", 9, off, 32) + struct.pack(">III", 2, off + 32, len(rsrc))
    return hdr + fi + rsrc


def applesingle(ftype, creator, data, rsrc=b""):
    hdr = struct.pack(">II16sH", AS_MAGIC, 0x00020000, bytes(16), 3)
    off = 26 + 36
    hdr += struct.pack(">III", 9, off, 32)
    hdr += struct.pack(">III", 1, off + 32, len(data))
    hdr += struct.pack(">III", 2, off + 32 + len(data), len(rsrc))
    return hdr + finder_info(ftype, creator) + data + rsrc


def macbinary(name, ftype, creator, data, rsrc=b"", version=2, flags=0, mtime=0, loc=(0, 0)):
    """MacBinary I, II or III. `name` is Mac Roman bytes (1-63)."""
    assert 1 <= len(name) <= 63
    h = bytearray(128)
    h[1] = len(name)
    h[2:2 + len(name)] = name
    h[65:69], h[69:73] = ftype, creator
    h[73] = flags >> 8
    struct.pack_into(">hh", h, 75, *loc)                 # the icon's place in its window
    struct.pack_into(">II", h, 83, len(data), len(rsrc))
    struct.pack_into(">II", h, 91, mtime, mtime)
    if version >= 2:
        h[101] = flags & 0xFF
        if version == 3:
            h[102:106] = b"mBIN"
        h[122], h[123] = (130 if version == 3 else 129), 129
        struct.pack_into(">H", h, 124, crc16_xmodem(bytes(h[:124])))
    pad = lambda b: b + bytes(-len(b) % 128)
    return bytes(h) + pad(data) + pad(rsrc)


def diskcopy42(name, data):
    """A DiskCopy 4.2 image (the published header) of `data` (512-byte blocks)."""
    assert len(data) % 512 == 0 and len(name) <= 63
    csum = 0
    for (w,) in struct.iter_unpack(">H", data):
        csum = (csum + w) & 0xFFFFFFFF
        csum = ((csum >> 1) | (csum << 31)) & 0xFFFFFFFF
    fmt = {409600: (0, 0x12), 819200: (1, 0x22), 737280: (2, 0x22), 1474560: (3, 0x22)}.get(len(data), (3, 0x22))
    h = struct.pack(">B63sIIIIBBH", len(name), name, len(data), 0, csum, 0, fmt[0], fmt[1], 0x0100)
    return h + data


def main(argv):
    if len(argv) >= 4 and argv[0] == "appledouble":
        path, t, c = argv[1], argv[2].encode("mac_roman"), argv[3].encode("mac_roman")
        rsrc = open(argv[4], "rb").read() if len(argv) > 4 else b""
        d, b = os.path.split(path)
        with open(os.path.join(d, "._" + b), "wb") as f:
            f.write(appledouble(t, c, rsrc))
    elif len(argv) >= 6 and argv[0] == "macbinary":
        data = open(argv[5], "rb").read()
        rsrc = open(argv[6], "rb").read() if len(argv) > 6 else b""
        with open(argv[1], "wb") as f:
            f.write(macbinary(argv[2].encode("mac_roman"), argv[3].encode("mac_roman"),
                              argv[4].encode("mac_roman"), data, rsrc))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
