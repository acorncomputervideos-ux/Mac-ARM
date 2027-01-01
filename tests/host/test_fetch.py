#!/usr/bin/env python3
"""Web servers, good and bad, for test_fetch.   test_fetch.py PROGRAM"""
import datetime as dt
import os
import random
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

try:
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
except ImportError:
    print("test_fetch: skipped (python3-cryptography is not here)")
    sys.exit(0)
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import mkroots  # noqa: E402

now = dt.datetime.now(dt.timezone.utc)
rk, lk = ec.generate_private_key(ec.SECP384R1()), ec.generate_private_key(ec.SECP256R1())


def cert(cn, key, names):
    def name(s):
        return x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, s)])
    b = (x509.CertificateBuilder().subject_name(name(cn)).issuer_name(name("Test Root")).public_key(key.public_key()).serial_number(7)
         .not_valid_before(now - dt.timedelta(days=1)).not_valid_after(now + dt.timedelta(days=9)).add_extension(x509.BasicConstraints(not names, None), True))
    if names:
        b = b.add_extension(x509.SubjectAlternativeName([x509.DNSName(n) for n in names]), False)
    return b.sign(rk, hashes.SHA384())


tmp = tempfile.mkdtemp()
ROOTS = os.path.join(tmp, "roots")
with open(ROOTS, "wb") as f:
    f.write(mkroots.entry(cert("Test Root", rk, [])))
pem = os.path.join(tmp, "pem")
with open(pem, "wb") as f:
    f.write(cert("site.test", lk, ["site.test"]).public_bytes(serialization.Encoding.PEM) +
            lk.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
CTX = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
CTX.load_cert_chain(pem)

rnd = random.Random(9)
BIG = bytes(rnd.randrange(256) for _ in range(300000))
OK = b"HTTP/1.1 200 OK\r\n"
LEN = OK + b"Content-Type: Text/HTML; charset=utf-8\r\nContent-Length: %d\r\n\r\n"
CH = OK + b"Content-Type: image/png\r\nTransfer-Encoding: chunked\r\n\r\n"


def chunks(b):
    out, i = b"", 0
    while i < len(b):
        k = rnd.choice([1, 7, 100, 4096, 30000])
        out += b"%X\r\n" % len(b[i:i + k]) + b[i:i + k] + b"\r\n"
        i += k
    return out


posted = []
FAR = b"Signature=" + b"abcdefghij~-_%3D" * 200 + b"__"      # the BBC's are 2,300 letters, and no good without the last


def pages(path, body, port, cookie=b""):
    P = b"http://localhost:%d" % port
    if path == "/cookie":
        return [LEN % len(cookie) + cookie]
    return {
        "/len": [LEN % len(BIG) + BIG],
        "/extra": [LEN % 5 + b"hello and rubbish"],
        "/short": [LEN % 500 + b"x" * 100],
        "/close": [OK + b"\r\n", BIG[:70000]],
        "/chunks": [CH + chunks(BIG) + b"0\r\n\r\n"],
        "/cut": [CH + b"100\r\nabc"],
        "/slow": [b"HTT", 0.1, b"P/1.1 200 OK\r\nContent-Le", 0.1, b"ngth: 3\r\n\r", 0.1, b"\na", 0.1, b"bc"],
        "/empty": [LEN % 0],
        "/204": [b"HTTP/1.1 204 No Content\r\n\r\n"],
        "/100": [b"HTTP/1.1 100 Continue\r\n\r\n", 0.1, LEN % 2 + b"hi"],
        "/hop": [b"HTTP/1.1 302 Found\r\nLocation: /a/../len?x#y\r\nContent-Length: 0\r\n\r\n"],
        "/safe": [b"HTTP/1.1 301 Moved\r\nLocation: https://site.test/len\r\n\r\n"],
        "/far": [b"HTTP/1.1 302 Found\r\nLocation: /whole?" + FAR + b"\r\n\r\n"],
        "/whole": [LEN % len(path) + path.encode()],
        "/farther": [b"HTTP/1.1 302 Found\r\nLocation: /whole?" + FAR * 3 + b"\r\n\r\n"],
        "/round": [b"HTTP/1.1 302 Found\r\nLocation: " + P + b"/round\r\n\r\n"],
        "/odd": [b"HTTP/1.1 302 Found\r\nLocation: gopher://x/\r\n\r\n"],
        "/404": [b"HTTP/1.1 404 No\r\nContent-Length: 4\r\n\r\nnone"],
        "/enough": [LEN % len(BIG) + BIG],
        "/post": [LEN % len(body) + body],
        "/post303": [b"HTTP/1.1 303 See\r\nLocation: /got\r\n\r\n"],
        "/post307": [b"HTTP/1.1 307 Again\r\nLocation: /post\r\n\r\n"],
        "/ftp": [b"220 Welcome to the file server\r\n"],
        "/flood": [OK + b"X: " + b"y" * 60000],
        "/nothing": [],
        "/sign-in": [b"HTTP/1.1 302 Found\r\nSet-Cookie: who=duck; HttpOnly\r\nset-cookie:b=2; Path=/; Max-Age=90\r\nSet-Cookie: no=1; Path=/x\r\nLocation: /cookie\r\n\r\n"],
    }.get(path.split("?")[0], [LEN % 3 + b"got"])


def serve(ctx):
    s = socket.create_server(("127.0.0.1", 0), backlog=64)
    port = s.getsockname()[1]

    def one(c):
        try:
            c.settimeout(10)
            if ctx:
                c = ctx.wrap_socket(c, server_side=True)
            got = b""
            while b"\r\n\r\n" not in got:
                b = c.recv(4096)
                if not b:
                    return
                got += b
                if got[:1] == b"\x16" and not ctx:      # a secure hello, to a server that knows of no such thing
                    c.sendall(b"HTTP/1.1 400 Bad Request\r\n\r\n")
                    return
            head, body = got.split(b"\r\n\r\n", 1)
            n = [int(ln[16:]) for ln in head.split(b"\r\n") if ln.startswith(b"Content-Length: ")]
            while n and len(body) < n[0]:
                body += c.recv(4096)
            method, path, _ = head.decode().split("\r\n")[0].split(" ")
            posted.append((method, path, body))
            mine = b"".join(ln[8:] for ln in head.split(b"\r\n") if ln.startswith(b"Cookie: "))
            for p in pages(path, body, port, mine):
                if isinstance(p, bytes):
                    c.sendall(p)
                else:
                    time.sleep(p)
            if ctx:
                c.unwrap()
            else:
                c.shutdown(socket.SHUT_WR)
                while c.recv(4096):
                    pass
            c.close()
        except (OSError, ssl.SSLError, ValueError):
            pass

    def run():
        while True:
            c, _ = s.accept()
            threading.Thread(target=one, args=(c,), daemon=True).start()
    threading.Thread(target=run, daemon=True).start()
    return port


def total(b):
    v = 0
    for c in b:
        v = (v * 31 + c) & 0xffffffff
    return str(v)


web, safe = serve(None), serve(CTX)
W = "http://localhost:%d" % web
# address, what is posted, then what is expected: state 6 done, 7 failed; status; body; cut short; where it ended or why it failed
cases = [
    ("/sign-in", None, 6, 200, b"who=duck; b=2", 0, "/cookie"), ("/sign-in", None, 6, 200, b"who=duck; b=2", 0, "/cookie", "localhost"),
    ("/sign-in", None, 6, 200, b"", 0, "/cookie", "other.test"),
    ("/len", None, 6, 200, BIG, 0, W + "/len"), ("/extra", None, 6, 200, b"hello", 0, ""), ("/short", None, 6, 200, b"x" * 100, 1, ""),
    ("/close", None, 6, 200, BIG[:70000], 0, ""), ("/chunks", None, 6, 200, BIG, 0, "image/png"), ("/cut", None, 6, 200, b"abc", 1, ""),
    ("/slow", None, 6, 200, b"abc", 0, ""), ("/empty", None, 6, 200, b"", 0, "text/html"), ("/204", None, 6, 204, b"", 0, ""),
    ("/100", None, 6, 200, b"hi", 0, ""), ("/hop", None, 6, 200, BIG, 0, W + "/len?x"), ("/safe", None, 6, 200, BIG, 0, "https://site.test/len"),
    ("/far", None, 6, 200, b"/whole?" + FAR, 0, ""), ("/farther", None, 7, 302, None, 0, "too long"),
    ("/round", None, 7, 302, None, 0, "Too many"), ("/odd", None, 7, 302, None, 0, "doesn't work"), ("/404", None, 6, 404, b"none", 0, ""),
    ("/enough", None, 6, 200, None, 1, ""), ("/post", "a=1&b=2", 6, 200, b"a=1&b=2", 0, ""), ("/post303", "a=1", 6, 200, b"got", 0, "/got"),
    ("/post307", "a=1", 6, 200, b"a=1", 0, "/post"), ("/ftp", None, 7, None, None, 0, "isn't a web server"), ("/flood", None, 7, None, None, 0, "isn't a web server"),
    ("/nothing", None, 7, None, None, 0, "nothing back"), ("https://site.test/chunks", None, 6, 200, BIG, 0, ""),
    ("https://other.test/len", None, 7, None, None, 0, "secure connection"), ("http://localhost:1/", None, 7, None, None, 0, "Can't connect"),
    ("http://nowhere.test/", None, 7, None, None, 0, "Can't find"), ("https://localhost:%d/" % web, None, 7, None, None, 0, "secure connection"),
]
bad = 0
for k in range(0, len(cases), 9):
    jobs = [(c, subprocess.Popen([sys.argv[1], c[0] if "//" in c[0] else W + c[0], ROOTS, str(int(now.timestamp())), str(safe)] + ([c[1] or "", c[7]] if len(c) > 7 else [c[1]] if c[1] else []),
                                 stdout=subprocess.PIPE)) for c in cases[k:k + 9]]
    for (what, _, state, status, body, cut, has, *_), p in jobs:
        out = p.communicate(timeout=40)[0].decode()
        o = out.split("|")
        ok = p.returncode == 0 and o[0] == str(state) and (status is None or o[1] == str(status)) and o[6] == str(cut) and has in out
        if body is not None:
            ok = ok and o[4] == str(len(body)) and o[5] == total(body)
        if not ok:
            bad += 1
            print("  FAILED: %s: %d %s" % (what, p.returncode, out[:300]))
if ("GET", "/got", b"") not in posted:
    bad += 1
    print("  FAILED: a 303 is followed by a plain GET")
print("fetch: %s" % ("%d FAILED" % bad if bad else "%d servers dealt with as they should be" % len(cases)))
sys.exit(bool(bad))
