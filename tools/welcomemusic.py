#!/usr/bin/env python3
"""The music of Ninefold's welcome (original; docs/WELCOME.md), played by VECTOR's
studio out of recordings that anybody may use (apps/vector/studio.py says whose):

    VECTOR_SAMPLES=folder tools/welcomemusic.py art/welcome/welcome.mp3

Twenty bars, 57 seconds, and round again without a seam. The logo comes at bar 4
(BLOOM in src/ui/welcome.c).
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../apps/vector"))
from band import player as who  # noqa: E402
from music import arp, bass, chords, near, pad  # noqa: E402
import studio  # noqa: E402
from studio import Song, eq  # noqa: E402


def welcome():
    p = Song(20, 4, 84, 0, 31)
    p.part("piano", who("piano"), -1, -.05, .4, .2, 0, eq(60, 0, ((3500, 1.5, 1),)), None, .008)
    p.part("harp", who("harp"), -5, -.45, .55, .1, 0, eq(120), None, .01)
    p.part("chimes", who("chimes"), -9, .4, .6, .1, 0, eq(250), None, .015)
    p.part("bells", who("glock"), -11, .3, .5, .1, 0, eq(600), None, .008)
    p.part("violins", who("violins"), -2, .4, .5, .2, 0, eq(220, 0, ((2600, 2, 1),)), None, .012, early=.07)
    p.part("violas", who("violas"), -7, .1, .5, .2, 0, eq(150), None, .012, early=.07)
    p.part("cellos", who("cellos"), -4, -.4, .45, .2, 0, eq(65), None, .012, early=.07)
    p.part("horns", who("horns"), -5, -.25, .55, .2, 0, eq(110), None, .012, early=.05)
    p.part("flute", who("flute"), -2, .2, .55, .2, 0, eq(250), None, .012, early=.05)
    p.part("bass", who("bass"), -5, 0, .04, .1, 0, eq(38, 1800), (-5, 2.5, .02, .2), .006)
    p.part("cymbals", who("kit"), -9, .2, .5, .3, 0, eq(300), None, .003)
    p.part("timpani", who("timpani"), -6, 0, .5, .2, 0, eq(45), None, .004)
    cs = chords("G|Em7|C2|D4 D|G|Em7|C2|G|Em7|C2|D4 D|G|Em|C2|G|D|C2|G|Am7|D4 D")
    # somebody is waking up
    arp(p, "harp", cs[:4], .5, 74, .5, (0, 1, 2, 3, 4, 3, 2, 1))
    p.tune("chimes", "d6:4 | b5:4 | g5:2 e6:2 | d6:4", 0, .5)
    p.tune("piano", "r:2 d5:1 g5:1 | r:2 d5:1 b5:1 | r:1 e5:1 g5:1 c6:1 | a5:4", 0, .5, legato=1.4)
    p.tune("cellos", "r:4 | e2:4 | c3:4 | d3:4", 0, .5)
    p.tune("violas", "r:4 | r:4 | e4+g4:4 | g4:2 f#4:2", 0, .5)
    p.tune("violins", "r:4 | r:4 | r:2 g5:2 | a5:1 b5:1 c6:1 d6:1", 0, .65)
    p.play("cymbals", "rise", 12.4, 0, .6), p.play("timpani", 38, 15, 1, .4), p.play("timpani", 38, 15.5, .5, .6)
    # and is pleased to see you
    one = "d5:1.5 b4:.5 g4:1 d5:1 | e5:1.5 d5:.5 b4:2 | c5:1 e5:1 g5:1 e5:1 | d5:3 b4:.5 d5:.5 | "
    one += "g5:1.5 f#5:.5 e5:1 d5:1 | e5:1 g5:1 b5:2 | a5:1 g5:.5 e5:.5 d5:1 f#5:1 | g5:4"
    p.play("timpani", 43, 16, 2, .8), p.play("cymbals", "wash", 16, 0, .6), p.play("cymbals", "wash", 32, 0, .3)
    p.tune("violins", one, 4, .8, 12), p.tune("violas", one, 4, .55)
    p.tune("horns", "b3+d4:4 | b3+g4:4 | c4+e4:4 | b3+d4:4 | b3+g4:4 | e4+g4:4 | d4+a4:4 | d4+g4:4", 4, .6)
    p.tune("bells", "d6:4 | r:4 | g6:4 | r:4 | g6:4 | r:4 | r:2 a6:2 | g6:4", 4, .45)
    # then sits down for a while
    p.tune("flute", "b5:2 g5:1 e5:1 | g5:2 e5:2 | d5:1.5 e5:.5 g5:1 b5:1 | a5:4 | e5:1 g5:1 c6:1.5 b5:.5 | b5:1 d5:1 g5:2 | a5:2 e5:1 a5:1 | a5:3 r:1", 12, .65, scoop=.15)
    pad(p, "violas", cs[12:], .4, 62), arp(p, "harp", cs[4:], .45, 74, .5, (0, 1, 2, 3, 4, 3, 2, 1))
    bass(p, "bass", cs[4:], ((0, 1.8, 0), (2, 1.4, 2), (3.5, .4, 4)), .6)
    for b, d, root, ks in cs[4:]:
        lo, ns = 40 + (root - 40) % 12, near(root, ks[:3], 60)
        for q, m in ((0, lo), (.5, lo + 7), (1, ns[0]), (1.5, ns[1]), (2, ns[2]), (2.5, ns[1]), (3, ns[0]), (3.5, ns[1])):
            if q < d:
                p.play("piano", m, b + q, 1.6, .4 if q else .52)
        p.play("cellos", 36 + root if root > 1 else 48 + root, b, d, .55)
    return p.mix(big=3., glue=(-2, 1.8), loud=-16.5)


if __name__ == "__main__":
    a = sum(welcome())
    print("%.3f seconds" % (len(a) / studio.RATE))
    studio.save(a, sys.argv[1], 7)
