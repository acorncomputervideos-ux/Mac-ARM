"""The bits of film.bin: stretches of play for VECTOR's film, cut from the runs
the test's own player makes. (Again after any change to how he moves.)

    film.py RUNS OUT     RUNS: what those runs are called, less the number
"""
import struct
import sys

CLIPS = [(1, 120), (6, 120), (11, 120), (16, 60)]      # level, steps: as film.h has them
FROM = {1: 448, 6: 589, 11: 795, 16: 2055}


def clip(d, lv, first, n):
    has = struct.unpack("<3i", d[-12:])[0]
    o = struct.pack(">4h", lv, first, n, has)
    for k in range(first + n):
        a, g, b = struct.unpack_from("<3i", d, k * 12)
        o += bytes([a >> 8 & 255, a & 255, g >> 3 & 255, (g << 5 | b) & 255])
    return o


if __name__ == "__main__":
    with open(sys.argv[2], "wb") as f:
        for lv, n in CLIPS:
            f.write(clip(open("%s%d" % (sys.argv[1], lv), "rb").read(), lv, FROM[lv], n))
