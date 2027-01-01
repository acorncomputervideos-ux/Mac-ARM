#!/usr/bin/env python3
"""Build SD card test images for Ninefold (pure Python, no root, no mtools).

    mksdimg.py out.img [--scheme mbr|gpt|apm] [--size-mb 64] [--label NINEBOOT]
                       [--sample] [--add SRC[=DEST]]...

--add copies a host file or folder (recursively) into the FAT32 volume,
at DEST if given (e.g. --add build/kernel8.img=kernel8.img). --sample adds
the demo content: ninefold/settings.txt, ninefold/allow-writes (lets the
kernel write to this volume), ninefold/desktop.bmp, the desktop pictures
from art/wallpapers in "ninefold/Desktop Pictures", the sample music
from art/music in "Music", README.TXT and a
folder with long file names, and "Mac Files": an application with an
AppleDouble resource fork and a MacBinary document (tools/macfile.py),
and "Mac Disk.img", a small HFS Plus image (tools/mkhfsplus.py).
Long names are written as VFAT LFN entries.

mbr (default): 1 FAT32 "NINEBOOT" | 2 type 0xDA scratch (write-tested by the
               kernel) | 3 type 0xAF with an HFS header named "Macintosh HD"
gpt:           1 Basic data FAT32 | 2 Apple HFS+ (header only)
apm:           Apple Partition Map, as on a classic Mac OS disk:
               1 Apple_partition_map | 2 Apple_HFS "Macintosh HD" (MDB only)
               | 3 Apple_Free

The HFS/HFS+ partitions contain only the volume header needed to test
partition and name detection - they are not complete file systems yet.
QEMU's SD card emulation requires the image size to be a power of two.
"""
import argparse, os, struct, uuid, zlib

SECTOR = 512

class SparseImage:
    """Writes straight into a sparse file, so multi-GB images cost nothing."""
    def __init__(self, path, total_sectors):
        self.f = open(path, "wb")
        self.f.truncate(total_sectors * SECTOR)
    def write(self, offset, data):
        self.f.seek(offset)
        self.f.write(data)
    def close(self):
        self.f.close()

def put(img, lba, data):
    img.write(lba * SECTOR, bytes(data))

def fat32_format(img, first, count, label, tree=None, room=0):
    """room: sectors the volume may grow to later (src/kernel/cardgrow.c); its FATs are
    made long enough for them now, and sector 8 says that it may."""
    rsvd, nfats = 32, 2
    spc = 1 if count < 532480 else 8 if count < 16777216 else 16 if count < 33554432 else 32
    fatsz = -(-(count - rsvd) // ((256 * spc + nfats) // 2))
    if room:
        spc = 8
        fatsz = -(-(room // spc + 2) // 1024) * 8
        note = bytearray(SECTOR)
        note[:16] = b"NINEFOLD GROWS\0\0"
        put(img, first + 8, note)
    clusters = (count - rsvd - nfats * fatsz) // spc
    assert clusters >= 65525, "partition too small for FAT32"
    lab = label.upper().encode("ascii")[:11].ljust(11, b" ")
    bs = bytearray(SECTOR)
    bs[0:3] = b"\xEB\x58\x90"
    bs[3:11] = b"NINEFOLD"
    struct.pack_into("<HBHBHHBHHHII", bs, 11, SECTOR, spc, rsvd, nfats, 0, 0, 0xF8, 0, 63, 255, first, count)
    struct.pack_into("<IHHIHH", bs, 36, fatsz, 0, 0, 2, 1, 6)
    struct.pack_into("<BBBI", bs, 64, 0x80, 0, 0x29, 0x1234ABCD)
    bs[71:82] = lab
    bs[82:90] = b"FAT32   "
    bs[510:512] = b"\x55\xAA"
    w = Fat32Writer(img, first, spc, rsvd + nfats * fatsz, clusters)
    w.write_tree(tree or {}, lab)
    fsinfo = bytearray(SECTOR)
    struct.pack_into("<I", fsinfo, 0, 0x41615252)
    struct.pack_into("<III", fsinfo, 484, 0x61417272, clusters - (w.next - 2), w.next)
    struct.pack_into("<I", fsinfo, 508, 0xAA550000)
    for base in (0, 6):                               # primary + backup
        put(img, first + base, bs)
        put(img, first + base + 1, fsinfo)
    fat = bytearray(w.next * 4)
    struct.pack_into("<II", fat, 0, 0x0FFFFFF8, 0x0FFFFFFF)
    for c, v in w.fat.items():
        struct.pack_into("<I", fat, c * 4, v)
    for f in range(nfats):
        put(img, first + rsvd + f * fatsz, fat)

# ---- Populating the volume ----------------------------------------------
# A tree is a dict: name -> bytes (file) or dict (folder). Files and
# folders are laid out contiguously from cluster 2 (the root) upwards.

SFN_OK = set(b"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789$%'-_@~`!(){}^#&")
DOS_DATE, DOS_TIME = (2026 - 1980) << 9 | 1 << 5 | 1, 9 << 11   # 2026-01-01 09:00

def lfn_checksum(sn):
    s = 0
    for c in sn:
        s = (((s & 1) << 7) + (s >> 1) + c) & 0xFF
    return s

def short_name(name, taken):
    """8.3 name for `name`, plus whether long-name entries are needed."""
    base, dot, ext = name.rpartition(".")
    if not dot or not base:
        base, ext = name, ""
    def clean(part, n):
        out, exact = bytearray(), True
        for ch in part:
            if ch in " .":
                exact = False
                continue
            b = ch.upper().encode("ascii", "replace")[:1]
            if ch != ch.upper() or b[0] not in SFN_OK:
                exact = False
                if b[0] not in SFN_OK:
                    b = b"_"
            out += b
        return out, exact and len(out) <= n
    b, e1 = clean(base, 8)
    e, e2 = clean(ext, 3)
    b = b or bytearray(b"_")
    sn = bytes(b[:8].ljust(8) + e[:3].ljust(3))
    if e1 and e2 and sn not in taken:
        return sn, False
    for n in range(1, 1000000):
        tail = b"~%d" % n
        cand = bytes(b[:8 - len(tail)] + tail).ljust(8) + bytes(e[:3]).ljust(3)
        if cand not in taken:
            return cand, True
    raise ValueError("too many similar names")

def dir_entry(sn, attr, clus, size):
    e = bytearray(32)
    e[0:11] = sn
    e[11] = attr
    struct.pack_into("<HHHHHHHI", e, 14, DOS_TIME, DOS_DATE, DOS_DATE, clus >> 16,
                     DOS_TIME, DOS_DATE, clus & 0xFFFF, size)
    return e

def lfn_entries(name, sn):
    u = name.encode("utf-16-le")
    chars = [u[i:i + 2] for i in range(0, len(u), 2)]
    assert len(chars) <= 255, "name too long: " + name
    chars.append(b"\0\0")
    while len(chars) % 13:
        chars.append(b"\xff\xff")
    n, chk, out = len(chars) // 13, lfn_checksum(sn), []
    for ordn in range(n, 0, -1):
        e = bytearray(32)
        part = chars[(ordn - 1) * 13: ordn * 13]
        e[0] = ordn | (0x40 if ordn == n else 0)
        e[1:11] = b"".join(part[0:5])
        e[11], e[13] = 0x0F, chk
        e[14:26] = b"".join(part[5:11])
        e[28:32] = b"".join(part[11:13])
        out.append(e)
    return out

class Fat32Writer:
    def __init__(self, img, first, spc, data_off, clusters):
        self.img, self.first, self.spc = img, first, spc
        self.data_lba = first + data_off
        self.cbytes = spc * SECTOR
        self.limit = clusters + 2
        self.next = 2
        self.fat = {}

    def alloc(self, nbytes):
        n = max(1, -(-nbytes // self.cbytes))
        c = self.next
        if c + n > self.limit:
            raise SystemExit("volume full")
        for i in range(n):
            self.fat[c + i] = c + i + 1 if i < n - 1 else 0x0FFFFFFF
        self.next += n
        return c

    def put_data(self, clus, data):
        put(self.img, self.data_lba + (clus - 2) * self.spc, data)

    def write_tree(self, tree, label):
        root = self.alloc(self.dir_bytes(tree, True))
        self.write_dir(tree, root, 0, label)

    @staticmethod
    def dir_bytes(tree, is_root):
        n = 1 if is_root else 2
        for name in tree:
            n += 1 + (len(name.encode("utf-16-le")) // 2 + 1 + 12) // 13
        return (n + 1) * 32

    def write_dir(self, tree, me, parent, label=None):
        ents, taken = bytearray(), set()
        if label is not None:
            ents += dir_entry(label, 0x08, 0, 0)
        else:
            ents += dir_entry(b".          ", 0x10, me, 0)
            ents += dir_entry(b"..         ", 0x10, parent, 0)
        subdirs = []
        for name, node in sorted(tree.items(), key=lambda kv: kv[0].lower()):
            sn, need_lfn = short_name(name, taken)
            taken.add(sn)
            if need_lfn:
                for e in lfn_entries(name, sn):
                    ents += e
            if isinstance(node, dict):
                c = self.alloc(self.dir_bytes(node, False))
                ents += dir_entry(sn, 0x10, c, 0)
                subdirs.append((node, c))
            else:
                c = self.alloc(len(node)) if node else 0
                if node:
                    self.put_data(c, node)
                ents += dir_entry(sn, 0x20, c, len(node))
        self.put_data(me, ents)
        for node, c in subdirs:
            self.write_dir(node, c, 0 if label is not None else me)

def tree_add(tree, dest, node):
    parts = [p for p in dest.split("/") if p]
    for p in parts[:-1]:
        tree = tree.setdefault(p, {})
    tree[parts[-1]] = node

def host_tree(path):
    if os.path.isdir(path):
        return {n: host_tree(os.path.join(path, n)) for n in os.listdir(path) if not n.startswith(".")}
    with open(path, "rb") as f:
        return f.read()

def sample_picture(w=128, h=128):
    """An original, tileable desktop picture: soft diagonal ripples in the
    desktop's periwinkle. 24-bit BMP, bottom-up rows."""
    import math
    rows = []
    for y in range(h - 1, -1, -1):
        row = bytearray()
        for x in range(w):
            t = (math.sin(2 * math.pi * (x + y) / w) + math.sin(2 * math.pi * (x - 2 * y) / h)) / 2
            k = 0.5 + 0.5 * t
            r, g, b = int(84 + 30 * k), int(94 + 30 * k), int(160 + 40 * k)
            row += bytes((b, g, r))
        row += b"\0" * (-len(row) % 4)
        rows.append(bytes(row))
    pix = b"".join(rows)
    hdr = struct.pack("<2sIHHI", b"BM", 54 + len(pix), 0, 0, 54)
    dib = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(pix), 2835, 2835, 0, 0)
    return hdr + dib + pix

SAMPLE_SETTINGS = b"""# Ninefold settings. Edit on any computer; lines are key = value.
# Colours are RRGGBB hex. Picture modes: fill, tile, center, none.
# The Appearance control panel's themes each have a picture in
# "ninefold/Desktop Pictures"; ninefold/desktop.bmp is a small tile.
appearance.theme = Platinum
desktop.color = 6670b4
desktop.picture = ninefold/Desktop Pictures/Ninefold.jpg
desktop.picture.mode = fill
"""

SAMPLE_README = b"""Welcome to Ninefold.

This is a FAT32 volume read (and, because ninefold/allow-writes exists,
written) by the Ninefold kernel. Open folders in the window; open a .txt
file to read it. Delete ninefold/allow-writes to make the volume
read-only to Ninefold again.
"""

def pstr(t):
    b = t.encode("mac_roman")
    return bytes([len(b)]) + b


def sample_mac_files():
    """Mac files as macOS leaves them on a FAT card: an application whose
    resource fork is in an AppleDouble "._" file, one of its documents,
    a file with a custom icon, and a MacBinary document."""
    import icons, macfile, rsrc
    app = rsrc.ResourceFork()
    app.add(b"STR ", 128, pstr("Hello from a resource fork on FAT32."))
    app.add(b"STR#", 128, struct.pack(">H", 2) + pstr("AppleDouble keeps it in \"._Sample App\".") +
            pstr("Ninefold reads it; it cannot run applications yet."))
    app.add(b"vers", 1, bytes([0x01, 0x00, 0x80, 0x00, 0, 0]) + pstr("1.0") + pstr("1.0, an original sample"))
    # The Finder's bundle: owner 'NFSA'; FREF 128 (APPL) and 129 (NFSD)
    # use icon families 128 and 129.
    app.add(b"BNDL", 128, struct.pack(">4shh", b"NFSA", 0, 1) +
            struct.pack(">4sh4h", b"ICN#", 1, 0, 128, 1, 129) +
            struct.pack(">4sh4h", b"FREF", 1, 0, 128, 1, 129))
    app.add(b"FREF", 128, b"APPL" + struct.pack(">h", 0) + b"\0")
    app.add(b"FREF", 129, b"NFSD" + struct.pack(">h", 1) + b"\0")
    app.add(b"NFSA", 0, pstr("Ninefold sample application"))
    icons.add_family(app, 128, icons.sample_app())
    icons.add_family(app, 129, icons.sample_doc())
    custom = rsrc.ResourceFork()
    icons.add_family(custom, -16455, icons.custom_icon())
    note = rsrc.ResourceFork()
    note.add(b"STR ", 128, pstr("A resource inside a MacBinary file."))
    text = ("This document came to the card as MacBinary: one file holding the\r"
            "Mac file's name, type (TEXT), creator, data fork and resource fork.\r"
            "Ninefold unpacks it: the viewer shows the data fork, with Mac line\r"
            "endings (CR).\r").encode("mac_roman")
    return {
        "Sample App": b"",
        "._Sample App": macfile.appledouble(b"APPL", b"NFSA", app.to_bytes(), loc=(100, 300)),   # its place: v, h
        "Sample Document": b"A document of Sample App.\n",
        "._Sample Document": macfile.appledouble(b"NFSD", b"NFSA", b""),
        "Custom Icon": b"This file has its own icon.\n",
        "._Custom Icon": macfile.appledouble(b"TEXT", b"ttxt", custom.to_bytes(), flags=0x0400),
        "Mac Note.bin": macfile.macbinary(b"Mac Note", b"TEXT", b"ttxt", text, note.to_bytes()),
    }


def sample_mac_documents():
    import macfile
    return {
        "Recipe": b"Bread: flour, water, salt, yeast.\n",
        "._Recipe": macfile.appledouble(b"NFSD", b"NFSA", b""),
        "Shopping List": b"Flour\nSalt\n",
        "._Shopping List": macfile.appledouble(b"NFSD", b"NFSA", b""),
        "Unknown Document": b"Its application is not on the card.\n",
        "._Unknown Document": macfile.appledouble(b"WDOC", b"NONE", b""),
        # Courier's (Retro68 sample): opened while it runs, it is sent
        # Open Documents as an Apple event.
        "Letter for Courier": b"Delivered by an Apple event.\n",
        "._Letter for Courier": macfile.appledouble(b"TEXT", b"NfCo", b""),
    }


def sample_boxes():
    import macfile, shoeboxes
    out = {}
    for name, data in shoeboxes.boxes().items():
        out[name] = data
        out["._" + name] = macfile.appledouble(b"NfSB", b"NfSb", b"")
    return out


def sample_papers():
    import macfile, papers
    out = {}
    for name, data in papers.papers().items():
        out[name] = data
        out["._" + name] = macfile.appledouble(b"RTF ", b"NfFc", b"")
    import proofs
    for name, data in proofs.proofs().items():
        out[name] = data
        out["._" + name] = macfile.appledouble(b"PDF ", b"NfGy", b"")
    return out


def sample_sheets():
    import macfile, sheets
    out = {}
    for name, data in sheets.sheets().items():
        out[name] = data
        if not name.endswith(".csv"):
            out["._" + name] = macfile.appledouble(b"NfLD", b"NfLg", b"")
    return out


def sample_mac_disk():
    """A small HFS Plus disk image (original contents) to open, and to copy
    from onto the card by dragging items to the card's desktop icon."""
    import mkhfsplus, rsrc, tempfile
    E = mkhfsplus.Entry
    notes = rsrc.ResourceFork()
    notes.add(b"STR ", 128, pstr("A resource that travels with the file."))
    entries = [
        E("Read Me", b"This is a Mac disk image: HFS Plus, read-only in Ninefold.\r"
                     b"Drag an item onto the card's icon on the desktop to copy it.\r",
          ftype=b"TEXT", creator=b"ttxt", loc=(20, 120)),
        E("Goodies", folder=True),
        E("Goodies/Postcard", b"Greetings from an HFS Plus volume.\n", ftype=b"NFSD", creator=b"NFSA"),
        E("Goodies/Notes", b"Copied files keep their type, creator and resource fork.\n",
          rsrc=notes.to_bytes(), ftype=b"TEXT", creator=b"ttxt"),
    ]
    with tempfile.TemporaryDirectory() as d:
        path = d + "/disk.img"
        mkhfsplus.build(path, "Sample Disk", entries, size_mb=2)
        return open(path, "rb").read()


WALLPAPERS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "wallpapers")


MUSIC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "music")


def sample_music():
    """The sample music (art/music/*.mp3, made by tools/ninefoldmusic.py),
    which Jukebox finds in the card's Music folder."""
    return {f: open(os.path.join(MUSIC, f), "rb").read()
            for f in sorted(os.listdir(MUSIC)) if f.endswith(".mp3")}


def sample_tunes():
    """Tunes for Oompah (art/tunes/*.oom, made by tools/tunes.py)."""
    where = os.path.join(os.path.dirname(MUSIC), "tunes")
    return {f: open(os.path.join(where, f), "rb").read() for f in sorted(os.listdir(where)) if f.endswith(".oom")}


def sample_towns():
    """A town for Nimby (art/towns/*.nim, made by tests/host/test_nimby.c)."""
    where = os.path.join(os.path.dirname(MUSIC), "towns")
    return {f: open(os.path.join(where, f), "rb").read() for f in sorted(os.listdir(where)) if f.endswith(".nim")}


def desktop_pictures():
    """The desktop pictures (art/wallpapers/*.jpg, 1280x1024 JPEGs)."""
    return {f: open(os.path.join(WALLPAPERS, f), "rb").read()
            for f in sorted(os.listdir(WALLPAPERS)) if f.endswith(".jpg")}


SAMPLE_PAGE = """<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>A Sample Page</title></head>
<body>
<h1>A sample page</h1>
<p>This page is a file on the card. Ninefold Navigator shows <b>bold</b>,
<i>italic</i>, <u>underlined</u> and <tt>typewriter</tt> text, and
characters such as caf\u00e9, na\u00efve, \u00a9 and &euro;.</p>
<h2>A list and a table</h2>
<ol><li>First</li><li>Second, with a <a href="Second%20Page.html">link to
another page</a></li><li>Third</li></ol>
<table border="1" cellpadding="4"><tr bgcolor="#204060"><th>Planet</th><th>Moons</th></tr>
<tr><td>Earth</td><td align="right">1</td></tr><tr bgcolor="#f0e8d8"><td>Mars</td><td align="right">2</td></tr></table>
<h2>Pictures and colours</h2>
<table width="100%"><tr><td width="340"><img src="Hills.jpg" alt="Hills at dusk" width="320"></td>
<td valign="top"><p>A picture beside its words. Hold <b>Control</b> and click it to see what can be done with it.</p>
<p style="background: #ffeecc; color: #804000">A paragraph in its own colours.</p></td></tr></table>
<h2>Preformatted</h2>
<pre>
  10 PRINT "HELLO"
  20 GOTO 10
</pre>
<blockquote>A quotation, indented from both sides.</blockquote>
<p><a href="#end">Jump to the end</a></p>
<hr>
<p id="end">The end.</p>
</body></html>
""".encode("utf-8")

SAMPLE_PAGE2 = b"""<html><head><title>Second Page</title></head><body>
<h2>The second page</h2>
<p>You followed a link between two files. Use <b>Back</b> to return.
The list below is long, to try the scroll bar, Page Up, Page Down, Home
and End.</p>
<ol>
""" + b"".join(b"<li>Line %d of a long list</li>\n" % i for i in range(1, 81)) + b"""</ol>
<p><a href="Sample%20Page.html#end">Back to the end of the sample page</a></p>
</body></html>
"""


def sample_tree():
    return {
        "Mac Disk.img": sample_mac_disk(),
        "Mac Files": sample_mac_files(),
        # Documents away from their application: the desktop database finds
        # Sample App in "Mac Files" and gives them its document icon.
        "Mac Documents": sample_mac_documents(),
        "README.TXT": SAMPLE_README,
        "ninefold": {
            "settings.txt": SAMPLE_SETTINGS,
            "allow-writes": b"Ninefold may write to this volume.\n",
            "desktop.bmp": sample_picture(),
            "Desktop Pictures": desktop_pictures(),
        },
        "Music": sample_music(),
        "Tunes": sample_tunes(),
        "Towns": sample_towns(),
        # local pages for Navigator (opened from the Finder, or with
        # File > Open File...); the first links to the second
        "Web Pages": {
            "Sample Page.html": SAMPLE_PAGE,
            "Second Page.html": SAMPLE_PAGE2,
            "Hills.jpg": desktop_pictures()["Coastal Dusk.jpg"],
        },
        # boxes of cards for Shoebox
        "Boxes": sample_boxes(),
        "Papers": sample_papers(),
        "Sheets": sample_sheets(),
        "Documents with a long name": {
            "Read me first.txt": b"Long file names work in both directions.\n",
            "A rather long file name, to test LFN chains.txt": b"x" * 5000,
            "Empty folder": {},
        },
    }

CARD_README = b"""Welcome to Ninefold

This is your start-up disk. What is on it:

  Applications   the programs. Double-click one to open it.
  Documents      things to open in them: letters, sheets, towns, tunes,
                 boxes of cards and web pages.
  Music          some music for Jukebox. Put your own MP3 files here.
  Mac Samples    small Macintosh files and a Macintosh disk image, to try
                 what Ninefold does with them.
  ninefold       Ninefold's own settings, pictures and logs.

Help > Ninefold Help says how to get about. If something goes wrong, the
file log.txt in the ninefold folder says what happened.

To keep Ninefold from changing anything on this disk, take the file
allow-writes out of the ninefold folder.
"""


def card_tree():
    """The sample files as they are given out: few things at the top."""
    t = sample_tree()
    del t["README.TXT"], t["Documents with a long name"]
    t["Read Me.txt"] = CARD_README
    t["Documents"] = {k: t.pop(k) for k in ("Boxes", "Papers", "Sheets", "Towns", "Tunes", "Web Pages")}
    t["Mac Samples"] = {k: t.pop(k) for k in ("Mac Disk.img", "Mac Documents", "Mac Files")}
    return t


def build_card(img, total, label, tree, room):
    """The card that is given out: its FAT32 volume comes last, and takes up
    the rest of the card when Ninefold first starts from it."""
    scr_first, scr_count = 2048, 16384
    fat_first = scr_first + scr_count
    mbr = bytearray(SECTOR)
    mbr[446:446 + 32] = (mbr_entry(0x80, 0x0C, fat_first, total - fat_first) + mbr_entry(0, 0xDA, scr_first, scr_count))
    mbr[510:512] = b"\x55\xAA"
    put(img, 0, mbr)
    fat32_format(img, fat_first, total - fat_first, label, tree, room)

def hfs_header(img, first, name, plus=False):
    b = bytearray(SECTOR)
    if plus:
        struct.pack_into(">HH", b, 0, 0x482B, 4)      # 'H+' version 4
    else:
        struct.pack_into(">H", b, 0, 0x4244)          # 'BD'
        n = name.encode("mac_roman")[:27]
        b[36] = len(n)
        b[37:37 + len(n)] = n
    put(img, first + 2, b)                            # byte offset 1024

def mbr_entry(boot, ptype, first, count):
    return struct.pack("<B3sB3sII", boot, b"\xFE\xFF\xFF", ptype, b"\xFE\xFF\xFF", first, count)

def build_mbr(img, total, label, tree=None):
    fat_first, fat_count = 2048, total * 3 // 4 - 2048
    scr_first, scr_count = fat_first + fat_count, 16384      # 8 MB scratch
    hfs_first = scr_first + scr_count
    hfs_count = total - hfs_first
    mbr = bytearray(SECTOR)
    mbr[446:446 + 48] = (mbr_entry(0x80, 0x0C, fat_first, fat_count) +
                         mbr_entry(0, 0xDA, scr_first, scr_count) +
                         mbr_entry(0, 0xAF, hfs_first, hfs_count))
    mbr[510:512] = b"\x55\xAA"
    put(img, 0, mbr)
    fat32_format(img, fat_first, fat_count, label, tree)
    hfs_header(img, hfs_first, "Macintosh HD")

def gpt_entry(type_guid, first, last, name):
    n = name.encode("utf-16-le")[:72].ljust(72, b"\0")
    return type_guid.bytes_le + uuid.uuid4().bytes_le + struct.pack("<QQQ", first, last, 0) + n

def build_gpt(img, total, label, tree=None):
    basic = uuid.UUID("EBD0A0A2-B9E5-4433-87C0-68B6B72699C7")
    hfsp = uuid.UUID("48465300-0000-11AA-AA11-00306543ECAC")
    fat_first, fat_last = 2048, total * 3 // 4
    hfs_first, hfs_last = fat_last + 1, total - 34
    entries = bytearray(128 * 128)
    entries[0:128] = gpt_entry(basic, fat_first, fat_last, "Ninefold boot")
    entries[128:256] = gpt_entry(hfsp, hfs_first, hfs_last, "Classic")
    ecrc = zlib.crc32(entries)
    def header(cur, backup, ent_lba):
        h = bytearray(92)
        struct.pack_into("<8sIIIIQQQQ16sQIII", h, 0, b"EFI PART", 0x00010000, 92, 0, 0,
                         cur, backup, 34, total - 34, uuid.uuid4().bytes_le, ent_lba, 128, 128, ecrc)
        struct.pack_into("<I", h, 16, zlib.crc32(h))
        return h
    pmbr = bytearray(SECTOR)
    pmbr[446:462] = mbr_entry(0, 0xEE, 1, min(total - 1, 0xFFFFFFFF))
    pmbr[510:512] = b"\x55\xAA"
    put(img, 0, pmbr)
    put(img, 1, header(1, total - 1, 2))
    put(img, 2, entries)
    put(img, total - 33, entries)
    put(img, total - 1, header(total - 1, 1, total - 33))
    fat32_format(img, fat_first, fat_last - fat_first + 1, label, tree)
    hfs_header(img, hfs_first, "", plus=True)

def apm_entry(nmap, first, count, name, ptype):
    b = bytearray(SECTOR)
    struct.pack_into(">HHIII32s32s", b, 0, 0x504D, 0, nmap, first, count,
                     name.encode()[:32], ptype.encode()[:32])
    struct.pack_into(">II", b, 80, 0, count)          # pmLgDataStart, pmDataCnt
    struct.pack_into(">I", b, 88, 0x33)               # pmPartStatus: valid, allocated, R/W
    return b

def build_apm(img, total, label, tree=None):
    ddr = bytearray(SECTOR)
    struct.pack_into(">HHI", ddr, 0, 0x4552, SECTOR, total)   # 'ER'
    put(img, 0, ddr)
    hfs_first, hfs_count = 64, total * 7 // 8 - 64
    free_first = hfs_first + hfs_count
    put(img, 1, apm_entry(3, 1, 63, "Apple", "Apple_partition_map"))
    put(img, 2, apm_entry(3, hfs_first, hfs_count, "Macintosh HD", "Apple_HFS"))
    put(img, 3, apm_entry(3, free_first, total - free_first, "Extra", "Apple_Free"))
    hfs_header(img, hfs_first, "Macintosh HD")

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--scheme", choices=("mbr", "gpt", "apm"), default="mbr")
    ap.add_argument("--size-mb", type=int, default=64)
    ap.add_argument("--label", default="NINEBOOT")
    ap.add_argument("--sample", action="store_true", help="add the demo files")
    ap.add_argument("--card", action="store_true", help="add them as on the card that is given out")
    ap.add_argument("--add", action="append", default=[], metavar="SRC[=DEST]")
    ap.add_argument("--grows-to-gb", type=int, default=0, help="lay the card out so that Ninefold can make it this large")
    a = ap.parse_args()
    tree = card_tree() if a.card else sample_tree() if a.sample else {}
    for spec in a.add:
        src, _, dest = spec.partition("=")
        tree_add(tree, dest or os.path.basename(os.path.normpath(src)), host_tree(src))
    if tree and a.scheme == "apm":
        ap.error("the APM layout has no FAT32 volume to add files to")
    total = a.size_mb * 1024 * 1024 // SECTOR
    img = SparseImage(a.out, total)
    if a.grows_to_gb:
        build_card(img, total, a.label, tree, a.grows_to_gb * 2 * 1000 * 1000 * 1000 // 1024)
    else:
        {"mbr": build_mbr, "gpt": build_gpt, "apm": build_apm}[a.scheme](img, total, a.label, tree)
    img.close()
    print(f"{a.out}: {a.size_mb} MB, {a.scheme.upper()}")

if __name__ == "__main__":
    main()
