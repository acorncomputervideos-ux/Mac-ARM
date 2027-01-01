"""Everything to be seen in The Sunday Run, made into one file (original):
count, where each picture is; then each: width, height, colours, smaller
copies, units across, dots below the ground; its colours; its dots, and those
of the smaller copies. Colour 0 is nothing. gfx.h reads it."""
import hashlib
import inspect
import math
import os
import struct
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "common")]
import cars  # noqa: E402
import eightbit  # noqa: E402
import land  # noqa: E402

PER_M = 340                                     # units to a metre beside the road; cars are a little large, as in films
FONTS = os.path.join(HERE, "..", "..", "third_party", "fonts")
cars.rival = lambda p, lean=0: cars.roadster(p, lean, False)
ANGLES = [0, .07, .15, .24, .34, .46]


def few(im, a, n):                              # to n colours, by its own
    px = (np.clip(im[a], 0, 1) * 255 + .5).astype(np.uint8)
    if not len(px):
        return np.zeros((1, 3)), np.zeros(a.shape, np.uint8)
    strip = Image.fromarray(px.reshape(1, -1, 3))
    q = strip.quantize(n, Image.MEDIANCUT, kmeans=2, dither=0)
    pal = np.array(q.getpalette()[:n * 3], float).reshape(-1, 3)[:n]
    ix = np.zeros(a.shape, np.uint8)
    ix[a] = np.asarray(q).ravel() + 1
    return pal, ix


def near(im, pal):
    d = ((im.reshape(-1, 1, 3) * 255 - pal[None]) ** 2).sum(2)
    return d.argmin(1).reshape(im.shape[:2]).astype(np.uint8) + 1


def packed(im, a, wide=0, n=40, mips=True, foot=0, need=.42, flat=False):
    pal, ix = few(im, a, n)
    h, w = a.shape
    out = [ix.tobytes()]
    cim, ca = im * a[..., None], a.astype(np.float32)
    while mips and (w > 8 and h > 2 if not flat else w > 8):
        W, H = (w + 1) // 2, (h + 1) // 2
        p = np.pad(cim, ((0, H * 2 - h), (0, W * 2 - w), (0, 0)))
        q = np.pad(ca, ((0, H * 2 - h), (0, W * 2 - w)))
        cim = p.reshape(H, 2, W, 2, 3).mean((1, 3))
        ca = q.reshape(H, 2, W, 2).mean((1, 3))
        w, h = W, H
        v = near(cim / np.maximum(ca, .01)[..., None], pal)
        v[ca < need] = 0
        out.append(v.tobytes())
        if flat and w == 8:
            break
    c = [0] + [int(r + .5) << 16 | int(g + .5) << 8 | int(b + .5) for r, g, b in pal]
    return struct.pack(">6H", a.shape[1], a.shape[0], len(c), len(out), min(wide, 65535), foot) + b"".join(struct.pack(">I", v) for v in c) + b"".join(out)


def noise(n, cells, seed):                      # soft, and the same on both sides
    g = np.random.default_rng(seed).uniform(-1, 1, (cells, cells))
    t = np.arange(n) * cells / n
    i, f = t.astype(int), t % 1
    f = f * f * (3 - 2 * f)
    j = (i + 1) % cells
    a = g[i][:, i] * (1 - f)[None] + g[i][:, j] * f[None]
    b = g[j][:, i] * (1 - f)[None] + g[j][:, j] * f[None]
    return a * (1 - f)[:, None] + b * f[:, None]


def ground(tones, seed, rough=.4, dots=()):
    n = 128
    rng = np.random.default_rng(seed)
    v = noise(n, 4, seed) * .5 + noise(n, 16, seed + 1) * .5 + rng.uniform(-1, 1, (n, n)) * rough
    k = np.clip(((v * .5 + .5) * len(tones)).astype(int), 0, len(tones) - 1)
    pal = np.array([[c >> 16 & 255, c >> 8 & 255, c & 255] for c in tones], np.float32) / 255
    im = pal[k]
    for c, many in dots:
        for _ in range(many):
            x, y = rng.integers(0, n, 2)
            im[y, x] = im[(y + 1) % n, x] = (c >> 16 & 255, c >> 8 & 255, c & 255) / np.float32(255)
    return im


def tarmac():
    n = 128
    rng = np.random.default_rng(5)
    v = .36 + noise(n, 8, 5) * .018 + rng.uniform(-1, 1, (n, n)) * .022
    u = np.abs((np.arange(n) + .5) / n * 2 - 1) * 9 / 8     # 1 is the edge of the road
    for c in (.12, .52):                        # where the wheels go
        v = v - .020 * np.exp(-((u - c) / .07) ** 2)[None]
    im = np.stack([v * .98, v * 1.0, v * 1.10], -1)
    im[:, u > 1.0] = (np.array((.50, .44, .36)) * (1 + rng.uniform(-.12, .12, (n, n, 1))))[:, u > 1.0]
    line = (u > .945) & (u < .985)
    im[:, line] = .93
    lane = np.abs(u - .335) < .012
    im[:n // 2, lane] = .90
    return im


LOGO = 2                                        # points to a dot


def logo():                                     # painted on the side of a garage, about 1984
    import wordmark
    Z, W, H = wordmark.Z, 300, 104
    layer = [np.zeros((H * Z, W * Z), bool) for _ in range(2)]
    for text, high, wide, fat, x, y in (("SUNDAY", 34, 1.12, 1.6, 20, 12), ("RUN", 34, 1.12, 1.6, 120, 52)):
        m = wordmark.mask(text, "slant", high, wide, fat, 1.5, .06)
        layer[0][y * Z:y * Z + m.shape[0], x * Z:x * Z + m.shape[1]] |= m[:H * Z - y * Z, :W * Z - x * Z]
    thin = np.zeros((H * Z, W * Z), bool)
    for k in range(3):                          # the speed it is going
        for x in range((8 + 14 * k) * Z, 112 * Z):
            y = (58 + 11 * k) * Z
            thin[y:y + (6 - k) * Z, x] = True
    body = layer[0] | thin
    edge = wordmark.grow(body, 2.2 * Z)
    shadow = np.zeros_like(edge)
    for d in range(0, 5 * Z, 2):
        shadow |= np.roll(np.roll(edge, d, 0), d, 1)
    im = np.zeros((H * Z, W * Z, 3), np.float32)
    im[:] = (.10, .05, .22)
    im[edge] = (1.0, .97, .88)
    bands = ((0, (.24, .12, .52)), (.30, (.80, .18, .48)), (.56, (1.0, .46, .22)), (.80, (1.0, .80, .28)), (1.01, 0))
    for top in (12, 52):
        for (a, c), (b, _) in zip(bands, bands[1:]):
            y0, y1 = int((top + 37 * a) * Z), int((top + 37 * b) * Z)
            r = np.zeros_like(body)
            r[y0:y1] = True
            im[body & r] = c
    D = Z // LOGO
    a = (edge | shadow).reshape(H * LOGO, D, W * LOGO, D).mean((1, 3))
    c = (im * (edge | shadow)[..., None]).reshape(H * LOGO, D, W * LOGO, D, 3).mean((1, 3)) / np.maximum(a, .01)[..., None]
    return np.concatenate(((a > .5)[..., None], c), 2)


def lettering():                                # drawn at the size of the screen, not of the picture: letters.h
    sign = [[c == "#" for c in r] for r in ("..####..", ".#....#.", "#..##..#", "#.#....#", "#.#....#", "#..##..#", ".#....#.", "..####..")]
    body = b"".join((m.astype(np.uint8) * 255).tobytes() for g in eightbit.neat([sign]) for m in g)
    im = np.clip(np.rint(logo() * 255), 0, 255).astype(np.uint8)
    return struct.pack(">HH", im.shape[1], im.shape[0]) + body + im.tobytes()


def one(job):                                   # a picture already made is not made again
    kind, *a = job
    same = repr(job) + open(cars.__file__).read() + inspect.getsource(packed) + inspect.getsource(few) + inspect.getsource(drawn)
    if kind == "solid":
        f = land.SOLID[a[0]]
        same += repr(f[1:]) + open(land.__file__).read().split("# ---- leaves ----")[0]
    if kind == "leaf":
        same += open(land.__file__).read().split("# ---- leaves ----")[1].split("# ---- far away")[0]
    if kind == "flat":
        same += open(land.__file__).read().split("# ---- by the road, drawn flat ----")[1]
    path = os.path.join(job_dir(), hashlib.sha1(same.encode()).hexdigest() + ".pic")
    if os.path.exists(path):
        return open(path, "rb").read()
    b = drawn(kind, a)
    open(path + ".%d" % os.getpid(), "wb").write(b)
    os.replace(path + ".%d" % os.getpid(), path)
    return b


def job_dir():
    d = os.path.join(HERE, "..", "..", "build", "sundayrun", "kept")
    os.makedirs(d, exist_ok=True)
    return d


def drawn(kind, a):
    if kind == "car":
        solid, paint, paint2, w, h, yaw, lean, metres, lit = a
        im, m = cars.photo(getattr(cars, solid), paint, paint2, w, h, yaw, lean, metres, lit=lit)
        foot = h - 1 - int(np.nonzero(m.any(1))[0].max()) if m.any() else 0
        return packed(im, m, int(metres * 400), 56, foot=foot)
    if kind == "solid":
        im, m = land.solid(a[0])
        low = h_low(m)
        return packed(im[:low], m[:low], int(land.SOLID[a[0]][1] * PER_M), 44)
    if kind == "leaf":
        f, wide = land.LEAVES[a[0]]
        im, m = f()
        return packed(im, m, int(wide * PER_M), 24)
    if kind == "flat":
        im, m = land.flat(a[0])
        return packed(im, m, int(land.FLAT[a[0]][3] * PER_M), 24)
    raise KeyError(kind)


def h_low(m):
    return int(np.nonzero(m.any(1))[0].max()) + 1


def everything():
    names, jobs, pics = [], [], {}
    G = [0x2f6b2c, 0x3b7c30, 0x468c34, 0x559a3a, 0x66a842]
    tex = [ground(G, 11, .35, ((0xf2e27a, 26), (0xe8eef2, 14))), ground([0xcdb27a, 0xd8bf88, 0xe2cc98, 0xecdaab], 12, .5), ground(G, 13), ground([0x3a3850, 0x454260, 0x504c6c, 0x3f3c58], 14, .3),
           ground([0x5a4636, 0x6c523c, 0x7a5a5e, 0x8a5c78, 0x6a6a3a, 0x7c7a42], 15, .45), ground([0xc8d4ea, 0xdae4f4, 0xe8eef8, 0xf6f9ff], 16, .4), tarmac()]
    for i, im in enumerate(tex):
        names.append("TEX%d" % i)
        pics[names[-1]] = packed(im, np.ones((128, 128), bool), 0, 31, flat=True)
    red = (.80, .05, .06)
    for i, y in enumerate(ANGLES):              # the Sunday car turns to the right; the left is not its mirror: there are two of them in it
        for s in ((1,) if not i else (1, -1)):
            for b in (0, 1):
                jobs.append(("YOU%s%d%s" % ("" if s > 0 else "L", i, "B" if b else ""), ("car", "roadster", red, None, 190, 96, y * s, .5 * s * min(i, 2), 3.5, bool(b))))
    for n, s, p, q, m in (("BLUE", "saloon", (.16, .42, .60), (.92, .9, .82), 3.3), ("GREEN", "saloon", (.16, .42, .26), None, 3.3), ("VAN", "van", (.88, .52, .16), (.95, .92, .84), 3.6), ("WARDEN", "warden", (.74, .78, .86), None, 3.3), ("RIVAL", "rival", (.96, .74, .08), None, 3.3)):
        for i, y in enumerate((0, .16, .34)):
            jobs.append(("%s%d" % (n, i), ("car", s, p, q, 120, 88 if s == "van" else 72, y, 0, m, False)))
    jobs += [(n, ("solid", n)) for n in land.SOLID] + [(n, ("leaf", n)) for n in land.LEAVES] + [(n, ("flat", n)) for n in land.FLAT]
    with ProcessPoolExecutor(3) as ex:
        for (n, _), b in zip(jobs, ex.map(one, [j for _, j in jobs])):
            pics[n] = b
            names.append(n)
    for n, (im, a), c in (("HILLS", land.hills(), 8), ("HILLS2", land.hills(tones=(0x4f7a52, 0x6a9058, 0x3c6350, 0x8aa864), seed=6, h=40, peaks=((120, 200, 12), (620, 180, 10))), 8), ("CLOUDS", land.clouds(), 8), ("SKYLINE", land.city(), 24), ("BRIDGE", land.bridge(), 16)):
        names.append(n)
        pics[n] = packed(im, a, 0, c, False)
    return names, pics


def make(where):
    os.makedirs(where, exist_ok=True)
    names, pics = everything()
    at, body, idx = 4 + 4 * len(names), [], []
    for n in names:
        b = pics[n] + b"\0" * (-len(pics[n]) % 4)
        idx.append(at)
        body.append(b)
        at += len(b)
    blob = struct.pack(">I", len(names)) + struct.pack(">%dI" % len(names), *idx) + b"".join(body)
    open(os.path.join(where, "art.bin"), "wb").write(blob)
    open(os.path.join(where, "letters.bin"), "wb").write(lettering())
    h = "/* Made by apps/sundayrun/art.py: do not edit. */\nenum {\n" + "".join("    P_%s = %d,\n" % k for k in [(n, i) for i, n in enumerate(names)]) + "    P_COUNT = %d\n};\n" % len(names)
    p = os.path.join(HERE, "art.gen.h")
    if not os.path.exists(p) or open(p).read() != h:
        open(p, "w").write(h)
    print("sundayrun: %d pictures, %d KB (%d packed)" % (len(names), len(blob) >> 10, len(zlib.compress(blob, 6)) >> 10))


if __name__ == "__main__":
    make(sys.argv[1])
