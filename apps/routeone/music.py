"""What plays in Route One (original): three tunes. The players and the studio
are VECTOR's (apps/vector/band.py, studio.py), and so is how they are written
down. What was made is in music/, and that goes into the game:

    VECTOR_SAMPLES=DIR music.py OUT [NAME...]      record them again
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ("title", "dugout", "cup")


def kit():
    where = os.path.join(HERE, "..", "vector")
    sys.path.insert(0, where)
    s = importlib.util.spec_from_file_location("vector_music", os.path.join(where, "music.py"))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    m.KINDS.update(m9=(0, 3, 10, 14), M9=(0, 4, 11, 14))
    m.KINDS["9"] = (0, 4, 10, 14)
    return m


def squad(k, p):
    from band import player as who
    from studio import eq
    k.rhythm(p), k.small(p, -7)
    p.part("bass", who("bass"), 0, 0, .01, .05, 0, eq(38, 5500, ((90, 2, .7), (260, -3, .8), (1300, 3, .8))), (-6, 3, .01, .12), .003, .2, .6)
    p.part("guitar", who("clean"), -7, -.6, .08, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("loudL", who("loud"), -10, -.85, .08, .15, 0, eq(120, 7000, ((400, -3, 1),))), p.part("loudR", who("loud"), -10, .85, .08, .15, 0, eq(120, 7000, ((400, -3, 1),)))
    p.part("piano", who("piano"), -4, .35, .12, .25, 0, eq(160, 0, ((400, -3, 1), (3000, 2, 1))), (-8, 2.5, .01, .12), .005)
    p.part("brass", who("trumpets"), -2, .35, .18, .3, 0, eq(220, 0, ((1800, 2, 1),)), None, .006)
    p.part("bones", who("trombones"), -4, -.35, .18, .3, 0, eq(100), None, .006)
    p.part("horn", who("trumpet"), 0, .05, .22, .25, 0, eq(220), None, .006, early=.02)
    p.part("sax", who("sax"), 0, -.1, .2, .25, 0, eq(130, 0, ((1400, 1.5, 1),)), None, .005, early=.02)
    p.part("flute", who("flute"), -1, .3, .25, .25, 0, eq(260), None, .006, early=.02)
    p.part("vibes", who("vibes"), -3, .4, .25, .2, 0, eq(170), None, .006)
    p.part("organ", who("organ"), -9, .5, .2, .2, 0, eq(200, 8000), None, .005)
    p.part("strings", who("violins"), -6, .25, .4, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .1, early=.05)
    p.part("low", who("cellos"), -9, -.35, .35, .2, 0, eq(110), None, .008, .1, early=.05)
    p.part("horns", who("horns"), -6, -.2, .35, .3, 0, eq(140), None, .008, early=.04)
    p.part("glock", who("glock"), -8, .5, .3, .1, 0, eq(500), None, .005)


SCALE = "C D E F G A B"


def title(k):                                   # ten to three, the floodlights are on for no reason, and everybody has a drum
    from studio import Song
    p = Song(52, 4, 132, .04, 94)
    squad(k, p)
    a, b = "Am7|Am7|FM7|G|Am7|Am7|FM7 G|Am7", "FM7|G|Em7|Am7|Dm7|FM7|E7|E7"
    c = "C|G|Am7|F|C|G|F G|C"
    cs = k.chords("|".join(("Am7|Am7|Am7|E7", a, a, b, c, c, a, c)))
    # the drums come in through the turnstile, one at a time
    p.pattern("hands", "tumba", range(0, 52), "X..x..X.x...X.x.", .8), p.pattern("hands", "quinto", range(1, 52), "..x.xx.x..x.xx.o", .6), p.pattern("hands", "slap", range(2, 52), "x..x..x...x.x...", .55)
    k.shuffle(p, range(0, 52), .55), p.pattern("snare", "tap", range(2, 52), "oooXooXoooXoXooX", .5, .1)
    k.groove(p, range(4, 52), "X..xX..xX..xX..x", "....X.......X..o", "x.xxx.xxx.xxx.xx", (3.5,), .5)
    for bar, how in ((3, 2), (11, 0), (19, 1), (27, 2), (35, 0), (43, 1), (51, 2)):
        k.fill(p, bar, how)
    k.crash(p, 4, 12, 20, 28, 36, 44), k.rise(p, 4, 6, .8), k.rise(p, 28, 8, .9), k.rise(p, 44, 6)
    k.bass(p, "bass", cs[4:], ((0, .6, 0), (.75, .25, 0), (1, .4, 2), (1.75, .25, 2), (2, .6, 0), (2.75, .25, 1), (3, .4, 2), (3.5, .4, 4)), .9)
    k.strum(p, "guitar", cs[4:], "D.xu.xU.D.xu.xUu", .7, 45, 4)
    k.stab(p, "piano", cs[4:], (0, .75, 1.5, 2.5, 3.25), .6, 67, .2)
    hook = ("e5:.75 e5:.25 r:.5 e5:.5 g5:.5 e5:.5 d5:.5 c5:.5 | d5:.75 c5:.25 r:.5 a4:.5 r:2 | a4:.75 c5:.25 r:.5 e5:.5 a5:1 g5:.5 e5:.5 | d5:1.5 b4:.5 g4:1 r:1 | "
            "e5:.75 e5:.25 r:.5 e5:.5 g5:.5 e5:.5 d5:.5 c5:.5 | d5:.75 c5:.25 r:.5 a4:.5 r:1 a5:1 | a5:.5 g5:.5 e5:.5 c5:.5 d5:.5 g5:.5 b5:.5 g5:.5 | a5:.75 a5:.25 r:.5 a5:.5 r:2")
    reply = "r:4 | r:2.5 a3:.5 c4:.5 d4:.5 | e4:.5 r:3.5 | r:2 g3:.5 b3:.5 d4:.5 g4:.5 | r:4 | r:2.5 a3:.5 c4:.5 d4:.5 | e4:1 r:3 | a3:.75 a3:.25 r:.5 a3:.5 r:2"
    p.tune("horn", hook, 4, .85, scoop=.2), p.tune("bones", reply, 4, .8)
    p.tune("brass", hook, 12, .85), p.tune("sax", hook, 12, .7, -12), p.tune("brass", k.third(hook, SCALE), 12, .6), p.tune("bones", reply, 12, .85)
    mid = "a5:1.5 g5:.5 f5:1 c5:1 | b5:1.5 a5:.5 g5:1 d5:1 | g5:1 b5:.5 a5:.5 g5:1 e5:1 | a5:2 r:1 a5:.5 b5:.5 | c6:1.5 a5:.5 f5:1 a5:1 | a5:1.5 g5:.5 f5:1 a5:1 | g#5:2 b5:2 | e6:2 r:2"
    p.tune("sax", mid, 20, .85, -12, scoop=.4, shake=.16), p.tune("flute", mid, 20, .55, shake=.12), p.tune("strings", k.third(mid, "A B C D E F G#"), 20, .5)
    k.pad(p, "organ", cs[20:28], .5, 64)
    # and the whole ground sings it
    song = ("g5:1 e5:.5 c5:.5 e5:1 g5:1 | g5:.5 a5:.5 g5:.5 d5:.5 b4:2 | a5:1 e5:.5 c5:.5 e5:1 a5:1 | a5:.5 c6:.5 a5:.5 f5:.5 c5:2 | "
            "g5:1 e5:.5 c5:.5 e5:1 g5:1 | g5:.5 a5:.5 b5:.5 a5:.5 g5:1 d5:1 | f5:.5 a5:.5 c6:.5 a5:.5 g5:.5 b5:.5 d6:.5 b5:.5 | c6:1.5 g5:.5 c6:1 r:1")
    for bar in (28, 36, 44):
        p.tune("brass", song, bar, .9), p.tune("horn", song, bar, .8), p.tune("strings", song, bar, .5, 0 if bar < 36 else 12)
        p.tune("bones", "c4:1 r:.5 c4:.5 e4:1 g4:1 | b3:1 r:.5 b3:.5 d4:1 g4:1 | a3:1 r:.5 a3:.5 c4:1 e4:1 | f3:1 r:.5 f3:.5 a3:1 c4:1 | c4:1 r:.5 c4:.5 e4:1 g4:1 | b3:1 r:.5 b3:.5 d4:1 g4:1 | f3:.5 a3:.5 c4:1 g3:.5 b3:.5 d4:1 | e4:1.5 g3:.5 c4:1 r:1", bar, .8)
        k.power(p, "loud", cs[sum(1 for q in cs if q[0] < bar * 4):sum(1 for q in cs if q[0] < (bar + 8) * 4)], ((0, 1.4), (1.5, 1.4), (3, .9)), .75)
    for bar in (28, 44):
        p.tune("brass", k.third(song, SCALE), bar, .6)
    p.tune("glock", song, 44, .55, 12)
    p.pattern("clap", "clap", range(28, 52), "X...X...X.X.X...", .8)
    return p.mix()


def dugout(k):                                  # for choosing by: a flask of tea, and a pitch with the sun on it
    from studio import Song
    p = Song(40, 4, 104, .12, 95)
    squad(k, p)
    a, b = "Dm9|G9|CM9|Am7|Dm9|G9|CM9|E7", "FM7|Em7|Dm7|CM7|FM7|Em7|D7|G7"
    cs = k.chords("|".join((a, a, b, a, b)))
    k.bass(p, "bass", cs, ((0, .7, 0), (1.5, .3, 0), (1.75, .25, 1), (2.5, .4, 2), (3.25, .25, 3), (3.5, .4, 4)), .9)
    k.groove(p, range(2, 40), "X.....x..xX.....", "....X..o.o..X...", "x.xxx.xxx.xxx.xx", (), .5)
    k.congas(p, range(0, 40), .7), k.shuffle(p, range(0, 40), .5)
    k.strum(p, "guitar", cs, "..x.D..u..x.D.xu", .65, 50, 4), k.stab(p, "piano", cs, (.5, 1.75, 3.25), .5, 66, .35)
    for bar, how in ((1, 3), (7, 1), (15, 3), (23, 1), (31, 0), (39, 3)):
        k.fill(p, bar, how, .7)
    one = ("r:.5 a5:.5 f5:.5 e5:.5 d5:1 r:1 | r:.5 b5:.5 a5:.5 f5:.5 e5:.5 d5:.5 r:1 | g5:1.5 e5:.5 d5:1 b4:1 | c5:2 r:2 | "
           "r:.5 a5:.5 f5:.5 e5:.5 d5:1 f5:1 | r:.5 b5:.5 a5:.5 b5:.5 d6:1 b5:1 | g5:1.5 b5:.5 g5:1 e5:1 | g#5:2 r:2")
    mid = "c6:1.5 a5:.5 f5:1 a5:1 | b5:1.5 g5:.5 e5:1 g5:1 | a5:1.5 f5:.5 d5:1 f5:1 | g5:2 e5:1 c5:1 | c6:1.5 a5:.5 f5:1 a5:1 | b5:1.5 d6:.5 b5:1 g5:1 | a5:1 f#5:.5 a5:.5 d6:1 c6:1 | b5:1.5 a5:.5 g5:1 r:1"
    p.tune("vibes", one, 0, .5), p.tune("sax", one, 8, .8, -12, scoop=.4, shake=.14), p.tune("vibes", k.third(one, SCALE), 8, .35)
    p.tune("flute", mid, 16, .8, shake=.14), p.tune("horn", k.third(mid, SCALE), 16, .45), k.pad(p, "strings", cs[16:24] + cs[32:], .4, 67)
    p.tune("sax", "a3:.5 c4:.5 d4:.5 f4:1 d4:.5 c4:.5 a3:.5 | b3:.5 d4:.5 f4:1 g4:.5 f4:.5 d4:1 | e4:.5 g4:.5 b4:1 g4:.5 e4:.5 d4:1 | c4:1.5 a3:.5 r:2 | d4:.5 f4:.5 a4:1 c5:.5 a4:.5 f4:1 | g4:.5 b4:.5 d5:1 b4:.5 g4:.5 f4:1 | e4:1 g4:.5 e4:.5 d4:1 c4:1 | b3:1 d4:1 e4:1 g#4:1", 24, .85, scoop=.5, shake=.16)
    p.tune("vibes", one, 24, .4)
    p.tune("flute", mid, 32, .75, shake=.14), p.tune("horn", mid, 32, .6, scoop=.2), p.tune("brass", "r:2.5 f5:.25 f5:.25 r:1 | r:2.5 e5:.25 e5:.25 r:1 | r:2.5 d5:.25 d5:.25 r:1 | r:2.5 c5:.25 c5:.25 r:1 | r:2.5 f5:.25 f5:.25 r:1 | r:2.5 e5:.25 e5:.25 r:1 | r:2.5 d5:.25 d5:.25 r:1 | r:2 d5:.5 f5:.5 r:1", 32, .6)
    return p.mix(loud=-16)


def cup(k):                                     # up the steps, mind the scarf, and do not drop it
    from studio import Song
    p = Song(28, 4, 96, 0, 96)
    squad(k, p)
    a, b = "D|A|Bm7|G|D|A|G A|D", "G|A|F#m7|Bm7|Em7|G|A4|A"
    cs = k.chords("|".join(("D|G A|D|A", a, b, a)))
    k.groove(p, range(4, 28), "X.......X.x.....", "....X.......X...", "x.x.x.x.x.x.x.x.", (), .5)
    k.bass(p, "bass", cs, ((0, 1.4, 0), (1.5, .45, 2), (2, 1.4, 0), (3.5, .45, 4)), .85), k.pad(p, "organ", cs, .5, 62), k.pad(p, "horns", cs, .5, 57)
    k.power(p, "loud", cs[5:], ((0, 1.9), (2, 1.9)), .7), k.stab(p, "piano", cs[5:], (0, 1, 2, 3), .55, 66, .8)
    for bar, how in ((3, 2), (11, 0), (19, 2), (27, 0)):
        k.fill(p, bar, how)
    k.crash(p, 0, 4, 12, 20), k.rise(p, 4, 6, .9), k.rise(p, 20, 8, .9)
    for bar in (0, 2, 4, 12, 20):
        for q, v in ((0, 1), (.75, .7), (1, .9)):
            p.play("thud", "big", bar * 4 + q, 0, v)
    fan = "a4:.25 a4:.25 a4:.5 d5:1 f#5:1 a5:1 | b5:1.5 a5:.5 a5:2 | a4:.25 a4:.25 a4:.5 d5:1 f#5:1 d5:1 | e5:3 a4:1"
    p.tune("brass", fan, 0, .95), p.tune("brass", k.third(fan, "D E F# G A B C#"), 0, .7), p.tune("bones", fan, 0, .8, -12)
    one = ("f#5:1.5 e5:.5 d5:1 a5:1 | a5:1.5 g5:.5 e5:2 | f#5:1.5 e5:.5 d5:1 b5:1 | b5:1.5 a5:.5 g5:2 | f#5:1.5 e5:.5 d5:1 a5:1 | c#6:1.5 b5:.5 a5:1 e5:1 | g5:1 b5:1 a5:1 c#6:1 | d6:3 r:1")
    mid = "b5:1.5 a5:.5 g5:1 d5:1 | c#6:1.5 b5:.5 a5:1 e5:1 | a5:1.5 c#6:.5 a5:1 f#5:1 | d6:1.5 c#6:.5 b5:1 f#5:1 | g5:1 b5:1 e6:1 d6:1 | b5:1.5 a5:.5 g5:1 b5:1 | a5:2 d6:2 | c#6:2 e6:2"
    p.tune("horn", one, 4, .85, shake=.1), p.tune("strings", one, 4, .6), p.tune("low", "d3:4 | c#3:4 | b2:4 | g2:4 | d3:4 | c#3:4 | g2:2 a2:2 | d3:4", 4, .6)
    p.tune("strings", mid, 12, .75), p.tune("horn", k.third(mid, "D E F# G A B C#"), 12, .6), p.tune("sax", mid, 12, .6, -12, shake=.12)
    p.tune("brass", one, 20, .95), p.tune("horn", one, 20, .8), p.tune("strings", one, 20, .8, 12), p.tune("brass", k.third(one, "D E F# G A B C#"), 20, .65), p.tune("bones", one, 20, .8, -12), p.tune("glock", one, 20, .6, 12)
    p.pattern("clap", "clap", range(20, 28), "....X.......X...", .9)
    return p.mix()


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
