#!/usr/bin/env python3
"""The band of Death Takes the Sleeper (docs/SLEEPER.md): nine original tunes
and Auld Lang Syne, which is everybody's (a traditional air). Played by the
first case's instruments (apps/tessel/music.py).
    python3 apps/sleeper/band.py OUTDIR    writes .wav files"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tessel"))
from music import RATE, Piece, eight, foxtrot, pad  # noqa: E402


def low(root):
    return 36 + (root - 4) % 12 + 4


def street():
    """King's Cross, ten minutes to go."""
    p = Piece(16, 4, 132, .16, 21)
    cs = p.chords("G6|G6|E7|E7|Am7|D7|G6 E7|Am7 D7|G6|G7|C6|Cm6|G6|E7|Am7 D7|G6 D+")
    foxtrot(p, cs, .48, .12, .17)
    p.tune("clarinet", "b4:1 d5:1 g5:1.5 f#5:.5 | e5:1 d5:3 | b4:1 d5:1 g#5:1.5 f#5:.5 | e5:4 | c5:1 e5:1 a5:1.5 g5:.5 | f#5:1 e5:1 d5:2 | b5:1 a5:1 g#5:1 e5:1 | a5:2 f#5:2 |"
           "b4:1 d5:1 g5:1.5 a5:.5 | b5:2 f5:2 | e5:1 g5:1 c6:2 | eb5:1 g5:1 c6:2 | b5:1.5 a5:.5 g5:1 d5:1 | g#5:1 b5:1 e5:2 | a5:1 c6:1 f#5:1 a5:1 | g5:3 r:1", .22, wet=.45)
    p.tune("celesta", "r:2 b5:.5 d6:.5 b5:.5 g5:.5 | r:4 | r:2 e6:.5 d6:.5 b5:.5 g#5:.5 | r:4 | r:2 a5:.5 d6:.5 f#6:.5 a6:.5", .14, 4)
    return p.done()


def club():
    """The dining-car: a waltz, with soup."""
    p = Piece(24, 3, 116, 0, 22)
    cs = p.chords("Ab6|Ab6|F7|F7|Bbm7|Eb7|Ab6|Eb7|Cm7|F7|Bbm7|Db m6|Ab6|F7|Bb7|Eb7|Db6|Dbm6|Ab6|F7|Bbm7|Eb7|Ab6|Eb+".replace("Db m6", "Dbm6"))
    for b, d, root, ks in cs:
        p.play("bass", low(root), b, .9, .42, .3)
        for k in (1, 2):
            p.play("brush", 60, b + k, .3, .12, .1)
            for m in p.near(root, ks, 62):
                p.play("piano", m, b + k, .6, .09, .4)
    p.tune("vibes", "eb5:2 c5:1 | ab5:3 | g5:1 gb5:1 f5:1 | c5:3 | db5:2 f5:1 | bb5:2 g5:1 | c6:3 | r:3 | bb5:2 g5:1 | a5:2 f5:1 | ab5:1 f5:1 db5:1 | e5:3 | eb5:2 c5:1 | a5:2 c6:1 | d6:1 c6:1 ab5:1 | g5:3 |"
           "f5:1 ab5:1 db6:1 | e6:2 db6:1 | c6:2 ab5:1 | a5:2 f5:1 | db6:1 bb5:1 f5:1 | g5:2 bb5:1 | ab5:3 | r:3", .24, wet=.6)
    p.tune("strings", "ab4:6 | a4:6 | bb4:3 | db5:3 | c5:6 | eb5:3 | eb5:3 | f5:3 | e5:3 | eb5:3 | a4:3 | d5:3 | db5:3", .14, wet=.6)
    return p.done()


def rails():
    """The corridor at night: the wheels, and somebody nearly asleep."""
    p = Piece(16, 4, 88, 0, 23)
    cs = p.chords("FM7|FM7|Dm7|Dm7|Bb6|Bbm6|FM7|C9|Am7|D7|Gm7|C7|FM7 Dm7|Gm7 C7|F6|C+")
    pad(p, cs, .1, 60)
    for b, d, root, ks in cs:           # ta-dum, ta-dum over the joints
        for k in range(int(d)):
            p.play("pizz", low(root), b + k, .3, .3, .3), p.play("pizz", low(root) + 7, b + k + .25, .3, .2, .3)
    p.tune("celesta", "c6:2 a5:1 f5:1 | e5:3 r:1 | f5:1 a5:1 d6:2 | c6:3 r:1 | bb5:1 d6:1 f6:2 | db6:2 bb5:1 g5:1 | a5:4 | g5:2 r:2 | c6:1.5 b5:.5 a5:1 e5:1 | f#5:2 a5:2 | bb5:1 a5:1 g5:1 d5:1 | e5:4 | a5:1 c6:1 f5:2 | g5:1 bb5:1 e5:2 | f5:4 | r:4", .22, wet=.7)
    return p.done()


def snow():
    """Nothing moves, out to the edge of the sky."""
    p = Piece(16, 4, 66, 0, 24)
    cs = p.chords("Em|Em|CM7|CM7|Am6|Am6|B7|B7|Em|G6|CM7|F#h|Am6|B7|Em|B+")
    pad(p, cs, .15, 59), pad(p, cs, .06, 76)
    for b, d, root, ks in cs:
        ms = p.near(root, ks, 64)
        for k, i in enumerate((0, 1, 2, 1)):
            p.play("harp", ms[i % len(ms)] + (12 if k == 2 else 0), b + k, 1, .15, .8)
        p.play("bass", low(root), b, 2, .25, .3)
    p.tune("clarinet", "r:2 b4:1 e5:1 | g5:3 f#5:1 | e5:4 | r:2 g5:1 b5:1 | a5:3 f#5:1 | e5:2 c5:2 | d#5:4 | r:4 | r:2 e5:1 g5:1 | b5:3 a5:1 | g5:2 e5:2 | c5:2 e5:2 | f#5:3 e5:1 | d#5:2 f#5:2 | e5:4 | r:4", .17, wet=.8)
    return p.done()


def night():
    """The two rooms that one does not like to be alone in."""
    p = Piece(12, 4, 60, 0, 25)
    cs = p.chords("Cm|Cm|Ab7|Ab7|Dh|Dh|G7|G7|CmM|CmM|Dh|G+")
    pad(p, cs, .16, 53)
    for b, d, root, ks in cs:
        p.play("drum", 0, b, .5, .3, .5), p.play("bass", low(root), b, 3, .3, .4)
    p.tune("vibes", "r:1 g5:1 b5:1 eb6:1 | d6:4 | r:1 gb5:1 c6:1 eb6:1 | d6:4 | r:1 ab5:1 c6:1 f6:1 | eb6:2 d6:2 | r:1 f5:1 b5:1 d6:1 | ab5:4 | r:1 eb5:1 b5:1 g5:1 | c6:4 | r:1 f5:1 ab5:1 c6:1 | b5:4", .2, wet=.9)
    return p.done()


def finale():
    """Everybody in one car, and a tango."""
    p = Piece(16, 4, 108, 0, 26)
    cs = p.chords("Dm|Dm|Gm6|Gm6|A7|A7|Dm|D7|Gm|Gm|Dm|Bb7|Eh|A7|Dm|A7")
    for b, d, root, ks in cs:
        for at, v in ((0, .5), (1.5, .36), (2, .44), (3, .4)):
            p.play("bass", low(root) + (0 if at != 3 else -5 if low(root) > 44 else 7), b + at, .5, v, .3)
        for at in (0, 1.5, 2, 3):
            for m in p.near(root, ks[:3], 60):
                p.play("piano", m, b + at, .35, .12, .35)
        p.play("drum", 0, b, .4, .3, .3)
    p.tune("strings", "a4:1.5 g#4:.5 a4:1 d5:1 | f5:3 e5:1 | d5:1.5 c#5:.5 d5:1 g5:1 | bb5:4 | a5:1.5 g5:.5 e5:1 c#5:1 | bb4:2 e5:2 | d5:4 | f#5:1 a5:1 c6:2 | bb5:1.5 a5:.5 g5:1 d5:1 | g5:3 f5:1 | f5:1.5 e5:.5 d5:1 a4:1 | ab5:4 | g5:1.5 f5:.5 e5:1 d5:1 | c#5:1 e5:1 a5:2 | d5:4 | r:4", .34, wet=.5)
    p.tune("clarinet", "r:3 a5:.5 g#5:.5 | a5:1 r:3 | r:8 | r:8 | r:3 d6:.5 c#6:.5 | d6:1 r:3", .14)
    return p.done()


def title():
    """The Night Mail itself."""
    p = Piece(16, 4, 150, .1, 27)
    cs = p.chords("Em6|Em6|Am6|B7|Em6|C7|F#h|B7|G6|E7|Am7|D7|G6|C7|F#h B7|Em6 B+")
    foxtrot(p, cs, .48, .11, .24, 62, True)
    for b, d, root, ks in cs:
        for k in range(int(d) * 2):
            p.play("brush", 60, b + k * .5 + (.25 if k % 2 else 0), .2, .12, .1)
    p.tune("trumpet", "e5:1.5 d#5:.5 e5:1 g5:1 | b5:3 a#5:1 | a5:1.5 g5:.5 e5:1 c5:1 | b4:2 d#5:2 | e5:1.5 f#5:.5 g5:1 b5:1 | bb5:2 g5:1 e5:1 | c6:1.5 b5:.5 a5:1 f#5:1 | b5:4 |"
           "d6:1.5 b5:.5 g5:1 b5:1 | g#5:2 b5:2 | c6:1.5 a5:.5 e5:1 a5:1 | f#5:2 a5:2 | b5:1 d6:1 g5:1 b5:1 | bb5:2 g5:2 | a5:1 c6:1 d#5:1 f#5:1 | e5:3 r:1", .27)
    p.tune("celesta", "r:2 b5:.5 e6:.5 g6:.5 b6:.5 | r:4 | r:4 | r:2 f#6:.5 d#6:.5 b5:.5 a5:.5", .14, 4)
    return p.done()


def bells():
    """Auld Lang Syne (traditional)."""
    p = Piece(17, 4, 92, 0, 28)
    cs = p.chords("C7|F|C7|F|Bb|F|C7|Dm Gm7|F C7|F|C7|F|Bb|F|C7|Dm Gm7|F")
    pad(p, cs, .11, 58)
    for b, d, root, ks in cs:
        p.play("bass", low(root), b, d * .8, .34, .3)
        ms = p.near(root, ks[:3], 60)
        for k in range(int(d)):
            p.play("harp", ms[k % 3] + 12 * (k % 2), b + k, .8, .12, .5)
    a = "f4:1.5 f4:.5 f4:1 a4:1 | g4:1.5 f4:.5 g4:1 a4:1 | f4:1.5 f4:.5 a4:1 c5:1 | d5:3 d5:1 | c5:1.5 a4:.5 a4:1 f4:1 | g4:1.5 f4:.5 g4:1 a4:1 | f4:1.5 d4:.5 d4:1 c4:1 | f4:3 d5:1 |"
    b = "c5:1.5 a4:.5 a4:1 f4:1 | g4:1.5 f4:.5 g4:1 d5:1 | c5:1.5 a4:.5 a4:1 c5:1 | d5:3 f5:1 | c5:1.5 a4:.5 a4:1 f4:1 | g4:1.5 f4:.5 g4:1 a4:1 | f4:1.5 d4:.5 d4:1 c4:1 | f4:3 r:1"
    p.tune("strings", "r:3 c4:1 |" + a + b, .34, wet=.5, up=12), p.tune("celesta", "r:3 c4:1 |" + a + b, .12, wet=.6, up=24)
    return p.done()


def hunt():
    """Nine miles, downhill."""
    p = Piece(16, 4, 176, 0, 29)
    cs = p.chords("Dm|Dm|Bb7|A7|Dm|Dm|Eh|A7|Gm|Gm|Dm|Dm|Bb7|Bb7|Eh|A7")
    for b, d, root, ks in cs:
        ms = p.near(root, ks[:3], 55)
        for k in range(int(d) * 2):
            p.play("pizz", ms[(0, 2, 1, 2)[k % 4]], b + k * .5, .3, .26, .3)
        p.play("bass", low(root), b, .8, .5, .2), p.play("bass", low(root) + 7, b + 2, .8, .4, .2), p.play("drum", 0, b, .4, .4, .3), p.play("drum", 0, b + 2, .4, .28, .3)
        for k in range(4):
            p.play("brush", 60, b + k + .5, .2, .2, .1)
    p.tune("strings", "d5:1 a4:1 d5:1 f5:1 | a5:3 g#5:1 | bb5:1 ab5:1 f5:1 d5:1 | c#5:2 e5:2 | d5:1 f5:1 a5:1 d6:1 | c6:2 a5:2 | bb5:1 g5:1 e5:1 bb4:1 | a4:4 | g5:1 d5:1 g5:1 bb5:1 | d6:3 c6:1 | a5:1 f5:1 d5:1 f5:1 | a5:4 | ab5:1 bb5:1 ab5:1 f5:1 | d5:2 ab5:2 | g5:1 bb5:1 e5:1 g5:1 | c#5:1 e5:1 a5:2", .3, wet=.4)
    p.tune("trumpet", "r:4 | r:2 a5:.5 a5:.5 a5:1 | r:4 | r:2 e5:.5 e5:.5 a5:1 | r:4 | r:2 a5:.5 a5:.5 a5:1", .15)
    return p.done()


def box():
    """Angus Orr has company: a jig."""
    p = Piece(16, 6, 330, 0, 30)
    cs = p.chords("D|D|G|A7|D|Bm|Em7|A7|D|D|G|G|D|Bm|Em7 A7|D")
    for b, d, root, ks in cs:
        ms = p.near(root, ks[:3], 62)
        for at in range(0, int(d), 3):
            p.play("bass", low(root) + (7 if at else 0), b + at, 1.5, .4, .2)
            p.play("pizz", ms[1], b + at + 1, .5, .15, .3), p.play("pizz", ms[2], b + at + 2, .5, .18, .3)
    p.tune("clarinet", "a5:2 f#5:1 d5:2 f#5:1 | a5:1 b5:1 a5:1 f#5:3 | b5:2 g5:1 d5:2 g5:1 | c#6:1 b5:1 a5:1 e5:3 | f#5:1 e5:1 f#5:1 a5:2 d6:1 | b5:2 f#5:1 d5:3 | e5:1 f#5:1 g5:1 b5:2 g5:1 | a5:3 e5:3 |"
           "d6:2 a5:1 f#5:2 a5:1 | d6:1 c#6:1 d6:1 a5:3 | b5:1 c#6:1 d6:1 g5:2 b5:1 | d6:2 b5:1 g5:3 | a5:1 b5:1 a5:1 f#5:2 d5:1 | b5:2 a5:1 f#5:3 | g5:1 f#5:1 e5:1 c#5:2 e5:1 | d5:5 r:1", .24, legato=.8, wet=.4)
    return p.done()


PIECES = (street, club, rails, snow, night, finale, title, bells, hunt, box)       # as tell.py's MUSIC, from 1


def blob(k):
    a = eight(PIECES[k](), k)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 60) + a.tobytes()


def all_blobs():
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(4) as ex:
        return list(ex.map(blob, range(len(PIECES))))


if __name__ == "__main__":
    import numpy as np
    import wave
    for f, b in zip(PIECES, all_blobs()):
        a = np.frombuffer(b[22:], np.uint8)
        with wave.open("%s/%s.wav" % (sys.argv[1], f.__name__), "wb") as w:
            w.setparams((1, 1, RATE, 0, "NONE", ""))
            w.writeframes(a.tobytes())
        x = a.astype(float) - 128
        print("%-7s %5.1f s, loud %4.1f, at the seam %3d" % (f.__name__, len(a) / RATE, x.std(), abs(int(a[0]) - int(a[-1]))))
