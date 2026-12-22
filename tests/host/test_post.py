#!/usr/bin/env python3
"""Pretend mail servers for test_post: IMAP and SMTP as real ones speak them,
and some that don't mean well.   test_post.py PROGRAM"""
import base64
import datetime as dt
import os
import re
import socket
import ssl
import subprocess
import sys
import tempfile
import threading

try:
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
except ImportError:
    print("test_post: skipped (python3-cryptography is not here)")
    sys.exit(0)
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import mkroots  # noqa: E402

bad = count = 0
now = dt.datetime.now(dt.timezone.utc)
rk, lk = ec.generate_private_key(ec.SECP384R1()), ec.generate_private_key(ec.SECP256R1())
PASS = "s3cret \"p\\w"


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


GOOD, OTHER = tls("localhost"), tls("elsewhere.test")


def server(talk, ctx):
    s = socket.create_server(("127.0.0.1", 0))

    def run():
        try:
            c, _ = s.accept()
            c.settimeout(20)
            if ctx:
                c = ctx.wrap_socket(c, server_side=True)
            talk(c)
            c.close()
        except (OSError, ssl.SSLError, ValueError, IndexError):
            pass
    threading.Thread(target=run, daemon=True).start()
    return s.getsockname()[1]


class Lines:
    def __init__(self, c):
        self.c, self.b = c, b""

    def line(self):
        while b"\r\n" not in self.b:
            d = self.c.recv(65536)
            if not d:
                raise OSError
            self.b += d
        a, self.b = self.b.split(b"\r\n", 1)
        return a

    def take(self, n):
        while len(self.b) < n:
            self.b += self.c.recv(65536)
        a, self.b = self.b[:n], self.b[n:]
        return a


def letter(i):
    return (b"From: =?utf-8?Q?Zo=C3=AB?= %d <z%d@example.org>\r\nTo: Me <me@example.org>\r\nSubject: Letter ) {5} \"%d\"\r\nDate: Tue, 3 Feb 2026 14:05:%02d +0000\r\n\r\nBody %d\r\n" % (i, i, i, i % 60, i))


class Imap:
    """Enough of an IMAP server, with its letters kept in dicts."""

    def __init__(self, boxes=70, caps=b"IMAP4rev1 AUTH=PLAIN MOVE UIDPLUS", piece=0, big=0):
        self.box = {b"INBOX": {i * 3: [letter(i), {b"\\Seen"} if i % 2 else set()] for i in range(1, boxes + 1)}, b"Sent Messages": {}, b"Deleted Messages": {1: [letter(1), set()]}, b"R&AOk-sum&AOk-s": {}}
        if big:
            self.box[b"INBOX"][boxes * 3][0] = letter(boxes) + b"x{9}\r\n" * (big // 6)
        self.caps, self.piece, self.log, self.late = caps, piece, [], None

    def send(self, c, b):
        if self.piece:
            for i in range(0, len(b), self.piece):
                c.sendall(b[i:i + self.piece])
        else:
            c.sendall(b)

    def __call__(self, c):
        r, cur = Lines(c), None
        self.send(c, b"* OK ready\r\n")
        while True:
            ln = r.line()
            tag, cmd = ln.split(b" ", 1)
            self.log.append(cmd)
            u, out = cmd.upper(), b""
            keys = sorted(self.box[cur]) if cur else []
            done = b"OK done"
            if u == b"CAPABILITY":
                out = b"* CAPABILITY " + self.caps + b"\r\n"
            elif u == b"AUTHENTICATE PLAIN":
                self.send(c, b"+ \r\n")
                a = base64.b64decode(r.line()).split(b"\0")
                if a[1:] != [b"me@example.org", PASS.encode()]:
                    self.send(c, tag + b" NO [AUTHENTICATIONFAILED] Invalid credentials\r\n")
                    continue
            elif u.startswith(b"LOGIN "):
                if cmd[6:] != b'"me@example.org" "s3cret \\"p\\\\w"':
                    done = b"NO wrong"
                else:
                    done = b"OK [CAPABILITY IMAP4rev1 MOVE] in"
            elif u.startswith(b"LIST"):
                out = b'* LIST (\\HasNoChildren) "/" INBOX\r\n* LIST (\\HasNoChildren \\Sent) "/" "Sent Messages"\r\n* LIST (\\Noselect) "/" "Not"\r\n* LIST (\\HasNoChildren) "/" {16}\r\nDeleted Messages\r\n* LIST () "/" "R&AOk-sum&AOk-s"\r\n'
            elif u.startswith(b"SELECT"):
                cur = cmd[8:-1]
                out = b"* FLAGS (\\Seen)\r\n* %d EXISTS\r\n* 0 RECENT\r\n* OK [UIDVALIDITY 1] ok\r\n" % len(self.box[cur])
            elif u.startswith(b"FETCH"):
                a, b = map(int, re.match(rb"FETCH (\d+):(\d+)", u).groups())
                for q in range(a, b + 1):
                    m, fl = self.box[cur][keys[q - 1]]
                    h = m.split(b"\r\n\r\n")[0] + b"\r\n\r\n"
                    out += b"* %d FETCH (FLAGS (%s) UID %d RFC822.SIZE %d BODY[HEADER.FIELDS (FROM TO SUBJECT DATE)] {%d}\r\n%s)\r\n" % (q, b" ".join(fl), keys[q - 1], len(m), len(h), h)
            elif u.startswith(b"UID FETCH"):
                uid = int(cmd.split()[2])
                m, fl = self.box[cur][uid]
                fl.add(b"\\Seen")
                part = m[:int(re.search(rb"<0\.(\d+)>", cmd).group(1))]
                out = b"* %d FETCH (UID %d BODY[]<0> {%d}\r\n%s FLAGS (\\Seen))\r\n" % (keys.index(uid) + 1, uid, len(part), part)
            elif u.startswith(b"UID STORE"):
                self.box[cur][int(cmd.split()[2])][1].update(cmd[cmd.index(b"(") + 1:-1].split())
            elif u.startswith((b"UID MOVE", b"UID COPY")):
                uid, to = int(cmd.split()[2]), cmd.split(b'"')[1]
                self.box[to][max(self.box[to], default=0) + 1] = [self.box[cur][uid][0], set()]
                if u[4:5] == b"M":
                    out = b"* %d EXPUNGE\r\n" % (keys.index(uid) + 1)
                    del self.box[cur][uid]
            elif u.startswith(b"UID EXPUNGE"):
                uid = int(cmd.split()[2])
                out = b"* %d EXPUNGE\r\n" % (keys.index(uid) + 1)
                del self.box[cur][uid]
            elif u.startswith(b"APPEND"):
                n = int(re.search(rb"\{(\d+)\}$", cmd).group(1))
                self.send(c, b"+ go on\r\n")
                m = r.take(n)
                assert r.line() == b""
                self.box[cmd.split(b'"')[1]][99] = [m, {b"\\Seen"}]
            elif u == b"NOOP" and self.late:
                self.box[cur][max(keys) + 2] = [self.late, set()]
                self.late = None
                out = b"* %d EXISTS\r\n" % len(self.box[cur])
            self.send(c, out + tag + b" " + done + b"\r\n")


def run(kind, port, args, word=PASS, inp=b"", host="localhost"):
    return subprocess.Popen([sys.argv[1], kind, "%s:%s" % (host, port), "me@example.org", word, ROOTS, str(int(now.timestamp())), *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE), inp


def check(what, ok, got=""):
    global bad, count
    count += 1
    if not ok:
        bad += 1
        print("  FAILED: %s: %s" % (what, str(got)[:700]))


cases = []


def imap(what, srv, args, test, ctx=GOOD, **kw):
    port = server(srv, ctx)
    cases.append((what, run("imap", port, args, **kw), srv, test))


def heads(o):
    return [ln for ln in o.split("\n") if ln.startswith("head ")]


imap("a morning's post", Imap(), ["folders", "show", "read", "210", "star", "207", "bin", "204", "show"],
     lambda o, s: "folder 1 INBOX|Inbox\nfolder 3 Sent Messages|Sent Messages\nfolder 6 Deleted Messages|Deleted Messages\nfolder 0 R&AOk-sum&AOk-s|Résumés" in o and len(heads(o)) == 99 and
     heads(o)[49].startswith("head 210 70 000 ") and heads(o)[49].endswith('|Zoë 70|z70@example.org|Me|Letter ) {5} "70"') and heads(o)[-1].startswith("head 210 69 100 ") and heads(o)[-2].startswith("head 207 68 110 ") and
     "letter 210 " in o and "Body 70" in o and "head 204" not in o.split("letter")[1] and 204 not in s.box[b"INBOX"] and len(s.box[b"Deleted Messages"]) == 2 and "failed" not in o)
imap("older ones", Imap(130), ["older", "older", "show", "older"], lambda o, s: len(heads(o)) == 130 and [int(h.split()[2]) for h in heads(o)] == list(range(1, 131)) and o.count("older 1") == 2 and "older 0" in o)
imap("no MOVE", Imap(caps=b"IMAP4rev1 AUTH=PLAIN UIDPLUS"), ["bin", "207", "kill", "3", "show"], lambda o, s: 207 not in s.box[b"INBOX"] and 3 not in s.box[b"INBOX"] and len(s.box[b"Deleted Messages"]) == 2 and any(c.startswith(b"UID EXPUNGE") for c in s.log) and heads(o)[-1].startswith("head 210 68 "))
imap("nor UIDPLUS", Imap(caps=b"IMAP4rev1"), ["bin", "207", "show"], lambda o, s: any(c.startswith(b"LOGIN") for c in s.log) and not any(b"EXPUNGE" in c for c in s.log) and len(s.box[b"INBOX"]) == 70 - any(c.startswith(b"UID MOVE") for c in s.log) and "head 207" not in o)
imap("a letter at a time", Imap(12, piece=7), ["show", "read", "36"], lambda o, s: len(heads(o)) == 12 and "Body 12" in o)
imap("a big letter", Imap(5, big=3000000), ["read", "15", "show"], lambda o, s: "letter 15 300" in o and len(heads(o)) == 5 and " cut" not in o)
imap("too big a letter", Imap(5, big=9000000), ["read", "15", "show"], lambda o, s: "letter 15 3500000 cut" in o and len(heads(o)) == 5)
new = Imap(20)
new.late = letter(99)
imap("something new", new, ["wait", "show"], lambda o, s: "news 1" in o and len(heads(o)) == 21 and "Zoë 99" in heads(o)[-1])
imap("another folder", Imap(20), ["open", "Deleted Messages", "open", "INBOX", "read", "3", "keep", "Sent Messages", "Subject: x\r\n\r\nLine\r\n", "open", "Sent Messages", "show"],
     lambda o, s: "Body 1" in o and s.box[b"Sent Messages"][99][0] == b"Subject: x\r\n\r\nLine\r\n" and len(heads(o)) == 1 and "|x" in heads(o)[0])
imap("an empty one", Imap(0), ["show", "older"], lambda o, s: not heads(o) and "older 0" in o and "failed" not in o)
imap("the wrong password", Imap(), ["show"], lambda o, s: "failed The mail server did not take the name and password. The server said: [AUTHENTICATIONFAILED] Invalid credentials" in o and not heads(o), word="wrong")
imap("somebody else pretends", Imap(), ["show"], lambda o, s: "failed " in o and "different name" in o and not s.log, ctx=OTHER)
imap("hung up", lambda c: c.sendall(b"* OK hi\r\n"), ["show"], lambda o, s: "failed " in o)
imap("turned away", lambda c: (c.sendall(b"* BYE too many\r\n"), c.recv(1)), ["show"], lambda o, s: "turned us away" in o)


def rude(c):                                    # numbers that aren't true, and things not asked for
    r = Lines(c)
    c.sendall(b"* OK\r\n")
    for k in range(6):
        t = r.line().split(b" ")[0]
        c.sendall(b"* 0 EXPUNGE\r\n* 9999999999 EXPUNGE\r\n* 5 FETCH (UID 99999999999 FLAGS ((((( BODY[ {3}\r\nabc\r\n* LIST ( \" {2}\r\nab\r\n* FETCH\r\n*\r\n\r\n* 7 FETCH (BODY[] {99}\r\n" + b"q" * 90 + b"\"((" + b"(" * 6 +
                  b" UID 3)\r\n* LIST () \"/\" INBOX\r\n* 2147483647 EXISTS\r\n" + t + b" OK\r\n")


imap("a rude one", rude, ["show"], lambda o, s: True)
imap("endless", lambda c: (c.sendall(b"* OK\r\n* 1 FETCH (BODY[] {999999999}\r\n"), c.recv(1), c.recv(1)), ["show"], lambda o, s: "more than fits" in o)


class Smtp:
    def __init__(self, ctx=None, caps=(b"AUTH LOGIN PLAIN", b"8BITMIME"), refuse=None, starttls=True, slip=b"", password=PASS):
        self.ctx, self.caps, self.refuse, self.starttls, self.slip, self.password = ctx, caps, refuse, starttls, slip, password
        self.log, self.got, self.open_words = [], None, b""

    def hello(self, c, caps):
        ls = [b"mail.test", *caps]
        c.sendall(b"".join(b"250%s%s\r\n" % (b"-" if i < len(ls) - 1 else b" ", x) for i, x in enumerate(ls)))

    def __call__(self, c):
        r, secure = Lines(c), self.ctx is None
        c.sendall(b"220-Welcome\r\n220 mail.test\r\n")
        while True:
            ln = r.line()
            self.log.append(ln)
            if not secure:
                self.open_words += ln
            u = ln.upper()
            if u.startswith(b"EHLO"):
                self.hello(c, self.caps if secure else ([b"STARTTLS"] if self.starttls else []))
            elif u == b"STARTTLS":
                c.sendall(b"220 go\r\n" + self.slip)
                c, secure = self.ctx.wrap_socket(c, server_side=True), True
                r = Lines(c)
            elif u.startswith(b"AUTH PLAIN "):
                ok = base64.b64decode(ln[11:]).split(b"\0")[1:] == [b"me@example.org", self.password.encode()]
                c.sendall(b"235 in\r\n" if ok else b"535-5.7.8 Bad\r\n535 5.7.8 No such luck\r\n")
            elif u == b"AUTH LOGIN":
                c.sendall(b"334 VXNlcm5hbWU6\r\n")
                a = base64.b64decode(r.line())
                c.sendall(b"334 UGFzc3dvcmQ6\r\n")
                ok = (a, base64.b64decode(r.line())) == (b"me@example.org", self.password.encode())
                c.sendall(b"235 in\r\n" if ok else b"535 no\r\n")
            elif u.startswith(b"RCPT") and self.refuse and self.refuse in ln:
                c.sendall(b"550 no such person\r\n")
            elif u == b"DATA":
                c.sendall(b"354 go on\r\n")
                m = b""
                while (x := r.line()) != b".":
                    m += x + b"\r\n"
                self.got = m
                c.sendall(b"250 queued\r\n")
            elif u == b"QUIT":
                c.sendall(b"221 bye\r\n")
                return
            else:
                c.sendall(b"250 ok\r\n")


MAIL = b"Subject: hi\r\n\r\n" + b"A line of it.\r\n" * 60000
PEOPLE = "Ann <ann@example.org>, bob@example.org"


def smtp(what, srv, test, secure=False, **kw):
    port = server(srv, GOOD if secure else None)
    cases.append((what, run("smtp", "465:%d" % port if secure else port, ["me@example.org", PEOPLE], inp=MAIL, **kw), srv, test))


def went(s):
    return s.got == MAIL and b"MAIL FROM:<me@example.org>" in s.log and s.log.count(b"RCPT TO:<ann@example.org>") == 1 and s.log.count(b"RCPT TO:<bob@example.org>") == 1


MAILTEST = tls("mail.test")
smtp("sent", Smtp(GOOD), lambda o, s: "over sent" in o and went(s) and b"AUTH" not in s.open_words)
smtp("signing in the old way", Smtp(GOOD, caps=(b"AUTH LOGIN",)), lambda o, s: "over sent" in o and went(s))
smtp("one refused", Smtp(GOOD, refuse=b"bob"), lambda o, s: "not sent to anyone, because bob@example.org was refused. The server said: no such person" in o and s.got is None)
smtp("a wrong password", Smtp(GOOD), lambda o, s: "did not take the name and password. The server said: 5.7.8 No such luck" in o and s.got is None, word="wrong")
smtp("no secure line", Smtp(GOOD, starttls=False), lambda o, s: "password was not sent" in o and b"AUTH" not in s.open_words)
smtp("words slipped in", Smtp(GOOD, slip=b"250 AUTH PLAIN\r\n"), lambda o, s: "password was not sent" in o and not any(b"AUTH" in x for x in s.log))
smtp("somebody else", Smtp(OTHER), lambda o, s: "different name" in o and not any(b"AUTH" in x for x in s.log))
smtp("no way in", Smtp(GOOD, caps=(b"AUTH XOAUTH2",)), lambda o, s: "no way of signing in" in o)
srv = Smtp()
port = server(srv, MAILTEST)
cases.append(("secure from the start", run("smtp", "465:%d" % port, ["me@example.org", PEOPLE], inp=MAIL), srv, lambda o, s: "over sent" in o and went(s)))

for what, (p, inp), srv, test in cases:
    try:
        o, e = p.communicate(inp, timeout=60)
    except subprocess.TimeoutExpired:
        p.kill()
        o, e = p.communicate()
        e += b"\ntimed out"
    o = o.decode("mac_roman")
    check(what, p.returncode == 0 and "password is still" not in o and test(o, srv), "%d %s %s %s" % (p.returncode, e.decode()[-900:], o[:300], o[-300:]))
print("post: %s" % ("%d FAILED" % bad if bad else "%d talks with mail servers went as they should" % count))
sys.exit(bool(bad))
