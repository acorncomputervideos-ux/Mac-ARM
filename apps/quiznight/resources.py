"""Quiz Night's resources (original); tools/mkapp.py runs it."""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
sys.path.insert(0, HERE)
import appres  # noqa: E402
import icons  # noqa: E402
import art  # noqa: E402
from jingles import tune  # noqa: E402
from sounds import _env, _noise, ui_mew  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfQn"
NAME = "Quiz Night"
TAU = 2 * math.pi


def questions():
    """The questions, looked over: a mistake stops the build."""
    text = open(os.path.join(HERE, "questions.txt"), encoding="ascii").read()
    seen, count = set(), []
    for n, line in enumerate(text.splitlines(), 1):
        if line.startswith("#"):
            count.append(0)
        elif line and not line.startswith(";"):
            p = line.split("|")
            ask = re.sub(r"\W", "", p[0].lower())
            if len(p) != 5 or not all(p) or len(set(p[1:])) != 4 or ask in seen or len(p[0]) > 78 or max(map(len, p[1:])) > 25:
                raise SystemExit("questions.txt, line %d: %s" % (n, line))
            seen.add(ask)
            count[-1] += 1
    if len(count) != 6 or min(count) < 40 or max(count) > 224:
        raise SystemExit("questions.txt: %s" % count)
    return text.encode("ascii")


def knock(t, f, d):                             # wood on wood
    return _env(t, 0.0005, d) * (math.sin(TAU * f * t) + 0.5 * math.sin(TAU * f * 2.7 * t)) + 0.25 * _env(t, 0.0004, 0.004) * _noise()


def dice(t):
    return 0.42 * sum(knock(t - s, f, 0.014) for s, f in ((0, 700), (.09, 900), (.17, 640), (.26, 980), (.33, 720), (.45, 600), (.6, 540)) if t >= s)


def step(t):
    return 0.4 * knock(t, 420, 0.02)


def wrong(t):
    return 0.4 * sum(min((t - s) / 0.01, 1) * math.exp(-(t - s) / 0.16) * (math.sin(TAU * f * (t - s)) + 0.35 * math.sin(TAU * 2 * f * (t - s))) for s, f in ((0, 247), (.2, 196)) if t >= s)


def buzzer(t):
    return 0.3 * min(t / 0.004, 1) * (1 if t < 0.3 else max(0, 1 - (t - 0.3) / 0.05)) * sum(math.sin(TAU * 165 * k * t) / k for k in (1, 3, 5, 7))


def resources(rf, r):
    C, E, G, C2, E2, G2 = 523.25, 659.25, 783.99, 1046.5, 1318.5, 1568.0
    appres.standard(rf, r, NAME, CREATOR, "2.0",
                    "General knowledge round a board in a pub, for two to four of you at one computer. Any chair can have a computer's player in it. Over eleven hundred questions.",
                    [("Game", ["Change Players/N", "Begin Again/R", "-", "How to Play\u2026", "Shuffle All the Questions", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Options", ["Sounds"])],
                    icons.quiznight_app(), (768, 480), 14336,
                    snds=[(200, dice, .75), (201, step, .1), (202, tune([(0, G)], .2), .5), (203, wrong, .7), (204, buzzer, .36),
                          (205, tune([(0, C), (.09, E), (.18, G), (.27, C2)], .24), .9),
                          (206, tune([(0, C), (.14, C), (.28, C), (.42, E), (.7, G), (.98, C2), (1.12, E2), (1.26, G2)], .5), 2.4), (207, ui_mew, .6)])
    rf.add(b"Quiz", 128, questions())
    rf.add(b"NfQa", 128, art.blob()[0])
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (120, 300, 140, 380), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 114, 384), "^0")]))
    rf.add(b"ALRT", 129, r.alrt_res(152, 400, 129))
