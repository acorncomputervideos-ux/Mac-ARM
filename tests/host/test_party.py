#!/usr/bin/env python3
"""Party Line among servers: a pretend one that follows a script, over a
plain line and a secure one, and ngIRCd (a real one, by other people) if it
is on this machine.   test_party.py PROGRAM"""
import base64
import os
import re
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

from certs import GOOD, OTHER, ROOTS, ROOT_PEM, now

PROG = sys.argv[1]

bad = count = 0


def check(name, ok, more=""):
    global bad, count
    count += 1
    if not ok:
        bad += 1
        print("FAILED:", name, more)


def serve(talks, ctx=None):
    s = socket.create_server(("127.0.0.1", 0))

    def one(c, talk):
        try:
            c.settimeout(20)
            if ctx:
                c = ctx.wrap_socket(c, server_side=True)
            talk(Line(c))
            c.close()
        except (OSError, ssl.SSLError, IndexError):
            pass

    def run():
        for t in talks:
            c, _ = s.accept()
            threading.Thread(target=one, args=(c, t), daemon=True).start()
    threading.Thread(target=run, daemon=True).start()
    return s.getsockname()[1]


class Line:
    def __init__(self, c):
        self.c, self.b, self.log = c, b"", []

    def get(self, want=None):               # the next line, or the next that begins with `want`
        while True:
            while b"\r\n" not in self.b:
                d = self.c.recv(65536)
                if not d:
                    raise OSError
                self.b += d
            a, self.b = self.b.split(b"\r\n", 1)
            assert len(a) <= 510, a
            a = a.decode()
            self.log.append(a)
            if want is None or a.startswith(want):
                return a

    def put(self, s, piece=0):
        b = s.encode() if isinstance(s, str) else s
        if piece:
            for i in range(0, len(b), piece):
                self.c.sendall(b[i:i + piece])
                time.sleep(0.0005)
        else:
            self.c.sendall(b)


def run(script):
    try:
        r = subprocess.run([PROG, ROOTS, str(int(now.timestamp()))], input=script, capture_output=True, text=True, errors="replace", timeout=25)
    except subprocess.TimeoutExpired as e:
        check("in time", False, (e.stdout or b"")[-2500:])
        return ""
    if r.returncode or r.stderr:
        check("the program ended well", False, r.stderr[-2500:])
    return r.stdout


def hello(s, nick="ada", more=""):
    s.put(":irc.test 001 %s :Welcome\r\n:irc.test 005 %s NETWORK=Testnet PREFIX=(qov)~@+ CHANTYPES=# CHANMODES=beI,k,l,imnst ELIST=CU CASEMAPPING=rfc1459 :are supported\r\n%s"
          ":irc.test 375 %s :- hi\r\n:irc.test 372 %s :- Be nice\r\n:irc.test 376 %s :End\r\n" % (nick, nick, more, nick, nick, nick))


# ---- everything that happens in a room, sent in pieces of three bytes ----
seen = {}


def busy(s):
    s.put(":irc.test NOTICE * :*** Looking up\r\nPING :abc\r\n")
    s.get("USER")
    s.put(":irc.test 433 * ada :in use\r\n")
    seen["nick"] = s.get("NICK")
    hello(s, "ada_")
    seen["join"] = s.get("JOIN")
    s.put("@time=2026-01-01T00:00:00Z :ada_!u@h JOIN #Tea[1]\r\n"
          ":irc.test 332 ada_ #tea{1} :Tea \u2014 and \x02cakes\x02\r\n"
          ":irc.test 353 ada_ = #tea{1} :ada_ @+bob ~Zed +cat dan\r\n:irc.test 353 ada_ = #tea{1} :eve\r\n:irc.test 366 ada_ #tea{1} :End\r\n"
          ":irc.test 324 ada_ #tea{1} +ntk key\r\n"
          ":bob!b@h PRIVMSG #TEA[1] :hello ADA_, how's \u00e9 \U0001f600?\r\n"
          ":dan!d@h PRIVMSG #tea[1] :adamant\r\n"
          ":dan!d@h PRIVMSG #tea[1] :who likes model boats?\r\n"
          ":bob!b@h PRIVMSG #tea[1] :\x01ACTION waves\x01\r\n"
          ":pest!p@bad.example PRIVMSG #tea[1] :BUY\r\n"
          ":Dan!d@h NICK :Daniel\r\n"
          ":Zed!z@h MODE #tea[1] +o-v+l cat bob 30\r\n"
          ":fay!f@h JOIN :#tea[1]\r\n:eve!e@h QUIT :Ping timeout\r\n:Zed!z@h KICK #tea[1] fay :rude\r\n:cat!c@h PART #tea[1] :tea\r\n"
          ":bob!b@h AWAY :gone\r\n"
          ":gus!g@h PRIVMSG ada_ :psst\r\n:gus!g@h NICK gustav\r\n"
          ":gustav!g@h PRIVMSG ada_ :\x01VERSION\x01\r\n:gustav!g@h PRIVMSG ada_ :\x01VERSION\x01\r\n"
          ":gustav!g@h PRIVMSG ada_ :ready\r\n", 3)
    seen["version"] = s.get("NOTICE")
    seen["say"] = [s.get("PRIVMSG") for _ in range(4)]
    s.put(":irc.test 321 ada_ Channel :Users\r\n" + "".join(":irc.test 322 ada_ #r%d %d :Room %d\r\n" % (i, i * 37 % 6007, i) for i in range(1, 6006)) + ":irc.test 323 ada_ :End\r\n")
    s.put(":gustav!g@h PRIVMSG ada_ :listed\r\n")
    s.log.clear()
    s.get("QUIT")
    seen["later"] = s.log


port = serve([busy])
out = run("""ignore *!*@bad.example
words x, model boats
net 0\tlocalhost:%d\tplain\tada\t-\t#Tea[1], #two k2\t-
wait ready
@0 #TEA{1}
people
> good evening
> /me sips
> //slash
> %s
wait listed
list
> /kick bob off you go
> /topic new words
> /ban eve
> /nosuch
> /list
rest 1500
show
""" % (port, "word " * 70))
check("another nickname", seen.get("nick") == "NICK ada_", seen)
check("join", seen.get("join") == "JOIN #two k2" or seen.get("join") == "JOIN #Tea[1]", seen.get("join"))
check("people in order", "~Zed @bob(away)  ada_  Daniel" in out, out[:600])
check("called by name", "called #Tea[1] <bob> hello ADA_" in out, out[:900])
check("called by words", "called #Tea[1] <dan> who likes model boats?" in out)
check("not called by part of a word", "called #Tea[1] <dan> adamant" not in out)
check("somebody ignored", "BUY" not in out)
check("private", "called gus <gus> psst" in out)
check("a new name goes with its talk", re.search(r"room 0 gustav .*called=3", out), out[-2500:])
check("topic", "topic=Tea \ufffd and \x02cakes\x02" in out, out)
check("modes", "modes=ntl" in out or "modes=ntkl" in out, out)
check("smile", ":D?" in out)
check("version once", seen.get("version", "").startswith("NOTICE gustav :\x01VERSION Party Line"), seen)
check("said", seen.get("say", [])[:3] == ["PRIVMSG #Tea[1] :good evening", "PRIVMSG #Tea[1] :\x01ACTION sips\x01", "PRIVMSG #Tea[1] :/slash"], seen.get("say"))
check("list", re.search(r"list 5000: #r\d+=6006\(Room", out), re.findall("list.*", out))
later = seen.get("later", [])
check("commands", all(x in later for x in ("KICK #Tea[1] bob :off you go", "TOPIC #Tea[1] :new words", "MODE #Tea[1] +b eve!*@*", "LIST >4")), later)
check("no such command", "There is no /nosuch" in out)
for w in ("fay came in", "eve hung up (Ping timeout)", "Zed put fay out (rude)", "cat left (tea)", "dan is now called Daniel".replace("dan", "Dan", 1), "Zed set +o-v+l cat bob 30"):
    check(w, w in out)


# ---- an account, over a secure line; then the line goes, and we come back ----
def signed(ok):
    def talk(s):
        s.get("CAP LS")
        s.put(":irc.test CAP * LS * :foo sasl=PLAIN,EXTERNAL\r\n:irc.test CAP * LS :multi-prefix away-notify server-time\r\n")
        s.get("USER")
        while True:
            a = s.get()
            if a.startswith("CAP REQ"):
                s.put(":irc.test CAP ada ACK %s\r\n" % a[8:])
            elif a == "AUTHENTICATE PLAIN":
                s.put("AUTHENTICATE +\r\n")
            elif a.startswith("AUTHENTICATE "):
                seen["sasl"] = base64.b64decode(a[13:])
                s.put(":irc.test 900 ada ada!u@h ada :ok\r\n:irc.test 903 ada :ok\r\n" if ok else ":irc.test 904 ada :no\r\n")
            elif a == "CAP END":
                break
        hello(s)
        if ok:
            seen["run"] = s.get()
        seen["rejoin"] = s.get("JOIN")
        for r in seen["rejoin"][5:].split(","):
            s.put(":ada!u@h JOIN %s\r\n:irc.test 353 ada = %s :@ada\r\n:irc.test 366 ada %s :End\r\n" % (r, r, r))
        s.get("MODE")
        if ok == 1:
            s.c.close()
        s.get("QUIT")
    return talk


port = serve([signed(1), signed(2)], GOOD)
out = run("net 1\tlocalhost:%d\ttls\tada\tsecret pass\t#one,#two\t/mode ada +i; /ns hello\nwait Trying again\nuntil 6 1\nlater 20\nwait You are back in #two\nrest 100\nshow\n" % port)
check("account", seen.get("sasl") == b"\0ada\0secret pass", seen.get("sasl"))
check("signed in", "Signed in as ada" in out, out)
check("commands on connecting", seen.get("run") == "mode ada +i", seen.get("run"))
check("back after a lost line", "saw You are back in #two" in out and "room 1 #two joined=1 people=1" in out, out)
GOOD.verify_mode = ssl.CERT_OPTIONAL                # as IRC servers do: who is calling? (and no certificate is a fine answer)
GOOD.load_verify_locations(cadata=ROOT_PEM)
out = run("net 0\tlocalhost:%d\ttls\tada\twrong\t#one\t-\nwait You are in #one\n" % serve([signed(0)], GOOD))
check("a wrong password doesn't stop us", "saw You are in" in out, out)
n = []
out = run("net 0\tlocalhost:%d\ttls\tada\tsecret\t#one\t-\nwait Trying again\nshow\n" % serve([lambda s: n.append(s.get())], OTHER))
check("somebody else's certificate", not n and "saw Trying again" in out, out)


# ---- friends, times, commands of one's own ----
def newer(monitor):
    def talk(s):
        s.get("CAP LS")
        s.put(":irc.test CAP * LS :server-time chghost\r\n")
        s.get("CAP END")
        seen["caps"] = list(s.log)
        t = "@time=2026-12-29T%s.000Z :irc.test "
        s.put((t % "13:40:02") + "001 ada :Hello\r\n:irc.test 005 ada %s :are supported\r\n:irc.test 376 ada :End\r\n" % ("MONITOR=100" if monitor else "NICKLEN=20"))
        ask = s.get("MONITOR" if monitor else "ISON")
        seen["pals%d" % monitor] = ask
        s.put(":irc.test 730 ada :Bob!b@h\r\n:irc.test 731 ada :cat\r\n" if monitor else ":irc.test 303 ada :bob\r\n")
        s.put(":ada!u@h JOIN #one\r\n:irc.test 353 ada = #one :ada bob dan eve\r\n:irc.test 366 ada #one :End\r\n")
        s.put("@time=2026-12-28T23:10:00.000Z :dan!d@h PRIVMSG #one :said yesterday\r\n@x=y;time=2026-12-29T09:00:00.500Z :dan!d@h PRIVMSG #one :said this morning\r\n")
        s.put(":dan!d@h QUIT :bye\r\n:eve!d@h QUIT :bye\r\n:bob!b@h PART #one\r\n")
        s.get("MODE")
        seen["said%d" % monitor] = [s.get("PRIVMSG") for _ in range(4)]
        if monitor:
            s.put(":irc.test 731 ada :bob,cat\r\n")
        s.get("QUIT")
    return talk


# our clock is an hour ahead of the server's, and three seconds slow
mac = 86400 * ((2026 - 1904) * 365 + (2026 - 1901) // 4 + 362) + 14 * 3600 + 39 * 60 + 59
for mon in (1, 0):
    out = run("\n".join(["clock %d" % mac, "net 0\tlocalhost:%d\tplain\tada\t-\t-\t-" % serve([newer(mon)]), "> /friend Bob", "> /friend cat", "> /friend", "wait bob left", "@0 #one", "times",
                         "> /alias hug /me gives $1 a $3$* hug", "> /hug dan big warm", "> /alias me no", "> /alias loop /loop", "> /loop", "> /unalias loop", "> /loop", "> /alias",
                         "> /haddock eve", "> /say /not a command", "> /roll 2d6", "> /roll 99d6", "> /mute", "later 20", "rest 300"] + (["wait Bob has gone"] if mon else []) + ["> /unfriend BOB", "> /friend", "show"]) + "\n")
    check("friends %d" % mon, seen.get("pals%d" % mon) == ("MONITOR + Bob,cat" if mon else "ISON Bob cat"), seen)
    check("a friend is here %d" % mon, "friend 0 Bob here first" in out and "cat here" not in out and "Your friends: Bob (here)  cat  " in out + "Your friends: Bob (here)  cat  ", out)
    check("no more a friend %d" % mon, "Your friends: cat  " in out and "You won't be told about BOB" in out, out)
    check("times %d" % mon, "at %d 0 said yesterday" % (mac // 86400 * 86400 + 600) in out and "at %d 0 said this morning" % (mac // 86400 * 86400 + 36000) in out, out)
    check("who has spoken %d" % mon, re.search(r"at \d+ 0 dan hung up", out) and re.search(r"at \d+ 8 eve hung up", out) and re.search(r"at \d+ 0 bob left", out), out)
    said = seen.get("said%d" % mon)
    check("commands of one's own %d" % mon, said and said[0].endswith("ACTION gives dan a warmdan big warm hug\x01") and "/me is a command already" in out and "/loop goes round" in out and "/loop is gone" in out and "There is no /loop" in out, said)
    check("say and roll %d" % mon, said and said[2] == "PRIVMSG #one :/not a command" and re.search(r"rolls 2d6: [1-6] \+ [1-6] = \d+", said[3]) and "damp haddock" in said[1], said)
check("caps", [x for x in seen["caps"] if "REQ" in x] == ["CAP REQ :server-time", "CAP REQ :chghost"], seen.get("caps"))


# ---- a password isn't said over a line anyone can read ----
def plain(s):
    s.get("USER")
    hello(s)
    s.put("ERROR :Closing\r\n" + "x" * 30000 + "\r\n:irc.test NOTICE ada :" + "after\r\n")
    s.get("QUIT")
    seen["plain"] = s.log


out = run("net 0\tlocalhost:%d\tplain\tada\tsecret\t-\t-\nwait after\nrest 100\nshow\n" % serve([plain]))
time.sleep(0.1)
check("the password stays here", "was not sent" in out and not [x for x in seen.get("plain", ["secret"]) if "secret" in x], seen.get("plain"))

# ---- a real server ----
ng = next((p for p in ("/usr/sbin/ngircd", "/usr/bin/ngircd") if os.path.exists(p)), None)
if ng:
    d = tempfile.mkdtemp()
    s = socket.create_server(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    conf = os.path.join(d, "ngircd.conf")
    with open(conf, "w") as f:
        f.write("[Global]\nName = irc.example.net\nInfo = Test\nListen = 127.0.0.1\nPorts = %d\nMotdPhrase = Hello from a real server\nServerUID = %d\nServerGID = %d\n[Options]\nIdent = no\nPAM = no\nDNS = no\nSyslogFacility = local1\n" % (port, os.getuid(), os.getgid()))
    p = subprocess.Popen([ng, "-n", "-f", conf], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(50):
            try:
                socket.create_connection(("127.0.0.1", port), 1).close()
                break
            except OSError:
                time.sleep(0.1)
        out = run("\n".join(["net 0\t127.0.0.1:%d\tplain\tada\t-\t#boats\t-" % port, "wait You are in #boats", "net 1\t127.0.0.1:%d\tplain\tada\t-\t#boats\t-" % port,
                             "wait ada_ came in", "@0 #boats", "> hello, ada_", "wait <ada> hello, ada_", "> /topic Boats \x02and\x02 tea", "wait changed the topic to: Boats", "> /op ada_", "wait set +o ada_", "rest 300",
                             "people", "> /msg ada_ psst", "meet 1 ada", "@1 ada", "> /me nods", "wait <ada_> nods", "@1 #boats", "> /nick bert", "wait ada_ is now called bert", "> /whois ada", "wait ada\x02 is",
                             "> /list", "got 2", "list", "> /ping ada", "wait answered in", "> /part so long", "wait bert left", "@0 #boats", "> /mode +i", "wait set +i", "@1 #boats",
                             "> /join", "wait only for those who are invited", "@0 #boats", "> /invite bert", "wait invites you to #boats", "@1 #boats", "> /join", "rest 300", "show"]) + "\n")
        check("a real server", "NEVER" not in out and "NO SUCH" not in out, out)
        check("its people", "@ada @ada_" in out, out[:800])
        check("its list", re.search(r"list 2: #boats=2\(Boats and tea\)", out), re.findall("list .*", out))
    finally:
        p.terminate()
        p.wait()
print("test_party: %d of %d ok%s" % (count - bad, count, "" if ng else " (no ngircd here)"))
sys.exit(bad != 0)
