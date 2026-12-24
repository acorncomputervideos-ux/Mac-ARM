"""Knick-Knacks' resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfKn"
NAME = "Knick-Knacks"
TAU = 2 * math.pi


def knock(loud):                                # steel on steel
    def f(t):
        return loud * min(t / 0.0004, 1) * sum(g * math.exp(-t / d) * math.sin(TAU * h * t) for h, g, d in
                                               ((2310, .5, .02), (4170, .42, .012), (6840, .3, .008), (1240, .25, .012)))
    return f


def switch(t):
    return 0.5 * _env(t, 0.0004, 0.004) * _noise() + (0.35 * _env(t - 0.028, 0.0004, 0.006) * _noise() if t > 0.028 else 0)


class Swish:                                    # water and glass
    y = 0.0

    def __call__(self, t):
        self.y += (_noise() - self.y) * (0.12 + 0.2 * math.sin(math.pi * min(t / 0.45, 1)))
        return 0.55 * math.sin(math.pi * min(t / 0.45, 1)) * self.y


# The music box: "Silent Night" (Franz Gruber, 1818: nobody's any more), set for a comb of steel by us.
A, B_, C, D, E, F, G = 9, 11, 0, 2, 4, 5, 7
TUNE = [(G, 0, 3), (A, 0, 1), (G, 0, 2), (E, 0, 6), (G, 0, 3), (A, 0, 1), (G, 0, 2), (E, 0, 6),
        (D, 1, 4), (D, 1, 2), (B_, 0, 6), (C, 1, 4), (C, 1, 2), (G, 0, 6),
        (A, 0, 4), (A, 0, 2), (C, 1, 3), (B_, 0, 1), (A, 0, 2), (G, 0, 3), (A, 0, 1), (G, 0, 2), (E, 0, 6),
        (A, 0, 4), (A, 0, 2), (C, 1, 3), (B_, 0, 1), (A, 0, 2), (G, 0, 3), (A, 0, 1), (G, 0, 2), (E, 0, 6),
        (D, 1, 4), (D, 1, 2), (F, 1, 3), (D, 1, 1), (B_, 0, 2), (C, 1, 6), (E, 1, 6),
        (C, 1, 2), (G, 0, 2), (E, 0, 2), (G, 0, 3), (F, 0, 1), (D, 0, 2), (C, 0, 9)]
UNDER = "C C C C G G C C F F C C F F C C G G C C C G C C".split()         # a chord a bar


class Box:
    def __init__(self):
        self.on, step, at = [], 0.29, 0.3
        for n, up, long in TUNE:
            self.on.append((at, 523.25 * 2 ** (n / 12 + up), 0.24))
            at += long * step
        self.end, at = at, 0.3
        for bar, root in enumerate(UNDER):
            lo = 261.63 * 2 ** ({"C": 0, "F": 5, "G": -5}[root] / 12)
            for k, m in enumerate((1, 1.4983, 1.2599 * (2 if root == "C" else 1), 1.4983)):
                self.on.append((at + k * 1.5 * step, lo * m, 0.085))
            at += 6 * step
        self.on.sort()
        self.i, self.live = 0, []

    def __call__(self, t):
        while self.i < len(self.on) and self.on[self.i][0] <= t:
            self.live.append(self.on[self.i])
            self.i += 1
        self.live = [n for n in self.live if t - n[0] < 1.9]
        v = 0.0
        for s, f, g in self.live:
            u = t - s
            v += g * min(u / 0.002, 1) * (math.exp(-u / 0.55) * math.sin(TAU * f * u) + 0.3 * math.exp(-u / 0.16) * math.sin(TAU * f * 3.01 * u) + 0.12 * math.exp(-u / 0.05) * math.sin(TAU * f * 6.2 * u))
        return v


def resources(rf, r):
    box = Box()
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "A lava lamp, a snow globe to shake, and five steel balls to swing. Drag them about; click the lamp for another colour, and the key for a tune.",
                    [("File", ["Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"]),
                     ("Lamp", ["Lit/L", "-", "Sunset", "Lagoon", "Lime", "Grape", "Snowball"]),
                     ("Shelf", ["Dim the Lights/D", "Balls Never Stop", "-", "Music Box/M", "Shake the Globe/S", "-", "Sounds"])],
                    icons.knickknacks_app(), (720, 420), 9216,
                    snds=[(200, knock(0.16), 0.07), (201, knock(0.4), 0.09), (202, knock(0.8), 0.1), (203, switch, 0.06), (204, Swish(), 0.46),
                          (210, box, min(box.end + 1.5, 41.5))])
