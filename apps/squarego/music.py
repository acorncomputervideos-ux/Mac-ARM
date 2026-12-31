"""The music of Square Go (original): five tunes to fall out to and one to
make up by, after the way they dance in a village hall. Death Keeps Time's
band plays them.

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
Piece, pad, RATE = band.Piece, band.pad, band.RATE


def run(text, step=.5):                         # notes of one length; "x2" makes the one before it that much longer
    out = []
    for w in text.split():
        if w[0] == "x":
            out[-1][1] *= float(w[1:])
        elif w != "|":
            out.append([w, step])
    return " ".join("%s:%g" % tuple(q) for q in out)


def hall(p, cs, bass=.5, off=.17, kind="piano", mid=62, brush=.17, drum=0):        # the left hand, the right hand and a pair of brushes
    for b, d, root, ks in cs:
        lo = 36 + (root - 4) % 12 + 4
        for k in range(int(d)):
            q = b + k
            if int(q) % 2 == 0:
                p.play("bass", lo + (0 if int(q) % 4 == 0 else ks[2] - 12 if lo + ks[2] > 50 else ks[2]), q, .8, bass, .15)
                if drum:
                    p.play("drum", 0, q, .4, drum, .25)
            else:
                for m in p.near(root, ks[:3], mid):
                    p.play(kind, m, q, .35, off, .3)
                if brush:
                    p.play("brush", 20, q, .2, brush, .2)
            if brush and int(q) % 4 == 3:
                p.play("brush", 30, q + .5, .1, brush * .6, .2)


def title():                                    # everybody in, coats off: a march that has had a drink
    p = Piece(16, 4, 126, .2, 81)
    cs = p.chords("D|D|G|A7|D|Bm|G A7|D|D|D7|G|Gm6|D|Bm|Em A7|D")
    hall(p, cs, .55, .17, drum=.35)
    p.tune("trumpet", "d5:1.5 a4:.5 d5:1 f#5:1 | a5:1.5 f#5:.5 d5:2 | b5:1.5 g5:.5 d5:1 g5:1 | e5:1 c#5:1 a4:2 | d5:1.5 a4:.5 d5:1 f#5:1 | b5:1.5 a5:.5 f#5:1 d5:1 | g5:1 b5:1 a5:1 c#5:1 | d5:3 r:1 |"
           "f#5:1.5 f#5:.5 a5:1 f#5:1 | c5:1.5 d5:.5 f#5:2 | g5:1.5 b5:.5 d6:1 b5:1 | bb5:1.5 g5:.5 e5:1 d5:1 | f#5:1 a5:1 d5:1 f#5:1 | b5:1.5 a5:.5 f#5:1 d5:1 | e5:1 g5:1 c#5:1 e5:1 | d5:3 r:1", .27, wet=.3)
    p.tune("clarinet", run("d5 f#5 a5 f#5 d5 f#5 a5 f#5 | d5 e5 f#5 a5 d6 a5 f#5 d5 | b4 d5 g5 b5 d6 b5 g5 d5 | bb4 d5 g5 bb5 d6 bb5 g5 e5 | a4 d5 f#5 a5 d6 a5 f#5 d5 | b4 d5 f#5 b5 d6 b5 f#5 d5 | e5 g5 b5 g5 c#5 e5 a5 g5 | f#5 x2 d5 x2 d5 x4"), .13, 32)
    p.tune("celesta", "r:28 a5:.5 b5:.5 c#6:.5 d6:.5 a5:1 r:1", .15)
    return p.done()


def choose():                                   # looking one another up and down
    p = Piece(8, 4, 112, .16, 82)
    cs = p.chords("Am|D7|Am|E7|Am|F7|Dm6 E7|Am")
    for b, d, root, ks in cs:
        for k in range(int(d * 2)):
            p.play("pizz", p.near(root, ks[:3], 57)[(0, 2, 1, 2)[k % 4]], b + k * .5, .3, .3, .35)
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 1.4, .5, .2), p.play("drum", 0, b, .5, .3, .3)
    p.tune("clarinet", "e5:1.5 d#5:.5 e5:1 a4:1 | c5:1 b4:.5 a4:.5 f#4:2 | r:.5 a4:.5 c5:.5 e5:.5 a5:1 g5:1 | g#5:1 e5:3 | a5:1.5 g#5:.5 a5:1 e5:1 | eb5:1 d5:.5 c5:.5 a4:2 | f5:1 d5:1 g#4:1 b4:1 | a4:2 r:2", .28)
    p.tune("vibes", "r:4 | r:2 f#5:.5 a5:.5 c6:1 | r:4 | r:2 b5:.5 g#5:.5 e5:1 | r:4 | r:2 c6:.5 a5:.5 f5:1 | r:4 | r:1 e5:.5 a5:.5 c6:2", .15)
    return p.done()


def reel():                                     # the hall's own: hands across and mind the raffle table
    p = Piece(16, 4, 172, 0, 83)
    cs = p.chords("A|A|D|E7|A|F#m|D E7|A|A|A7|D|Dm6|A|F#m|Bm E7|A")
    hall(p, cs, .5, .15, drum=.4)
    a = "e5 c#5 a4 c#5 e5 a5 c#6 a5 | e5 c#5 e5 a5 c#6 b5 a5 e5 | f#5 a5 d6 a5 f#5 a5 d5 f#5 | e5 g#5 b5 g#5 e5 d5 c#5 b4 | c#5 e5 a5 e5 c#6 a5 e5 c#5 | f#5 a5 c#6 a5 f#5 e5 c#5 a4 | d5 f#5 a5 f#5 g#5 e5 d5 b4 | a4 x2 c#5 x2 a4 x2 r x2 "
    b = "a5 x2 c#6 a5 e5 a5 c#6 a5 | g5 x2 a5 g5 e5 c#5 e5 g5 | f#5 a5 d6 f#5 a5 d6 a5 f#5 | f5 a5 d6 a5 b5 a5 f5 d5 | e5 a5 c#6 a5 e5 c#5 a4 c#5 | f#5 a5 c#6 a5 f#5 e5 c#5 a4 | b4 d5 f#5 b5 g#5 e5 g#5 b5 | a5 x2 e5 x2 a4 x2 r x2"
    p.tune("clarinet", run(a + b), .3, wet=.25)
    p.tune("trumpet", "e5:2 a5:2 | c#5:3 r:1 | d5:2 f#5:2 | e5:3 r:1 | a5:2 e5:2 | f#5:3 r:1 | f#5:2 g#5:2 | a5:2 r:2", .15, 32)
    return p.done()


def stramash():                                 # low, quick and up to something: closes, back walls and the Glen
    p = Piece(16, 4, 160, 0, 84)
    cs = p.chords("Em|Em|D|D|Em|C|D B7|Em|G|D|Am|B7|Em|C|Am B7|Em")
    for b, d, root, ks in cs:
        lo = 36 + (root - 4) % 12 + 4
        for k, (at, up) in enumerate(((0, 0), (1.5, 0), (2, 12), (3, ks[2]))):
            if at < d:
                p.play("bass", lo + up, b + at, .6, .5, .15)
        for k in range(int(d)):
            if k % 2 == 0:
                p.play("drum", 0, b + k, .4, .42, .25)
            else:
                p.play("brush", 18, b + k, .22, .2, .2)
                for m in p.near(root, ks[:3], 59):
                    p.play("piano", m, b + k, .3, .15, .3), p.play("piano", m, b + k + .5, .2, .09, .3)
    a = "e5 b4 e5 g5 b5 g5 e5 b4 | e5 f#5 g5 b5 a5 g5 f#5 e5 | d5 a4 d5 f#5 a5 f#5 d5 a4 | f#5 g5 a5 b5 a5 f#5 d5 f#5 | e5 b4 e5 g5 b5 e6 b5 g5 | c6 b5 g5 e5 c5 e5 g5 c6 | a5 f#5 d5 f#5 b4 d#5 f#5 a5 | g5 f#5 e5 x2 e5 x2 r x2 "
    b = "b5 x2 d6 b5 g5 b5 d6 b5 | a5 x2 d6 a5 f#5 a5 d6 a5 | c6 x2 b5 a5 e5 a5 c6 e6 | d#6 b5 a5 f#5 d#5 f#5 a5 b5 | e6 b5 g5 b5 e5 g5 b5 g5 | e5 g5 c6 g5 e5 c5 e5 g5 | a5 c6 b5 a5 f#5 d#5 f#5 b4 | e5 x2 g5 x2 e5 x2 r x2"
    p.tune("clarinet", run(a + b), .3, wet=.25)
    p.tune("pizz", run(a), .22, 0), p.tune("vibes", run(b), .13, 32, up=-12)
    return p.done()


def rammy():                                    # brass, at the bridge and in the dinner hall
    p = Piece(16, 4, 184, .1, 85)
    cs = p.chords("F6|F6|F7|F7|Bb7|Bb7|F6|D7|G7|C7|F6|D7|G7|C7|F6|C7")
    for b, d, root, ks in cs:
        lo = 36 + (root - 4) % 12 + 4
        for k in range(4):                      # walking, but with somewhere to be
            p.play("bass", lo + (0, ks[1], ks[2], ks[3])[k], b + k, .85, .5, .15)
        for at in (1.5, 3):
            for m in p.near(root, ks, 62):
                p.play("piano", m, b + at, .3, .15, .3)
        p.play("drum", 0, b, .4, .4, .2), p.play("drum", 0, b + 2.5, .4, .28, .2)
        p.play("brush", 18, b + 1, .2, .2, .2), p.play("brush", 18, b + 3, .2, .2, .2)
    p.tune("trumpet", "c5:.5 d5:.5 f5:1 a5:1 f5:1 | r:.5 a5:1 f5:.5 d5:1 c5:1 | c5:.5 d5:.5 f5:1 a5:.5 c6:1.5 | a5:1 f5:1 eb5:2 | d5:.5 f5:.5 bb5:1 d6:1 bb5:1 | r:.5 ab5:1 f5:.5 d5:2 | a5:1 c6:1 a5:.5 f5:1.5 | f#5:1 a5:1 c6:2 |"
           "b5:1 g5:.5 b5:.5 d6:1 b5:1 | bb5:1 g5:.5 e5:.5 c5:2 | a5:.5 c6:.5 a5:1 f5:1 c5:1 | f#5:1 a5:.5 c6:.5 d6:2 | d6:.5 b5:.5 g5:1 f5:1 d5:1 | e5:.5 g5:.5 bb5:1 c6:1 e5:1 | f5:1 r:.5 f5:.5 f5:1 r:1 | r:4", .29, wet=.25)
    for b, s in ((14, "c6:.5 a5:.5 f5:.5 eb5:.5"), (22, "ab5:.5 f5:.5 d5:.5 bb4:.5"), (60, "g5:.5 a5:.5 bb5:.5 b5:.5 c6:1 c5:1")):
        p.tune("clarinet", s, .22, b)
    return p.done()


def made_up():                                  # friends again, and the kettle on
    p = Piece(16, 3, 96, .1, 86)
    cs = p.chords("G|G|C|G|G|Em|Am|D7|G|G7|C|Cm6|G|E7|Am D7|G")
    for b, d, root, ks in cs:
        if d < 3:
            p.play("bass", 36 + (root - 4) % 12 + 4, b, 1.2, .4, .2)
            continue
        p.play("bass", 36 + (root - 4) % 12 + 4, b, 1.6, .45, .2)
        for k in (1, 2):
            for m in p.near(root, ks[:3], 62):
                p.play("piano", m, b + k, .6, .15, .4)
    pad(p, cs, .06, 57)
    p.tune("clarinet", "d5:2 b4:1 | d5:2 g5:1 | e5:1.5 g5:.5 c6:1 | b5:3 | d5:2 g5:1 | b5:1.5 a5:.5 g5:1 | e5:1 a5:1 g5:1 | f#5:3 | d5:2 b4:1 | d5:1 g5:1 b5:1 | c6:1.5 b5:.5 g5:1 | eb5:2 g5:1 | b5:1.5 a5:.5 g5:1 | g#5:1 b5:1 e5:1 | a5:1 c5:1 f#5:1 | g5:3", .28, wet=.4)
    p.tune("celesta", "r:9 | g5:.5 b5:.5 d6:2 | r:9 | d6:.5 c6:.5 a5:2 | r:9 | g5:1 eb5:2 | r:9 | b5:.5 d6:.5 g6:2", .14)
    return p.done()


PIECES = (title, choose, reel, stramash, rammy, made_up)      # game.h's MU_..., from 1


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
        print("%-9s %5.1f s  rms %4.1f  seam %d" % (f.__name__, len(a) / RATE, np.sqrt((x ** 2).mean()), abs(x[0] - x[-1])))
