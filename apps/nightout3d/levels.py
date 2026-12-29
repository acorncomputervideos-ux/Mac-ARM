#!/usr/bin/env python3
"""The ten levels of Edwin's Night Out 3D (original): each is laid a roof at a
time by something that walks along, turns, and remembers the way it came.
tests/host/test_nightout3d.c finds a way along each, and to every fish and
bell in it.

    levels.py OUT.bin
"""
import math
import random
import struct
import sys

F = dict(bounce=1, crumb=2, ice=4, ivy=8, round=16, orbit=32, ridge_x=64, ridge_z=128, show=256)
STYLE = {n: i for i, n in enumerate("flat slate chimney plank awning stone snow barge cog crumb crate ivy line ground pier mushroom clock house brass bed".split())}
THING = {n: i + 1 for i, n in enumerate("fish bell milk catnip home".split())}
FOE = {n: i + 1 for i, n in enumerate("pigeon hog dog owl magpie".split())}
PROP = {n: i for i, n in enumerate("lamp pots tree snowman vane bin face bunting plant barrel boat bench".split())}
DIR = ((0, 1), (1, 0), (0, -1), (-1, 0))


class Box:
    def __init__(self, x, z, w, d, top, bot, style, flags=0, rise=0, move=(0, 0, 0), period=0, phase=0, on=None):
        self.x, self.z, self.w, self.d, self.top, self.bot, self.style, self.flags = x, z, w, d, top, bot, style, flags
        self.rise, self.move, self.period, self.phase, self.on = rise, move, period, phase, on

    @property
    def high(self):
        return self.top + self.rise


class Level:
    def __init__(self, name, line, zone, height=30, floor=0, seed=1):
        self.name, self.line, self.zone, self.floor = name, line, zone, floor
        self.box, self.thing, self.foe, self.prop, self.path, self.side = [], [], [], [], [], []
        self.r = random.Random(seed)
        self.h, self.cur, self.prev, self.height, self.branch, self.bells = 0, None, None, height, None, 0

    # -- laying boxes
    def _add(self, b, path=True):
        self.box.append(b)
        i = len(self.box) - 1
        if path:
            self.prev, self.cur = self.cur, i
            (self.path if self.branch is None else self.branch).append(i)
        return i

    def start(self, w, d, style="flat"):
        self._add(Box(0, 0, w, d, self.height, self.floor, style))
        self.begin = (0, self.height, -d / 2 + 2.5)
        return self

    def on(self, gap, dy, w, d, style="flat", side=0, thick=None, flags="", ridge=None, move=None, period=0, phase=0, orbit=False):
        """The next box: gap beyond this one, dy higher; w across, d along, moved sideways."""
        c = self.box[self.cur]
        fx, fz = DIR[self.h]
        rx, rz = DIR[(self.h + 1) % 4]
        far = (c.d if fz else c.w) / 2 + gap + d / 2
        x, z = c.x + fx * far + rx * side, c.z + fz * far + rz * side
        bw, bd = (w, d) if fz else (d, w)
        fl = sum(F[n] for n in flags.split())
        rise = 0
        if ridge:                               # "along" the way, or "across" it
            northsouth = (ridge == "along") == bool(fz)
            fl |= F["ridge_z" if northsouth else "ridge_x"]
            rise = round((bw if northsouth else bd) / 2 * .55 * 16) / 16
        top = c.high + dy - rise
        mv = (0, 0, 0)
        if move:                                # (sideways, up, along)
            mv = (rx * move[0] + fx * move[2], move[1], rz * move[0] + fz * move[2])
            if orbit:
                fl |= F["orbit"]
        bot = self.floor if thick is None else top - thick
        return self._add(Box(x, z, bw, bd, top, bot, style, fl, rise, mv, period, phase))

    def atop(self, w, h, d, along=0, side=0, style="chimney", flags="", up=0):
        """Something standing on this box; not part of the way."""
        c = self.box[self.cur]
        fx, fz = DIR[self.h]
        rx, rz = DIR[(self.h + 1) % 4]
        x, z = c.x + fx * along + rx * side, c.z + fz * along + rz * side
        bw, bd = (w, d) if fz else (d, w)
        base = c.top + up
        i = self._add(Box(x, z, bw, bd, base + h + (c.rise if not up else 0), base - (.5 if not up else 0), style, sum(F[n] for n in flags.split()), on=self.cur), False)
        if style == "chimney":
            self.prop.append(("pots", x, self.box[i].top, z, 0))
        return i

    def turn(self, n):
        self.h = (self.h + n) % 4
        return self

    def off(self):                              # a way off the way: to a bell, and back again
        self.keep = (self.h, self.cur, self.prev)
        self.branch = [self.cur]

    def back(self):
        self.side.append(self.branch)
        self.h, self.cur, self.prev = self.keep
        self.branch = None

    # -- things
    def top_at(self, i, x, z):
        b = self.box[i]
        if not b.rise:
            return b.top
        e, half = (abs(z - b.z), b.d / 2) if b.flags & F["ridge_x"] else (abs(x - b.x), b.w / 2)
        return b.top + b.rise * (1 - min(e, half) / half)

    def spot(self, along, side):
        c = self.box[self.cur]
        fx, fz = DIR[self.h]
        rx, rz = DIR[(self.h + 1) % 4]
        x, z = c.x + fx * along + rx * side, c.z + fz * along + rz * side
        return x, self.top_at(self.cur, x, z), z

    def put(self, kind, along=0, side=0, up=1.0, arg=None):
        x, y, z = self.spot(along, side)
        if kind == "bell":
            arg, self.bells = self.bells, self.bells + 1
        self.thing.append((kind, x, y + up, z, self.cur if arg is None else arg, self.cur))

    def fish(self, n=3, side=0, gap=1.8, along=0, up=1.0):
        for k in range(n):
            self.put("fish", along + (k - (n - 1) / 2) * gap, side, up)

    def ring(self, n=6, r=2.5, up=1.0):
        for k in range(n):
            a = 2 * math.pi * k / n
            self.put("fish", r * math.cos(a), r * math.sin(a), up)

    def arc(self, n=3, up=3.4):                 # over the jump just made
        a, b = self.box[self.prev], self.box[self.cur]
        fx, fz = DIR[self.h]
        p0 = (a.x + fx * a.w / 2, a.z + fz * a.d / 2)
        p1 = (b.x - fx * b.w / 2, b.z - fz * b.d / 2)
        if fx:
            p0, p1 = (p0[0], max(min(p0[1], b.z + b.d / 2 - .5), b.z - b.d / 2 + .5)), (p1[0], max(min(p0[1], b.z + b.d / 2 - .5), b.z - b.d / 2 + .5))
        else:
            p0, p1 = (max(min(p0[0], b.x + b.w / 2 - .5), b.x - b.w / 2 + .5), p0[1]), (max(min(p0[0], b.x + b.w / 2 - .5), b.x - b.w / 2 + .5), p1[1])
        for k in range(n):
            t = (k + 1) / (n + 1)
            y = a.high + (b.high - a.high) * t + up * 4 * t * (1 - t) * .9 + .6
            self.thing.append(("fish", p0[0] + (p1[0] - p0[0]) * t, y, p0[1] + (p1[1] - p0[1]) * t, self.prev, self.prev))

    def foes(self, kind, along=0, side=0, a=0, b=0, c=300, up=0):
        x, y, z = self.spot(along, side)
        if kind == "hog":                       # a: sideways, b: along
            fx, fz = DIR[self.h]
            rx, rz = DIR[(self.h + 1) % 4]
            a, b = rx * a + fx * b, rz * a + fz * b
        self.foe.append((kind, x, y + up, z, a, b, c))

    def deck(self, kind, along=0, side=0, arg=0):
        x, y, z = self.spot(along, side)
        self.prop.append((kind, x, y, z, arg))

    # -- the rest of the town
    def clear(self, x, z, w, d, m):
        for b in self.box:
            if b.flags & F["show"]:
                if abs(b.x - x) < (b.w + w) / 2 + 2 and abs(b.z - z) < (b.d + d) / 2 + 2:
                    return False
            else:
                ex, ez = abs(b.move[0]), abs(b.move[2])
                if abs(b.x - x) < (b.w + w) / 2 + m + ex and abs(b.z - z) < (b.d + d) / 2 + m + ez:
                    return False
        return True

    def town(self, n, lo=8, hi=17, snow=False, tall=True):
        way = [b for b in self.box]
        x0, x1 = min(b.x for b in way) - 45, max(b.x for b in way) + 45
        z0, z1 = min(b.z for b in way) - 45, max(b.z for b in way) + 45
        for _ in range(n * 30):
            if n <= 0:
                break
            w, d = self.r.choice((10, 12, 14, 16)), self.r.choice((10, 12, 14, 18))
            x, z = round(self.r.uniform(x0, x1) / 2) * 2, round(self.r.uniform(z0, z1) / 2) * 2
            if not self.clear(x, z, w, d, 7):
                continue
            nearest = min(max(abs(b.x - x) - b.w / 2, abs(b.z - z) - b.d / 2) for b in way)
            low = min(b.top for b in way if max(abs(b.x - x) - b.w / 2, abs(b.z - z) - b.d / 2) < nearest + 25)
            top = low - self.r.uniform(lo, hi) if nearest < 38 or not tall else low + self.r.uniform(-4, 10)
            if top < self.floor + 4:
                top = self.floor + self.r.uniform(4, 7)
                if nearest < 14:
                    continue
            flags = F["show"] | self.r.choice((F["ridge_x"], F["ridge_z"]))
            self.box.append(Box(x, z, w, d, round(top), self.floor, "house", flags, (w if flags & F["ridge_z"] else d) / 2 * .55))
            n -= 1

    def blob(self):
        bad = []
        for i, a in enumerate(self.box):        # nothing on the way may be inside something else, or have its head room taken
            if a.flags & F["show"]:
                continue
            for j, b in enumerate(self.box[:i]):
                if b.flags & F["show"] or a.on is not None or b.on is not None:
                    continue
                if abs(a.x - b.x) < (a.w + b.w) / 2 - .01 and abs(a.z - b.z) < (a.d + b.d) / 2 - .01:
                    lo, hi = (a, b) if a.top < b.top else (b, a)
                    if hi.bot < lo.high + 3.5 and not (a.period or b.period):
                        bad.append((j, i))
        assert not bad, (self.name, bad, [(vars(self.box[j]), vars(self.box[i])) for j, i in bad[:1]])
        q = lambda v: max(-32768, min(32767, round(v * 16)))                                    # noqa: E731
        o = struct.pack(">12h", self.zone, *(q(v) for v in self.begin), q(self.floor), 0, len(self.box), len(self.thing), len(self.foe), len(self.path), len(self.prop), 0)
        for b in self.box:
            o += struct.pack(">14h", q(b.x), q(b.z), q(b.w / 2), q(b.d / 2), q(b.top), q(b.bot), q(b.rise), *(q(v) for v in b.move), b.period, b.phase, b.flags, STYLE[b.style])
        for k, x, y, z, arg, _ in self.thing:
            o += struct.pack(">5h", THING[k], q(x), q(y), q(z), arg)
        for k, x, y, z, a, b, c in self.foe:
            o += struct.pack(">7h", FOE[k], q(x), q(y), q(z), q(a), q(b), c)
        o += struct.pack(">%dh" % len(self.path), *self.path)
        for k, x, y, z, arg in self.prop:
            o += struct.pack(">5h", PROP[k], q(x), q(y), q(z), arg)
        return o


# ---- the levels ----
def window():
    v = Level("Out of the Window", "Somebody has his bell. Somebody with feathers.", 0, 26, seed=3)
    v.start(12, 14), v.fish(3, along=3), v.atop(3, 3, 3, -2, 4), v.deck("lamp", 5, -5)
    v.on(3, 0, 12, 12), v.arc(3), v.fish(3), v.foes("pigeon", 3, 3)
    v.on(3.5, 1, 11, 16, "slate", ridge="along"), v.fish(4, gap=3), v.atop(2.4, 2.5, 2.4, 5, 0)
    v.off()
    v.turn(1), v.on(4, -3, 8, 8), v.fish(2), v.on(4, 1, 6, 6), v.put("bell"), v.deck("plant", 2, 2)
    v.back()
    v.on(4, 0, 12, 10), v.arc(3), v.foes("hog", 0, -3, a=6, c=360), v.deck("lamp", 4, 5)
    v.turn(1), v.on(4, 1.5, 7, 7), v.fish(3)
    v.on(4, 1.5, 7, 7), v.arc(3)
    v.on(4, 1.5, 10, 12), v.ring(6), v.atop(3, 2.5, 3, 0, 0, "crate"), v.put("milk", 0, 0, 3.5)
    v.off()
    v.turn(-1), v.on(5, 2, 6, 6), v.fish(2), v.turn(-1), v.on(4.5, 2, 5, 5), v.put("bell")
    v.back()
    v.on(3, -3, 11, 18, "slate", ridge="along"), v.fish(5, gap=2.6), v.atop(2.4, 2.5, 2.4, -6), v.foes("pigeon", 6, 0)
    v.turn(1), v.on(4, 0, 9, 9), v.arc(3), v.deck("bin", 3, 3)
    v.on(3, 4, 9, 9, "ivy", flags="ivy"), v.fish(3), v.deck("plant", 3, 3)
    v.on(4.5, 0, 9, 9), v.arc(3), v.foes("pigeon", 2, -2)
    v.off()
    v.turn(1), v.on(4, -5, 7, 7), v.fish(3), v.on(4.5, 0, 6, 6), v.put("bell")
    v.back()
    v.turn(-1), v.on(4, 0, 12, 12), v.arc(3), v.put("home", 2), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    v.town(46)
    return v


def chimneys():
    v = Level("Chimney Pot Row", "Mind the loose slates. Do not mind them for long.", 0, 32, seed=5)
    v.start(12, 12), v.fish(3, along=3), v.deck("vane", -3, 4)
    v.on(4, 2, 5, 5, "chimney"), v.fish(1), v.arc(3)
    v.on(4, 1.5, 5, 5, "chimney"), v.arc(3)
    v.on(4, 1.5, 5, 5, "chimney", 2), v.fish(1), v.arc(3)
    v.on(4, -3, 12, 14, "slate", ridge="along"), v.fish(4, gap=2.6), v.foes("pigeon", 4)
    v.turn(1)
    v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.fish(1)
    v.on(2.5, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.fish(1)
    v.on(2.5, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.fish(1)
    v.on(3, 0, 12, 12), v.foes("dog", 0, 0, a=9), v.ring(8, 4), v.atop(3, 2, 3, -3, 4, "crate"), v.deck("lamp", 5, 5)
    v.off()
    v.turn(1), v.on(3, 4.5, 6, 6, "chimney"), v.fish(2), v.on(4, 3, 5, 5, "chimney"), v.put("bell")
    v.back()
    v.on(4, 0, 6, 8, "line", thick=.5, flags="bounce"), v.arc(2)
    v.on(4, 8, 11, 11), v.ring(6), v.foes("owl", 0, 0, a=9, c=420, up=1.5), v.put("milk")
    v.turn(-1), v.on(4, -2, 5, 5, "chimney"), v.fish(1), v.arc(3)
    v.on(5, 0, 5, 5, "chimney"), v.fish(1), v.arc(3)
    v.off()
    v.turn(-1), v.on(4.5, -4, 8, 8), v.fish(3), v.foes("hog", 2, -3, a=6, c=300), v.on(5.5, 1, 5, 5), v.put("bell")
    v.back()
    v.on(4, 1, 5, 5, "plank", thick=.8, move=(0, 0, 10), period=420), v.fish(1)
    v.on(14, 0, 10, 10), v.fish(3)
    v.turn(1), v.on(3, 5, 10, 10, "ivy", flags="ivy"), v.ring(6), v.atop(2.4, 2.5, 2.4, 3, 3)
    v.on(3.5, -4, 11, 20, "slate", ridge="along"), v.fish(6, gap=2.6), v.foes("pigeon", 3), v.foes("pigeon", 7)
    v.off()
    v.turn(1), v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.on(3, 1, 4, 4, "crumb", thick=1, flags="crumb"), v.on(3, 1, 6, 6, "chimney"), v.put("bell")
    v.back()
    v.on(5, 0, 12, 12), v.arc(3), v.put("home", 2), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    v.town(46)
    return v


def market():
    v = Level("The Market After Hours", "Awnings: a cat's best friend.", 1, 8, -4, seed=7)
    v.start(14, 14, "flat"), v.fish(3, along=3), v.deck("lamp", 5, 5)
    v.on(0, -8, 44, 46, "ground"), v.foes("dog", 4, 8, a=11), v.foes("hog", -14, -6, a=10, c=380), v.foes("hog", 14, -14, b=6, c=300), v.foes("pigeon", -4, -12), v.foes("pigeon", 0, 0), v.foes("pigeon", 16, 6)
    v.ring(10, 5), v.fish(5, side=-20.5, gap=3), v.fish(5, side=20.5, gap=3)
    for a, s in ((-12, 12), (2, 15), (-6, -15), (14, -13)):
        v.atop(7, 2.6, 5, a, s, "crate"), v.put("fish", a, s, 3.6)
        v.atop(8, .5, 6, a, s, "awning", "bounce", up=5.4 if s == 15 else 4.8)
        v.put("fish", a, s, 9)
    for a, s in ((-18, -4), (-18, 6), (18, 2), (8, -4)):
        v.deck("lamp", a, s)
    for a, s in ((-4, 9), (8, 4), (16, 12)):
        v.deck("barrel", a, s)
    v.off()
    v.turn(1), v.on(1, 9, 10, 8, "ivy", 6, flags="ivy"), v.fish(3), v.turn(-1), v.on(4, 1, 7, 7), v.put("bell")
    v.back()
    v.on(0, 3, 10, 6, "crate", 8), v.fish(3)
    v.on(0, 3, 10, 6, "crate"), v.fish(3)
    v.on(0, 3, 12, 12), v.ring(6), v.foes("pigeon", 2, 2)
    v.turn(-1), v.on(3, -1, 7, 5, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(3, 6, 10, 10), v.ring(5), v.put("milk")
    v.on(3, -4, 7, 5, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(4, 7, 10, 10), v.fish(3), v.foes("owl", a=8, c=400, up=1.5)
    v.off()
    v.turn(1), v.on(4, -2, 7, 5, "awning", thick=.5, flags="bounce"), v.on(4, 9, 7, 7), v.put("bell"), v.fish(2, along=2)
    v.back()
    v.turn(-1), v.on(4, -4, 9, 12, "slate", ridge="along"), v.fish(4, gap=2.4), v.arc(3)
    v.on(4, -3, 24, 24, "ground"), v.foes("dog", 0, 0, a=11), v.ring(8, 6), v.put("catnip", -7), v.atop(4, 3, 4, 5, -6, "crate"), v.atop(4, 5, 4, 5, 6, "crate"), v.put("fish", 5, 6, 6), v.deck("lamp", 9, 9)
    v.off()
    v.turn(1), v.on(1, 7, 8, 8, "ivy", flags="ivy"), v.fish(2), v.on(5, 1, 6, 6), v.put("bell")
    v.back()
    v.on(3, 3, 9, 9), v.arc(3), v.fish(3)
    v.on(4, 2, 12, 12), v.arc(3), v.put("home", 2), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    v.town(40, 3, 9)
    return v


def stalls():
    v = Level("Washing Day", "Forty yards of pyjamas between here and there.", 1, 24, seed=9)
    v.start(12, 12), v.fish(3, along=3)
    v.on(3, -2, 7, 6, "line", thick=.5, flags="bounce"), v.arc(2)
    v.on(3, -1, 7, 6, "line", thick=.5, flags="bounce")
    v.on(4, 7, 11, 11), v.ring(6), v.foes("hog", 3, -4, a=8, c=330)
    v.turn(-1), v.on(4, 0, 5, 5, "plank", thick=.8, move=(0, 6, 0), period=360), v.put("fish")
    v.on(4, 6, 10, 10), v.fish(3), v.foes("pigeon", 2, 2)
    v.off()
    v.turn(1), v.on(4, -7, 7, 6, "line", thick=.5, flags="bounce"), v.on(4, 8, 6, 6), v.put("bell")
    v.back()
    v.on(3, -5, 7, 6, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(3, 7, 6, 6, "chimney"), v.fish(2)
    v.on(4, 0, 6, 6, "chimney"), v.fish(2), v.arc(3)
    v.turn(1), v.on(4, -3, 13, 13), v.foes("dog", a=10), v.ring(8, 4.5), v.atop(3, 2.4, 3, 0, 0, "crate"), v.put("milk", 0, 0, 3.4), v.deck("lamp", 5, -5)
    v.off()
    v.turn(-1), v.on(3, 5, 7, 7, "ivy", flags="ivy"), v.fish(2), v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.on(3, 0, 6, 6), v.put("bell")
    v.back()
    v.on(3, 0, 5, 5, "plank", thick=.8, move=(8, 0, 0), period=400), v.put("fish")
    v.on(4, 0, 5, 5, "plank", thick=.8, move=(-8, 0, 0), period=400, phase=120), v.put("fish")
    v.on(4, 1, 11, 14, "slate", ridge="along"), v.fish(4, gap=2.4), v.atop(2.4, 2.5, 2.4, 0)
    v.turn(1), v.on(4, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.on(3, 1, 4, 4, "crumb", thick=1, flags="crumb"), v.fish(1)
    v.on(3, 1, 10, 10), v.ring(5), v.foes("owl", a=8, c=380, up=1.5)
    v.on(4, -6, 7, 6, "line", thick=.5, flags="bounce"), v.arc(2, 1.5)
    v.on(4, 8, 6, 6, "chimney"), v.fish(2)
    v.off()
    v.turn(1), v.on(5, 1, 5, 5, "chimney"), v.fish(1), v.on(5, 1, 5, 5, "chimney"), v.put("bell")
    v.back()
    v.on(4, -4, 13, 13), v.arc(3), v.put("home", 3), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    v.town(44, 6, 12)
    return v


def barges():
    v = Level("Barges in the Fog", "The river goes one way. Cats go another.", 2, 6, seed=11)
    v.start(14, 12, "pier"), v.fish(3, along=3), v.deck("lamp", 4, 5), v.deck("barrel", 2, -5)
    v.on(3, -2, 7, 12, "barge"), v.fish(3), v.deck("barrel", 4, 2)
    v.on(4, 0, 7, 12, "barge", 0, move=(9, 0, 0), period=560), v.fish(3)
    v.on(4, 0, 7, 12, "barge", 0, move=(-9, 0, 0), period=560, phase=200), v.fish(3)
    v.on(4, 1, 12, 12, "pier"), v.ring(6), v.foes("dog", a=9), v.deck("lamp", 5, 5)
    v.off()
    v.turn(-1), v.on(4, 0, 3, 3, "pier"), v.fish(1), v.on(4, 0, 3, 3, "pier"), v.fish(1), v.on(4, 1, 6, 6, "pier"), v.put("bell")
    v.back()
    v.turn(1), v.on(4, 0, 3, 3, "pier"), v.fish(1), v.arc(2)
    v.on(4, .5, 3, 3, "pier"), v.fish(1), v.arc(2)
    v.on(4, .5, 3, 3, "pier"), v.fish(1), v.arc(2)
    v.on(4, 0, 8, 14, "barge", move=(0, 0, 12), period=620), v.fish(4, gap=2.5), v.foes("pigeon", 3)
    v.on(16, 1, 12, 12, "pier"), v.fish(3), v.put("milk", 3, 3), v.foes("hog", 0, -4, a=8, c=320)
    v.off()
    v.turn(1), v.on(1, 7, 8, 8, "ivy", flags="ivy"), v.fish(3), v.on(5, -1, 5, 5, "pier"), v.put("bell")
    v.back()
    v.turn(-1)
    v.on(4, 0, 5, 5, "plank", thick=.8, move=(0, 5, 0), period=340), v.put("fish")
    v.on(4, 5, 10, 12, "stone"), v.ring(6), v.foes("owl", a=8, c=420, up=1.5), v.deck("lamp", 4, 4)
    v.on(4, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 0, 10, 12, "stone"), v.fish(3), v.deck("lamp", 4, -4)
    v.off()
    v.turn(1), v.on(4, -6, 7, 10, "barge"), v.fish(3), v.on(4, 0, 6, 10, "barge"), v.put("bell")
    v.back()
    v.on(3, -4, 7, 14, "barge", move=(0, 0, 0)), v.fish(4, gap=2.4)
    v.on(4, 2, 14, 12, "pier"), v.arc(3), v.put("home", 3), v.deck("lamp", 4, 5), v.deck("lamp", 4, -5)
    for x, z in ((-40, 30), (45, 75), (-30, 110), (70, 20), (110, 90)):
        v.prop.append(("boat", x, 0, z, 0))
    return v


def bridge():
    v = Level("The Bridge That Went Up", "It opens for ships. It does not close for cats.", 2, 14, seed=13)
    v.start(12, 12, "stone"), v.fish(3, along=3), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    v.on(0, 0, 8, 18, "stone", thick=3), v.fish(5, gap=3), v.foes("hog", 2, -3, a=6, c=280)
    v.on(4, 0, 8, 10, "plank", thick=1, move=(0, 5, 0), period=480), v.fish(3)
    v.on(4, 4, 11, 11, "stone"), v.ring(6, 4.4), v.atop(5, 6, 5, 1, 0, "ivy", "ivy"), v.put("fish", 1, 0, 7)
    v.off()
    v.turn(1), v.on(4, -4, 7, 7, "awning", thick=.6, flags="bounce"), v.on(4, 8, 6, 6, "stone"), v.put("bell")
    v.back()
    v.on(4, -4, 8, 10, "plank", thick=1, move=(0, 5, 0), period=480, phase=240), v.fish(3)
    v.on(4, 0, 9, 20, "stone", thick=3), v.fish(6, gap=2.8), v.foes("dog", a=10), v.foes("pigeon", 7, 2)
    v.turn(1), v.on(4, 1, 5, 5, "cog", thick=1.2, flags="round orbit", move=(5, 0, 5), period=480), v.put("fish")
    v.on(9, 1, 9, 9, "stone"), v.fish(3), v.put("milk", 2, 2)
    v.on(4, 0, 6, 6, "plank", thick=.8, move=(0, 0, 9), period=420), v.put("fish")
    v.on(13, 0, 9, 9, "stone"), v.ring(5), v.foes("owl", a=8, c=360, up=1.5)
    v.off()
    v.turn(-1), v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.fish(1), v.on(3, 2, 4, 4, "crumb", thick=1, flags="crumb"), v.fish(1), v.on(3, 2, 7, 7, "stone"), v.put("bell")
    v.back()
    v.on(0, 9, 9, 7, "ivy", flags="ivy"), v.fish(3)
    v.turn(1), v.on(4, 0, 5, 5, "stone"), v.fish(1), v.arc(3)
    v.on(5, 0, 5, 5, "stone"), v.fish(1), v.arc(3)
    v.on(4, -6, 8, 6, "line", thick=.5, flags="bounce"), v.arc(2, 1.5)
    v.on(4, 8, 10, 10, "stone"), v.ring(6)
    v.off()
    v.turn(1), v.on(6, -3, 5, 5, "stone"), v.fish(1), v.on(6, 0, 5, 5, "stone"), v.put("bell")
    v.back()
    v.on(0, 0, 8, 16, "stone", thick=3), v.fish(5, gap=2.8), v.foes("hog", 0, -3, a=6, c=260), v.foes("hog", 5, 3, a=-6, c=300)
    v.on(4, 0, 13, 13, "stone"), v.arc(3), v.put("home", 3), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    for x, z in ((-40, 30), (45, 90), (-30, 80), (110, 20), (110, 90)):
        v.prop.append(("boat", x, 0, z, 0))
    return v


def slates():
    v = Level("Snow on the Slates", "Cold feet. Four of them.", 3, 28, seed=15)
    v.start(12, 12, "snow"), v.fish(3, along=3), v.deck("snowman", -1, 4)
    v.on(3.5, 0, 11, 14, "snow", ridge="along"), v.fish(3, gap=2.4, along=-2), v.atop(2.4, 2.5, 2.4, 4)
    v.on(4, 0, 9, 9, "snow", flags="ice")
    v.arc(3), v.fish(3)
    v.on(4, 1, 7, 7, "snow", flags="ice"), v.fish(2)
    v.on(4, 1, 12, 12, "snow"), v.ring(7, 4), v.foes("dog", a=9), v.deck("tree", 4, 4), v.deck("tree", 4, -4)
    v.off()
    v.turn(1), v.on(4, 2, 5, 5, "chimney"), v.fish(1), v.on(5, 2, 5, 5, "chimney"), v.put("bell")
    v.back()
    v.turn(-1), v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 0, 10, 10, "snow"), v.fish(3), v.foes("hog", 0, -4, a=8, c=320), v.put("milk", 3, 3)
    v.on(4, -4, 7, 6, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(4, 8, 11, 16, "snow", ridge="along"), v.fish(5, gap=2.4), v.foes("pigeon", 5)
    v.off()
    v.turn(-1), v.on(4, -3, 7, 7, "snow", flags="ice"), v.fish(2), v.on(5, 0, 6, 6, "snow", flags="ice"), v.put("bell")
    v.back()
    v.turn(1), v.on(4, 0, 6, 6, "plank", thick=.8, move=(0, 0, 8), period=420), v.put("fish")
    v.on(12, 0, 9, 12, "snow", flags="ice"), v.fish(4), v.foes("owl", a=8, c=400, up=1.5)
    v.on(3, 5, 10, 10, "ivy", flags="ivy"), v.ring(5), v.deck("snowman", 2, 3)
    v.turn(1), v.on(4, -2, 5, 5, "chimney"), v.fish(1), v.arc(3)
    v.on(5, 0, 5, 5, "chimney"), v.fish(1), v.arc(3)
    v.off()
    v.turn(1), v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.on(3, 1, 6, 6, "snow"), v.put("bell")
    v.back()
    v.on(4, -2, 11, 20, "snow", ridge="along"), v.fish(6, gap=2.6), v.atop(2.4, 2.5, 2.4, 0), v.foes("pigeon", 7)
    v.on(4, 0, 13, 13, "snow"), v.arc(3), v.put("home", 3), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4), v.deck("tree", -4, 5)
    v.town(46, snow=True)
    return v


def park():
    v = Level("The Frozen Park", "Slippery, and worth it.", 3, 6, seed=17)
    v.start(14, 12, "snow"), v.fish(3, along=3), v.deck("lamp", 3, 5)
    v.on(0, -4, 40, 40, "snow", thick=4), v.ring(10, 6), v.fish(5, side=-14, gap=3), v.fish(5, side=14, gap=3)
    v.foes("dog", 0, 10, a=9), v.foes("hog", 10, -14, a=8, c=300), v.foes("hog", -12, -8, a=10, c=360), v.foes("pigeon", 6, 0), v.foes("pigeon", -8, 12)
    for a, s in ((-14, 14), (-14, -15), (12, 16), (4, -16), (15, 4), (-4, 17)):
        v.deck("tree", a, s)
    for a, s in ((-8, 4), (8, -8)):
        v.deck("lamp", a, s)
    v.deck("snowman", 8, 8), v.deck("bench", -12, 2)
    v.atop(6, 2.4, 6, 0, 10, "snow"), v.atop(3, 4.6, 3, 0, 10, "stone"), v.put("fish", 0, 10, 5.6)
    v.off()
    v.turn(-1), v.on(0, 3, 6, 6, "snow", 4), v.on(3, 3, 6, 6, "snow"), v.fish(2), v.on(4, 3, 6, 6, "snow"), v.put("bell")
    v.back()
    v.on(3, 0, 9, 9, "snow", 0, 1, flags="ice"), v.fish(3), v.arc(3)
    v.on(4, 0, 8, 8, "snow", 3, 1, flags="ice"), v.fish(3)
    v.on(4, 0, 8, 8, "snow", -3, 1, flags="ice", move=(6, 0, 0), period=420), v.fish(2)
    v.on(4, 1, 11, 11, "snow"), v.ring(6), v.foes("owl", a=8, c=380, up=1.5), v.put("milk")
    v.turn(1), v.on(3, 6, 9, 9, "ivy", flags="ivy"), v.fish(3)
    v.off()
    v.turn(-1), v.on(5, 1, 5, 5, "chimney"), v.fish(1), v.on(5.5, 1, 5, 5, "chimney"), v.put("bell")
    v.back()
    v.on(3, -4, 8, 6, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(4, 8, 10, 10, "snow", flags="ice"), v.ring(5)
    v.on(4, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, -2, 24, 24, "snow", thick=4), v.foes("dog", 2, 0, a=11), v.put("catnip", -8), v.ring(9, 7), v.foes("pigeon", 6, 5), v.foes("pigeon", 0, -7)
    for a, s in ((-8, 9), (8, -9), (9, 9)):
        v.deck("tree", a, s)
    v.off()
    v.turn(1), v.on(3, 0, 7, 7, "snow", 0, 1, flags="ice"), v.fish(2), v.on(5, 0, 5, 5, "snow", 0, 1, flags="ice"), v.put("bell")
    v.back()
    v.turn(-1), v.on(4, 0, 6, 6, "plank", thick=.8, move=(0, 6, 0), period=360), v.put("fish")
    v.on(4, 6, 13, 13, "snow"), v.arc(3), v.put("home", 3), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    v.town(30, 2, 6)
    return v


def clock():
    v = Level("Inside Out of the Great Clock", "It is two minutes to twelve, and a long way up.", 4, 20, seed=19)
    v.start(14, 14, "stone"), v.fish(3, along=3), v.deck("lamp", 4, 5)
    # round the outside of the tower, a turn at a time; the tower itself is added at the end
    v.on(3, 2, 6, 6, "brass", thick=1), v.fish(1), v.arc(2)
    v.on(3.5, 2, 6, 6, "cog", thick=1.2, flags="round"), v.put("fish")
    v.on(3.5, 2, 7, 7, "stone", thick=2), v.fish(2), v.foes("pigeon", 0, 1)
    v.turn(1), v.on(3.5, 1, 6, 6, "cog", thick=1.2, flags="round", move=(0, 0, 6), period=360), v.put("fish")
    v.on(10, 1, 7, 7, "stone", thick=2), v.fish(2)
    v.on(4, 2, 5, 5, "plank", thick=.8, move=(0, 5, 0), period=340), v.put("fish")
    v.off()
    v.turn(-1), v.on(4.5, 5, 5, 5, "brass", thick=1), v.fish(1), v.on(5, 1, 5, 5, "brass", thick=1), v.put("bell")
    v.back()
    v.turn(1), v.on(4, 5, 7, 7, "stone", thick=2), v.ring(5), v.put("milk")
    v.on(3.5, 1, 6, 6, "cog", thick=1.2, flags="round"), v.put("fish")
    v.on(3, 0, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 1, 4, 4, "crumb", thick=1, flags="crumb"), v.put("fish")
    v.on(3, 1, 7, 7, "stone", thick=2), v.fish(2), v.foes("owl", a=7, c=380, up=1.5)
    v.turn(1), v.on(3.5, 1, 6, 6, "brass", thick=1), v.fish(1)
    v.on(3, 0, 6, 6, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(3, 8, 7, 7, "stone", thick=2), v.fish(2)
    v.off()
    v.turn(-1), v.on(5, 1, 5, 5, "cog", thick=1.2, flags="round"), v.on(5, 1, 5, 5, "cog", thick=1.2, flags="round"), v.put("bell")
    v.back()
    v.on(3.5, 1, 6, 6, "cog", thick=1.2, flags="round", move=(0, 0, 8), period=420), v.put("fish")
    v.on(12, 1, 7, 7, "stone", thick=2), v.fish(2)
    v.turn(1), v.on(3, 5, 7, 5, "ivy", thick=7, flags="ivy"), v.fish(2)
    v.on(3, 1, 6, 6, "brass", thick=1), v.fish(1)
    v.on(4, 1, 5, 5, "plank", thick=.8, move=(-6, 0, 0), period=360), v.put("fish")
    v.off()
    v.turn(-1), v.on(12, 1, 5, 5, "cog", thick=1.2, flags="round"), v.put("bell")
    v.back()
    v.on(4, 1, 7, 7, "stone", thick=2), v.ring(5)
    v.turn(1), v.on(4, 1, 6, 6, "cog", thick=1.2, flags="round"), v.put("fish"), v.arc(3)
    v.on(4, 1, 13, 13, "stone", thick=3), v.arc(3), v.put("home", 3), v.deck("lamp", 4, 4), v.deck("lamp", 4, -4)
    main = [v.box[i] for i in v.path[2:-2]]
    x0, x1, z0, z1 = max(b.x + b.w / 2 for b in main if b.x < sum(c.x for c in main) / len(main) - 12), 0, 0, 0
    mx = sum(b.x for b in main) / len(main)
    mz = sum(b.z for b in main) / len(main)
    # the biggest tower in the middle that touches nothing
    best = None
    for half in range(20, 5, -1):
        for ox in range(-12, 13, 2):
            for oz in range(-12, 13, 2):
                x, z = round(mx + ox), round(mz + oz)
                if all(abs(b.x - x) > half + b.w / 2 + abs(b.move[0]) + 3 or abs(b.z - z) > half + b.d / 2 + abs(b.move[2]) + 3 for b in v.box):
                    best = best or (x, z, half)
        if best:
            break
    x, z, half = best
    top = max(b.top for b in v.box) + 16
    v.tower = best
    v.box.append(Box(x, z, half * 2, half * 2, top, 0, "clock", F["ridge_z"], half * .8))
    for k, (dx, dz) in enumerate(DIR):
        v.prop.append(("face", x + dx * (half + .1), top - half * .9, z + dz * (half + .1), k * 256 + round(half * .72 * 4)))
    v.town(40, 8, 17)
    return v


def nest():
    v = Level("The Magpie's Nest", "Twelve o'clock. Him or the bell.", 4, 40, seed=21)
    v.start(12, 12, "stone"), v.fish(3, along=3), v.put("milk", 0, 3), v.deck("lamp", 4, 4)
    v.on(4, 1, 5, 5, "brass", thick=1), v.fish(1), v.arc(2)
    v.on(4, 1, 5, 5, "cog", thick=1.2, flags="round"), v.put("fish"), v.arc(2)
    v.on(4, 1, 6, 6, "brass", thick=1), v.fish(1)
    v.off()
    v.turn(1), v.on(5, 1, 5, 5, "cog", thick=1.2, flags="round"), v.on(5, 1, 5, 5, "brass", thick=1), v.put("bell")
    v.back()
    v.on(4, 1, 5, 5, "cog", thick=1.2, flags="round orbit", move=(4, 0, 4), period=420), v.put("fish")
    v.on(8, 1, 7, 7, "stone", thick=2), v.fish(2)
    v.off()
    v.turn(-1), v.on(5, -1, 5, 5, "brass", thick=1), v.fish(1), v.on(5.5, 0, 5, 5, "brass", thick=1), v.put("bell")
    v.back()
    v.on(4, -2, 7, 6, "awning", thick=.5, flags="bounce"), v.arc(2)
    v.on(4, 8, 7, 7, "stone", thick=2), v.put("milk"), v.fish(2, side=2)
    v.off()
    v.turn(1), v.on(6, 1, 5, 5, "cog", thick=1.2, flags="round"), v.put("bell")
    v.back()
    v.on(4, 1, 30, 30, "stone"), v.foes("magpie", 0, 0, a=13, c=1, up=0), v.ring(12, 9), v.deck("lamp", 13, 13), v.deck("lamp", 13, -13), v.deck("lamp", -13, 13), v.deck("lamp", -13, -13)
    v.town(50, 12, 24)
    return v


LEVELS = (window, chimneys, market, stalls, barges, bridge, slates, park, clock, nest)


def build():
    return [f() for f in LEVELS]


def blob(ls=None):
    ls = ls or build()
    names = b"".join(s.encode("mac_roman") + b"\0" for v in ls for s in (v.name, v.line))
    names += b"\0" * (-len(names) % 4)
    bodies = [v.blob() for v in ls]
    at, o = 4 + 8 * len(ls) + len(names), struct.pack(">hh", len(ls), 0)
    for b in bodies:
        o += struct.pack(">II", at, len(b))
        at += len(b)
    return o + names + b"".join(bodies)


def routes(ls):                                 # for the test: the ways off the way
    o = struct.pack(">h", len(ls))
    for v in ls:
        o += struct.pack(">h", len(v.side))
        for s in v.side:
            o += struct.pack(">h%dh" % len(s), len(s), *s)
    return o


if __name__ == "__main__":
    ls = build()
    open(sys.argv[1], "wb").write(blob(ls))
    if len(sys.argv) > 2:
        open(sys.argv[2], "wb").write(routes(ls))
    for v in ls:
        print("%-32s %3d boxes %3d things %2d creatures %2d on the way %d bells" % (v.name, len(v.box), len(v.thing), len(v.foe), len(v.path), v.bells))
