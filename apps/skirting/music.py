"""The music of Skirting Board Grand Prix (original): six quick tunes for a
small band, played by Death Keeps Time's instruments, and an engine.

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


def line(p, cs, vol, m=36):                     # a bass that bounces: root, fifth, root, something on the way
    for b, d, root, ks in cs:
        base = m + (root - 4) % 12 + 4
        for k in range(int(d * 2)):
            p.play("bass", base + (0, 12, 7, 12)[k % 4], b + k * .5, .4, vol, .1)


def chops(p, cs, vol, kind="piano", low=60, off=.5):
    for b, d, root, ks in cs:
        for k in range(int(d)):
            for n in p.near(root, ks[:4], low):
                p.play(kind, n, b + k + off, .22, vol, .15)


def kit(p, beats, vol=1.0):
    for b in range(beats):
        p.play("drum", 24, b, .2, (.34 if b % 2 == 0 else .2) * vol, .1), p.play("brush", 30, b + .5, .1, .2 * vol, .2)
        if b % 2:
            p.play("brush", 20, b, .16, .34 * vol, .2)


def title():                                    # flags out, engines on
    p = Piece(16, 4, 168, 0, 41)
    cs = p.chords("G6|G6|C6|D7|G6|Em7|A7|D7|G6|G7|C6|Cm6|G6|E7|A7 D7|G6")
    line(p, cs, .42), chops(p, cs, .1), kit(p, 64)
    p.tune("trumpet", "g5:.5 g5:.5 g5:1 d5:1 b4:1 | d5:.5 e5:.5 g5:1 b5:2 | c6:.5 b5:.5 a5:1 g5:1 e5:1 | f#5:1 a5:1 d5:2 | g5:.5 g5:.5 g5:1 d5:1 b4:1 | e5:1 g5:1 b5:2 | a5:.5 b5:.5 c#6:1 a5:1 g5:1 | f#5:3 r:1 |"
           "b5:.5 b5:.5 b5:1 g5:1 d5:1 | f5:1 d5:1 b5:2 | c6:1 g5:1 e5:1 g5:1 | eb5:1 g5:1 c6:2 | b5:1 g5:.5 a5:.5 b5:1 d6:1 | g#5:1 b5:1 e5:2 | c#6:1 a5:1 c6:1 f#5:1 | g5:3 r:1", .25)
    return p.done()


def kitchen():                                  # before anybody else is up
    p = Piece(16, 4, 172, .1, 42)
    cs = p.chords("F6|D7|Gm7|C7|F6|D7|Gm7 C7|F6|Bb6|Bbm6|F6|D7|Gm7|C7|F6 D7|Gm7 C7")
    line(p, cs, .4), chops(p, cs, .1), kit(p, 64, .8)
    p.tune("clarinet", "c5:.5 f5:.5 a5:1 c6:1 a5:1 | f#5:1 a5:1 d5:2 | bb5:.5 a5:.5 g5:1 d5:1 g5:1 | e5:1 g5:1 c5:2 | a5:.5 g5:.5 f5:1 a5:1 c6:1 | d6:1 c6:1 a5:2 | bb5:1 g5:1 e5:1 g5:1 | f5:3 r:1 |"
           "d6:1 bb5:1 f5:1 bb5:1 | db6:1 bb5:1 g5:2 | c6:1 a5:1 f5:1 a5:1 | c6:1 a5:1 f#5:2 | g5:.5 a5:.5 bb5:1 d6:1 bb5:1 | g5:1 e5:1 c5:2 | f5:1 a5:1 f#5:1 a5:1 | g5:1 bb5:1 e5:2", .26)
    return p.done()


def desk():                                     # very neat, and in a hurry
    p = Piece(16, 4, 160, 0, 43)
    cs = p.chords("Dm|Dm|A7|A7|Dm|D7|Gm|Gm|C7|C7|F6|F6|Bb6|Gm6|A7|A7")
    for b, d, root, ks in cs:
        ms = p.near(root, ks[:3], 57)
        for k in range(int(d * 4)):
            p.play("pizz", ms[(0, 1, 2, 1)[k % 4]] + (12 if k % 8 == 6 else 0), b + k * .25, .2, .2 if k % 4 else .3, .2)
    line(p, cs, .4), kit(p, 64, .7)
    p.tune("vibes", "d5:.5 e5:.5 f5:1 a5:1 f5:1 | d5:.5 e5:.5 f5:1 d6:2 | c#6:.5 b5:.5 a5:1 g5:1 e5:1 | c#5:1 e5:1 a5:2 | f5:.5 g5:.5 a5:1 d6:1 a5:1 | c6:1 a5:1 f#5:2 | bb5:.5 a5:.5 g5:1 d5:1 g5:1 | bb5:3 r:1 |"
           "e5:.5 g5:.5 c6:1 bb5:1 g5:1 | e5:1 g5:1 c5:2 | a5:.5 g5:.5 f5:1 c5:1 f5:1 | a5:1 c6:1 f5:2 | d6:1 bb5:1 f5:1 bb5:1 | e5:1 g5:1 bb5:2 | a5:1 g5:.5 f5:.5 e5:1 c#5:1 | a4:1 c#5:1 e5:2", .3)
    return p.done()


def bedroom():                                  # it ought to be asleep
    p = Piece(16, 4, 176, 0, 44)
    cs = p.chords("C6|C6|F6|G7|C6|Am7|D7|G7|E7|E7|Am6|Am6|D7|D7|G7|G7")
    line(p, cs, .4), chops(p, cs, .12, "pizz", 62), kit(p, 64, .8)
    p.tune("celesta", "g5:.5 g5:.5 e5:1 c5:1 e5:1 | g5:.5 a5:.5 g5:1 e5:2 | a5:.5 a5:.5 f5:1 c5:1 f5:1 | b5:1 g5:1 d5:2 | c6:.5 b5:.5 a5:1 g5:1 e5:1 | a5:1 c6:1 e5:2 | f#5:.5 g5:.5 a5:1 c6:1 a5:1 | g5:3 r:1 |"
           "g#5:.5 a5:.5 b5:1 e5:1 b5:1 | d6:1 b5:1 g#5:2 | c6:.5 b5:.5 a5:1 e5:1 a5:1 | c6:1 e6:1 a5:2 | f#5:.5 e5:.5 d5:1 f#5:1 a5:1 | c6:1 a5:1 f#5:2 | b5:1 g5:1 f5:1 d5:1 | g5:1 a5:1 b5:2", .34, up=0)
    return p.done()


def garden():                                   # down to the compost and back before the rain
    p = Piece(16, 4, 184, .08, 45)
    cs = p.chords("A7|D6|E7|A6|A7|D6|E7|A6|F#7|F#7|B7|B7|D6|Dm6|A6 F#7|B7 E7")
    foxtrot(p, cs, .46, .12, .2, 62), kit(p, 64, .6)
    p.tune("clarinet", "a5:.5 g5:.5 e5:1 c#5:1 e5:1 | f#5:1 a5:1 d5:2 | g#5:.5 f#5:.5 e5:1 b4:1 d5:1 | c#5:1 e5:1 a5:2 | c#6:.5 b5:.5 a5:1 g5:1 e5:1 | f#5:1 a5:1 d6:2 | b5:1 g#5:1 e5:1 g#5:1 | a5:3 r:1 |"
           "a#5:.5 b5:.5 c#6:1 a#5:1 f#5:1 | e5:1 f#5:1 a#5:2 | b5:.5 c#6:.5 d#6:1 b5:1 a5:1 | f#5:1 a5:1 b5:2 | d6:1 a5:1 f#5:1 a5:1 | d6:1 b5:1 f5:2 | e5:1 a5:1 c#6:1 a#5:1 | b5:1 d#5:1 g#5:2", .27)
    return p.done()


def podium():                                   # everybody who came third is very happy
    p = Piece(8, 4, 116, 0, 46)
    cs = p.chords("C6|F6|C6|G7|C6 C7|F6 Fm6|C6 G7|C6")
    pad(p, cs, .1, 60), line(p, cs, .4), kit(p, 32, .7)
    p.tune("trumpet", "g4:.5 g4:.5 c5:1 e5:1 g5:1 | a5:1.5 g5:.5 f5:2 | e5:.5 f5:.5 g5:1 e5:1 c5:1 | d5:3 r:1 | g5:.5 g5:.5 c6:1 bb5:1 g5:1 | a5:1 f5:1 g#5:2 | g5:1 e5:1 d5:1 b4:1 | c5:3 r:1", .28)
    p.tune("strings", "e5:4 | c5:4 | g4:4 | f5:4 | e5:2 e5:2 | c5:2 c5:2 | e5:2 f5:2 | e5:4", .14)
    return p.done()


PIECES = (title, kitchen, desk, bedroom, garden, podium)          # game.h's MU_..., from 1


def motor():                                    # one turn of a small engine, over and over: 128 Hz when played as it is
    n = int(RATE / 128 * 2)
    t = np.arange(n) / n
    x = sum(a * np.sin(2 * np.pi * k * t + f) for k, a, f in ((1, .5, 0), (2, 1, .4), (3, .3, 1), (4, .62, 2), (6, .4, .7), (8, .3, 1.9), (10, .16, .2), (13, .1, 3)))
    x = np.tanh(1.6 * x)
    a = (128 + 88 * x / np.abs(x).max()).astype(np.uint8)
    a = np.tile(a, 8)
    return struct.pack(">IIIIIBB", 0, len(a), RATE << 16, 0, len(a), 0, 47) + a.tobytes()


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
