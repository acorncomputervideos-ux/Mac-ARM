#!/usr/bin/env python3
"""Ninefold Radio's talking: what was said (a folder of .wav, one for each line of
script.txt, by its name) made into audio/voice.bin, and script.gen.h, which says
what is where (original; docs/RADIO.md).

    python3 apps/radio/build.py FOLDER
"""
import os
import re
import struct
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import sounds  # noqa: E402

RATE = 22050
WHO = ("ros", "ger", "ter", "cor", "edw", "sil", "mor", "hug")


def script():
    for s in open(os.path.join(HERE, "script.txt")):
        if s.strip() and s[0] != "#":
            p = s.rstrip("\n").split("|")
            yield p[0], p[1], p[3] if len(p) > 3 else p[2]


def heard(path):                                # quiet at both ends cut off, and all of them as loud as each other
    f = "highpass=f=70,acompressor=threshold=-20dB:ratio=2.5:attack=8:release=120"
    a = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-af", f, "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"], capture_output=True, check=True).stdout, np.float32).copy()
    return level(a)


def level(a, to=-17.5):
    e = np.abs(a)
    on = np.where(e > e.max() * .03)[0]
    a = a[max(on[0] - 300, 0):on[-1] + 1800].copy()
    w = np.array([np.sqrt((x ** 2).mean()) for x in np.array_split(a, max(1, len(a) // 400))])
    a *= 10 ** (to / 20) / np.sqrt((w[w > w.max() * .15] ** 2).mean())
    a = np.where(np.abs(a) > .6, np.sign(a) * (.6 + .35 * np.tanh((np.abs(a) - .6) / .35)), a)
    a[:60] *= np.linspace(0, 1, 60)
    a[-700:] *= np.linspace(1, 0, 700)
    return a


def meow(k):                                    # Edwin, at some length
    sounds._noise_state[0] = 12345 + k
    out = []
    for speed, rest in ((1, .25), (1.25, .12), (1.12, .3), (.82, .1)) if k == 0 else ((.8, .5), (1.3, .08), (1.4, .1)) if k == 1 else ((1.1, .1), (1, .1), (.95, .1), (.72, .2), (1.5, .1)):
        n = int(.78 / speed * RATE)
        out += [np.array([sounds.ui_meow(i / RATE * speed) for i in range(n)], np.float32), np.zeros(int(rest * RATE), np.float32)]
    return level(np.concatenate(out), -19)


def mutter(k):                                  # and on Edwin FM: shorter, and to the point
    sounds._noise_state[0] = 777 + k
    s, n = sounds, lambda f, lng, speed=1: np.array([f(i / RATE * speed) for i in range(int(lng / speed * RATE))], np.float32)
    gap = lambda t: np.zeros(int(t * RATE), np.float32)
    meow, yowl, mip, prrp, grumble = (s.ui_meow, .78), (s.ui_yowl, 1.15), (s.ui_mip, .2), (s.ui_prrp, .42), (s.ui_grumble, .95)
    say = (((meow, 1, .1),), ((mip, 1, .12), (meow, .9, .1)), ((prrp, 1, .1), (meow, 1.15, .1)), ((yowl, .9, .1),), ((mip, 1, .1), (mip, 1.1, .1), (mip, 1.2, .1)), ((grumble, 1, .2), (meow, .8, .1)),
           ((meow, 1.2, .12), (meow, .7, .1)), ((prrp, .9, .1), (prrp, 1.1, .1)))[k]
    return level(np.concatenate([x for (f, lng), sp, rest in say for x in (n(f, lng, sp), gap(rest))]), -19)


def munch(k):                                   # he has been given something
    rs, out = np.random.RandomState(k), []
    for i in range(9):
        m = int(RATE * rs.uniform(.09, .15))
        out += [np.convolve(rs.randn(m), np.ones(4) / 4, "same") * np.exp(-np.arange(m) / m * 4) * rs.uniform(.6, 1), np.zeros(int(RATE * rs.uniform(.08, .16)))]
    t = np.arange(int(2.6 * RATE)) / RATE        # and he purrs
    hum = sum(np.sin(2 * np.pi * 26 * h * t) / h ** .7 for h in range(2, 16)) * (.6 + .4 * np.sin(2 * np.pi * 1.1 * t)) * np.minimum(1, np.minimum(t / .3, (2.6 - t) / .5))
    return level(np.concatenate(out + [hum * .2]).astype(np.float32), -20)


def mp3(a):
    return subprocess.run(["ffmpeg", "-v", "error", "-f", "f32le", "-ar", str(RATE), "-ac", "1", "-i", "-", "-map_metadata", "-1", "-fflags", "+bitexact", "-c:a", "libmp3lame", "-b:a", "40k", "-id3v2_version", "0",
                           "-write_id3v1", "0", "-f", "mp3", "-"], input=a.astype("<f4").tobytes(), capture_output=True, check=True).stdout


def quoted(s):
    return '"%s"' % s.encode("mac_roman").decode("latin-1").translate({i: "\\%03o" % i for i in range(128, 256)}).replace('"', '\\"')


def main():
    pack, lines, names, secs = b"", [], [], 0
    parts = [(n, w, t, lambda n=n: heard(os.path.join(sys.argv[1], n.replace(" ", "_") + ".wav"))) for n, w, t in script()]
    parts += [("meow%d" % (k + 1), "edw", t, lambda k=k: meow(k)) for k, t in enumerate(("Miaow. Miaow! Mrrp. Miaaaow.", "Miaaaow... Mip! Mip!", "Miaow, miaow, miaow. MIAAAAOW. Mip."))]
    parts += [("mew%d" % (k + 1), "edw", "Miaow.", lambda k=k: mutter(k)) for k in range(8)] + [("munch", "edw", "Om nom nom nom. Prrrrrr.", lambda: munch(3))]
    for n, w, t, f in parts:
        a = f()
        d = mp3(a)
        lines.append("    { %d, %d, %d, %d, %s }," % (len(pack), len(d), len(a) * 1000 // RATE, WHO.index(w), quoted(t)))
        names.append("C_" + re.sub("[^A-Za-z0-9]", "_", n))
        pack += d
        secs += len(a) / RATE
    open(os.path.join(HERE, "audio", "voice.bin"), "wb").write(pack)
    with open(os.path.join(HERE, "script.gen.h"), "w") as f:
        f.write("/* made by build.py out of script.txt */\nenum { %s, CLIPS };\n" % ", ".join(names))
        f.write("static const struct { int32_t at, len, ms; int8_t who; const char *words; } clips[CLIPS] = {\n%s\n};\n" % "\n".join(lines))
    print("%d clips, %.1f minutes, %d KB" % (len(lines), secs / 60, len(pack) >> 10))


if __name__ == "__main__":
    main()
