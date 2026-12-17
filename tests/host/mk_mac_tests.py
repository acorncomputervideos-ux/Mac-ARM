#!/usr/bin/env python3
"""Make the FAT32 volume for test_vfs (original code).

    mk_mac_tests.py OUTDIR HFSDIR

OUTDIR/fat.img is a FAT32 volume (mkfs.fat + mcopy) holding Mac files the
way they reach a FAT card:

  Read Me + ._Read Me      AppleDouble, macOS layout (tools/macfile.py)
  Plain App + ._Plain App  AppleDouble, plain layout
  Unar Note + ._Unar Note  AppleDouble written by unar (from a zip with
                           __MACOSX/, as macOS's Archive Utility makes)
  Packed.bin, Three.bin, One.bin   MacBinary II, III, I (tools/macfile.py)
  Classic.bin              MacBinary written by hfsutils (hcopy -m)
  Single.as, Rsrc Only.as  AppleSingle (0.75): both forks; a resource fork only
  Double.as                AppleDouble data in a ".as" file: plain
  Runs.hqx, Classic.hqx    BinHex 4.0 (0.76), written by macutils' binhex
                           (runs of bytes, 0x90s) and by hfsutils (hcopy -b);
                           Mail.hqx (mail headers before it, CRLF lines),
                           Bad Data.hqx (a damaged data fork), Notes.hqx (plain)
  Hidden File + sidecar    Finder flags: invisible
  firmware.bin, Broken (+ a damaged ._Broken), Lonely, ._Orphan: plain
  Folder + ._Folder        a folder with Finder info
  Images/                  HFSPlus.img (raw), Classic.image (DiskCopy 4.2),
                           Partitioned.img (Apple partition map)
  ninefold/allow-writes    so test_vfs can delete
  Desktop/                 applications and documents in different folders,
                           for test_desktopdb (see app_fork below)

macfile.py's output is checked first by other implementations: plain
AppleDouble and MacBinary by genisoimage (which builds an HFS volume from
them) read back by hfsutils, and the macOS layout by unar. Each check
runs only if its tools are installed.
"""
import os, re, shutil, struct, subprocess, sys, tempfile, zipfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import macfile, icons
from rsrc import ResourceFork


def app_fork(owner, types):
    """An application's resource fork: a 'BNDL' (owner `owner`) with one
    'FREF' per (type, colour) and, for each colour that is not None, an
    icon family that is a square of that colour (pure colours, which the
    8-bit table has exactly)."""
    rf = ResourceFork()
    rf.add(owner, 0, b"\0")
    icn = [(k, 128 + k) for k, (_, col) in enumerate(types) if col]
    bndl = owner + struct.pack(">hh", 0, 1)
    bndl += struct.pack(">4sh", b"ICN#", len(icn) - 1) + b"".join(struct.pack(">hh", *p) for p in icn)
    bndl += struct.pack(">4sh", b"FREF", len(types) - 1) + b"".join(struct.pack(">hh", k, 128 + k) for k in range(len(types)))
    rf.add(b"BNDL", 128, bndl)
    for k, (t, col) in enumerate(types):
        rf.add(b"FREF", 128 + k, t + struct.pack(">h", k) + b"\0")
        if col:
            c = icons.Art()
            c.rect(4, 4, 28, 28, tuple(v / 255 for v in col))
            icons.add_family(rf, 128 + k, c)
    return rf.to_bytes()


RED, GREEN, BLUE, YELLOW = (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)


def desktop_files(put, mkdir):
    """Desktop/ for test_desktopdb."""
    def ad(name, ftype, creator, data=b"", rsrc=b""):
        put(name, data)
        d, base = os.path.split(name)
        put(os.path.join(d, "._" + base), macfile.appledouble(ftype, creator, rsrc))
    ad("Desktop/Apps/Deep/Nested/Writer", b"APPL", b"WRTR", b"code",
       app_fork(b"WRTR", [(b"APPL", RED), (b"WDOC", GREEN), (b"WOLD", None)]))
    ad("Desktop/Spare/Writer 2", b"APPL", b"WRTR", b"code",
       app_fork(b"WRTR", [(b"APPL", RED), (b"WDOC", BLUE)]))
    put("Desktop/Painter.bin", macfile.macbinary(b"Painter", b"APPL", b"PNTR", b"code",
                                                 app_fork(b"PNTR", [(b"APPL", YELLOW), (b"WPIC", BLUE)])))
    ad("Desktop/No Bundle App", b"APPL", b"NOBN", b"code", ResourceFork().to_bytes())
    ad("Desktop/Blank Creator App", b"APPL", b"\0\0\0\0", b"code", app_fork(b"BLNK", [(b"BDOC", GREEN)]))
    ad("Desktop/Broken App", b"APPL", b"BRKN", b"code", bytes(range(256)) * 4)
    ad("Desktop/.hidden/Secret App", b"APPL", b"SECR", b"code", app_fork(b"SECR", [(b"SDOC", RED)]))
    deep = "Desktop/Deep/" + "/".join("d%02d" % i for i in range(1, 27))
    ad(deep + "/Too Deep App", b"APPL", b"DEEP", b"code", app_fork(b"DEEP", [(b"DDOC", RED)]))
    ad("Desktop/Documents/Letter", b"WDOC", b"WRTR", b"Dear Sir,\r")
    ad("Desktop/Documents/Old Letter", b"WOLD", b"WRTR", b"old\r")
    ad("Desktop/Documents/Picture", b"WPIC", b"PNTR", b"pixels")
    ad("Desktop/Documents/Orphan", b"ORPH", b"NONE", b"nobody's")
    for i in range(40):
        mkdir("Desktop/Many/f%02d" % i)


def pattern(n, seed):
    return bytes(((i * 7 + i // 251 + seed) & 0xFF) for i in range(n))


def have(*tools):
    return all(shutil.which(t) for t in tools)


def run(*args, **kw):
    return subprocess.run(args, check=True, capture_output=True, **kw).stdout


def parse_macbinary(b):
    d, r = struct.unpack(">II", b[83:91])
    rs = 128 + (d + 127) // 128 * 128
    return b[2:2 + b[1]], b[65:69], b[69:73], b[128:128 + d], b[rs:rs + r]


def check_with_genisoimage(tmp):
    """genisoimage reads our plain AppleDouble and MacBinary; hfsutils reads its HFS volume."""
    if not have("genisoimage", "hmount", "hcopy"):
        print("(genisoimage or hfsutils missing: writer not cross-checked)")
        return
    env = dict(os.environ, HOME=tmp)
    for mode, files, name in [
        ("--osx-double", {"Plain": b"data\n", "._Plain": macfile.appledouble(b"APPL", b"PLAN", pattern(999, 1), macos=False)}, "Plain"),
        ("--macbin", {"Packed.bin": macfile.macbinary(b"Packed", b"PACK", b"MBII", pattern(250, 2), pattern(308, 3))}, "Packed"),
        ("--macbin", {"Three.bin": macfile.macbinary(b"Three", b"THRE", b"MB3!", pattern(300, 4), pattern(20, 5), version=3)}, "Three"),
    ]:
        src = os.path.join(tmp, "g-src")
        shutil.rmtree(src, ignore_errors=True)
        os.makedirs(src)
        for n, b in files.items():
            open(os.path.join(src, n), "wb").write(b)
        iso = os.path.join(tmp, "g.iso")
        run("genisoimage", "-quiet", "-hfs", mode, "-o", iso, src)
        run("hmount", iso, env=env)
        out = os.path.join(tmp, "g.bin")
        run("hcopy", "-m", ":" + name, out, env=env)
        run("humount", env=env)
        got = parse_macbinary(open(out, "rb").read())
        if mode == "--macbin":
            want = parse_macbinary(files[name + ".bin"])
        else:
            want = (b"Plain", b"APPL", b"PLAN", b"data\n", pattern(999, 1))
        if got != want:
            sys.exit("genisoimage/hfsutils read %s differently: %r" % (name, got[:3]))
    print("macfile.py output read back by genisoimage + hfsutils: ok")


def unar_appledouble(tmp):
    """A zip as macOS makes it, checked and unpacked by unar. Returns unar's
    own AppleDouble file for the resource fork, or None."""
    rsrc = pattern(1024, 6)
    ad = macfile.appledouble(b"TEXT", b"ttxt", rsrc)                 # macOS layout
    z = os.path.join(tmp, "mac.zip")
    with zipfile.ZipFile(z, "w") as f:
        f.writestr("Note", b"unar data\n")
        f.writestr("__MACOSX/._Note", ad)
    if not have("lsar", "unar"):
        print("(unar missing: macOS-layout AppleDouble not cross-checked)")
        return None
    listing = run("lsar", "-j", z).decode()
    for want in ('"XADFileType": %d' % struct.unpack(">I", b"TEXT")[0],
                 '"XADFileCreator": %d' % struct.unpack(">I", b"ttxt")[0], '"XADFileSize": 1024'):
        if want not in listing:
            sys.exit("unar reads the macOS AppleDouble layout differently (%s)" % want)
    out = os.path.join(tmp, "unar")
    run("unar", "-q", "-k", "visible", "-o", out, z)
    print("macOS-layout AppleDouble read by unar: ok")
    return open(os.path.join(out, "Note.rsrc"), "rb").read()


RUNS_DATA = b"\x00" * 300 + b"\x90" * 5 + b"A\x90B\x90" + bytes(range(256)) * 3
RUNS_RSRC = b"\xff" * 1000 + b"xyz"


def binhex_files(tmp):
    """BinHex 4.0 files from two other implementations: macutils' binhex
    (from a MacBinary file) and hfsutils' hcopy -b (from an HFS volume).
    macutils' output, with the usual first line, is read back by unar."""
    files = {}
    if have("binhex"):
        mb = os.path.join(tmp, "runs.bin")
        open(mb, "wb").write(macfile.macbinary(b"Runs Test", b"RUNS", b"RNTS", RUNS_DATA, RUNS_RSRC))
        runs = subprocess.run(["binhex", mb], check=True, stdout=subprocess.PIPE).stdout
        files["Runs.hqx"] = runs                # its own first line: "...; you knew that already."
        std = re.sub(rb"^\(This file must be converted[^\n]*", b"(This file must be converted with BinHex 4.0)", runs)
        files["Mail.hqx"] = (b"From: nobody\r\nSubject: a program\r\n\r\n" + std.replace(b"\n", b"\r\n"))
        # damage one character well into the data fork: still a valid character
        bad = bytearray(std)
        at = bad.index(b":") + 400
        while bad[at] in b"\r\n":
            at += 1
        bad[at] = ord("!") if bad[at] != ord("!") else ord("#")
        files["Bad Data.hqx"] = bytes(bad)
        if have("unar"):
            p = os.path.join(tmp, "std.hqx")
            open(p, "wb").write(std)
            o = os.path.join(tmp, "unhqx")
            run("unar", "-q", "-k", "visible", "-o", o, p)
            if open(os.path.join(o, "Runs Test"), "rb").read() != RUNS_DATA:
                sys.exit("unar reads macutils' BinHex differently")
            print("macutils' BinHex read back by unar: ok")
    else:
        print("(macutils missing: no BinHex from binhex)")
    if have("hformat", "hcopy"):
        env = dict(os.environ, HOME=tmp)
        img = os.path.join(tmp, "b.img")
        with open(img, "wb") as f:
            f.truncate(1024 * 1024)
        run("hformat", "-l", "B", img, env=env)
        mb = os.path.join(tmp, "classic.bin")
        open(mb, "wb").write(macfile.macbinary(b"Classic App", b"APPL", b"CLBH", pattern(300, 4), pattern(3000, 5)))
        run("hcopy", "-m", mb, ":Classic App", env=env)
        out = os.path.join(tmp, "classic.hqx")
        run("hcopy", "-b", ":Classic App", out, env=env)
        run("humount", env=env)
        files["Classic.hqx"] = open(out, "rb").read()
    files["Notes.hqx"] = b"Some notes, not BinHex at all.\n"
    return files


def hfsutils_macbinary(tmp):
    """A MacBinary file written by hfsutils, from an HFS volume."""
    if not have("hformat", "hcopy"):
        print("(hfsutils missing: no MacBinary from hfsutils)")
        return None
    env = dict(os.environ, HOME=tmp)
    img = os.path.join(tmp, "h.img")
    with open(img, "wb") as f:
        f.truncate(1024 * 1024)
    run("hformat", "-l", "T", img, env=env)
    mb = os.path.join(tmp, "in.bin")
    open(mb, "wb").write(macfile.macbinary(b"Classic App", b"APPL", b"CLAP", pattern(300, 4), pattern(3000, 5)))
    run("hcopy", "-m", mb, ":Classic App", env=env)
    out = os.path.join(tmp, "out.bin")
    run("hcopy", "-m", ":Classic App", out, env=env)
    run("humount", env=env)
    return open(out, "rb").read()


def apm_image(vol):
    """`vol` behind an Apple partition map (Driver Descriptor Map + map)."""
    first = 64
    img = bytearray(first * 512) + vol
    struct.pack_into(">HHI", img, 0, 0x4552, 512, len(img) // 512)
    def entry(i, start, count, name, ptype):
        struct.pack_into(">HHIII32s32s", img, i * 512, 0x504D, 0, 2, start, count, name, ptype)
        struct.pack_into(">I", img, i * 512 + 88, 0x33)
    entry(1, 1, 63, b"Apple", b"Apple_partition_map")
    entry(2, first, len(vol) // 512, b"Disk", b"Apple_HFS")
    return bytes(img)


def main(out, hfsdir):
    if not have("mkfs.fat", "mcopy"):
        print("(mkfs.fat or mtools missing: no VFS test volume)")
        return
    os.makedirs(out, exist_ok=True)
    tmp = tempfile.mkdtemp(dir=out)
    check_with_genisoimage(tmp)
    card = os.path.join(out, "card")
    shutil.rmtree(card, ignore_errors=True)
    os.makedirs(os.path.join(card, "Images"))
    os.makedirs(os.path.join(card, "ninefold"))
    os.makedirs(os.path.join(card, "Folder"))
    def put(name, data):
        with open(os.path.join(card, name), "wb") as f:
            f.write(data)

    put("Read Me", b"Hello from a Mac file on FAT.\r")
    put("._Read Me", macfile.appledouble(b"TEXT", b"ttxt", pattern(4000, 11), loc=(40, 120)))
    put("Plain App", pattern(100, 12))
    put("._Plain App", macfile.appledouble(b"APPL", b"PLAN", pattern(5000, 13), macos=False))
    put("Hidden File", b"secret\n")
    put("._Hidden File", macfile.appledouble(b"TEXT", b"ttxt", b"", flags=0x4000))
    put("Packed.bin", macfile.macbinary(b"Packed", b"PACK", b"MBII", pattern(250, 14), pattern(308, 15)))
    put("Three.bin", macfile.macbinary(b"Three", b"THRE", b"MB3!", pattern(300, 16), pattern(20, 17), version=3,
                                       loc=(-7, 300)))
    put("One.bin", macfile.macbinary(b"One", b"ONE ", b"MBI ", pattern(129, 18), pattern(1, 19), version=1))
    put("Single.as", macfile.applesingle(b"SNGL", b"ASGL", pattern(200, 21), pattern(600, 22)))
    put("Rsrc Only.as", macfile.applesingle(b"APPL", b"ASAP", b"", pattern(900, 23)))
    put("Double.as", macfile.appledouble(b"TEXT", b"ttxt", pattern(50, 24)))
    fw = bytearray(pattern(5000, 20))
    fw[0:2] = b"\x00\x05"                       # starts like MacBinary, but is not
    put("firmware.bin", bytes(fw))
    put("Broken", b"broken\n")
    put("._Broken", b"\x00\x05\x16\x07" + bytes(40))
    put("Lonely", b"no sidecar\n")
    put("._Orphan", macfile.appledouble(b"TEXT", b"ttxt", b"x"))
    put("._Folder", macfile.appledouble(b"\0\0\0\0", b"\0\0\0\0", b""))
    put("Folder/Inside", b"inside\n")
    put("ninefold/allow-writes", b"yes\n")
    def put2(name, data):
        os.makedirs(os.path.dirname(os.path.join(card, name)), exist_ok=True)
        put(name, data)
    desktop_files(put2, lambda d: os.makedirs(os.path.join(card, d), exist_ok=True))
    unar = unar_appledouble(tmp)
    if unar:
        put("Unar Note", b"unar data\n")
        put("._Unar Note", unar)
    for name, data in binhex_files(tmp).items():
        put(name, data)
    classic = hfsutils_macbinary(tmp)
    if classic:
        put("Classic.bin", classic)
    for name, make in (("HFSPlus.img", lambda: open(os.path.join(hfsdir, "hfsplus.img"), "rb").read()),
                       ("Classic.image", lambda: macfile.diskcopy42(b"Classic Disk", open(os.path.join(hfsdir, "hfs.img"), "rb").read())),
                       ("Partitioned.img", lambda: apm_image(open(os.path.join(hfsdir, "hfsx.img"), "rb").read()))):
        try:
            put("Images/" + name, make())
        except FileNotFoundError:
            print("(no %s: its source image is missing)" % name)

    img = os.path.join(out, "fat.img")
    if os.path.exists(img):
        os.unlink(img)
    run("mkfs.fat", "-C", "-F", "32", "-n", "MACFILES", img, str(64 * 1024))
    env = dict(os.environ, MTOOLS_NO_VFAT="0", MTOOLS_SKIP_CHECK="1")
    for n in sorted(os.listdir(card)):
        run("mcopy", "-s", "-i", img, os.path.join(card, n), "::/", env=env)
    shutil.rmtree(tmp)
    print("vfs test volume:", len(os.listdir(card)), "items")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
