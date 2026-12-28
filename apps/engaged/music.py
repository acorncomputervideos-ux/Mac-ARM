"""The music of Engaged Tone (original): one tune, the sort a home page would
play at you whether you liked it or not. Death Keeps Time's band plays it.

    music.py DIR        write it as a .wav file, to listen to
"""
import importlib.util
import os
import struct
import sys

import numpy as np

_p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tessel", "music.py")
_s = importlib.util.spec_from_file_location("tessel_music", _p)
band = importlib.util.module_from_spec(_s)
_s.loader.exec_module(band)
Piece, RATE = band.Piece, band.RATE


def gerbils():                                  # as a sound card would: everything on the beat, and no shame
    p = Piece(16, 4, 168, .03, 97)
    cs = p.chords("C|C|G7|C|C|F|G7|C|F|C|G7|C|F|C|D7|G7")
    for b, d, root, ks in cs:
        lo = 36 + (root - 4) % 12 + 4
        for k in range(int(d)):
            if k % 2 == 0:
                p.play("bass", lo + (0 if k == 0 else 7), b + k, .5, .5, .05)
            else:
                for m in p.near(root, ks[:3], 62):
                    p.play("piano", m, b + k, .25, .2, .05)
    p.tune("celesta", "e5:.5 e5:.5 g5:.5 g5:.5 c6:1 g5:1 | e5:.5 e5:.5 g5:.5 g5:.5 e5:2 | d5:.5 d5:.5 f5:.5 f5:.5 b5:1 g5:1 | e5:.5 g5:.5 c6:1 c6:1 r:1 | e5:.5 e5:.5 g5:.5 g5:.5 c6:1 g5:1 | a5:.5 a5:.5 c6:.5 a5:.5 f5:2 | d5:.5 f5:.5 b5:.5 b5:.5 a5:1 g5:1 | c6:1 g5:1 c5:1 r:1 |"
           "a5:.5 c6:.5 a5:.5 f5:.5 a5:2 | g5:.5 c6:.5 g5:.5 e5:.5 g5:2 | f5:.5 d5:.5 b4:.5 d5:.5 f5:1 d5:1 | e5:.5 g5:.5 e5:.5 c5:.5 e5:2 | a5:.5 c6:.5 a5:.5 f5:.5 a5:2 | g5:.5 c6:.5 g5:.5 e5:.5 g5:2 | f#5:.5 a5:.5 d6:.5 a5:.5 f#5:1 a5:1 | g5:.5 g5:.5 g5:.5 a5:.5 b5:1 r:1", .34, wet=.05)
    p.tune("trumpet", "r:32 | c5:2 f5:2 | e5:2 c5:2 | d5:2 b4:2 | c5:4 | c5:2 f5:2 | e5:2 g5:2 | f#5:2 a5:2 | g5:3 r:1", .13)
    return p.done()


PIECES = (gerbils,)


def blob(k):
    a = band.eight(PIECES[k](), 60 + k)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 60) + a.tobytes()


def all_blobs():
    return [blob(k) for k in range(len(PIECES))]


if __name__ == "__main__":
    import wave
    for f, b in zip(PIECES, all_blobs()):
        a = np.frombuffer(b[22:], np.uint8)
        with wave.open("%s/%s.wav" % (sys.argv[1], f.__name__), "wb") as w:
            w.setparams((1, 1, RATE, 0, "NONE", ""))
            w.writeframes(a.tobytes())
        x = a.astype(float) - 128
        print("%-7s %5.1f s  rms %4.1f  seam %d" % (f.__name__, len(a) / RATE, np.sqrt((x ** 2).mean()), abs(x[0] - x[-1])))
