"""The music of New Balls Please (original): one tune for a sunny afternoon and
one for the cup. During play there is only the ball. Death Keeps Time's band
plays them.

    music.py DIR        write them as .wav files, to listen to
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
Piece, foxtrot, pad, RATE = band.Piece, band.foxtrot, band.pad, band.RATE


def oompah(p, cs, bass=.5, off=.2, kind="pizz", mid=60):
    for b, d, root, ks in cs:
        lo = 36 + (root - 4) % 12 + 4
        for k in range(int(d)):
            if int(b + k) % 2 == 0:
                p.play("bass", lo + (0 if int(b + k) % 4 == 0 else ks[2] - 12 if lo + ks[2] > 50 else ks[2]), b + k, .7, bass, .15)
            else:
                for m in p.near(root, ks[:3], mid):
                    p.play(kind, m, b + k, .3, off, .3)


def title():                                    # a sunny afternoon, everybody in white
    p = Piece(24, 4, 144, .14, 71)
    cs = p.chords("G6|G6|Am7|D7|G6|E7|Am7|D7|G6|G7|C6|Cm6|G6 E7|Am7 D7|G6|D7|C6|Cm6|G6|G7|C6|A7|D7|D7")
    oompah(p, cs, .5, .16, "piano", 62)
    for b in range(0, 96, 2):
        p.play("brush", 30, b + 1, .15, .13, .2)
    p.tune("vibes", "d5:.5 b4:.5 d5:1 g5:1 b5:1 | a5:.5 g5:.5 e5:1 d5:2 | c5:.5 e5:.5 a5:1 g5:1 e5:1 | f#5:3 r:1 | g5:.5 f#5:.5 g5:1 b5:1 d6:1 | c6:.5 b5:.5 g#5:1 e5:2 | a5:1 c6:.5 a5:.5 e5:1 c5:1 | d5:1 f#5:1 a5:1 r:1 |"
           "d5:.5 b4:.5 d5:1 g5:1 b5:1 | d6:.5 b5:.5 g5:1 f5:2 | e5:1 g5:1 c6:1 b5:.5 a5:.5 | g5:1 eb5:1 c5:2 | b4:.5 d5:.5 g5:1 g#5:1 b5:1 | a5:1 e5:1 f#5:1 a5:1 | g5:2 b5:.5 g5:.5 d5:1 | r:4", .3, wet=.25)
    p.tune("clarinet", "e5:2 g5:1 e5:1 | eb5:2 g5:1 eb5:1 | d5:1.5 e5:.5 g5:1 b4:1 | d5:1 f5:2 r:1 | e5:2 g5:1 c6:1 | c#6:1.5 b5:.5 a5:1 g5:1 | f#5:1 e5:1 f#5:1 g5:1 | a5:3 r:1", .25, 64)
    for b, s in ((12, "a5:.5 f#5:.5 d5:.5 r:.5"), (30, "f#5:.5 a5:.5 d6:1"), (60, "d5:.5 e5:.5 f#5:.5 a5:.5 d6:1"), (92, "d6:.5 c6:.5 a5:.5 f#5:.5 d5:1")):
        p.tune("celesta", s, .16, b)
    return p.done()


def cup():                                      # before a match that matters
    p = Piece(16, 4, 108, .12, 72)
    cs = p.chords("C6|F6|C6|G7|Am6|D7|G6|G7|C6|C7|F6|Fm6|C6|D7 G7|C6|G7")
    oompah(p, cs, .55, .18)
    pad(p, cs, .06, 58)
    p.tune("trumpet", "c5:1.5 c5:.5 e5:1 g5:1 | a5:1.5 g5:.5 f5:1 a5:1 | g5:1.5 e5:.5 c5:2 | d5:3 r:1 | e5:1.5 e5:.5 a5:1 e5:1 | f#5:1.5 e5:.5 d5:1 f#5:1 | g5:1 b5:1 d5:1 b4:1 | g4:3 r:1 |"
           "c5:1.5 c5:.5 e5:1 g5:1 | bb5:1.5 a5:.5 g5:1 e5:1 | f5:1 a5:1 c6:2 | ab5:1.5 g5:.5 f5:2 | e5:1 g5:1 c6:1 g5:1 | f#5:1 a5:1 g5:1 b4:1 | c5:3 r:1 | r:4", .25)
    for b, s in ((14, "g5:.5 b5:.5 d6:1"), (30, "g5:.5 f5:.5 d5:1"), (58, "c5:.5 e5:.5"), (60, "g5:.5 b5:.5 d6:.5 b5:.5 g5:1")):
        p.tune("celesta", s, .16, b)
    return p.done()


PIECES = (title, cup)                    # game.h's MU_..., from 1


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
