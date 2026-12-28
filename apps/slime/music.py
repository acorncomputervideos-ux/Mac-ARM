"""The music of Slime and Punishment (original): three tunes for snails, a
bounce, a creep and a small fanfare. Death Keeps Time's band plays them.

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


def title():                                    # a march, for those with one foot
    p = Piece(16, 4, 116, .14, 61)
    cs = p.chords("F6|F6|Bb6|F6|G7|C7|F6|C7|F6|F7|Bb6|Bo|F6|D7|G7 C7|F6")
    oompah(p, cs, .55, .2)
    p.tune("clarinet", "f4:.5 g4:.5 a4:1 c5:1 a4:1 | d5:1 c5:1 a4:2 | bb4:.5 c5:.5 d5:1 f5:1 d5:1 | c5:3 r:1 | b4:.5 c5:.5 d5:1 g5:1 f5:1 | e5:1 d5:1 c5:1 bb4:1 | a4:1 c5:.5 a4:.5 f4:1 a4:1 | g4:3 r:1 |"
           "f4:.5 g4:.5 a4:1 c5:1 a4:1 | eb5:1 d5:1 c5:2 | d5:.5 eb5:.5 f5:1 bb5:1 f5:1 | ab5:1 f5:1 d5:2 | c5:1 a4:.5 c5:.5 f5:1 a5:1 | f#5:1 a5:1 d5:2 | g5:1 f5:1 e5:1 bb4:1 | a4:1 f4:1 f4:1 r:1", .27)
    for b, s in ((14, "c6:.5 a5:.5 f5:1"), (30, "c6:.5 d6:.5 e6:1"), (46, "f6:.5 d6:.5 b5:1"), (62, "f5:.5 r:1.5")):
        p.tune("trumpet", s, .15, b)
    return p.done()


def creep():                                    # on tiptoe, if they had any
    p = Piece(24, 4, 124, .1, 62)
    cs = p.chords("Am6|Am6|E7|Am6|Dm6|Am6|B7|E7|Am6|A7|Dm6|F7|Am6|E7|Am6|E7|C6|G7|C6|A7|Dm6|Am6|B7 E7|Am6")
    oompah(p, cs, .5, .16)
    for b in range(1, 96, 2):
        p.play("brush", 30, b, .1, .12, .3)
    p.tune("pizz", "a4:.5 r:.5 c5:.5 r:.5 e5:.5 d#5:.5 e5:1 | r:1 c5:.5 r:.5 a4:1 r:1 | b4:.5 r:.5 d5:.5 r:.5 g#5:.5 f5:.5 e5:1 | c5:.5 b4:.5 a4:1 r:2 | f5:.5 r:.5 d5:.5 r:.5 a5:.5 g#5:.5 a5:1 | e5:.5 r:.5 c5:.5 r:.5 a4:1 r:1 | d#5:.5 r:.5 f#5:.5 r:.5 a5:.5 f#5:.5 d#5:1 | e5:1 r:3 |"
           "a5:.5 r:.5 e5:.5 r:.5 c5:.5 b4:.5 c5:1 | c#5:.5 r:.5 e5:.5 r:.5 g5:1 e5:1 | f5:.5 r:.5 a5:.5 r:.5 d5:1 f5:1 | eb5:.5 r:.5 f5:.5 r:.5 a5:1 r:1 | e5:.5 r:.5 c5:.5 r:.5 a4:.5 b4:.5 c5:1 | b4:.5 r:.5 d5:.5 r:.5 g#4:1 b4:1 | a4:1 r:1 a5:.5 r:1.5 | r:4", .5, wet=.4)
    p.tune("clarinet", "g4:1 c5:1 e5:1 g5:1 | f5:1 d5:1 b4:2 | c5:.5 d5:.5 e5:1 g5:1 e5:1 | c#5:3 r:1 | d5:1 f5:1 a5:1 f5:1 | e5:1 c5:1 a4:2 | f#4:1 a4:1 g#4:1 b4:1 | a4:2 r:2", .24, 64)
    for b, s in ((14, "e5:.5 g#5:.5 b5:1"), (30, "g#5:.5 b5:.5 e6:1"), (60, "e6:.5 d6:.5 b5:.5 g#5:.5"), (78, "a5:.5 c#6:.5")):
        p.tune("celesta", s, .16, b)
    return p.done()


def win():                                      # three cheers, slowly
    p = Piece(8, 4, 132, .12, 63)
    cs = p.chords("C6|F6|C6|G7|C6 C7|F6 Fm6|C6 G7|C6")
    oompah(p, cs, .55, .2)
    pad(p, cs, .06, 60)
    p.tune("trumpet", "g4:.5 g4:.5 c5:1 e5:1 g5:1 | a5:1 f5:1 c5:2 | g5:.5 e5:.5 c5:1 e5:1 c5:1 | d5:3 r:1 | e5:.5 g5:.5 c6:1 bb5:1 g5:1 | a5:1 c6:1 ab5:1 f5:1 | g5:1 e5:1 f5:1 d5:1 | c5:3 r:1", .27)
    p.tune("celesta", "r:12 | g5:.5 a5:.5 b5:.5 d6:.5 g6:2 | r:12 | c6:.5 e6:.5 g6:3", .18)
    return p.done()


PIECES = (title, creep, win)                    # game.h's MU_..., from 1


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
