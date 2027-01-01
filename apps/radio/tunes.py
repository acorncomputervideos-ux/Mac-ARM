"""The records, the jingles and what plays under the talking on Ninefold Radio
(original tunes; docs/RADIO.md). They are played in VECTOR's studio, out of
recordings that anybody may use (apps/vector/studio.py says whose):

    VECTOR_SAMPLES=folder python3 apps/radio/tunes.py OUT [NAME...]
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../vector"))
from band import player as who  # noqa: E402
from music import arp, bass, chords, congas, crash, fill, groove, near, pad, power, rhythm, rise, shuffle, small, stab, strum, third  # noqa: E402
import studio  # noqa: E402
from studio import RATE, Song, eq  # noqa: E402

LOW = eq(38, 3200, ((95, 2, .7), (300, -3, .8), (900, 2, .8)))


def sits(p, *what):                             # (its name, its player, how loud, where, how far back)
    for name, player, db, pan, hall, lo in what:
        p.part(name, who(player), db, pan, hall, .2, 0, eq(lo), None, .008, early=.05 if player in ("violins", "violas", "cellos", "horns", "flute", "violin") else 0)


def walk(p, name, cs, vel=.75, low=28):         # four to the bar, and always on the way to somewhere
    for i, (b, d, root, ks) in enumerate(cs):
        lo, to = low + (root - low) % 12, low + (cs[(i + 1) % len(cs)][2] - low) % 12
        up = (lo, lo + ks[1], lo + 7, to + (1 if i % 2 else -1)) if d == 4 else (lo, to + (1 if i % 2 else -1))
        for k, m in enumerate(up):
            p.play(name, m, b + k, .92, vel * (1 if k % 2 == 0 else .9))


def kettle():                                   # the sun is on the worktop
    p = Song(40, 4, 124, 0, 41)
    small(p, -7)
    p.part("bass", who("bass"), -1, 0, .02, .08, 0, LOW, (-6, 3, .01, .14), .005)
    sits(p, ("spanish", "spanish", -4, -.5, .15, 150), ("flute", "flute", -1, .15, .35, 250), ("vibes", "vibes", -6, .45, .3, 200), ("piano", "piano", -8, -.2, .25, 130),
         ("violins", "violins", -9, .35, .45, 230), ("clarinet", "clarinet", -3, -.15, .3, 170), ("bells", "glock", -13, .3, .4, 600))
    a, b = "FM7|FM7|G7|G7|Gm7|C7|FM7|Gm7 C7", "AbM7|AbM7|Bbm7|Bbm7|GM7|GM7|Gm7|C7"
    cs = chords("|".join((a, a, b, a, a)))
    bass(p, "bass", cs, ((0, 1.3, 0), (1.5, .45, 2), (2, 1.3, 2), (3.5, .45, 4)), .75)
    strum(p, "spanish", cs, "d..u..d...u..u..", .62, 45, 4, .012)
    shuffle(p, range(40), .6), congas(p, range(4, 40), .5), p.pattern("hands", "bongo", range(16, 40), "..o.x..o..x.o...", .4)
    one = "c6:1.5 a5:.5 g5:1 e5:1 | a5:3 r:1 | b5:1.5 g5:.5 f5:1 d5:1 | g5:3 r:1 | bb5:1.5 a5:.5 g5:.5 f5:1 d5:.5 | e5:1 g5:.5 bb5:1 d6:1.5 | "
    p.tune("flute", one + "c6:1 a5:3 | r:4", 0, .7, scoop=.25, shake=.08), p.tune("vibes", "r:4 | r:2 c6:.5 e6:.5 c6:1 | r:4 | r:2 b5:.5 d6:.5 b5:1 | r:4 | r:4 | r:2 e5:.5 a5:.5 c6:1 | r:1 d5:.5 f5:.5 bb5:1 e5:1", 0, .55)
    p.tune("flute", one + "f5:4 | r:4", 8, .75, scoop=.25, shake=.08), p.tune("clarinet", third(one + "f5:4 | r:4", "F G A B C D E"), 8, .55)
    p.tune("clarinet", "c5:1.5 eb5:.5 g5:1 c6:1 | bb5:3 ab5:1 | db5:1.5 f5:.5 ab5:1 db6:1 | c6:3 bb5:1 | b4:1.5 d5:.5 f#5:1 b5:1 | a5:3 g5:1 | bb5:1 a5:.5 g5:1 f5:.5 d5:1 | e5:1.5 g5:.5 bb5:2", 16, .75, scoop=.3), pad(p, "violins", cs[18:27], .5, 70)
    arp(p, "piano", cs[18:27], .45, 74, .5, (0, 2, 1, 3, 4, 3, 1, 2), .8)
    p.tune("piano", "r:.5 a5:.5 c6:.5 e6:.5 d6:.5 c6:.5 a5:1 | g5:.5 a5:.5 c6:1 r:2 | r:.5 b5:.5 d6:.5 f6:.5 e6:.5 d6:.5 b5:1 | a5:.5 b5:.5 d6:1 r:2 | bb5:.5 c6:.5 d6:.5 f6:1 d6:.5 bb5:1 | e6:1 d6:.5 bb5:.5 g5:1 e5:1 | a5:1.5 c6:.5 e6:2 | r:4", 24, .7), stab(p, "vibes", cs[27:36], (0, 1.5), .5, 64, .8)
    p.tune("flute", one + "c6:1 f6:3 | r:4", 32, .85, scoop=.25, shake=.1), p.tune("clarinet", third(one + "c6:1 f6:3 | r:4", "F G A B C D E"), 32, .65), pad(p, "violins", cs[36:], .5, 69), p.tune("bells", one + "c6:1 f6:3 | r:4", 32, .5)
    return p.mix(big=1.6)


def lastbus():                                  # it is raining, and it goes round by Lochgelly
    p = Song(32, 4, 92, .14, 42)
    rhythm(p, -3), small(p, -8)
    p.part("bass", who("bass"), 0, 0, .02, .08, 0, LOW, (-6, 3, .01, .14), .005, .15, .5)
    sits(p, ("piano", "piano", -4, -.3, .25, 110), ("guitar", "clean", -7, .55, .15, 200), ("trumpet", "trumpet", 0, -.05, .35, 240), ("sax", "sax", 0, .1, .3, 120), ("violins", "violins", -6, .35, .5, 230),
         ("violas", "violas", -9, -.35, .5, 170), ("horns", "horns", -7, -.25, .45, 120), ("trumpets", "trumpets", -7, .35, .25, 230), ("bones", "trombones", -7, -.3, .25, 110))
    a, b = "Cm7|Cm7|Fm7|Bb7|EbM7|AbM7|Fm7|G7", "AbM7|Bb7|Gm7|Cm7|AbM7|Bb7|EbM7|G7"
    cs = chords("|".join((a, a, b, a)))
    bass(p, "bass", cs, ((0, .9, 0), (1.5, .4, 0), (2, .7, 2), (3, .4, 1), (3.5, .4, 4)), .85)
    groove(p, range(2, 32), "X.....x.x..x....", "....X..o.o..X...", "x.o.x.o.x.o.x.o.", hv=.5), shuffle(p, range(32), .5)
    for b_, how in ((1, 3), (15, 0), (23, 1)):
        fill(p, b_, how, .8)
    crash(p, 2, 16, 24, v=.5)
    stab(p, "piano", cs, (0, 1.5), .55, 62, .9), stab(p, "guitar", cs[8:], (1, 3), .6, 67, .15), pad(p, "violins", cs[8:], .5, 72), pad(p, "violas", cs[8:], .5, 62)
    one = "r:1 g5:.5 c6:1 bb5:.5 g5:1 | f5:.5 eb5:.5 c5:3 | r:1 ab5:.5 c6:1 bb5:.5 ab5:1 | g5:.5 f5:.5 d5:3 | r:1 g5:.5 bb5:1 eb6:.5 d6:1 | c6:1.5 bb5:.5 g5:2 | ab5:1 g5:.5 f5:1 eb5:.5 c5:1 | "
    p.tune("sax", one + "b4:1 d5:1 g5:2", 0, .8, -12, scoop=.6, shake=.2), p.tune("sax", one + "d5:1 b4:1 c5:2", 8, .85, -12, scoop=.6, shake=.2)
    p.tune("trumpet", "c5:.5 eb5:.5 >g5:2 ab5:1 | f5:1.5 d5:.5 bb4:2 | bb4:.5 d5:.5 >f5:2 g5:1 | eb5:3 r:1 | c5:.5 eb5:.5 >ab5:2 bb5:1 | >d6:1.5 c6:.5 bb5:2 | g5:1.5 f5:.5 eb5:1 bb5:1 | b5:1.5 g5:.5 d5:2", 16, .85, scoop=.3, shake=.15), pad(p, "horns", cs[16:24], .5, 55)
    p.tune("sax", one + "b4:1 d5:1 c5:2", 24, .95, -12, scoop=.6, shake=.2), p.tune("trumpet", "r:4 | r:1 g5:.5 c6:.5 bb5:2 | r:4 | r:1 f5:.5 bb5:.5 ab5:2 | r:4 | r:1 eb5:.5 ab5:.5 c6:2 | r:4 | g5:1 b5:1 c6:2", 24, .7, scoop=.3)
    stab(p, "trumpets", cs[24:], (2.5, 3.5), .75, 70, .2), stab(p, "bones", cs[24:], (2.5, 3.5), .75, 57, .2)
    return p.mix()


def mindcat():                                  # a piano, a double bass, and something asleep on the piano
    p = Song(40, 4, 138, .33, 43)
    p.part("bass", who("bass"), 1, .1, .06, .2, 0, eq(40, 1800, ((110, 3, .7),)), (-6, 3, .01, .14), .008)
    p.part("ride", who("kit"), -15, .3, .1, .3, 0, eq(500, 9000), None, .006), p.part("snare", who("kit"), -14, -.1, .1, .4, 0, eq(160), None, .008), p.part("toms", who("kit"), -8, -.1, .1, .4, 0, eq(65), None, .006), p.part("cymbals", who("kit"), -13, -.2, .2, .2, 0, eq(350), None, .004)
    sits(p, ("piano", "piano", 1, -.1, .2, 70), ("left", "piano", -5, -.25, .2, 90), ("vibes", "vibes", -3, .4, .3, 180), ("clarinet", "clarinet", -4, .15, .3, 170))
    a, b = "Bb7|Eb7|Bb7|Bb7|Eb7|Eb7|Bb7|G7|Cm7|F7|Bb7 G7|Cm7 F7", "Eb7|Eb7|Bb7|F7"
    cs = chords("|".join((a, a, b, a)))
    walk(p, "bass", cs, .8)
    for bar in range(40):
        for q, v in ((0, .5), (1, .65), (1.66, .35), (2, .5), (3, .65), (3.66, .35)):
            p.play("ride", "ride", bar * 4 + q, 0, v)
        p.play("snare", "tap", bar * 4 + 2.66, 0, .45 if bar % 2 else .25)
    for bar in (11, 23, 27):
        fill(p, bar, 3, .6)
    stab(p, "left", [(b_, d, r, k) for b_, d, r, k in cs], (.66, 2.66), .55, 58, .25)
    one = "r:1 d5:.66 f5:.34 ab5:1 g5:.66 f5:.34 | db5:.66 d5:.34 bb4:1 r:2 | r:1 d5:.66 f5:.34 ab5:1 bb5:1 | f5:.66 ab5:.34 f5:1 r:2 | r:1 g5:.66 bb5:.34 db6:1 c6:.66 bb5:.34 | g5:.66 gb5:.34 eb5:1 r:2 | r:1 d5:.66 f5:.34 ab5:1 g5:.66 f5:.34 | b4:1 d5:1 f5:1 ab5:1 | g5:1.66 f5:.34 eb5:1 c5:1 | a4:1 c5:1 eb5:.66 f5:.34 gb5:1 | "
    p.tune("piano", one + "f5:1 d5:1 b4:1 d5:1 | c5:1 eb5:1 a5:2", 0, .75, legato=.85), p.tune("vibes", "r:4 | r:2 f5:.66 g5:.34 bb5:1 | r:4 | r:2 bb5:.66 ab5:.34 f5:1 | r:4 | r:2 eb5:.66 gb5:.34 bb5:1 | r:4 | r:4 | r:4 | r:4 | r:4 | r:4", 0, .6)
    p.tune("clarinet", one + "f5:1 d5:1 b4:1 d5:1 | c5:1 a4:1 bb4:2", 12, .8, scoop=.5, shake=.1), p.tune("vibes", "bb5:1 r:3 | r:1 db6:.66 bb5:.34 g5:1 r:1 | r:4 | r:1 bb5:.66 f5:.34 d5:1 r:1 | r:4 | r:1 bb5:.66 a5:.34 bb5:1 r:1 | r:4 | r:4 | r:4 | r:4 | r:4 | r:4", 12, .55)
    p.tune("piano", "g5+bb5:.66 r:1.34 g5+bb5:.66 r:1.34 | db6:.66 bb5:.34 g5:.66 eb5:.34 db5:1 r:1 | f5+ab5:.66 r:1.34 f5+ab5:.66 r:1.34 | a4:1 c5:1 eb5:1 a5:1", 24, .8, legato=.9)
    p.tune("piano", one + "f5:1 d5:1 g5:1 b5:1 | c6:1 a5:1 bb5:2", 28, .9, legato=.85), p.tune("piano", one + "f5:1 d5:1 g5:1 b5:1 | c6:1 a5:1 bb5:2", 28, .55, 12, .85), p.tune("clarinet", third(one + "f5:1 d5:1 g5:1 b5:1 | c6:1 a5:1 bb5:2", "Bb C D Eb F G Ab"), 28, .6, scoop=.4)
    return p.mix(big=1.2, loud=-15)


def tiles():                                    # it is 1984 and somebody has just bought a machine with a fan in it
    p = Song(40, 4, 118, 0, 44)
    rhythm(p, 1), small(p, -9)
    p.part("deep", who("deep"), -1, 0, .01, 0, 0, eq(38, 2600), None, .002, .3, .5), p.part("zip", who("zip"), -7, .45, .25, .1, 0, eq(260, 9000), None, .004, .25, 0, .35)
    p.part("wall", who("wall"), -9, 0, .4, 0, 0, eq(220, 6500), None, .003, .4), p.part("lead", who("lead"), 0, 0, .25, .08, 0, eq(260, 9500, ((1200, 1.5, 1),)), None, .004, .1, 0, .25)
    sits(p, ("glass", "glass", -7, -.4, .45, 300), ("bells", "glock", -10, .3, .4, 500), ("violins", "violins", -8, .3, .5, 230))
    a, b = "Am|F|C|G", "F|G|Em|Am|F|G|C|E"
    cs = chords("|".join((a, a, a, a, b, a, a, a, a)))
    for b_, d, r, _ in cs:
        for k in range(8):
            p.play("deep", 33 + (r - 33) % 12 + (12 if k % 2 else 0), b_ + k * .5, .4, .8)
    arp(p, "zip", cs, .55, 72, .25, (0, 2, 1, 3, 2, 4, 3, 5)), pad(p, "wall", cs[4:], .55, 64)
    groove(p, range(4, 40), "X...x...X...x.x.", "....X.......X..o", "..x...x...x...x.", hv=.55), p.pattern("clap", "clap", range(8, 40), "....X.......X...", .9), shuffle(p, range(40), .45)
    for bar, how in ((7, 2), (15, 0), (23, 1), (31, 0), (39, 0)):
        fill(p, bar, how)
    crash(p, 4, 8, 16, 24, 32, v=.6), rise(p, 8), rise(p, 24), rise(p, 32)
    one = "e5:1.5 c5:.5 a4:1 e5:1 | f5:1.5 e5:.5 c5:2 | g5:1.5 e5:.5 c5:1 g5:1 | >b5:1.5 a5:.5 g5:2 | "
    two = "a5:1.5 g5:.5 e5:1 c5:1 | a5:1 c6:1 a5:1 f5:1 | g5:1.5 e5:.5 >c6:2 | b5:1 d6:1 b5:1 g5:1"
    p.tune("glass", "a5:.5 e5:.5 c5:.5 e5:.5 r:2 | a5:.5 f5:.5 c5:.5 f5:.5 r:2 | g5:.5 e5:.5 c5:.5 e5:.5 r:2 | b5:.5 g5:.5 d5:.5 g5:.5 r:2 | " * 1 + "r:4", 0, .6)
    p.tune("lead", one + two, 8, .85, scoop=.5, shake=.15, legato=.9), p.tune("glass", "c6:4 | c6:2 a5:2 | g5:4 | d6:4", 12, .5)
    p.tune("lead", "c6:1.5 a5:.5 f5:1 a5:1 | d6:1.5 b5:.5 g5:1 b5:1 | b5:1 g5:.5 e5:1 g5:1.5 | c6:1.5 b5:.5 a5:2 | c6:1.5 a5:.5 f5:1 a5:1 | d6:1 e6:.5 d6:1 b5:1.5 | >e6:1.5 d6:.5 c6:1 g5:1 | g#5:1 b5:1 e6:2", 16, .9, scoop=.5, shake=.18), pad(p, "violins", cs[16:24], .55, 74)
    p.tune("bells", "e6:.5 a5:.5 c6:.5 e6:.5 a6:1 r:1 | f6:.5 c6:.5 a5:.5 c6:.5 f6:1 r:1 | e6:.5 c6:.5 g5:.5 c6:.5 e6:1 r:1 | d6:.5 b5:.5 g5:.5 b5:.5 d6:1 r:1", 24, .6)
    p.tune("lead", one + two, 32, .95, scoop=.5, shake=.18, legato=.9), p.tune("lead", third(one + two, "A B C D E F G", 2), 32, .55, legato=.9), p.tune("violins", "c6:4 | c6:4 | e6:4 | d6:4 | c6:4 | a5:2 c6:2 | e6:4 | g6:4", 32, .6)
    return p.mix()


def seven():                                    # seven to the bar, and they will not apologise for it
    p = Song(36, 7, 152 * 1.0, 0, 45)
    rhythm(p, 1)
    p.part("bass", who("pick"), 1, 0, .01, .1, 0, eq(40, 5500, ((90, 2, .7), (1400, 4, .8))), (-6, 3, .01, .12), .003, .2, .8)
    p.part("loudL", who("loud"), -2, -.8, .08, .15, 0, eq(110, 7000, ((400, -3, 1),))), p.part("loudR", who("loud"), -2, .8, .08, .15, 0, eq(110, 7000, ((400, -3, 1),)))
    p.part("lead", who("lead"), 1, 0, .25, .08, 0, eq(260, 9000, ((1200, 1.5, 1),)), None, .004, .1, 0, .2), p.part("wall", who("wall"), -10, 0, .4, 0, 0, eq(220, 6500), None, .003, .3), p.part("zip", who("zip"), -6, .4, .25, .1, 0, eq(260, 9000), None, .004, .2, 0, .3)
    a, b = "E5|E5|G5|A5|E5|E5|C5|D5", "CM7|D|Em|Em|CM7|D|G|B7"
    # the riff is four and three
    riff = ((0, .45, 0), (.5, .45, 0), (1.5, .45, 1), (2, .9, 2), (3, .45, 1), (4, .45, 0), (4.5, .45, 0), (5.5, .45, 2), (6, .45, 1), (6.5, .45, 4))
    cs = chords("|".join((a[:11], a, b, a, b)), 7)
    bass(p, "bass", cs, riff, .85)
    ks, ss, hh = "X...x...x...X...x...x.x...x.", "....X.......X.......X...X...", "x.x.x.x.x.x.x.x.x.x.x.x.x.x."
    for bar in range(4, 36):
        for i in range(28):
            for s, name, what, v in ((ks, "kick", "kick", 1), (ks, "thud", "big", .8), (ss, "snare", "snare", 1), (ss, "crack", "crack", 1), (hh, "hats", "hat", .5)):
                if s[i] in "Xx":
                    p.play(name, what, bar * 7 + i / 4, .1, v * (1 if s[i] == "X" else .75))
    for bar, how in ((3, 2), (11, 0), (19, 1), (27, 0), (35, 2)):
        fill(p, bar, how)
    crash(p, 4, 8, 12, 20, 28, v=.7)
    power(p, "loud", cs[4:12], ((0, 1.3), (1.5, .4), (2, .9), (4, 1.3), (5.5, 1.4)), .8), power(p, "loud", cs[12:20], ((0, 3.8), (4, 2.8)), .75), power(p, "loud", cs[20:28], ((0, 1.3), (1.5, .4), (2, .9), (4, 1.3), (5.5, 1.4)), .85), power(p, "loud", cs[28:], ((0, 3.8), (4, 2.8)), .85)
    for b_, d, r, kk in cs[:12] + cs[20:28]:
        for k, j in enumerate((0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 4, 3, 2, 1)):
            ns = near(r, (0, 7, 14, 4 if len(kk) > 2 else 7), 69) + [near(r, (0,), 81)[0]]
            p.play("zip", ns[j % len(ns)], b_ + k * .5, .4, .6)
    pad(p, "wall", cs[12:20], .6, 64), pad(p, "wall", cs[28:], .65, 64)
    p.tune("lead", "b5:2 a5:1 g5:1 e5:3 | r:4 g5:1 a5:1 b5:1 | d6:2 b5:1 g5:1 d5:3 | e5:2 a5:2 c6:1 b5:1 a5:1 | b5:2 a5:1 g5:1 e5:3 | r:4 b5:1 d6:1 e6:1 | g6:2 e6:1 c6:1 g5:3 | a5:1 d6:1 f#6:1 a6:4", 4, .85, scoop=.5, shake=.2)
    p.tune("lead", "e6:3 d6:1 b5:3 | a5:2 f#5:2 a5:1 d6:2 | b5:4 g5:3 | e5:2 g5:2 b5:3 | e6:3 d6:1 b5:3 | f#6:2 e6:2 d6:1 a5:2 | b5:4 d6:3 | d#6:2 b5:2 f#5:3", 12, .9, scoop=.5, shake=.2)
    p.tune("lead", "e6:.5 b5:.5 g5:.5 b5:.5 e6:.5 b5:.5 g5:.5 b5:.5 e6:.5 g6:.5 f#6:.5 e6:.5 d6:.5 b5:.5 | a5:.5 b5:.5 d6:.5 e6:2.5 r:3 | d6:.5 b5:.5 g5:.5 b5:.5 d6:.5 b5:.5 g5:.5 b5:.5 d6:.5 g6:.5 e6:.5 d6:.5 b5:.5 g5:.5 | a5:1 c6:1 e6:2 a6:3 | g6:.5 e6:.5 b5:.5 e6:.5 g6:.5 e6:.5 b5:.5 e6:.5 a6:.5 g6:.5 e6:.5 d6:.5 b5:.5 a5:.5 | b5:.5 d6:.5 e6:3 r:3 | c6:1 e6:1 g6:2 e6:3 | f#6:1 a6:1 d6:2 f#6:3", 20, .9, scoop=.3, shake=.25)
    p.tune("lead", "e6:3 d6:1 b5:3 | a5:2 f#5:2 a5:1 d6:2 | b5:4 g5:3 | e5:2 g5:2 b5:3 | e6:3 g6:1 b6:3 | a6:2 f#6:2 d6:1 a5:2 | b5:2 d6:2 g6:3 | f#6:2 d#6:2 b5:3", 28, .95, scoop=.5, shake=.22), p.tune("lead", third("e6:3 d6:1 b5:3 | a5:2 f#5:2 a5:1 d6:2 | b5:4 g5:3 | e5:2 g5:2 b5:3 | e6:3 g6:1 b6:3 | a6:2 f#6:2 d6:1 a5:2 | b5:2 d6:2 g6:3 | f#6:2 d#6:2 b5:3", "G A B C D E F#"), 28, .5)
    return p.mix(loud=-14)


def slowboat():                                 # Dame Cordelia has asked for the lights to be lowered
    p = Song(36, 3, 88, 0, 46)
    sits(p, ("harp", "harp", -4, -.45, .5, 110), ("violin", "violin", 0, .1, .4, 230), ("violins", "violins", -3, .4, .5, 220), ("violas", "violas", -6, .1, .5, 150), ("cellos", "cellos", -3, -.4, .45, 65), ("horns", "horns", -7, -.25, .5, 110), ("flute", "flute", -3, .25, .5, 250),
         ("oboe", "oboe", -3, -.1, .45, 220), ("bells", "glock", -12, .3, .5, 600), ("plucks", "cellopluck", -6, -.3, .3, 60))
    a, b = "D|D|Em7|A7|D|Bm7|Em7|A7", "G|A7|F#m7|Bm7|G|Em7|A4|A7"
    cs = chords("|".join(("D|A7|D|A7", a, a, b, a)), 3)
    for i, (b_, d, r, ks) in enumerate(cs):
        p.play("plucks", 38 + (r - 38) % 12, b_, 1, .7)
        for k in (1, 2):
            for m in near(r, ks[:3], 62):
                p.play("harp", m, b_ + k, .9, .5)
    one = "f#5:2 a5:1 | d6:2 c#6:1 | b5:1.5 a5:.5 g5:1 | e5:3 | f#5:2 a5:1 | d6:1 b5:1 f#5:1 | g5:1 b5:1 e6:1 | c#6:3"
    end = "f#5:2 a5:1 | d6:2 c#6:1 | b5:1.5 a5:.5 g5:1 | e5:3 | f#5:2 a5:1 | d6:1 b5:1 f#5:1 | e5:1 g5:1 c#6:1 | d6:3"
    p.tune("harp", "d5:.5 f#5:.5 a5:.5 d6:.5 f#6:1 | e5:.5 g5:.5 a5:.5 c#6:.5 e6:1 | d5:.5 f#5:.5 a5:.5 d6:.5 a6:1 | g6:.5 e6:.5 c#6:.5 a5:.5 g5:1", 0, .6)
    p.tune("violin", one, 4, .75, scoop=.3, shake=.2), p.tune("oboe", end, 12, .75, scoop=.2), p.tune("violin", third(end, "D E F# G A B C#"), 12, .5, shake=.15)
    pad(p, "violas", cs[4:], .5, 60), p.tune("cellos", "d3:3 | d3:3 | e3:3 | a2:3 | d3:3 | b2:3 | e3:3 | a2:3", 12, .6)
    mid = "b5:2 d6:1 | c#6:2 a5:1 | a5:2 c#6:1 | b5:2 f#5:1 | g5:1 b5:1 d6:1 | >g6:2 e6:1 | d6:3 | c#6:1 b5:1 a5:1"
    p.tune("violins", mid, 20, .8, shake=.1), p.tune("horns", "g4:3 | a4:3 | f#4:3 | b4:2 a4:1 | g4:3 | b4:3 | d5:3 | c#5:3", 20, .65), p.tune("cellos", "g2:3 | a2:3 | f#2:3 | b2:3 | g2:3 | e2:3 | a2:3 | a2:3", 20, .7), p.tune("flute", mid, 20, .5, 12)
    p.tune("violins", end, 28, .9), p.tune("violins", third(end, "D E F# G A B C#"), 28, .7), p.tune("violin", end, 28, .7, 12, shake=.2), p.tune("bells", end, 28, .45, 12), p.tune("horns", "a4:3 | a4:3 | g4:3 | g4:3 | a4:3 | b4:3 | g4:3 | f#4:3", 28, .6), p.tune("cellos", "d3:3 | d3:3 | e3:3 | a2:3 | d3:3 | b2:3 | a2:3 | d2:3", 28, .75)
    return p.mix(big=2.6, loud=-15.5)


def bleep():                                    # a robot has been left a keyboard
    p = Song(36, 4, 140, 0, 47)
    rhythm(p, 0), small(p, -9)
    p.part("deep", who("deep"), -1, 0, .01, 0, 0, eq(38, 2600), None, .002, .3, .5)
    for n, k, db, pan in (("blip", "zip", 1, 0), ("blop", "zip", -5, -.5), ("chirp", "glass", -4, .5)):
        p.part(n, who(k), db, pan, .15, .05, 0, eq(250, 10000), None, .002, .1, 0, .25)
    sits(p, ("marimba", "marimba", -5, .3, .2, 130), ("tuba", "tuba", -6, -.1, .1, 45), ("trumpets", "trumpets", -7, .35, .2, 230))
    a, b = "C|C|F|G|C|Am|F|G", "F|G|Em|Am|F|G|C|G7"
    cs = chords("|".join((a[:7], a, a, b, a)))
    bass(p, "deep", cs, ((0, .3, 0), (.5, .2, 1), (1, .3, 0), (1.5, .2, 1), (2, .3, 2), (2.5, .2, 1), (3, .3, 2), (3.5, .2, 4)), .85)
    groove(p, range(4, 36), "X..x..x.X..x..x.", "....X.......X...", "..x...x...x...x.", hv=.5), p.pattern("clap", "clap", range(4, 36), "....x.......x.x.", .8)
    arp(p, "blop", cs, .5, 72, .25, (0, 1, 2, 3, 4, 3, 2, 1), .6)
    one = "c5:.25 e5:.25 g5:.5 c6:.5 g5:.5 e5:.5 g5:.5 c5:1 | r:.5 e5:.25 e5:.25 e5:.5 d5:.5 c5:1 r:1 | f5:.25 a5:.25 c6:.5 f6:.5 c6:.5 a5:.5 c6:.5 f5:1 | g5:.5 b5:.5 d6:.5 f6:.5 >g6:1 r:1 | c6:.25 b5:.25 c6:.5 g5:.5 e5:.5 c6:.5 b5:.5 g5:1 | a5:.25 g5:.25 a5:.5 e5:.5 c5:.5 a5:.5 g5:.5 e5:1 | f5:.5 a5:.5 c6:.5 a5:.5 f6:.5 e6:.5 d6:.5 c6:.5 | "
    p.tune("blip", one + "b5:.5 g5:.5 d5:.5 b4:.5 g5:1 r:1", 4, .8, legato=.7, scoop=1.2), p.tune("blip", one + "b5:.5 d6:.5 b5:.5 g5:.5 c6:1 r:1", 12, .85, legato=.7, scoop=1.2), p.tune("marimba", one + "b5:.5 d6:.5 b5:.5 g5:.5 c6:1 r:1", 12, .7)
    p.tune("chirp", "r:3 e6:.25 g6:.25 c7:.5 | r:3 c7:.25 g6:.25 e6:.5 | r:3 f6:.25 a6:.25 c7:.5 | r:4", 0, .7), p.tune("chirp", "r:4 | r:2 g6:.25 e6:.25 g6:.25 c7:.25 r:1 | r:4 | r:3 d6:.25 g6:.25 b6:.5 | r:4 | r:3 c7:.5 a6:.5 | r:4 | r:4", 4, .6)
    p.tune("marimba", "a5:.5 c6:.5 a5:.5 f5:.5 c5:1 f5:1 | b5:.5 d6:.5 b5:.5 g5:.5 d5:1 g5:1 | g5:.5 b5:.5 g5:.5 e5:.5 b4:1 e5:1 | a5:.5 c6:.5 a5:.5 e5:.5 c5:1 a5:1 | a5:.5 c6:.5 f6:1 c6:.5 a5:.5 f5:1 | b5:.5 d6:.5 g6:1 d6:.5 b5:.5 g5:1 | e6:.5 c6:.5 g5:.5 e5:.5 c5:1 e5:1 | f5:.5 b5:.5 d6:.5 f6:.5 g6:1 r:1", 20, .85)
    stab(p, "tuba", [(x, d, r, (0,)) for x, d, r, k in cs[20:]], (0, 2), .8, 41, .4), stab(p, "trumpets", cs[20:28], (1, 1.5, 3), .7, 70, .2)
    p.tune("blip", one + "b5:.5 d6:.5 b5:.5 g5:.5 c6:1 r:1", 28, .95, legato=.7, scoop=1.2), p.tune("chirp", one + "b5:.5 d6:.5 b5:.5 g5:.5 c6:1 r:1", 28, .6, 12), p.tune("marimba", third(one + "b5:.5 d6:.5 b5:.5 g5:.5 c6:1 r:1", "C D E F G A B", 2), 28, .65), stab(p, "trumpets", cs[28:], (1, 1.5, 3), .75, 70, .2)
    for bar, how in ((3, 2), (11, 1), (19, 0), (27, 2), (35, 0)):
        fill(p, bar, how, .8)
    crash(p, 4, 20, 28, v=.5, what="splash")
    return p.mix(big=1.2)


def skirting():                                 # eleven people in two-tone shoes, behind the sofa
    p = Song(44, 4, 156, .1, 48)
    rhythm(p, 0), small(p, -9)
    p.part("bass", who("bass"), 1, 0, .02, .08, 0, LOW, (-6, 3, .01, .14), .004, .15, .5)
    sits(p, ("guitar", "clean", -3, .55, .1, 260), ("piano", "piano", -6, -.45, .15, 200), ("trumpet", "trumpet", 0, .15, .25, 240), ("sax", "sax", -2, -.2, .25, 130), ("bones", "trombone", -3, -.35, .25, 110), ("stabs", "trumpets", -6, .35, .2, 230))
    a, b = "G|C|G|D|G|C|D|G", "Em|Em|Bm7|Bm7|C|C|D|D"
    cs = chords("|".join((a[:7], a, a, b, a, a)))
    walk(p, "bass", cs, .85)
    for x in ("guitar", "piano"):
        stab(p, x, cs, (.5, 1.5, 2.5, 3.5), .8 if x == "guitar" else .6, 67, .14)
    groove(p, range(4, 44), "....X.......X...", "....X.......X..o", "..x...x...x...x.", hv=.55), p.pattern("shaker", "tamb", range(12, 44), "....x.......x...", .5)
    one = "r:.5 d5:.5 g5:.5 b5:.5 >d6:1 b5:1 | c6:.5 b5:.5 a5:.5 g5:.5 e5:2 | r:.5 d5:.5 g5:.5 b5:.5 >d6:1 b5:1 | a5:3 r:1 | r:.5 d5:.5 g5:.5 b5:.5 >d6:1 e6:1 | c6:.5 b5:.5 a5:.5 g5:.5 e5:1 c6:1 | b5:.5 a5:.5 f#5:.5 a5:.5 d5:1 f#5:1 | g5:1 g5:.5 g5:.5 g5:1 r:1"
    hits = "g5:.5 r:.5 g5:.5 r:2.5 | e5:.5 r:.5 e5:.5 r:2.5 | g5:.5 r:.5 g5:.5 r:2.5 | f#5:.5 r:.5 a5:.5 r:2.5"
    p.tune("stabs", hits, 0, .8), p.tune("bones", hits, 0, .8, -12)
    p.tune("trumpet", one, 4, .85, legato=.82, scoop=.3), p.tune("trumpet", one, 12, .9, legato=.82, scoop=.3), p.tune("sax", third(one, "G A B C D E F#"), 12, .75, legato=.82), p.tune("bones", one, 12, .7, -12, .82)
    p.tune("sax", "e5:1.5 g5:.5 b5:1 e6:1 | d6:.5 b5:.5 g5:1 e5:2 | d5:1.5 f#5:.5 a5:1 d6:1 | b5:.5 a5:.5 f#5:1 d5:2 | e5:1.5 g5:.5 c6:1 e6:1 | d6:.5 c6:.5 a5:1 g5:2 | f#5:.5 a5:.5 d6:1 f#6:1 d6:1 | a5:.5 b5:.5 c6:.5 c#6:.5 d6:2", 20, .9, -12, scoop=.5, shake=.15), p.tune("stabs", "r:2 e5:.5 r:.5 g5:.5 r:.5 | r:4 | r:2 d5:.5 r:.5 f#5:.5 r:.5 | r:4 | r:2 e5:.5 r:.5 g5:.5 r:.5 | r:4 | r:2 f#5:.5 r:.5 a5:.5 r:.5 | d6:.5 r:.5 d6:.5 r:2.5", 20, .8)
    p.tune("bones", "r:.5 g3:.5 b3:.5 d4:.5 g4:1 d4:1 | e4:.5 d4:.5 c4:.5 b3:.5 g3:2 | r:.5 g3:.5 b3:.5 d4:.5 g4:1 b3:1 | a3:3 r:1 | r:.5 g3:.5 b3:.5 d4:.5 g4:1 a4:1 | g4:.5 e4:.5 c4:.5 b3:.5 g3:2 | a3:.5 d4:.5 f#4:.5 a4:.5 d4:1 c4:1 | b3:1 g3:1 r:2", 28, .95, scoop=.6), p.tune("stabs", hits + " | " + hits.replace("f#5", "g5"), 28, .7)
    p.tune("trumpet", one, 36, 1, legato=.82, scoop=.3), p.tune("sax", third(one, "G A B C D E F#"), 36, .85, legato=.82), p.tune("bones", one, 36, .85, -12, .82), p.tune("stabs", third(one, "G A B C D E F#", 2), 36, .6, legato=.6)
    for bar, how in ((3, 1), (11, 0), (19, 1), (27, 0), (35, 1), (43, 0)):
        fill(p, bar, how, .85)
    crash(p, 4, 12, 20, 28, 36, v=.55)
    return p.mix(big=1.3)


def closing():                                  # the lamps are going out, one window at a time
    p = Song(24, 4, 72, 0, 49)
    sits(p, ("piano", "piano", 0, -.1, .4, 60), ("vibes", "vibes", -5, .4, .45, 180), ("violins", "violins", -7, .35, .55, 220), ("cellos", "cellos", -7, -.35, .5, 65), ("harp", "harp", -6, -.45, .5, 120), ("clarinet", "clarinet", -2, .1, .4, 170))
    a = "G|Em7|CM7|D4 D|G|Em7|Am7|D7"
    cs = chords("|".join((a, a, "CM7|Bm7|Am7|G|CM7|Am7|D4 D|G")))
    for b_, d, r, ks in cs:
        p.play("piano", 36 + (r - 36) % 12, b_, d * 1.1, .5)
        for k, m in enumerate(near(r, ks, 60)[:3]):
            p.play("piano", m, b_ + 1 + k * .5 if d == 4 else b_ + .5 + k * .5, 1.5, .38)
    one = "b5:1.5 a5:.5 g5:1 d5:1 | g5:1 e5:3 | g5:1.5 f#5:.5 e5:1 b4:1 | d5:4 | b5:1.5 a5:.5 g5:1 d6:1 | b5:1 g5:3 | c6:1.5 b5:.5 a5:1 e5:1 | f#5:4"
    p.tune("piano", one, 0, .6, legato=1.2), p.tune("clarinet", one, 8, .65, scoop=.2), p.tune("vibes", "r:3 d6:.5 b5:.5 | r:3 b5:.5 g5:.5 | r:3 e6:.5 b5:.5 | r:3 a5:.5 f#5:.5 | r:3 d6:.5 g6:.5 | r:3 e6:.5 b5:.5 | r:3 c6:.5 e6:.5 | r:3 a5:.5 c6:.5", 8, .5)
    pad(p, "violins", cs[9:], .45, 70), pad(p, "cellos", cs[9:], .45, 52), arp(p, "harp", cs[-9:], .4, 74, .5, (0, 1, 2, 3, 4, 3, 2, 1))
    p.tune("clarinet", "e5:1 g5:1 b5:2 | a5:1 f#5:1 d5:2 | c5:1 e5:1 a5:1 c6:1 | b5:3 r:1 | e5:1 g5:1 >d6:2 | c6:1 a5:1 e5:2 | g5:2 f#5:2 | g5:4", 16, .7, scoop=.2, shake=.1), p.tune("vibes", "r:4 | r:4 | r:4 | r:2 d6:1 g6:1 | r:4 | r:4 | r:4 | r:1 b5:1 d6:1 g6:1", 16, .5)
    return p.mix(big=2.4, loud=-16)


# ---- what goes under the talking: these go round ----
def newsbed():
    p = Song(8, 4, 112, 0, 51)
    rhythm(p, -4)
    sits(p, ("violabows", "violabows", -3, -.3, .2, 180), ("cellobows", "cellobows", -3, -.35, .2, 80), ("timpani", "timpani", -6, 0, .3, 45), ("horns", "horns", -9, -.2, .4, 120))
    cs = chords("Dm|Dm|Bb|Bb|Gm|Gm|A4|A")
    for b_, d, r, ks in cs:
        for k in range(16):
            p.play("violabows", near(r, ks, 62)[(0, 2, 1, 2)[k % 4] % len(ks)], b_ + k * .25, .2, .55 if k % 4 else .75)
        for k in (0, 1.5, 3):
            p.play("cellobows", 38 + (r - 38) % 12, b_ + k, .4, .75)
        p.play("timpani", 38 + (r - 38) % 12, b_, 1, .6)
    p.pattern("kick", "kick", range(8), "x.........x.....", .7), pad(p, "horns", cs, .4, 56)
    return p.mix(loud=-17)


def jolly():
    p = Song(8, 4, 132, .15, 52)
    small(p, -6)
    p.part("bass", who("bass"), 0, 0, .02, .08, 0, LOW, (-6, 3, .01, .14), .004)
    sits(p, ("plucks", "plucks", -2, .35, .25, 180), ("marimba", "marimba", 0, -.2, .2, 130), ("clarinet", "clarinet", -4, .2, .3, 170), ("piano", "piano", -7, -.4, .2, 200))
    cs = chords("C|A7|Dm7|G7|C|A7|Dm7 G7|C")
    bass(p, "bass", cs, ((0, .7, 0), (1, .4, 2), (2, .7, 0), (3, .4, 2)), .75), stab(p, "piano", cs, (.5, 1.5, 2.5, 3.5), .55, 64, .15)
    p.tune("marimba", "e5:.5 g5:.5 c6:1 g5:.5 e5:.5 c5:1 | c#5:.5 e5:.5 g5:1 e5:.5 c#5:.5 a4:1 | f5:.5 a5:.5 c6:1 a5:.5 f5:.5 d5:1 | b4:.5 d5:.5 f5:1 a5:.5 g5:.5 f5:1 | e5:.5 g5:.5 c6:1 g5:.5 e5:.5 c5:1 | c#5:.5 e5:.5 g5:1 bb5:.5 a5:.5 g5:1 | f5:.5 a5:.5 f5:1 b5:.5 d6:.5 b5:1 | c6:1 g5:1 c5:1 r:1", 0, .75)
    shuffle(p, range(8), .5), stab(p, "plucks", cs, (1, 3), .7, 70, .2)
    return p.mix(loud=-17, big=1)


def smooth():                                   # for selling something nobody needs
    p = Song(8, 4, 84, .1, 53)
    small(p, -10)
    p.part("bass", who("bass"), 0, 0, .02, .08, 0, LOW, (-6, 3, .01, .14), .006)
    sits(p, ("piano", "piano", -2, -.2, .35, 120), ("vibes", "vibes", -4, .35, .4, 180), ("sax", "sax", -4, .1, .4, 120), ("violins", "violins", -8, .3, .5, 220))
    cs = chords("FM7|Em7|Dm7|CM7|FM7|Em7|Dm7|G7")
    bass(p, "bass", cs, ((0, 1.4, 0), (1.5, .4, 2), (2, 1.5, 0)), .7), stab(p, "piano", cs, (0, 1.5), .5, 64, 1.2), pad(p, "violins", cs, .4, 72), shuffle(p, range(8), .35)
    p.tune("sax", "r:2 c5:1 e5:1 | d5:3 r:1 | r:2 a4:1 c5:1 | b4:3 r:1 | r:2 e5:1 a5:1 | g5:3 r:1 | f5:1 e5:1 d5:1 a4:1 | b4:4", 0, .6, -12, scoop=.6, shake=.2)
    return p.mix(loud=-18)


def sailing():                                  # wind, water, and windows
    p = Song(12, 3, 84, 0, 54)
    sits(p, ("violins", "violins", -1, .35, .6, 220), ("violas", "violas", -4, 0, .6, 150), ("cellos", "cellos", -3, -.35, .6, 65), ("harp", "harp", -4, -.4, .6, 120), ("clarinet", "clarinet", -5, .15, .5, 170))
    cs = chords("Eb|Bb|Cm7|Ab|Eb|Bb|Ab|Bb7|Cm|Gm|Ab|Bb7", 3)
    arp(p, "harp", cs, .5, 68, .5, (0, 1, 2, 3, 2, 1), 1.6), pad(p, "violas", cs, .45, 60)
    p.tune("violins", "g5:3 | f5:2 d5:1 | eb5:3 | c5:3 | bb4:1 eb5:1 g5:1 | bb5:2 f5:1 | ab5:2 g5:1 | f5:3 | g5:2 eb5:1 | d5:3 | c5:1 eb5:1 ab5:1 | f5:3", 0, .6), p.tune("cellos", "eb3:3 | bb2:3 | c3:3 | ab2:3 | eb3:3 | bb2:3 | ab2:3 | bb2:3 | c3:3 | g2:3 | ab2:3 | bb2:3", 0, .6)
    return p.mix(loud=-18, big=3)


def creak():                                    # it was a dark and stormy night, again
    p = Song(8, 4, 76, 0, 55)
    sits(p, ("cellos", "cellos", 0, -.35, .5, 65), ("violas", "violas", -3, .1, .5, 150), ("clarinet", "clarinet", -3, .2, .5, 170), ("timpani", "timpani", -6, 0, .5, 45), ("harp", "harp", -6, -.45, .6, 100), ("bells", "chimes", -8, .4, .6, 250))
    cs = chords("Cm|Cm|Ab|G7|Cm|Fm|G7|Cm")
    pad(p, "violas", cs, .45, 58), p.tune("cellos", "c3:3 b2:1 | c3:4 | ab2:3 g2:1 | g2:4 | c3:3 b2:1 | f2:4 | g2:4 | c2:4", 0, .6)
    p.tune("clarinet", "r:2 g4:1 c5:1 | eb5:2 d5:1 c5:1 | c5:3 b4:1 | b4:4 | r:2 g4:1 eb5:1 | f5:2 eb5:1 c5:1 | d5:1 b4:1 ab4:1 f4:1 | eb4:4", 0, .6, scoop=.3)
    p.tune("bells", "c5:2 r:2 | r:4 | c5:2 r:2 | r:4 | c5:2 r:2 | r:4 | g5:2 r:2 | r:4", 0, .5)
    for b_ in (0, 12, 24):
        p.play("timpani", 43 if b_ == 12 else 48, b_, 2, .6)
    return p.mix(loud=-18, big=3)


# ---- and on the other stations ----
def three():                                    # it is always the same time in there
    p = Song(20, 4, 69, .33, 71)
    p.part("bass", who("bass"), 0, .05, .08, .2, 0, eq(38, 1700, ((110, 3, .7),)), (-6, 3, .01, .14), .01)
    p.part("ride", who("kit"), -17, .3, .15, .3, 0, eq(600, 8000), None, .01), p.part("snare", who("kit"), -16, -.1, .15, .4, 0, eq(180, 7000), None, .012)
    sits(p, ("piano", "piano", -2, -.25, .35, 70), ("sax", "sax", 1, .08, .45, 110), ("vibes", "vibes", -7, .45, .45, 180), ("violins", "violins", -11, .3, .6, 230))
    cs = chords("Cm7|Fm7 Bb7|EbM7|AbM7|Fm7|G7|Cm7|G7|Cm7|Fm7 Bb7|EbM7|AbM7|Fm7|G7|Cm7|C7|Fm7|G7|Cm7|Cm2")
    for i, (b_, d, r, ks) in enumerate(cs[:-2]):
        lo, to = 28 + (r - 28) % 12, 28 + (cs[i + 1][2] - 28) % 12
        p.play("bass", lo, b_, d * .7, .8)
        p.play("bass", to + (1 if i % 2 else -1), b_ + d - .66, .6, .55)
        for k, m in enumerate(near(r, ks, 58)):
            p.play("piano", m, b_ + .03 * k, d * .95, .42)
            if d == 4:
                p.play("piano", m, b_ + 2.66, 1.1, .3)
    for b_, d, r, ks in cs[-2:]:
        p.play("bass", 28 + (r - 28) % 12, b_, 3.8, .7)
        for k, m in enumerate(near(r, ks, 60) + near(r, ks, 75)):
            p.play("piano", m, b_ + .12 * k, 4, .4)
    for bar in range(18):
        for q, v in ((0, .4), (1, .5), (1.66, .25), (2, .4), (3, .5), (3.66, .25)):
            p.play("ride", "ride", bar * 4 + q, 0, v)
        p.play("snare", "tap", bar * 4 + 1, 0, .35), p.play("snare", "tap", bar * 4 + 3, 0, .4)
    p.tune("piano", "g5:.66 eb5:.34 d5:1 c5:2 | r:.66 c5:.34 eb5:.66 g5:.34 f5:2 | g5:1 bb5:.66 d6:.34 c6:2 | r:4", 0, .6)
    p.tune("sax", "g4:1.66 bb4:.34 c5:2 | d5:.66 c5:.34 ab4:1 f4:1 ab4:1 | g4:3 r:.66 eb4:.34 | c5:1.66 bb4:.34 ab4:1 g4:1 | ab4:1 c5:.66 eb5:.34 g5:2 | f5:.66 d5:.34 b4:1 g4:2 | eb5:1.66 d5:.34 c5:2 | r:1 g4:1 b4:1 d5:1 | g5:1.66 f5:.34 eb5:1 c5:1 | d5:.66 c5:.34 ab4:1 c5:1 d5:1 | bb4:2.66 g4:.34 bb4:1 | c5:1 eb5:.66 g5:.34 ab5:2 | g5:.66 f5:.34 c5:1 ab4:2 | b4:1 d5:.66 f5:.34 ab5:1 g5:1 | eb5:4", 4, .72, scoop=.6, shake=.18)
    p.tune("vibes", "r:2 eb6:.66 d6:.34 bb5:1 | r:4 | r:2 g5:.66 bb5:.34 d6:1 | r:2 g5:1 eb5:1 | r:4 | r:4 | r:2 g5:.66 bb5:.34 eb6:1 | r:4", 6, .45)
    pad(p, "violins", cs[10:], .38, 67)
    return p.mix(big=2.4, loud=-17)


def blue():                                     # it has happened again, and he is not even angry
    p = Song(36, 4, 116, .33, 72)
    p.part("bass", who("bass"), 1, .08, .06, .2, 0, eq(40, 1900, ((110, 3, .7),)), (-6, 3, .01, .14), .008)
    p.part("ride", who("kit"), -15, .3, .1, .3, 0, eq(500, 9000), None, .006), p.part("snare", who("kit"), -12, -.1, .1, .4, 0, eq(160), None, .008), p.part("toms", who("kit"), -8, -.1, .1, .4, 0, eq(65), None, .006), p.part("cymbals", who("kit"), -13, -.2, .2, .2, 0, eq(350), None, .004)
    sits(p, ("trumpet", "trumpet", 1, .05, .35, 260), ("sax", "sax", -1, -.2, .3, 120), ("piano", "piano", -5, -.3, .25, 100), ("bones", "trombones", -9, .35, .3, 120))
    a = "Cm7|Cm7|Cm7|C7|Fm7|Fm7|Cm7|Cm7|Ab7|G7|Cm7|G7"
    cs = chords("|".join((a, a, a)))
    walk(p, "bass", cs, .82)
    for bar in range(36):
        for q, v in ((0, .5), (1, .65), (1.66, .35), (2, .5), (3, .65), (3.66, .35)):
            p.play("ride", "ride", bar * 4 + q, 0, v)
        p.play("snare", "tap", bar * 4 + 1.66, 0, .3), p.play("snare", "tap", bar * 4 + 3, 0, .45)
    for bar in (11, 23, 35):
        fill(p, bar, 3, .55)
    stab(p, "piano", cs, (1.66, 3), .5, 62, .3)
    riff = "r:.66 g4:.34 c5:.66 eb5:.34 f5:.66 f#5:.34 g5:1 | r:1 f5:.66 eb5:.34 c5:2 | r:.66 g4:.34 c5:.66 eb5:.34 f5:.66 f#5:.34 g5:1 | bb5:1 g5:.66 e5:.34 c5:2 | r:.66 c5:.34 f5:.66 ab5:.34 bb5:.66 b5:.34 c6:1 | r:1 ab5:.66 f5:.34 c5:2 | r:.66 g4:.34 c5:.66 eb5:.34 f5:.66 f#5:.34 g5:1 | r:1 f5:.66 eb5:.34 c5:2 | c6:1.66 ab5:.34 gb5:1 eb5:1 | f5:.66 d5:.34 b4:1 g4:2 | c5:1 eb5:.66 f#5:.34 g5:1 c5:1 | "
    p.tune("trumpet", riff + "r:4", 0, .7, legato=.85, scoop=.5)
    p.tune("sax", "g5:2.66 f5:.34 eb5:1 | c5:.66 bb4:.34 g4:1 r:2 | eb5:.66 f5:.34 g5:.66 bb5:.34 c6:2 | bb5:.66 g5:.34 e5:1 bb4:1 c5:1 | ab5:2.66 g5:.34 f5:1 | c5:.66 ab4:.34 f4:1 r:1 c5:1 | eb5:1 g5:.66 f5:.34 eb5:.66 c5:.34 bb4:1 | g4:1 c5:.66 d5:.34 eb5:2 | gb5:.66 eb5:.34 c5:.66 ab4:.34 c5:1 eb5:1 | d5:.66 f5:.34 ab5:.66 b5:.34 d6:1 b5:1 | c6:1.66 g5:.34 eb5:1 c5:1 | r:4", 12, .78, legato=.9, scoop=.7, shake=.15)
    p.tune("bones", "r:3 c4:.5 r:.5 | r:4 | r:3 eb4:.5 r:.5 | r:4 | r:3 f4:.5 r:.5 | r:4 | r:3 eb4:.5 r:.5 | r:4 | ab3:2 c4:2 | b3:2 g3:2 | c4:1 r:3 | r:4", 12, .6)
    p.tune("trumpet", riff + "c5:1 r:3", 24, .85, legato=.85, scoop=.5), p.tune("sax", riff + "c5:1 r:3", 24, .65, -12, .85, scoop=.4)
    return p.mix(big=1.6, loud=-15.5)


def amps(p, gain=-2):                           # two of them, and a pick bass
    p.part("bass", who("pick"), 1, 0, .01, .1, 0, eq(40, 5500, ((90, 2, .7), (1400, 4, .8))), (-6, 3, .01, .12), .003, .2, .8)
    for side, pan in (("L", -.8), ("R", .8)):
        p.part("loud" + side, who("loud"), gain, pan, .08, .15, 0, eq(110, 7000, ((400, -3, 1),)))


def force():                                    # a fiddle, lashed to the mast
    p = Song(44, 4, 164, 0, 73)
    rhythm(p, 1), amps(p), small(p, -8)
    sits(p, ("fiddle", "violin", 2, .1, .2, 260), ("fiddles", "violins", -3, -.3, .3, 240), ("timpani", "timpani", -5, 0, .3, 45), ("horns", "horns", -5, .3, .35, 110))
    a, b = "Dm|Dm|C|C|Dm|Dm|Am|Dm", "F|F|C|C|Gm|Gm|A|A"
    cs = chords("|".join((a[:11], a, a, b, a, a)))
    bass(p, "bass", cs, ((0, .45, 0), (.5, .45, 0), (1, .45, 1), (1.5, .45, 0), (2, .45, 0), (2.5, .45, 2), (3, .45, 1), (3.5, .45, 4)), .85)
    groove(p, range(4, 44), "X...x.x.X...x.x.", "....X.......X...", "x...x...x...x...", hv=.7), groove(p, range(28, 44), "..x.......x.....", "..............x.", "..x...x...x...x.", hv=.5)
    for bar in range(4):
        p.play("timpani", 50, bar * 4, 2, .9), p.play("timpani", 45, bar * 4 + 2, 1, .7), p.play("timpani", 45, bar * 4 + 3, 1, .8)
    power(p, "loud", cs[:4], ((0, 3.8),), .8), power(p, "loud", cs[4:20], ((0, .4), (1, .4), (1.5, .4), (2.5, .4), (3, .9)), .82), power(p, "loud", cs[20:28], ((0, 3.8),), .85), power(p, "loud", cs[28:], ((0, .9), (1, .4), (1.5, .9), (2.5, .4), (3, .9)), .88)
    one = "d5:1 f5:.5 a5:.5 d6:1 a5:1 | f5:.5 e5:.5 d5:.5 e5:.5 f5:1 d5:1 | c5:1 e5:.5 g5:.5 c6:1 g5:1 | e5:.5 d5:.5 c5:.5 d5:.5 e5:1 c5:1 | d5:1 f5:.5 a5:.5 d6:1 e6:1 | f6:.5 e6:.5 d6:.5 c6:.5 a5:1 f5:1 | e5:.5 f5:.5 e5:.5 d5:.5 c5:1 e5:1 | d5:1 d5:.5 d5:.5 d5:2"
    run = "d6:.5 a5:.5 f5:.5 a5:.5 d6:.5 a5:.5 f5:.5 a5:.5 | d6:.5 e6:.5 f6:.5 e6:.5 d6:.5 c6:.5 a5:1 | c6:.5 g5:.5 e5:.5 g5:.5 c6:.5 g5:.5 e5:.5 g5:.5 | c6:.5 d6:.5 e6:.5 d6:.5 c6:.5 a5:.5 g5:1 | d6:.5 a5:.5 f5:.5 a5:.5 d6:.5 e6:.5 f6:.5 g6:.5 | a6:1 f6:1 d6:1 a5:1 | e6:.5 d6:.5 c6:.5 b5:.5 a5:.5 c6:.5 e6:1 | d6:1 d6:.5 d6:.5 d6:2"
    mid = "a5:2 c6:1 f6:1 | e6:1.5 d6:.5 c6:2 | g5:2 c6:1 e6:1 | d6:1.5 c6:.5 g5:2 | bb5:2 d6:1 g6:1 | f6:1.5 e6:.5 d6:2 | c#6:1 e6:1 a6:2 | g6:1 f6:1 e6:1 c#6:1"
    p.tune("fiddle", one, 4, .85, legato=.85, scoop=.2), p.tune("fiddle", run, 12, .85, legato=.85), p.tune("fiddles", one, 12, .6, legato=.85)
    p.tune("fiddle", mid, 20, .9, shake=.15), p.tune("fiddles", mid, 20, .75, -12), p.tune("horns", "f4:4 | a4:4 | e4:4 | g4:4 | d4:4 | g4:4 | e4:4 | c#4:4", 20, .75)
    p.tune("fiddle", run, 28, .95, legato=.85), p.tune("fiddles", one, 28, .8, legato=.85), p.tune("horns", one, 28, .6, -12, .85)
    p.tune("fiddle", one, 36, 1, 12, .85), p.tune("fiddles", one, 36, .95, legato=.85), p.tune("horns", one, 36, .75, -12, .85)
    for bar, how in ((3, 2), (11, 0), (19, 1), (27, 2), (35, 0), (43, 2)):
        fill(p, bar, how)
    crash(p, 4, 12, 20, 24, 28, 36, v=.7)
    return p.mix(loud=-14)


def anchor():                                   # they only know four chords, and they are very pleased with all of them
    p = Song(52, 4, 186, 0, 74)
    rhythm(p, 1), amps(p), small(p, -8)
    sits(p, ("trumpets", "trumpets", -4, .35, .2, 230), ("bones", "trombones", -5, -.35, .2, 110), ("bells", "glock", -11, .2, .3, 500))
    p.part("lead", who("loud"), 0, .05, .25, .1, 0, eq(240, 8000, ((1200, 2, 1),)), None, .004, 0, 0, .2)
    a, b = "G|D|Em|C|G|D|C|D", "Em|C|G|D|Em|C|D|D"
    cs = chords("|".join((a[:8], a, a, b, a, b, a, a)).replace("||", "|"))[:52]
    bass(p, "bass", cs, tuple((k / 2, .45, 0 if k < 6 else 2 if k == 6 else 4) for k in range(8)), .85)
    groove(p, range(4, 52), "X.....x.X.x.....", "....X.......X...", "x.x.x.x.x.x.x.x.", hv=.6)
    power(p, "loud", cs[:4], ((0, 1.3), (1.5, 1.3), (3, .9)), .8), power(p, "loud", cs[4:20], tuple((k / 2, .42) for k in range(8)), .74), power(p, "loud", cs[20:28], ((0, 3.8),), .88)
    power(p, "loud", cs[28:36], tuple((k / 2, .42) for k in range(8)), .78), power(p, "loud", cs[36:44], ((0, 1.9), (2, 1.9)), .88), power(p, "loud", cs[44:], ((0, 1.3), (1.5, 1.3), (3, .9)), .9)
    one = "b4:1 d5:1 g5:1.5 a5:.5 | f#5:1 d5:1 a4:2 | g5:1 f#5:1 e5:1 b4:1 | c5:1.5 d5:.5 e5:2 | b4:1 d5:1 g5:1.5 a5:.5 | b5:1 a5:1 f#5:1 d5:1 | e5:1 g5:1 c6:1 b5:1 | a5:3 r:1"
    sing = "g5:1.5 g5:.5 b5:2 | g5:1.5 e5:.5 c5:2 | d5:1.5 g5:.5 b5:1 d6:1 | a5:3 r:1 | g5:1.5 g5:.5 b5:2 | c6:1.5 b5:.5 g5:1 e5:1 | f#5:1 a5:1 d6:1 c6:1 | a5:4"
    p.tune("lead", one, 4, .85, legato=.9, scoop=.3), p.tune("lead", one, 12, .9, legato=.9, scoop=.3), p.tune("trumpets", third(one, "G A B C D E F#"), 12, .6, legato=.7)
    p.tune("lead", sing, 20, .95, scoop=.4, shake=.15), p.tune("trumpets", sing, 20, .8, legato=.7), p.tune("bones", sing, 20, .8, -12, .7)
    p.tune("lead", one, 28, .9, legato=.9, scoop=.3), p.tune("bells", one, 28, .5, 12)
    p.tune("lead", sing, 36, 1, scoop=.4, shake=.15), p.tune("lead", third(sing, "G A B C D E F#"), 36, .7, scoop=.3), p.tune("trumpets", sing, 36, .85, legato=.7), p.tune("bones", sing, 36, .85, -12, .7)
    p.tune("lead", one[:one.rindex("|")] + "| g5:4", 44, 1, legato=.9, scoop=.3), p.tune("trumpets", one[:one.rindex("|")] + "| g5:1 r:3", 44, .9, legato=.7), p.tune("bones", one[:one.rindex("|")] + "| g5:1 r:3", 44, .85, -12, .7)
    for bar, how in ((3, 2), (11, 0), (19, 2), (27, 1), (35, 0), (43, 2)):
        fill(p, bar, how)
    crash(p, 4, 12, 20, 24, 28, 36, 40, 44, v=.7)
    return p.mix(loud=-13.5)


class Cat:                                      # Edwin, in tune, more or less (the voice is tools/sounds.py's)
    def __init__(self):
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tools"))
        import sounds
        self.s, self.had = sounds, {}

    def play(self, m, d, vel, rs, bend=None):
        k = m, round(d, 3)
        if k not in self.had:
            s, f, lng = self.s, 440 * 2 ** ((m - 69) / 12), max(.14, d + .1)
            far = .07 / lng
            shape = ((0, .05), (min(.3, far * 3), .5), (.6, 1), (1, .35))
            n = int(lng * s.RATE)
            a = np.array([s._cat("sing", i / s.RATE, lng, ((0, f * .8), (min(.5, far), f), (1, f * .97)), shape, 0.02, .5) for i in range(n)], np.float32)
            a = np.interp(np.arange(int(lng * RATE)) / RATE, np.arange(n) / s.RATE, a).astype(np.float32)
            self.had[k] = np.stack((a, a), 1)
        return self.had[k] * vel


def dinner():                                   # he wrote it himself
    p = Song(36, 4, 126, 0, 75)
    rhythm(p, 0), small(p, -8)
    p.part("bass", who("bass"), 0, 0, .02, .08, 0, LOW, (-6, 3, .01, .14), .004, .15, .5)
    p.part("cat", Cat(), 1, 0, .2, .1, 0, eq(200)), p.part("cats", Cat(), -8, .5, .35, .1, 0, eq(300)), p.part("catz", Cat(), -8, -.5, .35, .1, 0, eq(300))
    sits(p, ("piano", "piano", -4, -.35, .15, 160), ("trumpets", "trumpets", -6, .35, .25, 230), ("bones", "trombones", -6, -.3, .25, 110), ("violins", "violins", -8, .3, .4, 230), ("bells", "glock", -12, .2, .3, 500))
    a, b = "C|Am|F|G|C|Am|F G|C", "F|G|Em|Am|F|G|C|G7"
    cs = chords("|".join(("C|Am|F|G", a, a, b, a)))
    bass(p, "bass", cs, tuple((k / 2, .42, k % 2) for k in range(8)), .8)
    groove(p, range(4, 36), "X...X...X...X...", "....X.......X..o", "..x...x...x...x.", hv=.6), p.pattern("clap", "clap", range(12, 36), "....X.......X...", .8), shuffle(p, range(36), .45)
    stab(p, "piano", cs, (.5, 1.5, 2.5, 3.5), .6, 66, .2)
    one = "e5:1 e5:.5 g5:.5 a5:1 g5:1 | e5:1 c5:1 r:2 | a5:1 a5:.5 g5:.5 f5:1 a5:1 | g5:3 r:1 | e5:1 e5:.5 g5:.5 c6:1 a5:1 | g5:1 e5:1 r:2 | f5:1 a5:1 g5:1 b4:1 | c5:3 r:1"
    mid = "a5:2 f5:2 | b5:2 g5:2 | g5:1 b5:1 e6:2 | c6:4 | a5:1 c6:1 f6:2 | d6:1 b5:1 g5:2 | e6:4 | r:1 g5:1 a5:1 b5:1"
    back = "r:4 | r:2 e5:.5 e5:.5 e5:1 | r:4 | r:2 d5:.5 d5:.5 d5:1 | r:4 | r:2 e5:.5 e5:.5 e5:1 | r:4 | r:2 g5:.5 g5:.5 c6:1"
    p.tune("trumpets", "e5:1 e5:.5 g5:.5 a5:1 g5:1 | e5:1 c5:1 r:2 | a5:1 a5:.5 g5:.5 f5:1 a5:1 | g5:1 g5:1 g5:1 r:1", 0, .7, legato=.7)
    p.tune("cat", one, 4, .9, legato=.85), p.tune("cats", back, 4, .8, legato=.7), p.tune("catz", third(back, "C D E F G A B"), 4, .8, legato=.7)
    p.tune("cat", one, 12, .9, legato=.85), p.tune("trumpets", back, 12, .7, legato=.6), p.tune("bones", back, 12, .7, -12, .6), p.tune("catz", third(one, "C D E F G A B"), 12, .7, legato=.85)
    p.tune("cat", mid, 20, 1), pad(p, "violins", cs[20:28], .55, 69), p.tune("bells", mid, 20, .4, 12)
    p.tune("cat", one, 28, 1, legato=.85), p.tune("cats", third(one, "C D E F G A B"), 28, .8, legato=.85), p.tune("catz", third(one, "C D E F G A B", 2), 28, .6, legato=.85), p.tune("trumpets", one, 28, .6, legato=.7), p.tune("bones", back, 28, .7, -12, .6)
    for bar, how in ((3, 2), (11, 0), (19, 1), (27, 2), (35, 3)):
        fill(p, bar, how)
    crash(p, 4, 12, 20, 28, v=.55)
    return p.mix(loud=-15)


# ---- and these are over in a moment ----
def sting(seed, bars, bpm, text, cs_, sets):
    p = Song(bars + 1, 4, bpm, 0, seed)
    sits(p, ("trumpets", "trumpets", -2, .35, .3, 230), ("bones", "trombones", -3, -.35, .3, 110), ("bells", "glock", -4, .2, .5, 500), ("harp", "harp", -5, -.4, .5, 120), ("violins", "violins", -4, .3, .5, 220), ("timpani", "timpani", -4, 0, .3, 45), ("cymbals", "kit", -10, .2, .4, 300), ("vibes", "vibes", -3, -.1, .4, 180), ("cellos", "cellos", -5, -.3, .4, 65))
    cs = chords(cs_)
    for who_, up, v in sets:
        p.tune(who_, text, 0, v, up)
    pad(p, "violins", cs[:-1], .55, 72, .9), pad(p, "cellos", cs[:-1], .55, 50, .9)
    b_, d, r, ks = cs[-2]
    for k, m in enumerate(near(r, ks[:3], 72) + near(r, ks[:3], 84)):
        p.play("harp", m, b_ + k * .12, 2, .6)
    p.play("timpani", 41 + (r - 41) % 12, b_, 2, .8), p.play("cymbals", "splash", b_, 0, .5)
    return p.mix(loud=-15, big=2)


def ident1():                                   # nine notes, for Ninefold
    return sting(61, 3, 132, "g5:.5 c6:.5 e6:.5 d6:.5 c6:.5 g5:.5 a5:.5 b5:.5 | c6:3 r:1 | r:4", "C G|C|C|C", (("bells", 0, .8), ("vibes", 0, .8), ("trumpets", 0, .6)))


def ident2():
    return sting(62, 3, 104, "g5:.5 c6:.5 e6:.5 d6:.5 c6:.5 g5:.5 a5:.5 b5:.5 | c6:3 r:1 | r:4", "F G|C|C|C", (("vibes", 0, .8), ("bells", 12, .5)))


def newsting():
    return sting(63, 4, 126, "d5:.5 a5:.5 d6:1 c6:.5 a5:.5 f5:1 | g5:.5 a5:.5 bb5:1 a5:.5 g5:.5 e5:1 | d6:.5 d6:.5 d6:2 r:1 | r:4", "Dm Bb|Gm A7|Dm|Dm|Dm", (("trumpets", 0, .9), ("bones", -12, .85), ("bells", 0, .5)))


TUNES = ("kettle", "lastbus", "mindcat", "tiles", "seven", "slowboat", "bleep", "skirting", "closing", "three", "blue", "force", "anchor", "dinner")
BEDS = ("newsbed", "jolly", "smooth", "sailing", "creak")
STINGS = ("ident1", "ident2", "newsting")


def made(name):
    a = sum(globals()[name]())
    if name in BEDS:
        return a
    n = len(a)
    quick = int(.004 * RATE)
    a[:quick] *= np.linspace(0, 1, quick)[:, None]
    tail = int((5 if name in TUNES else 1.5) * RATE)
    a[n - tail:] *= (np.cos(np.linspace(0, np.pi, tail)) / 2 + .5)[:, None]
    return a


if __name__ == "__main__":
    for name in sys.argv[2:] or TUNES + BEDS + STINGS:
        a = made(name)
        studio.save(a, os.path.join(sys.argv[1], name + ".mp3"), 7 if name in TUNES else 8)
        e = [20 * np.log10(max(np.sqrt((x ** 2).mean()), 1e-5)) for x in np.array_split(a, 12)]
        print("%-9s %5.1fs  %s" % (name, len(a) / RATE, " ".join("%.0f" % x for x in e)), flush=True)
