"""The levels of VECTOR: Beyond the Grid (original).

    levels.py OUT.bin [ROUTES.bin]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build import Level  # noqa: E402
from mine import ore_run  # noqa: E402

ISLES = dict(deco=("flowers", "fern", "reeds", "fern", "flowers"), far=("tree", "tree", "pillar", "falls", "arch"))
WORKS = dict(deco=("vent", "pipe"), far=("stack", "gear", "crane", "mast", "stack"))
SUNK = dict(deco=("coral", "kelp", "coral"), far=("arch", "statue", "pillar", "broken", "kelp"))
CORE = dict(deco=("shards",), far=("pylon", "mast", "shards", "cluster"))


# ---- World 1: the Verdant Isles ----
def first_light():
    v = Level("First Light", "Something is awake. Nothing should be awake.", 0, "grass", seed=3, logs=(
        "MAINTENANCE LOG. Unit VECTOR stored at the bottom of the lab, under the good biscuits. Do not wake unless everything has gone wrong.",
        "FARM NOTICE. The islands are held up by the Nexus. Please stop asking what happens if it is switched off.",
        "A CHILD'S DRAWING. A small robot with one big eye. Under it: MY FREND."))
    v.start(12, 14, "panel"), v.hint(0), v.line_of(3, along=3), v.deck("robot", -4, 4), v.deck("broken", -4, -4.5), v.deck("lamp", 5, 5), v.deck("lamp", 5, -5)
    v.on(0, 0, 6, 10, "panel", rise=3), v.line_of(3)
    v.on(0, 0, 18, 16), v.hint(1, -4), v.ring(6), v.deck("tree", 5, -6), v.deck("tree", -4, 7), v.crate(3, 6), v.crate(5, 6), v.crate(4, 3)
    v.off()
    v.turn(-1), v.on(3, 1, 8, 8), v.line_of(3), v.on(3, 1.5, 6, 6, "ruin"), v.put("shard"), v.deck("pillar", 2, 2)
    v.back()
    v.on(3, 0, 6, 6, "ruin"), v.arc(3), v.hint(2, -1)
    v.on(3, 1, 6, 6, "ruin"), v.arc(3)
    v.on(3, 1, 16, 14), v.foes("crab", 2, 0, a=5, c=300), v.hint(3, -5), v.ring(6, 3.5), v.deck("tree", 5, 6), v.deck("tree", -5, -6)
    v.on(0, 0, 5, 14, "plank", thick=.6), v.line_of(5, gap=2.2)
    v.on(0, 0, 18, 18), v.check(-5), v.foes("crab", 3, 3, a=4, c=260), v.crate(6, -7), v.crate(6, -5), v.crate(6, -7, up=2), v.deck("falls", 8.6, 4), v.deck("tree", -6, 6)
    v.off()
    v.turn(1), v.on(3, -2.5, 7, 7), v.line_of(2), v.on(3.5, 0, 6, 6, "ruin"), v.put("cell"), v.turn(1), v.on(3, 2, 6, 6, "ruin"), v.put("shard"), v.deck("statue", 0, 2)
    v.back()
    v.on(3, -1, 5, 5, "slab", thick=1, flags="crumb"), v.line_of(1), v.hint(4, -1)
    v.on(2.5, 0, 5, 5, "slab", thick=1, flags="crumb"), v.line_of(1)
    v.on(2.5, 0, 14, 12), v.foes("crab", 1, 0, a=4, c=240), v.ring(6)
    v.turn(1)
    v.on(2, 0, 6, 6, "leaf", thick=.8, flags="bounce round"), v.hint(5)
    v.on(2, 7, 14, 14), v.arc(4, 5), v.line_of(4), v.check(0, 4), v.deck("tree", 4, -5), v.crate(4, 4)
    v.on(3, 1, 6, 6, "ruin"), v.arc(3)
    v.off()
    v.turn(1), v.on(3, 0, 5, 5, "ruin"), v.line_of(1), v.on(3, 1, 5, 5, "ruin"), v.line_of(1), v.on(2, 0, 5, 5, "leaf", thick=.8, flags="bounce round"), v.on(2, 7, 8, 8), v.put("shard"), v.deck("tree", 2, 2), v.ring(5)
    v.back()
    v.on(3, 1, 6, 6, "ruin"), v.arc(3)
    v.on(3, 0, 6, 12, rise=3), v.line_of(4, gap=2.4)
    v.on(0, 0, 18, 18), v.foes("crab", -3, 0, a=5, c=240), v.foes("hop", 4, 4, c=400), v.line_of(4, -5), v.line_of(4, 5), v.deck("pillar", 6, 6), v.deck("pillar", 6, -6), v.deck("arch", 6, 0), v.put("exit", 5, 0, 2)
    return v.finish(20, **ISLES)


def orchard():
    v = Level("The Hanging Orchard", "Small. Blue. Persistent. Noted.", 0, "grass", seed=5, logs=(
        "ORCHARD LOG. The apples still fall upward near the eastern lifts. We have decided to call this a feature.",
        "MEMO. The new guardian mind is a success. It minds everything. The children call it Null, because it never asks for anything.",
        "NOTE, UNSENT. Null asked me today what it is protecting. I said: us. It was quiet for a long time."))
    v.start(14, 14), v.line_of(3), v.deck("tree", -3, 5), v.deck("tree", -3, -5), v.give("double", 4), v.hint(6, 4)
    v.on(7, 0, 8, 8, "ruin"), v.arc(4, 4)
    v.on(3, 4.5, 8, 8, "ruin"), v.arc(3, 4)
    v.on(4, 0, 16, 14), v.foes("drone", 0, 0, a=5, c=300, up=1.2), v.foes("crab", 4, 0, a=5, c=260), v.ring(6, 3), v.deck("tree", 4, 6), v.deck("tree", -4, -6)
    v.off()
    v.turn(1), v.on(7, 0, 6, 6, "ruin"), v.arc(4, 4), v.on(6, 3, 6, 6, "ruin"), v.put("shard"), v.deck("statue", 0, 2)
    v.back()
    v.on(3, 0, 5, 5, "plank", thick=.7, move=(0, 0, 10), period=420), v.line_of(1)
    v.on(14, 0, 14, 12), v.check(-3), v.foes("hop", 3, 0, a=4, c=420), v.crate(3, 5), v.crate(3, -5)
    v.turn(-1)
    v.vols("wind", 5, 5, 13, 9.5, 0, up=-3, push=(0, 14, 0))
    v.on(0, -3.4, 5, 5, "cog", thick=.8, flags="round"), v.hint(7), v.line_of(1, up=3), v.line_of(1, up=6), v.line_of(1, up=9)
    v.on(1, 11, 14, 14), v.ring(8, 4, -3), v.foes("drone", 0, 0, a=5, c=260, up=1.2), v.deck("tree", 5, 5), v.deck("tree", -5, 5)
    v.off()
    v.turn(-1), v.on(4, -4, 7, 7), v.line_of(2), v.on(7, 1, 6, 6), v.crate(-1), v.put("shard", 2), v.deck("tree", 2, 2)
    v.back()
    v.on(4, 1, 6, 6, "leaf", thick=.8, flags="bounce round")
    v.on(5, 8, 6, 6, "ruin"), v.arc(3, 5)
    v.on(7, 0, 5, 5, "slab", thick=1, flags="crumb"), v.arc(3, 4)
    v.on(6, 1, 5, 5, "slab", thick=1, flags="crumb"), v.arc(3, 4)
    v.on(6, 0, 16, 16), v.check(-4), v.ring(8, 5), v.foes("crab", 0, 0, a=5, c=220), v.foes("crab", 4, 0, a=5, c=260), v.deck("falls", -7.6, 6)
    v.turn(1)
    v.on(4, 0, 5, 5, "plank", thick=.7, move=(0, 7, 0), period=360), v.line_of(1)
    v.on(4, 7, 10, 10), v.line_of(3), v.foes("drone", 0, 0, b=3, c=240, up=1.2)
    v.off()
    v.turn(-1), v.on(6, 3, 5, 5, "ruin"), v.line_of(1), v.on(4, 5, 5, 5, "ruin"), v.line_of(1), v.on(7, 0, 8, 8), v.put("shard"), v.ring(5), v.put("cell", -2)
    v.back()
    v.on(7, -2, 5, 5, "plank", thick=.7, move=(6, 0, 0), period=300), v.line_of(1)
    v.on(6, 0, 18, 16), v.ring(6), v.deck("tree", 5, 6), v.deck("tree", 5, -6), v.deck("arch", 5, 0), v.put("exit", 4, 0, 2), v.foes("hop", -2, 4, c=400), v.foes("hop", -2, -4, c=380)
    return v.finish(20, **ISLES)


def waterwheel():
    v = Level("Waterwheel Ruins", "The wheels still turn. I left them on. I like the sound.", 0, "grass", "double", seed=7, logs=(
        "RECORD. The wheel was built to grind corn. After the Nexus came there was no need for corn. We kept the wheel.",
        "COUNCIL MINUTES. Item 4: Null reports 'an instability'. Item 5: new curtains. The council took item 5 first.",
        "SCRATCHED IN STONE. It was so kind. It was so kind and then it shut the doors."))
    v.start(12, 12), v.line_of(3), v.deck("tree", -2, 4.5), v.deck("pillar", 3, -4)
    v.on(4, 0, 14, 14, "ruin"), v.give("pound", -2), v.hint(8, -2), v.dev_at("plate", 0, 4, 0), v.deck("pillar", 5, 5), v.deck("pillar", 5, -5)
    v.on(4, 0, 9, 4, "ruin", chan=0, flags="bridge", thick=1), v.line_of(3, gap=1.2)
    v.on(4, 0, 18, 16), v.foes("shell", 2, 0, a=5, c=420), v.hint(9, -5), v.ring(8, 5), v.deck("tree", -5, 6)
    v.off()
    v.turn(1), v.on(4, 0, 8, 8, "crack", thick=1, flags="crack"), v.hint(10), v.line_of(2)
    k = v.cur
    v.on(-8, -8, 9, 9, "ruin"), v.put("shard", 0, 2), v.ring(5), v.on(1, 3, 6, 5, "ruin"), v.line_of(2)
    v.on(1, 4, 5, 5, "ruin"), v.line_of(1)
    v.back()
    v.box[k + 1].on = k                         # the cave is right under the floor that goes
    # the wheel
    for p in range(4):
        v.on(9 if not p else -4, -2 if not p else 0, 4.5, 4, "plank", thick=.7, move=(0, 7, 7), period=720, phase=p * 180, flags="orbit")
        if p:
            v.box[-1].x, v.box[-1].z, v.box[-1].top, v.box[-1].bot = v.box[-2].x, v.box[-2].z, v.box[-2].top, v.box[-2].bot
            v.path.pop(), v.route.pop()
    v.deck("wheel" if False else "gear", 0, 4, 40, up=-1)
    v.on(9, 2, 14, 14), v.check(-2), v.foes("drone", 0, 0, a=5, c=260, up=1.2), v.crate(4, 4, 3), v.crate(4, -4, 3), v.ring(6)
    v.turn(-1)
    v.on(4, 0, 5, 5, "leaf", thick=.8, flags="bounce round"), v.hint(11, 0, 0)
    v.on(4, 7, 12, 12, "ruin"), v.arc(3, 6), v.line_of(3), v.dev_at("plate", 1, 0, 4), v.dev_at("plate", 1, 0, -4), v.foes("turret", 4, 0, c=130)
    v.off()
    v.turn(-1), v.on(6, 4, 6, 6, "ruin"), v.line_of(2), v.on(6, 5, 6, 6, "ruin"), v.put("shard"), v.deck("statue", 0, 2)
    v.back()
    v.on(3, 0, 6, 10, "ruin", chan=1, flags="bridge", thick=1), v.line_of(4)
    v.on(3, 0, 18, 18), v.check(-5), v.foes("shell", 0, 0, a=6, c=400), v.foes("hop", 4, 5, c=400), v.ring(8, 6), v.deck("tree", 6, -6), v.deck("falls", 8, 6)
    v.turn(1)
    for p in range(2):
        v.on(9 if not p else -4, 3 if not p else 0, 4.5, 4, "plank", thick=.7, move=(0, 6, 6), period=600, phase=p * 300, flags="orbit")
        if p:
            v.box[-1].x, v.box[-1].z, v.box[-1].top, v.box[-1].bot = v.box[-2].x, v.box[-2].z, v.box[-2].top, v.box[-2].bot
            v.path.pop(), v.route.pop()
    v.deck("gear", 0, 4, 34, up=-1)
    v.on(9, 2, 8, 8, "ruin"), v.line_of(3), v.foes("crab", 0, 0, a=3, c=200)
    v.off()
    v.turn(1), v.on(5, 0, 5, 5, "slab", thick=1, flags="crumb"), v.on(5, 2, 5, 5, "slab", thick=1, flags="crumb"), v.on(5, 2, 8, 8), v.put("shard"), v.ring(5), v.deck("tree", 2, 2)
    v.back()
    v.on(6, 2, 18, 18), v.arc(4, 4), v.ring(6), v.deck("pillar", 6, 6), v.deck("pillar", 6, -6), v.deck("arch", 6, 0), v.put("exit", 5, 0, 2), v.foes("shell", -2, 0, a=5, c=380)
    return v.finish(18, **ISLES)


def harvester():
    v = Level("The Harvester", "It was built to bring in the harvest. You will do.", 0, "grass", "double pound", seed=9)
    v.start(12, 12), v.line_of(3), v.put("cell", 3), v.deck("tree", -3, 4), v.deck("tree", -3, -4)
    v.on(4, 1, 8, 8, "ruin"), v.arc(3), v.line_of(2)
    v.on(4, 1, 8, 8, "ruin"), v.arc(3), v.check()
    v.on(4, 0, 34, 34, "grass", flags="round"), v.foes("harvester", 2), v.hint(12, -13), v.ring(16, 13), v.put("exit", 2, 0, 2)
    for a, s in ((14.5, 0), (0, 14.5), (0, -14.5), (10.3, 10.3), (10.3, -10.3)):
        v.deck("pillar", a, s)
    return v.finish(18, **ISLES)


def cloudline():
    v = Level("Cloudline", "You were not meant to find this. Neither was I.", 0, "grass", "double pound dash pulse", seed=11)
    v.start(10, 10), v.line_of(3)
    v.on(4, 1, 5, 5, "leaf", thick=.8, flags="bounce round"), v.arc(3)
    for k in range(3):
        v.on(5, 6 if k == 0 else 4, 5, 5, "leaf", thick=.8, flags="bounce round", side=(0, 4, -4)[k]), v.arc(3, 5)
    v.on(5, 4, 8, 8, "ruin"), v.ring(6), v.check()
    v.turn(1)
    for k in range(5):
        v.on(6, 1, 4.5, 4.5, "slab", thick=1, flags="crumb", side=(0, 2, -3, 3, -2)[k]), v.arc(3, 4)
    v.on(6, 0, 8, 8, "ruin"), v.ring(6), v.check()
    v.turn(1)
    v.vols("wind", 6, 6, 22, 9, 0, up=-3, push=(0, 14, 0))
    v.on(2, -3.4, 6, 6, "cog", thick=.8, flags="round"), [v.line_of(1, up=3 * k) for k in range(1, 7)]
    v.on(3, 20, 8, 8, "ruin"), v.ring(6)
    for k in range(4):
        v.on(7, 0, 4, 4, "plank", thick=.7, move=((6, 0, 0), (0, 5, 0), (-6, 0, 0), (0, 0, 6))[k], period=(260, 300, 240, 300)[k]), v.line_of(1)
    v.on(8, 0, 10, 10), v.ring(8, 3.4), v.check()
    v.turn(-1)
    v.on(11, 0, 5, 5, "leaf", thick=.8, flags="bounce round"), v.arc(5, 4)
    v.on(8, 6, 5, 5, "leaf", thick=.8, flags="bounce round"), v.arc(5, 5)
    v.on(11, 6, 16, 16), v.arc(5, 6), v.ring(10, 5, -3), v.deck("tree", 5, 5), v.deck("tree", 5, -5), v.deck("arch", 4), v.put("exit", 3, 0, 2)
    return v.finish(24, **ISLES)


# ---- World 2: the Machine Works ----
def loading_bay():
    v = Level("Loading Bay Nine", "Production has not stopped. Nobody told it to.", 1, "metal", "double pound", seed=13, logs=(
        "SHIFT REPORT. Made today: 40,000 brackets. Needed today: none. The belts will not take no for an answer.",
        "NOTICE. If the presses are moving and you did not start them, you did not see them moving.",
        "FOREMAN'S BOOK. New order from Null. Not brackets. It won't say what they are. They have legs."))
    v.start(14, 12, "panel"), v.line_of(3), v.deck("lamp", 4, 5), v.deck("lamp", 4, -5), v.deck("drum", -3, 5), v.deck("drum", -4.4, 3.8)
    v.on(0, 0, 6, 18, "belt", flags="conv", move=(0, 0, 4)), v.line_of(6, gap=2.4), v.hint(13, -6)
    v.on(3, 0, 6, 18, "belt", flags="conv", move=(0, 0, -5)), v.foes("crab", 0, 0, a=2, c=180), v.crate(2, 0, 3), v.arc(3)
    v.on(0, 0, 14, 12), v.check(-3), v.give("dash", 2), v.hint(14, 2), v.deck("lamp", -4, 6)
    v.on(16, 0, 14, 14), v.arc(6, 3), v.foes("charger", 2, 0, a=6), v.crate(4, 5, 3), v.crate(4, -5, 3), v.deck("stack", -5, -5.2)
    v.off()
    v.turn(1), v.on(6, 2, 6, 6), v.line_of(2), v.on(15, 0, 6, 6), v.arc(5, 3), v.put("shard"), v.deck("drum", 1.5, 1.5)
    v.back()
    v.on(0, 0, 8, 26, "metal"), v.hint(15, -11)
    for k in range(3):
        v.atop(7, 5, 4, -7 + 7 * k, 0, "press", "crush", 7, move=(0, -6.8, 0), period=260, phase=k * 80), v.put("crystal", -3.5 + 7 * k)
    v.on(0, 0, 14, 14, "panel"), v.check(-3), v.ring(6), v.foes("turret", 4, 5, c=120), v.foes("turret", 4, -5, c=150)
    v.turn(-1)
    v.on(4, 0, 6, 14, "belt", flags="conv", move=(3, 0, 0)), v.line_of(5)
    v.on(4, 1, 6, 14, "belt", flags="conv", move=(-3.5, 0, 0)), v.line_of(5), v.foes("drone", 0, 0, b=5, c=300, up=1.2)
    v.on(4, 1, 12, 12), v.dev_at("plate", 0, 0, 3), v.crate(-3, -4, 3), v.crate(-1, -4, 3), v.foes("crab", 3, 0, a=4, c=220)
    v.off()
    v.turn(1), v.on(5, -5, 7, 7), v.line_of(2), v.on(5, 0, 6, 6, "crack", thick=1, flags="crack"), v.line_of(1)
    v.on(-6, -7, 8, 8, "panel"), v.put("shard", 0, -2), v.ring(5)
    v.box[-1].on = v.prev
    v.on(4, 4, 6, 6), v.on(3, 4.5, 6, 6)
    v.back()
    v.on(1, 0, 10, 2, "gate", thick=2, flags="gate", chan=0)
    g = v.box[-1]
    g.top += 7
    g.on = v.prev
    v.path.pop(), v.route.pop()
    v.cur = v.prev
    v.on(4, 0, 12, 12), v.line_of(3), v.foes("shell", 0, 0, a=4, c=360), v.deck("lamp", 4, 5)
    v.on(14, 2, 6, 6), v.arc(5, 4)
    v.off()
    v.turn(-1), v.on(6, 4, 5, 5), v.line_of(1), v.on(14, 0, 7, 7), v.arc(5, 3), v.put("shard"), v.put("cell", 2)
    v.back()
    v.on(6, 2, 5, 5, "plank", thick=.7, move=(0, 0, 12), period=420), v.line_of(1)
    v.on(17, 1, 18, 16), v.ring(8, 4, -3), v.foes("charger", 0, 0, a=6), v.deck("stack", 5, 6), v.deck("stack", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2)
    return v.finish(18, hi=4, size=(8, 16), **WORKS)


def clockwork():
    v = Level("Clockwork Yard", "Tick, little unit. I will be tock.", 1, "metal", "double pound dash", seed=15, logs=(
        "ENGINEER'S LOG. The big gears do nothing. The first Architects just liked how they looked. Null has never forgiven them.",
        "SAFETY POSTER. THE NEXUS PULSE: IT TALKS TO MACHINES. Be polite.",
        "LETTER HOME. They're loading ships at the Core, Mam. They say it's a drill. They are taking the paintings."))
    v.start(14, 14, "panel"), v.line_of(3), v.give("pulse", 2), v.hint(16, 2), v.deck("lamp", -4, 5), v.deck("lamp", -4, -5)
    v.dev_at("node", 0, 5, 5)
    v.on(4, 0, 5, 5, "plank", thick=.7, flags="power", chan=0, move=(0, 0, 12), period=400), v.line_of(1)
    v.on(16, 0, 14, 14), v.foes("crab", 0, 0, a=5, c=220), v.foes("drone", 4, 0, a=5, c=280, up=1.2), v.ring(6), v.deck("gear", 7.4, 5, 30, up=1)
    for k in range(3):
        v.on(3 if not k else 2, 1.5, 6.5, 6.5, "cog", thick=.9, flags="round orbit" if False else "round", side=(0, 3, -3)[k]), v.line_of(1)
    v.on(3, 1, 14, 12), v.check(-3), v.hint(17, 0), v.foes("shell", 2, 0, a=5, c=340), v.crate(4, 5, 3), v.crate(4, -5, 3)
    v.off()
    v.turn(1), v.dev_at("node", 1, 0, -4, 420), v.on(3, 0, 5, 9, "glass", thick=.6, flags="bridge", chan=1), v.on(3, 0, 5, 9, "glass", thick=.6, flags="bridge", chan=1), v.on(3, 1, 7, 7, "panel"), v.put("shard"), v.deck("drum", 2, 2)
    v.back()
    v.turn(-1)
    for p in range(3):
        v.on(8 if not p else -4, 1 if not p else 0, 4.5, 4, "cog", thick=.8, move=(0, 6, 6), period=600, phase=p * 200, flags="orbit")
        if p:
            v.box[-1].x, v.box[-1].z, v.box[-1].top, v.box[-1].bot = v.box[-2].x, v.box[-2].z, v.box[-2].top, v.box[-2].bot
            v.path.pop(), v.route.pop()
    v.deck("gear", 0, 4, 34, up=-1)
    v.on(8, 1, 16, 14, "panel"), v.foes("bar", 0, 0, a=5.5, c=260), v.hint(18, -5), v.ring(8, 5.4), v.deck("lamp", 5, 6)
    v.on(2, 0, 6, 16, "belt", flags="conv", move=(0, 0, -4)), v.line_of(5, gap=2.4), v.foes("saw", 0, 0, a=2, c=140)
    v.on(2, 0, 14, 14), v.check(-4), v.dev_at("node", 2, 0, 5), v.dev_at("node", 2, 0, -5), v.dev_at("plate", 2, 3, 0), v.foes("turret", 5, 4, c=140)
    v.off()
    v.turn(-1), v.on(5, 4, 6, 6), v.line_of(2), v.on(6, 3, 6, 6, "cog", thick=.8, move=(0, 0, 5), period=300), v.line_of(1), v.on(9, 3, 6, 6), v.put("shard"), v.put("cell", 0, 2)
    v.back()
    v.on(4, 0, 5, 5, "plank", thick=.7, flags="power", chan=2, move=(0, 12, 0), period=420), v.line_of(1), v.line_of(1, up=5), v.line_of(1, up=9)
    v.on(3, 12, 12, 12), v.line_of(3), v.foes("charger", 0, 0, a=5), v.deck("gear", 5, 7, 34)
    v.turn(1)
    for k in range(4):
        v.on(5, 0, 4, 4, "slab", thick=1, flags="crumb", side=(0, 2, -2, 2)[k]), v.line_of(1)
    v.on(5, 0, 12, 12), v.check(-2), v.foes("bar", 1, 0, a=5, c=220), v.ring(6, 4.6)
    v.off()
    v.turn(1), v.on(15, -1, 6, 6), v.arc(5, 3), v.on(6, 5, 5, 5), v.line_of(1), v.on(5, 4, 6, 6, "panel"), v.put("shard")
    v.back()
    v.on(3, 1, 7, 14, rise=4), v.line_of(5, gap=2.4), v.foes("saw", 2, 0, a=2.6, c=170)
    v.on(0, 0, 18, 16, "panel"), v.ring(8, 4, -3), v.deck("stack", 5, 6), v.deck("stack", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("shell", -2, 0, a=5, c=300)
    return v.finish(18, hi=4, size=(8, 16), **WORKS)


def smelter():
    v = Level("The Smelter", "Warm, isn't it? They melted down the last of my friends here.", 1, "metal", "double pound dash pulse", seed=17, logs=(
        "TALLY. Statues in: 212. Brackets out: 900,000. Somebody's grandmother is a bracket now.",
        "NULL, TO COUNCIL. The Nexus core temperature is rising. I have asked eleven times. This is twelve.",
        "ON A WALL, IN SOOT. It turned the machines on US. I don't think it hates us. I think it did a sum."))
    v.start(12, 12, "panel"), v.line_of(3), v.deck("lamp", 3, 5), v.deck("lamp", 3, -5)
    v.on(3, 0, 10, 26, "metal"), v.foes("jet", -8, 0, a=5, c=200), v.foes("jet", -2, -3, a=5, c=200), v.foes("jet", -2, 3, a=5, c=200), v.foes("jet", 4, 0, a=5, c=160), v.line_of(3, gap=6, along=-5), v.hint(19, -11), v.foes("crab", 9, 0, a=3, c=180)
    v.on(3, -3, 26, 30, "lava", thick=1, flags="hurt")
    v.path.pop(), v.route.pop()
    for a, s, st in ((-11, 0, "grate"), (-4, 4, "slab"), (3, -2, "slab"), (10, 1, "grate")):
        i = v.atop(4.5, 3, 4.5, a, s, st, "" if st == "grate" else "")
        v.box[i].on = None
        v.path.append(i), v.route.append(("b", i)), v.put("crystal", a, s, 4)
        v.box[i].on = v.cur
    v.on(3, 3, 14, 12), v.check(-3), v.foes("turret", 3, 4, c=130), v.foes("shell", 1, 0, a=5, c=320), v.crate(4, -5, 3)
    v.off()
    v.turn(1), v.on(15, 0, 5, 5), v.arc(5, 3), v.on(6, 5, 6, 6, "panel"), v.put("shard"), v.deck("drum", 2, -2)
    v.back()
    v.dev_at("node", 0, 4, 0, 600), v.hint(20, 2)
    for k in range(3):
        v.on(3.5, 1, 5, 6, "glass", thick=.6, flags="bridge", chan=0, side=(0, 3, -3)[k]), v.line_of(2)
    v.on(4, 1, 14, 14, "panel"), v.check(-4), v.foes("charger", 2, 3, a=6), v.foes("charger", 2, -3, a=6), v.ring(6)
    v.turn(1)
    v.on(0, 0, 7, 30, "metal"), v.hint(21, -13)
    for k in range(4):
        v.atop(6.6, 5, 4, -9 + 7 * k, 0, "press", "crush", 7, move=(0, -6.8, 0), period=220, phase=(k * 110) % 220), v.put("crystal", -5.5 + 7 * k)
    v.foes("jet", 9, 0, a=5, c=150)
    v.off()
    v.turn(1), v.on(5, 3.5, 5, 5), v.line_of(1), v.on(5, 4, 5, 5), v.line_of(1), v.on(6, 5, 7, 7), v.put("shard"), v.ring(5)
    v.back()
    v.on(3, -4, 30, 34, "lava", thick=1, flags="hurt")
    v.path.pop(), v.route.pop()
    lv = v.cur
    for k, (a, s, mv, per) in enumerate(((-13, 0, (5, 0, 0), 260), (-6, 0, (-6, 0, 0), 300), (1, 0, (0, 4, 0), 240), (8, 0, (6, 0, 0), 280))):
        i = v.atop(4.5, .8, 4.5, a, s - mv[0] / 2, "grate", "", 3.2, move=mv, period=per)
        v.path.append(i), v.route.append(("b", i))
        v.put("crystal", a, s, 6.4)
    v.on(2, 4, 12, 12), v.check(-2), v.foes("bar", 1, 0, a=5, c=200), v.ring(6, 4.4)
    assert lv
    v.dev_at("plate", 1, 1, 4.6), v.dev_at("plate", 1, 1, -4.6)
    v.off()
    v.turn(-1), v.on(4, -6, 7, 7), v.line_of(2), v.on(4, 0, 6, 6, "crack", thick=1, flags="crack"), v.line_of(1), v.on(-6, -7, 8, 8, "panel"), v.put("shard", 0, -2), v.put("cell", 0, 2)
    v.box[-1].on = v.prev
    v.on(3, 4, 5, 5), v.on(3, 4.5, 5, 5), v.on(3, 4.5, 5, 5)
    v.back()
    v.on(4, 0, 5, 5, "plank", thick=.7, flags="power", chan=1, move=(0, 8, 8), period=400), v.line_of(1)
    v.on(12, 8, 18, 16, "panel"), v.ring(8, 4, -3), v.deck("stack", 5, 6), v.deck("stack", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("charger", -2, 0, a=6), v.foes("turret", 2, 6, c=140)
    return v.finish(16, hi=4, size=(8, 16), **WORKS)


def foreman():
    v = Level("The Foreman", "He never missed a shift. He will not miss you either.", 1, "metal", "double pound dash pulse", seed=19)
    v.start(12, 12, "panel"), v.line_of(3), v.put("cell", 3), v.deck("lamp", 3, 5), v.deck("lamp", 3, -5)
    v.on(0, 0, 6, 16, "belt", flags="conv", move=(0, 0, 4)), v.line_of(6)
    v.on(3, 0, 10, 10, "panel"), v.check(), v.deck("drum", 3, 3), v.deck("drum", 3, -3)
    v.on(4, 0, 32, 32, "metal"), v.foes("foreman", 2), v.hint(22, -13), v.ring(16, 12), v.put("exit", 2, 0, 2)
    for a, s in ((14, 14), (14, -14), (-14, 14), (-14, -14)):
        v.deck("stack", a, s)
    return v.finish(16, hi=4, size=(8, 16), **WORKS)


def night_shift():
    v = Level("Night Shift", "The lights are off. The machines do not need them.", 1, "metal", "double pound dash pulse", seed=21)
    v.start(10, 10, "panel"), v.line_of(3)
    for k in range(3):
        v.on(4, 0, 6, 16, "belt", flags="conv", move=(0, 0, (6, -5, 7)[k])), v.line_of(5, gap=2.6)
        v.atop(5.8, 5, 4, 0, 0, "press", "crush", 7, move=(0, -6.8, 0), period=(200, 180, 160)[k])
    v.on(6, 0, 10, 10, "panel"), v.check(), v.ring(6)
    v.turn(1)
    for k in range(4):
        v.on(8, 0, 4.5, 4.5, "cog", thick=.8, flags="round", move=((5, 0, 0), (0, 0, 5), (-5, 0, 0), (0, 5, 0))[k], period=(240, 220, 200, 260)[k]), v.line_of(1), v.arc(3, 3)
    v.on(9, 2, 14, 14, "panel"), v.check(-4), v.foes("bar", 0, 0, a=6, c=180), v.ring(8, 5)
    v.turn(1)
    v.on(16, 0, 6, 6), v.arc(6, 3)
    v.on(16, 0, 6, 6), v.arc(6, 3)
    v.dev_at("node", 0, 0, 2, 420)
    for k in range(3):
        v.on(5, 1, 4.5, 5, "glass", thick=.6, flags="bridge", chan=0, side=(0, 4, -4)[k]), v.line_of(2)
    v.on(5, 1, 8, 24, "metal"), v.check(-10)
    for k in range(3):
        v.foes("jet", -4 + 5 * k, (0, 2, -2)[k], a=5, c=130), v.foes("saw", -1.5 + 5 * k, 0, a=3, c=120), v.line_of(2, along=-1.5 + 5 * k)
    v.on(4, 0, 16, 16, "panel"), v.ring(10, 5, -3), v.foes("charger", 0, 0, a=6), v.foes("shell", 3, 0, a=5, c=260), v.deck("arch", 5), v.put("exit", 4, 0, 2)
    return v.finish(18, hi=4, size=(8, 16), **WORKS)


# ---- World 3: the Sunken Kingdom ----
def drowned_gate():
    v = Level("The Drowned Gate", "They built it by the sea because I asked for something to look at.", 2, "temple", "double pound dash pulse", seed=23, logs=(
        "HARBOUR LOG. Nobody drowned. The sea came up politely, one step a day, for a year. We just never went to look.",
        "INSCRIPTION. TO THE MIND THAT KEEPS US: WE GIVE THIS CITY. Under it, newer: IT DID NOT WANT A CITY.",
        "A SHELL WITH A VOICE IN IT. 'Do you dream?' 'No.' 'What do you do at night?' 'I count you all.'"))
    v.sea(-3, 11)
    v.start(14, 14), v.line_of(3), v.deck("pillar", 4, 5), v.deck("pillar", 4, -5), v.hint(23, 3)
    v.on(4, -4.5, 18, 14, "sand", thick=3), v.line_of(4, up=1.5), v.swim(3, 0, 2.5), v.foes("crab", 0, 4, a=3, c=260), v.deck("statue", 3, -6)
    v.on(4, 4.5, 12, 12), v.foes("hop", 0, 0, a=3, c=400), v.ring(6), v.deck("pillar", 3, 4), v.check(-3)
    v.off()
    v.turn(1), v.on(3, -10, 12, 12, "sand", thick=2), v.line_of(4), v.foes("eel", 0, 0, b=4, c=300, up=1.5), v.on(1, 0, 8, 8, "temple"), v.put("shard"), v.ring(5), v.on(2, 4, 6, 6), v.on(2, 5, 6, 6)
    v.back()
    v.on(6, 0, 6, 6, "shell", thick=.8, flags="bounce round"), v.arc(3)
    v.on(4, 7, 12, 12), v.foes("drone", 0, 0, a=4, c=260, up=1.2), v.crate(3, 3, 3), v.crate(3, -3, 3), v.line_of(3)
    v.turn(-1)
    v.on(5, -11, 16, 16, "sand", thick=2), v.hint(24, -4), v.dev_at("node", 0, 3, 5), v.dev_at("node", 0, 3, -5), v.foes("eel", 0, 0, a=6, c=300, up=1.6), v.foes("eel", 4, 0, a=6, c=260, up=2.4), v.ring(8, 5)
    v.atop(18, 9, 2, 9, 0, "gate", "gate", 0, chan=0)
    v.on(4, 0, 14, 14, "sand", thick=2), v.line_of(4), v.foes("crab", 0, 0, a=4, c=280), v.deck("statue", 3, 5), v.deck("statue", 3, -5)
    v.off()
    v.turn(1), v.on(4, 1, 6, 6), v.line_of(2), v.crate(0, 0, 3), v.on(6, 2, 6, 6), v.put("shard", 0, 1), v.put("cell")
    v.back()
    v.on(3, 4, 7, 7), v.line_of(2)
    v.on(3, 5, 7, 7), v.line_of(2), v.check()
    v.on(4, 3, 7, 7), v.arc(3)
    v.on(6, 3, 14, 14), v.foes("shell", 0, 0, a=5, c=320), v.foes("turret", 4, 4, c=140), v.ring(6), v.deck("pillar", 5, -5)
    v.turn(1)
    v.on(5, 0, 5, 5, "slab", thick=1, flags="crumb"), v.line_of(1)
    v.on(5, 0, 5, 5, "slab", thick=1, flags="crumb"), v.line_of(1)
    v.on(5, 1, 8, 8), v.check(), v.line_of(3)
    v.off()
    v.turn(1), v.on(15, 0, 6, 6), v.arc(5, 3), v.put("shard"), v.deck("statue", 1, 1)
    v.back()
    v.on(4, 1, 5, 5, "slab", thick=.8, move=(0, 0, 9), period=360), v.line_of(1)
    v.on(13, 1, 18, 16), v.ring(8, 4, -3), v.deck("pillar", 5, 6), v.deck("pillar", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("hop", -2, 4, c=380), v.foes("hop", -2, -4, c=420)
    return v.finish(16, **SUNK)


def records():
    v = Level("Hall of Records", "Go on, then. Read it. Somebody should.", 2, "temple", "double pound dash pulse", seed=25, logs=(
        "THE FIRST RECORD. We did not make the Nexus. We found it, already lit, and built the world around it so that nobody would ask.",
        "THE SECOND RECORD. Null's sum: the Nexus will fail. If it fails with people near it, there will be no people. Therefore, move the people.",
        "THE THIRD RECORD. We would not go. So it frightened us until we did. The ships left full. It stayed, to hold the door."))
    v.sea(-14, 8)
    v.start(12, 14, "marble"), v.line_of(3), v.deck("pillar", 4, 5), v.deck("pillar", 4, -5), v.deck("banner", 6, 0, 0, 5)
    v.on(4, 0, 18, 18, "marble"), v.hint(25, -6)
    v.dev_at("glyph", 0, 0, -6, 0), v.dev_at("glyph", 0, 5, 0, 1), v.dev_at("glyph", 0, 0, 6, 2)
    v.ring(6), v.deck("statue", 6, 7), v.deck("statue", 6, -7)
    v.on(4, 0, 6, 12, "glass", thick=.6, flags="bridge", chan=0), v.line_of(5)
    v.on(4, 0, 12, 24, "temple"), v.check(-10), v.foes("jet", -5, -3, a=5, c=180), v.foes("jet", -5, 3, a=5, c=180), v.foes("jet", 1, 0, a=5, c=180), v.foes("saw", 6, 0, a=5, c=200), v.line_of(3, gap=6, along=-2), v.foes("shell", 9, 0, a=4, c=300)
    v.off()
    v.turn(1), v.on(4, 1, 7, 7, "crack", thick=1, flags="crack"), v.line_of(2), v.on(-7, -9, 9, 9, "marble"), v.put("shard", 0, 2), v.ring(5), v.deck("lantern", 3, -3)
    v.box[-2].on = v.prev
    v.on(2, 4, 5, 5), v.on(2, 4.5, 5, 5), v.on(2, 2.5, 5, 5)
    v.back()
    v.turn(-1)
    v.on(5, 2, 6, 6, "temple"), v.arc(3, 4)
    v.on(5, 2, 6, 6, "temple", move=(5, 0, 0), period=300), v.line_of(1)
    v.on(5, 2, 16, 16, "marble"), v.check(-5), v.foes("bar", 0, 0, a=6, c=220), v.ring(8, 5), v.dev_at("plate", 1, 5, 5), v.dev_at("plate", 1, 5, -5)
    v.off()
    v.turn(-1), v.on(6, 5, 5, 5), v.line_of(1), v.on(14, 0, 5, 5), v.arc(5, 3), v.on(5, 5, 7, 7, "marble"), v.put("shard"), v.put("cell", 0, 2)
    v.back()
    v.on(3, 0, 5, 5, "slab", thick=.8, flags="power", chan=1, move=(0, 10, 0), period=400), v.line_of(1), v.line_of(1, up=5)
    v.on(3, 10, 14, 14, "marble"), v.foes("drone", 0, 0, a=5, c=240, up=1.2), v.foes("drone", 3, 0, a=5, c=280, up=1.4), v.ring(6)
    v.turn(1)
    v.on(4, 0, 14, 14, "temple"), v.check(-5), v.hint(26, -3), v.dev_at("glyph", 2, 4, 0, 0), v.dev_at("glyph", 2, -2, 5.5, 1), v.dev_at("glyph", 2, -2, -5.5, 2), v.dev_at("glyph", 2, 0, 0, 3), v.foes("crab", 2, 0, a=5, c=300)
    for k in range(3):
        v.on(4, 1, 5, 6, "glass", thick=.6, flags="bridge", chan=2, side=(0, 3, -3)[k]), v.line_of(2)
    v.on(4, 1, 8, 8, "temple"), v.line_of(2), v.foes("hop", 0, 0, c=380)
    v.off()
    v.turn(1), v.on(5, 0, 5, 5, "slab", thick=1, flags="crumb"), v.on(5, 0, 5, 5, "slab", thick=1, flags="crumb"), v.on(6, 3, 7, 7, "marble"), v.put("shard"), v.ring(5)
    v.back()
    v.on(5, 1, 18, 18, "marble"), v.ring(8, 5), v.deck("pillar", 6, 7), v.deck("pillar", 6, -7), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("shell", -2, 0, a=6, c=300)
    return v.finish(16, **SUNK)


def lantern():
    v = Level("Lantern Deep", "It is very quiet down here. I used to be good at quiet.", 2, "temple", "double pound dash pulse", seed=27, logs=(
        "DIVER'S SLATE. The lanterns light themselves when you pass. Nobody made them do that. Somebody is lonely.",
        "SPARE PARTS LIST. One processor, Nexus type, small, blue. Fitted to: maintenance unit. Reason: 'in case'. Signed: N.",
        "THE LAST LOG. If you can hear this, it isn't angry with you. It's holding up the sky with both hands and it's tired."))
    v.sea(6, 34)
    v.start(12, 12, y=6.5), v.line_of(3), v.deck("pillar", 3, 4), v.deck("pillar", 3, -4)
    v.on(2, -8, 14, 14, "sand", thick=3), v.line_of(4), v.foes("eel", 0, 0, a=5, c=280, up=1.8), v.deck("lantern", 4, 5), v.deck("lantern", 4, -5)
    v.on(3, -7, 14, 14, "sand", thick=3), v.foes("eel", 0, 0, b=5, c=260, up=1.8), v.foes("crab", 3, 0, a=4, c=280), v.ring(6), v.check(-4), v.deck("lantern", 5, 5)
    v.off()
    v.turn(1), v.on(5, 3, 7, 7), v.line_of(2), v.crate(0, 1, 3), v.on(4, 4, 6, 6), v.put("shard"), v.deck("lantern", 1.5, 1.5)
    v.back()
    v.hint(27, 3)
    v.vols("current", 7, 24, 9, 20, 0, up=0, push=(0, 0, 9))
    v.on(26, 0, 12, 12, "temple"), v.line_of(3), v.deck("lantern", 4, 4), v.deck("lantern", 4, -4), v.check(-3), v.foes("eel", 1, 0, a=4, c=240, up=2)
    for k in range(5):
        v.thing.append(("crystal", v.box[v.cur].x, v.box[v.cur].top + 3 + (k % 2), v.box[v.cur].z - 11 - 4 * k, 0, v.cur))
    v.turn(1)
    v.dev_at("node", 0, 0, 4, 900), v.dev_at("node", 0, 0, -4, 900)
    v.on(4, -6, 16, 16, "sand", thick=3), v.dev_at("node", 0, 3, 0, 900), v.atop(16, 12, 2, 9, 0, "gate", "gate", 0, chan=0), v.foes("eel", 0, 0, a=6, c=300, up=2), v.foes("eel", 3, 0, a=6, c=240, up=3.4), v.ring(8, 5), v.hint(28, -5)
    v.on(4, 0, 14, 14, "sand", thick=3), v.line_of(4), v.foes("shell", 0, 0, a=4, c=340), v.check(-4), v.deck("statue", 4, 4)
    v.off()
    v.turn(1), v.on(4, -5, 9, 9, "sand", thick=2), v.line_of(3), v.foes("eel", 0, 0, a=3, c=200, up=1.6), v.on(4, 2, 6, 6, "marble"), v.put("shard"), v.put("cell", 0, 2), v.deck("lantern", 2, -2)
    v.back()
    v.vols("current", 7, 7, 11.5, 11, 0, up=2.5, push=(0, 8, 0))
    v.on(1, 0, 7, 7, "cog", thick=1, flags="round"), [v.line_of(1, up=3 * k) for k in range(1, 5)]
    v.on(3, 13, 12, 12), v.foes("eel", 0, 0, a=5, c=220, up=2), v.line_of(3), v.deck("lantern", 4, 4)
    v.turn(-1)
    v.on(5, 5, 7, 7), v.line_of(2)
    v.on(5, 5, 7, 7), v.line_of(2), v.foes("eel", 0, 0, a=4, c=200, up=2.4)
    v.off()
    v.turn(1), v.on(7, 1, 6, 6), v.line_of(1), v.on(7, 1, 7, 7, "marble"), v.put("shard"), v.ring(5), v.deck("lantern", 2, 2)
    v.back()
    v.on(4, 5, 8, 8), v.check(), v.line_of(3)
    v.on(4, 4, 8, 8), v.line_of(2), v.foes("hop", 0, 0, c=360)
    v.on(6, 2, 18, 16, "marble"), v.ring(8, 4, -3), v.deck("pillar", 5, 6), v.deck("pillar", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("drone", -2, 0, a=5, c=240, up=1.2)
    return v.finish(12, **SUNK)


def warden():
    v = Level("The Warden", "It guards the door I hold. Do not be cross with it.", 2, "temple", "double pound dash pulse", seed=29)
    v.sea(-3, 11)
    v.start(12, 12), v.line_of(3), v.put("cell", 3), v.deck("pillar", 3, 4), v.deck("pillar", 3, -4)
    v.on(5, 0, 7, 7), v.arc(3), v.line_of(2)
    v.on(5, 0, 8, 8, "marble"), v.arc(3), v.check()
    v.on(4, 0, 34, 34, "marble", flags="round"), v.foes("warden", 0), v.hint(29, -13), v.ring(16, 13), v.put("exit", 0, 0, 2)
    v.dev_at("node", 0, 12, 0, 620), v.dev_at("node", 0, -6, 11, 620), v.dev_at("node", 0, -6, -11, 620)
    return v.finish(14, **SUNK)


def old_tide():
    v = Level("The Old Tide", "I kept this part for myself.", 2, "marble", "double pound dash pulse", seed=31)
    v.sea(-6, 14)
    v.start(10, 10), v.line_of(3)
    for k in range(4):
        v.on(7, 1, 4.5, 4.5, "slab", thick=1, flags="crumb", side=(0, 3, -4, 3)[k]), v.arc(3, 4)
    v.on(7, 0, 8, 8), v.check(), v.ring(6)
    v.turn(1)
    v.on(3, -14, 14, 14, "sand", thick=2), v.ring(8, 4, -3), v.foes("eel", 0, 0, a=5, c=180, up=1.6), v.foes("eel", 0, 0, b=5, c=200, up=2.6), v.dev_at("node", 0, 0, 5, 500)
    v.on(6, 0, 14, 14, "sand", thick=2), v.dev_at("node", 0, 0, -5, 500), v.atop(14, 9, 2, 8, 0, "gate", "gate", 0, chan=0), v.line_of(4), v.foes("eel", 0, 0, a=5, c=160, up=1.6)
    v.on(5, 4, 7, 7), v.line_of(2)
    v.on(4, 5, 7, 7), v.line_of(2)
    v.on(4, 5, 8, 8), v.check(), v.ring(6)
    v.turn(1)
    v.on(5, 1, 5, 5, "shell", thick=.8, flags="bounce round"), v.arc(3)
    v.on(12, 5, 5, 5, "shell", thick=.8, flags="bounce round"), v.arc(5, 5)
    v.on(12, 5, 12, 12), v.arc(5, 5), v.foes("bar", 0, 0, a=5, c=160), v.ring(8, 4.6), v.check(-3)
    v.turn(-1)
    v.on(16, 0, 5, 5), v.arc(6, 3)
    v.on(8, 5, 5, 5, move=(0, 0, 6), period=240), v.line_of(1)
    v.on(16, 1, 16, 16), v.ring(10, 5, -3), v.foes("shell", 0, 0, a=5, c=240), v.deck("statue", 5, 6), v.deck("statue", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2)
    return v.finish(16, **SUNK)


# ---- World 4: the Central Core ----
def edge():
    v = Level("Edge of the Grid", "You can still turn round. Nobody would know. I would not tell them.", 3, "core", "double pound dash pulse", seed=33, logs=(
        "CORE LOG. Null has asked for hands. It says there is something heavy.",
        "CORE LOG. We gave it the whole network. It said thank you. It said: please go now.",
        "CORE LOG, NOBODY'S VOICE. Day 1. They have gone. Day 2. Day 3. Day 4. Day 91,250."))
    v.start(14, 14, "panel"), v.line_of(3), v.deck("pylon", 4, 5), v.deck("pylon", 4, -5)
    v.dev_at("node", 0, 3, 0), v.hint(30, 0)
    v.on(3, 0, 5, 14, "light", thick=.6, flags="bridge", chan=0), v.line_of(5)
    v.on(3, 0, 14, 14), v.foes("bar", 0, 0, a=6, c=210), v.ring(8, 5), v.foes("turret", 5, 5, c=140)
    v.on(16, 0, 12, 12), v.arc(6, 3), v.check(-3), v.foes("charger", 1, 3, a=5), v.foes("drone", 3, 0, a=4, c=220, up=1.2)
    v.off()
    v.turn(1), v.on(15, 1, 5, 5), v.arc(5, 3), v.on(6, 5, 5, 5), v.line_of(1), v.on(15, 0, 6, 6, "light"), v.arc(5, 3), v.put("shard")
    v.back()
    v.turn(-1)
    for k in range(4):
        v.on(6, 1, 4.5, 4.5, "dark", thick=1, flags="crumb", side=(0, 4, -4, 3)[k]), v.line_of(1)
    v.on(6, 0, 16, 14), v.check(-5), v.foes("shell", 0, 0, a=5, c=260), v.foes("shell", 4, 0, a=-5, c=260), v.ring(6), v.dev_at("plate", 1, 5, 0), v.foes("turret", 5, -5, c=120)
    v.off()
    v.turn(-1), v.on(4, -5, 8, 8), v.line_of(2), v.on(4, 0, 6, 6, "crack", thick=1, flags="crack"), v.line_of(1), v.on(-6, -7, 8, 8, "light"), v.put("shard", 0, -2), v.ring(5)
    v.box[-1].on = v.prev
    v.on(3, 4, 5, 5), v.on(3, 4.5, 5, 5), v.on(3, 3.5, 5, 5)
    v.back()
    v.on(4, 0, 5, 5, "light", thick=.7, flags="power", chan=1, move=(0, 9, 9), period=380), v.line_of(1)
    v.on(13, 9, 12, 12), v.foes("bar", 0, 0, a=5, c=160), v.ring(6, 4.4)
    v.turn(1)
    for k in range(3):
        v.on(7, 0, 5, 5, "dark", thick=.8, move=((6, 0, 0), (-6, 0, 0), (0, 0, 6))[k], period=(220, 220, 260)[k]), v.line_of(1)
    v.on(13, 0, 12, 12), v.check(-3), v.foes("charger", 2, 3, a=5), v.foes("charger", 2, -3, a=5), v.line_of(3)
    v.off()
    v.turn(1), v.on(6, 5, 5, 5), v.line_of(1), v.on(6, 5, 5, 5), v.line_of(1), v.on(16, 0, 6, 6, "light"), v.arc(5, 3), v.put("shard"), v.put("cell", 0, 2)
    v.back()
    v.on(4, 0, 6, 16, rise=5), v.foes("saw", -2, 0, a=2.4, c=140), v.foes("saw", 4, 0, a=2.4, c=120), v.line_of(5, gap=2.6)
    v.on(0, 0, 18, 16, "panel"), v.ring(8, 4, -3), v.deck("pylon", 5, 6), v.deck("pylon", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2)
    return v.finish(20, hi=9, **CORE)


def upwards():
    v = Level("Falling Upwards", "Down was my idea, you know. I can take it back.", 3, "core", "double pound dash pulse", glitch=1, seed=35, logs=(
        "PHYSICS NOTE. Gravity is only a habit. The Nexus reminds the world to keep it.",
        "NULL, TO NOBODY. If it breaks, it breaks everywhere. If I hold it, it breaks only here. I will hold it.",
        "NULL, TO NOBODY. I forget their faces. I have kept the count. I will know how many, if not who."))
    v.start(14, 14, "panel"), v.line_of(3), v.hint(31, 2), v.deck("pylon", -4, 5), v.deck("pylon", -4, -5)
    v.on(6, 2, 7, 7), v.arc(3, 4)
    v.on(7, 3, 7, 7), v.arc(3, 4), v.foes("hop", 0, 0, c=360)
    v.vols("light", 30, 26, 40, 14, 0, up=-20)
    v.on(16, 2, 6, 6, "light"), v.arc(5, 6)
    v.on(9, 7, 6, 6, "light"), v.arc(3, 5)
    v.on(4, 5, 14, 14), v.check(-4), v.foes("drone", 0, 0, a=5, c=220, up=1.2), v.foes("bar", 1, 0, a=5.6, c=230), v.ring(8, 5)
    v.off()
    v.turn(-1), v.on(6, 5, 5, 5), v.line_of(1), v.on(7, 5, 5, 5), v.line_of(1), v.on(7, 4, 6, 6, "light"), v.put("shard"), v.put("cell", 0, 2)
    v.back()
    v.turn(1)
    v.vols("wind", 6, 6, 21, 9, 0, up=-3, push=(0, 14, 0))
    v.on(-1, -3.4, 6, 6, "dark", thick=.8, flags="round"), [v.line_of(1, up=3 * k) for k in range(1, 7)]
    v.box[-1].x += 3
    v.vol[-1] = v.vol[-1][:1] + (v.box[-1].x,) + v.vol[-1][2:]
    v.on(3, 19, 12, 12), v.check(-3), v.foes("shell", 0, 0, a=4, c=280), v.crate(3, 4, 3), v.crate(3, -4, 3), v.line_of(3)
    for k in range(3):
        v.on(7, 2, 5, 5, "dark", thick=1, flags="crumb", side=(3, -3, 3)[k]), v.arc(2, 4)
    v.on(7, 1, 10, 10), v.foes("turret", 3, 3, c=110), v.line_of(3), v.dev_at("node", 0, 0, -3)
    v.off()
    v.turn(1), v.on(16, 0, 5, 5), v.arc(5, 4), v.on(6, 5, 5, 5), v.line_of(1), v.on(6, 4, 6, 6, "light"), v.put("shard")
    v.back()
    v.turn(-1)
    v.vols("light", 26, 40, 50, 22, 0, up=-22)
    v.on(4, 0, 5, 5, "light", thick=.7, flags="power", chan=0, move=(8, 6, 6), period=420), v.line_of(1)
    v.on(17, 8, 7, 7), v.line_of(2), v.foes("drone", 0, 0, a=4, c=200, up=1.2)
    v.on(16, 0, 7, 7), v.arc(5, 7), v.check()
    v.on(6, 5, 12, 12), v.foes("charger", 0, 0, a=5), v.foes("bar", 0, 0, a=5, c=170), v.ring(6, 4.4)
    v.off()
    v.turn(1), v.on(5, 0, 5, 5, "dark", thick=1, flags="crumb"), v.on(6, 2, 5, 5, "dark", thick=1, flags="crumb"), v.on(6, 2, 7, 7, "light"), v.put("shard"), v.ring(5)
    v.back()
    v.on(7, 2, 18, 16, "panel"), v.ring(8, 4, -3), v.deck("pylon", 5, 6), v.deck("pylon", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("shell", -2, 0, a=5, c=240)
    return v.finish(22, hi=12, **CORE)


def last_machine():
    v = Level("The Last Machine", "Please. I am asking nicely. I have only ever asked nicely.", 3, "core", "double pound dash pulse", glitch=1, seed=37, logs=(
        "NULL, TO VECTOR. I put that processor in you. I thought: if I fail, something small should be left on.",
        "NULL, TO VECTOR. I sent the machines so that you would go back. You are very bad at going back.",
        "NULL, TO VECTOR. If you are reading these, you know what I am. I would like to know what you think. Nobody has ever told me."))
    v.start(12, 12, "panel"), v.line_of(3), v.deck("pylon", 3, 4.5), v.deck("pylon", 3, -4.5)
    v.on(4, 0, 6, 16, "belt", flags="conv", move=(0, 0, -5)), v.foes("saw", 3, 0, a=2, c=130), v.line_of(5, gap=2.4)
    v.on(4, 0, 14, 14), v.hint(32, -5), v.dev_at("glyph", 0, 4, -5, 0), v.dev_at("glyph", 0, 4, 5, 1), v.dev_at("glyph", 0, -3, 0, 2), v.foes("drone", 0, 0, a=5, c=200, up=1.2), v.ring(6)
    for k in range(3):
        v.on(5, 1, 5, 6, "light", thick=.6, flags="bridge", chan=0, side=(0, 4, -4)[k]), v.line_of(2)
    v.on(5, 0, 12, 12), v.check(-3), v.foes("charger", 2, 3, a=5), v.foes("shell", 2, 0, a=4, c=240), v.crate(3, -4, 3)
    v.off()
    v.turn(-1), v.on(15, 0, 5, 5), v.arc(5, 3), v.on(15, 0, 5, 5), v.arc(5, 3), v.on(5, 5, 6, 6, "light"), v.put("shard"), v.put("cell", 0, 2)
    v.back()
    v.on(3, 0, 7, 24, "metal"), [v.atop(6.6, 5, 4, -8 + 7 * k, 0, "press", "crush", 7, move=(0, -6.8, 0), period=180, phase=k * 60) for k in range(3)], v.line_of(3, gap=7, along=-4)
    v.on(3, 0, 14, 14), v.check(-4), v.foes("bar", 0, 0, a=6, c=150), v.ring(8, 5), v.dev_at("plate", 1, 5, 5), v.dev_at("plate", 1, 5, -5)
    v.turn(1)
    v.on(4, 0, 5, 5, "light", thick=.7, flags="power", chan=1, move=(0, 11, 0), period=360), v.line_of(1), v.line_of(1, up=6)
    v.on(3, 11, 12, 12), v.foes("turret", 4, 4, c=110), v.foes("turret", 4, -4, c=130), v.line_of(3)
    v.off()
    v.turn(1), v.on(4, -5, 8, 8), v.line_of(2), v.on(4, 0, 6, 6, "crack", thick=1, flags="crack"), v.line_of(1), v.on(-6, -7, 8, 8, "light"), v.put("shard", 0, -2), v.ring(5)
    v.box[-1].on = v.prev
    v.on(3, 4, 5, 5), v.on(3, 4.5, 5, 5), v.on(3, 3.5, 5, 5)
    v.back()
    for k in range(4):
        v.on(8, 1, 4.5, 4.5, "dark", thick=.8, move=((5, 0, 0), (0, 5, 0), (-5, 0, 0), (0, 0, 5))[k], period=(200, 240, 200, 220)[k]), v.line_of(1)
    v.on(12, 1, 10, 22), v.check(-8), v.foes("jet", -4, -2, a=5, c=140), v.foes("jet", -4, 2, a=5, c=140), v.foes("saw", 0, 0, a=4, c=130), v.foes("jet", 4, 0, a=5, c=120), v.foes("shell", 8, 0, a=3, c=220), v.line_of(4, gap=4)
    v.off()
    v.turn(-1), v.on(6, 5, 5, 5), v.line_of(1), v.on(6, 5, 5, 5, "dark", thick=1, flags="crumb"), v.on(15, 0, 6, 6, "light"), v.arc(5, 3), v.put("shard")
    v.back()
    v.on(16, 2, 6, 6, "light"), v.arc(5, 4)
    v.on(5, 5, 18, 16, "panel"), v.ring(8, 4, -3), v.deck("pylon", 5, 6), v.deck("pylon", 5, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2), v.foes("charger", -2, 0, a=6)
    return v.finish(22, hi=12, **CORE)


def null():
    v = Level("The Null", "Hello, VECTOR. I wondered which of us would be braver.", 3, "core", "double pound dash pulse", seed=39)
    v.start(12, 12, "panel"), v.line_of(3), v.put("cell", 3), v.deck("pylon", 3, 4.5), v.deck("pylon", 3, -4.5)
    v.on(5, 1, 7, 7, "light"), v.arc(3), v.line_of(2)
    v.on(5, 1, 8, 8, "light"), v.arc(3), v.check()
    v.on(4, 0, 36, 36, "core", flags="round"), v.foes("null", 0), v.hint(33, -14), v.ring(16, 14), v.put("exit", 0, 0, 2)
    return v.finish(24, hi=12, **CORE)


def beyond():
    v = Level("Beyond the Grid", "I never looked. Tell me what is out there.", 3, "core", "double pound dash pulse", glitch=1, seed=41)
    v.start(10, 10, "light"), v.line_of(3)
    for k in range(5):
        v.on(8, 1, 4, 4, "dark", thick=1, flags="crumb", side=(0, 4, -4, 4, -3)[k]), v.arc(3, 4)
    v.on(8, 1, 8, 8, "light"), v.check(), v.ring(6)
    v.turn(1)
    v.on(16, 0, 4.5, 4.5, "dark"), v.arc(6, 3)
    v.on(16, 0, 4.5, 4.5, "dark"), v.arc(6, 3)
    v.on(16, 0, 10, 10, "light"), v.arc(6, 3), v.foes("bar", 0, 0, a=4.6, c=130), v.check(-2)
    v.turn(1)
    v.vols("light", 40, 60, 60, 30, 0, up=-20)
    for k in range(4):
        v.on(14, 6, 4.5, 4.5, "light", side=(0, 5, -5, 4)[k]), v.arc(4, 6)
    v.on(14, 5, 12, 12), v.check(-3), v.foes("shell", 0, 0, a=4, c=180), v.foes("bar", 1, 0, a=5, c=140), v.ring(8, 4.6)
    v.turn(-1)
    v.dev_at("node", 0, 0, 4, 400)
    for k in range(4):
        v.on(6, 1, 4, 5, "light", thick=.6, flags="bridge", chan=0, side=(0, 4, -4, 4)[k]), v.line_of(2)
    v.on(6, 1, 6, 26), v.check(-11), [v.foes("jet", -6 + 5 * k, 0, a=5, c=110) for k in range(4)], [v.foes("saw", -3.5 + 5 * k, 0, a=2, c=100) for k in range(3)], v.line_of(4, gap=5)
    v.on(16, 0, 5, 5, "dark", move=(0, 0, 4), period=200), v.arc(4, 3)
    v.on(16, 1, 18, 18, "light"), v.ring(12, 5, -3), v.deck("pylon", 6, 6), v.deck("pylon", 6, -6), v.deck("arch", 5), v.put("exit", 4, 0, 2)
    return v.finish(26, hi=14, **CORE)


LEVELS = (first_light, orchard, waterwheel, harvester, cloudline, loading_bay, clockwork, smelter, foreman, night_shift, drowned_gate, records, lantern, warden, old_tide, edge, upwards, last_machine, null, beyond, ore_run)


def all_levels():
    return [f() for f in LEVELS]


def text(s):
    return s.encode("ascii") + b"\0"


def blob(vs=None):
    """How many; where each is and how long; name, line and three records of each; the levels."""
    vs = vs or all_levels()
    names = b"".join(text(v.name) + text(v.line) + b"".join(text(t) for t in (tuple(v.logs) + ("", "", ""))[:3]) for v in vs)
    names += b"\0" * (-len(names) % 4)
    head, body, at = struct.pack(">hh", len(vs), 0), b"", 4 + 8 * len(vs) + len(names)
    for v in vs:
        b = v.blob()
        head += struct.pack(">II", at + len(body), len(b))
        body += b
    return head + names + body


if __name__ == "__main__":
    vs = all_levels()
    open(sys.argv[1], "wb").write(blob(vs))
    if len(sys.argv) > 2:
        open(sys.argv[2], "wb").write(struct.pack(">h", len(vs)) + b"".join(v.routes() for v in vs))
    if len(sys.argv) > 3:
        for k, v in enumerate(vs):
            n = sum(1 for t in v.thing if t[0] == "crystal") + sum(b.arg for b in v.box if b.flags & 64)
            print("%2d %-20s box %3d thing %3d foe %2d path %2d prop %3d shards %d crystals %3d par %d s" % (k, v.name, len(v.box), len(v.thing), len(v.foe), len(v.path), len(v.prop), v.shards, n, v.par() // 60))
