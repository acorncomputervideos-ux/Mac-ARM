#!/usr/bin/env python3
"""All the pictures of Death Takes the Sleeper in one piece for play.h
(original; docs/SLEEPER.md).    python3 apps/sleeper/paint.py OUT.bin"""
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import folk     # noqa: E402
import bits     # noqa: E402
import train    # noqa: E402
import art      # noqa: E402  (the first case's: how a sprite, a palette and the letters are packed)

PICTURES = train.PLACES
PROPS = "phone_p door_p cup_p pig_p".split()
ITEMS = "watch ticket pig3 pig8 cup carkey chain leaf diary letter book gin coal roll bead matches".split()
FIGURES = ["t_side", "t_front", "t_back"] + folk.PEOPLE


def picture(name):
    """As art.picture: palette, dots, what stands in front, the floor and the light."""
    p = getattr(train, name)()
    i, pal = train.quantise(p.finish(), 200)
    front = np.zeros(i.shape, np.uint8)
    for m, base in p.fronts:
        front[m] = np.maximum(front[m], int(base))
    more = bytes([max(int(p.polish[2] * 255) if p.polish else 0, p.wet), 0, 0, 0]) + p.lightmap().tobytes() + np.packbits(p.bare | (p.wet > 0), axis=1, bitorder="little").tobytes()
    return bytes(pal.tobytes()) + bytes(600 - pal.size) + i.astype(np.uint8).tobytes() + front.tobytes() + more


def blob():
    with ProcessPoolExecutor(min(4, os.cpu_count() or 1)) as ex:
        parts = list(ex.map(picture, PICTURES))
    pr, it, fr = bits.props(), bits.items(), folk.frames()
    parts += [art.pack([pr[n]]) for n in PROPS]
    parts.append(art.pack([it[n] for n in ITEMS]))
    parts += [art.pack(fr[n]) for n in FIGURES]
    parts.append(art.font())
    import title
    parts.append(art.pack(title.alphabet()))
    at, offs, out = 20 + 4 * len(parts), [], b""
    for q in parts:
        q += b"\0" * (-len(q) % 4)
        offs.append(at)
        at += len(q)
        out += q
    return b"DKTA" + struct.pack("<IIII", len(parts), len(PICTURES), len(PROPS), len(FIGURES)) + b"".join(struct.pack("<I", o) for o in offs) + out


if __name__ == "__main__":
    b = blob()
    open(sys.argv[1], "wb").write(b)
    print(len(b), "bytes")
