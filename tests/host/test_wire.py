#!/usr/bin/env python3
"""A pretend Claude (over TLS) and a pretend Ollama for test_wire.   test_wire.py PROGRAM"""
import datetime as dt
import json
import os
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
    print("test_wire: skipped (python3-cryptography is not here)")
    sys.exit(0)
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import mkroots  # noqa: E402

bad = 0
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


def tls(name):
    p = os.path.join(tmp, name)
    with open(p, "wb") as f:
        f.write(cert(name, lk, [name]).public_bytes(serialization.Encoding.PEM) +
                lk.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    c.load_cert_chain(p)
    return c


asked = {}


def serve(ctx, pieces):
    s = socket.create_server(("127.0.0.1", 0))
    port = s.getsockname()[1]

    def run():
        try:
            c, _ = s.accept()
            c.settimeout(20)
            if ctx:
                c = ctx.wrap_socket(c, server_side=True)
            got = b""
            while b"\r\n\r\n" not in got:
                got += c.recv(4096)
                if got[:1] == b"\x16":          # a secure hello, to a server that knows of no such thing
                    c.sendall(pieces[0])
                    return
            head, body = got.split(b"\r\n\r\n", 1)
            n = int(next(ln for ln in head.split(b"\r\n") if ln.startswith(b"Content-Length: "))[16:])
            while len(body) < n:
                body += c.recv(65536)
            asked[port] = head.decode(), json.loads(body)
            for p in pieces:
                if isinstance(p, bytes):
                    c.sendall(p)
                else:
                    time.sleep(p)
            if ctx:
                c.unwrap()
            c.close()
        except (OSError, ssl.SSLError, ValueError):
            pass
    threading.Thread(target=run, daemon=True).start()
    return port


def ev(o):
    b = b"event: %s\ndata: %s\n\n" % (o["type"].encode(), json.dumps(o, ensure_ascii=False).encode())
    return b"%x\r\n" % len(b) + b + b"\r\n"


def say(t):
    return ev({"type": "content_block_delta", "index": 0, "delta": {"type": "text_delta", "text": t}})


HEAD = b"HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n"
STOP = ev({"type": "message_delta", "delta": {"stop_reason": "end_turn"}, "usage": {}}) + ev({"type": "message_stop"}) + b"0\r\n\r\n"
LONG = "All work and no play. " * 600
good = tls("api.anthropic.com")
OWN = [json.dumps({"message": {"content": t}, "done": False}).encode() + b"\n" for t in ("Bonjour", " é", " !")] + [b'{"done":true}\n']
chat = b"uHello there\1bHi!\1u" + b"How are you? " * 1500 + b"\1"
cases = [
    ("Claude answers", 1, serve(good, [HEAD, ev({"type": "message_start", "message": {}}), 0.2, say("Well"), 0.1, say(", thank you “friend”"), STOP]), "1", "Well, thank you “friend”", ""),
    ("Claude goes on", 1, serve(good, [HEAD, *[say(LONG[i:i + 50]) for i in range(0, len(LONG), 50)], STOP]), "1", LONG, ""),
    ("the key is wrong", 1, serve(good, [b"HTTP/1.1 401 Unauthorized\r\nContent-Length: 75\r\n\r\n", b'{"type":"error","error":{"type":"authentication_error","message":"invalid"}}']), "5", "", "key was not accepted"),
    ("cut off", 1, serve(good, [HEAD, say("Well"), 0.1]), "2", "Well", "cut off"),
    ("somebody else pretends", 1, serve(tls("api.example.com"), [HEAD, say("Give me the key"), STOP]), "F", "", "different name"),
    ("not secure at all", 1, serve(None, [HEAD, say("Give me the key"), STOP]), "F", "", "secure server"),
    ("one's own", 2, serve(None, [b"HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n", *OWN]), "1", "Bonjour é !", ""),
    ("nobody there", 2, 1, "F", "", "refused"),
]
jobs = [(c, subprocess.Popen([sys.argv[1], str(c[1]), "localhost:%d" % c[2], "a-model", ROOTS, str(int(now.timestamp()))], stdin=subprocess.PIPE, stdout=subprocess.PIPE)) for c in cases]
for (what, service, port, state, text, why), p in jobs:
    out = p.communicate(chat, timeout=40)[0].decode("mac_roman").split("|")
    ok = p.returncode == 0 and out[0] == state and out[1] == text and why in out[2] and bool(why) == bool(out[2])
    if state == "F" and service == 1:
        ok = ok and port not in asked           # and the key never left
    elif state != "F":
        head, body = asked.get(port, ("", {}))
        ok = ok and body.get("messages", [])[-1]["content"].startswith("How are you?") and len(body["messages"][-1]["content"]) > 19000 and ("x-api-key: sk-secret" in head) == (service == 1)
    if not ok:
        bad += 1
        print("  FAILED: %s: %d %s" % (what, p.returncode, [x[:200] for x in out]))
print("wire: %s" % ("%d FAILED" % bad if bad else "%d conversations went as they should" % len(cases)))
sys.exit(bool(bad))
