#!/usr/bin/env python3
"""Flipside's engine among others (original).

    SLSK=venv/bin/python tests/host/test_soul.py build/tests/test_soul FOLDER

A small server, and a second person who uses another make of Soulseek (the
aioslsk package): files go both ways, are cut off and gone on with, and a
stranger tries things they shouldn't.
"""
import asyncio
import hashlib
import logging
import os
import random
import shutil
import sys
import zlib

from aioslsk.client import SoulSeekClient
from aioslsk.protocol import messages as m
from aioslsk.settings import (CredentialsSettings, ListeningSettings, NetworkSettings, ServerSettings, Settings, SharedDirectorySettingEntry,
                              SharesSettings, UpnpSettings)

fails = checks = 0


def check(ok, what):
    global fails, checks
    checks += 1
    if not ok:
        fails += 1
        print("FAIL", what, flush=True)


def u32(n):
    return n.to_bytes(4, "little")


def text(s):
    b = s if isinstance(s, bytes) else s.encode()
    return u32(len(b)) + b


def framed(b):
    return u32(len(b)) + b


class Server:
    """Passwords, addresses, questions passed on, private words."""

    def __init__(self):
        self.people, self.ports, self.seen, self.fault = {}, {}, [], None

    async def start(self):
        self.srv = await asyncio.start_server(self.one, "127.0.0.1", 0)
        self.port = self.srv.sockets[0].getsockname()[1]

    def send(self, who, msg):
        if who in self.people:
            self.people[who].write(msg.serialize())

    async def one(self, rd, wr):
        me = None
        try:
            while True:
                n = await rd.readexactly(4)
                b = n + await rd.readexactly(int.from_bytes(n, "little"))
                try:
                    q = m.ServerMessage.deserialize_request(b)
                except Exception as e:
                    self.seen.append(("?", me, int.from_bytes(b[4:8], "little"), str(e)[:80]))
                    continue
                kind = type(q).__qualname__.split(".")[0]
                self.seen.append((kind, me, q))
                if kind == "Login":
                    ok = q.password == "right" and q.md5hash == hashlib.md5((q.username + q.password).encode()).hexdigest()
                    if not ok:
                        wr.write(m.Login.Response(success=False, reason="INVALIDPASS").serialize())
                        continue
                    me = q.username
                    self.people[me] = wr
                    wr.write(m.Login.Response(success=True, greeting="Welcome, h\xe9!", ip="127.0.0.1", md5hash="x", privileged=False).serialize())
                elif kind == "SetListenPort":
                    self.ports[me] = q.port
                elif kind == "GetPeerAddress":
                    here = q.username in self.people
                    port = self.ports.get(q.username, 0) if here else 0
                    if self.fault == q.username:
                        port = 1                    # nobody answers there: only the other way round works
                    wr.write(m.GetPeerAddress.Response(username=q.username, ip="127.0.0.1" if here else "0.0.0.0", port=port, obfuscated_port_amount=0, obfuscated_port=0).serialize())
                elif kind == "ConnectToPeer":
                    self.send(q.username, m.ConnectToPeer.Response(username=me, typ=q.typ, ip="127.0.0.1", port=self.ports.get(me, 0), ticket=q.ticket, privileged=False, obfuscated_port_amount=0, obfuscated_port=0))
                elif kind == "CannotConnect":
                    self.send(q.username, m.CannotConnect.Response(ticket=q.ticket, username=me))
                elif kind == "JoinRoom":
                    who = [me, "Zoe", "friend"]
                    wr.write(framed(u32(14) + text(q.room) + u32(3) + b"".join(text(w) for w in who) + u32(3) + u32(2) + u32(1) + u32(2) + u32(3) + b"".join(u32(9) + u32(0) + u32(0) + u32(70 + i) + u32(5) for i in range(3)) +
                                    u32(3) + bytes(12) + u32(3) + text("GB") * 3))
                    wr.write(framed(u32(16) + text(q.room) + text("abel") + u32(2) + u32(1) + u32(0) + u32(0) + u32(12) + u32(3) + u32(0) + text("FR")))
                    wr.write(framed(u32(17) + text(q.room) + text("Zoe")))
                elif kind == "RoomChatMessage":
                    wr.write(framed(u32(13) + text(q.room) + text(me) + text(q.message)))
                    wr.write(framed(u32(13) + text(q.room) + text("abel") + text("well said, " + me.upper() + "!")))
                elif kind == "RoomList":
                    wr.write(framed(u32(64) + u32(3) + text("small") + text("The Big One") + text("") + u32(3) + u32(3) + u32(900) + u32(5) + bytes(28)))
                elif kind == "WishlistSearch":
                    for p in list(self.people):
                        if p != me:
                            self.send(p, m.FileSearch.Response(username=me, ticket=q.ticket, query=q.query))
                elif kind == "FileSearch":
                    for p in list(self.people):
                        if p != me:
                            self.send(p, m.FileSearch.Response(username=me, ticket=q.ticket, query=q.query))
                elif kind == "PrivateChatMessage":
                    self.send(q.username, m.PrivateChatMessage.Response(chat_id=77, timestamp=1700000000, username=me, message=q.message, is_direct=True))
                elif kind == "AddUser":
                    here = q.username in self.people
                    wr.write(m.AddUser.Response(username=q.username, exists=False).serialize() if not here else
                             m.AddUser.Response(username=q.username, exists=True, status=2, user_stats=m.UserStats(avg_speed=1, uploads=1, shared_file_count=1, shared_folder_count=1), country_code="GB").serialize())
                    if here:
                        wr.write(m.GetUserStatus.Response(username=q.username, status=2, privileged=False).serialize())
        except (asyncio.IncompleteReadError, ConnectionError):
            pass
        finally:
            if me and self.people.get(me) is wr:
                del self.people[me]
            wr.close()


class Flip:
    """Flipside's engine, told what to do and heard."""

    def __init__(self, program, folder):
        self.program, self.folder, self.lines, self.from_ = program, folder, [], 0

    async def start(self, port):
        self.mine = random.randint(21000, 29000)
        self.p = await asyncio.create_subprocess_exec(self.program, str(port), str(self.mine), self.folder, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT, limit=1 << 22)
        self.t = asyncio.create_task(self.listen())

    async def listen(self):
        while True:
            s = await self.p.stdout.readline()
            if not s:
                break
            self.lines.append(s.decode(errors="replace").rstrip("\n"))

    def say(self, s):
        self.p.stdin.write((s if isinstance(s, bytes) else s.encode()) + b"\n")

    async def hear(self, *starts, secs=12):
        """The next line that begins so; None if it doesn't come."""
        for _ in range(int(secs * 50)):
            while self.from_ < len(self.lines):
                s = self.lines[self.from_]
                self.from_ += 1
                if s.startswith(starts):
                    return s
            if self.p.returncode is not None:
                break
            await asyncio.sleep(0.02)
        return None

    async def items(self, what):
        self.say(what)
        out = []
        while (s := await self.hear("item", "end")) and s != "end":
            out.append(s.split(" ", 5))
        return out

    async def end(self):
        self.p.stdin.close()
        await asyncio.wait_for(self.p.wait(), 10)
        await self.t
        return self.p.returncode


def digest(p):
    try:
        with open(p, "rb") as f:
            return hashlib.sha256(f.read()).hexdigest()
    except OSError as e:
        return str(e)


async def until(f, secs=12):
    for _ in range(int(secs * 50)):
        if f():
            return True
        await asyncio.sleep(0.02)
    return False


def lay(root, files):
    for name, body in files.items():
        os.makedirs(os.path.dirname(os.path.join(root, name)), exist_ok=True)
        with open(os.path.join(root, name), "wb") as f:
            f.write(body)


async def other(server, name, port, shared, down):
    s = Settings(credentials=CredentialsSettings(username=name, password="right"),
                 network=NetworkSettings(server=ServerSettings(hostname="127.0.0.1", port=server.port), listening=ListeningSettings(port=port, obfuscated_port=port + 1), upnp=UpnpSettings(enabled=False)),
                 shares=SharesSettings(download=down, directories=[SharedDirectorySettingEntry(path=shared)]))
    c = SoulSeekClient(s)
    await c.start()
    await c.login()
    await c.shares.scan()
    return c


async def peer(flip, name, kind="P", token=None):
    rd, wr = await asyncio.open_connection("127.0.0.1", flip.mine)
    wr.write(framed(b"\0" + u32(token)) if token is not None else framed(b"\1" + text(name) + text(kind) + u32(0)))
    return rd, wr


async def reply(rd, want, secs=5):
    """The next peer message with this code."""
    async def go():
        while True:
            n = int.from_bytes(await rd.readexactly(4), "little")
            b = await rd.readexactly(n)
            if int.from_bytes(b[:4], "little") == want:
                return b[4:]
    try:
        return await asyncio.wait_for(go(), secs)
    except (asyncio.TimeoutError, asyncio.IncompleteReadError, ConnectionError):
        return None


async def main(program, work):
    rnd = random.Random(5)
    shutil.rmtree(work, ignore_errors=True)
    song = b"ID3" + rnd.randbytes(3_000_001)
    album = {"Album One/01 First Song.mp3": song, "Album One/02 Zw\u00f6lf.flac": b"fLaC" + rnd.randbytes(700_000), "Album One/cover.jpg": b"\xff\xd8" + rnd.randbytes(5000),
             "Album One/tiny.txt": b"hello", "Album One/setup.exe": b"MZ" + rnd.randbytes(5000), "Else/03 Fake Song.mp3": b"MZ" + rnd.randbytes(9000)}
    theirs, down, mine = work + "/theirs", work + "/down", work + "/card"
    ours = {"Mine/A Tune.ogg": b"OggS" + rnd.randbytes(900_000), "Mine/B Side.wav": b"RIFF" + rnd.randbytes(65536 - 4), "Secret.txt": b"s"}
    lay(theirs, album)
    lay(mine + "/boot/Music", ours)
    lay(mine, {"private.txt": b"not for anybody"})
    os.makedirs(down)
    os.makedirs(mine + "/boot/Downloads")
    server = Server()
    await server.start()
    flip = Flip(program, mine)
    await flip.start(server.port)

    flip.say("on ninefold wrong")
    s = await flip.hear("state off", secs=8)
    check(s and "isn't its password" in s, "a wrong password is refused, and not tried again: %s" % s)
    flip.say("on ninefold right")
    check(await flip.hear("state on"), "signing in")
    login = [q for k, _, q in (x for x in server.seen if x[0] == "Login")][-1]
    check(login.client_version == 177 and login.minor_version == 917, "it says which program it is")
    check(await until(lambda: any(x[0] == "SharedFoldersFiles" for x in server.seen)), "it says what it shares")
    check([x for x in server.seen if x[0] == "SharedFoldersFiles"][-1][2].shared_file_count == 0, "which is nothing")

    friend = await other(server, "friend", random.randint(30000, 38000), theirs, down)
    flip.say("search first song")
    check(await flip.hear("found"), "somebody answers a search")
    it = await flip.items("hits")
    check(len(it) == 1 and it[0][2] == str(len(song)) and it[0][5].endswith("01 First Song.mp3"), "with the song: %s" % it)

    print("fetching, cut off half way, and gone on with", flush=True)
    flip.say("limit 900000")
    flip.say("get 0")
    check(await flip.hear("get 0 4"), "the song is coming")
    flip.say("get 0")
    check(await flip.hear("no That one is on the list"), "not twice")
    await asyncio.sleep(1.3)
    flip.say("pause 0")
    s = await flip.hear("get 0 7")
    part = int(s.split()[3]) if s else 0
    check(0 < part < len(song), "paused in the middle: %s" % s)
    flip.say("save")
    await flip.hear("saved")
    check(await flip.end() == 0, "it ends, and gives everything back: %s" % flip.lines[-3:])
    flip = Flip(program, mine)
    await flip.start(server.port)
    flip.say("load")
    await flip.hear("loaded")
    flip.say("on ninefold right")
    await flip.hear("state on")
    flip.say("resume 0")
    s = await flip.hear("get 0 5", "get 0 6", secs=20)
    local = mine + "/boot/Downloads/Soulseek/Album One/01 First Song.mp3"
    check(s and s.startswith("get 0 5"), "the rest comes another day: %s" % s)
    check(digest(local) == hashlib.sha256(song).hexdigest(), "and it is the same, byte for byte")

    print("a folder at once; one that isn't what it says", flush=True)
    flip.say("search first song")
    await flip.hear("found")
    flip.say("folder 0")
    got = set()
    for _ in range(3):
        s = await flip.hear("get 1 5", "get 2 5", "get 3 5", "get 4 5", secs=25)
        got.add(s and s.split("| ")[-1])
    check(await until(lambda: digest(mine + "/boot/Downloads/Soulseek/Album One/02 Zw\u00f6lf.flac") == hashlib.sha256(album["Album One/02 Zw\u00f6lf.flac"]).hexdigest()), "the rest of the album: %s" % got)
    check(not os.path.exists(mine + "/boot/Downloads/Soulseek/Album One/setup.exe"), "but no program that came with it")
    flip.say("search fake")
    await flip.hear("found")
    flip.say("get 0")
    s = await flip.hear("get 4 5", secs=20)
    check(s and "odd" in s, "a program that calls itself a song is pointed out: %s" % s)
    flip.say("browse friend")
    s = await flip.hear("shelf 2", "shelf -1")
    check(s == "shelf 2 6", "all that somebody has: %s" % s)

    print("when they can't be called, they call us", flush=True)
    for c in list(friend.network.peer_connections):
        await c.disconnect()
    server.fault = "friend"
    await asyncio.sleep(0.3)
    flip.say("browse friend")
    check(await flip.hear("shelf 2"), "the other way round")
    server.fault = None

    print("sharing", flush=True)
    r = await friend.searches.search("tune")
    await asyncio.sleep(1)
    check(not r.results, "nothing is shared unless it is chosen")
    flip.say("share /boot/Music")
    check((await flip.hear("shared")) == "shared 3 2", "a folder is shared")
    r = await friend.searches.search("side -tune")
    check(await until(lambda: r.results), "they find it")
    if r.results:
        f = r.results[0].shared_items[0]
        check(f.filename == "Shared\\Mine\\B Side.wav" and r.results[0].username == "ninefold", "by the name it has there: %s" % f.filename)
    ts = [await friend.transfers.download("ninefold", "Shared\\Mine\\" + n) for n in ("A Tune.ogg", "B Side.wav")]
    check(await until(lambda: all(t.is_finalized() for t in ts), 25), "they fetch two: %s" % [t.state for t in ts])
    for t, n in zip(ts, ("Mine/A Tune.ogg", "Mine/B Side.wav")):
        check(t.local_path and digest(t.local_path) == hashlib.sha256(ours[n]).hexdigest(), "and get %s as it is" % n)

    print("words", flush=True)
    flip.say("tell friend Hello there")
    check(await until(lambda: any(x[0] == "PrivateChatMessage" and x[2].message == "Hello there" for x in server.seen)), "words go out")
    server.send("ninefold", m.PrivateChatMessage.Response(chat_id=5, timestamp=1, username="friend", message="Hi\nyou", is_direct=True))
    s = await flip.hear("word from")
    check(s == "word from friend: Hi?you", "and come in: %s" % s)
    check(await until(lambda: any(x[0] == "PrivateChatMessageAck" and x[2].chat_id == 5 for x in server.seen)), "and are acknowledged")

    print("wishes, rooms and friends", flush=True)
    flip.say("wish first song")
    s = await flip.hear("wish 0", "wish 1", "wish 2", "wish 3", "wish 4")
    check(s and s.endswith("first song: 1, 1 new"), "a wish is asked, and answered: %s" % s)
    n = len(flip.lines)
    flip.say("again")
    check(await until(lambda: len([x for x in server.seen if x[0] == "WishlistSearch"]) == 2), "and asked again")
    await asyncio.sleep(1)
    check(not any(s.startswith("wish") for s in flip.lines[n:]), "but what is known isn't news")
    flip.say("enter harbour")
    s = await flip.hear("room harbour <Zoe>")
    check(s and "left." in s, "into a room, where people come and go: %s" % s)
    n = len(flip.lines)
    flip.say("crowd")
    await until(lambda: len([s for s in flip.lines[n:] if s.startswith("in ")]) >= 3)
    check([s for s in flip.lines[n:] if s.startswith("in ")] == ["in abel 2 12", "in friend 2 72", "in ninefold 2 70"], "and these are there: %s" % flip.lines[n:])
    flip.say("say Good evening")
    s = await flip.hear("room harbour <ninefold>")
    check(s and s.endswith("Good evening (1)"), "what we say comes back: %s" % s)
    s = await flip.hear("room harbour <abel>")
    check(s and s.endswith("well said, NINEFOLD! (3)"), "and we hear our name: %s" % s)
    flip.say("enter  two  blanks")
    check(await flip.hear("no room"), "a name the server wouldn't have")
    flip.say("rooms")
    check((await flip.hear("rooms 2")) == "rooms 2 The Big One", "the rooms there are, the fullest first")
    flip.say("friend friend")
    check(await flip.hear("person 2 friend"), "a friend is there")
    flip.say("who friend")
    check(await flip.hear("person 2 friend 2"), "and says something of themselves")
    flip.say("leave 0")
    check(await until(lambda: any(x[0] == "LeaveRoom" for x in server.seen)), "and out again")

    print("a stranger who tries things", flush=True)
    rd, wr = await peer(flip, "stranger")
    for path in ("..\\..\\private.txt", "Shared\\..\\..\\private.txt", "/private.txt", "/boot/Music/Secret.txt", "Shared\\Nothing.mp3"):
        wr.write(framed(u32(43) + text(path)))
        b = await reply(rd, 50)
        check(b and b.endswith(text("File not shared.")), "no: %s" % path)
    wr.write(framed(u32(40) + u32(1) + u32(99) + text("Free\\Virus.exe") + (5000).to_bytes(8, "little")))
    b = await reply(rd, 41)
    check(b and b[:5] == u32(99) + b"\0", "a file nobody asked for is not taken")
    frd, fwr = await peer(flip, "stranger", "F")
    fwr.write(u32(99))
    try:
        end = await asyncio.wait_for(frd.read(10), 4)
    except ConnectionError:
        end = b""
    except asyncio.TimeoutError:
        end = None
    check(end == b"", "nor a line for one")
    wr.write(framed(u32(9) + zlib.compress(bytes(40_000_000))))
    wr.write(framed(u32(15)))
    b = await reply(rd, 16)
    check(b and b"Flipside" in b, "a bomb is not unpacked, and life goes on")
    wr.write(framed(u32(36) + u32(7) + text("Shared\\Mine")))
    b = await reply(rd, 37)
    check(b and b"A Tune.ogg" in zlib.decompress(b), "one folder of ours")
    wr.write(framed(u32(4)))
    b = await reply(rd, 5)
    check(b and b"B Side.wav" in zlib.decompress(b) and b"private" not in zlib.decompress(b) and b"boot" not in zlib.decompress(b), "all of ours, and not where it is kept")
    wr.write(u32(50_000_000) + b"x" * 1000)
    try:
        await asyncio.wait_for(rd.read(), 5)
        cut = True
    except ConnectionError:
        cut = True
    except asyncio.TimeoutError:
        cut = False
    check(cut, "one who promises too much is cut off")
    lost = [await peer(flip, "crowd%d" % i) for i in range(80)]
    await asyncio.sleep(0.4)
    flip.say("search first song")
    check(await flip.hear("found", "wish"), "a crowd at the door doesn't stop us")
    for _, w in lost:
        w.close()
    flip.say("hush friend")
    n = len(flip.lines)
    server.send("ninefold", m.PrivateChatMessage.Response(chat_id=6, timestamp=1, username="friend", message="again", is_direct=True))
    await asyncio.sleep(0.5)
    check(not any("again" in s for s in flip.lines[n:]), "somebody who isn't heard isn't heard")

    print("the server goes away, and comes back", flush=True)
    for w in list(server.people.values()):
        w.close()
    check(await flip.hear("state waiting"), "it is noticed")
    odd = [x for x in server.seen if x[0] == "?"]
    check(not odd, "the server understood everything: %s" % odd[:3])
    check(await flip.end() == 0, "it ends, and gives everything back: %s" % flip.lines[-3:])
    for ln in flip.lines:
        if "ERROR" in ln or "runtime error" in ln:
            print(ln)
    try:
        await asyncio.wait_for(friend.stop(), 5)
    except Exception:
        pass


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    logging.disable(logging.CRITICAL)          # the other program talks a lot
    asyncio.run(asyncio.wait_for(main(sys.argv[1], os.path.abspath(sys.argv[2])), 170))
    print("test_soul: %d checks, %d failures" % (checks, fails))
    sys.exit(fails != 0)
