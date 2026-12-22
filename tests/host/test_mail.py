#!/usr/bin/env python3
"""Letterbox's messages against Python's mail library.   test_mail.py PROGRAM"""
import email
import email.policy
import os
import subprocess
import sys
import tempfile
from email.message import EmailMessage

prog, bad, count = sys.argv[1], 0, 0


def check(what, ok, got=""):
    global bad, count
    count += 1
    if not ok:
        bad += 1
        print("  FAILED: %s %r" % (what, got))


def read(raw):
    p = subprocess.run([prog, "read"], input=raw, capture_output=True, timeout=30)
    if p.returncode:
        print(p.stderr.decode()[-1500:])
        return "", "", "", [], []
    subj, who, nums, rest = p.stdout.split(b"\n", 3)
    n, files, links = map(int, nums.split())
    text, rest = rest[:n].decode("mac_roman"), rest[n:]
    att = []
    for _ in range(files):
        _, line, rest = rest.split(b"\n", 2)
        name, typ, k, _ = line.decode("mac_roman").split("|")
        att.append((name, typ, rest[:int(k)]))
        rest = rest[int(k):]
    return subj.decode("mac_roman"), who.decode("mac_roman"), text, att, rest.decode().split("\n")[1:]


def clean(t):
    return t.replace("\1", "").replace("\2", "")


m = EmailMessage()
m["Subject"] = "Café – a very long subject with “quotes”, that must be folded over several lines, naïve ones too"
m["From"] = "Zoë Müller <zoe@example.org>"
m["To"] = "a@example.org"
m["Date"] = "Tue, 03 Feb 2026 14:05:09 +0100"
m.set_content("Hello — see https://example.org/a?b=1. Bye…\n\n\tTab\nfin\n")
m.add_alternative("<html><head><title>no</title><style>p{}</style></head><body><p>Hello <b>there</b></p></body></html>", subtype="html")
blob = bytes(range(256)) * 40
m.add_attachment(blob, maintype="application", subtype="pdf", filename="résumé of a long name that needs to be cut in pieces because it is far too long.pdf")
m.add_attachment("some notes\n", filename="../../notes.txt")
for pol in (email.policy.SMTP, email.policy.default, email.policy.SMTP.clone(cte_type="7bit"), email.policy.SMTPUTF8):
    s, w, t, a, links = read(m.as_bytes(policy=pol))
    check("subject", s == m["Subject"], s)
    check("from and date", w == "Zoë Müller|zoe@example.org|1770123909", w)
    check("the plain one was chosen", clean(t) == "Hello — see https://example.org/a?b=1. Bye…\n\n    Tab\nfin", t)
    check("a link", links == ["https://example.org/a?b=1"] and "\1https://example.org/a?b=1\2." in t, links)
    check("attachments", len(a) == 2 and a[0][2] == blob and a[0][0].startswith("résumé of a") and a[1][0] == "_.-..-notes.txt" and a[1][2].strip() == b"some notes", [(x[0], x[1], len(x[2])) for x in a])
for cs, words in (("iso-8859-1", "Grüße, señor"), ("windows-1252", "“Smart” €5…"), ("iso-8859-15", "10 €"), ("utf-8", "Ærø ﬁn")):
    for cte in ("base64", "quoted-printable", "8bit"):
        m = EmailMessage()
        m["Subject"] = "x"
        m.set_content(words + "\n", charset=cs, cte=cte)
        check(cs + " " + cte, read(m.as_bytes())[2] == words, read(m.as_bytes())[2])
html = """<p>Dear&nbsp;you,</p><p>One<br>two   three &amp; four &lt;five&gt; caf&eacute; &#8364;5 &#x2014;</p>
<ul><li>first<li><a class="b" href='https://example.org/?a=1&amp;b=2'>second</a> one</ul><script>if (a<b) no();</script><!-- <p>no --><div>last</div>"""
t = b"Subject: =?UTF-8?Q?Caf=C3?= =?utf-8?Q?=A9?= au =?iso-8859-1?B?bGFpdA==?=\nFrom: \"=?utf-8?B?w4k=?=\" <e@example.org>\nContent-Type: text/html; charset=utf-8\n\n" + html.encode()
s, w, t, a, links = read(t)
check("cut-up words", s == "Café au lait" and w.startswith("É|e@example.org"), (s, w))
check("a web page", clean(t) == "Dear you,\n\nOne\ntwo three & four <five> café €5 —\n\n• first\n• second one\n\nlast", clean(t))
check("its link", links == ["https://example.org/?a=1&b=2"], links)
s, w, t, a, links = read(b"Content-Type: text/plain; format=flowed; delsp=no\n\nThis is one \nline.\n-- \nBob\n> quoted \n> too\n")
check("flowed", t == "This is one line.\n-- \nBob\n> quoted \n> too", t)
s, w, t, a, links = read(b"Content-Type: multipart/mixed; boundary=abc\n\n--abc\nContent-Type: text/plain\n\nHere is half a let")
check("cut short", t == "Here is half a let", t)
s, w, t, a, links = read(b"Content-Type: multipart/mixed; boundary=abc\n\n--abc\n\nfwd\n--abc\nContent-Type: message/rfc822\n\nSubject: in\n\nbody\n--abc\nContent-Type: image/png\nContent-Transfer-Encoding: base64\n\niVBORw==\n--abc--\n")
check("a letter in a letter", [x[0] for x in a] == ["Message", "Picture"] and a[1][2] == b"\x89PNG", a)

# and those it writes
tmp = tempfile.mkdtemp()
files = {"plain name.txt": b"hello\n", "Fotó \"1\".png": bytes(range(256)) * 90, "empty": b""}
paths = []
for name, data in files.items():
    paths.append(os.path.join(tmp, name))
    with open(paths[-1], "wb") as f:
        f.write(data)
body = "Dear Zoë,\n.\n.hidden dot\nFrom the start =3D\n" + "a long line “with” words " * 40 + "\ntrailing blank \n\nBye…"
for subj in ("Hello", "Café – über alles, a long subject " * 4, "=?utf-8?Q?trick?=", "plain but rather long words for a subject to have " * 4):
    for att in ([], paths):
        args = ["Dr. Ann, \"A\"", "ann@example.org", "Zoë M <zoe@example.org>, bob@example.org", "\"C, D\" <cd@example.org>", subj.strip(), "<a@b>", "<x@y> <z@w>", body]
        # program arguments carry file names as bytes; the program takes Mac Roman names
        links = []
        for q in att:
            d = os.path.join(tmp, "mac")
            os.makedirs(d, exist_ok=True)
            z = os.path.join(d.encode(), os.path.basename(q).encode("mac_roman"))
            if not os.path.lexists(z):
                os.symlink(q, z)
            links.append(z)
        p = subprocess.run([prog, "write", *links], input="\0".join(args).encode("mac_roman") + b"\0", capture_output=True, timeout=30)
        check("wrote", p.returncode == 0, p.stderr[-1500:])
        raw = p.stdout
        lines = raw.split(b"\r\n")
        check("lines", raw.endswith(b"\r\n") and b"\n" not in b"".join(lines) and max(map(len, lines)) <= 78 and not any(x[:1] == b"." or x[:5] == b"From " for x in lines) and max(raw) < 127, max(map(len, lines)))
        g = email.message_from_bytes(raw, policy=email.policy.default)
        check("no defects", not g.defects, g.defects)
        check("subject back", g["Subject"] == args[4], g["Subject"])
        check("sender", g["From"].addresses[0].display_name == args[0] and g["From"].addresses[0].addr_spec == args[1], g["From"])
        check("people", [(x.display_name, x.addr_spec) for x in g["To"].addresses + g["Cc"].addresses] == [("Zoë M", "zoe@example.org"), ("", "bob@example.org"), ("C, D", "cd@example.org")], str(g["To"]))
        check("threads", g["In-Reply-To"] == "<a@b>" and g["References"].split() == ["<x@y>", "<z@w>", "<a@b>"], g["References"])
        got = g.get_body(("plain",)).get_content().replace("\r\n", "\n")
        check("body", got.rstrip("\n") == body, got)
        back = {x.get_filename(): x.get_content() for x in g.iter_attachments()} if att else {}
        check("files back", back == (files if att else {}), {k: len(v) for k, v in back.items()})
        s, w, t, a, _ = read(raw)
        check("and by us", s == args[4] and clean(t) == body and len(a) == len(att), (s, t))
print("mail: %s" % ("%d FAILED" % bad if bad else "%d checks against Python's mail library" % count))
sys.exit(bool(bad))
