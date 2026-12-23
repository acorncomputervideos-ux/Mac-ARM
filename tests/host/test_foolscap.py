#!/usr/bin/env python3
"""Foolscap and other word processors (pandoc, and LibreOffice if it is
there): their files opened by ours, and ours by them, saying the same.
test_foolscap.py path/to/test_foolscap"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

SOURCE = """# The big heading

Some *italic*, **bold** and ***both***, with “quotes” — and café £5 naïve.

## A smaller one

1. First thing
2. Second thing
3. Third {brace} \\\\ slash

- apple
- pear

| A | B |
|---|---|
| 1 | 2 |

The end.
"""
PARAS = ["The big heading", "Some italic, bold and both, with “quotes” — and café £5 naïve.", "A smaller one", "First thing", "Second thing",
         "Third {brace} \\ slash", "apple", "pear", "A\tB", "1\t2", "The end."]
exe = os.path.abspath(sys.argv[1])
checks = bad = 0


def check(ok, what):
    global checks, bad
    checks += 1
    if not ok:
        bad += 1
        print("FAIL", what)


def run(*a):
    return subprocess.run(a, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=100).stdout


def ours(path, who):
    run(exe, "text", path, "out.txt")
    lines = [x.rstrip("\t") for x in open("out.txt", encoding="utf-8").read().split("\n")]
    lines = [re.sub("\t+", "\t", x) for x in lines if x]
    check(lines == PARAS, "%s: words %r" % (who, lines))
    facts = [x.split("|") for x in run(exe, "facts", path).decode().split("\n")[1:] if x]
    facts = [([int(v) for v in f.split()], look) for f, look in facts if look]
    kinds = [f[5] for f, _ in facts]
    lists = [f[2] for f, _ in facts]
    check(kinds[:3] == [2, 0, 3], "%s: headings %r" % (who, kinds))
    check(lists[3:8] == [2, 2, 2, 1, 1] and not any(lists[:3] + lists[8:]), "%s: lists %r" % (who, lists))
    looks = [int(x.split(",")[0], 16) >> 6 & 3 for x in facts[1][1].split("/")[1:]]
    check(looks == [0, 2, 0, 1, 0, 3, 0], "%s: bold and italic %r" % (who, looks))


def theirs(text, who):
    text = text.replace("\u00a0", " ")
    for w in ("Some *italic*, **bold** and ***both***,", "1.  First thing", "2.  Second thing", "-   apple"):
        check(w in text, "%s: %r is missing" % (who, w))
    check(re.search(r"^# \**The big heading", text, re.M) and re.search(r"^## \**A smaller one", text, re.M), who + ": headings")


if not shutil.which("pandoc"):
    print("foolscap and others: pandoc is not here, skipped")
    sys.exit(0)
with tempfile.TemporaryDirectory() as d:
    os.chdir(d)
    with open("a.md", "w", encoding="utf-8") as f:
        f.write(SOURCE)
    run("pandoc", "a.md", "-s", "-o", "pandoc.rtf")
    ours("pandoc.rtf", "from pandoc")
    run(exe, "again", "pandoc.rtf", "again.rtf")
    ours("again.rtf", "ours again")
    theirs(run("pandoc", "again.rtf", "-t", "markdown").decode(), "to pandoc")
    if shutil.which("soffice"):
        run("pandoc", "a.md", "-o", "a.docx")
        office = ["soffice", "-env:UserInstallation=file://" + d + "/office", "--headless", "--convert-to"]
        run(*office, "rtf", "a.docx")
        ours("a.rtf", "from LibreOffice")
        run(*office, "docx", "again.rtf")
        theirs(run("pandoc", "again.docx", "-t", "markdown").decode(), "to LibreOffice")
    # a picture, there and back
    import struct
    import zlib

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\0" + bytes((x * 5 + y * 3 + c * 90) & 255 for x in range(48) for c in range(3)) for y in range(30))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 48, 30, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
    with open("dot.png", "wb") as f:
        f.write(png)
    with open("p.md", "w") as f:
        f.write("Before ![](dot.png){width=96px height=60px} after.\n")

    def pictures(path):
        run("pandoc", path, "-t", "markdown", "--extract-media=" + path + ".d", "-o", path + ".md")
        found = [os.path.join(a, x) for a, _, b in os.walk(path + ".d") for x in b]
        return [open(x, "rb").read() for x in found], open(path + ".md").read()

    for who, make in (("pandoc", ["pandoc", "p.md", "-s", "-o", "p.rtf"]), ("LibreOffice", None)):
        if not make:
            if not shutil.which("soffice"):
                continue
            run("pandoc", "p.md", "-o", "p.docx")
            run(*office, "rtf", "p.docx")
        else:
            run(*make)
        run(exe, "again", "p.rtf", "q.rtf")
        ours_ = open("q.rtf").read()
        check("\\picw48\\pich30" in ours_ and re.search(r"\\picwgoal14[34]\d\\pichgoal(9|8[89])", ours_), "%s: a picture's size %r" % (who, re.findall(r"\\pic\w*\d+", ours_)))
        got, words = pictures("q.rtf")
        check(len(got) == 1 and re.search(r"Before\s+!\[.*after", words, re.S), "%s: a picture among the words" % who)
        if make:
            check(got == [png], "a picture, byte for byte")
        if shutil.which("soffice"):
            os.path.exists("q.docx") and os.remove("q.docx")
            run(*office, "docx", "q.rtf")
            check(os.path.exists("q.docx") and len(pictures("q.docx")[0]) == 1, "our picture opens in LibreOffice")
print("foolscap and others: %d checks, %d failed" % (checks, bad))
sys.exit(bad != 0)
