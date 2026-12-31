#!/usr/bin/env python3
"""Answers "which printers are there?" (multicast DNS) as printers on a
network would, for trying Press Room in an emulator (original code):

    printers.py ADDRESS PORT [NAME [MODEL [PLACE]]]

The printer itself can be ippeveprinter, from CUPS, on that port. With its
name there is another one, which never answers.
"""
import socket
import struct
import sys

ADDRESS, PORT = sys.argv[1], int(sys.argv[2])
NAME, MODEL, PLACE = (sys.argv[3:] + ["Kitchen Printer", "Pretend Inkling 300", "The kitchen"][len(sys.argv) - 3:])[:3]
SERVICE = b"\x04_ipp\x04_tcp\x05local\0"


def label(s):
    s = s.encode()
    return bytes([len(s)]) + s


def rr(name, kind, data, ttl=10):
    return name + struct.pack(">HHIH", kind, 1, ttl, len(data)) + data


def printer(name, model, place, host, address, port):
    who, where = label(name) + SERVICE, label(host) + b"\x05local\0"
    text = b"".join(label(t) for t in ("txtvers=1", "rp=ipp/print", "ty=" + model, "note=" + place, "pdl=image/urf,image/pwg-raster"))
    return [rr(SERVICE, 12, who), rr(who, 33, struct.pack(">HHH", 0, 0, port) + where), rr(who, 16, text), rr(where, 1, socket.inet_aton(address))]


def main():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("", 5353))
    s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton("224.0.0.251") + socket.inet_aton("0.0.0.0"))
    all_of = printer(NAME, MODEL, PLACE, "kitchen", ADDRESS, PORT) + printer("Office Laser", "Pretend Lumen 12", "Upstairs", "office", "10.0.2.77", 631)
    while True:
        q, whom = s.recvfrom(4096)
        if len(q) < 12 or q[2] & 0x80 or SERVICE not in q:
            continue
        s.sendto(q[:2] + struct.pack(">5H", 0x8400, 0, len(all_of), 0, 0) + b"".join(all_of), whom)


main()
