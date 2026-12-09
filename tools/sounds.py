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


SOUNDS = [                      # (id, name, function, seconds)
    (8192, "Chime", chime, 0.55),
    (8193, "Pluck", pluck, 0.45),
    (8194, "Tick", tick, 0.08),
    (8195, "Drip", drip, 0.25),
    (8196, "Bell", bell, 0.9),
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


if __name__ == "__main__":
    for rid, name, fn, secs in SOUNDS:
        print(rid, name, len(snd_resource(fn, secs)))
