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
print("foolscap and others: %d checks, %d failed" % (checks, bad))
sys.exit(bad != 0)
