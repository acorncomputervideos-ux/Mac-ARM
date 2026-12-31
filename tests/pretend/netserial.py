#!/usr/bin/env python3
"""netserial.py SOCKET: the other end of netserial.h (original code). The
frames go to and from a second QEMU, which does nothing but be a network
(its user mode one: the host is 10.0.2.2)."""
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
door.listen(1)
udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
udp.bind(("127.0.0.1", 0))
free = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
free.bind(("127.0.0.1", 0))
theirs = free.getsockname()
free.close()
net = subprocess.Popen(["qemu-system-aarch64", "-M", "none", "-display", "none", "-monitor", "none", "-serial", "none",
                        "-netdev", "user,id=u", "-netdev", "socket,id=s,udp=127.0.0.1:%d,localaddr=127.0.0.1:%d" % (udp.getsockname()[1], theirs[1]),
                        "-netdev", "hubport,id=a,hubid=0,netdev=u", "-netdev", "hubport,id=b,hubid=0,netdev=s"])
try:
    line, _ = door.accept()
    got = b""
    while True:
        for s in select.select([line, udp], [], [])[0]:
            if s is udp:
                f = udp.recv(4096)
                line.sendall(len(f).to_bytes(2, "big") + f)
                continue
            d = line.recv(65536)
            if not d:
                sys.exit()
            got += d
            while len(got) >= 2 and len(got) >= 2 + int.from_bytes(got[:2], "big"):
                n = int.from_bytes(got[:2], "big")
                udp.sendto(got[2:2 + n], theirs)
                got = got[2 + n:]
finally:
    net.terminate()
