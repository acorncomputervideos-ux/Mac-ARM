"""Game controllers that aren't there, for run.py: each is a small server
that QEMU's usb-redir device connects to (the usbredir protocol, 0.7)."""
import re, socket, struct, threading, time

HELLO, CONNECT, DISCONNECT, RESET, IFACES, EPS, SET_CONFIG, GET_CONFIG, CONFIG_STATUS, SET_ALT, GET_ALT, ALT_STATUS = range(12)
START_INT, STOP_INT, INT_STATUS, CONTROL, INTERRUPT = 15, 16, 17, 100, 103


def descriptor_of(name):
    """A report descriptor out of tests/host/test_gamepad.c: one copy of each."""
    src = open(__file__.rsplit("/", 2)[0] + "/host/test_gamepad.c").read()
    body = re.search(r"uint8_t %s\[\] = \{(.*?)\};" % name, src, re.S).group(1)
    return bytes(int(x, 0) for x in body.replace("\n", " ").split(",") if x.strip())


class Pad:
    def __init__(self, name, vendor, product, iface, report=b"", out=False, full=True, every=4):
        self.every = every                      # milliseconds
        self.name, self.ids, self.iface, self.report, self.out = name, (vendor, product), iface, report, out
        self.speed = 1 if full else 2
        self.heard, self.asked = [], []         # what was sent to its OUT pipe; control requests
        self.listening = threading.Event()
        self.srv = socket.socket()
        self.srv.bind(("127.0.0.1", 0))
        self.srv.listen(1)
        self.port = self.srv.getsockname()[1]
        self.sock, self.n = None, 0
        threading.Thread(target=self.run, daemon=True).start()

    def send(self, kind, body, ident=0):
        self.sock.sendall(struct.pack("<III", kind, len(body), ident) + body)

    def input(self, data):
        self.n += 1
        self.send(INTERRUPT, struct.pack("<BBH", 0x81, 0, len(data)) + data, self.n)

    def trouble(self, status=4):
        """the next report is an error"""
        self.n += 1
        self.send(INTERRUPT, struct.pack("<BBH", 0x81, status, 0), self.n)

    def config(self):
        c, s, p = self.iface
        d = struct.pack("<BBBBBBBBB", 9, 4, 0, 0, 2 if self.out else 1, c, s, p, 0)
        if self.report:
            d += struct.pack("<BBHBBBH", 9, 0x21, 0x111, 0, 1, 0x22, len(self.report))
        d += struct.pack("<BBBBHB", 7, 5, 0x81, 3, 64, self.every)
        if self.out:
            d += struct.pack("<BBBBHB", 7, 5, 0x02, 3, 64, 4)
        return struct.pack("<BBHBBBBB", 9, 2, 9 + len(d), 1, 1, 0, 0x80, 250) + d

    def control(self, req, kind, value, index, length):
        if req == 6 and kind == 0x80:
            t, i = value >> 8, value & 255
            if t == 1:
                return struct.pack("<BBHBBBBHHHBBBB", 18, 1, 0x200, 0, 0, 0, 64, *self.ids, 0x100, 0, 2, 0, 1)
            if t == 2:
                return self.config()
            if t == 3:
                s = b"\x09\x04" if i == 0 else self.name.encode("utf-16-le")
                return bytes([len(s) + 2, 3]) + s
            return None
        if req == 6 and kind == 0x81 and value >> 8 == 0x22:
            return self.report
        return b"" if kind & 0x60 == 0x20 else None

    def run(self):
        self.sock, _ = self.srv.accept()
        f = self.sock.makefile("rb")
        self.send(HELLO, b"pretend pads".ljust(64, b"\0") + struct.pack("<I", 1 << 1 | 1 << 4))
        def head():
            h = f.read(12)
            if len(h) < 12:
                raise EOFError
            return struct.unpack("<III", h)
        try:
            while True:
                kind, n, ident = head()
                body = f.read(n)
                if kind == HELLO:
                    ty, iv, ifc, mps = [255] * 32, [0] * 32, [0] * 32, [0] * 32
                    ty[0] = ty[16] = 0
                    mps[0] = mps[16] = 64
                    ty[17], iv[17], mps[17] = 3, self.every, 64
                    if self.out:
                        ty[2], iv[2], mps[2] = 3, 4, 64
                    self.send(EPS, bytes(ty + iv + ifc) + struct.pack("<32H", *mps))
                    c, s, p = self.iface
                    pad = b"\0" * 31
                    self.send(IFACES, struct.pack("<I", 1) + b"\0" + pad + bytes([c]) + pad + bytes([s]) + pad + bytes([p]) + pad)
                    self.send(CONNECT, struct.pack("<BBBBHHH", self.speed, 0, 0, 0, *self.ids, 0x100))
                elif kind == SET_CONFIG:
                    self.send(CONFIG_STATUS, bytes([0, body[0]]), ident)
                elif kind == GET_CONFIG:
                    self.send(CONFIG_STATUS, bytes([0, 1]), ident)
                elif kind == SET_ALT:
                    self.send(ALT_STATUS, bytes([0, body[0], body[1]]), ident)
                elif kind == START_INT:
                    self.send(INT_STATUS, bytes([0, body[0]]), ident)
                    self.listening.set()
                elif kind == STOP_INT:
                    self.send(INT_STATUS, bytes([0, body[0]]), ident)
                elif kind == CONTROL:
                    ep, req, rt, _, value, index, length = struct.unpack("<BBBBHHH", body[:10])
                    self.asked.append((rt, req, value, index))
                    r = self.control(req, rt, value, index, length)
                    st = 4 if r is None else 0  # a stall
                    r = (r or b"")[:length]
                    got = len(r) if rt & 0x80 else length if st == 0 else 0
                    self.send(CONTROL, struct.pack("<BBBBHHH", ep, req, rt, st, value, index, got) + r, ident)
                elif kind == INTERRUPT:
                    ep, _, size = struct.unpack("<BBH", body[:4])
                    self.heard.append(body[4:])
                    self.send(INTERRUPT, struct.pack("<BBH", ep, 0, size), ident)
                    self.told(body[4:])
        except (EOFError, OSError):
            pass

    def told(self, data):
        pass


def sony():
    return Pad("Pretend Pad", 0x054c, 0x09cc, (3, 0, 0), descriptor_of("sony"), out=True)


def receiver():
    """a wireless mouse's receiver, that has many reports waiting at once"""
    return Pad("Pretend Receiver", 0x1234, 0x0001, (3, 1, 2), every=1)


def xbox360():
    return Pad("Pretend 360", 0x045e, 0x028e, (0xff, 0x5d, 1), out=True)


class XboxOne(Pad):
    """Says nothing of its buttons until it is switched on; and the guide button wants to be answered."""
    def __init__(self):
        self.on = False
        super().__init__("Pretend One", 0x045e, 0x0b12, (0xff, 0x47, 0xd0), out=True)

    def told(self, d):
        if d[:2] == b"\x05\x20" and d[3:5] == b"\x01\x00":
            self.on = True

    def input(self, data):
        if self.on or data[0] == 2:
            super().input(data)
