"""What VECTOR's levels are built with (original). A Level is laid out as it is
walked: each `on` is the next thing to stand on, seen from the last one."""
import math
import random
import struct

F = {n: 1 << k for k, n in enumerate("bounce crumb round orbit conv hurt break crack gate bridge power show ramp_n ramp_e crush".split())}
THING = dict(crystal=1, cell=2, shard=3, skill=4, check=5, exit=6, hint=7)
FOE = {n: k + 1 for k, n in enumerate("crab hop drone turret charger shell eel bar jet saw harvester foreman warden null".split())}
VOL = dict(water=1, wind=2, current=3, light=4)
DEV = dict(plate=1, node=2, glyph=3)
STYLES = ("none grass rock ruin plank crate crack leaf slab metal belt cog grate lava press gate glass block temple sand shell marble gold sea core dark light panel wheel bark".split())
STYLE = {n: k for k, n in enumerate(STYLES)}
PROPS = ("tree fern flowers reeds pillar broken falls lamp gear pipe stack crane drum coral kelp statue lantern cluster pylon mast shards glow robot arch vent mill banner fish birds beam".split())
PROP = {n: k + 1 for k, n in enumerate(PROPS)}
SKILL = dict(double=0, pound=1, dash=2, pulse=3)
BIT = dict(double=1, pound=2, dash=4, pulse=8)
DIR = ((0, 1), (1, 0), (0, -1), (-1, 0))       # north, east, south, west


class Box:
    def __init__(s, x, z, w, d, top, bot, style, flags=0, rise=0, move=(0, 0, 0), period=0, phase=0, arg=0, chan=-1, on=None):
        s.x, s.z, s.w, s.d, s.top, s.bot, s.style, s.flags, s.rise, s.move, s.period, s.phase, s.arg, s.chan, s.on = x, z, w, d, top, bot, style, flags, rise, move, period, phase, arg, chan, on

    @property
    def high(s):
        return s.top + max(s.rise, 0)


class Level:
    def __init__(s, name, line, zone, style, has="", logs=(), glitch=0, seed=1, thick=2.5):
        s.name, s.line, s.zone, s.style, s.logs, s.glitch, s.thick = name, line, zone, style, logs, glitch, thick
        s.has = sum(BIT[k] for k in has.split())
        s.box, s.thing, s.foe, s.prop, s.path, s.dev, s.vol = [], [], [], [], [], [], []
        s.route, s.side, s.branch = [], [], None
        s.h, s.cur, s.prev, s.shards, s.boss, s.chan = 0, None, None, 0, -1, 0
        s.r = random.Random(seed)
        s.sea_at = s.deep = None

    # -- the way
    def _add(s, b, way=True):
        s.box.append(b)
        i = len(s.box) - 1
        if way:
            s.prev, s.cur = s.cur, i
            if s.branch is None:
                s.path.append(i)
            s.step("b", i)
        return i

    def step(s, *a):
        (s.route if s.branch is None else s.branch).append(a)

    def start(s, w, d, style=None, y=0, thick=None):
        s.begin = (0, y, -d / 4)
        return s._add(Box(0, 0, w, d, y, y - (thick or s.thick), style or s.style))

    def on(s, gap, dy, w, d, style=None, side=0, thick=None, flags="", move=None, period=0, phase=0, rise=0, arg=0, chan=-1):
        """The next box: gap beyond this one, dy higher; w across, d along, moved sideways. rise: a slope, up along the way."""
        c = s.box[s.cur]
        fx, fz = DIR[s.h]
        rx, rz = DIR[(s.h + 1) % 4]
        far = (c.d if fz else c.w) / 2 + gap + d / 2
        x, z = c.x + fx * far + rx * side, c.z + fz * far + rz * side
        bw, bd = (w, d) if fz else (d, w)
        fl = sum(F[n] for n in flags.split())
        base = c.top + (c.rise if c.rise and fx + fz > 0 and bool(c.flags & F["ramp_n"]) == bool(fz) else 0)
        top = base + dy
        if rise:
            fl |= F["ramp_n" if fz else "ramp_e"]
            if fx + fz < 0:
                top, rise = top + rise, -rise
        mv = (0, 0, 0)
        if move:                                # (sideways, up, along)
            mv = (rx * move[0] + fx * move[2], move[1], rz * move[0] + fz * move[2])
        return s._add(Box(x, z, bw, bd, top, min(top, top + rise) - (thick or s.thick), style or s.style, fl, rise, mv, period, phase, arg, chan))

    def atop(s, w, h, d, along=0, side=0, style="block", flags="", up=0, arg=0, chan=-1, move=None, period=0, phase=0):
        """Something standing on this box; not part of the way."""
        x, y, z = s.spot(along, side)
        fx, fz = DIR[s.h]
        rx, rz = DIR[(s.h + 1) % 4]
        bw, bd = (w, d) if fz else (d, w)
        mv = (rx * move[0] + fx * move[2], move[1], rz * move[0] + fz * move[2]) if move else (0, 0, 0)
        return s._add(Box(x, z, bw, bd, y + up + h, y + up - (.25 if not up else 0), style, sum(F[n] for n in flags.split()), 0, mv, period, phase, arg, chan, on=s.cur), False)

    def crate(s, along=0, side=0, arg=2, up=0, n=1):
        return [s.atop(2, 2, 2, along, side, "crate", "break", up + 2 * k, arg) for k in range(n)][0]

    def turn(s, n):
        s.h = (s.h + n) % 4

    def off(s):                                 # a way off the way
        s.keep = (s.h, s.cur, s.prev)
        s.branch = [("b", s.cur)]

    def back(s):
        s.side.append(s.branch)
        s.h, s.cur, s.prev = s.keep
        s.branch = None

    # -- things
    def spot(s, along, side):
        c = s.box[s.cur]
        fx, fz = DIR[s.h]
        rx, rz = DIR[(s.h + 1) % 4]
        x, z = c.x + fx * along + rx * side, c.z + fz * along + rz * side
        y = c.top
        if c.rise:
            t = ((z - c.z) / (c.d / 2) if c.flags & F["ramp_n"] else (x - c.x) / (c.w / 2))
            y += c.rise * (max(-1, min(1, t)) + 1) / 2
        return x, y, z

    def put(s, kind, along=0, side=0, up=1.0, arg=0):
        x, y, z = s.spot(along, side)
        if kind == "shard":
            arg, s.shards = s.shards, s.shards + 1
            s.step("t", len(s.thing))
        s.thing.append((kind, x, y + up, z, arg, s.cur))
        return len(s.thing) - 1

    def line_of(s, n=4, side=0, gap=1.7, along=0, up=1.0):
        for k in range(n):
            s.put("crystal", along + (k - (n - 1) / 2) * gap, side, up)

    def ring(s, n=6, r=2.6, along=0, side=0, up=1.0):
        for k in range(n):
            a = 2 * math.pi * k / n
            s.put("crystal", along + r * math.cos(a), side + r * math.sin(a), up)

    def arc(s, n=3, up=3.0):                    # over the jump just made
        a, b = s.box[s.prev], s.box[s.cur]
        fx, fz = DIR[s.h]
        p0, p1 = [a.x + fx * a.w / 2, a.z + fz * a.d / 2], [b.x - fx * b.w / 2, b.z - fz * b.d / 2]
        k = 1 if fx else 0                      # across: where the two overlap
        half = (b.d if fx else b.w) / 2 - .5
        mid = b.z if fx else b.x
        p0[k] = max(min(p0[k], mid + half), mid - half)
        p1[k] = p0[k]
        for j in range(n):
            t = (j + 1) / (n + 1)
            y = a.high + (b.high - a.high) * t + up * 4 * t * (1 - t) + .8
            s.thing.append(("crystal", p0[0] + (p1[0] - p0[0]) * t, y, p0[1] + (p1[1] - p0[1]) * t, 0, s.prev))

    def check(s, along=0, side=0):
        s.put("check", along, side)

    def hint(s, n, along=0, side=0):
        s.put("hint", along, side, arg=n)

    def give(s, skill, along=0, side=0):
        s.step("t", len(s.thing))
        s.put("skill", along, side, 1.4, SKILL[skill])

    def foes(s, kind, along=0, side=0, a=0, b=0, c=300, up=0):
        """a, b: how far it goes, sideways and along (a bar: how long it is; a jet: how high; a charger: how far from home)."""
        x, y, z = s.spot(along, side)
        fx, fz = DIR[s.h]
        rx, rz = DIR[(s.h + 1) % 4]
        if kind in ("bar", "jet", "turret"):
            pass
        elif kind == "charger":
            a, b = (a, b or a) if fz else (b or a, a)
        else:
            a, b = rx * a + fx * b, rz * a + fz * b
        if kind in ("harvester", "foreman", "warden", "null"):
            s.boss = len(s.foe)
        s.foe.append((kind, x, y + up, z, a, b, c))

    def dev_at(s, kind, chan, along=0, side=0, arg=0, up=0):
        x, y, z = s.spot(along, side)
        s.step("d", len(s.dev))
        s.dev.append((kind, x, y + up, z, chan, arg))
        s.chan = max(s.chan, chan + 1)

    def vols(s, kind, w, d, h, along=0, side=0, up=0, push=(0, 0, 0)):
        x, y, z = s.spot(along, side)
        fx, fz = DIR[s.h]
        rx, rz = DIR[(s.h + 1) % 4]
        bw, bd = (w, d) if fz else (d, w)
        s.vol.append((kind, x, z, bw / 2, bd / 2, y + up + h, y + up, rx * push[0] + fx * push[2], push[1], rz * push[0] + fz * push[2]))

    def swim(s, along, side, up):               # a place to swim to
        x, y, z = s.spot(along, side)
        s.step("w", x, y + up, z)

    def deck(s, kind, along=0, side=0, arg=0, up=0):
        x, y, z = s.spot(along, side)
        s.prop.append((kind, x, y + up, z, arg))
        if kind in ("tree", "pillar", "statue", "lamp", "stack", "drum"):       # these are solid
            r = dict(tree=.7, pillar=.9, statue=1.4, lamp=.35, stack=1.6, drum=.9)[kind]
            h = dict(tree=6, pillar=6, statue=4.5, lamp=4, stack=9, drum=2)[kind]
            s._add(Box(x, z, 2 * r, 2 * r, y + up + h, y + up - .25, "none", F["round"], on=s.cur), False)

    # -- the rest of the world
    def sea(s, y, depth):
        s.sea_at = (y, depth)

    def clear(s, x, z, w, d, m):
        for b in s.box:
            ex, ez = abs(b.move[0]), abs(b.move[2])
            if abs(b.x - x) < (b.w + w) / 2 + m + ex and abs(b.z - z) < (b.d + d) / 2 + m + ez:
                return False
        return True

    def bounds(s, m=0):
        return min(b.x - b.w / 2 for b in s.box) - m, max(b.x + b.w / 2 for b in s.box) + m, min(b.z - b.d / 2 for b in s.box) - m, max(b.z + b.d / 2 for b in s.box) + m

    def finish(s, n=14, deco=(), far=(), style=None, lo=-9, hi=7, size=(6, 14)):
        """Things that grow by the way, and the pieces of the world that are out of reach."""
        way = [k for k, b in enumerate(s.box) if b.on is None and not (b.flags & ~(F["round"] | F["show"])) and not b.period and b.style != "none" and min(b.w, b.d) >= 6]
        for k in way if deco else ():
            b = s.box[k]
            for _ in range(int(b.w * b.d / 26) + 1):
                e = s.r.random()
                x, z = b.x + s.r.uniform(-1, 1) * (b.w / 2 - .8), b.z + s.r.uniform(-1, 1) * (b.d / 2 - .8)
                if e < .5:
                    x = b.x + s.r.choice((-1, 1)) * (b.w / 2 - .9)
                elif e < .8:
                    z = b.z + s.r.choice((-1, 1)) * (b.d / 2 - .9)
                if len(s.prop) < 118 and not any(o.on == k and abs(o.x - x) < o.w / 2 + .7 and abs(o.z - z) < o.d / 2 + .7 for o in s.box):
                    s.prop.append((s.r.choice(deco), x, b.top, z, s.r.randrange(64)))
        if s.sea_at:
            y, dep = s.sea_at
            x0, x1, z0, z1 = s.bounds(26)
            s.vol.append(("water", (x0 + x1) / 2, (z0 + z1) / 2, (x1 - x0) / 2 + 60, (z1 - z0) / 2 + 60, y, y - dep - 30, 0, 0, 0))
            s.box.append(Box((x0 + x1) / 2, (z0 + z1) / 2, x1 - x0, z1 - z0, y - dep, y - dep - 3, "sand"))
        x0, x1, z0, z1 = s.bounds(34 if not s.sea_at else 0)
        live = [b for b in s.box if b.on is None]
        tries = 0
        while n > 0 and tries < 600:
            tries += 1
            w, d = s.r.uniform(*size), s.r.uniform(*size)
            x, z = s.r.uniform(x0, x1), s.r.uniform(z0, z1)
            use = [b for b in live if b.style != "sand"]
            if not all(abs(b.x - x) > (b.w + w) / 2 + 7 + abs(b.move[0]) or abs(b.z - z) > (b.d + d) / 2 + 7 + abs(b.move[2]) for b in use):
                continue
            near = min(use, key=lambda b: abs(b.x - x) + abs(b.z - z))
            top = near.top + s.r.uniform(lo, hi)
            if s.sea_at:
                top = s.sea_at[0] + s.r.uniform(-4, 7)
            s.box.append(Box(x, z, w, d, top, (s.sea_at[0] - s.sea_at[1]) if s.sea_at else top - s.r.uniform(2, 5), style or s.style, F["show"]))
            live.append(s.box[-1])
            if far and len(s.prop) < 158:
                s.prop.append((s.r.choice(far), x, top, z, s.r.randrange(64)))
            n -= 1
        return s

    def par(s):                                 # sixtieths; the way, at a run, and what is in it
        t = 0
        for a, b in zip(s.path, s.path[1:]):
            a, b = s.box[a], s.box[b]
            t += math.hypot(a.x - b.x, a.z - b.z) / (760 / 4096) * 1.12 + abs(b.top - a.top) * 6 + (b.period * .3 if b.period else 0)
        return int(t + 140 * len(s.dev) + 60 * sum(1 for k in s.route if k[0] == "w") + 240)

    def blob(s):
        bad = []
        for i, a in enumerate(s.box):           # nothing on the way may be inside something else, or have its head room taken
            for j, b in enumerate(s.box[:i]):
                if (a.flags | b.flags) & F["show"] or a.on is not None or b.on is not None or a.period or b.period or "sand" in (a.style, b.style):
                    continue
                if abs(a.x - b.x) < (a.w + b.w) / 2 - .01 and abs(a.z - b.z) < (a.d + b.d) / 2 - .01:
                    lo, hi = (a, b) if a.top < b.top else (b, a)
                    if hi.bot < lo.high + 3.5:
                        bad.append((j, i))
        assert not bad, (s.name, bad, [(vars(s.box[j]), vars(s.box[i])) for j, i in bad[:1]])
        for n, v, m in (("box", s.box, 230), ("thing", s.thing, 150), ("foe", s.foe, 40), ("path", s.path, 64), ("prop", s.prop, 160), ("dev", s.dev, 16), ("vol", s.vol, 16)):
            assert len(v) <= m, (s.name, n, len(v))
        q = lambda v: max(-32768, min(32767, round(v * 16)))                                    # noqa: E731
        floor = s.deep if s.deep is not None else min(b.bot for b in s.box if not b.flags & F["show"]) - 14
        o = struct.pack(">16h", s.zone, *(q(v) for v in s.begin), q(floor), 0, len(s.box), len(s.thing), len(s.foe), len(s.path), len(s.prop), len(s.dev), len(s.vol), s.glitch, s.boss, min(s.par(), 32000))
        for b in s.box:
            o += struct.pack(">16h", q(b.x), q(b.z), q(b.w / 2), q(b.d / 2), q(b.top), q(b.bot), q(b.rise), *(q(v) for v in b.move), b.period, b.phase, b.flags, STYLE[b.style], b.arg, b.chan)
        for k, x, y, z, arg, _ in s.thing:
            o += struct.pack(">5h", THING[k], q(x), q(y), q(z), arg)
        for k, x, y, z, a, b, c in s.foe:
            o += struct.pack(">7h", FOE[k], q(x), q(y), q(z), q(a), q(b), c)
        o += struct.pack(">%dh" % len(s.path), *s.path)
        for k, x, y, z, arg in s.prop:
            o += struct.pack(">5h", PROP[k], q(x), q(y), q(z), arg)
        for k, x, y, z, chan, arg in s.dev:
            o += struct.pack(">6h", DEV[k], q(x), q(y), q(z), chan, arg)
        for k, x, z, hx, hz, top, bot, mx, my, mz in s.vol:
            o += struct.pack(">10h", VOL[k], *(q(v) for v in (x, z, hx, hz, top, bot, mx, my, mz)))
        return o

    def routes(s):                              # for the test: the way, then every way off it
        q = lambda v: max(-32768, min(32767, round(v * 16)))                                    # noqa: E731
        o = struct.pack(">2h", s.has, 1 + len(s.side))
        for r in [s.route] + s.side:
            o += struct.pack(">h", len(r))
            for k in r:
                a = list(k[1:]) + [0, 0]
                o += struct.pack(">4h", "bdtw".index(k[0]), *(a[:3] if k[0] != "w" else [q(v) for v in a[:3]]))
        return o
