"""What plays in Must Be This Tall (original): two tunes. The players and the
studio are VECTOR's (apps/vector/band.py, studio.py), and so is how they are
written down. What was made is in music/, and that goes into the game:

    VECTOR_SAMPLES=DIR music.py OUT [NAME...]      record them again
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ("front", "prom")


def kit():
    where = os.path.join(HERE, "..", "vector")
    sys.path.insert(0, where)
    s = importlib.util.spec_from_file_location("vector_music", os.path.join(where, "music.py"))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    m.KINDS.update(dim=(0, 3, 6, 9), M9=(0, 4, 11, 14))
    m.KINDS["9"] = (0, 4, 10, 14)
    m.KINDS["m9"] = (0, 3, 10, 14)
    return m


def up(chords, n):                              # somebody changes gear
    names = ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
    flat = {"Bb": "A#", "Eb": "D#", "Ab": "G#", "Db": "C#"}
    out = []
    for bar in chords.split("|"):
        row = []
        for c in bar.split():
            k = 2 if c[1:2] in ("#", "b") else 1
            row.append(names[(names.index(flat.get(c[:k], c[:k])) + n) % 12] + c[k:])
        out.append(" ".join(row))
    return "|".join(out)


def pier(k, p):                                 # the town band, and the organ out of the middle of the gallopers
    from band import player as who
    from studio import eq
    k.rhythm(p, -2, 0, 1.5), k.small(p, -12)
    p.part("bass", who("bass"), -2, 0, .05, .1, 0, eq(40, 4200, ((95, 2, .7), (280, -3, .8))), (-6, 3, .01, .12), .005)
    p.part("tuba", who("tuba"), -1, -.1, .15, .3, 0, eq(40, 3000), None, .006)
    p.part("organ", who("organ"), 0, -.12, .18, .2, 0, eq(180, 0, ((500, -2, .8), (2600, 1.5, 1))), (-8, 2, .02, .2), .004)
    p.part("pipes", who("organ"), -9, .4, .2, .2, 0, eq(150, 7000), None, .004)
    p.part("glock", who("glock"), -8, .55, .3, .1, 0, eq(500), None, .006)
    p.part("flute", who("flute"), -1, .45, .25, .25, 0, eq(240), None, .006, early=.02)
    p.part("clarinet", who("clarinet"), 0, .3, .2, .25, 0, eq(150), None, .006, early=.02)
    p.part("vibes", who("vibes"), -3, .4, .25, .2, 0, eq(170), None, .006)
    p.part("marimba", who("marimba"), -3, -.5, .2, .2, 0, eq(120), None, .005)
    p.part("piano", who("piano"), -6, -.3, .15, .25, 0, eq(110, 0, ((400, -2, 1),)), None, .006)
    p.part("guitar", who("clean"), -7, .5, .12, .2, 0, eq(120, 0, ((250, -2, 1), (3000, 2, 1))), (-8, 2.5, .01, .1), .006)
    p.part("brass", who("trumpets"), -3, .35, .2, .3, 0, eq(220, 0, ((1800, 2, 1),)), None, .006)
    p.part("horn", who("trumpet"), -3, .2, .2, .3, 0, eq(200), None, .006, early=.02)
    p.part("bones", who("trombones"), -3, -.4, .2, .3, 0, eq(90), None, .006)
    p.part("slide", who("trombone"), 0, -.35, .2, .3, 0, eq(80), None, .006, early=.02)
    p.part("sax", who("sax"), -1, .1, .2, .25, 0, eq(130, 0, ((1400, 1.5, 1),)), None, .005, early=.02)
    p.part("plucks", who("plucks"), -3, .2, .25, .25, 0, eq(160), None, .006)
    p.part("strings", who("violins"), -6, .2, .4, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .1, early=.05)


def front(k):                                   # all aboard: the gallopers start to turn, and do not stop until somebody is sick
    from studio import Song
    p = Song(50, 4, 156, .1, 91)
    pier(k, p)
    a = "C|C|G7|G7|G7|G7|C|G7|C|C7|F|F#dim|C|A7|D7 G7|C"
    b = "Am|E7|Am|Am|Dm|Am|B7|E7|F|C|E7|Am|D7|D7|G7|G7"
    last = up(a, 2)
    cs = k.chords("|".join(("G7|G7", a, b, last)))
    k.bass(p, "tuba", cs, ((0, .55, 0), (2, .55, 2)), .85, 34), k.bass(p, "bass", cs, ((0, .7, 0), (2, .7, 2)), .6)
    k.stab(p, "pipes", cs[2:], (1, 3), .7, 64, .28), k.stab(p, "piano", cs[2:], (1, 3), .5, 62, .22)
    k.stab(p, "bones", cs[18:], (1, 3), .55, 55, .22)
    for bars in (range(2, 18), range(18, 33), range(34, 50)):
        k.groove(p, bars, "X.......X.......", "....x..o....x.oo", "x...x...x...x...", (), .5)
    p.pattern("snare", "roll", (0,), "X...............", .7), p.pattern("snare", "roll", (33,), "X...............", .8)
    k.shuffle(p, range(18, 50), .35)
    for bar, how in ((1, 2), (9, 1), (17, 0), (25, 1), (32, 2), (41, 1), (49, 0)):
        k.fill(p, bar, how, .85)
    k.crash(p, 2, 10, 18, 26, 34, 42, v=.6)
    # the organ gets its breath
    p.tune("organ", "g4:.25 b4:.25 d5:.25 f5:.25 g5:.25 f5:.25 d5:.25 b4:.25 g4:.25 b4:.25 d5:.25 f5:.25 g5:.25 f5:.25 d5:.25 b4:.25 | g4:.5 a4:.5 b4:.5 c5:.5 d5:.5 e5:.5 f5:.5 f#5:.5", 0, .8)
    p.tune("slide", "g2:3 r:1 | g2:1 r:1 g3:1 r:1", 0, .7)
    one = ("g5:.5 e5:.5 c5:.5 e5:.5 g5:1 c6:1 | b5:.5 c6:.5 b5:.5 a5:.5 g5:1 r:1 | f5:.5 d5:.5 b4:.5 d5:.5 f5:1 b5:1 | a5:.5 b5:.5 a5:.5 g5:.5 f5:1 r:1 | "
           "f5:.5 f#5:.5 g5:1 d5:1 f5:1 | e5:.5 f5:.5 d5:1 b4:1 g4:1 | c5:.5 d5:.5 e5:.5 g5:.5 c6:1 g5:1 | g5:.25 g5:.25 g5:.5 a5:.5 g5:.5 f5:.5 d5:.5 b4:.5 d5:.5 | "
           "g5:.5 e5:.5 c5:.5 e5:.5 g5:1 c6:1 | bb5:.5 c6:.5 bb5:.5 a5:.5 g5:1 e5:1 | a5:.5 f5:.5 c5:.5 f5:.5 a5:1 c6:1 | eb6:.5 d6:.5 c6:.5 a5:.5 f#5:1 a5:1 | "
           "g5:.5 e5:.5 c5:.5 e5:.5 g5:1 c6:1 | c#6:.5 bb5:.5 a5:.5 g5:.5 e5:1 a5:1 | d6:.5 c6:.5 a5:.5 f#5:.5 g5:.5 a5:.5 b5:.5 d6:.5 | c6:1 g5:.5 g5:.5 c6:1 r:1")
    under = "e4:1 c4:1 e4:1 g4:1 | g4:1 f4:1 e4:1 r:1 | d4:1 b3:1 d4:1 f4:1 | f4:1 e4:1 d4:1 r:1 | b3:1 d4:1 g4:1 f4:1 | d4:1 f4:1 g4:1 b3:1 | e4:1 g4:1 e4:1 c4:1 | d4:1 f4:1 g4:1 f4:1"
    p.tune("organ", one, 2, .85), p.tune("organ", one, 2, .4, 12), p.tune("glock", one, 10, .5)
    p.tune("clarinet", under, 2, .7), p.tune("slide", under, 10, .6, -12)
    low = ("a3:1.5 b3:.5 c4:1 a3:1 | b3:1 g#3:1 e3:1 r:1 | a3:.5 c4:.5 e4:1 a4:1 e4:1 | c4:1 a3:1 r:2 | d4:1.5 e4:.5 f4:1 d4:1 | c4:1 b3:.5 c4:.5 a3:1 r:1 | b3:.5 d#4:.5 f#4:1 a4:1 f#4:1 | e4:1 g#4:1 b4:1 r:1 | "
           "c4:1.5 a3:.5 f4:1 c4:1 | e4:1.5 c4:.5 g3:1 r:1 | e4:.5 f4:.5 e4:.5 d4:.5 c4:.5 b3:.5 g#3:1 | a3:1 c4:1 e4:1 r:1 | f#4:1.5 d4:.5 a3:1 c4:1 | a4:1 f#4:1 d4:1 r:1 | g3:1 b3:1 d4:1 f4:1 | g4:1 r:3")
    p.tune("slide", low, 18, .95, scoop=.4, shake=.1), p.tune("sax", low, 18, .6), p.tune("horn", low, 26, .6, 12)
    p.tune("organ", "r:4 | r:2 b5:.25 c6:.25 b5:.25 g#5:.25 e5:.5 r:.5 | r:4 | r:2 a5:.25 b5:.25 c6:.25 b5:.25 a5:.5 e5:.5 | r:4 | r:2 e6:.25 d6:.25 c6:.25 b5:.25 a5:.5 r:.5 | r:4 | r:2 b5:.25 c6:.25 b5:.25 g#5:.25 e5:.5 r:.5 | "
           "r:2 a5:.5 c6:.5 f5:.5 a5:.5 | r:2 g5:.5 c6:.5 e5:.5 g5:.5 | r:4 | r:2 a5:.25 b5:.25 c6:.25 d6:.25 e6:.5 r:.5 | r:2 c6:.5 a5:.5 f#5:.5 a5:.5 | r:2 d6:.5 c6:.5 a5:.5 f#5:.5 | b5:.5 d6:.5 b5:.5 g5:.5 f5:.5 g5:.5 b5:.5 d6:.5 | a5:.5 b5:.5 c#6:.5 d6:.5 e6:.5 e5:.5 f#5:.5 g#5:.5", 18, .8)
    k.stab(p, "plucks", cs[18:26], (1, 2.5, 3), .6, 64, .2)
    for w, v, o in (("organ", .85, 2), ("organ", .45, 14), ("glock", .5, 2), ("flute", .55, 14), ("clarinet", .6, 2), ("brass", .6, -10)):
        p.tune(w, one, 34, v, o)
    p.tune("slide", under + " | " + "e4:1 c4:1 g3:1 c4:1 | e4:1 g4:1 bb4:1 c4:1 | f4:1 a4:1 c4:1 f4:1 | f#4:1 a4:1 c4:1 eb4:1 | g4:1 e4:1 c4:1 g3:1 | a3:1 c#4:1 e4:1 g4:1 | f#4:1 d4:1 g4:1 f4:1 | e4:1 g3:1 c4:1 r:1", 34, .8, 2, scoop=.5)
    k.pad(p, "strings", cs[42:], .4, 68)
    return p.mix()


def prom(k):                                    # a deckchair, a flask, and nobody has lost the children yet
    from studio import Song
    p = Song(64, 4, 106, .08, 92)
    pier(k, p)
    a, b, c = "GM7|E7|Am7|D7|Bm7|E7|Am7|D7", "CM7|Cm7|Bm7|E7|Am7|D7|GM7|G7", "Em7|Em7|A7|A7|Am7|Am7|D7|D7"
    end = "GM7|E7|Am7|D7|Bm7|E7|Am7 D7|GM7"
    cs = k.chords("|".join((a, end, b, a, c, c, b, end)))
    k.bass(p, "bass", cs, ((0, 1.3, 0), (1.5, .45, 2), (2, 1.3, 2), (3.5, .45, 4)), .8)
    k.strum(p, "guitar", cs, "D..dU.d.D..dU.du", .6, 46, 5)
    k.groove(p, range(4, 32), "X.....x.X.....x.", "................", "x.x.x.x.x.x.x.x.", (), .35)
    k.groove(p, range(32, 64), "X.....x.X.....x.", "....o.......o...", "x.xxx.x.x.xxx.x.", (), .4)
    p.pattern("snare", "rim", range(8, 32), "x..x..x...x..x..", .5), p.pattern("snare", "rim", range(40, 64), "x..x..x...x..x..", .5)
    k.congas(p, range(8, 64), .5), k.shuffle(p, range(0, 64), .45)
    for bar in (15, 31, 47, 63):
        k.fill(p, bar, 3, .55)
    k.pad(p, "pipes", cs[8:24] + cs[48:], .45, 64, .95), k.stab(p, "piano", cs[24:48], (.5, 1.5, 3), .45, 65, .3)
    k.arp(p, "marimba", cs[:16], .4, 67, .5, (0, 2, 1, 3, 2, 1, 3, 2), .8), k.arp(p, "marimba", cs[32:48], .42, 67, .25, (0, 2, 3, 2, 1, 3, 4, 3), .8)
    k.pad(p, "strings", cs[16:24] + cs[40:56], .4, 67)
    one = ("b4:1 d5:.5 g5:1 f#5:.5 d5:1 | e5:1.5 d5:.5 g#4:2 | c5:1 e5:.5 a5:1 g5:.5 e5:1 | f#5:.5 e5:.5 c5:1 a4:2 | d5:1 f#5:.5 a5:1 f#5:.5 d5:1 | g#5:1 b5:.5 g#5:.5 e5:2 | ")
    open_, shut = "c6:.5 b5:.5 a5:1 g5:.5 e5:.5 c5:1 | d5:.5 f#5:.5 a5:1 c6:1 r:1", "c6:.5 b5:.5 a5:1 f#5:.5 e5:.5 d5:1 | b4:.5 d5:.5 g5:2 r:1"
    mid = "e5:1.5 g5:.5 b5:1 g5:1 | eb5:1.5 g5:.5 bb5:1 g5:1 | d5:1 f#5:1 a5:1 b5:1 | g#5:.5 f#5:.5 e5:1 d5:1 b4:1 | c5:.5 e5:.5 a5:1.5 g5:.5 e5:1 | f#5:1 a5:.5 c6:1 a5:.5 f#5:1 | b5:2 a5:1 g5:1 | f5:1.5 d5:.5 b4:2"
    p.tune("vibes", one + open_, 0, .55)
    p.tune("clarinet", one + shut, 8, .8, scoop=.3, shake=.14), p.tune("flute", mid, 16, .8, shake=.14), p.tune("clarinet", k.third(mid, "G A B C D E F#"), 20, .45)
    p.tune("organ", one + open_, 24, .5), p.tune("vibes", one + open_, 24, .4, 12)
    low = "e4:.5 g4:.5 b4:1 d5:.5 b4:.5 g4:1 | e4:1 r:3 | e4:.5 g4:.5 c#5:1 e5:.5 c#5:.5 a4:1 | g4:1 r:3 | a4:.5 c5:.5 e5:1 g5:.5 e5:.5 c5:1 | a4:1 r:3 | d5:.5 c5:.5 a4:1 f#4:1 a4:1 | c5:1 d5:1 e5:1 f#5:1"
    say = "r:4 | r:1 b5:.5 d6:.5 e6:.5 d6:.5 b5:1 | r:4 | r:1 a5:.5 c#6:.5 e6:.5 c#6:.5 a5:1 | r:4 | r:1 c6:.5 e6:.5 g6:.5 e6:.5 c6:1 | r:4 | r:4"
    p.tune("sax", low, 32, .85, scoop=.5, shake=.16), p.tune("flute", say, 32, .6, shake=.12), p.tune("sax", low, 40, .85, scoop=.5, shake=.16), p.tune("glock", say, 40, .45), p.tune("plucks", say, 40, .6, -12)
    p.tune("horn", mid, 48, .6, shake=.1), p.tune("flute", mid, 48, .6), p.tune("glock", "r:2 b5:.5 g5:.5 r:1 | r:2 bb5:.5 g5:.5 r:1 | r:2 a5:.5 f#5:.5 r:1 | r:4 | r:2 a5:.5 e5:.5 r:1 | r:2 c6:.5 a5:.5 r:1 | r:4 | r:4", 48, .4)
    p.tune("clarinet", one + shut, 56, .75, scoop=.3, shake=.14), p.tune("vibes", one + shut, 56, .5), p.tune("organ", one + shut, 56, .3)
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
