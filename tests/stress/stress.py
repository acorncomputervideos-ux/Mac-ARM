#!/usr/bin/env python3
"""Ninefold's stress test (original code): a long session in QEMU.

    python3 tests/stress/stress.py [--rounds N] [--out DIR] [--card IMG]

Run from the repository root after `make build/kernel8.img build/sd.img`.
It boots a copy of the card in QEMU and works the desktop through the
serial console (the pointer keys, `^` for Command, and `m`, which prints
the memory in use; src/toolbox/eventsrc.c), as a person would, for many
rounds:

  * each round opens the Finder's Applications window and launches every
    program on the list, one after another, by typing its name (the
    Finder's type-to-select) and Command-O, so that they all run at once;
  * then quits them all with Command-Q, front first;
  * then reads the memory report.

It fails if the kernel stops (a fatal exception or panic), if a program
crashes, if a program does not start or does not quit, or if the memory
in use after a round has grown, over the rounds, by more than a small
allowance (a leak). The serial log, screenshots of the first and last
rounds and a summary are left in the output directory.
"""
import argparse
import os
import re
import shutil
import socket
import subprocess
import sys
import threading
import time

# Programs to launch each round: their names as the Finder shows them
# (type-to-select) and as the Process Manager logs them. Those from
# TEST_PROGRAMS are in Applications' folder Test Programs, which the same
# window shows when it is opened.
PROGRAMS = ["Chess", "Daybook", "Gauges", "Lightbox", "Jotter", "Jukebox", "Letterbox", "Lost Cluster", "Night Fair", "Nine Greens", "Tin Cans", "Tinker", "Paintbox", "Paper Wings", "Parrot",
            "Patience", "Mugshot", "Notes", "Shoebox", "Sketch", "Sonar", "Waddlers", "Ninefold Navigator"]
TEST_PROGRAMS = ["Almanac", "Courier", "Gazette", "Interest", "Loom", "Plotter", "Porter", "Poster", "Swatches", "Telegraph"]

LEAK_ALLOWANCE = 64 * 1024              # bytes of growth tolerated over all rounds (caches, fonts)


class Session:
    def __init__(self, out, card, kernel):
        self.out = out
        os.makedirs(out, exist_ok=True)
        self.mon_path = os.path.join(out, "mon.sock")
        if os.path.exists(self.mon_path):
            os.remove(self.mon_path)
        self.log = bytearray()
        self.lock = threading.Lock()
        self.q = subprocess.Popen(
            ["scripts/qemu.sh", kernel, "-display", "none", "-monitor", "unix:%s,server,nowait" % self.mon_path],
            env=dict(os.environ, SDIMG=card), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT)
        threading.Thread(target=self._reader, daemon=True).start()
        t0 = time.time()
        while not os.path.exists(self.mon_path):
            if time.time() - t0 > 30:
                raise RuntimeError("QEMU did not start")
            time.sleep(0.05)
        time.sleep(0.2)
        self.mon = socket.socket(socket.AF_UNIX)
        self.mon.connect(self.mon_path)
        self.mon.settimeout(2)

    def _reader(self):
        with open(os.path.join(self.out, "serial.log"), "wb") as f:
            while True:
                b = self.q.stdout.read1(4096) if hasattr(self.q.stdout, "read1") else self.q.stdout.read(1)
                if not b:
                    return
                f.write(b)
                f.flush()
                with self.lock:
                    self.log += b

    def text(self, start=0):
        with self.lock:
            return self.log[start:].decode("latin-1")

    def mark(self):
        with self.lock:
            return len(self.log)

    def monitor(self, c):
        self.mon.sendall((c + "\n").encode())
        time.sleep(0.4)
        try:
            self.mon.recv(65536)
        except OSError:
            pass

    def keys(self, s, gap=0.02):
        for ch in s:
            self.q.stdin.write(ch.encode("latin-1"))
            self.q.stdin.flush()
            time.sleep(gap)

    def go(self, x, y):                 # the pointer to (x, y): to the top left, then there
        self.keys("A" * 40 + "W" * 30, 0.005)
        time.sleep(0.2)
        self.keys("D" * (x // 32) + "d" * ((x % 32) // 8) + "S" * (y // 32) + "s" * ((y % 32) // 8), 0.01)
        time.sleep(0.3)

    def click(self):
        self.keys(" ")
        time.sleep(0.5)

    def double_click(self):
        self.keys("  ", 0.05)
        time.sleep(1.0)

    def type(self, text):               # typed as keys, no modifiers
        self.keys("`" + text + "`", 0.05)
        time.sleep(0.5)

    def command(self, key):             # the key with Command
        self.keys("^" + key)
        time.sleep(0.5)

    def folder(self, tests):            # the front window: into Test Programs, or back out of it
        if tests:
            self.type("Test Programs")
            self.command("o")
        else:
            self.go(98, 128)            # Enclosing Folder
            self.double_click()

    def heap_sites(self):               # the kernel heap by caller: {pc: (blocks, bytes)}
        for _ in range(4):
            start = self.mark()
            self.keys("M")
            m = self.wait_for(r"heap sites:([^\n]*)\n", start, 10)
            if m:
                return {int(pc, 16): (int(b), int(n))
                        for pc, b, n in re.findall(r"([0-9a-f]+)=(\d+)/(\d+)", m.group(1))}
        return None

    def app_menu_item(self, n):        # the Application menu's n-th program (0: the Finder)
        self.go(806, 10)            # left of the eyes (0.80)
        self.keys("h")
        time.sleep(0.4)
        self.keys("s" * ((92 + 18 * n - 10) // 8), 0.03)
        time.sleep(0.3)
        self.keys(" ")
        time.sleep(1.0)

    def shot(self, name):
        self.monitor("screendump %s" % os.path.join(self.out, name + ".ppm"))

    def wait_for(self, pattern, start, timeout):
        t0 = time.time()
        while time.time() - t0 < timeout:
            m = re.search(pattern, self.text(start))
            if m:
                return m
            if self.q.poll() is not None:
                return None
            time.sleep(0.2)
        return None

    def memory(self):                   # asked again if the desktop was too busy to see the key
        for _ in range(4):
            start = self.mark()
            self.keys("m")
            m = self.wait_for(r"mem: kernel heap (\d+) bytes in use, system zone (\d+) in use, (\d+) applications, "
                              r"(\d+) bad calls", start, 10)
            if m:
                return tuple(int(v) for v in m.groups())
        return None

    def stuck(self, elf):               # the desktop no longer answers: what the screen shows and where each core is
        self.shot("stuck")
        out = []
        for _ in range(6):
            self.mon.sendall(b"info registers -a\n")
            time.sleep(0.5)
            got = b""
            try:
                while True:
                    got += self.mon.recv(65536)
            except OSError:
                pass
            t = got.decode("latin-1")
            out += ["CPU%s pc %s lr %s" % m for m in re.findall(r"CPU#(\d)\r?\n\s*PC=([0-9a-f]+).*?X30=([0-9a-f]+)", t, re.S)]
            time.sleep(1)
        tool = shutil.which("llvm-addr2line") or shutil.which("addr2line")
        if tool and os.path.exists(elf):
            for i, ln in enumerate(out):
                w = ln.split()
                r = subprocess.run([tool, "-f", "-s", "-e", elf, w[2], w[4]], capture_output=True, text=True).stdout.split("\n")
                out[i] = ln + "  " + " ".join(r[:4])
        with open(os.path.join(self.out, "stuck.txt"), "w") as f:
            f.write("\n".join(out) + "\n")

    def close(self):
        try:
            self.monitor("quit")
        except OSError:
            pass
        try:
            self.q.wait(10)
        except subprocess.TimeoutExpired:
            self.q.kill()


FATAL = re.compile(r"\*\*\* (FATAL EXCEPTION|KERNEL PANIC)")
CRASH = re.compile(r'process: "([^"]+)"[^\n]*crashed')


def grown_sites(before, after, elf):
    """The callers holding more of the kernel heap after than before, named from
    the kernel's ELF file when addr2line can read it."""
    if not before or not after:
        return ["(no heap table to compare)"]
    grown = sorted(((after[pc][1] - before.get(pc, (0, 0))[1], pc) for pc in after
                    if after[pc][1] > before.get(pc, (0, 0))[1]), reverse=True)[:8]
    names = {}
    tool = shutil.which("llvm-addr2line") or shutil.which("addr2line")
    if grown and tool and os.path.exists(elf):
        out = subprocess.run([tool, "-f", "-s", "-e", elf] + ["%x" % (pc - 4) for _, pc in grown],
                             capture_output=True, text=True).stdout.split("\n")
        for i, (_, pc) in enumerate(grown):
            if 2 * i + 1 < len(out):
                names[pc] = "%s (%s)" % (out[2 * i], out[2 * i + 1])
    return ["%+d bytes held by the call at %x %s" % (n, pc, names.get(pc, "")) for n, pc in grown]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rounds", type=int, default=10)
    ap.add_argument("--out", default="build/stress")
    ap.add_argument("--card", default="build/sd.img")
    ap.add_argument("--kernel", default="build/kernel8.img")
    ap.add_argument("--elf", default="build/kernel8.elf", help="names the callers of leaked memory")
    ap.add_argument("--programs", default=",".join(PROGRAMS + TEST_PROGRAMS))
    a = ap.parse_args()
    programs = [p for p in a.programs.split(",") if p]
    if os.path.exists(a.out):
        shutil.rmtree(a.out)
    os.makedirs(a.out)
    card = os.path.join(a.out, "card.img")
    shutil.copyfile(a.card, card)
    # somebody has been welcomed on it already (docs/WELCOME.md)
    at = card + "@@1M"
    text = subprocess.run(["mtype", "-i", at, "::ninefold/settings.txt"], capture_output=True, check=True).stdout
    with open(os.path.join(a.out, "settings.txt"), "wb") as f:
        f.write(text + b"\nwelcome = 1\n")
    subprocess.run(["mcopy", "-o", "-i", at, f.name, "::ninefold/settings.txt"], check=True)

    s = Session(a.out, card, a.kernel)
    problems = []
    sites = []                          # the heap by caller after each round
    rounds = []
    t_start = time.time()
    try:
        if not s.wait_for(r"process: \d+ Toolbox calls", 0, 120):
            raise RuntimeError("the desktop did not start")
        time.sleep(12)                  # the start-up icons, the volumes mounted
        # the card's window, then its Applications folder
        s.go(976, 58)
        s.double_click()
        time.sleep(2)
        s.go(194, 128)
        s.double_click()
        time.sleep(2)
        base = s.memory()
        if base is None:
            raise RuntimeError("no memory report")
        print("start: kernel heap %d, system zone %d, %d applications" % base[:3], flush=True)
        for r in range(1, a.rounds + 1):
            t0 = time.time()
            started = 0
            inside = False              # the window shows Test Programs
            for name in programs:
                if (name in TEST_PROGRAMS) != inside:
                    s.app_menu_item(0)
                    s.go(400, 74)
                    s.click()
                    s.folder(not inside)
                    time.sleep(2)
                    inside = not inside
                # the Finder in front (from the Application menu: a click on the desktop
                # can land in a program's window), its Applications window selected by
                # its title bar, the program chosen by its name, then opened
                # A second try if the first didn't take: a program still busy
                # (Plotter draws for seconds before it asks for events) misses
                # a quick menu click, as on Mac OS, where the click is lost too.
                ok = False
                for attempt in range(2):
                    s.app_menu_item(0)
                    time.sleep(1 + 4 * attempt)
                    s.go(400, 74)
                    s.click()
                    mark = s.mark()
                    s.type(name)
                    s.command("o")
                    if s.wait_for(r'process: "%s"[^\n]*loaded' % re.escape(name), mark, 30 if attempt else 15):
                        ok = True
                        break
                if ok:
                    started += 1
                else:
                    problems.append("round %d: %s did not start" % (r, name))
                    s.shot("round%d-nostart-%s" % (r, name))     # what the screen shows instead
                time.sleep(3)
            if inside:
                s.app_menu_item(0)
                s.go(400, 74)
                s.click()
                s.folder(False)
            if r == 1 or r == a.rounds:
                s.shot("round%d-all" % r)
            mem_all = s.memory()
            # quit them all: the first program in the Application menu (under the
            # Finder) brought to the front, then Command-Q, until only the Finder is left
            ended = 0
            for _ in range(len(programs) + 4):
                mem = s.memory()
                if mem is None or mem[2] == 0:
                    break
                s.app_menu_item(1)
                mark = s.mark()
                s.command("q")
                if s.wait_for(r'process: "[^"]+" ended', mark, 20):
                    ended += 1
                time.sleep(1)
            mem = s.memory()
            if mem is None:
                problems.append("round %d: no memory report (see stuck.txt)" % r)
                s.stuck(a.elf)
                break
            if mem[2] != 0:
                problems.append("round %d: %d programs still running" % (r, mem[2]))
            rounds.append((r, started, ended, mem_all, mem, time.time() - t0))
            sites.append(s.heap_sites())
            print("round %d: %d started, %d ended; all running: kernel heap %d, system zone %d; after: kernel heap "
                  "%d, system zone %d (%.0f s)" % (r, started, ended, mem_all[0] if mem_all else -1,
                                                  mem_all[1] if mem_all else -1, mem[0], mem[1], time.time() - t0),
                  flush=True)
            if r == a.rounds:
                s.shot("round%d-after" % r)
            if FATAL.search(s.text()):
                break
    except Exception as e:              # noqa: BLE001 - reported below
        problems.append("harness: %s" % e)
    finally:
        log = s.text()
        s.close()

    if FATAL.search(log):
        problems.append("the kernel stopped: " + FATAL.search(log).group(0))
    for m in CRASH.finditer(log):
        problems.append("crash: " + m.group(0))
    if len(rounds) >= 3:
        # growth from the end of the second round (caches warm) to the last
        k0, z0 = rounds[1][4][0], rounds[1][4][1]
        k1, z1 = rounds[-1][4][0], rounds[-1][4][1]
        if k1 - k0 > LEAK_ALLOWANCE:
            problems.append("kernel heap grew by %d bytes from round 2 to round %d" % (k1 - k0, rounds[-1][0]))
            for line in grown_sites(sites[1], sites[-1], a.elf):
                problems.append("  " + line)
        if z1 - z0 > LEAK_ALLOWANCE:
            problems.append("system zone grew by %d bytes from round 2 to round %d" % (z1 - z0, rounds[-1][0]))
    launches = sum(x[1] for x in rounds)
    with open(os.path.join(a.out, "summary.txt"), "w") as f:
        f.write("rounds %d, launches %d, %.0f minutes\n" % (len(rounds), launches, (time.time() - t_start) / 60))
        for x in rounds:
            f.write("round %d: started %d, ended %d, all running %s, after %s, %.0f s\n" % x)
        for p in problems:
            f.write("PROBLEM: %s\n" % p)
    print("%d rounds, %d launches, %.0f minutes" % (len(rounds), launches, (time.time() - t_start) / 60))
    for p in problems:
        print("PROBLEM:", p)
    print("stress: %s" % ("passed" if not problems else "FAILED"))
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
