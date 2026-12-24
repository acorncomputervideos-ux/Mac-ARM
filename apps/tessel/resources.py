"""Death Keeps Time's resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
sys.path.insert(0, HERE)
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfTk"
NAME = "Death Keeps Time"
TAU = 2 * math.pi


def ring(t, f, parts, a=.002):
    return sum(v * math.sin(TAU * f * k * t) * _env(t, a, d) for k, v, d in parts)


def click(t):
    return .3 * _env(t, .0005, .006) * math.sin(TAU * 900 * t) + .1 * _env(t, .0003, .003) * _noise()


def chime(t):
    return .5 * ring(t, 880, ((1, .6, .5), (2.76, .3, .2), (5.4, .12, .08))) + (.5 * ring(t - .22, 698.5, ((1, .6, .6), (2.76, .3, .24), (5.4, .12, .08))) if t > .22 else 0)


def bell(t):
    return .55 * ring(t, 196, ((.5, .4, 1.6), (1, .7, 1.1), (1.19, .4, .8), (1.5, .3, .6), (2, .6, .5), (2.74, .25, .3), (3.76, .15, .2)))


def phone(t):                       # two and two, on a pair of little gongs
    on = t % 1.0 if t < .85 else 9
    if not (on < .36 or .5 < on < .86):
        return .05 * _env(max(0, t - .86), .001, .12) * math.sin(TAU * 1480 * t)
    k = int(t * 44) % 2
    return .3 * _env(t * 44 % 1 / 44, .0005, .02) * (math.sin(TAU * (1480, 1760)[k] * t) + .4 * math.sin(TAU * (3950, 4700)[k] * t))


def typing(t):
    a = 0.0
    for at, v in ((0, 1), (.13, .8), (.22, .9), (.38, .75), (.46, 1), (.62, .8)):
        if t >= at:
            a += v * (_env(t - at, .0003, .008) * _noise() * .5 + _env(t - at, .0005, .02) * math.sin(TAU * 310 * (t - at)) * .3)
    if t > .8:
        a += .3 * _env(t - .8, .001, .18) * math.sin(TAU * 2350 * t)
    return a


def glass(t):
    a = .4 * _env(t, .0005, .03) * _noise()
    for i, at in enumerate((0, .02, .05, .09, .11, .17, .24, .33)):
        if t > at:
            a += .16 * _env(t - at, .0005, .07) * math.sin(TAU * (2600 + (i * 977) % 2300) * (t - at))
    return a


def whistle(t):
    h = max(0, min(1, t / .02, (.9 - t) / .06))
    return h * (.26 * math.sin(TAU * 2350 * t + 1.2 * math.sin(TAU * 26 * t)) + .2 * math.sin(TAU * 2660 * t + math.sin(TAU * 26 * t)) + .05 * _noise())


def note(t):
    a = .3 * ring(t, 1046.5, ((1, .8, .3), (4, .2, .06)))
    return a + (.3 * ring(t - .1, 1568, ((1, .8, .5), (4, .2, .08))) if t > .1 else 0)


def steps(t):
    a = 0.0
    for i in range(4):
        u = t - i * .24
        if u >= 0:
            a += _env(u, .001, .03) * math.sin(TAU * (120 - i % 2 * 18) * u) * .6 + .16 * _env(u, .0005, .012) * _noise()
    return a


def bong(t):
    return .75 * ring(t, 110, ((.5, .5, 2.4), (1, .8, 1.8), (1.2, .5, 1.2), (1.5, .3, .9), (2, .5, .8), (2.5, .2, .5), (3, .16, .4)), .004)


def pips(t):
    k = int(t / .5)
    d = .1 if k < 3 else .42
    u = t - k * .5
    return .3 * math.sin(TAU * 1000 * t) * max(0, min(1, u / .004, (d - u) / .004)) if k < 4 else 0.0


def resources(rf, r):
    import art
    import music
    import story
    appres.standard(rf, r, NAME, CREATOR, "4.1",
                    "London, 1926: Sir Hector Marchbanks has been shot in a locked study, and Mr. Anatole Tessel does not believe the clock.",
                    [("File", ["New Case…/N", "Open…/O", "-", "Save/S", "Save As…", "-", "Quit/Q"]),
                     ("Case", ["Notebook/B", "Deduction Board/D", "Show What Can Be Clicked/K", "-", "Slow Talk", "Normal Talk", "Quick Talk", "-", "Music/M", "Sounds", "Voices", "-", "Opening Titles", "The Parlour Game", "The Short Cases", "The Album", "What Has Been Said/R"])],
                    icons.tessel_app(), (960, 600), 16384,
                    snds=[(200, click, .04), (201, chime, 1.3), (202, bell, 2.6), (203, phone, 1.2), (204, typing, 1.1), (205, glass, .6), (206, whistle, .9),
                          (207, note, .7), (208, steps, .95), (209, bong, 3.6), (210, pips, 2.0)],
                    docs=[(b"NfTS", icons.tessel_document())])
    rf.add(b"NfTs", 128, story.pack(art).blob())
    rf.add(b"NfTa", 128, art.blob())
    for k, b in enumerate(music.all_blobs()):
        rf.add(b"NfTm", 129 + k, b)
    alerts(rf, r)


def alerts(rf, r):
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (90, 300, 110, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 80, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(122, 400, 129))
    rf.add(b"DITL", 130, r.ditl_res([(r.BUTTON, (70, 300, 90, 380), "Save"), (r.BUTTON, (70, 206, 90, 286), "Cancel"),
                                     (r.BUTTON, (70, 74, 90, 174), "Don't Save"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Save this case before you leave it?")]))
    rf.add(b"ALRT", 130, r.alrt_res(102, 400, 130))
    rf.add(b"DITL", 131, r.ditl_res([(r.BUTTON, (70, 290, 90, 380), "Leave"), (r.BUTTON, (70, 196, 90, 276), "Cancel"),
                                     (r.STATTEXT | r.DISABLED, (10, 74, 60, 384), "Somebody is speaking, and the case cannot be saved just now. Leave it all the same?")]))
    rf.add(b"ALRT", 131, r.alrt_res(102, 400, 131))
