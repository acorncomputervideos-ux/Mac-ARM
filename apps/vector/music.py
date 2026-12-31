"""The music of VECTOR: Beyond the Grid (original): one for each world, two for
what stands in the way, and a small tune of five notes - VECTOR's - that turns
up in all of them. Here are the notes; band.py has the players, studio.py the
studio. What it made is in music/, and that is what goes into the game:

    VECTOR_SAMPLES=DIR music.py OUT [NAME...]      record them again
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
KINDS = {"": (0, 4, 7), "7": (0, 4, 7, 10), "M7": (0, 4, 7, 11), "2": (0, 4, 7, 14), "4": (0, 5, 7), "m": (0, 3, 7), "m7": (0, 3, 7, 10), "m2": (0, 3, 7, 14), "5": (0, 7)}
# VECTOR's own tune: up a fifth, a skip, and straight back for another go
HOOK = "d5:.5 >a5:.75 f#5:.75 a5:.5 b5:.5 a5:1"
# in the order of game.h: (its name, how many recordings of it there are, one on top of the other)
TUNES = (("title", 1), ("isles", 1), ("works", 1), ("kingdom", 1), ("core", 1), ("boss", 3), ("null", 3), ("ending", 1), ("quiet", 1), ("film", 1), ("runaway", 1))


def chord(s):
    from studio import SEMI
    k = 2 if s[1:2] in ("#", "b") else 1
    return (SEMI[s[0].lower()] + (s[1:2] == "#") - (s[1:2] == "b" and k == 2)) % 12, KINDS[s[k:]]


def chords(text, beats=4, bar=0):               # (which beat, how long, its root, what is on it)
    out = []
    for k, t in enumerate(text.split("|")):
        cs = t.split()
        for j, c in enumerate(cs):
            out.append(((bar + k) * beats + j * beats / len(cs), beats / len(cs)) + chord(c))
    return out


def near(root, ks, mid):                        # the notes of a chord, close about `mid`
    return sorted(mid - 6 + (root + k - mid + 6) % 12 for k in ks)


def third(text, scale, by=-2):                  # the same tune, so many steps of the scale away
    from studio import note
    names = ("c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b")
    steps = [o * 12 + s for o in range(11) for s in sorted(chord(x)[0] for x in scale.split())]
    out = []
    for w in text.split():
        if w == "|" or w[0] == "r":
            out.append(w)
            continue
        p, d = w.split(":")
        m = note(p.lstrip(">"))
        k = min(range(len(steps)), key=lambda i: abs(steps[i] - m))
        q = steps[k + by]
        out.append("%s%s%d:%s" % (">" * (p[0] == ">"), names[q % 12], q // 12 - 1, d))
    return " ".join(out)


def pad(p, who, cs, vel=.5, mid=62, keep=1.02):
    for b, d, root, ks in cs:
        for m in near(root, ks, mid):
            p.play(who, m, b, d * keep, vel)


def bass(p, who, cs, rhythm, vel=.8, low=28):   # rhythm: (where in the bar, how long, which of the chord: 0 root 1 octave 2 fifth 3 third 4 just under the next)
    for i, (b, d, root, ks) in enumerate(cs):
        lo, after = low + (root - low) % 12, low + (cs[(i + 1) % len(cs)][2] - low) % 12
        for at, ln, w in rhythm:
            if at < d:
                p.play(who, (lo, lo + 12, lo + 7 if lo + 7 <= low + 17 else lo - 5, lo + ks[1], after - 1 if after > lo - 7 else after + 11)[w], b + at, ln, vel * (1 if at % 1 == 0 else .88))


def strum(p, who, cs, text, vel=.7, low=43, strings=5, spread=.011):
    """sixteen to a bar: D and U down and up, d and u gently, x with the hand flat on the strings"""
    text = text.replace(" ", "")
    for b, d, root, ks in cs:
        lo, v = low + (root - low) % 12, []
        for o in range(3):
            v += [lo + 12 * o + k % 12 for k in sorted(x % 12 for x in ks)]
        v = [v[0]] + v[2:]                      # the way a hand would have it: a fifth above the root, not a third
        v = v[:strings]
        for i, c in enumerate(text):
            at = i * 4 / len(text) if len(text) > 12 else i * p.beats / len(text)
            if at >= d or c in ".-":
                continue
            ring = next((j for j in range(1, len(text)) if text[(i + j) % len(text)] not in ".-"), 4) * 4 / len(text)
            ns = v if c in "Dd" else v[1:][::-1]
            for j, m in enumerate(ns):
                p.play(who, m, b + at + j * spread / p.spb, .06 if c == "x" else ring * .97, vel * dict(D=1, U=.8, d=.55, u=.45, x=.5)[c] * (1 - .05 * j))


def power(p, who, cs, hits, vel=.85, low=36, top=True):     # roots, fifths and an amplifier; twice, one at each side
    for side in ("L", "R"):
        for b, d, root, _ in cs:
            lo = low + (root - low) % 12
            for at, ln in hits:
                if at < d:
                    for m in (lo, lo + 7, lo + 12)[:3 if top else 2]:
                        p.play(who + side, m, b + at, ln, vel)


def chug(p, who, cs, at, vel=.6, low=36, ln=.16):
    for side in ("L", "R"):
        for b, d, root, _ in cs:
            for q in at:
                if q < d:
                    for m in (0, 7):
                        p.play(who + side, low + (root - low) % 12 + m, b + q, ln, vel * (1 if q % 1 == 0 else .75))


def arp(p, who, cs, vel=.55, mid=72, step=.25, order=(0, 1, 2, 3, 2, 1), hold=.9, notes=3):
    for b, d, root, ks in cs:
        ns = near(root, ks[:notes], mid)
        ns = ns + [n + 12 for n in ns]
        for k in range(int(round(d / step))):
            q = b + k * step
            p.play(who, ns[order[int(round(q / step)) % len(order)]], q, step * hold, vel * (1.15 if k % 4 == 0 else .85))


def stab(p, who, cs, at, vel=.8, mid=67, ln=.3):
    for b, d, root, ks in cs:
        for q in at:
            if q < d:
                for m in near(root, ks[:4], mid):
                    p.play(who, m, b + q, ln, vel)


def fill(p, bar, how=0, vel=.95):               # the last half of a bar, round the drums; and the one after it
    b = bar * p.beats + p.beats - 2
    for q, w, v in ((((0, "snare", .7), (.25, "snare", .5), (.5, "high", .8), (.75, "high", .7), (1, "low", .9), (1.25, "low", .75), (1.5, "snare", .95), (1.75, "low", .9)),
                     ((0, "snare", .8), (.5, "snare", .55), (.75, "snare", .75), (1, "high", .85), (1.25, "high", .7), (1.5, "low", .95), (1.75, "low", .8)),
                     ((0, "tap", .5), (.25, "tap", .55), (.5, "tap", .6), (.75, "snare", .6), (1, "snare", .7), (1.25, "snare", .75), (1.5, "snare", .9), (1.75, "snare", 1)),
                     ((1, "high", .8), (1.25, "high", .65), (1.5, "low", .9), (1.75, "low", .85)))[how]):
        p.play("snare" if w in ("snare", "tap") else "toms", w, b + q, 0, vel * v)


def crash(p, *bars, v=.8, what="crash"):
    for bar in bars:
        p.play("cymbals", what, bar * p.beats, 0, v)


def rise(p, bar, beats=4, v=.7):                # it is all about to happen, at this bar
    p.play("air", "swell", bar * p.beats - beats, beats, v)


def rhythm(p, kick=0., stem=0, dry=1.):         # the drummer; each thing with a microphone of its own
    from band import player as who
    from studio import eq
    kit, drum = who("kit"), who("drum")
    p.part("kick", drum, 1 + kick, 0, .01, .1, stem, eq(34, 0, ((62, 2, .5), (320, -4, .8), (3200, 3, .8))), None, .002)
    p.part("thud", who("perc"), -9 + kick, 0, .02, .2, stem, eq(45, 2600, ((300, -4, .8),)), None, .002)
    p.part("snare", kit, 0, .05, .07 * dry, .35, stem, eq(120, 0, ((200, 3, .5), (800, -3, .7), (4500, 3, .9))), (-7, 3, .012, .12), .003)
    p.part("crack", drum, -5, -.03, .05 * dry, .25, stem, eq(140, 11000), None, .003)
    p.part("hats", kit, -11, .32, .03, .15, stem, eq(420, 0, ((9000, 2, 1),)), None, .004)
    p.part("toms", kit, -1, -.15, .1, .4, stem, eq(65, 0, ((110, 4, .6), (450, -5, .8), (3500, 3, .9))), (-6, 2.5, .01, .15), .004)
    p.part("cymbals", kit, -9, -.25, .1, .1, stem, eq(350, 0, ((8000, 2, 1),)), None, .004)
    p.part("air", drum, -10, 0, .2, .1, stem)


def groove(p, bars, k, s, h, open_=(), hv=.8):  # what the drummer does; the kick and the snare have both the real one and the other
    for b in bars:
        p.pattern("kick", "kick", (b,), k)
        p.pattern("thud", "big", (b,), k, .8, .12)
        p.pattern("snare", "snare", (b,), s.replace("o", "."))
        p.pattern("snare", "tap", (b,), s.replace("X", ".").replace("x", "."), 1.1)
        p.pattern("crack", "crack", (b,), s.replace("o", "."))
        p.pattern("hats", "hat", (b,), h, hv, .05)
        for q in open_:
            p.play("hats", "open", b * p.beats + q, .3, .75)


def small(p, db=-9, stem=0):                    # shakers and hands
    from band import player as who
    from studio import eq
    p.part("shaker", who("perc"), db - 2, -.45, .05, .2, stem, eq(900), None, .005)
    p.part("hands", who("perc"), db + 3, .45, .1, .35, stem, eq(110, 0, ((300, -2, 1),)), None, .006)
    p.part("clap", who("perc"), db + 2, .12, .12, .4, stem, eq(500, 0), None, .006)


def shuffle(p, bars, v=.7, text="XoxoXoxo Xoxoxoxo"):
    t = text.replace(" ", "")
    p.pattern("shaker", "shake", bars, "".join(c if i % 2 == 0 else "." for i, c in enumerate(t)), v, .09)
    p.pattern("shaker", "back", bars, "".join(c if i % 2 else "." for i, c in enumerate(t)), v, .09)


def congas(p, bars, v=.75):
    p.pattern("hands", "slap", bars, "..x...o...x...o.", v)
    p.pattern("hands", "conga", bars, "......x.......x.", v), p.pattern("hands", "tumba", bars, "X.......x..x....", v)
    p.pattern("hands", "quinto", bars, "...o.....o...x..", v)


def title():                                    # it has been asleep for two hundred and fifty years, and would like to dance
    from band import player as who
    from studio import Song, eq
    p = Song(36, 4, 126, 0, 11)
    rhythm(p), small(p)
    p.part("bass", who("bass"), 0, 0, .01, .05, 0, eq(38, 5500, ((90, 2, .7), (260, -3, .8), (1300, 3, .8))), (-6, 3, .01, .12), .003, .25, .6)
    p.part("deep", who("deep"), -9, 0, .01, 0, 0, eq(35, 1500), None, .002, .3)
    p.part("guitar", who("clean"), -7, -.62, .08, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("pluck", who("zip"), -10, .55, .22, .1, 0, eq(260, 9000), None, .004, .25, 0, .3)
    p.part("lead", who("lead"), 1.5, 0, .2, .08, 0, eq(260, 9500, ((1200, 1.5, 1), (3000, 1, 1))), None, .004, .1, 0, .22)
    p.part("bells", who("glock"), -5, .3, .35, .1, 0, eq(500), None, .004)
    p.part("strings", who("violins"), -6, .3, .4, .2, 0, eq(220, 0, ((2800, 2, 1),)), None, .008, .15, early=.05)
    p.part("low", who("cellos"), -9, -.35, .35, .2, 0, eq(110), None, .008, .15, early=.05)
    p.part("brass", who("trumpets"), -5, .4, .2, .3, 0, eq(230, 0, ((1800, 2, 1),)), None, .006)
    p.part("bones", who("trombones"), -7, -.3, .2, .3, 0, eq(120), None, .006)
    p.part("tune", who("trumpet"), 0, -.12, .25, .25, 0, eq(240), None, .006, early=.02)
    p.part("wall", who("wall"), -14, 0, .35, 0, 0, eq(300, 7000), None, .003, .45)
    p.part("loudL", who("loud"), -10, -.85, .08, .15, 0, eq(120, 7000, ((400, -3, 1),))), p.part("loudR", who("loud"), -10, .85, .08, .15, 0, eq(120, 7000, ((400, -3, 1),)))
    a, a2, b = "D|A|Bm7|G2", "D|A|Bm7|G2 A4", "G2|A|F#m7|Bm7|G2|A|D|A4 A"
    cs = chords("|".join((a, a, a2, a, a2, b, a, a2)))
    riff = ((0, .45, 0), (.75, .2, 0), (1.5, .4, 1), (2, .3, 0), (2.5, .2, 0), (2.75, .2, 3), (3, .3, 2), (3.5, .4, 4))
    bass(p, "bass", cs, riff), bass(p, "deep", cs[4:], ((0, .6, 0), (1.5, .4, 0), (2.5, .4, 0), (3.5, .3, 0)), .8)
    strum(p, "guitar", cs, "..x.D.xu..x.D.xu", .75, 45, 4)
    groove(p, range(2, 4), "x.......x.......", "................", "x.x.x.x.x.x.x.x.")
    groove(p, range(4, 36), "X..x....x.x.....", "....X..o.o..X..o", "x.xox.xox.xox.xo", (3.5,))
    shuffle(p, range(0, 36)), p.pattern("clap", "clap", range(0, 36), "....X.......X...")
    congas(p, list(range(0, 4)) + list(range(20, 28)), .6)
    for bar, how in ((3, 2), (11, 0), (19, 1), (27, 2), (35, 0)):
        fill(p, bar, how)
    crash(p, 4, 12, 20, 28), crash(p, 0, 8, 16, 24, 32, v=.5, what="splash"), rise(p, 4), rise(p, 20), rise(p, 28, 6, .9)
    arp(p, "pluck", cs[:20] + cs[-9:], .5, 74, .25, (0, 2, 1, 3, 2, 4, 1, 3))
    one = HOOK + " | e5:.5 >a5:.75 e5:.75 c#5:.5 e5:.5 a4:1 | d5:.5 >b5:.75 f#5:.75 b5:.5 c#6:.5 d6:1 | b5:.5 a5:.5 g5:.5 f#5:.5 g5:1 r:1 | "
    two = HOOK + " | e5:.5 >a5:.75 e5:.75 c#5:.5 e5:.5 a5:1 | d6:.5 c#6:.5 b5:.5 a5:.5 b5:.5 f#5:1.5 | g5:.5 f#5:.5 e5:.5 d5:.5 >e5:1 r:1"
    end = HOOK + " | e5:.5 >a5:.75 e5:.75 c#5:.5 e5:.5 a5:1 | b5:.5 >d6:.5 b5:.5 a5:.5 g5:.5 b5:1.5 | a5:.5 c#6:.5 e6:.5 c#6:.5 >a5:1 r:1"
    p.tune("bells", "d5:.5 a5:.75 f#5:.75 a5:.5 b5:.5 a5:1 | r:4 | d5:.5 b5:.75 f#5:.75 b5:.5 c#6:.5 d6:1 | r:4", 0, .6, 12)
    p.tune("lead", one + two, 4, .8, scoop=.6, shake=.16, legato=.86)
    p.tune("lead", one + end, 12, .85, scoop=.6, shake=.16, legato=.86), p.tune("bells", one + end, 12, .6, 12)
    p.tune("strings", "f#5:2 d5:2 | e5:2 c#5:2 | f#5:2 b4:2 | d5:4 | f#5:2 a5:2 | e5:2 a5:2 | g5:2 d6:2 | e6:2 c#6:2", 12, .6), p.tune("low", "d3:4 | c#3:4 | b2:4 | g2:4 | d3:4 | c#3:4 | b2:4 | g2:2 a2:2", 12, .6)
    mid = "b5:1.5 g5:.5 d5:1 g5:1 | c#6:1.5 a5:.5 e5:1 a5:1 | a5:.5 c#6:.5 a5:.5 f#5:.5 c#5:1 f#5:1 | >d6:1.5 c#6:.5 b5:1 f#5:1 | b5:.5 >d6:1 b5:.5 g5:1 d5:1 | c#6:.5 >e6:1 c#6:.5 a5:1 e5:1 | " + HOOK + " | e5:.5 c#5:.5 e5:.5 a5:.5 >c#6:1 r:1"
    p.tune("tune", mid, 20, .75, scoop=.3), p.tune("strings", third(mid, "D E F# G A B C#"), 20, .55), pad(p, "wall", cs[-18:], .5, 66)
    p.tune("bells", "r:3 b5:.5 d6:.5 | r:3 c#6:.5 e6:.5 | r:4 | r:3 d6:.5 f#6:.5 | r:3 b5:.5 d6:.5 | r:3 c#6:.5 e6:.5 | r:4 | r:4", 20, .5)
    p.tune("lead", one + end, 28, .95, scoop=.7, shake=.18, legato=.86), p.tune("lead", third(one + end, "D E F# G A B C#"), 28, .5, legato=.86), p.tune("bells", one + end, 28, .65, 12)
    p.tune("strings", "a5:4 | a5:4 | f#5:2 b5:2 | d6:2 b5:2 | a5:4 | c#6:4 | d6:4 | e6:4", 28, .7), p.tune("low", "d3:4 | c#3:4 | b2:4 | g2:4 | d3:4 | c#3:4 | b2:4 | g2:2 a2:2", 28, .7)
    power(p, "loud", cs[-9:], ((0, 1.4), (1.5, 1.9), (3.5, .45)), .8)
    for c in (cs[12:20], cs[-9:]):
        stab(p, "brass", c, (1.5, 2.25), .85, 69, .22), stab(p, "bones", c, (1.5, 2.25), .8, 55, .22)
    return p.mix()


def isles():                                    # a tune to whistle, on something that floats
    from band import player as who
    from studio import Song, eq
    p = Song(40, 4, 116, .12, 12)
    rhythm(p, -3), small(p, -5)
    p.part("bass", who("bass"), 0, 0, .02, .08, 0, eq(38, 3200, ((95, 2, .7), (300, -3, .8), (900, 2, .8))), (-6, 3, .01, .14), .005, .12, .4)
    p.part("spanish", who("spanish"), -5, -.55, .12, .3, 0, eq(150, 0, ((350, -3, .8), (4000, 2, 1))), (-6, 2, .01, .12), .007)
    p.part("other", who("clean"), -10, .6, .15, .3, 0, eq(200, 0, ((400, -3, .8),)), None, .007)
    p.part("marimba", who("marimba"), 0, .1, .22, .25, 0, eq(120, 0, ((2600, 3, 1.1),)), None, .006)
    p.part("vibes", who("vibes"), -9, .4, .35, .15, 0, eq(200), None, .007)
    p.part("flute", who("flute"), -3, -.2, .4, .2, 0, eq(260, 0, ((3500, 2, 1),)), None, .008, 0, 0, .15, early=.05)
    p.part("clarinet", who("clarinet"), -5, .25, .3, .25, 0, eq(170), None, .008, early=.05)
    p.part("harp", who("harp"), -8, .5, .4, .15, 0, eq(180), None, .008)
    p.part("plucks", who("plucks"), -7, .35, .3, .3, 0, eq(180), None, .008), p.part("cellos", who("cellopluck"), -8, -.3, .25, .3, 0, eq(80), None, .008)
    p.part("strings", who("violins"), -9, .35, .45, .2, 0, eq(230), None, .01, early=.06), p.part("violas", who("violas"), -11, -.35, .45, .2, 0, eq(170), None, .01, early=.06)
    p.part("bells", who("glock"), -12, -.3, .4, .1, 0, eq(600), None, .006)
    a, b = "G2|C2|D|G|G2|C2|D|G", "Em7|CM7|G2|D|Em7|CM7|Am7|D4 D"
    cs = chords("|".join((a, a, b, "C2|G|C2|G|C2|Bm7|Am7|D", a)))
    way = ((0, .7, 0), (1.5, .4, 0), (2, .6, 2), (3, .4, 1), (3.5, .4, 4))
    bass(p, "bass", cs, way, .8)
    strum(p, "spanish", cs, "D..uD.xu.uD.D.xu", .7, 43, 5, .014), strum(p, "other", cs[8:24] + cs[-8:], "....x.......x.u.", .6, 55, 4)
    groove(p, list(range(8, 24)) + list(range(32, 40)), "X.....x.x.....x.", "....x..o....x..o", "................")
    groove(p, range(0, 8), "x.......x.....x.", "................", "................")
    p.pattern("snare", "stick", range(0, 32), "......x.....x...", .55)
    shuffle(p, range(0, 40), .8), congas(p, range(0, 40), .8)
    p.pattern("hands", "bongo", list(range(8, 16)) + list(range(24, 40)), "x.oxo.x.x.oxo.xo", .5), p.pattern("clap", "clap", list(range(16, 24)) + list(range(32, 40)), "....x.......x...", .8)
    fill(p, 15, 3), fill(p, 23, 0, .8), fill(p, 31, 2, .8), fill(p, 39, 3, .8), crash(p, 16, 32, v=.6), crash(p, 0, 8, 24, v=.45, what="wash"), p.play("shaker", "chimes", 94, 0, .5), p.play("shaker", "chimes", 30, 0, .4)
    one = "b4:.5 d5:.5 >g5:1 d5:.5 e5:.5 d5:1 | c5:.5 e5:.5 >g5:1 e5:.5 d5:.5 c5:1 | d5:.5 f#5:.5 >a5:1 f#5:.5 e5:.5 d5:1 | "
    whole = one + "b4:.5 c5:.5 d5:1 r:2 | " + one + ">g5:1 g5:.5 f#5:.5 g5:1 r:1"
    p.tune("marimba", whole, 0, .8, legato=.7), p.tune("marimba", whole, 0, .5, -12, .7)
    p.tune("marimba", whole, 8, .85, legato=.7), p.tune("marimba", third(whole, "G A B C D E F#"), 8, .55, legato=.7)
    p.tune("flute", "r:3 g5:.5 a5:.5 | b5:1 g5:1 e5:1 g5:1 | a5:1.5 b5:.5 a5:1 f#5:1 | g5:1 b5:.5 a5:.5 g5:2 | r:3 g5:.5 a5:.5 | b5:1 c6:1 b5:1 g5:1 | a5:1 f#5:1 d5:1 f#5:1 | g5:3 r:1", 8, .65, scoop=.25)
    mid = "e5:.5 g5:.5 >b5:1 a5:.5 g5:.5 e5:1 | e5:.5 g5:.5 >c6:1 b5:.5 a5:.5 g5:1 | d5:.5 g5:.5 >b5:1 a5:.5 g5:.5 d5:1 | a5:1 f#5:.5 a5:.5 d5:2 | e5:.5 g5:.5 >b5:1 a5:.5 g5:.5 e5:1 | e5:.5 g5:.5 >c6:1 b5:.5 a5:.5 g5:1 | a5:.5 b5:.5 >c6:1 b5:.5 a5:.5 e5:1 | f#5:.5 g5:.5 a5:1 >d6:1 r:1"
    p.tune("clarinet", mid, 16, .75, scoop=.3), p.tune("flute", mid, 16, .55, 12), p.tune("cellos", "e3:1 r:1 b3:1 r:1 | c3:1 r:1 g3:1 r:1 | g2:1 r:1 d3:1 r:1 | d3:1 r:1 a3:1 r:1 | e3:1 r:1 b3:1 r:1 | c3:1 r:1 g3:1 r:1 | a2:1 r:1 e3:1 r:1 | d3:1 r:1 d3:1 r:1", 16, .7)
    arp(p, "harp", cs[16:33], .5, 74, .5, (0, 2, 1, 3)), pad(p, "strings", cs[16:33], .45, 71), pad(p, "violas", cs[16:33], .45, 62)
    # the tide goes out: hands, a marimba, and somebody answering
    p.tune("marimba", "g4:.5 c5:.5 e5:.5 g5:1 e5:.5 c5:1 | g4:.5 b4:.5 d5:.5 g5:1 d5:.5 b4:1 | " * 2 + "g4:.5 c5:.5 e5:.5 g5:1 e5:.5 c5:1 | f#4:.5 b4:.5 d5:.5 f#5:1 d5:.5 b4:1 | e4:.5 a4:.5 c5:.5 e5:1 c5:.5 a4:1 | f#4:.5 a4:.5 d5:.5 f#5:.5 a5:1 r:1", 24, .7, legato=.7)
    p.tune("vibes", "r:2 >g5:.5 a5:.5 b5:1 | d6:2 r:2 | r:2 >g5:.5 a5:.5 b5:1 | g5:2 r:2 | r:2 >g5:.5 a5:.5 c6:1 | b5:1.5 a5:.5 f#5:2 | r:1 e5:.5 g5:.5 a5:1 c6:1 | d6:3 r:1", 24, .7)
    p.tune("marimba", whole, 32, .95, legato=.7), p.tune("marimba", whole, 32, .7, 12, .7), p.tune("bells", whole, 32, .5, 12), p.tune("flute", third(whole, "G A B C D E F#", 2), 32, .5, legato=.8)
    p.tune("strings", "d5:4 | e5:4 | f#5:4 | g5:2 b5:2 | d6:4 | e6:4 | d6:2 c6:2 | b5:3 r:1", 32, .55), stab(p, "plucks", cs[-8:], (.5, 1.5, 2.5, 3.5), .7, 67, .2)
    return p.mix(big=1.7)


def works():                                    # a production line with a good left foot
    from band import player as who
    from studio import Song, eq
    p = Song(40, 4, 118, 0, 13)
    rhythm(p, 1, dry=.6), small(p, -8)
    p.part("bass", who("pick"), 1, 0, .01, .05, 0, eq(38, 5200, ((85, 2, .7), (280, -3, .8), (1600, 4, .8))), (-6, 4, .008, .1), .003, .2, 1.4)
    p.part("deep", who("growl"), -8, 0, .02, 0, 0, eq(38, 2400), None, .002, .3)
    for s, at in (("L", -.88), ("R", .88)):
        p.part("loud" + s, who("loud"), -4, at, .04, .22, 0, eq(95, 6200, ((380, -4, 1), (2300, 2, .8))), None, .006)
    p.part("iron", who("perc"), -9, .5, .3, .5, 0, eq(300, 9000), None, .004), p.part("iron2", who("perc"), -12, -.55, .3, .5, 0, eq(300, 8000), None, .004)
    p.part("sax", who("sax"), 0, -.08, .18, .35, 0, eq(150, 0, ((700, -1, 1), (2600, 3, 1))), (-6, 2, .01, .15), .008, 0, .8, .14, early=.03)
    p.part("saxes", who("saxes"), -5, .35, .12, .35, 0, eq(170, 0, ((2400, 2, 1),)), None, .006)
    p.part("brass", who("trumpets"), -4, .3, .18, .35, 0, eq(230, 0, ((1900, 2, 1),)), None, .006), p.part("bones", who("trombones"), -4, -.3, .18, .35, 0, eq(90), None, .006), p.part("tuba", who("tuba"), -8, 0, .1, .3, 0, eq(45), None, .006)
    p.part("tune", who("trumpet"), -2, .15, .25, .3, 0, eq(230), None, .007, early=.02)
    p.part("clean", who("clean"), -9, .6, .08, .3, 0, eq(230, 0, ((400, -3, .8), (3000, 4, .9))), (-8, 3, .01, .08), .005)
    p.part("zip", who("zip"), -11, -.5, .2, .1, 0, eq(300, 8000), None, .003, .3, 0, .35)
    a, b = "Am|Am|F|G|Am|Am|F|E", "Dm|Am|F|E|Dm|Am|E|E7"
    cs = chords("|".join((a, a, b, "Am|Am|Am|Am|F|F|G|E7", a)))
    p_line = "a1:.5 a1:.25 a2:.25 r:.5 a1:.5 c2:.5 d2:.25 d#2:.25 e2:.5 g1:.5 | "
    low = {"a": p_line, "f": "f1:.5 f1:.25 f2:.25 r:.5 f1:.5 a1:.5 c2:.25 d2:.25 c2:.5 f1:.5 | ", "g": "g1:.5 g1:.25 g2:.25 r:.5 g1:.5 b1:.5 d2:.25 e2:.25 d2:.5 g#1:.5 | ", "e": "e1:.5 e1:.25 e2:.25 r:.5 e1:.5 g#1:.5 b1:.25 d2:.25 b1:.5 g#1:.5 | ", "d": "d2:.5 d2:.25 d2:.25 r:.5 d2:.5 f1:.5 a1:.25 c2:.25 a1:.5 g#1:.5 | "}
    walk = "aafgaafe" * 2 + "dafedaee" + "aaaaffge" + "aafgaafe"
    text = "".join(low[c] for c in walk).rstrip(" |")
    p.tune("bass", text, 0, .85, legato=.8), p.tune("deep", text, 0, .7, legato=.7)
    groove(p, list(range(0, 24)) + list(range(32, 40)), "X..x..x.X..x....", "....X..o.o..X..o", "x.x.x.xox.x.x.xo", (3.5,), .9)
    groove(p, range(24, 32), "X.......X.......", "............x...", "x...x...x...x...", (), .6)
    p.pattern("iron", "anvil", range(0, 40), "..x....x..x....x", .6), p.pattern("iron2", "brake", range(0, 40), "x..o..x...x..o..", .6), p.pattern("iron", "anvil2", range(3, 40, 4), "............X...", .8)
    p.pattern("clap", "clap", list(range(8, 24)) + list(range(32, 40)), "....X.......X...", .9), shuffle(p, range(8, 40), .5, "oxoxoxox oxoxoxox")
    for bar, how in ((7, 3), (15, 0), (23, 1), (31, 2), (39, 0)):
        fill(p, bar, how)
    crash(p, 0, 8, 16, 32), rise(p, 8), rise(p, 32, 8, .9)
    chug(p, "loud", cs[:8], (0, .5, .75, 1.5, 2, 2.5, 2.75, 3.5), .75), power(p, "loud", cs[8:16] + cs[-8:], ((0, .7), (.75, .2), (1.5, .45), (2, .45), (2.75, .2), (3.25, .7)), .85), power(p, "loud", cs[16:24], ((0, 1.9), (2, 1.4), (3.5, .45)), .85)
    strum(p, "clean", cs[8:24] + cs[-8:], "..x.D.x...x.Dxux", .7, 57, 4)
    riff = "a4:.5 c5:.5 >e5:.5 d5:.5 r:.5 c5:.5 a4:.5 g4:.5 | a4:.5 c5:.5 >e5:.5 g5:.5 r:.5 >e5:1 r:.5 | "
    tune = riff + "f5:.5 e5:.5 c5:.5 a4:.5 r:.5 c5:.5 >f5:.5 e5:.5 | >d5:1 b4:1 g4:1 r:1 | " + riff + "f5:.5 e5:.5 c5:.5 a4:.5 r:.5 c5:.5 f5:.5 >a5:.5 | >g#5:1 e5:1 b4:1 r:1"
    p.tune("sax", tune, 0, .85, legato=.86, scoop=.7, shake=.25), p.tune("sax", tune, 8, .85, legato=.86, scoop=.7, shake=.25), p.tune("tune", tune, 8, .6, legato=.7)
    p.tune("brass", "r:2.5 e5:.5 >a5:1 | r:2.5 e5:.5 >c6:1 | r:2.5 c5:.5 >f5:1 | r:1 b5:.5 g5:.5 >d5:1 r:1 | r:2.5 e5:.5 >a5:1 | r:2.5 e5:.5 >c6:1 | >a5:1 f5:1 c5:1 r:1 | >b5:1 g#5:1 e5:1 r:1", 8, .85, legato=.7)
    b = "f5:1.5 a5:.5 d5:1 f5:1 | e5:1.5 a5:.5 c5:1 e5:1 | f5:.5 g5:.5 >a5:1 c6:1 a5:1 | g#5:2 e5:2 | f5:1.5 a5:.5 d5:1 f5:1 | e5:1.5 a5:.5 >c6:1 a5:1 | b5:1 g#5:1 e5:1 g#5:1 | b5:1 >d6:1 e5:1 r:1"
    p.tune("tune", b, 16, .85, scoop=.3, shake=.1), p.tune("bones", third(b, "A B C D E F G", -2), 16, .7, -12), p.tune("sax", third(b, "A B C D E F G", -2), 16, .7)
    stab(p, "bones", cs[8:16] + cs[-8:], (0, .75, 3.25), .85, 53, .3), stab(p, "tuba", [(x, d, r, (0,)) for x, d, r, k in cs[8:24] + cs[-8:]], (0, 2), .8, 40, .5)
    arp(p, "zip", cs[24:32], .55, 69, .25, (0, 2, 3, 1, 4, 2, 3, 5)), chug(p, "loud", cs[28:32], (0, .5, 1, 1.5, 2, 2.5, 3, 3.5), .8)
    p.tune("sax", "r:1 e4:.5 g4:.5 >a4:2 | r:1 c5:.5 d5:.5 >e5:1 c5:1 | r:.5 e5:.5 g5:.5 >a5:1 g5:.5 e5:1 | d5:.5 c5:.5 >a4:2 r:1 | r:1 c5:.5 e5:.5 >f5:1.5 e5:.5 | c5:.5 a4:.5 >c5:2 r:1 | d5:.5 g5:.5 b5:.5 >d6:1.5 b5:1 | >g#5:1 b5:1 e5:1 r:1", 24, .85, scoop=.9, shake=.3)
    p.tune("sax", tune, 32, .95, legato=.86, scoop=.7, shake=.25), p.tune("tune", tune, 32, .8, legato=.7), p.tune("saxes", third(tune, "A B C D E F G", -2), 32, .7, legato=.7), p.tune("brass", tune, 32, .5, 12, .6)
    return p.mix(glue=(-4, 2.6), big=1.6, small=.6)


def kingdom():                                  # it sways: a slow one, but you will be humming it
    from band import player as who
    from studio import Song, eq
    p = Song(48, 3, 104, 0, 14)
    rhythm(p, -6), small(p, -9)
    p.part("bass", who("bass"), -2, 0, .04, .1, 0, eq(38, 1800, ((90, 2, .7),)), (-5, 2.5, .02, .2), .006)
    p.part("harp", who("harp"), -4, -.45, .45, .1, 0, eq(120, 0, ((3500, 2, 1),)), None, .008, 0, 0, .2)
    p.part("vibes", who("vibes"), -6, .4, .5, .1, 0, eq(180), None, .008), p.part("chimes", who("chimes"), -10, .55, .6, .1, 0, eq(300), None, .01)
    p.part("glass", who("glass"), -3, .05, .45, .05, 0, eq(230, 9000), None, .005, 0, 0, .3)
    p.part("oboe", who("oboe"), -2, -.15, .45, .2, 0, eq(220, 0, ((3000, 1.5, 1),)), None, .01, early=.05), p.part("flute", who("flute"), -4, .25, .5, .2, 0, eq(250), None, .01, early=.05)
    p.part("violins", who("violins"), -4, .4, .5, .2, 0, eq(220, 0, ((2600, 2, 1),)), None, .012, early=.07), p.part("violas", who("violas"), -8, .1, .5, .2, 0, eq(150), None, .012, early=.07), p.part("cellos", who("cellos"), -6, -.4, .45, .2, 0, eq(75), None, .012, early=.07)
    p.part("horns", who("horns"), -8, -.25, .55, .2, 0, eq(100), None, .012, early=.05), p.part("wall", who("wall"), -13, 0, .6, 0, 0, eq(250, 4200), None, .004)
    p.part("piano", who("piano"), -6, -.1, .35, .15, 0, eq(110), None, .008), p.part("timpani", who("timpani"), -9, .1, .5, .2, 0, eq(45), None, .006), p.part("spanish", who("spanish"), -8, .5, .3, .2, 0, eq(150), None, .008)
    a, b = "Bm2|G2|D|A|Bm2|G2|A4|A", "G2|D|Em7|Bm|G2|D|A4|A"
    cs = chords("|".join((a, a, b, a, b, a)), 3)
    bass(p, "bass", cs[8:], ((0, 1.7, 0), (2, .9, 2)), .7), arp(p, "harp", cs, .55, 72, .5, (0, 1, 2, 3, 4, 2)), pad(p, "wall", cs, .5, 64)
    for b_, d, root, ks in cs[16:]:
        p.play("cellos", 36 + root if root > 3 else 48 + root, b_, 3, .55)
    pad(p, "violas", cs[8:], .5, 60), p.pattern("hands", "frame", range(8, 48), "X....ox...o.", .6), p.pattern("shaker", "shake", range(16, 48), "x...o...o...", .5, .1)
    groove(p, list(range(16, 24)) + list(range(32, 48)), "X.....o.....", "............", "............"), p.pattern("snare", "tap", list(range(32, 48)), "....x...x.o.", .6), p.pattern("cymbals", "ride", range(32, 48), "x...o...o...", .4)
    one = "f#5:1 >b5:1 f#5:.5 e5:.5 | d5:1 >g5:1 d5:1 | f#5:1 >a5:1 f#5:.5 d5:.5 | e5:2 c#5:1 | f#5:1 >b5:1 f#5:.5 e5:.5 | d5:1 g5:1 >b5:1 | "
    p.tune("glass", one + "a5:1 g5:.5 f#5:.5 e5:1 | c#5:2 r:1", 0, .7, legato=1.4), p.tune("piano", one + "a5:1 g5:.5 f#5:.5 e5:1 | c#5:2 r:1", 0, .45, legato=1.2)
    p.tune("oboe", one + "a5:1 b5:.5 c#6:.5 a5:1 | e5:2 r:1", 8, .65, scoop=.2), p.tune("vibes", third(one + "a5:1 b5:.5 c#6:.5 a5:1 | e5:2 r:1", "D E F# G A B C#"), 8, .5)
    mid = "b5:1.5 a5:.5 g5:1 | a5:1.5 f#5:.5 d5:1 | g5:1 f#5:1 e5:1 | f#5:2 b4:1 | b5:1.5 a5:.5 g5:1 | a5:1.5 b5:.5 >d6:1 | c#6:1 b5:1 a5:1 | e5:2 c#5:1"
    p.tune("violins", mid, 16, .7), p.tune("horns", third(mid, "D E F# G A B C#"), 16, .55, -12)
    # under the water, where the bells are
    p.tune("flute", one + "a5:1 b5:.5 c#6:.5 e6:1 | >c#6:2 r:1", 24, .6, scoop=.2), arp(p, "chimes", cs[24:32], .5, 79, 1.5, (0, 3, 1, 2)), arp(p, "vibes", cs[24:32], .45, 72, .5, (3, 1, 2, 0, 2, 1)), p.tune("glass", "r:2 b5:.5 f#6:.5 | r:3 | r:2 a5:.5 d6:.5 | r:3 | r:2 b5:.5 f#6:.5 | r:3 | r:2 e6:.5 c#6:.5 | r:3", 24, .45)
    p.tune("violins", mid, 32, .85), p.tune("violins", mid, 32, .5, 12), p.tune("horns", third(mid, "D E F# G A B C#"), 32, .7, -12), p.tune("oboe", third(mid, "D E F# G A B C#", 2), 32, .4)
    p.tune("violins", one + "a5:1 b5:.5 c#6:.5 e6:1 | >c#6:2 r:1", 40, .85), p.tune("glass", one + "a5:1 b5:.5 c#6:.5 e6:1 | >c#6:2 r:1", 40, .6, legato=1.2), p.tune("horns", "b3:3 | b3:3 | a3:3 | c#4:3 | d4:3 | b3:3 | e4:3 | c#4:3", 40, .65), strum(p, "spanish", cs[16:24] + cs[32:], "D...d.u...d.", .6, 43, 5, .02)
    for bar in (16, 32, 40):
        crash(p, bar, v=.55, what="wash"), p.play("timpani", 35, bar * 3, 2, .7), p.play("cymbals", "rise", bar * 3 - 4.2, 0, .45), p.play("timpani", 35, bar * 3 - 1, .5, .4), p.play("timpani", 35, bar * 3 - .5, .5, .5)
    p.play("shaker", "chimes", 70, 0, .45), p.play("shaker", "fall", 95, 0, .45), p.play("shaker", "chimes", 141, 0, .4)
    return p.mix(big=3.1, glue=(-2, 1.8), loud=-15.5)


def core():                                     # the same five notes with the lights off, and running
    from band import player as who
    from studio import Song, eq
    p = Song(40, 4, 132, 0, 15)
    rhythm(p, 1), small(p, -10)
    p.part("bass", who("growl"), 0, 0, .01, .04, 0, eq(36, 3800, ((80, 2, .7), (300, -3, .8))), (-5, 3, .01, .1), .002, .4)
    p.part("pick", who("pick"), -4, 0, .01, .08, 0, eq(60, 5200, ((1500, 4, .9),)), (-6, 4, .008, .1), .003, .25, 1.5)
    p.part("run", who("zip"), -6, -.4, .2, .06, 0, eq(260, 10000), None, .002, .35, 0, .4), p.part("run2", who("zip"), -9, .55, .25, .06, 0, eq(400, 10000), None, .002, .35, 0, .3)
    p.part("lead", who("lead"), -1, .02, .22, .06, 0, eq(250, 9500, ((1300, 1.5, 1),)), None, .003, .1, 0, .24)
    p.part("bows", who("bows"), -5, .45, .25, .3, 0, eq(230, 0, ((3000, 3, 1),)), None, .006), p.part("cellobows", who("cellobows"), -6, -.45, .2, .3, 0, eq(80, 0, ((1800, 2, 1),)), None, .006)
    p.part("violins", who("violins"), -4, .35, .4, .2, 0, eq(230, 0, ((2800, 2, 1),)), None, .008, .1, early=.05), p.part("horns", who("horns"), -5, -.3, .4, .25, 0, eq(120), None, .01, .1, early=.05)
    p.part("wall", who("wall"), -9, 0, .35, 0, 0, eq(260, 6000), None, .003, .55), p.part("glass", who("glass"), -8, .3, .5, .05, 0, eq(400), None, .004, 0, 0, .3)
    for s, at in (("L", -.88), ("R", .88)):
        p.part("loud" + s, who("loud"), -6, at, .05, .2, 0, eq(100, 6500, ((380, -4, 1), (2300, 2, .8))), None, .006, .1)
    p.part("timpani", who("timpani"), -7, 0, .3, .3, 0, eq(45), None, .005)
    a, a2, b = "Bm2|G2|D|A|Bm2|G2|Em7|F#", "Bm|G|D|A|Bm|G|Em|F#", "G|A|Bm|D|G|A|F#4|F#"
    cs = chords("|".join((a, a2, b, "Bm2|Bm2|G2|G2|Em7|Em7|F#4|F#", a2)))
    bass(p, "bass", cs, tuple((k * .5, .3, (0, 0, 1, 0, 0, 1, 0, 2)[k]) for k in range(8)), .8, 30), bass(p, "pick", cs[8:24] + cs[-8:], tuple((k * .5, .4, 0) for k in range(8)), .8, 30)
    arp(p, "run", cs, .6, 71, .25, (0, 1, 2, 3, 1, 2, 3, 2)), arp(p, "run2", cs[8:], .5, 78, .25, (3, 1, 2, 0, 3, 2, 1, 4))
    groove(p, list(range(0, 24)) + list(range(32, 40)), "X...X...X...X...", "....X.......X..o", "..x...x...x...xo", (), .9), groove(p, range(24, 32), "X.....x.........", "................", "..x...x...x...x.", (), .5)
    for bar in list(range(8, 24)) + list(range(32, 40)):
        for q in (.5, 1.5, 2.5, 3.5):
            p.play("hats", "open", bar * 4 + q, .16, .6)
    p.pattern("clap", "clap", list(range(8, 24)) + list(range(32, 40)), "....X.......X...", .8), shuffle(p, range(0, 40), .5)
    for bar, how in ((7, 2), (15, 0), (23, 1), (39, 0)):
        fill(p, bar, how)
    for k in range(32):                         # it builds
        p.play("snare", "tap" if k < 20 else "snare", 120 + k * .25, 0, .25 + .022 * k)
    crash(p, 0, 8, 16, 24, 32), rise(p, 8), rise(p, 16), rise(p, 32, 8, 1), p.play("kick", "boom", 96, 1, .8)
    pad(p, "wall", cs, .55, 66)
    one = "b4:.5 >f#5:.75 d5:.75 f#5:.5 g5:.5 f#5:1 | b4:.5 >g5:.75 d5:.75 g5:.5 a5:.5 b5:1 | a5:.5 >f#5:.75 d5:.75 f#5:.5 a5:.5 d6:1 | c#6:.5 b5:.5 a5:.5 e5:.5 >a5:1 r:1 | b4:.5 >f#5:.75 d5:.75 f#5:.5 g5:.5 f#5:1 | b4:.5 >g5:.75 d5:.75 g5:.5 b5:.5 d6:1 | e5:.5 g5:.5 b5:.5 >e6:.5 d6:.5 b5:1 r:.5 | c#6:.5 a#5:.5 f#5:.5 a#5:.5 >c#6:1 r:1"
    p.tune("lead", one, 0, .8, scoop=.6, shake=.18, legato=.86), p.tune("lead", one, 8, .85, scoop=.6, shake=.18, legato=.86), p.tune("bows", one, 8, .8), p.tune("glass", one, 8, .4, 12)
    chug(p, "loud", cs[8:16], (0, .5, 1, 1.5, 2, 2.5, 3, 3.5), .75, 35), power(p, "loud", cs[16:24], ((0, 1.9), (2, 1.9)), .8, 35), power(p, "loud", cs[-8:], ((0, .9), (1, .4), (1.5, .9), (2.5, .4), (3, .9)), .85, 35)
    b = "d6:2 b5:1 g5:1 | >e6:2 c#6:1 a5:1 | d6:1.5 c#6:.5 b5:1 f#5:1 | a5:3 r:1 | b5:1 >d6:1 g5:1 b5:1 | c#6:1 >e6:1 a5:1 c#6:1 | b5:1 c#6:1 f#5:2 | a#5:1 c#6:1 >e6:1 r:1"
    p.tune("violins", b, 16, .85), p.tune("horns", b, 16, .75, -12), p.tune("lead", third(b, "B C# D E F# G A"), 16, .5)
    for bar in range(16, 24):
        for k in range(8):
            p.play("cellobows", 36 + (cs[bar][2] if cs[bar][2] > 1 else cs[bar][2] + 12) + (0, 0, 7, 0, 12, 0, 7, 0)[k], bar * 4 + k * .5, .4, .75)
    p.tune("glass", "b5:.5 f#5:.75 d5:.75 f#5:2 | r:4 | b5:.5 g5:.75 d5:.75 g5:2 | r:4 | e5:.5 g5:.5 b5:.5 e6:2.5 | r:4 | f#5:.5 b5:.5 c#6:.5 f#6:2.5 | r:4", 24, .7), p.tune("horns", "b3:4 | f#4:4 | g4:4 | d4:4 | e4:4 | b4:4 | c#5:4 | a#4:4", 24, .6), p.tune("bows", " | ".join(" ".join("%s:.5" % x for x in s.split() * 4) for s in ("b4 f#4", "d5 f#4", "d5 g4", "b4 g4", "g4 b4", "e5 b4", "f#5 b4", "f#5 a#4")), 24, .6)
    p.tune("lead", one, 32, .95, scoop=.7, shake=.2, legato=.86), p.tune("violins", one, 32, .8), p.tune("lead", third(one, "B C# D E F# G A"), 32, .5, legato=.86), p.tune("horns", "b3:2 f#4:2 | g4:2 d4:2 | a4:2 f#4:2 | e4:2 c#4:2 | b3:2 f#4:2 | g4:2 b4:2 | g4:2 e4:2 | f#4:2 a#4:2", 32, .75)
    for bar in (8, 16, 24, 32):
        p.play("timpani", 35 if bar != 16 else 31, bar * 4, 2, .8)
    return p.mix(glue=(-4, 2.6), loud=-14)


def boss():                                     # stamp, stamp, and look out. Three bands, and each blow brings the next one in
    from band import player as who
    from studio import Song, eq
    p = Song(24, 4, 152, 0, 16)
    rhythm(p, 1)
    p.part("bass", who("pick"), 1, 0, .01, .06, 0, eq(38, 5000, ((85, 2, .7), (280, -3, .8), (1500, 4, .8))), (-6, 4, .008, .1), .003, .2, 1.6)
    p.part("deep", who("growl"), -6, 0, .01, 0, 0, eq(36, 2600), None, .002, .3), p.part("cellobows", who("cellobows"), -3, -.4, .2, .3, 0, eq(75, 0, ((1800, 3, 1),)), None, .006), p.part("violabows", who("violabows"), -6, .4, .2, .3, 0, eq(150), None, .006)
    p.part("timpani", who("timpani"), -4, .1, .25, .3, 0, eq(45), None, .004), p.part("saw", who("lead"), 1, 0, .15, .08, 0, eq(240, 7500), None, .003, .1, 0, .18)
    small(p, -8, 1)
    for s, at in (("L", -.88), ("R", .88)):
        p.part("loud" + s, who("loud"), -5, at, .04, .22, 1, eq(95, 6500, ((380, -4, 1), (2300, 2, .8))), None, .006)
    p.part("brass", who("trumpets"), -6, .35, .2, .35, 1, eq(230, 0, ((1900, 2, 1),)), None, .006), p.part("bones", who("trombones"), -5, -.3, .2, .35, 1, eq(90), None, .006), p.part("iron", who("perc"), -8, -.5, .3, .5, 1, eq(300, 9000), None, .004)
    p.part("violins", who("violins"), -2, .3, .4, .2, 2, eq(230, 0, ((2800, 2, 1),)), None, .008, early=.05), p.part("horns", who("horns"), -2, -.25, .4, .25, 2, eq(130), None, .01, early=.05)
    p.part("solo", who("loud"), 0, .1, .25, .15, 2, eq(300, 7500, ((1500, 2, 1),)), None, .006, 0, 0, .2), p.part("wild", who("kit"), -6, .1, .1, .4, 2, eq(90), None, .004), p.part("run", who("zip"), -7, -.5, .2, .05, 2, eq(350, 10000), None, .002, .2, 0, .3)
    cs = chords("Em|Em|G|A|Em|Em|C|B7|Am|Am|Em|Em|F|F|B7|B7|Em|Em|G|A|Em|Em|C|B7")
    line = {"Em": "e1:.5 e1:.5 e2:.5 e1:.5 r:.5 e1:.5 g1:.5 a1:.5", "G": "g1:.5 g1:.5 g2:.5 g1:.5 r:.5 g1:.5 b1:.5 d2:.5", "A": "a1:.5 a1:.5 a2:.5 a1:.5 r:.5 a1:.5 c#2:.5 e2:.5", "C": "c2:.5 c2:.5 g1:.5 c2:.5 r:.5 c2:.5 b1:.5 g1:.5", "B7": "b1:.5 b1:.5 f#1:.5 b1:.5 r:.5 b1:.5 a1:.5 f#1:.5", "Am": "a1:.5 a1:.5 a2:.5 a1:.5 r:.5 a1:.5 g1:.5 a1:.5", "F": "f1:.5 f1:.5 f2:.5 f1:.5 r:.5 f1:.5 a1:.5 c2:.5"}
    low = " | ".join(line[c] for c in "Em Em G A Em Em C B7 Am Am Em Em F F B7 B7 Em Em G A Em Em C B7".split())
    p.tune("bass", low, 0, .9, legato=.8), p.tune("deep", low, 0, .75, legato=.7), p.tune("cellobows", low, 0, .85, 12), p.tune("violabows", low, 8, .7, 24)
    groove(p, range(0, 24), "X.x.....X.x...x.", "....X..o....X.o.", "x.x.x.x.x.x.x.x.", (3.5,), .95)
    for bar, how in ((7, 0), (15, 1), (23, 0)):
        fill(p, bar, how)
    crash(p, 0, 8, 16), p.pattern("timpani", 40, range(0, 24, 2), "X.....x.X.......", .8), p.pattern("timpani", 35, range(7, 24, 8), "x.x.x.x.x.xxxxxx", .8)
    one = "e5:.5 e5:.5 >g5:.5 e5:.5 >a#5:.5 a5:.5 g5:.5 e5:.5 | e5:.5 e5:.5 >g5:.5 e5:.5 d5:.5 >e5:1 r:.5 | g5:.5 g5:.5 >b5:.5 g5:.5 >d6:.5 b5:.5 g5:1 | a5:.5 c#6:.5 >e6:.5 c#6:.5 a5:1 r:1 | e5:.5 e5:.5 >g5:.5 e5:.5 >a#5:.5 a5:.5 g5:.5 e5:.5 | e5:.5 g5:.5 b5:.5 >e6:.5 d6:.5 b5:1 r:.5 | c6:.5 b5:.5 g5:.5 e5:.5 >g5:1 e5:1 | d#5:.5 f#5:.5 a5:.5 f#5:.5 >b5:1 r:1"
    two = "a5:1.5 e5:.5 >c6:1 a5:1 | b5:.5 a5:.5 e5:1 r:2 | g5:1.5 e5:.5 >b5:1 g5:1 | a5:.5 g5:.5 e5:1 r:2 | f5:1.5 c5:.5 >a5:1 f5:1 | c6:.5 a5:.5 f5:1 r:2 | >b5:1 a5:1 f#5:1 d#5:1 | b4:.5 d#5:.5 f#5:.5 a5:.5 >b5:1 r:1"
    p.tune("saw", one, 0, .85, scoop=.5, shake=.15, legato=.8), p.tune("saw", two, 8, .8, scoop=.5, shake=.15, legato=.85), p.tune("saw", one, 16, .9, scoop=.5, shake=.15, legato=.8)
    power(p, "loud", cs[:8] + cs[16:], ((0, .4), (.5, .4), (1.5, .9), (3, .4), (3.5, .4)), .9), power(p, "loud", cs[8:16], ((0, 1.4), (1.5, .4), (2, 1.9)), .9)
    stab(p, "brass", cs, (0, 1.5, 3), .85, 67, .25), stab(p, "bones", cs, (0, 1.5, 3), .9, 52, .3), p.pattern("iron", "anvil", range(0, 24), "....X.......X...", .7), p.pattern("iron", "brake", range(0, 24), "x..o..x..o..x.o.", .5), shuffle(p, range(0, 24), .7), p.pattern("clap", "clap", range(0, 24), "....X.......X...", .9)
    p.tune("solo", one, 0, .9, 0, .9, .4, .2), p.tune("solo", third(two, "A B C D E F G", 2), 8, .85, 0, .95, .4, .25), p.tune("solo", one, 16, .95, 0, .9, .4, .2)
    p.tune("horns", "e4:4 | b4:4 | d5:4 | c#5:4 | b4:4 | e5:4 | e5:2 c5:2 | d#5:4", 0, .85), p.tune("horns", two, 8, .85, -12), p.tune("horns", "e4:4 | b4:4 | d5:4 | c#5:4 | b4:4 | e5:4 | e5:2 c5:2 | d#5:4", 16, .9)
    p.tune("violins", "b5:4 | g5:4 | b5:2 d6:2 | e6:4 | g6:4 | e6:4 | c6:2 e6:2 | f#6:4", 0, .85), p.tune("violins", two, 8, .85, 12), p.tune("violins", "b5:4 | g5:4 | b5:2 d6:2 | e6:4 | g6:4 | e6:4 | c6:2 e6:2 | f#6:4", 16, .9)
    arp(p, "run", cs, .6, 76, .25, (0, 1, 2, 3, 4, 3, 2, 1)), p.pattern("wild", "low", range(0, 24), "X..xx..xX..xx.xx", .7), p.pattern("wild", "high", range(0, 24), "..x...x...x...x.", .6)
    return p.mix(3, glue=(-4, 2.6), big=1.7, loud=-13.5)


def null():                                     # VECTOR's tune, turned upside down by somebody who likes it
    from band import player as who
    from studio import Song, eq
    p = Song(32, 4, 144, 0, 17)
    rhythm(p, 1)
    p.part("bass", who("growl"), 0, 0, .01, .04, 0, eq(36, 3600, ((80, 2, .7), (300, -3, .8))), (-5, 3, .01, .1), .002, .35), p.part("run", who("zip"), -6, -.35, .22, .05, 0, eq(260, 9500), None, .002, .3, 0, .4)
    p.part("glass", who("glass"), -1, .05, .4, .05, 0, eq(230), None, .004, 0, 0, .3), p.part("cellobows", who("cellobows"), -4, -.45, .2, .3, 0, eq(75), None, .006), p.part("wall", who("wall"), -10, 0, .4, 0, 0, eq(240, 5000), None, .003, .5)
    p.part("pick", who("pick"), -2, 0, .01, .08, 1, eq(60, 5200, ((1500, 4, .9),)), (-6, 4, .008, .1), .003, .2, 1.5), small(p, -8, 1)
    for s, at in (("L", -.88), ("R", .88)):
        p.part("loud" + s, who("loud"), -3, at, .05, .22, 1, eq(95, 6500, ((380, -4, 1), (2300, 2, .8))), None, .006)
    p.part("bows", who("bows"), -3, .45, .25, .3, 1, eq(230, 0, ((3000, 3, 1),)), None, .006), p.part("horns", who("horns"), -3, -.3, .45, .25, 1, eq(110), None, .01, early=.05)
    p.part("violins", who("violins"), -1, .35, .45, .2, 2, eq(230, 0, ((2800, 2, 1),)), None, .008, early=.05), p.part("lead", who("lead"), -2, 0, .22, .06, 2, eq(260, 9500), None, .003, .1, 0, .24), p.part("brass", who("trumpets"), -4, .3, .22, .35, 2, eq(230), None, .006), p.part("bones", who("trombones"), -4, -.3, .22, .35, 2, eq(90), None, .006)
    p.part("timpani", who("timpani"), -4, 0, .3, .3, 2, eq(45), None, .004), p.part("bells", who("glock"), -10, .3, .4, .1, 2, eq(600), None, .004), p.part("wild", who("kit"), -7, .1, .1, .4, 2, eq(90), None, .004)
    a, b = "Bm|Bm|G|F#|Bm|Bm|G|F#", "Em|A|D|G|Em|A|F#4|F#"
    cs = chords("|".join((a, a, b, a)))
    bass(p, "bass", cs, tuple((k * .5, .3, (0, 1, 0, 0, 2, 0, 1, 0)[k]) for k in range(8)), .85, 30), bass(p, "pick", cs, tuple((k * .5, .4, (0, 0, 0, 0, 0, 0, 1, 2)[k]) for k in range(8)), .85, 30)
    arp(p, "run", cs, .6, 71, .25, (0, 2, 1, 3, 0, 3, 1, 2)), pad(p, "wall", cs, .55, 66)
    groove(p, range(0, 32), "X..x....X.x.....", "....X..o....X..o", "x.xox.xox.xox.xo", (3.5,), .9)
    for bar, how in ((7, 1), (15, 0), (23, 2), (31, 0)):
        fill(p, bar, how)
    crash(p, 0, 8, 16, 24), rise(p, 16), rise(p, 24, 6)
    up = "b5:.5 >f#5:.75 a5:.75 f#5:.5 e5:.5 f#5:1 | b5:.5 >f#5:.75 a5:.75 f#5:.5 d5:.5 b4:1 | b5:.5 >g5:.75 b5:.75 g5:.5 d5:.5 g5:1 | a#5:.5 f#5:.5 c#5:.5 f#5:.5 >a#5:1 r:1 | "
    up = up + up.rstrip(" |")
    mid = "g5:.5 >b5:1 g5:.5 e5:1 g5:1 | a5:.5 >c#6:1 a5:.5 e5:1 a5:1 | " + HOOK + " | b5:.5 a5:.5 g5:.5 d5:.5 >g5:1 r:1 | g5:.5 >b5:1 g5:.5 e5:1 g5:1 | a5:.5 >c#6:1 a5:.5 e6:1 c#6:1 | b5:.5 c#6:.5 f#5:.5 b5:.5 >c#6:1 b5:1 | f#5:1 a#5:1 >c#6:1 r:1"
    for bar in (0, 8, 24):
        p.tune("glass", up, bar, .8), p.tune("bows", up, bar, .85), p.tune("violins", up, bar, .85, 0 if bar == 0 else 12), p.tune("lead", up if bar else third(up, "B C# D E F# G A"), bar, .8, 0, .86, .6, .18), p.tune("bells", up, bar, .5, 12)
    p.tune("glass", mid, 16, .8), p.tune("bows", mid, 16, .85), p.tune("violins", mid, 16, .9, 12), p.tune("lead", mid, 16, .9, 0, .86, .6, .18)
    low = "b2:.5 b2:.5 f#3:.5 b2:.5 d3:.5 b2:.5 c#3:.5 a2:.5 | "
    p.tune("cellobows", ((low * 2 + "g2:.5 g2:.5 d3:.5 g2:.5 b2:.5 g2:.5 d3:.5 g2:.5 | f#2:.5 f#2:.5 c#3:.5 f#2:.5 a#2:.5 f#2:.5 c#3:.5 e3:.5 | ") * 2) * 2 + "e2:.5 e2:.5 b2:.5 e2:.5 g2:.5 e2:.5 b2:.5 g2:.5 | a2:.5 a2:.5 e3:.5 a2:.5 c#3:.5 a2:.5 e3:.5 c#3:.5 | d3:.5 d3:.5 a2:.5 d3:.5 f#3:.5 d3:.5 a2:.5 f#2:.5 | g2:.5 g2:.5 d3:.5 g2:.5 b2:.5 g2:.5 d3:.5 b2:.5 | " * 1
           + "e2:.5 e2:.5 b2:.5 e2:.5 g2:.5 e2:.5 b2:.5 g2:.5 | a2:.5 a2:.5 e3:.5 a2:.5 c#3:.5 a2:.5 e3:.5 c#3:.5 | " + "f#2:.5 f#2:.5 c#3:.5 f#2:.5 a#2:.5 f#2:.5 c#3:.5 e3:.5 | " * 2 + ((low * 2 + "g2:.5 g2:.5 d3:.5 g2:.5 b2:.5 g2:.5 d3:.5 g2:.5 | f#2:.5 f#2:.5 c#3:.5 f#2:.5 a#2:.5 f#2:.5 c#3:.5 e3:.5 | ") * 2).rstrip(" |"), 0, .8)
    power(p, "loud", cs[:16] + cs[25:], ((0, .7), (.75, .7), (1.5, .4), (2, .9), (3, .4), (3.5, .4)), .9, 35), power(p, "loud", cs[16:25], ((0, 1.9), (2, 1.9)), .9, 35), shuffle(p, range(0, 32), .7), p.pattern("clap", "clap", range(0, 32), "....X.......X...", .9)
    h = "b3:2 f#4:2 | d4:4 | g4:2 b4:2 | a#4:4 | b3:2 f#4:2 | d4:4 | g4:2 b4:2 | c#5:4"
    p.tune("horns", h, 0, .8), p.tune("horns", h, 8, .8), p.tune("horns", "g4:2 b4:2 | a4:2 c#5:2 | d5:2 a4:2 | b4:2 g4:2 | g4:2 b4:2 | c#5:2 a4:2 | b4:4 | a#4:4", 16, .8), p.tune("horns", h, 24, .85)
    stab(p, "brass", cs, (0, .75, 3.5), .85, 68, .22), stab(p, "bones", cs, (0, .75, 3.5), .85, 54, .25), p.pattern("timpani", 35, range(0, 32), "X.....x.....x.x.", .8), p.pattern("wild", "low", range(0, 32), "X..x..x.X..x..xx", .7), p.pattern("wild", "high", range(0, 32), "..x...x...x..x..", .6)
    return p.mix(3, glue=(-4, 2.6), loud=-13.5)


def ending():                                   # it goes out; and then
    from band import player as who
    from studio import Song, eq
    p = Song(24, 4, 80, 0, 18)
    rhythm(p, -5)
    p.part("piano", who("piano"), 0, -.05, .35, .2, 0, eq(60, 0, ((3500, 1.5, 1),)), None, .008), p.part("bass", who("bass"), -4, 0, .03, .1, 0, eq(38, 1800), (-5, 2.5, .02, .2), .006), p.part("harp", who("harp"), -8, -.5, .5, .1, 0, eq(120), None, .01), p.part("spanish", who("spanish"), -7, .5, .25, .2, 0, eq(120), None, .01)
    p.part("violins", who("violins"), -3, .4, .5, .2, 0, eq(220, 0, ((2600, 2, 1),)), None, .012, early=.07), p.part("violas", who("violas"), -7, .1, .5, .2, 0, eq(150), None, .012, early=.07), p.part("cellos", who("cellos"), -5, -.4, .45, .2, 0, eq(70), None, .012, early=.07)
    p.part("violin", who("violin"), -2, .15, .5, .2, 0, eq(220), None, .01, early=.04), p.part("horns", who("horns"), -6, -.25, .55, .2, 0, eq(110), None, .012, early=.05), p.part("glass", who("glass"), -8, .2, .5, 0, 0, eq(300), None, .005, 0, 0, .3), p.part("bells", who("glock"), -13, .3, .5, .1, 0, eq(600), None, .008), p.part("timpani", who("timpani"), -8, 0, .5, .2, 0, eq(45), None, .006)
    cs = chords("D|A|Bm7|G2|D|A|G2|A4 A|D|A|Bm7|G2|G2|A|D|D|Bm7|G2|D|A|G2|A4 A|D|D")
    for i, (b, d, root, ks) in enumerate(cs):   # the left hand
        lo, ns = 38 + (root - 38) % 12, near(root, ks[:3], 60)
        for q, m in ((0, lo), (.5, lo + 7), (1, ns[0]), (1.5, ns[1]), (2, ns[2]), (2.5, ns[1]), (3, ns[0]), (3.5, ns[1])):
            if q < d:
                p.play("piano", m, b + q, 1.6, .42 if q else .55)
    one = "d5:1 a5:1 f#5:.5 a5:.5 b5:1 | a5:2 e5:1 c#5:1 | d5:1 b5:1 f#5:.5 b5:.5 c#6:1 | d6:2 b5:2 | "
    p.tune("piano", one + "d5:1 a5:1 f#5:.5 a5:.5 b5:1 | a5:1.5 e5:.5 c#5:2 | b4:1 d5:1 g5:1 b5:1 | a5:3 r:1", 0, .75, legato=1.3), p.tune("violins", one + "b5:1 >d6:1 g5:.5 b5:.5 d6:1 | c#6:2 >e6:1 a5:1 | d6:4 | a5:4", 8, .75)
    p.tune("horns", "f#4:2 d4:2 | e4:4 | f#4:4 | g4:2 b4:2 | d5:4 | c#5:4 | a4:4 | f#4:4", 8, .55), p.tune("violin", "f#5:1.5 d5:.5 b5:2 | b5:1 a5:1 g5:2 | f#5:1 a5:1 >d6:2 | c#6:3 a5:1 | b5:1 >d6:1 g5:2 | a5:2 c#6:2 | d6:4 | r:4", 16, .75, scoop=.3), p.tune("piano", "r:3 f#5:.5 a5:.5 | r:3 d6:.5 b5:.5 | r:3 a5:.5 f#5:.5 | r:3 e5:.5 c#5:.5 | r:3 d5:.5 g5:.5 | r:3 a5:.5 c#6:.5 | " + "d6:4 | r:4", 16, .5)
    for b, d, root, ks in cs[4:]:
        p.play("cellos", 36 + root if root > 1 else 48 + root, b, d, .55)
    pad(p, "violas", cs[4:], .5, 62), arp(p, "harp", cs[8:], .5, 72, .5, (0, 1, 2, 3, 4, 3, 2, 1)), bass(p, "bass", cs[8:-2], ((0, 1.8, 0), (2, 1.4, 2), (3.5, .4, 4)), .7), strum(p, "spanish", cs[8:-2], "D...d.u.D.u.d.u.", .5, 43, 5, .018)
    groove(p, range(8, 22), "x.....o.x.......", "................", "................"), p.pattern("snare", "tap", range(8, 22), "....x..o....x...", .7), p.pattern("cymbals", "ride", range(8, 22), "x...x...x...x...", .4)
    crash(p, 8, v=.5, what="wash"), crash(p, 16, v=.4, what="wash"), p.play("cymbals", "rise", 29, 0, .5), p.play("timpani", 38, 32, 2, .7), p.play("timpani", 33, 31, 1, .5)
    p.tune("glass", HOOK, 22, .7, 12), p.tune("bells", HOOK, 23, .4, 12)
    return p.mix(big=3., glue=(-2, 1.8), loud=-15.5)


def quiet():                                    # for reading by: the tune, half asleep
    from band import player as who
    from studio import Song, eq
    p = Song(16, 4, 70, .08, 19)
    p.part("vibes", who("vibes"), 0, .15, .45, .15, 0, eq(170), None, .012, 0, 0, .2), p.part("chimes", who("chimes"), -9, -.4, .6, .1, 0, eq(250), None, .015), p.part("spanish", who("spanish"), -3, -.35, .3, .25, 0, eq(90), None, .012), p.part("bass", who("bass"), -4, 0, .05, .1, 0, eq(38, 1500), (-5, 2.5, .02, .2), .01)
    p.part("wall", who("wall"), -10, 0, .6, 0, 0, eq(180, 2600), None, .004), p.part("cellos", who("cellos"), -8, .3, .5, .2, 0, eq(80), None, .012, early=.07), p.part("flute", who("flute"), -5, .3, .55, .2, 0, eq(250), None, .012, early=.05), p.part("harp", who("harp"), -7, .5, .5, .1, 0, eq(150), None, .012)
    cs = chords("D|A|Bm7|G2|D|A|G2|A4|Bm7|G2|Em7|A4|D|F#m7|G2|A4 A")
    pad(p, "wall", cs, .5, 62), bass(p, "bass", cs, ((0, 1.9, 0), (2.5, 1.2, 2)), .6)
    for b, d, root, ks in cs:
        lo, ns = 40 + (root - 40) % 12, near(root, ks[:4], 62)
        for q, m in ((0, lo), (.5, ns[0]), (1, ns[1]), (1.5, ns[2]), (2, ns[-1]), (2.5, ns[1]), (3, ns[2]), (3.5, ns[0])):
            if q < d:
                p.play("spanish", m, b + q, 1.8, .5 if q else .65)
    p.tune("vibes", "d5:1 a5:1.5 f#5:.5 a5:1 | b5:1 a5:2 r:1 | d5:1 b5:1.5 f#5:.5 b5:1 | d6:1 b5:2 r:1 | d5:1 a5:1.5 f#5:.5 a5:1 | b5:1 a5:2 r:1 | g5:1 f#5:1 e5:1 d5:1 | e5:3 r:1", 0, .65, legato=1.5), p.tune("flute", "f#5:1 b5:1.5 a5:.5 f#5:1 | g5:1 d5:2 r:1 | e5:1 g5:1 b5:1 g5:1 | a5:3 r:1", 8, .55, scoop=.2)
    p.tune("vibes", "r:2 f#5:.5 d5:1.5 | r:2 b4:.5 d5:1.5 | r:2 b4:.5 e5:1.5 | r:2 d5:.5 e5:1.5 | d5:1 a5:1.5 f#5:.5 a5:1 | c#6:1 a5:2 r:1 | b5:1 a5:1 g5:1 d5:1 | e5:3 r:1", 8, .55, legato=1.5), arp(p, "harp", cs[8:], .4, 76, 1, (0, 2, 3, 1)), arp(p, "chimes", cs, .4, 79, 4, (0, 2, 1, 3))
    for b, d, root, ks in cs[8:]:
        p.play("cellos", 36 + root if root > 1 else 48 + root, b, d, .5)
    return p.mix(big=3.2, glue=(-2, 1.6), loud=-18)


def film():                                     # sixteen bars, two seconds each: film.h is cut to them
    from band import player as who
    from studio import Song, eq
    p = Song(16, 4, 120, 0, 20)
    rhythm(p, 1), small(p, -9)
    p.part("bass", who("bass"), 0, 0, .01, .05, 0, eq(38, 5500, ((90, 2, .7), (260, -3, .8), (1300, 3, .8))), (-6, 3, .01, .12), .003, .25, .6), p.part("guitar", who("clean"), -8, -.6, .08, .3, 0, eq(170, 0, ((400, -3, .8), (3200, 3, .9))), (-8, 3, .01, .1), .005)
    p.part("violins", who("violins"), -1, .4, .45, .2, 0, eq(220, 0, ((2700, 2, 1),)), None, .008, early=.05), p.part("violas", who("violas"), -7, .1, .5, .2, 0, eq(150), None, .01, early=.06), p.part("cellos", who("cellos"), -4, -.4, .45, .2, 0, eq(65), None, .01, early=.06), p.part("cellobows", who("cellobows"), -3, -.4, .25, .3, 0, eq(70), None, .005), p.part("bows", who("bows"), -5, .4, .25, .3, 0, eq(220), None, .005)
    p.part("horns", who("horns"), -3, -.25, .5, .25, 0, eq(100), None, .008, early=.04), p.part("brass", who("trumpets"), -3, .3, .25, .35, 0, eq(230), None, .005), p.part("bones", who("trombones"), -3, -.3, .3, .35, 0, eq(80), None, .005), p.part("trombone", who("trombone"), -4, -.3, .4, .3, 0, eq(70), None, .006, early=.03), p.part("trumpet", who("trumpet"), -2, .2, .35, .3, 0, eq(230), None, .006, early=.02)
    p.part("glass", who("glass"), -3, .1, .55, 0, 0, eq(230), None, .004, 0, 0, .3), p.part("bells", who("glock"), -8, .25, .5, .1, 0, eq(500), None, .005), p.part("harp", who("harp"), -7, -.5, .5, .1, 0, eq(120), None, .008), p.part("lead", who("lead"), 0, 0, .2, .08, 0, eq(260, 9500, ((1200, 1.5, 1),)), None, .003, .1, 0, .2)
    p.part("wall", who("wall"), -11, 0, .5, 0, 0, eq(200, 4500), None, .003, .2), p.part("timpani", who("timpani"), -2, 0, .4, .3, 0, eq(40), None, .003), p.part("iron", who("perc"), -7, .3, .5, .5, 0, eq(200, 8000), None, .003), p.part("pluck", who("zip"), -10, .5, .22, .05, 0, eq(300), None, .003, .25, 0, .3)
    for s, at in (("L", -.85), ("R", .85)):
        p.part("loud" + s, who("loud"), -7, at, .06, .2, 0, eq(100, 6500, ((400, -3, 1),)))
    cs = chords("D2|D2|G2|Gm|Dm|A#|Dm|D2|D|A|Bm7|G2|D|A|G A|D")
    pad(p, "wall", cs[:6], .5, 62), pad(p, "violas", cs[1:4], .5, 62), pad(p, "violins", cs[2:4], .4, 74), arp(p, "harp", cs[:3], .5, 74, .5, (0, 1, 2, 3, 4, 3, 2, 1)), p.tune("cellos", "r:4 | d3:4 | g2:4 | g2:4", 0, .6)
    p.tune("glass", "a4:2 d5:2 | " + HOOK + " | b5:1.5 a5:.5 g5:1 b5:1 | a#5:2 g5:1 d5:1", 0, .7, legato=1.2), p.tune("bells", "r:4 | " + HOOK, 0, .5, 12)
    for k in range(8):                          # it opens its eye
        p.play("iron", "brake", 12 + k * .5, 0, .25 + .08 * k)
    p.play("cymbals", "rise", 11.6, 0, .8), rise(p, 4, 4, 1)
    for q in (16, 16.02, 18.5, 20, 22, 23):     # and that was that
        p.play("kick", "boom" if q in (16, 20) else "kick", q, 1, 1), p.play("timpani", 38 if q < 20 else 34, q, 1.5, .95), p.play("thud", "big", q, 0, .9)
    crash(p, 4, 5, v=1), p.play("iron", "anvil", 16, 0, .8), p.play("iron", "anvil", 20, 0, .7), power(p, "loud", cs[4:6], ((0, 1.9), (2, 1.9)), .95)
    pad(p, "horns", cs[4:6], .95, 57), pad(p, "trombone", [(b, d, r, (0, 7)) for b, d, r, k in cs[4:6]], .95, 45), stab(p, "brass", cs[4:6], (0, 2.5), .95, 65, .4)
    p.tune("violins", ">d6:.5 c#6:.5 d6:.5 a5:.5 >a#5:.5 a5:.5 f5:1 | d5:.5 f5:.5 >a#5:.5 a5:.5 f5:.5 e5:.5 d5:1", 4, .9), p.tune("cellobows", "d3:.5 " * 0 + " ".join(["d3:.5"] * 8) + " | " + " ".join(["a#2:.5"] * 8), 4, .9), p.tune("bows", ">d6:.5 c#6:.5 d6:.5 a5:.5 >a#5:.5 a5:.5 f5:1 | d5:.5 f5:.5 >a#5:.5 a5:.5 f5:.5 e5:.5 d5:1", 4, .9)
    for q in (25, 27):
        p.play("glass", 86, q, .8, .35)
    p.tune("cellos", "d2:3 r:1", 6, .35), p.tune("bells", HOOK, 7, .7, 12), p.tune("glass", HOOK, 7, .45)      # something small
    for k in range(16):
        p.play("snare", "tap" if k < 9 else "snare", 30 + k / 8, 0, .2 + .05 * k)
    rise(p, 8, 4, 1), p.play("cymbals", "swift", 30, 0, .8)
    on = cs[8:]
    crash(p, 8, 12, v=1), bass(p, "bass", on[:-1], ((0, .45, 0), (.75, .2, 0), (1.5, .4, 1), (2, .3, 0), (2.5, .2, 0), (3, .3, 2), (3.5, .4, 4)), .85), strum(p, "guitar", on[:-1], "..x.D.xu..x.D.xu", .75, 45, 4), arp(p, "pluck", on[:-1], .5, 74, .25, (0, 2, 1, 3, 2, 4, 1, 3)), power(p, "loud", on[:-1], ((0, 1.4), (1.5, 1.9), (3.5, .45)), .85)
    groove(p, range(8, 15), "X..x....x.x.....", "....X..o.o..X..o", "x.xox.xox.xox.xo", (3.5,)), shuffle(p, range(8, 15)), p.pattern("clap", "clap", range(8, 15), "....X.......X..."), stab(p, "brass", on[:-1], (1.5, 2.25), .9, 69, .22), stab(p, "bones", on[:-1], (1.5, 2.25), .9, 55, .22)
    tune = HOOK + " | e5:.5 >a5:.75 e5:.75 c#5:.5 e5:.5 a5:1 | d5:.5 >b5:.75 f#5:.75 b5:.5 c#6:.5 d6:1 | b5:.5 a5:.5 g5:.5 f#5:.5 g5:1 b5:1 | " + HOOK + " | c#6:.5 >a5:.75 e5:.75 a5:.5 c#6:.5 e6:1 | d6:.5 b5:.5 g5:.5 b5:.5 >d6:.5 c#6:.5 a5:.5 c#6:.5"
    p.tune("lead", tune, 8, .95, scoop=.6, shake=.18, legato=.86), p.tune("trumpet", tune, 8, .75, legato=.8), p.tune("bells", tune, 8, .55, 12), p.tune("violins", "a5:4 | a5:4 | f#5:2 b5:2 | d6:2 b5:2 | a5:4 | c#6:2 e6:2 | d6:2 e6:2", 8, .75), p.tune("horns", "f#4:4 | e4:4 | d4:2 f#4:2 | g4:4 | f#4:4 | a4:4 | b4:2 c#5:2", 8, .7)
    fill(p, 14, 0, 1), rise(p, 15, 6, 1)
    for q, w in ((60, "crash"), (60, "wash")):  # and there it is
        p.play("cymbals", w, q, 0, 1)
    p.tune("lead", ">d6:1.5 r:2.5", 15, .95), p.tune("trumpet", ">d6:1.6 r:2.4", 15, .95), p.tune("violins", "d6+a5+f#6:1.6 r:2.4", 15, .95), p.tune("horns", "d4+a4+d5:1.6 r:2.4", 15, .95), p.tune("trombone", "d3+a3:1.6 r:2.4", 15, .95), power(p, "loud", on[-1:], ((0, 1.6),), 1), p.tune("bass", "d2:1.6 r:2.4", 15, .95)
    p.play("kick", "boom", 60, 1, 1), p.play("timpani", 38, 60, 2, 1), p.play("thud", "big", 60, 0, 1), p.tune("bells", "d6:.25 f#6:.25 a6:.25 d7:1 r:2.25", 15, .5)
    return p.mix(big=2.6, glue=(-3, 2), loud=-14.5)


def runaway():                                  # there are no brakes. It gallops, and somebody at the front has a trumpet
    from band import player as who
    from studio import Song, eq
    p = Song(40, 4, 160, 0, 21)
    rhythm(p, 1), small(p, -9)
    p.part("bass", who("pick"), 1, 0, .01, .05, 0, eq(38, 5200, ((85, 2, .7), (280, -3, .8), (1600, 4, .8))), (-6, 4, .008, .1), .003, .2, 1.4)
    p.part("deep", who("growl"), -9, 0, .02, 0, 0, eq(38, 2200), None, .002, .3)
    p.part("gut", who("spanish"), -3, .5, .12, .35, 0, eq(110, 0, ((250, -3, .8), (3200, 4, .9))), (-7, 3, .008, .1), .006)
    p.part("trumpet", who("trumpet"), 0, .06, .24, .3, 0, eq(230, 0, ((2600, 2, 1),)), (-6, 2, .01, .15), .007, 0, 0, .12, early=.02)
    p.part("trumpets", who("trumpets"), -4, .35, .18, .35, 0, eq(230, 0, ((1900, 2, 1),)), None, .006), p.part("bones", who("trombones"), -4, -.3, .18, .35, 0, eq(90), None, .006), p.part("tuba", who("tuba"), -8, 0, .1, .3, 0, eq(45), None, .006)
    p.part("sax", who("sax"), -2, -.3, .18, .35, 0, eq(150, 0, ((2600, 3, 1),)), (-6, 2, .01, .15), .008, early=.03)
    p.part("cellobows", who("cellobows"), -3, -.45, .2, .3, 0, eq(80, 0, ((1800, 2, 1),)), None, .006), p.part("violabows", who("violabows"), -5, -.2, .22, .3, 0, eq(170, 0, ((2400, 2, 1),)), None, .006), p.part("bows", who("bows"), -4, .4, .24, .3, 0, eq(230, 0, ((3000, 3, 1),)), None, .006)
    p.part("violins", who("violins"), -3, .35, .4, .2, 0, eq(230, 0, ((2800, 2, 1),)), None, .008, .1, early=.05), p.part("horns", who("horns"), -4, -.3, .4, .25, 0, eq(120), None, .01, .1, early=.05)
    p.part("marimba", who("marimba"), -4, .3, .2, .3, 0, eq(160), None, .005), p.part("plucks", who("plucks"), -5, -.35, .3, .3, 0, eq(200), None, .007), p.part("bells", who("glock"), -14, .4, .4, .2, 0, eq(600), None, .005)
    p.part("iron", who("perc"), -9, .5, .3, .5, 0, eq(300, 9000), None, .004), p.part("timpani", who("timpani"), -6, 0, .3, .3, 0, eq(45), None, .005)
    for s, at in (("L", -.88), ("R", .88)):
        p.part("loud" + s, who("loud"), -7, at, .05, .2, 0, eq(100, 6500, ((380, -4, 1), (2300, 2, .8))), None, .006)
    a, b, c = "Em|Em|C|D|Em|G|C|B7", "G|D|Em|C|G|D|Am|B7", "Em|F|Em|F|C|D|B|B7"
    cs = chords("|".join((a, a, b, c, a)))
    hoofs = tuple((k + q, ln, w) for k, w in ((0, 0), (1, 0), (2, 2), (3, 0)) for q, ln in ((0, .42), (.5, .2), (.75, .2)))
    bass(p, "bass", cs[:24] + cs[32:], hoofs[:9] + ((3, .42, 1), (3.5, .2, 1), (3.75, .2, 4)), .85, 28), bass(p, "deep", cs[8:24] + cs[32:], hoofs, .7, 28)
    bass(p, "bass", cs[24:32], ((0, .4, 0), (1.5, .4, 0), (2.5, .4, 2), (3.5, .4, 1)), .8, 28)
    full = list(range(8, 24)) + list(range(32, 40))
    groove(p, range(0, 8), "X.....x.X.......", "o.ooX.oxo.ooX.ox", "................", (), .6)
    groove(p, full, "X..xX...X.x.X...", "o.ooX.oxo.ooX.oo", "x...x.x...x.x..x", (2.5,), .7)
    groove(p, range(24, 32), "X.......x.......", "................", "................", (), .5)
    for k in range(48):                         # it is coming; it is definitely coming
        if k % 4 != 1:
            p.play("snare", "tap" if k < 30 else "snare", 116 + k * .25, 0, .2 + .015 * k)
    p.pattern("iron", "anvil", full, "....x.......x..o", .6), p.pattern("iron", "brake", range(24, 32), "..x....x.o......", .5)
    p.pattern("clap", "clap", list(range(16, 24)) + list(range(32, 40)), "....X.......X...", .8), shuffle(p, range(0, 40), .5, "Xoxxxoxo Xoxoxoxx"), congas(p, range(24, 32), .85)
    for bar, how in ((7, 1), (15, 0), (23, 2), (39, 0)):
        fill(p, bar, how)
    crash(p, 0, 8, 16, 24, 32), rise(p, 8), rise(p, 16), rise(p, 32, 8, 1)
    strum(p, "gut", cs[:24] + cs[32:], "D.xuD.xuD.xuDudu", .8, 52, 5), strum(p, "gut", cs[24:32], "D.....u.D.......", .7, 52, 5)
    for i, (at, d, root, ks) in enumerate(cs):
        lo, mid = 36 + root, near(root, ks[:3], 62)
        for k in range(4):
            for q, v in ((0, .85), (.5, .6), (.75, .65)):
                if i // 8 != 3:
                    p.play("cellobows", lo + (7 if k == 2 else 0), at + k + q, .3, v * .9), p.play("violabows", mid[(k + (q > .5)) % 3], at + k + q, .3, v * .8)
    arp(p, "bows", cs[16:24], .7, 78, .25, (0, 1, 2, 1, 2, 1, 0, 1)), arp(p, "bows", cs[32:], .6, 78, .25, (2, 1, 0, 1, 2, 1, 0, 2))
    chug(p, "loud", cs[8:16], (0, .5, .75, 1, 1.5, 1.75, 2, 2.5, 2.75, 3, 3.5, 3.75), .75, 40), power(p, "loud", cs[16:24], ((0, 1.9), (2, 1.9)), .8, 40), power(p, "loud", cs[32:], ((0, .9), (1, .4), (1.5, .45), (2, .9), (3, .9)), .85, 40)
    one = ">e5:.75 e5:.25 g5:.5 b5:1 a5:.5 g5:.5 f#5:.5 | >g5:.5 e5:1 r:.5 b4:.5 e5:.5 g5:1 | >c6:.75 b5:.25 a5:.5 g5:1 a5:.5 b5:.5 g5:.5 | >a5:.5 f#5:1 r:.5 d5:.5 f#5:.5 a5:1 | "
    one += ">e5:.75 e5:.25 g5:.5 b5:1 a5:.5 g5:.5 f#5:.5 | >b5:.5 >d6:1 r:.5 b5:.5 a5:.5 g5:1 | >c6:.75 b5:.25 a5:.5 g5:.5 >e6:1 d6:.5 c6:.5 | >b5:1 d#5:.5 f#5:.5 >b5:1 r:1"
    p.tune("sax", one, 0, .85, -12, legato=.8), p.tune("plucks", one, 0, .8), p.tune("marimba", one, 0, .5)
    p.tune("trumpet", one, 8, .9, scoop=.25, shake=.12, legato=.84), p.tune("trumpets", third(one, "E F# G A B C D"), 8, .55, legato=.7), p.tune("bells", one, 8, .5, 12)
    shout = "r:3 b4:.5 >e5:.5 | r:3.5 >b5:.5 | r:3 g5:.5 >c6:.5 | r:3 a5:.5 >d6:.5 | r:3 b4:.5 >e5:.5 | r:3 d5:.5 >g5:.5 | r:4 | f#5+b4:.5 r:.5 a5+d#5:.5 r:.5 >b5+f#5:.5 b5+f#5:.5 >b5+f#5:.5 r:.5"
    p.tune("trumpets", shout, 8, .8, legato=.7), p.tune("bones", shout, 8, .85, -12, .7)
    two = "g5:.5 >d6:.75 b5:.75 d6:.5 e6:.5 d6:1 | f#5:.5 >d6:.75 a5:.75 d6:.5 e6:.5 d6:1 | g5:.5 >e6:.75 b5:.75 e6:.5 f#6:.5 g6:1 | >e6:2 c6:1 g5:1 | "
    two += "g5:.5 >d6:.75 b5:.75 d6:.5 e6:.5 d6:1 | f#5:.5 >d6:.75 a5:.75 d6:.5 f#6:.5 a6:1 | c6:1 >e6:1 a5:1 c6:1 | b5:1 f#5:.5 a5:.5 >d#6:1 r:1"
    p.tune("violins", two, 16, .9), p.tune("trumpet", two, 16, .75, -12, scoop=.2, shake=.12), p.tune("horns", "g3+d4:3 b3:1 | f#4+d4:3 a3:1 | g4+e4:4 | g4+c4:4 | b3+d4:3 g3:1 | a3+d4:4 | c4+e4:4 | b3+f#4:3 r:1", 16, .8), p.tune("bells", two, 16, .4)
    stab(p, "bones", cs[16:24] + cs[32:], (0, 1.5, 3), .8, 52, .3), stab(p, "tuba", [(x, d, r, (0,)) for x, d, r, k in cs[8:24] + cs[32:]], (0, 2), .8, 40, .5)
    climb = "e4:.5 g4:.5 b4:.5 e5:.5 d5:.5 b4:.5 g4:.5 b4:.5 | f4:.5 a4:.5 c5:.5 f5:.5 e5:.5 c5:.5 a4:.5 c5:.5 | g4:.5 b4:.5 e5:.5 g5:.5 f#5:.5 e5:.5 b4:.5 e5:.5 | a4:.5 c5:.5 f5:.5 a5:.5 g5:.5 f5:.5 c5:.5 f5:.5 | "
    climb += "g4:.5 c5:.5 e5:.5 g5:.5 e5:.5 g5:.5 c6:.5 g5:.5 | a4:.5 d5:.5 f#5:.5 a5:.5 f#5:.5 a5:.5 d6:.5 a5:.5 | b4:.5 d#5:.5 f#5:.5 b5:.5 d#5:.5 f#5:.5 b5:.5 d#6:.5 | f#5:.5 b5:.5 d#6:.5 f#6:.5 b5:.5 d#6:.5 >f#6:.5 a6:.5"
    p.tune("plucks", climb, 24, .85), p.tune("marimba", climb, 24, .8), p.tune("cellobows", climb, 28, .8, -12), p.tune("bows", climb, 28, .75)
    p.tune("sax", "r:2 b4:.5 e5:.5 >g5:1 | f5:.5 e5:.5 c5:3 | r:2 e5:.5 g5:.5 >b5:1 | a5:.5 g5:.5 f5:3 | r:4 | r:4 | r:4 | r:4", 24, .85, scoop=.6, shake=.2), p.tune("horns", "e4+g4:4 | f#4+a4:4 | f#4+b4:4 | a4+d#5:3 r:1", 28, .8)
    p.tune("trumpet", one, 32, 1, scoop=.25, shake=.14, legato=.84), p.tune("violins", one, 32, .8, 12), p.tune("sax", third(one, "E F# G A B C D"), 32, .75, legato=.8), p.tune("horns", one, 32, .7, -12), p.tune("trumpets", shout, 32, .85, legato=.7), p.tune("bones", shout, 32, .85, -12, .7)
    for bar, m in ((0, 40), (8, 40), (16, 43), (24, 40), (31, 47), (32, 40), (39, 47)):
        p.play("timpani", m, bar * 4, 2, .85)
    return p.mix(glue=(-4, 2.6), loud=-14)


def files():                                    # (tune, layer, its file)
    return [(k, s, os.path.join(HERE, "music", name + (str(s + 1) if n > 1 else "") + ".mp3")) for k, (name, n) in enumerate(TUNES) for s in range(n)]


if __name__ == "__main__":
    import studio
    for name in sys.argv[2:] or [n for n, _ in TUNES]:
        n = dict(TUNES)[name]
        got = globals()[name]()
        got = got if len(got) == n else [sum(got)]
        for s, a in enumerate(got):
            studio.save(a, os.path.join(sys.argv[1], name + (str(s + 1) if n > 1 else "") + ".mp3"))
