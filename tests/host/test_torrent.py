#!/usr/bin/env python3
"""Magpie's engine among people good and bad: test_torrent.py PROGRAM DIR
Trackers (HTTP and UDP), a node of the hash table and peers that lie are
made here; the good peers are the program itself. With libtorrent
(python-libtorrent) installed, or its Python named by LIBTORRENT, the two
fetch from each other as well. The parts run side by side."""
import concurrent.futures, filecmp, hashlib, http.server, os, random, shutil, socket, struct, subprocess, sys, threading, time, urllib.parse

prog, top = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
shutil.rmtree(top, ignore_errors=True)
os.makedirs(top)
rnd = random.Random(7)
def claim():
    """a hundred ports of our own: below 32768, where Linux takes them for calls out, and held by the first against another run of this"""
    for i in range(120):
        k = socket.socket(); n = 20000 + (os.getpid() + i) % 120 * 100
        try: k.bind(("127.0.0.1", n)); k.listen(1); return k, n
        except OSError: k.close()
    raise SystemExit("no ports free")
claimed, base_port = claim()

def enc(v):
    if isinstance(v, int): return b"i%de" % v
    if isinstance(v, str): v = v.encode()
    if isinstance(v, bytes): return b"%d:%s" % (len(v), v)
    if isinstance(v, list): return b"l" + b"".join(map(enc, v)) + b"e"
    return b"d" + b"".join(enc(k) + enc(x) for k, x in sorted((k.encode() if isinstance(k, str) else k, x) for k, x in v.items())) + b"e"
def dec(b, i=0):
    c = b[i:i + 1]
    if c == b"i":
        e = b.index(b"e", i); return int(b[i + 1:e]), e + 1
    if c in (b"l", b"d"):
        out, i = [], i + 1
        while b[i:i + 1] != b"e":
            v, i = dec(b, i); out.append(v)
        return (out if c == b"l" else dict(zip(out[::2], out[1::2]))), i + 1
    e = b.index(b":", i); n = int(b[i:e]); return b[e + 1:e + 1 + n], e + 1 + n

# ---- trackers, over HTTP and UDP, and a node of the hash table ----
swarm, heard, lock = {}, [], threading.Lock()
def announce(h, ip, port, event, left, how):
    with lock:
        s = swarm.setdefault(h, {})
        s.pop(port, None)
        if event != "stopped": s[port] = left
        heard.append((how, h, port, event))
        return b"".join(socket.inet_aton("127.0.0.1") + struct.pack(">H", p) for p in s if p != port), sum(not l for l in s.values()), sum(bool(l) for l in s.values())
class Tracker(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        u = urllib.parse.urlsplit(self.path)
        q = dict(x.split("=", 1) for x in u.query.split("&") if "=" in x)
        if u.path == "/moved":
            self.send_response(302); self.send_header("Location", "/announce?" + u.query); self.end_headers(); return
        h = urllib.parse.unquote_to_bytes(q["info_hash"])
        assert len(h) == 20 and len(urllib.parse.unquote_to_bytes(q["peer_id"])) == 20 and q["compact"] == "1"
        peers, full, part = announce(h, "127.0.0.1", int(q["port"]), q.get("event", ""), int(q["left"]), "http")
        if u.path == "/old":
            peers = [{"ip": "127.0.0.1", "port": struct.unpack(">H", peers[i + 4:i + 6])[0], "peer id": b"x" * 20} for i in range(0, len(peers), 6)]
        b = enc({"failure reason": "not here"}) if u.path == "/no" else enc({"interval": 1800, "min interval": 2, "complete": full, "incomplete": part, "peers": peers})
        self.send_response(200); self.end_headers(); self.wfile.write(b)
    def log_message(self, *a): pass
httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Tracker)
threading.Thread(target=httpd.serve_forever, daemon=True).start()
HTTP = f"http://localhost:{httpd.server_port}"
def udp_tracker(s):
    links = set()
    n = 0
    while True:
        b, who = s.recvfrom(2000)
        n += 1
        if n == 1: continue                                     # the first is lost
        link, act, tx = struct.unpack(">QII", b[:16])
        if act == 0 and link == 0x41727101980:
            c = rnd.getrandbits(64); links.add(c)
            s.sendto(struct.pack(">IIQ", 0, tx, c), who)
        elif act == 1 and link in links and len(b) == 98:
            h, pid, down, left, up, event, ip, key, want, port = struct.unpack(">20s20sQQQIIIiH", b[16:98])
            peers, full, part = announce(h, "127.0.0.1", port, ["", "completed", "started", "stopped"][event], left, "udp")
            s.sendto(struct.pack(">IIIII", 1, tx, 1800, part, full) + peers, who)
us = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); us.bind(("127.0.0.1", 0))
threading.Thread(target=udp_tracker, args=(us,), daemon=True).start()
UDP = f"udp://localhost:{us.getsockname()[1]}"
# forty nodes; those nearest a torrent keep its list, and each knows only a few others
class Node:
    def __init__(self):
        self.id = rnd.randbytes(20); self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); self.s.bind(("127.0.0.1", 0)); self.port = self.s.getsockname()[1]; self.kept = {}
        threading.Thread(target=self.run, daemon=True).start()
    def run(self):
        while True:
            b, who = self.s.recvfrom(2000)
            m, _ = dec(b)
            a, h = m[b"a"], m[b"a"][b"info_hash"]
            far = lambda n: int.from_bytes(n.id, "big") ^ int.from_bytes(h, "big")
            assert m[b"ro"] == 1 and len(a[b"id"]) == 20
            r = {"id": self.id}
            if m[b"q"] == b"get_peers":
                near = sorted((n for n in nodes if n in self.knows), key=far)[:8]
                r["nodes"] = b"".join(n.id + socket.inet_aton("127.0.0.1") + struct.pack(">H", n.port) for n in near)
                r["token"] = b"tok" + bytes([self.id[0]])
                if self.kept.get(h): r["values"] = [socket.inet_aton("127.0.0.1") + struct.pack(">H", p) for p in self.kept[h]]
            elif a[b"token"] == b"tok" + bytes([self.id[0]]) and self in sorted(nodes, key=far)[:8]:
                self.kept.setdefault(h, set()).add(a[b"port"]); heard.append(("dht", h, a[b"port"], "announce"))
            self.s.sendto(enc({"t": m[b"t"], "y": "r", "r": r}), who)
nodes = []
for i in range(40): nodes.append(Node())
ring = sorted(nodes, key=lambda n: n.id)
for i, n in enumerate(ring): n.knows = [ring[(i + d) % 40] for d in (1, 2, 3, 5, 8, 13, 20, 27, 35, 38, 39)]

# ---- torrents ----
def make(name, files, piece, trackers=(), one=False, **more):
    """files: [(path list, bytes or None for padding of that length)] -> (torrent bytes, hash)"""
    data = b"".join(bytes(b) if isinstance(b, int) else b for _, b in files)
    info = {"name": name, "piece length": piece, "pieces": b"".join(hashlib.sha1(data[i:i + piece]).digest() for i in range(0, len(data), piece)), **more}
    if one: info["length"] = len(data)
    else: info["files"] = [{"length": b if isinstance(b, int) else len(b), "path": p, **({"attr": "p"} if isinstance(b, int) else {})} for p, b in files]
    t = {"info": info}
    if trackers: t["announce"] = trackers[0]; t["announce-list"] = [[x] for x in trackers]
    return enc(t), hashlib.sha1(enc(info)).digest()
def put(root, name, files, one=False):
    for p, b in files:
        if isinstance(b, int): continue
        f = os.path.join(root, "boot/Downloads", *([p[-1]] if one else [name, *p])); os.makedirs(os.path.dirname(f), exist_ok=True); open(f, "wb").write(b)
class Run:
    count = 0
    def __init__(self, where, secs, *opts):
        with lock: Run.count += 1; self.port = base_port + Run.count * 10
        self.root, self.log = where, where + ".log"
        os.makedirs(where, exist_ok=True)
        self.p = subprocess.Popen([prog, str(self.port), where, where + "/state", str(secs), *map(str, opts)], cwd=top, stdin=subprocess.PIPE, stdout=open(self.log, "ab"), stderr=subprocess.STDOUT)
    def wait(self, code=0):
        r = self.p.wait(45); s = self.text()
        assert r == code, f"{self.root}: ended with {r}\n{s[-1500:]}"
        return s
    def stop(self): self.p.stdin.close(); return self.wait()
    def text(self): return open(self.log, errors="replace").read()
    def until(self, what, secs=25):
        t = time.time()
        while what not in self.text():
            assert time.time() - t < secs and self.p.poll() is None, f"{self.root}: no '{what}'\n{self.text()[-1500:]}"
            time.sleep(0.05)
def same(a, b, names):
    for n in names: assert filecmp.cmp(f"{a}/boot/Downloads/{n}", f"{b}/boot/Downloads/{n}", False), f"{b}: {n} differs"
def file(name, b): p = f"{top}/{name}"; open(p, "wb").write(b); return p

many = [(["a readme.txt"], b"hello\n" * 100), (["pics", "one.bin"], rnd.randbytes(700001)), ([".pad", "35"], 35), (["empty"], b""), (["pics", "two.bin"], rnd.randbytes(1500000)), (["last é.bin"], rnd.randbytes(333333))]
names = ["Things/a readme.txt", "Things/pics/one.bin", "Things/pics/two.bin", "Things/last é.bin", "Things/empty"]

def t_http():
    """several files, three trackers of which one refuses, seeds and a second fetcher that shares; then a check of it all"""
    t, h = make("Things", many, 32768, [HTTP + "/moved", HTTP + "/no", HTTP + "/old"])
    f = file("things.torrent", t)
    a, b, c = (f"{top}/http-{x}" for x in "abc")
    put(a, "Things", many)
    A = Run(a, 60, "add", f, "stay", "up", 1500000); A.until("state 4 have 78/78")
    B = Run(b, 60, "add", f, "stay"); C = Run(c, 60, "add", f, "stay")
    B.until("done 0"); C.until("done 0")
    out = [x.stop() for x in (A, B, C)]
    same(a, b, names); same(a, c, names)
    up = [int(o.split("end:")[1].split(" up ")[1].split()[0]) for o in out]
    size = sum(len(x) for _, x in many if not isinstance(x, int))
    assert up[1] + up[2] > size // 10, f"those who fetch should share: {up}"
    ev = [e for k, hh, p, e in heard if hh == h and p == B.port]
    assert "started" in ev and "completed" in ev and "stopped" in ev, ev
    assert not os.path.exists(f"{b}/boot/Downloads/Things/_pad")
    return f"2.5 MB to two at once; they gave each other {(up[1] + up[2]) * 100 // size}%"
def t_magnet():
    """a magnet link and a UDP tracker that loses the first question; a long info in several parts"""
    d = [([f"part{i:03}.bin"], rnd.randbytes(3000 + i)) for i in range(900)]
    t, h = make("Nine hundred", d, 16384, [UDP])
    a, b = f"{top}/mag-a", f"{top}/mag-b"
    put(a, "Nine hundred", d)
    A = Run(a, 70, "add", file("mag.torrent", t), "stay"); A.until("Working")
    B = Run(b, 70, "magnet", f"magnet:?xt=urn:btih:{h.hex()}&dn=Nine+hundred&tr={urllib.parse.quote(UDP, '')}")
    B.wait(); A.stop()
    same(a, b, [f"Nine hundred/{p[0]}" for p, _ in d])
    return f"{len(t) // 1024} KB of info from the peer, then 900 files"
def t_dht():
    """no tracker at all: only the hash table, from one node"""
    d = [(["song.bin"], rnd.randbytes(900000))]
    t, h = make("song.bin", d, 65536, one=True)
    a, b = f"{top}/dht-a", f"{top}/dht-b"
    put(a, "", d, True)
    A = Run(a, 60, "add", file("dht.torrent", t), "node", nodes[0].port, "stay")
    while not any(k == "dht" and hh == h for k, hh, _, _ in list(heard)):
        assert A.p.poll() is None and time.time() < start + 60, A.text(); time.sleep(0.05)
    B = Run(b, 60, "magnet", "magnet:?xt=urn:btih:" + __import__("base64").b32encode(h).decode(), "node", nodes[21].port)
    B.wait(); A.stop(); same(a, b, ["song.bin"])
    return f"found through {len({p for n in nodes for p in [n.port] if n.kept.get(h)})} of 40 nodes"
def t_half():
    """the power goes at half; what is there is used; then the notes are lost, and the files alone are"""
    d = [(["big.bin"], rnd.randbytes(4000000))]
    t, h = make("big.bin", d, 32768, one=True)
    f = file("half.torrent", t); a, b = f"{top}/half-a", f"{top}/half-b"
    put(a, "", d, True)
    A = Run(a, 70, "add", f, "stay"); A.until("state 4 have 123/123")
    B = Run(b, 30, "add", f, "peer", A.port, "down", 2000000, "half"); s = B.wait(); assert "the power goes" in s
    B = Run(b, 30, "load", "peer", A.port); s = B.wait(); same(a, b, ["big.bin"])
    n = int(s.split("loaded: ")[1].split()[0]); assert 61 <= n < 123, s
    down = int(s.split("end:")[1].split(" down ")[1].split()[0]); assert down < 6000000, s
    with open(f"{b}/boot/Downloads/big.bin", "r+b") as w: w.seek(100000); w.write(b"spoilt")
    B = Run(b, 30, "add", f, "peer", A.port); s = B.wait(); same(a, b, ["big.bin"])
    down = int(s.split("end:")[2].split(" down ")[1].split()[0]); assert down <= 32768 * 2, s
    A.stop()
    return f"{n} of 123 pieces kept; a spoilt piece found and fetched again"
def t_some():
    """only some of the files; one more is wanted later; another file has the name already"""
    d = [([f"{i}.bin"], rnd.randbytes(100000 + i)) for i in range(5)]
    t, h = make("Some", d, 65536)
    f = file("some.torrent", t); a, b, c = (f"{top}/some-{x}" for x in "abc")
    put(a, "Some", d); put(c, "Some", [(["2.bin"], b"mine")])
    A = Run(a, 60, "add", f, "stay"); A.until("state 4 have 8/8")
    B = Run(b, 40, "add", f, "not", 1, "not", 3, "peer", A.port, "want", 3); B.wait()
    same(a, b, ["Some/0.bin", "Some/2.bin", "Some/3.bin", "Some/4.bin"]); assert not os.path.exists(f"{b}/boot/Downloads/Some/1.bin")
    C = Run(c, 40, "add", f, "peer", A.port); C.wait()
    assert open(f"{c}/boot/Downloads/Some/2.bin", "rb").read() == b"mine"
    for i in range(5): assert open(f"{c}/boot/Downloads/Some 2/{i}.bin", "rb").read() == d[i][1]
    A.stop()
    D = Run(f"{top}/some-d", 10, "room", 300000, "add", f); assert "enough room" in D.wait(5)
    assert not os.path.exists(f"{top}/some-d/boot/Downloads/Some")
    return "three files of five, then four; a file of the same name left alone; a full card refused"
def t_liars():
    """peers that send rubbish, promise what they haven't, hang, and flood; one good one among them"""
    d = [(["true.bin"], rnd.randbytes(1200000))]
    t, h = make("true.bin", d, 32768, one=True)
    a, b = f"{top}/lie-a", f"{top}/lie-b"; n = len(d[0][1]); np = -(-n // 32768)
    put(a, "", d, True)
    A = Run(a, 70, "add", file("lie.torrent", t), "stay", "up", 400000); A.until(f"have {np}/{np}")
    met = set()
    def liar(s, kind):
        while True:
            c, _ = s.accept()
            threading.Thread(target=serve, args=(c, kind), daemon=True).start()
    def serve(c, kind):
        try:
            met.add(kind)
            m = lambda i, p=b"": struct.pack(">IB", len(p) + 1, i) + p
            if kind == "mute": time.sleep(60)
            hello = c.recv(68, socket.MSG_WAITALL)
            c.sendall(hello[:48] + (hello[48:68] if kind == "mirror" else kind.encode().ljust(20, b".")))
            full = bytearray(b"\xff" * (np // 8) + (bytes([0xff00 >> np % 8 & 255]) if np % 8 else b""))
            if kind == "long": c.sendall(m(5, bytes(full) + b"\xff" * 9))
            if kind == "beyond": c.sendall(m(5, bytes(full)) + m(4, struct.pack(">I", 1 << 31)))
            if kind == "huge": c.sendall(struct.pack(">I", 0x7fffffff) + b"x" * 5000)
            if kind == "noise": c.sendall(rnd.randbytes(100000))
            if kind == "asks": c.sendall(m(5, bytes(full)) + m(2) + m(6, struct.pack(">III", 0, 0xfffffff0, 16384)) * 70)
            c.sendall(m(5, bytes(full)) + m(1))
            buf = b""
            while True:
                r = c.recv(65536)
                if not r: return
                buf += r
                while len(buf) >= 4 and len(buf) >= 4 + struct.unpack(">I", buf[:4])[0]:
                    k = struct.unpack(">I", buf[:4])[0]; x = buf[4:4 + k]; buf = buf[4 + k:]
                    if x[:1] == b"\x06":
                        i, o, l = struct.unpack(">III", x[1:])
                        if kind == "rubbish": c.sendall(m(7, struct.pack(">II", i, o) + rnd.randbytes(l)))
                        if kind == "wrong": c.sendall(m(7, struct.pack(">II", i, o + 7) + rnd.randbytes(l)) + m(7, struct.pack(">II", 1 << 30, 0) + b"z") + m(0) + m(1))
        except (OSError, struct.error): pass
        finally: c.close()
    opts = []
    for i, kind in enumerate(("rubbish", "wrong", "mute", "mirror", "long", "beyond", "huge", "noise", "asks", "silent"), 1):
        s = socket.socket(); s.bind((f"127.0.0.{i + 1}", 0)); s.listen(20); opts += ["peer", s.getsockname()[1] + 65536 * i]      # each at an address of its own
        threading.Thread(target=liar, args=(s, kind), daemon=True).start()
    B = Run(b, 60, "add", f"{top}/lie.torrent", *opts[:20], "peer", A.port)
    s = B.wait(); A.stop(); same(a, b, ["true.bin"])
    assert len(met) >= 8, met
    waste = int(s.split(" wasted ")[-1].split()[0]); assert waste < 20 << 20, waste
    return f"{len(met)} sorts of liar met; {waste // 1024} KB of rubbish thrown away"
def t_fuzz():
    t, h = make("Things", many[:4] + [(["..", "..", "etc", "x"], b"1"), (["A Readme.TXT"], b"2"), (["con/../x\\y:z.txt"], b"3")], 32768, [HTTP, UDP, "wss://no"])
    r = subprocess.run([prog, "fuzz", file("fuzz.torrent", t), top + "/fuzz"], capture_output=True, text=True, timeout=80)
    assert r.returncode == 0, (r.stdout + r.stderr)[-2500:]
    return r.stdout.strip().removeprefix("fuzz: ")
def t_libtorrent():
    """another program altogether, both ways"""
    py = os.environ.get("LIBTORRENT", sys.executable)
    if subprocess.run([py, "-c", "import libtorrent"], capture_output=True).returncode: return "not here: left out"
    d = [(["x", "one.bin"], rnd.randbytes(3000000)), (["two.bin"], rnd.randbytes(1234567))]
    t, h = make("Both", d, 65536)
    f = file("both.torrent", t); a, b, c, e = (f"{top}/lt-{x}" for x in "abce")
    put(a, "Both", d); put(c, "Both", d)
    code = """
import libtorrent as lt, sys, time
port, save, src, other = int(sys.argv[1]), sys.argv[2], sys.argv[3], int(sys.argv[4])
s = lt.session({'listen_interfaces': '127.0.0.1:%d' % port, 'enable_dht': False, 'enable_lsd': False, 'enable_upnp': False, 'enable_natpmp': False, 'allow_multiple_connections_per_ip': True})
p = lt.parse_magnet_uri(src) if src.startswith('magnet') else lt.add_torrent_params()
if not src.startswith('magnet'): p.ti = lt.torrent_info(src)
p.save_path = save
h = s.add_torrent(p)
t = time.time()
while time.time() - t < 45:
    if other and int(time.time() * 5) % 10 == 0: h.connect_peer(('127.0.0.1', other))
    x = h.status()
    if x.is_seeding: print('seeding', flush=True); break
    time.sleep(.2)
if other: sys.exit(0 if x.is_seeding else 1)
time.sleep(40)
"""
    port = base_port + 5
    L = subprocess.Popen([py, "-c", code, str(port), c + "/boot/Downloads", f, "0"], stdout=subprocess.PIPE)
    assert b"seeding" in L.stdout.readline()
    B = Run(b, 40, "magnet", f"magnet:?xt=urn:btih:{h.hex()}&x.pe=127.0.0.1:{port}"); B.wait(); L.kill(); same(a, b, ["Both/x/one.bin", "Both/two.bin"])
    A = Run(a, 60, "add", f, "stay"); A.until("state 4 have 65/65")
    os.makedirs(e + "/boot/Downloads")
    r = subprocess.run([py, "-c", code, str(port + 1), e + "/boot/Downloads", f"magnet:?xt=urn:btih:{h.hex()}", str(A.port)], timeout=60); assert r.returncode == 0, "libtorrent couldn't fetch from us"
    A.stop(); same(a, e, ["Both/x/one.bin", "Both/two.bin"])
    return "magnet links and 4 MB each way"

start = time.time()
bad = 0
parts = [t_http, t_magnet, t_dht, t_half, t_some, t_liars, t_fuzz, t_libtorrent]
only = sys.argv[3:]
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    jobs = [(p, pool.submit(p)) for p in parts if not only or p.__name__[2:] in only]
    names_of = {j: p for p, j in jobs}
    for j in concurrent.futures.as_completed(names_of):
        p = names_of[j]
        try: print(f"torrent: {p.__name__[2:]}: {j.result()}", flush=True)
        except Exception as e: bad += 1; print(f"torrent: {p.__name__[2:]}: FAILED: {type(e).__name__}: {e}", flush=True)
print(f"torrent: {'all right' if not bad else str(bad) + ' FAILED'} in {time.time() - start:.0f} s", flush=True)
os._exit(bad != 0)
