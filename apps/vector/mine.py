"""The Ore Run: a level that is ridden (original). Track is laid piece by piece,
as cart.h reads it, and what is over a jump is put where the jump goes."""
import math

from build import Box, F, Level

KIND = dict(rail=1, gap=2, high=3, fast=4)
CART, FAST, HOP, UP, DOWN, P = 1350, 2150, 2100, 90, 125, 4096           # as in cart.h
OPEN, CAVE, MINE = 0, 1, 2                      # what is round it


class Ride(Level):
    def __init__(s, *a, **k):
        super().__init__(*a, glitch=2, **k)
        s.x = s.y = s.z = s.a = s.s = 0.0
        s.way, s.air = [], OPEN
        s.begin = (0, 0, 4)

    def lay(s, long, turn=0, up=0, kind="rail", safe=False, loose=False):
        """long: along the ground; turn: degrees, to the right; up: by how much it ends higher."""
        n = max(1, math.ceil(long / (16 if not turn and not up else 8)))
        one = round(long / n * 8) / 8
        rise = [up * (1 - math.cos(math.pi * k / n)) / 2 for k in range(n + 1)]
        if n == 1:
            rise = [0, up]
        for k in range(n):
            s.a += math.radians(turn) / n / 2
            dx, dz, dy = one * math.sin(s.a), one * math.cos(s.a), rise[k + 1] - rise[k]
            s.a += math.radians(turn) / n / 2
            s.box.append(Box(s.x, s.z, 2, one, s.y, s.y - 1, "none", F["show"], dy, (dx, s.s, dz), 0, (1 if safe and not k else 0) | (2 if loose else 0), KIND[kind], s.air))
            s.way.append((s.s, one, s.x, s.y, s.z, dx, dy, dz, kind))
            if kind != "gap" and (not s.path or s.s - s.way[s.path_at][0] > 24):
                s.path.append(len(s.box) - 1)
                s.path_at = len(s.way) - 1
            s.x, s.y, s.z, s.s = s.x + dx, s.y + dy, s.z + dz, s.s + one
        return s

    def gap(s, long, up=0):
        return s.lay(long, 0, up, "gap")

    def at(s, q):
        w = [w for w in s.way if w[0] <= q][-1]
        t = min(1, (q - w[0]) / w[1])
        return w[2] + w[5] * t, w[3] + w[6] * t, w[4] + w[7] * t, w

    def over(s, back, long, up, rise=0, n=0):
        """A second track, from `back` before the end of what is laid."""
        q = s.s - back
        k = math.ceil(long / 8)
        for i in range(k):
            a, b = s.at(q + long * i / k), s.at(q + long * (i + 1) / k)
            y = up + rise * i / k
            s.high.append((q + long * i / k, long / k, a, b, y, rise / k))
        for i in range(n):
            s.gem(back - long * (i + .5) / n, up + rise * (i + .5) / n + 1.2, True)
        return s

    high = ()

    def gem(s, back, up=1.2, exact=False, kind="crystal", arg=0):
        x, y, z, _ = s.at(s.s - back)
        s.thing.append((kind, x, up if exact else y + up, z, arg, None))

    def gems(s, n, back, step=2.2):
        for k in range(n):
            s.gem(back - k * step)

    def hop(s, back, n=5, hold=60, v=CART, dy=0, kind=None):
        """What he goes through if he jumps `back` before the end and holds it so long."""
        q, vy, t, way = (s.s - back) * P, HOP, 0, []
        y = s.at(q / P)[1] * P
        while t < 100:
            q += v
            vy -= DOWN if vy <= 0 else UP if t < hold else UP * 5 // 2
            y += vy
            t += 1
            if vy < 0 and y <= s.at(q / P)[1] * P:
                break
            way.append((q / P, y / P))
        for k in range(n):
            q, y = way[int((k + .5) * len(way) / n)]
            x, _, z, _ = s.at(q)
            if kind and k == n // 2:
                s.thing.append((kind, x, y + 1.4, z, s.shards if kind == "shard" else 0, None))
                s.shards += kind == "shard"
            else:
                s.thing.append(("crystal", x, y + 1.2, z, 0, None))

    def foe_at(s, kind, back, up=0, c=300):
        q = s.s - back
        x, y, z, _ = s.at(q)
        s.foe.append((kind, x, y + up, z, q, up, c))

    def by(s, kind, back, side, up=0, arg=0):   # beside the line
        x, y, z, w = s.at(s.s - back)
        k = side / w[1]
        s.prop.append((kind, x + w[7] * k, y + up, z - w[5] * k, arg))

    def done(s):
        for q, long, a, b, y, dy in s.high:
            s.box.append(Box(a[0], a[2], 2, round(long * 8) / 8, y, y - 1, "none", F["show"], dy, (b[0] - a[0], q, b[2] - a[2]), 0, 0, KIND["high"], s.air))
        s.deep = min(w[3] for w in s.way) - 17
        return s

    def par(s):
        return int(s.s * P / CART) + 60

    def routes(s):
        import struct
        return struct.pack(">3h", s.has, 1, 0)


def ore_run():
    v = Ride("The Ore Run", "There are no brakes. I looked for them myself.", 1, "metal", "double pound dash", seed=77, logs=(
        "NOTICE TO DRIVERS. The brake was a safety feature and has been removed for safety.",
        "TRACK REPORT. Bridge out at 9. Bridge out at 11. Bridge at 14 is sound, but nobody has gone over it to see.",
        "LOST PROPERTY. One truck, red, answers to nothing. Last seen going downhill. If found, get out of its way."))
    v.high = []
    v.box.append(Box(0, 5, 11, 20, -.3, -3, "panel"))
    v.lay(46), v.gem(28, 1.2, kind="hint", arg=34), v.gems(4, 22), v.by("lamp", 38, 4), v.by("lamp", 38, -4), v.by("drum", 43, -4)
    v.gap(6), v.hop(8, 4, 20), v.lay(34, safe=True), v.gems(4, 22)
    v.gap(8), v.hop(11, 4), v.lay(30, 40, safe=True), v.gems(5, 18)
    v.air = CAVE
    v.lay(44, 20, -7), v.gem(30, kind="hint", arg=35), v.foe_at("shell", 6), v.by("cluster", 24, -8, -1), v.by("cluster", 10, -9, 1)
    v.lay(26, 10, safe=True), v.gems(3, 20), v.foe_at("shell", 5)
    v.lay(24, 0, 4), v.gap(10, -2), v.hop(13, 4), v.lay(22, safe=True), v.gap(9, 1), v.hop(12, 4), v.lay(18, 0, safe=True), v.gap(9, 1), v.hop(12, 4, kind="cell"), v.lay(34, -40, safe=True)
    # a way up, for those who hold on
    v.lay(24, -20, 5), v.over(-9, 40, v.y + 3.6, 1, 6), v.gap(9, -4), v.lay(48, 0, -3, safe=True), v.foe_at("shell", 30), v.foe_at("shell", 14)
    v.thing.append(("shard", *(lambda a: (a[0], v.high[-1][4] + 1.6, a[2]))(v.at(v.high[-1][0] + 4)), 0, None))
    v.shards = 1
    v.air = OPEN
    v.lay(18, safe=True), v.gem(6, 1, kind="check"), v.by("lamp", 6, 4)
    v.lay(70, 90, -20), v.gems(7, 60, 6), v.lay(14, 0, 4), v.gap(13, -6), v.hop(14, 7, v=1600), v.lay(40, 30, safe=True)
    v.lay(80, 60), v.foe_at("crab", 10, c=420), v.gems(3, 60), v.lay(60, -30, 4), v.foe_at("crab", 30, c=420), v.foe_at("crab", 4, c=500), v.gem(70, kind="hint", arg=36)
    v.air = MINE
    v.lay(20, safe=True), v.gem(10, 1, kind="check")
    for k in range(6):
        v.gap(8, (1.5, -1, 1.5, 1, -2, 1)[k]), v.hop(11, 4), v.lay((17, 15, 17, 14, 15, 26)[k], (0, 0, -20, 0, 0, -20)[k], safe=k in (0, 2, 4, 5), loose=True)
    v.lay(30, -30, -8, loose=True), v.gems(4, 26, 4), v.lay(24, 0, safe=True)
    v.gap(11, -1), v.foe_at("drone", 5.5, 6.4), v.lay(26, safe=True), v.gems(2, 16), v.gap(7), v.foe_at("drone", 3.5, 1.4), v.lay(30, 20, safe=True)
    v.gem(60, kind="hint", arg=35)
    # over the top of it all: from one truck to the other track
    v.lay(24, 0, 3), v.foe_at("shell", 2), v.over(-6, 34, v.y + 5.5, 0, 5), v.lay(12), v.gap(10, -3), v.lay(36, 30, safe=True)
    v.thing.append(("shard", *(lambda a: (a[0], v.high[-1][4] + 1.6, a[2]))(v.at(v.high[-1][0] + 4)), 1, None))
    v.shards = 2
    v.air = CAVE
    v.lay(20, 0, safe=True), v.gem(10, 1, kind="check"), v.by("cluster", 4, -9), v.by("cluster", 30, -10)
    v.lay(40, 40, 6), v.foe_at("crab", 2, c=450), v.lay(30, 30, safe=True), v.foe_at("shell", 4), v.gap(9, 1), v.hop(12, 4), v.lay(24, safe=True)
    v.air = OPEN
    v.gem(8, 1.2, kind="hint", arg=37)
    v.lay(80, 0, -24, "fast"), v.gems(6, 60, 8), v.lay(20, 0, 7, "fast"), v.gap(26, -9), v.hop(27, 9, v=FAST, kind="shard"), v.lay(40, -30, -2, safe=True)
    v.air = MINE
    v.lay(30, -30, loose=True, safe=True), v.foe_at("crab", 0, c=380)
    for k in range(5):
        v.gap(9, (0, 1, 1, 1, -4)[k]), v.hop(12, 3), v.lay(15 if k < 4 else 40, 0, loose=True, safe=k in (1, 4))
    v.air = OPEN
    v.lay(26, 0, 4, safe=True), v.gap(12, -5), v.hop(14, 6), v.lay(56, safe=True), v.gems(3, 46)
    x, y, z, _ = v.at(v.s - 14)
    v.box.append(Box(x, z, 26, 34, y - .3, y - 4, "panel"))
    v.gem(24, 2, kind="exit"), v.by("lamp", 26, 4), v.by("lamp", 26, -4), v.by("arch", 24, 0), v.by("stack", 6, 9), v.by("stack", 6, -9)
    v.done()
    for q in range(30, int(v.s), 34):           # and further off
        for side in (-1, 1):
            if len(v.prop) < 150 and v.r.random() < .8:
                back = v.s - q - v.r.uniform(-8, 8)
                if 0 < back < v.s:
                    v.by(v.r.choice(("stack", "gear", "crane", "mast", "stack")), back, side * v.r.uniform(26, 46), v.r.uniform(-9, 0), v.r.randrange(64))
    return v
