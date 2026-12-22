#!/usr/bin/env python3
"""Archives for test_zip.c made by Python's zipfile (and zip, if it is
here), and a check of what it unpacked: mk_zip_tests.py DIR [TEST]."""
import os
import random
import shutil
import subprocess
import sys
import zipfile
import zlib

out = sys.argv[1]
rnd = random.Random(7)
want = {}
if os.path.isdir(out):
    shutil.rmtree(out)
os.makedirs(out)
text = b"".join(rnd.choice([b"the ", b"cat ", b"sat ", b"on ", b"a mat.\r"]) for _ in range(9000))
noise = bytes(rnd.randrange(256) for _ in range(40000))


def make(files, comment=b"", method=zipfile.ZIP_DEFLATED, expect=None):
    i = len(want)
    with zipfile.ZipFile("%s/%d.zip" % (out, i), "w", method) as z:
        for name, data in files:
            z.writestr(name, data)
        z.comment = comment
    want[i] = expect if expect is not None else {n: d for n, d in files}


make([("Read Me", text), ("folder/", b""), ("folder/noise.bin", noise), ("folder/deep/er/empty", b"")])
make([("a.txt", text)], comment=b"PK\5\6 a comment that looks like an end record" + bytes(40), method=zipfile.ZIP_STORED)
make([("caf\u00e9/na\u00efve \u2013 \u65e5\u672c.txt", b"names")])
make([("../../etc/passwd", b"1"), ("/abs", b"2"), ("a/../../b", b"3"), ("./c", b"4"), ("d\\e", b"5"), ("what?*.txt", b"6"), ("dots...", b"7"), ("..", b"8")],
     expect={"etc/passwd": b"1", "abs": b"2", "a/b": b"3", "c": b"4", "d/e": b"5", "what--.txt": b"6", "dots": b"7", None: 1})
make([("P/Song", b"x"), ("P/.DS_Store", b"junk"), ("__MACOSX/P/._Song", b"\0\5\x16\7fork"), ("__MACOSX/P/._.DS_Store", b"j")],
     expect={"P/Song": b"x", "P/._Song": b"\0\5\x16\7fork", None: 2})
make([("bz", text)], method=zipfile.ZIP_BZIP2, expect={"bz": 2})
if shutil.which("zip"):
    d = out + "/src/A Folder"
    os.makedirs(d)
    open(d + "/one", "wb").write(text)
    open(d + "/two", "wb").write(noise)
    i = len(want)
    subprocess.run(["zip", "-q", "-r", "-9", "../%d.zip" % i, "A Folder"], cwd=out + "/src", check=True)
    want[i] = {"A Folder/": b"", "A Folder/one": text, "A Folder/two": noise}
    subprocess.run(["zip", "-q", "-r", "-P", "secret", "../%d.zip" % (i + 1), "A Folder"], cwd=out + "/src", check=True)
    want[i + 1] = {"A Folder/": b"", "A Folder/one": 1, "A Folder/two": 1}
if len(sys.argv) > 2:
    got, bad = {i: {} for i in want}, 0
    r = subprocess.run([sys.argv[2], out], stdout=subprocess.PIPE)
    for line in r.stdout.decode("utf-8").split("\n"):
        if "\t" in line:
            i, rest = line.split(" ", 1)
            name, info = rest.split("\t")
            size, crc, why = info.split()
            got[int(i)][name] = (int(size), int(crc, 16), int(why))
        elif line.endswith("left-out"):
            k = got[int(line.split()[0])]
            k[None] = k.get(None, 0) + 1
    for i, w in want.items():
        for n in set(w) | set(got[i]):
            g, x = got[i].get(n), w.get(n)
            ok = g == x if n is None else g and x is not None and (g[2] == x if isinstance(x, int) else g == (len(x), zlib.crc32(x), 0))
            if not ok:
                bad += 1
                print("FAIL %d %r: %r" % (i, n, g))
    print("zip: %d archives, %s" % (len(want), "FAILED" if bad or r.returncode else "every file as it went in"))
    sys.exit(1 if bad or r.returncode else 0)
