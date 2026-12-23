#!/usr/bin/env python3
"""Writes art/tunes/*.oom, the tunes that come with Oompah (original music;
0.99). A melody is notes with their lengths in sixteenths: "C5:4 r:2 E5:2".
    python3 tools/tunes.py
"""
import os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "tunes")
STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
CHORDS = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 10), "m7": (0, 3, 10), "M7": (0, 4, 11)}


def pitch(name):
    p = STEP[name[0]]
    rest = name[1:]
    if rest[:1] in "#b" and rest:
        p += 1 if rest[0] == "#" else -1
        rest = rest[1:]
    return p, rest


def note(name):
    p, octave = pitch(name)
    return 12 * (int(octave) + 1) + p


def line(text):
    out, at = [], 0
    for w in text.split():
        n, length = w.split(":")
        if n != "r":
            out.append((at, int(length), note(n)))
        at += int(length)
    assert at == 32, (at, text)
    return out


def chord(name, about):
    """Its three notes, as near `about` as can be."""
    root, kind = pitch(name)
    return [min((p for p in range(24, 100) if p % 12 == (root + i) % 12), key=lambda p: abs(p - about + 0.1)) for i in CHORDS[kind]]


def bass(name, about=40):
    root, _ = pitch(name)
    return min((p for p in range(26, 60) if p % 12 == root), key=lambda p: abs(p - about))


class Tune:
    def __init__(self, tempo, swing, key, scale, players, drums=200):
        self.head = ["Oompah tune 1", "tempo %d" % tempo, "swing %d" % swing, "key %d %d" % (key, scale)]
        self.head += ["player %d %s %d %d %d 0" % ((i,) + p) for i, p in enumerate(players)] + ["drums %d 0" % drums]
        self.parts = []

    def part(self, notes, beats):
        out = ["part %s" % chr(65 + len(self.parts))]
        for k, ns in enumerate(notes):
            ns = sorted(ns)
            assert len(ns) <= 96 and all(24 <= p <= 107 and at + n <= 32 for at, n, p in ns)
            for i in range(0, len(ns), 8):
                out.append("notes %d %s" % (k, " ".join("%d %d %d" % n for n in ns[i:i + 8])))
        for d, row in beats.items():
            row = row.replace(" ", "")
            row = (row * 4)[:32]
            assert len(row) == 32
            out.append("beat %s %s" % (d, row))
        self.parts.append(out)

    def write(self, name, order):
        assert all(ord(c) - 65 < len(self.parts) for c in order) and len(order) <= 32 and len(self.parts) <= 12
        with open(os.path.join(OUT, name + ".oom"), "w") as f:
            f.write("\n".join(self.head + ["order " + order] + [x for p in self.parts for x in p]) + "\n")


def oompah(chords):
    """Tuba on the beat, the band after it; a chord to each half bar."""
    low, mid = [], []
    for i, c in enumerate(chords):
        r = bass(c)
        low += [(i * 8, 3, r), (i * 8 + 4, 3, r - 5 if r - 5 >= 28 else r + 7)]
        for p in chord(c, 60):
            mid += [(i * 8 + 2, 1, p), (i * 8 + 6, 1, p)]
    return mid, low


def town_band():
    t = Tune(116, 30, 5, 1, [("brass", 200, 128, 20), ("flute", 150, 80, 40), ("organ", 90, 176, 0), ("tuba", 220, 128, 0)], 190)
    march = {"kick": "X.......X.......", "snare": "....X.......X.xx", "hat": "..x...x...x...x."}
    loud = dict(march, open="x...............................", snare="....X..x....X.xx....X..x....XxXX")
    tunes = [
        ("F F C7 C7", "C5:3 A4:1 F4:2 A4:2 C5:4 F5:4 E5:3 D5:1 C5:2 Bb4:2 G4:4 r:4", "r:8 A5:2 C6:2 A5:4 r:8 G5:2 Bb5:2 G5:4"),
        ("C7 C7 F F", "C5:3 Bb4:1 G4:2 Bb4:2 C5:4 E5:4 D5:3 C5:1 A4:2 C5:2 F4:4 r:4", "r:8 E5:2 G5:2 E5:4 r:8 F5:2 A5:2 C6:4"),
        ("F F7 Bb Gm", "C5:3 A4:1 F4:2 A4:2 C5:4 Eb5:4 D5:3 Bb4:1 D5:2 F5:2 G5:6 F5:2", "r:8 A5:2 C6:2 Eb6:4 D6:4 Bb5:4 D6:4 r:4"),
        ("F C7 F F", "A5:2 F5:2 C5:2 A4:2 G4:2 C5:2 E5:2 G5:2 F5:4 C5:2 C5:2 F5:4 r:4", "C6:4 A5:4 Bb5:4 G5:4 A5:8 r:8"),
        ("Bb Bb F F", "D5:6 Eb5:2 D5:2 Bb4:2 F4:4 C5:6 D5:2 C5:2 A4:2 F4:4", "F5:2 r:2 F5:2 r:2 D5:4 r:4 F5:2 r:2 F5:2 r:2 A5:4 r:4"),
        ("C7 C7 F F7", "Bb4:2 C5:2 E5:2 G5:2 Bb5:4 G5:4 A5:3 G5:1 F5:2 E5:2 F5:4 r:4", "G5:4 E5:4 G5:4 Bb5:4 C6:8 A5:4 Eb5:4"),
    ]
    for i, (ch, tune, flute) in enumerate(tunes):
        mid, low = oompah(ch.split())
        t.part([line(tune), line(flute), mid, low], loud if i in (3, 5) else march)
    t.part([line("F5:2 C5:2 A4:2 C5:2 F5:4 A5:4 F5:4 r:12"), line("A5:2 F5:2 C5:2 F5:2 A5:4 C6:4 A5:4 r:12"),
            [(0, 1, p) for p in chord("F", 60)] + [(8, 1, p) for p in chord("C7", 60)] + [(12, 1, p) for p in chord("C7", 60)] + [(16, 4, p) for p in chord("F", 60)],
            line("F2:3 r:1 C3:3 r:1 C3:3 r:1 C3:3 r:1 F2:4 r:12")], {"kick": "X.......X...X...X...............", "snare": "....X..xX.xxXxxxX...............", "open": "................X..............."})
    t.write("Town Band", "ABCDABCDEFEFABCDG")


def night_bus():
    t = Tune(104, 0, 9, 2, [("saw", 150, 128, 90), ("pluck", 170, 70, 110), ("strings", 120, 180, 40), ("rubber", 220, 128, 0)], 210)
    beat = {"kick": "X.....X...X.....", "snare": "....X.......X...", "hat": "x.x.X.x.x.x.X.xx"}
    thin = {"kick": "X...............", "hat": "..x...x...x...x."}
    full = dict(beat, open="..............x.", clap="....X.......X...")

    def under(chords):
        pl, st, lo = [], [], []
        for i, c in enumerate(chords.split()):
            n = chord(c, 67)
            tones = [n[0], n[1], n[2], n[0] + 12 if n[0] + 12 < 90 else n[0]]
            for k, j in enumerate((0, 2, 1, 3, 2, 1, 3, 2)):
                pl.append((i * 8 + k, 1, tones[j]))
            st += [(i * 8, 8, p) for p in chord(c, 57)]
            r = bass(c, 36)
            lo += [(i * 8, 2, r), (i * 8 + 3, 1, r), (i * 8 + 4, 1, r + 12), (i * 8 + 6, 2, r)]
        return pl, st, lo
    a, b = "Am7 Am7 FM7 G", "FM7 G Am7 Em7"
    for ch, tune, drums, bare in [
            (a, "r:32", thin, True), (b, "r:32", beat, False),
            (a, "E5:6 D5:2 C5:4 A4:4 r:2 C5:2 D5:2 E5:2 D5:4 B4:4", beat, False), (b, "C5:6 A4:2 B4:4 D5:4 C5:8 B4:4 G4:4", beat, False),
            (a, "E5:3 E5:1 G5:4 E5:2 D5:2 C5:4 A5:6 G5:2 E5:4 D5:4", full, False), (b, "C5:2 E5:2 A5:4 G5:2 D5:2 B4:4 A4:12 r:4", full, False),
            (b, "C6:4 B5:4 G5:4 D5:4 E5:12 G5:2 B5:2", full, False), (a, "A4:16 r:16", thin, True)]:
        pl, st, lo = under(ch)
        t.part([line(tune), pl, st, [] if bare else lo], drums)
    t.write("Night Bus", "ABCDCDEFEFGFCDEFGFBH")


def coin_slot():
    t = Tune(150, 0, 7, 1, [("square", 170, 128, 50), ("thin", 130, 60, 60), ("square", 90, 196, 0), ("chip", 230, 128, 0)], 180)
    beat = {"kick": "X...X...X...X...", "snare": "....X.......X...", "hat": "..X...X...X...X."}
    busy = {"kick": "X..X..X.X..X..X.", "snare": "....X..x.x..X..x", "hat": "x.X.x.X.x.X.x.X."}

    def under(chords):
        arp, lo = [], []
        for i, c in enumerate(chords.split()):
            n = chord(c, 71)
            arp += [(i * 8 + k, 1, n[k % 3] + (12 if k % 4 == 3 and n[k % 3] < 80 else 0)) for k in range(8)]
            r = bass(c, 40)
            lo += [(i * 8 + k, 1, r + (12 if k % 4 == 2 else 0)) for k in (0, 2, 3, 4, 6, 7)]
        return arp, lo
    for ch, tune, echo, drums in [
            ("G D Em C", "G5:2 B5:2 D6:2 B5:2 A5:3 F#5:1 D5:4 E5:2 G5:2 B5:2 G5:2 C6:3 B5:1 G5:4", "r:4 D5:4 r:4 A4:4 r:4 E5:4 r:4 C5:4", beat),
            ("G D C D", "G5:2 B5:2 D6:2 G6:2 F#6:3 D6:1 A5:4 E6:2 D6:2 C6:2 B5:2 A5:4 D5:4", "r:4 D5:4 r:4 D5:4 r:4 E5:4 r:4 F#5:4", beat),
            ("Em C G D", "E5:1 G5:1 B5:2 E6:4 C6:1 E6:1 G6:2 E6:4 D6:1 B5:1 G5:2 B5:4 A5:2 F#5:2 A5:2 C6:2", "B4:8 C5:8 D5:8 A4:8", busy),
            ("C D G G", "E6:2 C6:2 G5:2 E5:2 D6:2 A5:2 F#5:2 D5:2 G5:2 B5:2 D6:2 G6:6 r:4", "G4:8 A4:8 B4:4 D5:4 G5:4 r:4", busy),
            ("Eb F Eb F", "G5:4 Bb5:4 A5:4 C6:4 Bb5:4 Eb6:4 F6:2 Eb6:2 C6:2 A5:2", "Eb5:8 F5:8 G5:8 A5:8", busy),
            ("G G G G", "G6:2 D6:2 B5:2 G5:2 D5:2 B4:2 G4:4 G4:4 r:12", "B5:2 G5:2 D5:2 B4:2 G4:2 D4:2 B3:4 B3:4 r:12", {"kick": "X...X...X...X...X...............", "snare": "............XXXXX...............", "open": "................X..............."})]:
        arp, lo = under(ch)
        if ch == "G G G G":
            arp, lo = [], line("G3:2 r:2 D3:2 r:2 B2:2 r:2 G2:4 G2:4 r:12")
        t.part([line(tune), line(echo), arp, lo], drums)
    t.write("Coin Slot", "ABABCDCDEABCDEABF")


def cat_asleep():
    t = Tune(72, 60, 2, 1, [("box", 230, 128, 130), ("piano", 150, 90, 60), ("strings", 90, 170, 30), ("pluck", 190, 128, 20)], 90)
    soft = {"hat": "....x.......x...", "kick": "x..............."}

    def under(chords):
        ep, st, lo = [], [], []
        for i, c in enumerate(chords.split()):
            ep += [(i * 8 + 4 + k, 4 - k, p) for k, p in enumerate(chord(c, 62))]
            st += [(i * 8, 8, p) for p in chord(c, 57)]
            lo.append((i * 8, 8, bass(c, 41)))
        return ep, st, lo
    for ch, tune in [
            ("DM7 Bm7 GM7 A7", "F#5:4 A5:4 D6:6 C#6:2 B5:4 A5:4 E5:8"), ("F#m7 Bm7 Em7 A7", "A5:4 F#5:4 D5:6 E5:2 G5:4 F#5:4 E5:8"),
            ("GM7 A7 F#m7 Bm7", "B5:6 D6:2 C#6:4 A5:4 A5:6 C#6:2 B5:4 F#5:4"), ("Em7 A7 DM7 DM7", "G5:4 B5:4 A5:4 C#5:4 D5:12 r:4"),
            ("GM7 A7 DM7 DM7", "D6:4 B5:4 A5:4 E5:4 D5:16")]:
        t.part([line(tune)] + list(under(ch)), soft)
    t.write("Cat Asleep", "ABCDABCDCE")


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    town_band()
    night_bus()
    coin_slot()
    cat_asleep()
