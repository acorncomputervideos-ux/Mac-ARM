#!/usr/bin/env python3
"""Hellcat's noises (original: made here from arithmetic, no recordings).
In the order of world.h's EV_.    sounds.py OUT.wav    one after another."""
import sys

import numpy as np

RATE = 22050
TAU = 2 * np.pi


def T(s):
    return np.arange(int(s * RATE)) / RATE


def noise(t, seed=1):
    return np.random.RandomState(seed).uniform(-1, 1, len(t))


def band(x, lo, hi):
    q, f = np.fft.rfft(x), np.fft.rfftfreq(len(x), 1 / RATE)
    q *= 1 / (1 + (f / hi) ** 4) * (f / lo) ** 2 / (1 + (f / lo) ** 2)
    return np.fft.irfft(q, len(x))


def curve(t, pts):
    return np.interp(t / t[-1], [p[0] for p in pts], [p[1] for p in pts])


def tone(t, f):
    return np.sin(TAU * np.cumsum(np.broadcast_to(f, t.shape)) / RATE)


def buzz(t, f, n=18, tilt=1.0):
    ph = TAU * np.cumsum(np.broadcast_to(f, t.shape)) / RATE
    return sum(np.sin(ph * k + k * k * .4) / k ** tilt for k in range(1, n))


def end(t, a=.003, r=.03):
    return np.clip(t / a, 0, 1) * np.clip((t[-1] - t) / r, 0, 1)


def voice(s, pitch, mouth, rough=0.0, rate=31, size=1.0):       # a throat, and a mouth that opens: mouth 0 to 1; size: of the head
    t = T(s)
    f, m = curve(t, pitch), curve(t, mouth)
    f = f * (1 + .012 * np.sin(TAU * 6.5 * t) + rough * .06 * np.sin(TAU * rate * t))
    ph, x = TAU * np.cumsum(f) / RATE, 0
    f1, f2 = (450 + 900 * m) / size, (2000 + 900 * (1 - np.abs(2 * m - 1))) / size
    for k in range(1, 30):
        h = f * k
        g = 1 / (1 + ((h - f1) / (330 / size)) ** 2) + .5 * m / (1 + ((h - f2) / (420 / size)) ** 2) + (.35 if k == 1 else .02)
        x = x + g * np.sin(ph * k + k * k * .4) / (1 + .08 * k) * (h < 9000)
    x = x * (1 - rough * .5 * (.5 + .5 * np.sin(TAU * rate * t)))
    if rough > .4:
        x = x + band(noise(t, 5), 500, 3500) * rough * .9
    return x * (.3 + .7 * np.clip(m * 2, 0, 1)) * end(t, .02, .1)


def claw():
    t = T(.2)
    return band(noise(t), 1500, 6000) * np.sin(np.pi * np.clip(t / .16, 0, 1)) ** 2 + .3 * tone(t, 2400 - 7000 * t) * np.exp(-t * 30) * end(t)


def nail():
    t = T(.13)
    return tone(t, 260 * np.exp(-t * 26) + 60) * np.exp(-t * 34) + band(noise(t), 1200, 7000) * np.exp(-t * 70) + .3 * tone(t, 3100) * np.exp(-t * 55)


def blunder():
    t = T(.75)
    x = tone(t, 130 * np.exp(-t * 14) + 38) * np.exp(-t * 8) * 1.6 + band(noise(t), 90, 2600) * np.exp(-t * 9) * 2
    for d, f in ((.18, 1900), (.27, 2500), (.38, 2100), (.52, 2900)):       # and the tins come down
        u = np.clip(t - d, 0, None)
        x += .22 * (t > d) * np.sin(TAU * f * u) * np.exp(-u * 38)
    return np.tanh(x) * end(t)


def hairball():                                 # everybody who has lived with one knows this sound
    t = T(.42)
    return np.tanh(voice(.42, ((0, 150), (.4, 240), (1, 90)), ((0, .1), (.5, .9), (1, .3)), .9, 24) * 1.2) + tone(t, 180 * np.exp(-t * 9) + 40) * np.exp(-t * 9)


def laser():
    t = T(.1)
    return (tone(t, 1500 + 90 * np.sin(TAU * 70 * t)) * .5 + buzz(t, 187, 9) * .3) * end(t, .008, .02)


def tails():
    t = T(.95)
    x = sum(tone(np.clip(t - i * .045, 0, None), 300 + i * 95 + 500 * t) * (t > i * .045) * np.exp(-np.clip(t - i * .045, 0, None) * 5) for i in range(9)) * .3
    return np.tanh(x + band(noise(t), 100, 1500) * np.exp(-t * 5) + tone(t, 70) * np.exp(-t * 4)) * end(t, .003, .1)


def none():
    t = T(.07)
    return band(noise(t), 1800, 6000) * np.exp(-t * 90) + .4 * tone(t, 900) * np.exp(-t * 80)


def boom():
    t = T(1.1)
    return np.tanh((tone(t, 90 * np.exp(-t * 7) + 28) * np.exp(-t * 4) * 1.5 + band(noise(t), 40, 1300) * np.exp(-t * 4.4) * 2.2) * 1.4) * end(t, .003, .15)


def hit():
    t = T(.1)
    return band(noise(t), 200, 2400) * np.exp(-t * 45) + tone(t, 190 * np.exp(-t * 20)) * np.exp(-t * 35)


def notes(fs, gap, ring=9., shape=0):
    t = T(gap * len(fs) + .28)
    x = 0
    for i, f in enumerate(fs):
        u = np.clip(t - i * gap, 0, None)
        x = x + (t >= i * gap) * (np.sin(TAU * f * u) + (.35 * np.sin(TAU * f * 2 * u) if shape == 0 else np.sign(np.sin(TAU * f * u)) * .35)) * np.exp(-u * ring) * np.clip(u / .003, 0, 1)
    return x * end(t, .001, .06)


def crunch():                                   # fish
    t = T(.26)
    return band(noise(t), 700, 5000) * (np.exp(-((t - .03) / .02) ** 2) + np.exp(-((t - .13) / .025) ** 2)) + .35 * voice(.26, ((0, 420), (1, 640)), ((0, .1), (1, .5)))


def rattle():
    t = T(.18)
    return sum((t >= d) * np.sin(TAU * f * (t - d)) * np.exp(-np.clip(t - d, 0, None) * 60) for d, f in ((0, 1700), (.04, 2300), (.07, 1500), (.1, 2700))) * end(t)


def nip():
    return voice(1.0, ((0, 240), (.3, 700), (.6, 420), (1, 980)), ((0, .1), (.4, 1), (.7, .4), (1, 1)), .35, 26)


def hurt():
    return voice(.3, ((0, 720), (.25, 960), (1, 520)), ((0, .5), (.3, 1), (1, .3)), .5, 38)


def die():
    return voice(1.3, ((0, 700), (.2, 820), (.5, 560), (.8, 420), (1, 230)), ((0, .4), (.2, 1), (.6, .8), (1, .1)), .5, 29)


def jump():
    return voice(.16, ((0, 480), (1, 760)), ((0, .1), (1, .4))) * .5


def land():
    t = T(.14)
    return tone(t, 110 * np.exp(-t * 12)) * np.exp(-t * 24) + band(noise(t), 150, 900) * np.exp(-t * 40) * .6


def door():
    t = T(.7)
    return (buzz(t, 62 + 34 * np.sin(np.pi * t / .7) + 5 * np.sin(TAU * 9 * t), 24, .8) * .22 + band(noise(t), 150, 1100) * .3) * end(t, .05, .12) + np.exp(-((t - .62) / .02) ** 2) * noise(t, 3) * .7


def locked():
    t = T(.3)
    return sum((t >= d) * band(noise(t, 4), 200, 1800) * np.exp(-np.clip(t - d, 0, None) * 50) + (t >= d) * np.sin(TAU * 140 * (t - d)) * np.exp(-np.clip(t - d, 0, None) * 40) for d in (0, .13)) * end(t)


def lift():
    t = T(.8)
    return (buzz(t, curve(t, ((0, 40), (.3, 74), (1, 70))), 16) * .3 + band(noise(t), 100, 500) * .25) * end(t, .06, .2)


def meow():
    return voice(.72, ((0, 430), (.22, 690), (.5, 640), (1, 380)), ((0, 0), (.2, .45), (.55, 1), (1, .25)), .08)


def letter():
    t = T(.3)
    return band(noise(t), 900, 5000) * (.5 + .5 * np.sin(TAU * 34 * t)) * np.exp(-t * 9) * end(t, .01)


def fire():
    t = T(.55)
    return band(noise(t), 120, 1600) * curve(t, ((0, 0), (.15, 1), (1, 0))) * (1 + .4 * np.sin(TAU * 23 * t)) * 1.6


def goo():
    t = T(.35)
    return tone(t, 260 + 190 * np.sin(TAU * 13 * t) * np.exp(-t * 4)) * np.exp(-t * 9) * end(t, .004)


def suck():
    t = T(.6)
    return (buzz(t, 190 + 260 * np.clip(t / .3, 0, 1), 14) * .22 + band(noise(t), 900, 5000) * .6) * end(t, .1, .15)


def fuse():
    t = T(.55)
    return band(noise(t), 2500, 8000) * (.6 + .4 * noise(t, 9)) * end(t, .02, .1) + .3 * tone(t, 1000 + 1600 * t) * (np.sin(TAU * 18 * t) > 0) * end(t)


def climb():                                    # claws in rope
    t = T(.2)
    return band(noise(t), 1100, 5200) * (np.sin(TAU * 21 * t) > -.2) * end(t, .01, .05)


def flap():                                     # the cat flap, going back and forth
    t = T(.9)
    x = 0
    for d, v in ((0, 1), (.17, .7), (.31, .5), (.42, .34), (.51, .22), (.58, .12)):
        u = np.clip(t - d, 0, None)
        x = x + v * (t >= d) * (band(noise(t, 6), 200, 2600) * np.exp(-u * 60) + np.sin(TAU * 210 * u) * np.exp(-u * 45))
    return x * end(t)


def mouse(up):                                    # a mouse, only worse
    return voice(.38 if up else .55, ((0, 1200), (.3, 1700), (1, 1250)) if up else ((0, 1700), (.2, 1900), (1, 500)), ((0, .4), (.5, 1), (1, .3)), .4, 44, .7)


def postman(up):
    t = T(.6)
    k = sum((t >= d) * np.sin(TAU * f * (t - d)) * np.exp(-np.clip(t - d, 0, None) * 45) for d, f in zip(np.arange(0, .5, .06), (900, 1200, 800, 1100, 950, 700, 1000, 640, 540)))
    return (k if up else k[::1] * .8 + np.tanh(voice(.6, ((0, 200), (1, 80)), ((0, .8), (1, .2)), .8, 22, 1.6)) * .7) * end(t)


def hound(up):
    if not up:
        return voice(.7, ((0, 620), (.3, 780), (1, 300)), ((0, .3), (.4, .8), (1, .2)), .3, 30, 1.3)
    a = voice(.22, ((0, 190), (.3, 300), (1, 150)), ((0, .3), (.4, 1), (1, .2)), .9, 37, 1.6)
    return np.concatenate([a, np.zeros(1100), a * 1.1])


def vacuum(up):
    t = T(.9)
    f = curve(t, ((0, 40), (.6, 240), (1, 260))) if up else curve(t, ((0, 260), (.2, 200), (1, 28)))
    return (buzz(t, f, 20, .8) * .2 + band(noise(t), 600, 4200) * .5) * end(t, .05, .15)


def cucumber(up):
    t = T(.4)
    return tone(t, curve(t, ((0, 300), (.3, 900), (.6, 500), (1, 1100)) if up else ((0, 700), (1, 90)))) * (1 + .5 * np.sin(TAU * 40 * t)) * end(t, .01, .08)


def deep(s, p, size, up, rate=27):
    return np.tanh(1.5 * voice(s, ((0, p), (.25, p * 1.5), (.7, p * 1.2), (1, p * .7)) if up else ((0, p * 1.7), (.3, p * 1.3), (1, p * .4)), ((0, .2), (.3, 1), (.7, .7), (1, .1)), 1.0, rate, size))


def magpie(up):                                 # a football rattle with opinions
    t = T(.8 if up else 1.2)
    n = (np.sin(TAU * 15 * t) > -.1)
    return (band(noise(t), 1200, 4600) * .8 + buzz(t, curve(t, ((0, 720), (.5, 860), (1, 700 if up else 200))), 9) * .3) * n * end(t, .01, .2)


FOE = {
    "mouse": mouse, "postman": postman, "hound": hound, "vacuum": vacuum, "cucumber": cucumber,
    "groomer": lambda up: deep(.8 if up else 1.0, 105, 1.9, up), "pigeon": lambda up: voice(.7, ((0, 330), (.3, 420), (.5, 350), (.75, 440), (1, 320)) if up else ((0, 900), (1, 260)), ((0, .05), (.3, .3), (.5, .05), (.75, .3), (1, 0)) if up else ((0, 1), (1, .2)), .45, 26, 1.1),
    "vet": lambda up: deep(1.1 if up else 1.5, 130, 1.5, up, 33), "magpie": magpie, "cerberus": lambda up: deep(1.3 if up else 2.0, 62, 2.4, up, 21),
}
FOES = ("mouse", "hound", "postman", "vacuum", "pigeon", "cucumber", "groomer", "vet", "magpie", "cerberus")


def every():
    """(id, samples) of them all: 201 on for EV_, 301 on for the menus."""
    ev = [claw, nail, blunder, hairball, laser, tails, none, boom, hit, crunch, rattle, lambda: notes((330, 494, 659, 988), .07, 7, 1), lambda: notes((784, 988, 1318), .09, 8),
          lambda: notes((523, 659, 784, 1047, 1318), .08, 6), nip, hurt, die, jump, land, door, locked, lift, lambda: notes((587, 740, 880, 1109, 1480), .11, 5), meow, letter, fire, goo, suck, fuse, climb, flap,
          lambda: notes((220, 208, 220, 330), .13, 5, 1)]
    ev += [lambda f=f: FOE[f](True) for f in FOES] + [lambda f=f: FOE[f](False) for f in FOES] + [goo]
    ui = [lambda: notes((660,), .02, 40, 1), lambda: notes((523, 784), .06, 16, 1), lambda: notes((523, 392), .06, 16, 1)]
    quiet = {"laser": .3, "jump": .3, "climb": .4, "land": .45, "none": .5, "rattle": .5, "claw": .6, "hit": .6, "suck": .5}
    out = []
    for base, fs in ((201, ev), (301, ui)):
        for i, f in enumerate(fs):
            a = f()
            a = a - a.mean()
            out.append((base + i, a / np.abs(a).max() * quiet.get(f.__name__, .9 if base == 201 else .35)))
    return out


def snds():
    return [(i, (lambda t, a=a: float(a[min(int(round(t * RATE)), len(a) - 1)])), len(a) / RATE) for i, a in every()]


if __name__ == "__main__":
    import wave
    al = every()
    x = np.concatenate([np.concatenate([a, np.zeros(4000)]) for _, a in al])
    with wave.open(sys.argv[1], "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE), w.writeframes((x * 32000).astype("<i2").tobytes())
    print(len(al), "noises,", round(len(x) / RATE, 1), "s")
