#!/usr/bin/env python3
"""Tests of file sharing (src/net/share.c, as tests/host/share_host.c) over
real connections. Original code.

    test_share.py SHARE_HOST CARD.img        as a program of this computer
    test_share.py sharetest.elf CARD.img     over Ninefold's own TCP/IP, in QEMU
"""
import http.client, os, shutil, socket, subprocess, sys, threading, time
from urllib.parse import quote

prog, card = sys.argv[1], sys.argv[2]
work = card + ".share"
shutil.copy(card, work)
with socket.socket() as s:
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
qemu = prog.endswith(".elf")
if qemu:                        # the card is in memory at 0x44000000: what is sent goes no further
    cmd = ["qemu-system-aarch64", "-M", "virt,highmem=off", "-cpu", "cortex-a72", "-m", "256", "-display", "none", "-kernel", prog,
           "-global", "virtio-mmio.force-legacy=false", "-serial", "stdio", "-monitor", "none",
           "-device", f"loader,file={work},addr=0x44000000,force-raw=on",
           "-netdev", f"user,id=n0,hostfwd=tcp:127.0.0.1:{port}-:80", "-device", "virtio-net-device,netdev=n0,mac=52:54:00:4e:46:01"]
else:
    cmd = [prog, work, str(port), "50"]
srv = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
fails = 0


def check(ok, what):
    global fails
    if not ok:
        fails += 1
        print("  FAIL", what)


cookie = ""


def ask(method, path, body=None, **h):
    c = http.client.HTTPConnection("127.0.0.1", port, timeout=20)
    h = {k.replace("_", "-"): v for k, v in h.items()}
    if cookie and "Cookie" not in h:
        h["Cookie"] = cookie
    c.request(method, path, body, h)
    r = c.getresponse()
    d = r.read()
    c.close()
    return r, d


for _ in range(200):            # until it answers
    try:
        if ask("GET", "/share.css")[0].status == 200:
            break
    except OSError:
        pass
    time.sleep(0.05)
try:
    # nothing without the password
    for p in ("/", "/files/", "/files/NINEBOOT", "/files/NINEBOOT/README.TXT", "/log.txt"):
        r, d = ask("GET", p)
        check(b"password" in d.lower() and b"README" not in d and b"ul>" not in d, "signed out: " + p)
    check(ask("PUT", "/files/NINEBOOT/x.txt", b"no")[0].status == 403, "signed out: no uploads")
    check(ask("GET", "/", Cookie="ninefold=")[1].count(b"password") > 0, "an empty key is no key")
    check(ask("POST", "/sign-in", "p=wrong")[0].status == 403, "a wrong password")
    r, d = ask("POST", "/sign-in", "p=fern-1234-lark")
    check(r.status == 403, "straight after a wrong one even the right one waits")
    time.sleep(1.1)
    r, d = ask("POST", "/sign-in", "p=fern%2D1234-lark")
    check(r.status == 303 and "HttpOnly" in r.getheader("Set-Cookie", ""), "signing in")
    cookie = r.getheader("Set-Cookie").split(";")[0]

    r, d = ask("GET", "/")
    check(r.status == 200 and b"NINEBOOT" in d, "the disks")
    r, d = ask("GET", "/files/NINEBOOT")
    check(b"README.TXT" in d and b"Music" in d and b'id="choose"' in d, "the card")
    check(b"ninefold<" not in d.replace(b"<title>", b""), "the ninefold folder is not listed")

    # what may not be had
    for p in ("ninefold", "ninefold/settings.txt", "NINEFOLD/settings.txt", "NINEFO~1/settings.txt", "Music/../ninefold/settings.txt",
              "Music/%2e%2e/ninefold/settings.txt", "Music%2f..%2fninefold/settings.txt", "%6einefold/settings.txt", ".Bin",
              "ninefold./settings.txt", "ninefold%20/settings.txt", "readme.txt", "ninefold%00/x", "./README.TXT"):
        r, d = ask("GET", "/files/NINEBOOT/" + p)
        check(r.status == 404, f"{p}: {r.status}")
    check(ask("GET", "/files/boot/ninefold/settings.txt")[0].status == 404, "/boot is not a way in")
    for p in ("ninefold", "ninefold/x.txt", "NINEFOLD", ".hidden", "Music/../y.txt", "README.TXT/x"):
        r, d = ask("PUT", "/files/NINEBOOT/" + p, b"no")
        check(r.status in (400, 403), f"PUT {p}: {r.status}")

    # there and back, small to large, with awkward names
    big = os.urandom(3_000_001)
    for name, data in (("Hello there.txt", b"hi"), ("nothing.bin", b""), ("Café & <b>.txt", b"accents"), ("big.dat", big)):
        r, d = ask("PUT", "/files/NINEBOOT/Music/" + quote(name), data)
        check(r.status == 201, f"sending {name}: {r.status} {d}")
        kept = name.replace("<", "_").replace(">", "_")
        r, d = ask("GET", "/files/NINEBOOT/Music/" + quote(kept))
        check(r.status == 200 and d == data, f"getting {kept}: {r.status}, {len(d)} bytes")
    r, d = ask("PUT", "/files/NINEBOOT/Music/Hello%20there.txt", b"second", Expect="100-continue")
    check(r.status == 201, "the same name again")
    check(ask("GET", "/files/NINEBOOT/Music/Hello%20there.txt")[1] == b"hi", "the first is untouched")
    check(ask("GET", "/files/NINEBOOT/Music/Hello%20there%202.txt")[1] == b"second", "the second has a number")
    r, d = ask("PUT", "/files/NINEBOOT/My%20Things?folder", b"")
    check(r.status == 201 and b"My Things" in ask("GET", "/files/NINEBOOT")[1], "a new folder")
    check(ask("PUT", "/files/NINEBOOT/My%20Things?folder", b"")[0].status == 409, "one with that name")
    page = ask("GET", "/files/NINEBOOT/Music")[1]
    check(b"&amp; _b_" in page and b"<b>.txt" not in page, "names are escaped")

    # parts of a file
    u = "/files/NINEBOOT/Music/big.dat"
    for rng, want in (("bytes=0-99", big[:100]), ("bytes=2999990-", big[2999990:]), ("bytes=-5", big[-5:]),
                      ("bytes=100000-9999999", big[100000:])):
        r, d = ask("GET", u, Range=rng)
        check(r.status == 206 and d == want, f"range {rng}: {r.status}, {len(d)}")
    check(ask("GET", u, Range="bytes=3000001-")[0].status == 416, "a range past the end")
    r, d = ask("HEAD", u)
    check(r.status == 200 and r.getheader("Content-Length") == str(len(big)) and not d, "HEAD")

    # too much, rubbish, and people who leave
    check(ask("PUT", "/files/NINEBOOT/huge.dat", b"", Content_Length="3000000000")[0].status == 507, "no room")
    for junk in (b"\0\0\0\0", b"GET", b"GET /" + b"a" * 5000, b"\r\n\r\n", b"PUT /files/NINEBOOT/a HTTP/1.1\r\nContent-Length: x\r\n\r\n",
                 b"POST /sign-in HTTP/1.1\r\n\r\n", b"GET /files/%zz HTTP/1.1\r\n\r\n"):
        s = socket.create_connection(("127.0.0.1", port), 5)
        s.sendall(junk)
        s.close()
    s = socket.create_connection(("127.0.0.1", port), 5)
    s.sendall(b"PUT /files/NINEBOOT/half.dat HTTP/1.1\r\nCookie: %s\r\nContent-Length: 100000\r\n\r\n" % cookie.encode() + b"x" * 5000)
    time.sleep(0.2)
    s.close()
    idle = [socket.create_connection(("127.0.0.1", port), 5) for _ in range(5)]       # a browser's spare connections
    got = []
    ts = [threading.Thread(target=lambda: got.append(ask("GET", u)[1] == big)) for _ in range(6)]
    [t.start() for t in ts]
    [t.join() for t in ts]
    check(got == [True] * 6, "six at a time, with others idle")
    [s.close() for s in idle]
    d = ask("GET", "/files/NINEBOOT")[1]
    check(b"half.dat" not in d and b"arriving" not in d, "half a file is not kept")
    r, d = ask("POST", "/sign-out", "")
    check("Max-Age=0" in r.getheader("Set-Cookie", ""), "signing out")
finally:
    srv.terminate()
    log = srv.communicate(timeout=10)[0].decode(errors="replace")
    if sys.exc_info()[0]:
        print(log[-3000:])
check(qemu or srv.returncode == 0, "the server ended well")
check("EXCEPTION" not in log, "no exceptions")
if fails or "ERROR" in log:
    print(log[-3000:])
if shutil.which("fsck.fat") and not qemu:
    with open(work, "rb") as f, open(work + ".p1", "wb") as o:
        f.seek(454)
        f.seek(int.from_bytes(f.read(4), "little") * 512)
        shutil.copyfileobj(f, o)
    r = subprocess.run(["fsck.fat", "-n", work + ".p1"], capture_output=True, text=True)
    check(r.returncode == 0, "fsck.fat: " + r.stdout[-400:])
    os.unlink(work + ".p1")
os.unlink(work)
print("share" + (" in QEMU" if qemu else "") + ": " + ("all passed" if not fails else f"{fails} FAILED"))
sys.exit(1 if fails else 0)
