"""Who plays in VECTOR's band: see studio.py for where they come from."""
import re

from studio import Drum, Hits, Sampled, Synth, note

V, O, F = "vcsl", "VSCO-2-CE", "freepats"
ID = V + "/Idiophones/Struck Idiophones/"
MB = V + "/Membranophones/Struck Membranophones/"


def bass_note(b):                               # these say no octave: its four strings go up from E
    b = b[:-1] if b == "E2" else b
    return 28 + (note(b + "0") - 4 - note("c0")) % 12


saw, square = (lambda k: 1 / k), (lambda k: 1 / k if k % 2 else .12 / k)
PLAYERS = dict(
    kit=lambda: Hits(
        snare=(MB + "Snare Drum, Modern 1", "HitSN_v[79]"), tap=(MB + "Snare Drum, Modern 1", "HitSN_v[35]|taps"), roll=(MB + "Snare Drum, Modern 1", "rollSN"),
        rim=(MB + "Snare Drum, Modern 3", "rimshot"), stick=(MB + "Snare Drum, Modern 3", "Xstick"),
        hat=(ID + "Hi-Hat Cymbal", "HitC_v[34]"), tick=(ID + "Hi-Hat Cymbal", "HitC_v[12]"), open=(ID + "Hi-Hat Cymbal", "HitO_|HitLoose"),
        high=(MB + "Tom 1", "HitS_v[34]"), low=(MB + "Tom 2", "HitS_v[34]"),
        crash=(ID + "Clash Cymbals 1", "crash1_(ff|mf)"), splash=(ID + "Clash Cymbals 1", "short"), ride=(ID + "Suspended Cymbal 1", "hit_stick_(f|mp)"), wash=(ID + "Suspended Cymbal 1", "hit_(f|mp)1"), rise=(ID + "Suspended Cymbal 1", "cresc_2s"), swift=(ID + "Suspended Cymbal 1", "cresc_1")),
    perc=lambda: Hits(
        shake=(ID + "Shaker, Small", "HighFaster_Down"), back=(ID + "Shaker, Small", "HighFaster_Up"), tamb=(ID + "Tambourine 1", "Hit|Shake"), clap=(ID + "Claps", "Clap_rr"), cabasa=(ID + "Cabasa", "Rub"),
        conga=(MB + "Conga", "^Conga_HitN_v[23]"), quinto=(MB + "Conga", "^Quinto_HitN_v[23]"), tumba=(MB + "Conga", "^Tumba_HitN_v[34]"), slap=(MB + "Conga", "^Conga_HitFM_v2"),
        bongo=(MB + "Bongos", "BongoH_Hit1"), bongo2=(MB + "Bongos", "BongoL_Hit1"), frame=(MB + "Frame Drum", "v[34]|[fm]f|Hit"),
        anvil=(ID + "Anvil", "Hit1"), anvil2=(ID + "Anvil", "Hit[23]"), brake=(ID + "Brake Drum", "."), chimes=(ID + "Mark Trees", "asc1|fastAsc"), fall=(ID + "Mark Trees", "desc|Desc"),
        big=(MB + "Bass Drum 2", "hit_f"), under=(MB + "Bass Drum 2", "cresc_med")),
    drum=lambda: Drum(),
    bass=lambda: Sampled(F + "/electric-bass-YR/samples/finger", "", "held", .06, 0, bass_note),
    pick=lambda: Sampled(F + "/electric-bass-YR/samples/pick", "", "held", .05, 0, bass_note),
    clean=lambda: Sampled(F + "/electric-guitar-FSBS-clean", ["soft", r"s\d_0"], "held", .05),
    loud=lambda: Sampled(F + "/electric-guitar-FSBS-dist2", r"s\d_0", "held", .06),
    spanish=lambda: Sampled(F + "/spanish-classical-guitar", "", "held", .12),
    marimba=lambda: Sampled(ID + "Marimba", ["soft", "med", "loud"]),
    vibes=lambda: Sampled(ID + "Vibraphone", ["_v1", "_v2"], "held", .5),
    glock=lambda: Sampled(ID + "Glockenspiel", ["medium", "loud"]),
    chimes=lambda: Sampled(ID + "Hand Chimes", "", "struck"),
    timpani=lambda: Sampled(MB + "Timpani 1", r"Hit_v[34]", "struck", octave=0, names=lambda b: {"1": 41.5, "2": 46.85, "3": 49.55, "4": 52.5, "5": 54.6}[re.search(r"Timpani(\d)", b)[1]], floor=39),
    piano=lambda: Sampled(V + "/Chordophones/Zithers/Grand Piano, Steinway B", "Sus", "held", .16),
    sax=lambda: Sampled(V + "/Aerophones/Reed Aerophones/Tenor Saxophone", "NV_Main", "held", .08),
    saxes=lambda: Sampled(V + "/Aerophones/Reed Aerophones/Tenor Saxophone/Staccato", "", "held", .06),
    violins=lambda: Sampled(O + "/Strings/Violin Section/susVib", ["_v1", "_v2"], "held", .18),
    bows=lambda: Sampled(O + "/Strings/Violin Section/Spic", ["_v1", "_v2|_v3"], "struck"),
    plucks=lambda: Sampled(O + "/Strings/Violin Section/Pizz", "", "struck"),
    violas=lambda: Sampled(O + "/Strings/Viola Section/susvib", "", "held", .18),
    violabows=lambda: Sampled(O + "/Strings/Viola Section/spic", "", "struck"),
    cellos=lambda: Sampled(O + "/Strings/Cello Section/susvib", "", "held", .18),
    cellobows=lambda: Sampled(O + "/Strings/Cello Section/spic", "", "struck"),
    cellopluck=lambda: Sampled(O + "/Strings/Cello Section/pizzT", "", "struck"),
    harp=lambda: Sampled(O + "/Strings/Harp", "", "struck"),
    violin=lambda: Sampled(O + "/Strings/Solo Violin/Arco Vib", "", "held", .12),
    trumpet=lambda: Sampled(O + "/Brass/Trumpet/susvib", ["_v1", "_v2"], "held", .08),
    trumpets=lambda: Sampled(O + "/Brass/Trumpet/stac", ["_v1|_v2", "_v3"], "held", .06),
    horns=lambda: Sampled(O + "/Brass/F Horn/sus", ["_v1|_v2", "_v3|_v4"], "held", .12),
    trombone=lambda: Sampled(O + "/Brass/Tenor Trombone/sus", "", "held", .1),
    trombones=lambda: Sampled(O + "/Brass/Tenor Trombone/stac", ["_v1|_v2", "_v3|_v4"], "held", .06),
    tuba=lambda: Sampled(O + "/Brass/Tuba/stac", "", "held", .06),
    flute=lambda: Sampled(O + "/Woodwinds/Flute/susvib", "", "held", .09),
    clarinet=lambda: Sampled(O + "/Woodwinds/Clarinet/susLong", "", "held", .08),
    organ=lambda: Sampled(V + "/Aerophones/Edge-blown Aerophones/Renaissance Organ/Full", "", "held", .05, 2),    # the small one, with everything pulled out
    oboe=lambda: Sampled(O + "/Woodwinds/Oboe/Vib", "", "held", .09),
    bassoon=lambda: Sampled(O + "/Woodwinds/Bassoon/stac", "", "held", .06),
    # and what has a plug
    lead=lambda: Synth(saw, 5, 26, 5, .006, .09, (-9, 0, 8), .5, .75, 3, 0, .5),
    wall=lambda: Synth(saw, 7, 11, 2, .04, .25, (-15, -8, -2, 4, 9, 16), .95),
    zip=lambda: Synth(saw, 1.4, 22, 13, .002, .07, (-6, 6), .7, .25, 7),
    deep=lambda: Synth(square, 2.2, 13, 9, .003, .05, (0,), 0, .8, 5, .35),
    growl=lambda: Synth(saw, 3, 20, 6, .003, .05, (-7, 7), .15, .85, 4, .4),
    glass=lambda: Synth(lambda k: {1: 1, 2: .35, 4: .5, 7: .18, 11: .08}.get(k, 0), 2, 14, 6, .002, .5, (-3, 3), .6, .12, 2.6),
)
had = {}


def player(k):
    if k not in had:
        had[k] = PLAYERS[k]()
    return had[k]
