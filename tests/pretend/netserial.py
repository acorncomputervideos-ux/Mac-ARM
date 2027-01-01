#!/usr/bin/env python3
"""netserial.py SOCKET: the other end of netserial.h (original code). The
frames go to and from a second QEMU, which does nothing but be a network
(its user mode one: the host is 10.0.2.2). Several machines may come to the
same socket: what each says, the others hear. FORWARD=8790:8090 in the
environment: port 8790 here is the first machine's 8090."""
import os
import select
import socket
import subprocess
import sys

path = sys.argv[1]
if os.path.exists(path):
    os.remove(path)
door = socket.socket(socket.AF_UNIX)
door.bind(path)
door.listen(4)
udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
udp.bind(("127.0.0.1", 0))
free = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
free.bind(("127.0.0.1", 0))
theirs = free.getsockname()
free.close()
net = subprocess.Popen(["qemu-system-aarch64", "-M", "none", "-display", "none", "-monitor", "none", "-serial", "none",
                        "-netdev", "user,id=u" + ("" if not os.environ.get("FORWARD") else ",hostfwd=tcp:127.0.0.1:%s-:%s" % tuple(os.environ["FORWARD"].split(":"))), "-netdev", "socket,id=s,udp=127.0.0.1:%d,localaddr=127.0.0.1:%d" % (udp.getsockname()[1], theirs[1]),
                        "-netdev", "hubport,id=a,hubid=0,netdev=u", "-netdev", "hubport,id=b,hubid=0,netdev=s"])
lines = {}
homes = {}                              # who lives on which line (a switch: that network answers letters for others)


def tell(frame, but=None):
    for s in lines:
        if s is not but:
            s.sendall(len(frame).to_bytes(2, "big") + frame)


try:
    came = False
    while lines or not came:
        for s in select.select([door, udp] + list(lines), [], [])[0]:
            if s is door:
                lines[door.accept()[0]] = b""
                came = True
            elif s is udp:
                tell(udp.recv(4096))
            elif s in lines:
                try:
                    d = s.recv(65536)
                except OSError:
                    d = b""
                if not d:
                    del lines[s]
                    continue
                got = lines[s] + d
                while len(got) >= 2 and len(got) >= 2 + int.from_bytes(got[:2], "big"):
                    n = int.from_bytes(got[:2], "big")
                    frame = got[2:2 + n]
                    homes[frame[6:12]] = s
                    to = homes.get(frame[:6])
                    if to in lines:
                        to.sendall(got[:2 + n])
                    else:
                        udp.sendto(frame, theirs)
                        if frame[0] & 1:
                            tell(frame, s)
                    got = got[2 + n:]
                lines[s] = got
finally:
    net.terminate()
