"""The Games Room's resources (original); tools/mkapp.py runs it."""
import glob
import math
import os
import re
import struct
import sys

from PIL import Image, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfGR"
NAME = "Games Room"
FONTS = os.path.join(HERE, "..", "..", "third_party", "fonts")
SIZES = [("bold", 46), ("bold", 28), ("plain", 22), ("plain", 18), ("bold", 34), ("bold", 21), ("plain", 17), ("plain", 14)]


def letters(style, size):       # 32 to 126, ... and (c): see gamesroom.c
    f = ImageFont.truetype(os.path.join(FONTS, "ninefold-outline-grotesque-%s.ttf" % style), size)
    up, down = f.getmetrics()
    head, body = [], b""
    for ch in [chr(c) for c in range(32, 127)] + ["\u2026", "\u00a9"]:
        x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
        w, h = max(x1 - x0, 0), max(y1 - y0, 0)
        m = f.getmask(ch, mode="L", anchor="ls") if w and h else None
        if m is not None:
            w, h = m.size
            head.append(struct.pack("<BBbbHHI", w, h, x0, y0, round(f.getlength(ch) * 64), 0, len(body)))
            body += bytes(m)
        else:
            head.append(struct.pack("<BBbbHHI", 0, 0, 0, 0, round(f.getlength(ch) * 64), 0, 0))
    return struct.pack("<HH", up, up + down) + b"".join(head) + body


def note(f, d, loud=.34):
    return lambda t: loud * min(1, t / .003) * math.exp(-t / d) * (math.sin(2 * math.pi * f * t) + .3 * math.exp(-t * 30) * math.sin(4 * math.pi * f * t))


def slip(t):                    # one cover on: a soft tick
    return .2 * _env(t, .002, .012) * _noise() + .22 * _env(t, .002, .03) * math.sin(2 * math.pi * 620 * t)


def into(t):                    # a game is chosen
    return sum(note(f, .22, .2)(t - s) for s, f in ((0, 523.25), (.07, 659.25), (.14, 783.99), (.21, 1046.5)) if t >= s) * min(1, max(0, .9 - t) / .2)


def back(t):
    return sum(note(f, .12, .2)(t - s) for s, f in ((0, 659.25), (.06, 493.88)) if t >= s)


def resources(rf, r):
    src = open(os.path.join(HERE, "..", "common", "trophies.h")).read()
    names = re.findall(r'\] = \{ "([^"]+)"', src)
    for i, n in enumerate(names):
        p = os.path.join(HERE, "covers", re.sub(r"[^a-z0-9]+", "-", n.lower()).strip("-") + ".jpg")
        if Image.open(p).size != (576, 360):
            sys.exit("gamesroom: %s is not 576 x 360" % p)
        rf.add(b"GRcv", 128 + i, open(p, "rb").read())
    for i, (style, size) in enumerate(SIZES):
        rf.add(b"GRfn", 128 + i, letters(style, size))
    appres.standard(rf, r, NAME, CREATOR, "1.0",
                    "All your games on one big shelf, for a television and a controller, with every trophy and best score.",
                    [("File", ["Play/P", "Trophies/T", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "(Cut/X", "(Copy/C", "(Paste/V"])],
                    icons.gamesroom_app(), (640, 400), 49152, [(200, slip, .08), (201, into, .9), (202, back, .4)], grow=False)
