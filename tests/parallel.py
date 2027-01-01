#!/usr/bin/env python3
"""Run `make test` with independent steps side by side (original).

    tests/parallel.py [make variables...]

First makes what the tests need, then takes the test recipe's own
commands from `make -n test` and runs several at a time. A command waits
for every earlier one that names the same file or folder in build/tests,
so each test still follows its own build and test data. Every command is
run, also after a failure; the exit status is 1 if any failed.
ONLY=test_menus,test_fat in the environment: just the steps that name these.
"""
import concurrent.futures as cf
import os
import re
import subprocess
import sys
import time

args = sys.argv[1:]


def logical(text):
    out, cur = [], ""
    for line in text.splitlines():
        cur += line + "\n"
        if not line.endswith("\\"):
            if cur.strip() and not cur.lstrip().startswith("#"):
                out.append(cur)
            cur = ""
    return out


jobs = os.cpu_count() or 2
r = subprocess.run(["make", "-j%d" % jobs, "test-needs"] + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
if r.returncode:
    print(r.stdout[-3000:])
    sys.exit("parallel: can't build what the tests need")
cmds = logical(subprocess.run(["make", "-n", "test"] + args, capture_output=True, text=True, check=True).stdout)
only = [w for w in os.environ.get("ONLY", "").split(",") if w]
if only:
    cmds = [c for c in cmds if any(re.search(r"\b%s\b" % re.escape(w), c) for w in only)]


def names(c):
    """The files and folders a command names, also those a `for` loop spells out."""
    texts = [c]
    for var, values in re.findall(r"\bfor (\w+) in ([^;$]*);", c):
        texts += [t.replace("${%s#*:}" % var, v.split(":", 1)[-1]).replace("${%s%%%%:*}" % var, v.split(":")[0])
                  .replace("${%s}" % var, v).replace("$" + var, v) for t in list(texts) for v in values.split()]
    return {n for t in texts for n in re.findall(r"build/tests/[\w.-]+", t)}


steps = [{"cmd": c, "names": names(c), "first": c.startswith("mkdir")} for c in cmds]
for i, s in enumerate(steps):
    s["after"] = [j for j in range(i) if steps[j]["first"] or steps[j]["names"] & s["names"]]


def run(s):
    t = time.time()
    p = subprocess.run(["/bin/sh", "-c", s["cmd"]], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    return p.returncode, p.stdout, time.time() - t


t0, failed, slow = time.time(), [], []
with cf.ThreadPoolExecutor(jobs) as ex:
    left, going, done = set(range(len(steps))), {}, set()
    while left or going:
        for i in sorted(left):
            if len(going) < jobs and all(j in done for j in steps[i]["after"]):
                going[ex.submit(run, steps[i])] = i
                left.discard(i)
        for f in cf.wait(going, return_when=cf.FIRST_COMPLETED)[0]:
            i = going.pop(f)
            code, out, secs = f.result()
            done.add(i)
            slow.append((secs, steps[i]["cmd"].strip()[:110]))
            if code:
                failed.append(i)
                print("FAILED (%d): %s\n%s" % (code, steps[i]["cmd"].strip()[:300], out[-2500:]))
print("parallel: %d commands in %.0f s, %d failed" % (len(steps), time.time() - t0, len(failed)))
if "-v" in os.environ.get("PTEST", ""):
    for secs, c in sorted(slow, reverse=True)[:12]:
        print("%6.1f s  %s" % (secs, c))
sys.exit(1 if failed else 0)
