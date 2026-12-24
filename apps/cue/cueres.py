"""What Corner Pocket and Green Baize share of their resources: the sounds
of balls, cushions, pockets and a small crowd (original)."""
import math

from sounds import _env, _noise

TAU = 2 * math.pi


def click(level, bright):                       # ball on ball
    def f(t):
        return level * _env(t, 0.0003, 0.007) * (math.sin(TAU * 2350 * t) + bright * math.sin(TAU * 5200 * t) + 0.35 * math.sin(TAU * 1180 * t) + 0.2 * _noise())
    return f


def rail(level):                                # rubber under cloth
    def f(t):
        return level * _env(t, 0.003, 0.035) * (math.sin(TAU * 118 * t) + 0.5 * math.sin(TAU * 205 * t) + 0.15 * _noise())
    return f


def pocket(t):                                  # it drops into leather, and knocks another
    a = 0.6 * _env(t, 0.002, 0.045) * (math.sin(TAU * 150 * t) + 0.4 * _noise())
    for s, g in ((0.11, 0.3), (0.2, 0.16)):
        if t >= s:
            a += g * _env(t - s, 0.0004, 0.012) * (math.sin(TAU * 1500 * (t - s)) + 0.5 * math.sin(TAU * 420 * (t - s)))
    return a


def tip(t):                                     # leather on ivory
    return 0.55 * _env(t, 0.0008, 0.012) * (math.sin(TAU * 760 * t) + 0.5 * math.sin(TAU * 1630 * t) + 0.25 * _noise())


_low = [0.0]


def clap(t):                                    # thirty people who know what they have seen
    a = 0.0
    for k in range(34):
        gap = 0.17 + (k * 37 % 23) * 0.004
        u = (t - (k * 53 % 31) * 0.009) % gap
        if t > (k * 53 % 31) * 0.009:
            a += (0.5 + (k * 17 % 7) * 0.08) * _env(u, 0.001, 0.007)
    _low[0] += 0.55 * (_noise() - _low[0])
    return 0.2 * min(a, 4.0) * _low[0] * min(1.0, t * 5) * max(0.0, min(1.0, (2.4 - t) / 1.4))


SOUNDS = [(200, click(0.16, 0.2), 0.05), (201, click(0.36, 0.35), 0.06), (202, click(0.6, 0.6), 0.07), (203, rail(0.3), 0.15), (204, rail(0.6), 0.2),
          (205, pocket, 0.3), (206, tip, 0.07), (207, clap, 2.4)]


def how_box(rf, r):                             # "How to Play"
    rf.add(b"DITL", 129, r.ditl_res([(r.BUTTON, (150, 330, 170, 410), "OK"), (r.STATTEXT | r.DISABLED, (10, 74, 144, 414), "^0"), (r.ICON | r.DISABLED, (10, 20, 42, 52), 128)]))
    rf.add(b"ALRT", 129, r.alrt_res(182, 430, 129))
