"""What is on the radio in The Sunday Run (original): four tunes to drive to,
one for the front page, one for getting home and one for not. The players and
the studio are VECTOR's (apps/vector/band.py, studio.py), and so is how they
are written down. What was made is in music/, and that goes into the game:

    VECTOR_SAMPLES=DIR music.py OUT [NAME...]      record them again
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ("gran", "twolane", "headlamp", "longway", "front", "home", "cold")      # in the order of run.h


def kit():
    where = os.path.join(HERE, "..", "vector")
    sys.path.insert(0, where)
    s = importlib.util.spec_from_file_location("vector_music", os.path.join(where, "music.py"))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def desk(k, p, bass="pick", lead=0., kick=1.):          # the band that is in every one of them: 1985, a large room
    from band import player as who
    from studio import eq
    k.rhythm(p, kick, 0, 2.2), k.small(p, -12)
    p.part("bass", who(bass), 0, 0, .01, .05, 0, eq(38, 5200, ((90, 2, .7), (260, -3, .8), (1300, 3, .8))), (-6, 3, .01, .12), .003, .3, .6)
    p.part("deep", who("deep"), -7, 0, .01, 0, 0, eq(35, 1700), None, .002, .35)
    p.part("lead", who("lead"), 1.5 + lead, 0, .28, .08, 0, eq(260, 9500, ((1200, 1.5, 1), (3000, 1, 1))), None, .004, .1, 0, .26)
    p.part("wall", who("wall"), -11, 0, .4, 0, 0, eq(260, 7500), None, .003, .5)
    p.part("pluck", who("zip"), -9, .55, .25, .1, 0, eq(260, 9500), None, .004, .25, 0, .32)
    p.part("glass", who("glass"), -9, -.4, .35, .1, 0, eq(300), None, .005, .1, 0, .2)
    for side, pan in (("L", -.88), ("R", .88)):
        p.part("loud" + side, who("loud"), -8, pan, .1, .2, 0, eq(115, 7000, ((400, -3, 1),)))
    return who, eq


def gran(k):                                    # the sun is out, the roof is off, and she will never know
    from studio import Song
    p = Song(44, 4, 148, 0, 41)
    who, eq = desk(k, p)
    p.part("guitar", who("clean"), -8, -.6, .08, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("brass", who("trumpets"), -5, .4, .2, .3, 0, eq(230, 0, ((1800, 2, 1),)))
    p.part("strings", who("violins"), -7, .3, .4, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .15, early=.05)
    i, a, b, s = "A|A|D2|E4 E", "A|E|F#m7|D2|A|E|D2|E4 E", "F#m7|D2|A|E|F#m7|D2|Bm7|E4 E", "A|A|D2|D2|F#m7|E|D2|E"
    cs = k.chords("|".join((i, a, a, b, s, a)))
    for w, v in (("bass", .8), ("deep", .7)):
        k.bass(p, w, cs, tuple((q / 2, .4, 1 if q in (3, 6) else 0) for q in range(8)), v)
    k.strum(p, "guitar", cs, "D..xD.u.x.D.xu..", .7, 45, 4)
    k.groove(p, range(0, 4), "x...x...x...x...", "................", "x.x.x.x.x.x.x.x.")
    k.groove(p, range(4, 44), "X.....x.X.......", "....X.......X..o", "x.x.x.x.x.x.x.x.", (3.5,))
    p.pattern("clap", "clap", list(range(4, 20)) + list(range(36, 44)), "....X.......X...")
    k.shuffle(p, range(4, 44), .5)
    for bar, how in ((3, 2), (11, 0), (19, 1), (27, 2), (35, 0), (43, 1)):
        k.fill(p, bar, how)
    k.crash(p, 4, 12, 20, 28, 36), k.rise(p, 4), k.rise(p, 20), k.rise(p, 36)
    k.arp(p, "pluck", cs[:4] + cs[20:36], .5, 74, .25, (0, 2, 1, 3, 2, 4, 1, 3)), k.pad(p, "wall", cs[4:], .45, 64)
    one = "e5:.5 >a5:1 a5:.5 b5:.5 a5:.5 e5:1 | g#5:.5 >b5:1 b5:.5 a5:.5 g#5:.5 e5:1 | a5:.5 >c#6:1 c#6:.5 b5:.5 a5:.5 c#6:1 | b5:.75 a5:.75 f#5:.5 a5:2 | e5:.5 >a5:1 a5:.5 b5:.5 a5:.5 e5:1 | g#5:.5 >b5:1 b5:.5 c#6:.5 b5:.5 g#5:1 | a5:.5 >d6:1 c#6:.5 b5:.5 a5:.5 f#5:1 | g#5:.75 a5:.75 b5:.5 >e5:1 r:1"
    mid = "c#6:1.5 b5:.5 a5:1 f#5:1 | d6:1.5 c#6:.5 a5:1 f#5:1 | e6:1.5 d6:.5 c#6:1 a5:1 | b5:3 r:1 | c#6:1.5 b5:.5 a5:1 c#6:1 | d6:1 f#6:1 e6:1 d6:1 | >d6:.5 c#6:.5 b5:.5 a5:.5 b5:1 f#5:1 | g#5:1 b5:1 >e6:2"
    solo = ("a5:.25 b5:.25 c#6:.5 e6:.5 c#6:.5 a5:.5 b5:.25 a5:.25 e5:1 | a5:.5 c#6:.5 e6:.5 a6:1 g#6:.5 e6:1 | f#6:1.5 e6:.25 d6:.25 a5:1 d6:1 | f#6:.5 e6:.5 d6:.5 a5:.5 f#5:.5 a5:.5 d6:1 | "
            "c#6:.25 b5:.25 a5:.5 c#6:.5 f#6:1 e6:.5 c#6:1 | b5:.5 e6:.5 g#6:.5 b6:1 g#6:.5 e6:1 | a6:1 f#6:.5 d6:.5 a5:.5 d6:.5 f#6:1 | e6:.5 d6:.5 b5:.5 g#5:.5 >e5:1 r:1")
    scale = "A B C# D E F# G#"
    p.tune("glass", "a5:.5 e5:.5 c#5:.5 e5:.5 a5:.5 e5:.5 b5:.5 e5:.5 | a5:.5 e5:.5 c#5:.5 e5:.5 a5:.5 e5:.5 c#6:.5 e5:.5 | a5:.5 f#5:.5 d5:.5 f#5:.5 a5:.5 f#5:.5 b5:.5 f#5:.5 | b5:.5 g#5:.5 e5:.5 g#5:.5 b5:1 r:1", 0, .7)
    for bar, v in ((4, .8), (12, .85), (36, .95)):
        p.tune("lead", one, bar, v, scoop=.5, shake=.16, legato=.86)
    p.tune("lead", k.third(one, scale), 12, .5, legato=.86), p.tune("lead", k.third(one, scale), 36, .55, legato=.86), p.tune("strings", one, 36, .6, 12)
    p.tune("strings", mid, 20, .7), p.tune("lead", mid, 20, .7, scoop=.3, shake=.16), p.tune("lead", solo, 28, .9, scoop=.7, shake=.2, legato=.9)
    k.power(p, "loud", cs[20:], ((0, 1.4), (1.5, 1.4), (3, .9)), .8)
    for c in (cs[12:20], cs[36:]):
        k.stab(p, "brass", c, (1.5, 3), .85, 69, .25)
    return p.mix()


def twolane(k):                                 # the coast road, about seven o'clock, and somebody with a saxophone
    from studio import Song
    p = Song(36, 4, 112, .06, 42)
    who, eq = desk(k, p, "bass")
    p.part("guitar", who("clean"), -5, -.6, .2, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("sax", who("sax"), 2.5, .05, .34, .2, 0, eq(160, 0, ((2200, 2, 1),)), (-8, 2.5, .01, .15), .006, 0, 0, .2, early=.02)
    p.part("keys", who("vibes"), -6, .45, .3, .2, 0, eq(180))
    p.part("strings", who("violins"), -8, .3, .45, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .15, early=.05)
    a, b = "G2|D|Em7|C2|G2|D|C2|C2 D4", "Em7|Bm7|C2|D|Em7|Bm7|C2|D4 D"
    cs = k.chords("|".join(("G2|D|Em7|C2", a, b, a, a)))
    k.bass(p, "bass", cs, ((0, .7, 0), (.75, .2, 0), (1.5, .45, 1), (2.5, .45, 0), (3, .3, 2), (3.5, .4, 4)), .8)
    k.bass(p, "deep", cs, ((0, 1.3, 0), (1.5, .8, 0), (2.5, 1.2, 0)), .6)
    k.strum(p, "guitar", cs, "D...x.u.x.U.xu..", .7, 43, 5)
    k.groove(p, range(4, 36), "X.....x...x.....", "....X.......X...", "xoxoxoxoxoxoxoxo", (), .6)
    k.shuffle(p, range(0, 36), .6), k.congas(p, range(4, 36), .55)
    for bar, how in ((3, 3), (11, 3), (19, 0), (27, 3), (35, 0)):
        k.fill(p, bar, how, .85)
    k.crash(p, 4, 20, v=.65), k.crash(p, 0, 12, 28, v=.5, what="wash"), k.rise(p, 20), k.rise(p, 4)
    k.pad(p, "wall", cs, .5, 64), k.pad(p, "keys", cs, .5, 69, .9), k.arp(p, "pluck", cs[12:20] + cs[28:], .4, 74, .25, (0, 2, 1, 3, 2, 4, 1, 3))
    one = "r:.5 d5:.5 g5:1 a5:.5 b5:1.5 | a5:1 f#5:.5 d5:2.5 | r:.5 e5:.5 g5:1 a5:.5 b5:.5 d6:1 | b5:.5 a5:.5 g5:1 e5:1 d5:1 | r:.5 d5:.5 g5:1 a5:.5 b5:1.5 | d6:1 a5:.5 f#5:1 a5:1.5 | e5:1.5 g5:.5 a5:1 c6:1 | b5:.5 a5:.5 g5:1 >a5:2"
    mid = "g5:2 b5:1 e6:1 | d6:1.5 b5:.5 f#5:2 | e5:1 g5:1 c6:1 d6:1 | a5:3 r:1 | g5:1 b5:1 e6:1.5 g6:.5 | f#6:1 d6:1 b5:2 | c6:1 b5:.5 g5:.5 e5:1 g5:1 | a5:1 g5:.5 f#5:.5 >d5:2"
    p.tune("glass", "b5:1 d6:1 g5:2 | a5:1 f#5:1 d5:2 | b5:1 g5:1 e5:2 | d6:1 c6:1 g5:2", 0, .7)
    p.tune("sax", one, 4, .75, -12, scoop=.5, shake=.14), p.tune("lead", mid, 12, .7, scoop=.3, shake=.14), p.tune("strings", k.third(mid, "G A B C D E F#"), 12, .6)
    p.tune("sax", one, 20, .85, -12, scoop=.5, shake=.14), p.tune("strings", "d6:4 | a5:4 | b5:4 | g5:4 | d6:4 | f#5:4 | e6:4 | d6:4", 20, .6)
    p.tune("lead", one, 28, .8, scoop=.4, shake=.15), p.tune("sax", k.third(one, "G A B C D E F#"), 28, .7, -12, scoop=.4), p.tune("glass", one, 28, .5, 12)
    k.power(p, "loud", cs[12:20] + cs[28:], ((0, 3.9),), .55)
    return p.mix()


def headlamp(k):                                # dark, wet, and nobody else about
    from studio import Song
    p = Song(36, 4, 108, 0, 43)
    who, eq = desk(k, p, "pick", 0, 2.)
    p.part("low", who("cellos"), -7, -.35, .4, .2, 0, eq(90), None, .008, .15, early=.05)
    p.part("bells", who("glock"), -9, .35, .4, .1, 0, eq(500))
    a, b = "Am|Am|F|G|Am|Am|F|Em7", "F|G|Am|C|F|G|E4|E"
    cs = k.chords("|".join(("Am|Am|F|G", a, b, a, b)))
    for w, v in (("deep", .85), ("bass", .6)):
        k.bass(p, w, cs, tuple((q / 4, .2, 1 if q % 4 == 2 else 0) for q in range(16) if q % 4), v)
    k.groove(p, range(4, 36), "X...x...X...x...", "....X.......X...", "..x...x...x...xo", (), .7)
    k.shuffle(p, range(4, 36), .5), p.pattern("clap", "clap", range(12, 36), "....X.......X...")
    for bar, how in ((3, 2), (11, 1), (19, 0), (27, 1), (35, 2)):
        k.fill(p, bar, how)
    k.crash(p, 4, 12, 20, 28), k.rise(p, 4), k.rise(p, 12), k.rise(p, 28, 6, .9)
    k.arp(p, "pluck", cs, .6, 70, .25, (0, 1, 2, 3, 4, 3, 2, 1)), k.pad(p, "wall", cs, .55, 62)
    one = "e5:2 a5:1.5 b5:.5 | c6:1.5 b5:.5 a5:2 | a5:1 g5:.5 f5:.5 c6:2 | b5:1.5 a5:.5 g5:1 d5:1 | e5:2 a5:1.5 b5:.5 | c6:1 e6:1 d6:1 c6:1 | a5:1 c6:1 f6:1.5 e6:.5 | d6:1 b5:1 >g5:2"
    mid = "a5:.5 c6:.5 f6:1 e6:.5 c6:.5 a5:1 | b5:.5 d6:.5 g6:1 f6:.5 d6:.5 b5:1 | c6:1.5 b5:.5 a5:2 | g5:1 c6:1 e6:2 | f6:1 e6:.5 c6:.5 a5:2 | g6:1 f6:.5 d6:.5 b5:2 | e6:2 a5:2 | g#5:1 b5:1 >e6:2"
    p.tune("lead", one, 4, .75, scoop=.4, shake=.18), p.tune("lead", mid, 12, .85, scoop=.5, shake=.18)
    p.tune("glass", one, 20, .8, 12), p.tune("lead", one, 20, .65, scoop=.4, shake=.18), p.tune("bells", "r:3 e6:.5 a6:.5 | r:4 | r:3 c6:.5 f6:.5 | r:3 b5:.5 d6:.5 | r:3 e6:.5 a6:.5 | r:4 | r:3 f6:.5 a6:.5 | r:3 e6:.5 g6:.5", 20, .6, 12)
    p.tune("lead", mid, 28, .95, scoop=.6, shake=.2), p.tune("lead", k.third(mid.replace("g#5", "g5"), "A B C D E F G").replace("g#", "g"), 28, .45), p.tune("low", "f3:4 | g3:4 | a3:4 | c3:4 | f3:4 | g3:4 | e3:4 | e3:4", 28, .8)
    p.tune("low", "f3:4 | g3:4 | a3:4 | c3:4 | f3:4 | g3:4 | e3:4 | e3:4", 12, .7)
    k.power(p, "loud", cs[12:20] + cs[28:], ((0, 1.9), (2, 1.9)), .7)
    return p.mix()


def longway(k):                                 # seven beats to the bar: it is a little longer than it needs to be
    from studio import Song
    p = Song(28, 7, 164, 0, 44)
    who, eq = desk(k, p, "pick", 0, 1.)
    p.part("guitar", who("clean"), -7, -.5, .2, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("solo", who("loud"), 0, .1, .3, .2, 0, eq(220, 7500, ((1500, 2, 1),)), None, .004, 0, 0, .22)
    p.part("strings", who("violins"), -6, .3, .4, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .15, early=.05)
    a, b = "E A|B C#m7|A2 E|B4 B", "C#m7 A2|E B|C#m7 A2|B4 B"
    cs = []
    for bar, t in enumerate("|".join(("E E|A2 A2|E E|B4 B", a, a, b, a, b, a)).split("|")):      # four, and then three
        x, y = (k.chord(c) for c in t.split())
        cs += [(bar * 7, 4) + x, (bar * 7 + 4, 3) + y]
    for w, v in (("bass", .85), ("deep", .6)):
        k.bass(p, w, cs, ((0, .45, 0), (.5, .4, 0), (1, .4, 1), (1.5, .4, 0), (2, .4, 2), (2.5, .4, 1), (3, .4, 0), (3.5, .4, 4)), v)
    hat = "x.x.x.x.x.x.x.x.x.x.x.x.x.x."
    k.groove(p, range(0, 4), "X...............X...........", "............................", hat)
    k.groove(p, range(4, 28), "X...x...X.....x.X.....x.....", "....X.......X.......X.....X.", hat, (3.5,))
    k.shuffle(p, range(4, 28), .5, "XoxoXoxoXoxoXoxoXoxoXoxoXoxo")
    for bar, how in ((3, 2), (7, 1), (11, 0), (15, 1), (19, 0), (23, 2), (27, 0)):
        k.fill(p, bar, how)
    k.crash(p, 4, 8, 12, 16, 20, 24), k.rise(p, 4), k.rise(p, 12), k.rise(p, 20)
    k.arp(p, "pluck", cs[:8] + cs[24:32] + cs[40:48], .55, 71, .25, (0, 2, 1, 3, 2, 4, 1, 3)), k.pad(p, "wall", cs, .45, 64)
    one = "e5:1 g#5:.5 b5:1.5 g#5:.5 b5:.5 >c#6:1.5 b5:.5 a5:1 | b5:1 f#5:.5 b5:1.5 c#6:.5 d#6:.5 >e6:1.5 d#6:.5 c#6:1 | c#6:1 a5:.5 e5:1.5 a5:.5 c#6:.5 >b5:1.5 g#5:.5 e5:1 | f#5:1 a5:.5 b5:2.5 >b5:1 d#6:1 f#6:1"
    mid = "c#6:2 g#5:2 a5:1.5 c#6:.5 e6:1 | b5:2 g#5:2 f#5:1.5 b5:.5 d#6:1 | e6:2 c#6:2 >a5:1.5 c#6:.5 e6:1 | f#6:2 e6:2 d#6:1.5 b5:.5 f#5:1"
    solo = ("b4:.5 e5:.5 g#5:.5 b5:1 g#5:.5 e5:1 c#5:.5 e5:.5 a5:1 c#6:1 | d#6:.5 b5:.5 f#5:.5 b5:1 d#6:.5 f#6:1 e6:1 c#6:.5 g#5:.5 c#6:1 | "
            "a5:.5 c#6:.5 e6:.5 a6:1.5 g#6:.5 e6:.5 b5:1 e6:.5 g#6:.5 b6:1 | a6:1 f#6:.5 e6:.5 b5:1 e6:1 d#6:1 b5:.5 d#6:.5 f#6:1")
    scale = "E F# G# A B C# D#"
    p.tune("lead", one, 4, .8, scoop=.5, shake=.16, legato=.88), p.tune("lead", one, 8, .85, scoop=.5, shake=.16, legato=.88), p.tune("lead", k.third(one, scale), 8, .5)
    p.tune("strings", mid, 12, .75), p.tune("lead", mid, 12, .7, scoop=.3, shake=.16), p.tune("solo", solo, 16, .9, scoop=.9, shake=.3)
    p.tune("strings", mid, 20, .8), p.tune("glass", mid, 20, .6, 12), p.tune("solo", mid, 20, .7, -12, shake=.25)
    p.tune("lead", one, 24, .95, scoop=.5, shake=.16, legato=.88), p.tune("lead", k.third(one, scale), 24, .55), p.tune("strings", one, 24, .6, 12)
    k.chug(p, "loud", cs[8:24], tuple(q / 2 for q in range(8)), .6), k.power(p, "loud", cs[24:], ((0, 1.4), (1.5, 2.3)), .8)
    return p.mix()


def front(k):                                   # gran's car again, in the garage, ticking as it cools
    from studio import Song
    p = Song(20, 4, 104, .05, 45)
    who, eq = desk(k, p, "bass", -2)
    p.part("guitar", who("clean"), -3, -.5, .25, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("keys", who("vibes"), -5, .4, .3, .2, 0, eq(180))
    p.part("strings", who("violins"), -6, .3, .45, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .15, early=.05)
    cs = k.chords("A2|D2|A2|E4|A2|E|F#m7|D2|A2|E|D2|E4 E|F#m7|D2|A2|E|F#m7|D2|Bm7|E4")
    k.bass(p, "bass", cs, ((0, 1.2, 0), (1.5, .4, 1), (2.5, .9, 0), (3.5, .4, 4)), .75), k.bass(p, "deep", cs, ((0, 2.3, 0), (2.5, 1.3, 0)), .55)
    k.strum(p, "guitar", cs, "D...d.u...U.d.u.", .65, 45, 5)
    k.groove(p, range(4, 20), "X.......x.x.....", "....X.......X...", "x.o.x.o.x.o.x.o.", (), .55), k.shuffle(p, range(0, 20), .45)
    k.fill(p, 3, 3), k.fill(p, 11, 3), k.fill(p, 19, 3), k.crash(p, 4, 12, v=.5, what="wash"), k.rise(p, 12), k.rise(p, 4)
    k.pad(p, "wall", cs, .5, 64), k.arp(p, "pluck", cs, .4, 74, .25, (0, 2, 1, 3, 2, 4, 1, 3)), k.pad(p, "keys", cs, .4, 69, .9)
    p.tune("lead", "e5:1 >a5:1.5 b5:.5 a5:.5 e5:.5 | g#5:1 >b5:1.5 a5:.5 g#5:.5 e5:.5 | a5:1 >c#6:1.5 b5:.5 a5:1 | b5:.75 a5:.75 f#5:.5 a5:2 | e5:1 >a5:1.5 b5:.5 a5:.5 e5:.5 | g#5:1 >b5:1.5 c#6:.5 b5:1 | a5:1 >d6:1.5 c#6:.5 a5:1 | b5:3 r:1", 4, .7, scoop=.4, shake=.16)
    p.tune("strings", "c#6:2 a5:1 f#5:1 | d6:2 a5:2 | e6:2 c#6:1 a5:1 | b5:4 | c#6:2 a5:1 c#6:1 | d6:1 f#6:1 e6:1 d6:1 | d6:1 b5:1 f#5:2 | a5:2 b5:2", 12, .75)
    return p.mix()


def home(k):                                    # a kettle, a chair, and somebody has left the light on
    from studio import Song
    p = Song(16, 4, 92, .08, 46)
    who, eq = desk(k, p, "bass", -4)
    p.part("piano", who("piano"), 1, -.1, .25, .3, 0, eq(60))
    p.part("strings", who("violins"), -5, .3, .45, .2, 0, eq(220), None, .008, 0, early=.05), p.part("low", who("cellos"), -7, -.3, .4, .2, 0, eq(90), None, .008, 0, early=.05)
    p.part("horns", who("horns"), -6, -.2, .4, .2, 0, eq(110), None, .008, 0, early=.04)
    cs = k.chords("A|E|F#m7|D2|A|E|D2|E4 E|F#m7|D2|A|E|F#m7|D2|E4 E|A")
    k.bass(p, "bass", cs, ((0, 1.4, 0), (1.5, .4, 2), (2, 1.3, 0), (3.5, .4, 4)), .7), k.arp(p, "piano", cs, .5, 62, .5, (0, 2, 3, 2, 1, 2, 3, 1), 1.4)
    k.groove(p, range(4, 16), "X.......X.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", (), .5), k.fill(p, 3, 3, .7), k.fill(p, 11, 3, .8), k.crash(p, 4, 12, v=.5, what="wash")
    k.pad(p, "low", cs, .5, 52), k.pad(p, "horns", cs[8:], .5, 60)
    p.tune("piano", "e5:1 >a5:1 b5:.5 a5:.5 e5:1 | g#5:1 >b5:1 a5:.5 g#5:.5 e5:1 | a5:1 >c#6:1 b5:.5 a5:.5 c#6:1 | b5:1 a5:1 a5:2 | e5:1 >a5:1 b5:.5 a5:.5 e5:1 | g#5:1 >b5:1 c#6:.5 b5:.5 g#5:1 | a5:1 >d6:1 c#6:.5 a5:.5 f#5:1 | a5:2 g#5:2", 0, .75)
    p.tune("strings", "c#6:2 a5:1 f#5:1 | d6:2 a5:2 | e6:2 c#6:1 a5:1 | b5:4 | c#6:2 a5:1 c#6:1 | d6:1 f#6:1 e6:1 d6:1 | a5:2 b5:2 | >a5:4", 8, .8)
    return p.mix()


def cold(k):                                    # a bassoon looks at the clock
    from studio import Song, eq
    from band import player as who
    p = Song(8, 4, 84, .12, 47)
    p.part("bassoon", who("bassoon"), 0, -.1, .25, .3, 0, eq(70)), p.part("clarinet", who("clarinet"), 0, .2, .3, .2, 0, eq(160), None, .006, early=.02)
    p.part("plucks", who("plucks"), -3, .35, .25, .3, 0, eq(150)), p.part("lowp", who("cellopluck"), -2, -.3, .25, .3, 0, eq(60)), p.part("glass", who("glock"), -8, .4, .4, .1, 0, eq(500))
    cs = k.chords("F#m|Bm7|F#m|C#7|D|A|Bm7|C#7")
    k.bass(p, "lowp", cs, ((0, .9, 0), (2, .9, 2)), .75, 36), k.stab(p, "plucks", cs, (1, 3), .6, 66, .3)
    p.tune("clarinet", "c#5:1.5 a4:.5 f#4:1 a4:1 | b4:1.5 c#5:.5 d5:2 | c#5:1 a4:1 f#4:1 e4:1 | f4:3 r:1 | f#4:1 a4:1 d5:1.5 c#5:.5 | c#5:1 b4:.5 a4:.5 e5:2 | d5:1 c#5:.5 b4:.5 f#4:1 b4:1 | a4:1 g#4:1 f4:2", 0, .7, 12, scoop=.3, shake=.1)
    p.tune("bassoon", "f#2:1 r:3 | b2:1 r:3 | f#2:1 r:2 a2:1 | c#3:1 r:3 | d3:1 r:3 | a2:1 r:3 | b2:1 r:3 | c#3:1 b2:.5 a2:.5 g#2:1 c#2:1", 0, .7)
    return p.mix(loud=-17, big=1.6)


def main():
    import studio
    out, which = sys.argv[1], sys.argv[2:] or NAMES
    for n in which:
        a, = globals()[n](KIT)
        studio.save(a, os.path.join(out, n + ".mp3"), 5)
        print(n, "%.1f seconds" % (len(a) / 44100), "%d KB" % (os.path.getsize(os.path.join(out, n + ".mp3")) // 1024), flush=True)


if __name__ == "__main__":
    KIT = kit()
    main()
