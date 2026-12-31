#!/usr/bin/env python3
"""Run the USB stack test harness in QEMU and check its events.

    run.py build/usb-virt/usbtest.elf

QEMU "virt" gets an xHCI controller with a hub, a keyboard behind the hub,
a mouse and a USB stick (a 16 MB image with "NF-BLOCK <n>" at the start of
each block). Keys, mouse motion, clicks and hot-plugging are injected
through the QEMU monitor; the harness prints each kernel event as
"EV <what> <message>", which this script checks.
"""
import pads
import os, socket, subprocess, sys, tempfile, time

EV_MOUSE_DOWN, EV_MOUSE_UP, EV_KEY_DOWN, EV_MOUSE_MOVED, EV_WHEEL = 1, 2, 3, 16, 18

def main():
    elf = sys.argv[1]
    tmp = tempfile.mkdtemp()
    mon_path = os.path.join(tmp, "mon.sock")
    img = os.path.join(tmp, "stick.img")
    nblocks = 32768
    with open(img, "wb") as f:
        for n in range(nblocks):
            f.write(("NF-BLOCK %d" % n).encode().ljust(512, b"\0"))
    srv = socket.socket()
    srv.bind(("127.0.0.1", 0))
    port = srv.getsockname()[1]
    srv.close()
    q = subprocess.Popen([
        "qemu-system-aarch64", "-M", "virt,highmem=off", "-cpu", "cortex-a72", "-m", "256",
        "-display", "none", "-kernel", elf,
        "-serial", "tcp:127.0.0.1:%d,server=on,wait=on" % port,
        "-monitor", "unix:%s,server=on,wait=off" % mon_path,
        "-device", "qemu-xhci,id=xhci",
        "-device", "usb-hub,bus=xhci.0,port=1,id=hub",
        "-device", "usb-kbd,bus=xhci.0,port=1.1,id=kbd",
        "-device", "usb-mouse,bus=xhci.0,port=2,id=mouse",
        "-drive", "if=none,id=stickd,format=raw,file=" + img,
        "-device", "usb-storage,bus=xhci.0,port=3,drive=stickd,id=stick"],
        stderr=subprocess.DEVNULL)
    for _ in range(50):
        try:
            ser = socket.create_connection(("127.0.0.1", port))
            break
        except OSError:
            time.sleep(0.1)
    ser.settimeout(0.05)
    log = ""

    def pump(t):
        nonlocal log
        end = time.time() + t
        while time.time() < end:
            try:
                log += ser.recv(4096).decode(errors="replace")
            except socket.timeout:
                pass

    def wait(token, t=20):
        end = time.time() + t
        while token not in log and time.time() < end:
            pump(0.1)
        return token in log

    mon = None
    def hmp(cmd, settle=0.4):
        nonlocal mon
        if mon is None:
            mon = socket.socket(socket.AF_UNIX)
            mon.connect(mon_path)
            mon.settimeout(0.2)
        mon.send((cmd + "\n").encode())
        pump(settle)

    fails = []
    def check(cond, what):
        print("  %s  %s" % ("ok  " if cond else "FAIL", what))
        if not cond:
            fails.append(what)

    def events(since):
        out = []
        for line in log[since:].splitlines():
            p = line.split()
            if len(p) == 3 and p[0] == "EV":
                out.append((int(p[1]), int(p[2], 16)))
        return out

    def chars(evs):
        return "".join(chr(m & 0xff) for w, m in evs if w == EV_KEY_DOWN)

    try:
        ok = wait("USB-READY")
        print(log.strip())
        print("--- checks ---")
        check(ok, "enumeration finished")
        check("keyboard ready" in log, "keyboard behind the hub")
        check("mouse ready" in log, "mouse on a root port")

        mark = len(log)
        for k in ["h", "i", "shift-1", "up", "ctrl-c"]:
            hmp("sendkey " + k)
        hmp("sendkey caps_lock"); hmp("sendkey b"); hmp("sendkey caps_lock"); hmp("sendkey b")
        typed = chars(events(mark))
        check(typed == "hi!\x1e\x03Bb", "typing: got %r" % typed)

        mark = len(log)
        hmp("sendkey x 900", 1.4)
        n = chars(events(mark)).count("x")
        check(n >= 6, "key repeat while held: %d x" % n)

        mark = len(log)
        hmp("mouse_move 20 -10")
        hmp("mouse_move 5 3")
        hmp("mouse_button 1")
        hmp("mouse_button 0")
        ev = events(mark)
        dx = sum(((m & 0xffff) ^ 0x8000) - 0x8000 for w, m in ev if w == EV_MOUSE_MOVED)
        dy = sum(((m >> 16) ^ 0x8000) - 0x8000 for w, m in ev if w == EV_MOUSE_MOVED)
        check((dx, dy) == (25, -7), "mouse motion sums to (25, -7): got (%d, %d)" % (dx, dy))
        clicks = [(w, m) for w, m in ev if w in (EV_MOUSE_DOWN, EV_MOUSE_UP)]
        check(clicks == [(EV_MOUSE_DOWN, 1), (EV_MOUSE_UP, 1)], "button down then up: %r" % clicks)

        check("it has a wheel" in log, "the mouse's own reports are used, for its wheel")
        mark = len(log)
        hmp("mouse_move 0 0 1")
        hmp("mouse_move 0 0 -1")
        hmp("mouse_move 0 0 -1")
        turns = [m - (1 << 32 if m >> 31 else 0) for w, m in events(mark) if w == EV_WHEEL]
        check([abs(t) for t in turns] == [1, 1, 1] and turns[0] == -turns[1] == -turns[2], "the wheel: %r" % turns)

        mark = len(log)
        hmp("device_del mouse", 1.0)
        check("disconnected" in log[mark:], "mouse unplugged")
        mark = len(log)
        hmp("device_add usb-mouse,bus=xhci.0,port=2,id=mouse2", 1.0)
        wait("mouse ready", 3)
        check("mouse ready" in log[mark:], "mouse plugged back in")
        mark = len(log)
        hmp("mouse_move 7 7")
        check(any(w == EV_MOUSE_MOVED for w, m in events(mark)), "new mouse moves the pointer")

        mark = len(log)
        hmp("device_del kbd", 1.0)
        check("1-5.1" in log[mark:] and "disconnected" in log[mark:], "keyboard unplugged from the hub")
        mark = len(log)
        hmp("device_add usb-kbd,bus=xhci.0,port=1.1,id=kbd2", 1.0)
        wait("keyboard ready", 3)
        check("keyboard ready" in log[mark:], "keyboard plugged back into the hub")
        mark = len(log)
        hmp("sendkey z")
        check(chars(events(mark)) == "z", "new keyboard types")
        # Game controllers: pretend ones, through QEMU's usb-redir
        def plug(pad, port, ready):
            mark = len(log)
            hmp("chardev-add socket,id=c%s,host=127.0.0.1,port=%d" % (pad.port, pad.port), 0.2)
            hmp("device_add usb-redir,bus=xhci.0,port=%s,chardev=c%s,id=p%s" % (port, pad.port, pad.port), 0.8)
            wait(ready, 5)
            check(ready in log[mark:], "%s: %s" % (pad.name, ready))
            pad.listening.wait(3)
        def says(pad, *reports):
            mark = len(log)
            for r in reports:
                pad.input(bytes(r))
                pump(0.15)
            return events(mark)
        rest = [1, 128, 128, 128, 128, 8] + [0] * 58
        def sony(**k):
            r = list(rest)
            for at, v in k.items():
                r[int(at[1:])] = v
            return r
        one = pads.sony()
        plug(one, "1.4", "game controller ready")
        ev = says(one, sony(_5=0x28), rest, sony(_5=0x48), rest, sony(_5=0), rest)
        check(chars(ev) == " w", "a HID pad's A and direction pad type: %r" % chars(ev))
        check([w for w, m in ev if w in (1, 2)] == [1, 2], "its B clicks")
        ev = says(one, sony(_1=255), sony(_1=255), sony(_1=255), rest)
        dx = sum(((m & 0xffff) ^ 0x8000) - 0x8000 for w, m in ev if w == EV_MOUSE_MOVED)
        check(200 < dx < 1500, "its stick moves the pointer: %d" % dx)
        one.heard.clear()
        says(one, sony(_5=4), rest, rest)
        pump(0.3)
        check([(len(d), d[0], d[1], d[4], d[5]) for d in one.heard] == [(32, 5, 1, 100, 200), (32, 5, 1, 0, 0)], "it shakes, and stops: %r" % [d[:6].hex() for d in one.heard])
        two = pads.xbox360()
        plug(two, "1.3", "Xbox 360 controller ready")
        check((0xc1, 1, 0x100, 0) in two.asked, "the 360 pad was asked for its state")
        still = [0, 20] + [0] * 18
        ev = says(two, [0, 20, 0, 0x10] + [0] * 16, still)
        check(chars(ev) == "2", "the second controller has the second player's keys: %r" % chars(ev))
        says(two, [0, 20, 2, 0] + [0] * 16, still, still)
        pump(0.3)
        check([d.hex() for d in two.heard] == ["000800c864000000", "0008000000000000"], "the 360 shakes, and stops: %r" % [d.hex() for d in two.heard])
        mark = len(log)
        says(one, sony(_5=0x28))
        hmp("device_del p%s" % one.port, 1.0)
        up = [m >> 8 & 255 for w, m in events(mark) if w == 4]
        check(up == [0x2c], "unplugged with A held: the key is let go")
        ev = says(two, [0, 20, 1, 0x10] + [0] * 16, still)
        check(sorted(chars(ev)) == [" ", "w"], "and the other is the first now: %r" % chars(ev))
        hmp("device_del p%s" % two.port, 0.8)
        three = pads.XboxOne()
        plug(three, "1.4", "Xbox One controller ready")
        check(three.on and [d[0] for d in three.heard] == [5, 0x0a, 6] and [d[2] for d in three.heard] == [0, 1, 2], "the Xbox One pad was greeted: %r" % [d.hex() for d in three.heard])
        idle = [0x20, 0, 1, 14] + [0] * 14
        a = list(idle); a[4] = 0x10
        ev = says(three, a, idle)
        check(chars(ev) == " ", "its A: %r" % chars(ev))
        ev = says(three, [7, 0x30, 0x21, 2, 1, 0x5b], [7, 0x30, 0x22, 2, 0, 0x5b])
        check(chars(ev) == "\x1b" and [d.hex() for d in three.heard[3:]] == ["0120210900072002" + "00" * 5, "0120220900072002" + "00" * 5], "its guide button, and it was answered: %r" % [d.hex() for d in three.heard[3:]])
        three.heard.clear()
        down = list(idle); down[5] = 2
        says(three, down, idle, idle)
        pump(0.3)
        check([d.hex()[:4] + d.hex()[6:] for d in three.heard] == ["0900" + "09000f00006432ff00ff", "0900" + "09000f00000000ff00ff"], "the One shakes, and stops: %r" % [d.hex() for d in three.heard])
        three.heard.clear()
        says(three, [2, 0x20, 1, 0])
        check([d[0] for d in three.heard] == [5, 0x0a, 6], "it woke and announced itself: greeted again")
        hmp("device_del p%s" % three.port, 0.8)
        # A wireless mouse with a queue of its own, and a bad moment on the air
        air = pads.receiver()
        plug(air, "1.4", "mouse ready")
        def far(mark, want, secs=5):
            t0, dx = time.time(), 0
            while time.time() - t0 < secs and dx < want:
                pump(0.02)
                dx = sum(((m & 0xffff) ^ 0x8000) - 0x8000 for w, m in events(mark) if w == EV_MOUSE_MOVED)
            return dx, time.time() - t0
        mark = len(log)
        for i in range(400):
            air.input(bytes([0, 1, 0]))
        dx, secs = far(mark, 400)
        check(dx == 400, "400 reports at once all arrive: %d, in %.2f s" % (dx, secs))
        mark = len(log)
        air.trouble()
        wait("transfer error", 3)
        pump(0.5)
        for i in range(10):
            air.input(bytes([0, 1, 0]))
        dx, secs = far(mark, 10)
        check("transfer error" in log[mark:] and dx == 10, "after an error it is listened to again: %d" % dx)
        hmp("device_del p%s" % air.port, 0.8)

        # USB stick: brought up, read (single blocks, a 300-block read in
        # three commands), written, unplugged, then plugged in write-protected.
        wait("MSC-WRITE", 10)
        check("MSC-ATTACH usb0 %d rw" % nblocks in log, "USB stick: %d blocks, writable" % nblocks)
        check("MSC-READ usb0 ok" in log, "USB stick: reads return the right blocks")
        check("MSC-WRITE usb0 ok" in log, "USB stick: a written block reads back")
        mark = len(log)
        hmp("device_del stick", 1.5)
        wait("MSC-AFTER-GONE", 3)
        check("MSC-DETACH usb0" in log[mark:], "USB stick unplugged")
        check("MSC-AFTER-GONE -19" in log[mark:], "reads after unplugging fail with E_NODEV")
        with open(img, "rb") as f:
            f.seek(5 * 512)
            check(f.read(10) == b"NF-WRITTEN", "the write reached the image file")
        mark = len(log)
        hmp("drive_add 0 if=none,id=stickro,format=raw,readonly=on,file=" + img, 0.5)
        hmp("device_add usb-storage,bus=xhci.0,port=1.2,drive=stickro,id=stick2", 1.0)
        wait("MSC-WRITE", 10)
        check("MSC-ATTACH usb1 %d ro" % nblocks in log[mark:], "write-protected stick seen as read-only")
        check("MSC-READ usb1 ok" in log[mark:], "write-protected stick reads (full-speed, behind the hub)")
        check("MSC-WRITE usb1 refused" in log[mark:], "write-protected stick refuses writes")
        print("--- tail ---")
        print("\n".join(l for l in log.splitlines()[-12:]))
    finally:
        q.kill()
    if fails:
        print("usb: %d check(s) FAILED" % len(fails))
        sys.exit(1)
    print("usb: all checks passed")

if __name__ == "__main__":
    main()
