"""What plays in Bedpan Alley (original): two tunes. The players and the studio
are VECTOR's (apps/vector/band.py, studio.py), and so is how they are written
down. What was made is in music/, and that goes into the game:

    VECTOR_SAMPLES=DIR music.py OUT [NAME...]      record them again
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ("front", "rounds")


def kit():
    where = os.path.join(HERE, "..", "vector")
    sys.path.insert(0, where)
    s = importlib.util.spec_from_file_location("vector_music", os.path.join(where, "music.py"))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    m.KINDS["dim"] = (0, 3, 6, 9)
    return m


def ward(k, p):                                 # the staff band: everybody on their lunch hour
    from band import player as who
    from studio import eq
    k.rhythm(p, -3, 0, 1.6), k.small(p, -12)
    p.part("bass", who("bass"), 0, 0, .05, .1, 0, eq(40, 4200, ((95, 2, .7), (280, -3, .8))), (-6, 3, .01, .12), .005)
    p.part("tuba", who("tuba"), -3, -.1, .15, .3, 0, eq(40, 3000), None, .006)
    p.part("bassoon", who("bassoon"), 1, -.35, .2, .25, 0, eq(70), None, .006, early=.02)
    p.part("clarinet", who("clarinet"), 1, .3, .2, .25, 0, eq(150), None, .006, early=.02)
    p.part("flute", who("flute"), 0, .45, .25, .25, 0, eq(240), None, .006, early=.02)
    p.part("sax", who("sax"), 0, .1, .2, .25, 0, eq(130, 0, ((1400, 1.5, 1),)), None, .005, early=.02)
    p.part("vibes", who("vibes"), -3, .4, .25, .2, 0, eq(170), None, .006)
    p.part("marimba", who("marimba"), -2, -.5, .2, .2, 0, eq(120), None, .005)
    p.part("glock", who("glock"), -10, .55, .3, .1, 0, eq(500), None, .006)
    p.part("piano", who("piano"), -4, -.25, .15, .25, 0, eq(110, 0, ((400, -2, 1),)), None, .006)
    p.part("guitar", who("clean"), -9, .6, .1, .25, 0, eq(190, 0, ((3000, 2, 1),)), (-8, 3, .01, .1), .006)
    p.part("brass", who("trumpets"), -5, .35, .2, .3, 0, eq(220, 0, ((1800, 2, 1),)), None, .006)
    p.part("bones", who("trombones"), -5, -.4, .2, .3, 0, eq(90), None, .006)
    p.part("plucks", who("plucks"), -3, .2, .25, .25, 0, eq(160), None, .006)
    p.part("strings", who("violins"), -6, .2, .4, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .1, early=.05)


def front(k):                                   # somebody is running down a corridor with a trolley, and it has one bad wheel
    from studio import Song
    p = Song(44, 4, 138, .16, 71)
    ward(k, p)
    i, a, b, s = "F|D7|Gm7|C7", "F|F|Bb|Bdim|F|D7|Gm7|C7", "Dm|A7|Dm|G7|Bb|Bdim|F|C7", "Bb|Bdim|F|D7|Gm7|C7|F Dm7|Gm7 C7"
    cs = k.chords("|".join((i, a, a, b, a, s)))
    k.bass(p, "bass", cs, ((0, .8, 0), (1, .8, 2), (2, .8, 1), (3, .7, 4)), .8)
    k.bass(p, "tuba", cs[4:20] + cs[28:], ((0, .5, 0), (2, .5, 2)), .6, 34)
    k.stab(p, "piano", cs, (1, 2.5), .55, 64, .22), k.stab(p, "guitar", cs[4:], (1, 3), .6, 67, .12)
    k.groove(p, range(4, 44), "X.......x.......", "....x.......x..o", "x...x..xx...x..x", (), .6)
    k.groove(p, range(2, 4), "X.......x.......", "................", "x...x..xx...x..x", (), .5)
    k.shuffle(p, range(12, 44), .4)
    for bar, how in ((3, 2), (11, 3), (19, 1), (27, 0), (35, 1), (43, 2)):
        k.fill(p, bar, how, .85)
    k.crash(p, 4, 20, 28, 36, v=.6)
    p.tune("bassoon", "f2:.5 r:.5 a2:.5 r:.5 c3:.5 a2:.5 f2:.5 r:.5 | f#2:.5 r:.5 a2:.5 r:.5 c3:.5 a2:.5 f#2:.5 r:.5 | g2:.5 r:.5 bb2:.5 r:.5 d3:.5 bb2:.5 g2:.5 bb2:.5 | c3:.5 r:.5 g2:.5 r:.5 c2:1 r:1", 0, .8)
    one = ("r:.5 c5:.5 f5:.5 a5:.5 >g#5:.5 a5:1 f5:.5 | c5:.5 d5:.5 c5:.5 a4:.5 >c5:1.5 r:.5 | r:.5 d5:.5 f5:.5 bb5:.5 >a5:.5 bb5:1 f5:.5 | g#5:.5 f5:.5 d5:.5 b4:.5 >d5:1.5 r:.5 | "
           "r:.5 c5:.5 f5:.5 a5:.5 c6:1 a5:.5 f5:.5 | f#5:.5 a5:.5 c6:.5 a5:.5 >f#5:1 d5:1 | bb5:.5 a5:.5 g5:.5 d5:.5 f5:1 e5:.5 d5:.5 | e5:.5 g5:.5 bb5:.5 g5:.5 ")
    ends = ("c5:.5 c#5:.5 d5:.5 e5:.5", ">f5:.5 r:1.5")
    p.tune("clarinet", one + ends[0], 4, .8, scoop=.4, shake=.12), p.tune("marimba", one + ends[0], 4, .5)
    p.tune("clarinet", one + ends[1], 12, .8, scoop=.4, shake=.12), p.tune("flute", one + ends[1], 12, .6, 12), p.tune("vibes", one + ends[1], 12, .45)
    answer = "r:3 a3:.5 c4:.5 | >f4:1 r:3 | r:3 bb3:.5 d4:.5 | >f4:.5 d4:.5 b3:1 r:2 | r:3 a3:.5 f3:.5 | >f#3:1 r:3 | r:2 g3:.5 bb3:.5 d4:1 | c4:1 r:3"
    p.tune("bassoon", answer, 4, .75), p.tune("bones", answer, 12, .55), p.tune("bassoon", answer, 28, .75)
    p.tune("sax", "d5:1.5 a4:.5 f4:1 a4:1 | c#5:1.5 a4:.5 e4:1 g4:1 | f4:.5 a4:.5 d5:1 f5:.5 e5:.5 d5:1 | b4:1 d5:.5 f5:.5 >d5:2 | d5:.5 f5:.5 bb5:1 a5:.5 bb5:.5 f5:1 | g#5:1.5 f5:.5 d5:1 b4:1 | c5:.5 f5:.5 a5:1 c6:.5 a5:.5 f5:1 | g5:1 e5:1 >c5:1 r:1", 20, .85, scoop=.6, shake=.18)
    p.tune("glock", "r:3 a5:.5 d6:.5 | r:3 g5:.5 c#6:.5 | r:3 a5:.5 f6:.5 | r:3 b5:.5 f6:.5 | r:4 | r:4 | r:4 | r:2 c6:.5 bb5:.5 g5:.5 e5:.5", 20, .6)
    k.pad(p, "strings", cs[20:28], .5, 66), k.stab(p, "plucks", cs[20:28], (0, 1.5, 3), .6, 62, .2)
    for w, v, up in (("clarinet", .75, 0), ("brass", .7, 0), ("flute", .6, 12)):
        p.tune(w, one + ends[1], 28, v, up, scoop=.3)
    k.stab(p, "brass", cs[36:], (1.5, 3.5), .75, 67, .2), k.stab(p, "bones", cs[36:], (1.5, 3.5), .7, 55, .2)
    last = "f5:.5 bb5:.5 d6:1 bb5:.5 f5:.5 d5:1 | f5:.5 b5:.5 d6:1 b5:.5 g#5:.5 f5:1 | c6:1 a5:.5 f5:.5 c5:1 f5:1 | a5:.5 f#5:.5 c6:1 a5:1 f#5:1 | bb5:.5 g5:.5 d5:.5 g5:.5 bb5:.5 a5:.5 g5:1 | e5:.5 g5:.5 c6:1 bb5:.5 g5:.5 e5:1 | f5:.5 r:.5 a4:.5 r:.5 d5:.5 r:.5 f4:.5 r:.5 | g4:.5 a4:.5 bb4:.5 b4:.5 >c5:1 r:1"
    p.tune("clarinet", last, 36, .85, scoop=.4, shake=.12), p.tune("vibes", last, 36, .6), p.tune("strings", last, 36, .5, 12)
    return p.mix()


def rounds(k):                                  # nine o'clock, clean floors, and nothing has gone wrong yet
    from studio import Song
    p = Song(64, 4, 112, .04, 72)
    ward(k, p)
    a = "FM7|FM7|Gm7|C7|Am7|D7|Gm7|C7"
    b = "BbM7|Bdim|Am7|D7|Gm7|C7|FM7|F7"
    c = "Dm7|Dm7|Am7|Am7|BbM7|BbM7|Gm7|C7"
    cs = k.chords("|".join((a, a, b, a, c, c, b, a)))
    k.bass(p, "bass", cs, ((0, 1.3, 0), (1.5, .45, 2), (2, 1.3, 2), (3.5, .45, 0)), .75)
    k.strum(p, "guitar", cs, "D..u..d...U.d...", .6, 48, 4)
    k.groove(p, range(4, 64), "X.....x.X.....x.", "................", "x.x.x.x.x.x.x.x.", (), .4)
    for bars in (range(0, 32), range(40, 64)):
        p.pattern("snare", "rim", bars, "x..x..x...x..x..", .6)
    k.congas(p, range(8, 64), .5), k.shuffle(p, range(0, 64), .45)
    for bar in (15, 31, 47, 63):
        k.fill(p, bar, 3, .6)
    k.stab(p, "piano", cs[8:], (.5, 1.5, 3), .42, 65, .3)
    k.arp(p, "marimba", cs[:16], .42, 65, .5, (0, 2, 1, 3, 2, 1, 3, 2), .8), k.arp(p, "marimba", cs[32:48], .45, 65, .25, (0, 2, 3, 2, 1, 3, 4, 3), .8)
    k.pad(p, "strings", cs[16:24] + cs[40:56], .42, 66)
    one = ("c5:1.5 a4:.5 e5:1 c5:1 | d5:.5 c5:.5 a4:1 f4:2 | bb4:1.5 g4:.5 d5:1 bb4:1 | c5:.5 bb4:.5 g4:1 e4:2 | e5:1.5 c5:.5 g5:1 e5:1 | f#5:.5 e5:.5 d5:1 a4:2 | bb4:.5 d5:.5 f5:1 e5:.5 d5:.5 bb4:1 | ")
    mid = "d5:1 f5:.5 a5:1 f5:.5 d5:1 | d5:1 f5:.5 g#5:1 f5:.5 d5:1 | c5:1 e5:.5 g5:1 e5:.5 c5:1 | a5:1.5 f#5:.5 d5:2 | bb5:1 a5:.5 g5:1 f5:.5 d5:1 | e5:1 g5:.5 bb5:1 a5:.5 g5:1 | a5:2 c6:1 a5:1 | eb5:1 f5:1 a5:2"
    p.tune("vibes", one + "c5:1 e5:1 g5:2", 8, .7), p.tune("flute", one + "c5:1 bb4:.5 g4:.5 a4:2", 24, .75, 12, shake=.14), p.tune("vibes", one + "c5:1 bb4:.5 g4:.5 a4:2", 24, .45)
    p.tune("flute", mid, 16, .75, shake=.14), p.tune("clarinet", k.third(mid, "F G A Bb C D E"), 16, .5)
    low = "r:.5 d4:.5 f4:.5 a4:.5 c5:1 a4:1 | r:.5 d4:.5 f4:.5 a4:.5 d5:1.5 c5:.5 | r:.5 c4:.5 e4:.5 g4:.5 b4:1 a4:1 | g4:.5 e4:.5 c4:1 e4:2 | r:.5 bb3:.5 d4:.5 f4:.5 a4:1 g4:1 | f4:.5 d4:.5 f4:1 bb4:2 | r:.5 g4:.5 bb4:.5 d5:.5 f5:1 d5:1 | e5:1 c5:1 g4:1 r:1"
    p.tune("clarinet", low, 32, .8, scoop=.4, shake=.14), p.tune("sax", low, 40, .8, scoop=.5, shake=.16), p.tune("flute", low, 40, .45, 12)
    p.tune("bassoon", "r:4 | r:3 a2:.5 c3:.5 | r:4 | r:2 a2:1 e2:1 | r:4 | r:3 bb2:.5 f2:.5 | r:4 | c3:1 bb2:1 g2:1 e2:1", 32, .7)
    p.tune("sax", mid, 48, .8, scoop=.5, shake=.16), p.tune("glock", "r:3 a5:.5 f5:.5 | r:3 g#5:.5 f5:.5 | r:3 g5:.5 e5:.5 | r:3 f#5:.5 d5:.5 | r:3 bb5:.5 g5:.5 | r:3 g5:.5 e5:.5 | r:3 a5:.5 c6:.5 | r:4", 48, .5)
    p.tune("vibes", one + "c5:1 bb4:.5 g4:.5 a4:2", 56, .65), p.tune("clarinet", one + "c5:1 bb4:.5 g4:.5 a4:2", 56, .5, scoop=.3)
    return p.mix(loud=-17)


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
