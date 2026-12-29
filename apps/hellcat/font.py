#!/usr/bin/env python3
"""Hellcat's letters: Ninefold Pixel, each as how wide it is, then 14 rows
of two bytes, the leftmost dot highest.    font.py OUT"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import pen  # noqa: E402


def letters():
    out = b""
    for a in pen.font(True):
        out += bytes([a.shape[1]])
        for row in a[:, :, 3]:
            out += struct.pack(">H", sum(1 << (15 - x) for x, v in enumerate(row[:16]) if v))
    return out


if __name__ == "__main__":
    open(sys.argv[1], "wb").write(letters())
