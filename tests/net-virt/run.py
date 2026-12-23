#!/usr/bin/env python3
"""Run the network stack test harness in QEMU and check what it reports.

    run.py build/net-virt/nettest.elf

QEMU "virt" gets a virtio-net device on QEMU's user-mode network (slirp:
DHCP, the host as 10.0.2.2) and a forward from a host port to the guest's
port 8080. This script runs the servers the harness talks to: TCP echo,
UDP echo, a small DNS server, a TCP source (2 MB) and a TCP sink, and
connects to the harness's own TCP server.
"""
import datetime, os, socket, ssl, struct, subprocess, sys, tempfile, threading, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))

checks, fails = 0, 0
def check(cond, what):
    global checks, fails
    checks += 1
    if not cond:
        fails += 1
        print("FAIL:", what)

def free_port(kind=socket.SOCK_STREAM):
    s = socket.socket(socket.AF_INET, kind)
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p

def serve_tcp(handler):
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", 0))
    srv.listen(4)
    def loop():
        while True:
            c, _ = srv.accept()
            threading.Thread(target=handler, args=(c,), daemon=True).start()
    threading.Thread(target=loop, daemon=True).start()
    return srv.getsockname()[1]

def echo(c):
    with c:
        while True:
            d = c.recv(65536)
            if not d:
                return
            c.sendall(d)

def chksum(data):
    s = 2166136261                      # FNV-1a, as main.c
    for b in data:
        s = ((s ^ b) * 16777619) & 0xffffffff
    return s

SOURCE = bytes((i * 131 + (i >> 10)) & 0xff for i in range(2 * 1024 * 1024))
def source(c):
    with c:
        c.sendall(SOURCE)

sink_result = {}
def sink(c):
    got = bytearray()
    with c:
        while True:
            d = c.recv(65536)
            if not d:
                break
            got += d
    sink_result["n"] = len(got)
    sink_result["sum"] = chksum(got)

def dns_server():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    def name_at(m, o):
        parts = []
        while m[o]:
            parts.append(m[o + 1:o + 1 + m[o]].decode())
            o += 1 + m[o]
        return ".".join(parts).lower(), o + 1
    def enc(name):
        return b"".join(bytes([len(p)]) + p.encode() for p in name.split(".")) + b"\0"
    def loop():
        while True:
            m, addr = s.recvfrom(512)
            qid = m[:2]
            name, o = name_at(m, 12)
            q = m[12:o + 4]
            ans, rcode = b"", 0
            if name == "ninefold.test":
                ans = b"\xc0\x0c" + struct.pack(">HHIH", 1, 1, 300, 4) + bytes([10, 1, 2, 3])
                n = 1
            elif name == "www.cname.test":
                tgt = enc("real.cname.test")
                ans = (b"\xc0\x0c" + struct.pack(">HHIH", 5, 1, 300, len(tgt)) + tgt +
                       enc("real.cname.test") + struct.pack(">HHIH", 1, 1, 60, 4) + bytes([10, 4, 5, 6]))
                n = 2
            elif name in ("secure.test", "other.test", "time.test"):
                ans = b"\xc0\x0c" + struct.pack(">HHIH", 1, 1, 300, 4) + bytes([10, 0, 2, 2])
                n = 1
            else:
                n, rcode = 0, 3
            hdr = qid + struct.pack(">HHHHH", 0x8180 | rcode, 1, n, 0, 0)
            s.sendto(hdr + q + ans, addr)
    threading.Thread(target=loop, daemon=True).start()
    return s.getsockname()[1]

def udp_echo():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    def loop():
        while True:
            d, a = s.recvfrom(2048)
            s.sendto(d, a)
    threading.Thread(target=loop, daemon=True).start()
    return s.getsockname()[1]

def secure_server():
    """A page over TLS, and its authority as tools/mkroots.py writes one."""
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    import mkroots
    now = datetime.datetime.now(datetime.timezone.utc)
    rk, lk = ec.generate_private_key(ec.SECP384R1()), ec.generate_private_key(ec.SECP256R1())
    def cert(cn, key, ca, names):
        name = lambda s: x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, s)])
        b = (x509.CertificateBuilder().subject_name(name(cn)).issuer_name(name("Test Root")).public_key(key.public_key()).serial_number(5)
             .not_valid_before(now - datetime.timedelta(days=1)).not_valid_after(now + datetime.timedelta(days=2))
             .add_extension(x509.BasicConstraints(ca, None), True))
        if names:
            b = b.add_extension(x509.SubjectAlternativeName([x509.DNSName(n) for n in names]), False)
        return b.sign(rk, hashes.SHA384())
    root, leaf = cert("Test Root", rk, True, []), cert("leaf", lk, False, ["secure.test"])
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    with tempfile.NamedTemporaryFile() as f:
        f.write(leaf.public_bytes(serialization.Encoding.PEM) +
                lk.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
        f.flush()
        ctx.load_cert_chain(f.name)
    def page(c):
        try:
            c.settimeout(60)
            with ctx.wrap_socket(c, server_side=True) as s:
                s.sendall(SOURCE[:500000 if s.recv(4096) == b"big\n" else 30000])
                s.unwrap()
        except (OSError, ssl.SSLError):
            pass
    return serve_tcp(page), mkroots.entry(root).hex()

def time_server():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    def loop():
        while True:
            d, a = s.recvfrom(100)
            t = struct.pack(">II", (int(time.time()) + 2208988800) & 0xffffffff, 0)
            s.sendto(bytes([0x24, 2, 0, 0]) + bytes(12) + t + bytes(8) + t + t, a)          # an answer to somebody else
            s.sendto(bytes([0x24, 2, 0, 0]) + bytes(12) + t + d[40:48] + t + t, a)
    threading.Thread(target=loop, daemon=True).start()
    return s.getsockname()[1]

def main():
    elf = sys.argv[1]
    p_echo, p_udp, p_dns = serve_tcp(echo), udp_echo(), dns_server()
    p_sink, p_source, p_closed = serve_tcp(sink), serve_tcp(source), free_port()
    fwd = free_port()
    p_tls, root = secure_server()
    ser_port = free_port()
    q = subprocess.Popen([
        "qemu-system-aarch64", "-M", "virt,highmem=off", "-cpu", "cortex-a72", "-m", "256",
        "-display", "none", "-kernel", elf,
        "-global", "virtio-mmio.force-legacy=false",
        "-serial", "tcp:127.0.0.1:%d,server=on,wait=on" % ser_port,
        "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:%d-:8080" % fwd,
        "-device", "virtio-net-device,netdev=n0,mac=52:54:00:4e:46:01"],
        stderr=subprocess.DEVNULL)
    for _ in range(50):
        try:
            ser = socket.create_connection(("127.0.0.1", ser_port))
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
                d = ser.recv(4096)
                if not d:
                    return
                log += d.decode(errors="replace")
            except socket.timeout:
                pass
    def wait(token, t=30):
        end = time.time() + t
        while token not in log and time.time() < end:
            pump(0.1)
        return token in log
    def line(prefix):
        for l in log.splitlines():
            if l.startswith(prefix):
                return l
        return ""
    try:
        check(wait("NET-PORTS?"), "harness started")
        ser.sendall(("%d %d %d %d %d %d %d %d\n" % (p_echo, p_udp, p_dns, p_sink, p_source, p_closed, p_tls, time_server())).encode())
        check(wait("NET-ROOT?", 120), "harness reached the secure test")
        for i in range(0, len(root), 16):               # slowly: nothing there keeps what comes too fast
            ser.sendall(root[i:i + 16].encode())
            pump(0.01)
        ser.sendall(b"\n")
        check(wait("NET-LISTENING", 120), "harness reached the server test")
        answers = []
        for msg in ["hello ninefold\n", "second visitor\n"]:
            try:
                c = socket.create_connection(("127.0.0.1", fwd), timeout=10)
                c.sendall(msg.encode())
                got = b""
                while True:
                    d = c.recv(1024)
                    if not d:
                        break
                    got += d
                c.close()
                answers.append(got.decode())
            except OSError as e:
                answers.append("error %s" % e)
        check(wait("NET-DONE", 30), "harness finished")
    finally:
        q.kill()
    print("\n".join(l for l in log.splitlines() if l.startswith(("NET-", "net:"))))
    dh = line("NET-DHCP").split()
    check(len(dh) > 5 and dh[1] == "10.0.2.15" and dh[3] == "10.0.2.2" and dh[5] == "10.0.2.3", "DHCP address")
    check(line("NET-PING").startswith("NET-PING ok"), "ping the gateway")
    check(line("NET-UDP") == 'NET-UDP 12 "ninefold udp" from port ok', "UDP echo")
    check(line("NET-CLOCK") == "NET-CLOCK ok", "the time server asked again for the clock")
    check(line("NET-DNS ninefold.test") == "NET-DNS ninefold.test 0 10.1.2.3", "DNS A record")
    check(line("NET-DNS-CACHED") == "NET-DNS-CACHED 0", "DNS cache, any case")
    check(line("NET-DNS www.cname.test") == "NET-DNS www.cname.test 0 10.4.5.6", "DNS through a CNAME")
    check(line("NET-DNS nosuch.test") == "NET-DNS nosuch.test -2", "DNS no such name")
    check(line("NET-TCP-ECHO-RESULT") == "NET-TCP-ECHO-RESULT ok", "TCP echo 300 KB")
    check(line("NET-TCP-LOSSY-RESULT") == "NET-TCP-LOSSY-RESULT ok", "TCP echo 100 KB losing 1 frame in 8")
    lr = line("NET-LOSSY-RETRANSMITS").split()
    check(len(lr) == 2 and int(lr[1]) > 0, "retransmissions happened")
    check(line("NET-TCP-REFUSED") == "NET-TCP-REFUSED CLOSED -111", "TCP connection refused")
    dl = line("NET-DOWNLOAD").split()
    check(len(dl) > 4 and dl[1] == str(len(SOURCE)) and dl[4] == "%08x" % chksum(SOURCE), "TCP download 2 MB")
    ul = line("NET-UPLOAD").split()
    check(len(ul) > 4 and sink_result.get("n") == 1048576 and ul[4] == "%08x" % sink_result.get("sum", -1),
          "TCP upload 1 MB (host got %s)" % sink_result)
    check(answers == ["HELLO NINEFOLD\n", "SECOND VISITOR\n"], "TCP server: %r" % answers)
    sec = [l for l in log.splitlines() if l.startswith("NET-SECURE")]
    good, less = ("NET-SECURE secure.test 0 bytes %d sum %08x" % (n, chksum(SOURCE[:n])) for n in (500000, 30000))
    check(len(sec) == 5 and sec[0].startswith(good), "a secure page")
    check(len(sec) == 5 and sec[1].startswith(less), "a secure page, losing 1 frame in 8")
    check(len(sec) == 5 and "other.test -206" in sec[2], "a certificate for another name is refused")
    check(len(sec) == 5 and "secure.test -2" in sec[3], "a server that is not secure is refused")
    check(len(sec) == 5 and "nosuch.test -2 " in sec[4], "a secure server that does not exist")
    check("EXCEPTION" not in log, "no exceptions")
    print("net: %s (%d checks)" % ("all checks passed" if not fails else "%d FAILED" % fails, checks))
    sys.exit(1 if fails else 0)

main()
