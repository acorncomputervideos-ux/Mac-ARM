#!/usr/bin/env python3
"""Ninefold's alert sounds (original: synthesized here from simple
formulas, no recordings), as 'snd ' resources.

Each is a format 1 'snd ' resource ("Inside Macintosh: Sound", chapter 2):
one sampledSynth modifier, one bufferCmd with the offset of a standard
sound header (8-bit offset-binary mono at 22050 Hz) that follows.
"""
import math, struct

RATE = 22050


def _env(t, attack, decay):
    return min(1.0, t / attack) * math.exp(-t / decay)


def chime(t):        # two soft bell partials, a fifth apart
    return _env(t, 0.004, 0.18) * (0.6 * math.sin(2 * math.pi * 1046.5 * t)
                                   + 0.3 * math.sin(2 * math.pi * 1568.0 * t)
                                   + 0.1 * math.sin(2 * math.pi * 2093.0 * t))


def pluck(t):        # a plucked string: odd harmonics dying away fast
    f = 330.0
    return _env(t, 0.002, 0.12) * sum(math.sin(2 * math.pi * f * k * t) / k * math.exp(-t * k * 6)
                                      for k in (1, 2, 3, 5))


def tick(t):         # a short wooden tick
    return _env(t, 0.0005, 0.012) * math.sin(2 * math.pi * 1800 * t) * (1 + 0.5 * math.sin(2 * math.pi * 3700 * t))


def drip(t):         # a falling-then-rising water drop
    f = 900 + 1400 * min(1.0, t / 0.06)
    return _env(t, 0.002, 0.05) * math.sin(2 * math.pi * f * t)


def bell(t):         # a small bell, inharmonic partials
    return _env(t, 0.002, 0.35) * (0.5 * math.sin(2 * math.pi * 880 * t)
                                   + 0.25 * math.sin(2 * math.pi * 880 * 2.76 * t)
                                   + 0.15 * math.sin(2 * math.pi * 880 * 5.4 * t))


def _bar(t, f, d):   # one wooden bar, struck softly
    return 0 if t < 0 else _env(t, 0.002, d) * (math.sin(2 * math.pi * f * t) + 0.3 * math.exp(-t / 0.03) * math.sin(2 * math.pi * f * 3.93 * t))


def marimba(t):      # up three steps and home
    return 0.5 * sum(_bar(t - k * 0.09, f, 0.13) for k, f in enumerate((392.0, 493.9, 587.3, 784.0)))


def bubbles(t):      # four of them, each smaller than the last
    a = 0.0
    for k, f in enumerate((420, 560, 760, 1010)):
        u = t - k * 0.085
        if u >= 0:
            a += _env(u, 0.006, 0.035) * math.sin(2 * math.pi * (f + 2600 * u) * u)
    return 0.7 * a


def cuckoo(t):       # from the clock on the wall
    a = 0.0
    for s, f in ((0.0, 784.0), (0.3, 622.3)):
        u = t - s
        if 0 <= u < 0.27:
            a += min(1, u / 0.03, (0.27 - u) / 0.06) * (math.sin(2 * math.pi * f * u) + 0.18 * math.sin(4 * math.pi * f * u))
    return 0.6 * a


def harp(t):         # a hand drawn across it
    return 0.34 * sum(_env(t - k * 0.055, 0.002, 0.28) * (math.sin(2 * math.pi * f * (t - k * 0.055)) + 0.4 * math.sin(4 * math.pi * f * (t - k * 0.055)))
                      for k, f in enumerate((392.0, 440.0, 523.3, 587.3, 659.3, 784.0, 880.0)) if t >= k * 0.055)


def typewriter(t):   # two keys and the bell at the end of the line
    a = sum(_env(t - s, 0.0005, 0.008) * math.sin(2 * math.pi * f * (t - s)) * (1 + 0.8 * math.sin(2 * math.pi * 4100 * t)) for s, f in ((0, 1300), (0.12, 1500)) if t >= s)
    u = t - 0.24
    return 0.6 * a + (0.4 * _env(u, 0.001, 0.22) * (math.sin(2 * math.pi * 2093 * u) + 0.4 * math.sin(2 * math.pi * 5610 * u)) if u >= 0 else 0)


def owl(t):          # "hoo... hoo-hoo", from a dark tree
    a = 0.0
    for s, d in ((0.0, 0.3), (0.42, 0.14), (0.6, 0.34)):
        u = t - s
        if 0 <= u < d:
            a += min(1, u / 0.05, (d - u) / 0.08) * math.sin(2 * math.pi * (392 * u - 40 * u * u) + 0.25 * math.sin(2 * math.pi * 6 * u))
    return 0.6 * a


# Interface sounds (0.72; docs/DESKTOP.md): quiet, short, unnamed (so the
# Sound panel doesn't offer them as alert sounds); src/toolbox/sound.c
# plays them by ID.
def ui_menu(t):      # a soft click as a menu item is chosen
    return 0.35 * _env(t, 0.0004, 0.006) * math.sin(2 * math.pi * 2400 * t)


def _sweep(t, f0, f1, dur):
    # the phase of a linear sweep from f0 to f1 over dur seconds
    k = (f1 - f0) / dur
    return 2 * math.pi * (f0 * t + k * t * t / 2)


def ui_open(t):      # a short rising glide
    return 0.3 * min(1.0, t / 0.01) * max(0.0, 1 - t / 0.09) * math.sin(_sweep(t, 500, 1100, 0.09))


def ui_close(t):     # a short falling glide
    return 0.3 * min(1.0, t / 0.01) * max(0.0, 1 - t / 0.09) * math.sin(_sweep(t, 1000, 450, 0.09))


_noise_state = [12345]


def _noise():
    _noise_state[0] = (_noise_state[0] * 1103515245 + 12345) & 0x7fffffff
    return _noise_state[0] / 0x3fffffff - 1.0


def ui_bin(t):       # paper crumpling: three soft bursts of noise
    a = 0.0
    for start in (0.0, 0.07, 0.15):
        if t >= start:
            a += _env(t - start, 0.003, 0.025)
    return 0.3 * a * _noise()


_bin_phase = [0.0]


def ui_bin_full(t):  # the same, and then the Bin is heard to have enjoyed it
    u = t - 0.62
    if u < 0:
        _bin_phase[0] = 0.0
        return ui_bin(t)
    f = 92 - 34 * u + 9 * math.sin(u * 41) + 6 * math.sin(u * 97)      # a rattling low note, sinking
    _bin_phase[0] += f / 22050
    p = _bin_phase[0] % 1.0
    buzz = math.exp(-p * 9) * math.sin(2 * math.pi * p * 4.3) + 0.4 * math.exp(-p * 5) * math.sin(2 * math.pi * p * 9.1)
    level = min(u / 0.04, 1.0) * min(max((0.62 - u) / 0.16, 0.0), 1.0)
    return 0.62 * level * (buzz + 0.05 * _noise())


def ui_drop(t):      # a low, short thump as items land
    return 0.45 * _env(t, 0.002, 0.03) * math.sin(2 * math.pi * (140 - 300 * t) * t)


def ui_remind(t):    # a reminder: a small bell, struck three times
    a = 0.0
    for k in range(3):
        u = t - k * 0.32
        if u >= 0:
            a += sum(g * math.exp(-u / d) * math.sin(2 * math.pi * f * u)
                     for f, g, d in ((1046.5, 1, .25), (2093 * 1.19, .5, .12), (1046.5 * 4.1, .25, .05)))
    return 0.3 * a


def ui_shot(t):      # a camera's shutter: a click, the blind running, a click
    a = _env(t, 0.0005, 0.007)
    if t >= 0.02:
        a += 0.35 * _env(t - 0.02, 0.01, 0.03)
    if t >= 0.085:
        a += 0.8 * _env(t - 0.085, 0.0005, 0.009)
    return 0.5 * a * (0.7 * _noise() + 0.3 * math.sin(2 * math.pi * 1500 * t))


def ui_purr(t):      # Edwin: 25 soft puffs a second, louder breathing in than out
    breath = 0.55 + 0.45 * math.sin(2 * math.pi * t / 0.95)
    puff = max(0.0, math.sin(2 * math.pi * 25 * t)) ** 2
    return min(1.0, t / 0.15, (1.9 - t) / 0.2) * breath * puff * (0.4 * math.sin(2 * math.pi * 92 * t) + 0.2 * math.sin(2 * math.pi * 184 * t) + 0.07 * _noise())


def ui_mew(t):       # Edwin: "mrow", a glide up and down through an opening mouth
    f = 520 + 260 * math.sin(math.pi * min(t / 0.36, 1)) - 120 * t
    ui_mew.phase = 0.0 if t == 0 else ui_mew.phase + 2 * math.pi * f / RATE
    mouth = math.sin(math.pi * min(t / 0.4, 1))
    a = sum(g * math.sin(ui_mew.phase * k) for k, g in ((1, 0.5), (2, 0.35 * mouth + 0.05), (3, 0.3 * mouth), (4, 0.12 * mouth)))
    return 0.35 * min(1.0, t / 0.03, max(0.0, (0.4 - t) / 0.12)) * a


def ui_start(t):     # the desktop is here (1.8): a chord that opens like a curtain, low to high, and a last small light on top
    a = 0.0
    for s, f, g, d in ((0, 146.83, .5, 1.5), (.05, 220.0, .42, 1.4), (.12, 293.66, .38, 1.3), (.21, 369.99, .34, 1.2), (.32, 493.88, .3, 1.1), (.46, 659.26, .24, 1.0)):
        u = t - s
        if u > 0:
            a += g * min(1, u / 0.05) * math.exp(-u / d) * (math.sin(2 * math.pi * f * u) + 0.32 * math.exp(-u * 2) * math.sin(4 * math.pi * f * 1.001 * u) + 0.1 * math.exp(-u * 4) * math.sin(6 * math.pi * f * u))
    for s, f in ((.8, 1318.5), (.94, 1975.5)):
        u = t - s
        if u > 0:
            a += 0.1 * _env(u, 0.004, 0.5) * math.sin(2 * math.pi * f * u)
    return 0.42 * a * min(1, (2.9 - t) / 0.5)


UI_SOUNDS = [                   # (id, function, seconds)
    (8300, ui_menu, 0.03),
    (8301, ui_open, 0.1),
    (8302, ui_close, 0.1),
    (8303, ui_bin_full, 1.3),
    (8304, ui_drop, 0.1),
    (8305, ui_shot, 0.14),
    (8306, ui_remind, 1.4),
    (8307, ui_purr, 1.9),
    (8308, ui_mew, 0.4),
    (8309, ui_start, 2.9),
]

SOUNDS = [                      # (id, name, function, seconds)
    (8192, "Chime", chime, 0.55),
    (8193, "Pluck", pluck, 0.45),
    (8194, "Tick", tick, 0.08),
    (8195, "Drip", drip, 0.25),
    (8196, "Bell", bell, 0.9),
    (8197, "Marimba", marimba, 0.75),
    (8198, "Bubbles", bubbles, 0.45),
    (8199, "Cuckoo", cuckoo, 0.6),
    (8200, "Harp", harp, 1.1),
    (8201, "Typewriter", typewriter, 1.0),
    (8202, "Owl", owl, 0.95),
]


def snd_resource(fn, seconds, level=0.8):
    n = int(RATE * seconds)
    samples = bytes(max(0, min(255, round(128 + 127 * level * fn(i / RATE)))) for i in range(n))
    header_offset = 20
    out = struct.pack(">HH", 1, 1)                     # format 1, one modifier
    out += struct.pack(">HI", 5, 0)                    # sampledSynth, init 0
    out += struct.pack(">H", 1)                        # one command
    out += struct.pack(">HhI", 0x8000 | 81, 0, header_offset)   # bufferCmd, data offset
    assert len(out) == header_offset
    out += struct.pack(">IIIIIBB", 0, n, RATE << 16, 0, 0, 0x00, 60)   # standard header
    return out + samples


def add_sounds(rf):
    for rid, name, fn, secs in SOUNDS:
        rf.add(b"snd ", rid, snd_resource(fn, secs), name=name)
    _noise_state[0] = 12345                            # the same bytes every build
    for rid, fn, secs in UI_SOUNDS:
        rf.add(b"snd ", rid, snd_resource(fn, secs, level=1.0))


if __name__ == "__main__":
    for rid, name, fn, secs in SOUNDS:
        print(rid, name, len(snd_resource(fn, secs)))
