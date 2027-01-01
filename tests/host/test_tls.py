#!/usr/bin/env python3
"""Runs test_tls against Python's cryptography library and OpenSSL's server.

    test_tls.py PROGRAM

Needs python3-cryptography and openssl. Servers listen on 127.0.0.1 only.
"""
import datetime as dt
import glob
import hashlib
import hmac
import ipaddress
import os
import random
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
import warnings

try:
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec, padding, rsa, utils, x25519
    from cryptography.hazmat.primitives.ciphers.aead import AESGCM, ChaCha20Poly1305
    from cryptography.hazmat.primitives.kdf.hkdf import HKDFExpand
    from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID
except ImportError:
    print("test_tls: skipped (python3-cryptography is not here)")
    sys.exit(0)

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import mkroots  # noqa: E402

PROG = sys.argv[1]
R = random.Random(11)
NOW = dt.datetime(2026, 6, 1, tzinfo=dt.timezone.utc)
STAMP = str(int(NOW.timestamp()))
SHA = {256: hashes.SHA256(), 384: hashes.SHA384(), 512: hashes.SHA512()}
fails = 0


def check(ok, what):
    global fails
    if not ok:
        fails += 1
        print("  FAILED:", what)


def h(b):
    return b.hex() or "-"


def vectors(path):
    out = []
    for bits in (256, 384, 512):
        for n in list(range(0, 260)) + [1000, 5000]:
            m = R.randbytes(n)
            out.append((f"sha{bits}", hashlib.new(f"sha{bits}", m).digest(), m))
    for n in (0, 1, 32, 64, 65, 200):
        k, m = R.randbytes(n), R.randbytes(77)
        out.append(("hmac", hmac.new(k, m, "sha256").digest(), k, m))
    for n in (12, 16, 32, 33, 64):
        k, m = R.randbytes(32), R.randbytes(40)
        out.append(("hkdf", HKDFExpand(hashes.SHA256(), n, m).derive(k), k, m))
    for i in range(150):
        a, b = x25519.X25519PrivateKey.generate(), x25519.X25519PrivateKey.generate()
        raw = a.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
        pub = b.public_key().public_bytes_raw()
        if i % 10 == 9:                         # any 32 bytes are a point, or its twin's
            pub = R.randbytes(31) + b"\xff"
        out.append(("x25519", a.exchange(x25519.X25519PublicKey.from_public_bytes(pub)), raw, pub))
        out.append(("x25519", a.public_key().public_bytes_raw(), raw, b""))
    out.append(("x25519", b"", R.randbytes(32), bytes(32)))             # nowhere: must be refused
    out.append(("x25519", b"", R.randbytes(32), b"\1" + bytes(31)))
    order = 0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551
    for i in range(80):
        a, b = ec.generate_private_key(ec.SECP256R1()), ec.generate_private_key(ec.SECP256R1())
        if i < 8:                               # small ones, the last ones, and the generator itself
            a = ec.derive_private_key((1, 2, 3, 16, order - 1, order - 2, order // 2, order // 2 + 1)[i], ec.SECP256R1())
        if i in (1, 4, 9):
            b = ec.derive_private_key(1, ec.SECP256R1())
        k = a.private_numbers().private_value
        pub = [x.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint) for x in (a, b)]
        both = ec.derive_private_key(k * b.private_numbers().private_value % order, ec.SECP256R1()).public_key()
        want = both.public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
        assert want[1:33] == a.exchange(ec.ECDH(), b.public_key())
        out.append(("p256", pub[0], k.to_bytes(32, "big"), b""))
        out.append(("p256", want, k.to_bytes(32, "big"), pub[1]))
        if k + order < 1 << 256:
            out.append(("p256", want, (k + order).to_bytes(32, "big"), pub[1]))
        out.append(("p256", b"", k.to_bytes(32, "big"), pub[1][:-1] + bytes([pub[1][-1] ^ 1])))          # off the curve
    out += [("p256", b"", k.to_bytes(32, "big"), b"\2" + pub[1][1:]), ("p256", b"", k.to_bytes(32, "big"), b"\4" + bytes(64)),
            ("p256", b"", bytes(32), pub[1]), ("p256", b"", order.to_bytes(32, "big"), pub[1]), ("p256", b"", k.to_bytes(32, "big"), b"\4" + b"\xff" * 64)]
    for n in list(range(0, 70)) + [255, 256, 1000, 16385]:
        k, no, ad, m = R.randbytes(32), R.randbytes(12), R.randbytes(n % 23), R.randbytes(n)
        out.append(("chacha", ChaCha20Poly1305(k).encrypt(no, m, ad), k, no, ad, m))
        out.append(("aes", AESGCM(k[:16]).encrypt(no, m, ad), k[:16], no, ad, m))
    k = b"\xff" * 32
    out.append(("chacha", ChaCha20Poly1305(k).encrypt(b"\xff" * 12, b"\xff" * 640, b"\xff" * 32), k, b"\xff" * 12, b"\xff" * 32, b"\xff" * 640))
    yes, no = b"\1", b"\0"

    def spoil(b):
        i = R.randrange(len(b))
        return b[:i] + bytes([b[i] ^ (1 << R.randrange(8))]) + b[i + 1:]
    for size in (2048, 3072, 4096, 2049, 2055):
        key = rsa.generate_private_key(65537, size)
        n = key.public_key().public_numbers().n.to_bytes((size + 7) // 8, "big")
        for bits in (256, 384, 512):
            for _ in range(3):
                d = R.randbytes(bits // 8)
                pre = utils.Prehashed(SHA[bits])
                s1 = key.sign(d, padding.PKCS1v15(), pre)
                s2 = key.sign(d, padding.PSS(padding.MGF1(SHA[bits]), bits // 8), pre)
                out += [("pkcs1", yes, b"", n, d, s1), ("pss", yes, b"", n, d, s2), ("pkcs1", no, b"", n, d, s2), ("pss", no, b"", n, d, s1),
                        ("pkcs1", no, b"", n, d, spoil(s1)), ("pss", no, b"", n, d, spoil(s2)), ("pkcs1", no, b"", n, spoil(d), s1),
                        ("pss", no, b"", n, spoil(d), s2), ("pkcs1", no, b"", n, d, n), ("pss", no, b"", n, d, bytes(len(n)))]
    for curve, size in ((ec.SECP256R1(), 32), (ec.SECP384R1(), 48)):
        order = {32: 0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551,
                 48: 0xffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf581a0db248b0a77aecec196accc52973}[size]
        for i in range(60):
            key = ec.generate_private_key(curve) if i else ec.derive_private_key(1, curve)      # the generator itself, too
            q = key.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
            bits = (256, 384, 512)[i % 3]
            d = R.randbytes(bits // 8)
            if i == 4:
                d = bytes(bits // 8)
            if i == 5:
                d = b"\xff" * (bits // 8)
            s = key.sign(d, ec.ECDSA(utils.Prehashed(SHA[bits])))
            r, v = utils.decode_dss_signature(s)
            out += [("ecdsa", yes, b"", q, d, s), ("ecdsa", yes, b"", q, d, utils.encode_dss_signature(r, order - v)),
                    ("ecdsa", no, b"", q, d, utils.encode_dss_signature(r, 0)), ("ecdsa", no, b"", q, d, utils.encode_dss_signature(0, v)),
                    ("ecdsa", no, b"", q, d, utils.encode_dss_signature(v, r)), ("ecdsa", no, b"", spoil(q), d, s),
                    ("ecdsa", no, b"", q, d, s + b"\0"), ("ecdsa", no, b"", q, d, s[:-1])]
            if any(d):
                bad = bytes([d[0] ^ 1]) + d[1:]
                out.append(("ecdsa", no, b"", q, bad, s))
            if r + order < 1 << (8 * size):
                out.append(("ecdsa", no, b"", q, d, utils.encode_dss_signature(r + order, v)))
    with open(path, "w") as f:
        for v in out:
            f.write(" ".join([v[0]] + [h(b) for b in v[1:]]) + "\n")


def name(cn):
    return x509.Name([x509.NameAttribute(NameOID.ORGANIZATION_NAME, "Ninefold's tests"), x509.NameAttribute(NameOID.COMMON_NAME, cn)])


def issue(cn, key, by=None, by_key=None, ca=False, names=(), days=(-30, 300), path=None, sha=None, eku=None, limits=None, usage=True, odd=False):
    b = (x509.CertificateBuilder().subject_name(name(cn)).issuer_name(name(by or cn)).public_key(key.public_key())
         .serial_number(x509.random_serial_number()).not_valid_before(NOW + dt.timedelta(days=days[0])).not_valid_after(NOW + dt.timedelta(days=days[1]))
         .add_extension(x509.BasicConstraints(ca, path if ca else None), critical=True))
    if names:
        b = b.add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.ip_address(n)) if n[0].isdigit() else x509.DNSName(n) for n in names]), False)
    if eku:
        b = b.add_extension(x509.ExtendedKeyUsage(eku), False)
    if limits:
        b = b.add_extension(x509.NameConstraints([x509.DNSName(limits)], None), True)
    if ca:
        b = b.add_extension(x509.KeyUsage(not usage, False, False, False, False, usage, usage, False, False), True)
    if odd:
        b = b.add_extension(x509.UnrecognizedExtension(x509.ObjectIdentifier("1.2.3.4"), b"\5\0"), True)
    return b.sign(by_key or key, sha or hashes.SHA256())


def pem(*certs):
    return b"".join(c.public_bytes(serialization.Encoding.PEM) for c in certs)


def keyfile(k):
    return k.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())


PAGE = bytes(R.getrandbits(8) for _ in range(300000))


class Server:
    """OpenSSL behind Python's ssl: answers each connection with PAGE."""

    def __init__(self, tmp, cert, key, setup=None, cut=False, through=None):
        self.ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        n = os.path.join(tmp, "s%d" % R.randrange(1 << 40))
        with open(n, "wb") as f:
            f.write(cert + key)
        self.ctx.load_cert_chain(n)
        if setup:
            setup(self.ctx)
        self.cut, self.got = cut, 0
        self.sock = socket.create_server(("127.0.0.1", 0))
        self.port = self.sock.getsockname()[1]
        threading.Thread(target=self.run, daemon=True).start()

    def run(self):
        while True:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            threading.Thread(target=self.serve, args=(c,), daemon=True).start()

    def serve(self, c):
        c.settimeout(20)
        try:
            s = self.ctx.wrap_socket(c, server_side=True)
            buf = b""
            while b"\r\n\r\n" not in buf:
                buf += s.recv(4096)
            head, rest = buf.split(b"\r\n\r\n", 1)
            want, n = int(head.split(b"X-Length: ")[1]), len(rest)
            while n < want:
                n += len(s.recv(65536))
            self.got = n
            s.sendall(PAGE)
            if self.cut:
                c.close()
            else:
                s.unwrap()
        except (OSError, ssl.SSLError):
            pass
        c.close()


def checksum(b):
    v = 0
    for x in b:
        v = (v * 31 + x) & 0xffffffff
    return v


SUM = checksum(PAGE)
how = ()


def get(port, host, roots, step=20000, more=0, now=STAMP):
    p = subprocess.run([PROG, "get", str(port), host, now, roots, str(step), str(more)], capture_output=True, text=True, timeout=60)
    if p.returncode or not p.stdout:
        print(p.stdout, p.stderr[-3000:])
        return (99, 0, 0)
    a = p.stdout.split()
    global how
    how = (int(a[3]), a[4], int(a[5]))          # the version, the suite, the exchange
    return int(a[0]), int(a[1]), int(a[2])


# (Bytes 1 and 2 of a record in the open are a version that RFC 8446 says to ignore.)
def meddler(port, at, flip, ours=False):
    """A machine in the middle that changes one byte of what the server says (or of what we do)."""
    s = socket.create_server(("127.0.0.1", 0))

    def run():
        c, _ = s.accept()
        d = socket.create_connection(("127.0.0.1", port))

        def pipe(a, b, meddle):
            n = 0
            try:
                while True:
                    x = a.recv(4096)
                    if not x:
                        break
                    if meddle and n <= at < n + len(x):
                        i = at - n
                        x = x[:i] + bytes([x[i] ^ flip]) + x[i + 1:]
                    n += len(x)
                    b.sendall(x)
            except OSError:
                pass
            for q in (a, b):
                try:
                    q.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
        threading.Thread(target=pipe, args=(c, d, ours), daemon=True).start()
        pipe(d, c, not ours)
    threading.Thread(target=run, daemon=True).start()
    return s.getsockname()[1]


def main():
    warnings.simplefilter("ignore")
    tmp = tempfile.mkdtemp()
    started = time.time()
    v = os.path.join(tmp, "vectors")
    vectors(v)
    check(subprocess.run([PROG, "vectors", v]).returncode == 0, "vectors")
    check(subprocess.run([PROG, "roots"]).returncode == 0, "the list of roots")
    real = []
    for i, c in enumerate(glob.glob("/usr/share/ca-certificates/mozilla/*.crt")):
        with open(c, "rb") as f:
            one = x509.load_pem_x509_certificate(f.read())
        if not mkroots.entry(one):              # a kind of key we leave out
            continue
        der = one.public_bytes(serialization.Encoding.DER)
        real.append(os.path.join(tmp, "real%d" % i))
        with open(real[-1], "wb") as f:
            f.write(der)
    if real:
        check(subprocess.run([PROG, "selves"] + real).returncode == 0, "real authorities")

    p256, p384, rsa2 = (lambda: ec.generate_private_key(ec.SECP256R1())), (lambda: ec.generate_private_key(ec.SECP384R1())), (lambda: rsa.generate_private_key(65537, 2048))
    rk, ik, lk, xk = p384(), p256(), p256(), rsa2()
    root = issue("Root", rk, ca=True, sha=hashes.SHA384())
    rroot = issue("RSA Root", xk, ca=True)
    inter = issue("Middle", ik, "Root", rk, ca=True, sha=hashes.SHA384(), path=0, eku=[ExtendedKeyUsageOID.SERVER_AUTH])
    host = "www.example.org"
    roots = os.path.join(tmp, "roots")
    with open(roots, "wb") as f:
        f.write(mkroots.entry(root) + mkroots.entry(rroot))
    leaf = issue("leaf", lk, "Middle", ik, names=[host])
    good = pem(leaf, inter)

    # ---- servers that should be believed
    def suite(s):
        return lambda c: c.set_ciphersuites(s) if hasattr(c, "set_ciphersuites") else None
    ok = [("ECDSA P-256", good, lk, None, host)]
    for label, k in (("RSA", rsa2()), ("P-384", p384())):
        ok.append((label + " leaf", pem(issue("leaf", k, "Middle", ik, names=[host]), inter), k, None, host))
    ok.append(("RSA all the way", pem(issue("leaf", xk2 := rsa.generate_private_key(65537, 3072), "RSA Root", xk, names=[host], sha=hashes.SHA512())), xk2, None, host))
    ok.append(("extra and jumbled certificates", pem(leaf, rroot, root, inter), lk, None, host))
    ok.append(("a star name", pem(issue("leaf", lk, "Middle", ik, names=["a.net", "*.example.org"]), inter), lk, None, "WWW.Example.org"))
    lim = issue("Limited", ik, "Root", rk, ca=True, sha=hashes.SHA384(), limits="example.org")
    ok.append(("a limited authority within its limits", pem(issue("leaf", lk, "Limited", ik, names=[host]), lim), lk, None, host))

    def ask(c):
        c.verify_mode = ssl.CERT_OPTIONAL
        c.load_verify_locations(cadata=pem(root).decode())
    ok.append(("a server that asks who we are", good, lk, ask, host))
    for label, cert, key, setup, who in ok:
        s = Server(tmp, cert, keyfile(key), setup)
        check(get(s.port, who, roots) == (0, len(PAGE), SUM), label)
    s = Server(tmp, good, keyfile(lk))
    for step in (1000, 77):
        check(get(s.port, host, roots, step) == (0, len(PAGE), SUM), "%d bytes at a time" % step)
    check(get(s.port, host, roots, more=200000) == (0, len(PAGE), SUM) and s.got == 200000, "sending 200,000 bytes")
    s = Server(tmp, good, keyfile(lk), cut=True)
    check(get(s.port, host, roots)[0] == 1, "a connection cut short is noticed")

    # ---- and servers that should not
    ek = p256()
    evil = issue("Root", ek, ca=True)
    UNTRUSTED, NAME, DATE, CERT, VERSION, TAMPERED = -205, -206, -207, -208, -202, -204
    old = issue("Middle", ik, "Root", rk, ca=True, sha=hashes.SHA384(), days=(-300, -2))
    notca = issue("Middle", ik, "Root", rk, sha=hashes.SHA384())
    nosign = issue("Middle", ik, "Root", rk, ca=True, usage=False, sha=hashes.SHA384())
    deep = issue("Deeper", ek, "Middle", ik, ca=True)
    forged = bytearray(leaf.public_bytes(serialization.Encoding.DER))
    forged[-9] ^= 4
    forged = x509.load_der_x509_certificate(bytes(forged))
    bad = [
        ("a name that is not in it", good, lk, "example.org", NAME),
        ("a star does not cover two labels", pem(issue("leaf", lk, "Middle", ik, names=["*.org"]), inter), lk, host, NAME),
        ("a star over a whole country", pem(issue("leaf", lk, "Middle", ik, names=["*.org"]), inter), lk, "example.org", NAME),
        ("no name at all", pem(issue(host, lk, "Middle", ik), inter), lk, host, NAME),
        ("a made-up root of the right name", pem(issue("leaf", lk, "Root", ek, names=[host]), evil), lk, host, UNTRUSTED),
        ("vouched for by itself", pem(issue(host, lk, names=[host])), lk, host, UNTRUSTED),
        ("the middle one missing", pem(leaf), lk, host, UNTRUSTED),
        ("out of date", pem(issue("leaf", lk, "Middle", ik, names=[host], days=(-90, -1)), inter), lk, host, DATE),
        ("not yet begun", pem(issue("leaf", lk, "Middle", ik, names=[host], days=(5, 90)), inter), lk, host, DATE),
        ("a middle one out of date", pem(leaf, old), lk, host, DATE),
        ("a middle one that is no authority", pem(leaf, notca), lk, host, UNTRUSTED),
        ("a middle one that may not sign", pem(leaf, nosign), lk, host, UNTRUSTED),
        ("deeper than allowed", pem(issue("leaf", lk, "Deeper", ek, names=[host]), deep, inter), lk, host, UNTRUSTED),
        ("a forged signature", pem(forged, inter), lk, host, UNTRUSTED),
        ("an authority beyond its limits", pem(issue("leaf", lk, "Limited", ik, names=["other.net"]), lim), lk, "other.net", UNTRUSTED),
        ("a certificate for something else", pem(issue("leaf", lk, "Middle", ik, names=[host], eku=[ExtendedKeyUsageOID.CODE_SIGNING]), inter), lk, host, CERT),
        ("an unknown demand", pem(issue("leaf", lk, "Middle", ik, names=[host], odd=True), inter), lk, host, CERT),
    ]
    for label, cert, key, who, want in bad:
        got = get(Server(tmp, cert, keyfile(key)).port, who, roots)
        check(got == (want, 0, 0), "%s: got %s" % (label, got))

    def only12(c):
        c.maximum_version = ssl.TLSVersion.TLSv1_2

    # ---- TLS 1.2, as older servers have it
    def old(ciphers=None, curve=None, ems=True, who=False):
        def setup(c):
            only12(c)
            if ciphers:
                c.set_ciphers(ciphers)
            if curve:
                c.set_ecdh_curve(curve)
            if not ems:
                c.options |= 1                  # SSL_OP_NO_EXTENDED_MASTER_SECRET
            if who:
                ask(c)
        return setup
    rc = pem(issue("leaf", rsl := rsa2(), "Middle", ik, names=[host]), inter)
    p3c = pem(issue("leaf", p3l := p384(), "Middle", ik, names=[host]), inter)
    older = [
        ("its own choice", good, lk, old(), None),
        ("ECDSA and ChaCha", good, lk, old("ECDHE-ECDSA-CHACHA20-POLY1305"), "cca9"),
        ("ECDSA and AES", good, lk, old("ECDHE-ECDSA-AES128-GCM-SHA256"), "c02b"),
        ("RSA and ChaCha", rc, rsl, old("ECDHE-RSA-CHACHA20-POLY1305"), "cca8"),
        ("RSA and AES", rc, rsl, old("ECDHE-RSA-AES128-GCM-SHA256"), "c02f"),
        ("P-256 for the exchange", rc, rsl, old("ECDHE-RSA-AES128-GCM-SHA256", "prime256v1"), "c02f"),
        ("the older master secret", rc, rsl, old("ECDHE-RSA-AES128-GCM-SHA256", "prime256v1", False), "c02f"),
        ("the older master secret, ChaCha", good, lk, old("ECDHE-ECDSA-CHACHA20-POLY1305", None, False), "cca9"),
        ("one that asks who we are", good, lk, old(who=True), None),
    ]
    for label, cert, key, setup, want in older:
        s = Server(tmp, cert, keyfile(key), setup)
        for step in (20000, 777):
            got = get(s.port, host, roots, step)
            check(got == (0, len(PAGE), SUM) and how[0] == 12 and (not want or how[1] == want), "TLS 1.2, %s: %s %s" % (label, got, how))
            check(how[2] == (23 if "P-256 for" in label else how[2]), "the exchange: %s" % (how,))
    for cert, key, c in ((good, lk, "ECDHE-ECDSA-CHACHA20-POLY1305"), (rc, rsl, "ECDHE-RSA-AES128-GCM-SHA256")):
        s = Server(tmp, cert, keyfile(key), old(c))
        check(get(s.port, host, roots, more=200000) == (0, len(PAGE), SUM) and s.got == 200000, "TLS 1.2: sending 200,000 bytes")
        check(get(Server(tmp, cert, keyfile(key), old(c), cut=True).port, host, roots)[0] == 1, "TLS 1.2: one cut short")
        seen = {}
        for at in [5, 9, 40, 60, 78, 90, 100, 130, 500, 900, 1100, 1300, 1400, 1500, 1600] + [R.randrange(1800, 290000) for _ in range(8)]:
            e, n, _ = get(meddler(s.port, at, 1 << R.randrange(8)), host, roots)
            seen[e] = seen.get(e, 0) + 1
            check(e != 0, "TLS 1.2: a byte changed at %d went unnoticed" % at)
        print("  TLS 1.2, a byte changed on the way: %s" % ", ".join("%d x %d" % (b, a) for a, b in sorted(seen.items())))
    for label, cert, key, who, want in bad:
        got = get(Server(tmp, cert, keyfile(key), only12).port, who, roots)
        check(got == (want, 0, 0), "TLS 1.2, %s: got %s" % (label, got))
    for c in ("ECDHE-ECDSA-AES128-SHA256", "ECDHE-ECDSA-AES256-GCM-SHA384"):
        check(get(Server(tmp, good, keyfile(lk), old(c)).port, host, roots)[0] == VERSION, "an old cipher, " + c)
    check(get(Server(tmp, p3c, keyfile(p3l), old()).port, host, roots)[0] == VERSION, "TLS 1.2, a P-384 key: that curve is not offered")
    check(get(Server(tmp, rc, keyfile(rsl), old("AES128-GCM-SHA256")).port, host, roots)[0] == VERSION, "no exchange of keys")
    s = Server(tmp, good, keyfile(lk), lambda c: c.set_ecdh_curve("prime256v1"))
    check(get(s.port, host, roots) == (0, len(PAGE), SUM) and how[0] == 13 and how[2] == 23, "TLS 1.3 over P-256: %s" % (how,))
    # somebody takes TLS 1.3 out of what we offer: the server's 1.2 must not be believed
    s = Server(tmp, good, keyfile(lk))
    name_at = 5 + 4 + 2 + 32 + 33 + 2 + 12 + 2 + 2
    versions = name_at + 9 + len(host)
    check(get(meddler(s.port, versions + 1, 0x80, True), host, roots)[0] == TAMPERED, "a downgrade: %s" % (how,))
    s = Server(tmp, good, keyfile(lk))
    seen = {}
    spots = [5, 9, 12, 40, 60, 78, 90, 100, 126, 130, 140, 200, 500, 900, 1300, 1500] + [R.randrange(1800, 290000) for _ in range(12)]
    for at in spots:
        e, n, _ = get(meddler(s.port, at, 1 << R.randrange(8)), host, roots)
        seen[e] = seen.get(e, 0) + 1
        check(e != 0, "a byte changed at %d went unnoticed" % at)
    print("  a byte changed on the way, %d times: %s" % (len(spots), ", ".join("%d x %d" % (b, a) for a, b in sorted(seen.items()))))

    # ---- openssl itself: AES only, ChaCha only, new keys in mid-talk
    for args, what in ((["-ciphersuites", "TLS_AES_128_GCM_SHA256"], "AES-128-GCM"), (["-ciphersuites", "TLS_CHACHA20_POLY1305_SHA256"], "ChaCha20-Poly1305")):
        c, k = os.path.join(tmp, "c.pem"), os.path.join(tmp, "k.pem")
        with open(c, "wb") as f:
            f.write(good)
        with open(k, "wb") as f:
            f.write(keyfile(lk))
        with socket.create_server(("127.0.0.1", 0)) as x:
            port = x.getsockname()[1]
        p = subprocess.Popen(["openssl", "s_server", "-accept", "127.0.0.1:%d" % port, "-cert", c, "-cert_chain", c, "-key", k, "-tls1_3", "-www"] + args,
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(50):
            try:
                socket.create_connection(("127.0.0.1", port), 1).close()
                break
            except OSError:
                time.sleep(0.1)
        e, n, _ = get(port, host, roots)
        check(e in (0, 1) and n > 500, "%s: %s" % (what, (e, n)))
        p.kill()
        p.wait()
    k = os.path.join(tmp, "k.pem")
    p = subprocess.Popen(["openssl", "s_server", "-accept", "127.0.0.1:%d" % port, "-cert", c, "-cert_chain", c, "-key", k, "-tls1_3"],
                         stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    time.sleep(0.5)
    g = subprocess.Popen([PROG, "get", str(port), host, STAMP, roots, "20000", "0"], stdout=subprocess.PIPE, text=True)
    time.sleep(1)
    for line in (b"one\n", b"K\n", b"two\n", b"k\n", b"three\n", b"Q\n"):              # K: new keys for both; k: for it alone
        p.stdin.write(line)
        p.stdin.flush()
        time.sleep(0.3)
    a = g.communicate(timeout=20)[0].split()
    check(a[1:3] == ["14", str(checksum(b"one\ntwo\nthree\n"))], "new keys in mid-talk: %s" % a)
    p.kill()
    p.wait()

    ders = []
    for i, c in enumerate((leaf, inter, lim, root, rroot, issue("leaf", lk, "Middle", ik, names=[host], eku=[ExtendedKeyUsageOID.SERVER_AUTH]))):
        ders.append(os.path.join(tmp, "der%d" % i))
        with open(ders[-1], "wb") as f:
            f.write(c.public_bytes(serialization.Encoding.DER))
    check(subprocess.run([PROG, "fuzz", "60000"] + ders).returncode == 0, "damaged certificates")
    print("tls: %s (%d s)" % ("%d FAILED" % fails if fails else "%d honest servers believed, %d dishonest ones refused" % (len(ok) + 7 + len(older), 2 * len(bad) + 4), time.time() - started))
    sys.exit(bool(fails))


main()
