"""The music of Edwin's Night Out (original): seven tunes for a small band
that is out as late as he is. The players are Death Keeps Time's.

    music.py DIR        write them as .wav files, to listen to
"""
import os
import struct
import sys

import numpy as np

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tessel"))
import importlib.util  # noqa: E402

_s = importlib.util.spec_from_file_location("tessel_music", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tessel", "music.py"))
band = importlib.util.module_from_spec(_s)
_s.loader.exec_module(band)
Piece, foxtrot, pad, RATE = band.Piece, band.foxtrot, band.pad, band.RATE


def title():                                    # soft paws, and a tune to hum on the way home
    p = Piece(16, 4, 120, .16, 21)
    cs = p.chords("Am6|E7|Am6|A7|Dm6|Am6|B7|E7|Am6|E7|Am6|A7|Dm6|Am6 F7|B7 E7|Am6")
    foxtrot(p, cs, .5, .12, .17, 62, True)
    p.tune("clarinet", "r:1 a4:.5 b4:.5 c5:1 e5:1 | g#4:1 b4:1 d5:2 | c5:.5 b4:.5 a4:1 c5:1 e5:1 | c#5:3 r:1 | d5:.5 e5:.5 f5:1 a5:1 f5:1 | e5:1 c5:1 a4:2 | f#4:.5 a4:.5 b4:1 d#5:1 f#5:1 | e5:3 r:1 |"
           "r:1 a4:.5 b4:.5 c5:1 e5:1 | g#5:1 e5:1 d5:2 | c5:.5 d5:.5 e5:1 a5:1 g#5:1 | g5:2 e5:2 | f5:.5 e5:.5 d5:1 f5:1 a5:1 | e5:1 c5:1 eb5:1 c5:1 | b4:1 d#5:1 d5:1 b4:1 | a4:3 r:1", .27)
    for b, s in ((14, "e6:.5 c6:.5"), (30, "b5:.5 d6:.5 e6:1"), (46, "a5:.5 c#6:.5 e6:1"), (61, "e6:.5 c6:.5 a5:1")):
        p.tune("celesta", s, .16, b)
    return p.done()


def roofs():                                    # running along the ridge
    p = Piece(16, 4, 152, .12, 22)
    cs = p.chords("G6|E7|Am7|D7|G6|G7|C6|Cm6|G6|E7|A7|D7|G6 G7|C6 Cm6|G6 D7|G6")
    foxtrot(p, cs, .5, .13, .2, 62)
    p.tune("trumpet", "d5:.5 e5:.5 g5:1 r:1 b4:1 | d5:1 b4:1 g#4:2 | c5:.5 d5:.5 e5:1 a5:1 g5:1 | f#5:3 r:1 | g5:.5 f#5:.5 g5:1 b5:1 d5:1 | f5:1 d5:1 b4:2 | e5:1 g5:1 a5:1 g5:1 | eb5:2 c5:2 |"
           "d5:.5 e5:.5 g5:1 r:1 b5:1 | g#5:1 e5:1 d5:2 | c#5:.5 e5:.5 g5:1 a5:1 c#6:1 | c6:1 a5:1 f#5:2 | b5:1 g5:1 f5:1 d5:1 | e5:1 g5:1 eb5:1 c5:1 | b4:1 d5:1 f#5:1 a5:1 | g5:3 r:1", .24)
    for b, s in ((6, "d6:.5 b5:.5 g#5:1"), (22, "f6:.5 d6:.5 b5:1"), (42, "g6:.5 e6:.5 c#6:1"), (62, "g6:1")):
        p.tune("vibes", s, .18, b)
    return p.done()


def market():                                   # the stalls are shut, but somebody left an accordion's waltz behind
    p = Piece(24, 3, 158, 0, 23)
    cs = p.chords("Dm|Dm|A7|A7|A7|A7|Dm|Dm|Gm|Gm|Dm|Dm|E7|E7|A7|A7|F6|F6|C7|C7|Gm|A7|Dm|Dm")
    for b, d, root, ks in cs:
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 1, .5, .15)
        for k in (1, 2):
            for m in p.near(root, ks[:4], 60):
                p.play("piano", m, b + k, .3, .12, .3)
    p.tune("clarinet", "a4:1 d5:1 f5:1 | a5:2 g5:1 | g5:1 e5:1 c#5:1 | e5:3 | a4:1 c#5:1 e5:1 | g5:2 f5:1 | f5:1 d5:1 a4:1 | d5:3 | bb4:1 d5:1 g5:1 | bb5:2 a5:1 | a5:1 f5:1 d5:1 | f5:3 |"
           "g#5:1 b5:1 g#5:1 | e5:2 d5:1 | c#5:1 e5:1 a5:1 | g5:3 | a5:2 c6:1 | a5:1 f5:2 | g5:2 bb5:1 | g5:1 e5:2 | d5:1 g5:1 bb5:1 | a5:1 g5:1 c#5:1 | d5:3 | r:3", .26)
    pad(p, cs, .05, 57)
    return p.done()


def river():                                    # fog, and a long way to the other bank
    p = Piece(12, 4, 84, .1, 24)
    cs = p.chords("Em6|Am7|Em6|B7|C7|Am7|F#h|B7|Em6|C7|F#h B7|Em6")
    pad(p, cs, .13, 57)
    for b, d, root, ks in cs:
        p.play("bass", 36 + (root - 4) % 12 + 4, b, d * .8, .4, .3)
        ms = p.near(root, ks, 64)
        for k in range(int(d * 2)):
            p.play("harp", ms[(0, 2, 1, 3)[k % 4] % len(ms)], b + k * .5, .5, .16, .6)
    p.tune("vibes", "b4:1.5 e5:.5 g5:2 | r:1 e5:1 c5:1 a4:1 | b4:1.5 c#5:.5 e5:2 | d#5:3 r:1 | e5:1.5 g5:.5 bb5:2 | a5:1 g5:1 e5:2 | c5:1.5 e5:.5 a5:2 | f#5:3 r:1 | b5:1.5 g5:.5 e5:2 | bb5:1 g5:1 e5:2 | a4:1 c5:1 d#5:1 f#5:1 | e5:4", .32, wet=.7)
    return p.done()


def snow():                                     # bells on something, somewhere up there
    p = Piece(16, 4, 132, 0, 25)
    cs = p.chords("F6|F6|Gm7|C7|F6|Dm|Gm7|C7|F6|F7|Bb6|Bbm6|F6 D7|Gm7 C7|F6 C7|F6")
    foxtrot(p, cs, .4, .1, 0, 64)
    pad(p, cs, .06, 65)
    for b in range(64):
        p.play("brush", 22, b, .1, .18 if b % 2 else .28, .3), p.play("brush", 34, b + .5, .1, .12, .3)
    p.tune("celesta", "c5:.5 f5:.5 a5:1 c6:1 a5:1 | d6:1 c6:1 a5:2 | bb5:.5 a5:.5 g5:1 d5:1 g5:1 | e5:1 g5:1 c6:2 | a5:.5 bb5:.5 c6:1 f6:1 c6:1 | d6:1 a5:1 f5:2 | g5:.5 a5:.5 bb5:1 d6:1 bb5:1 | c6:3 r:1 |"
           "c5:.5 f5:.5 a5:1 c6:1 a5:1 | eb6:1 c6:1 a5:2 | d6:1 bb5:1 f5:1 bb5:1 | db6:1 bb5:1 g5:2 | c6:1 a5:1 f#5:1 a5:1 | bb5:1 g5:1 e5:1 c6:1 | a5:1 f5:1 g5:1 e5:1 | f5:3 r:1", .34, up=0)
    return p.done()


def clock():                                    # round and round, with nobody winding it
    p = Piece(16, 4, 126, 0, 26)
    cs = p.chords("Cm6|Cm6|G7|G7|Ab7|Ab7|G7|G7|Cm6|C7|Fm6|Fm6|Ab7|G7|Cm6|G+")
    for b, d, root, ks in cs:
        ms = p.near(root, ks[:3], 55)
        for k in range(int(d * 2)):
            p.play("pizz", ms[(0, 2, 1, 2)[k % 4]] + (12 if k % 8 in (3, 6) else 0), b + k * .5, .3, .32, .4)
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 1.6, .42, .2)
    pad(p, cs, .06, 60)
    p.tune("vibes", "c5:1 eb5:1 g5:1 eb5:1 | a5:2 g5:2 | f5:1 d5:1 b4:1 d5:1 | g5:4 | ab5:1 gb5:1 eb5:1 c5:1 | gb5:2 eb5:2 | d5:1 f5:1 b5:1 f5:1 | d5:4 | c6:1 a5:1 g5:1 eb5:1 | bb5:2 g5:2 | ab5:1 f5:1 d5:1 f5:1 | c5:4 |"
           "eb5:1 gb5:1 ab5:1 c6:1 | b5:2 g5:2 | c6:1 g5:1 eb5:1 g5:1 | b4:2 d#5:2", .28, wet=.5)
    return p.done()


def bird():                                     # it has the bell, and it isn't sorry
    p = Piece(16, 4, 176, .06, 27)
    cs = p.chords("Dm6|Dm6|Bb7|A7|Dm6|Dm6|Eh|A7|Gm6|Gm6|Dm6|Bb7|Eh|A7|Dm6 Bb7|A+")
    foxtrot(p, cs, .52, .12, .2, 60, True)
    for b, d, root, ks in cs:
        ms = p.near(root, ks[:3], 58)
        for k in range(int(d * 2)):
            p.play("pizz", ms[k % 3], b + k * .5, .25, .18, .3)
    p.tune("trumpet", "d5:.5 e5:.5 f5:.5 a5:.5 b5:1 a5:1 | f5:2 r:2 | d5:.5 f5:.5 ab5:.5 bb5:.5 ab5:1 f5:1 | e5:1 c#5:1 a4:2 | d5:.5 e5:.5 f5:.5 a5:.5 d6:1 b5:1 | a5:2 r:2 | g5:1 bb5:1 d6:1 bb5:1 | a5:1 g5:1 e5:2 |"
           "bb5:1.5 a5:.5 g5:1 e5:1 | d5:2 r:2 | a5:1.5 g5:.5 f5:1 d5:1 | bb4:1 d5:1 ab5:2 | g5:.5 f5:.5 e5:.5 d5:.5 bb4:1 g5:1 | e5:1 g5:1 c#6:2 | d6:1 a5:1 ab5:1 f5:1 | f5:2 c#5:2", .24)
    return p.done()


PIECES = (title, roofs, market, river, snow, clock, bird)         # night.h's MU_..., from 1


def blob(k):
    a = band.eight(PIECES[k](), 40 + k)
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
