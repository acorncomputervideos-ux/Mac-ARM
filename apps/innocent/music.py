"""The music of It Was Like That (original): a very small band, on tiptoe.
The players are Death Keeps Time's.

    music.py DIR        write them as .wav files, to listen to
"""
import importlib.util
import os
import struct
import sys

import numpy as np

_s = importlib.util.spec_from_file_location("tessel_music", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tessel", "music.py"))
band = importlib.util.module_from_spec(_s)
_s.loader.exec_module(band)
Piece, foxtrot, pad, RATE = band.Piece, band.foxtrot, band.pad, band.RATE


def creep(p, cs, bass=.42, pluck=.2, mid=62):   # one paw, then another
    for b, d, root, ks in cs:
        lo, ms = 36 + (root - 4) % 12 + 4, p.near(root, ks, mid)
        for k in range(int(d)):
            if k % 2 == 0:
                p.play("bass", lo + (0 if k % 4 == 0 else ks[2] - 12 if lo + ks[2] > 50 else ks[2]), b + k, .7, bass, .15)
            else:
                for m in ms:
                    p.play("pizz", m, b + k, .3, pluck, .35)
            if k % 4 == 3:
                p.play("pizz", ms[-1] + 12, b + k + .5, .2, pluck * .7, .4)


def title():                                    # he owns the place
    p = Piece(16, 4, 112, .16, 51)
    cs = p.chords("Dm6|A7|Dm6|D7|Gm6|Dm6|E7|A7|Dm6|A7|Dm6|D7|Gm6|Dm6 Bb7|E7 A7|Dm6")
    creep(p, cs)
    p.tune("clarinet", "r:1 d5:.5 e5:.5 f5:1 a5:1 | g5:.5 f5:.5 e5:1 c#5:2 | r:1 d5:.5 e5:.5 f5:1 d5:1 | f#5:3 r:1 | g5:.5 a5:.5 bb5:1 g5:1 e5:1 | f5:1 d5:1 a4:2 | g#4:.5 b4:.5 d5:1 e5:1 g#5:1 | a5:3 r:1 |"
           "r:1 d5:.5 e5:.5 f5:1 a5:1 | c#6:1 a5:1 g5:2 | f5:.5 e5:.5 d5:1 a5:1 f5:1 | c6:2 a5:2 | bb5:.5 a5:.5 g5:1 e5:1 bb4:1 | a4:1 d5:1 f5:1 d5:1 | g#4:1 d5:1 c#5:1 e5:1 | d5:3 r:1", .26)
    for b, s in ((14, "a6:.5 f#6:.5 d6:.5"), (30, "e6:.5 c#6:.5 a5:.5"), (46, "f#6:.5 a6:1"), (62, "d6:.5 a5:.5 d6:1")):
        p.tune("celesta", s, .15, b)
    return p.done()


def prowl():                                    # everybody is asleep. For now
    p = Piece(16, 4, 104, .18, 52)
    cs = p.chords("Am6|Am6|Dm6|Am6|B7|E7|Am6|E7|Am6|A7|Dm6|F7|B7|E7|Am6 F7|E7 Am6")
    creep(p, cs, .4, .17, 60)
    p.tune("vibes", "r:2 e5:.5 c5:.5 a4:1 | r:4 | r:1 f5:.5 d5:.5 b4:1 a4:1 | c5:3 r:1 | d#5:1.5 b4:.5 f#4:2 | g#4:1 b4:1 e5:2 | r:1 c5:.5 e5:.5 a5:1 e5:1 | d5:1 b4:1 g#4:2 |"
           "r:2 e5:.5 c5:.5 a4:1 | c#5:1 e5:1 g5:2 | f5:.5 e5:.5 d5:1 b4:2 | eb5:1 c5:1 a4:2 | b4:1 d#5:1 f#5:1 a5:1 | g#5:2 e5:2 | c5:1 a4:1 eb5:1 c5:1 | b4:1 g#4:1 a4:2", .24, wet=.55)
    return p.done()


def footsteps():                                # do not move
    p = Piece(8, 4, 92, 0, 53)
    cs = p.chords("Cm6|Ab7|Cm6|G7|Fm6|Cm6|Ab7|G7")
    pad(p, cs, .1, 57)
    for b, d, root, ks in cs:
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 1.2, .5, .3)
        p.play("bass", 36 + (root - 4) % 12 + 5, b + 2.5, .4, .32, .3)
        for k, m in enumerate(p.near(root, ks, 72)[:3]):
            p.play("pizz", m, b + 1 + k * .5, .3, .2, .5)
    p.tune("clarinet", "g4:3 ab4:1 | gb4:4 | eb4:1 g4:1 c5:2 | b4:4 | c5:3 d5:1 | eb5:2 c5:2 | gb4:2 ab4:2 | g4:4", .2, wet=.6)
    return p.done()


def zoomies():                                  # for no reason
    p = Piece(8, 4, 210, 0, 54)
    cs = p.chords("G6|E7|A7|D7|G6|G7|C6 Cm6|D7")
    foxtrot(p, cs, .5, .15, .2, 62)
    p.tune("trumpet", "g5:.5 b5:.5 g5:.5 d5:.5 g5:.5 b5:.5 d6:1 | e5:.5 g#5:.5 b5:.5 g#5:.5 e5:2 | a5:.5 c#6:.5 a5:.5 e5:.5 g5:1 e5:1 | f#5:.5 a5:.5 c6:.5 a5:.5 d6:2 |"
           "g5:.5 b5:.5 g5:.5 d5:.5 g5:.5 b5:.5 d6:1 | f5:.5 g5:.5 b5:.5 d6:.5 f6:2 | e6:.5 c6:.5 g5:.5 e5:.5 eb6:.5 c6:.5 g5:.5 eb5:.5 | d5:.5 f#5:.5 a5:.5 c6:.5 d6:1 r:1", .24)
    return p.done()


def nap():                                      # four o'clock
    p = Piece(8, 3, 84, 0, 55)
    cs = p.chords("F6|C7|F6|Dm|Gm|C7|F6|F6")
    pad(p, cs, .08, 57)
    for b, d, root, ks in cs:
        ms = p.near(root, ks, 62)
        for k in range(int(d) * 2):
            p.play("harp", ms[(0, 1, 2, 1, 2, 1)[k % 6] % len(ms)], b + k * .5, .5, .14, .6)
    p.tune("celesta", "a5:1.5 g5:.5 f5:1 | g5:2 e5:1 | f5:1.5 g5:.5 a5:1 | d5:3 | bb5:1.5 a5:.5 g5:1 | e5:2 g5:1 | f5:3 | r:3", .28, wet=.6)
    return p.done()


PIECES = (title, prowl, footsteps, zoomies, nap)        # from 1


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
        print("%-9s %5.1f s  rms %4.1f  peak %d  seam %d" % (f.__name__, len(a) / RATE, np.sqrt((x ** 2).mean()), abs(x).max(), abs(x[0] - x[-1])))
