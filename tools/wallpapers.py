#!/usr/bin/env python3
"""Draws Ninefold's desktop pictures (0.91), all from code: mountains, dunes,
coasts and seas from a small terrain renderer, a wood from drawn trees, and
folds of silk, glass and metal; and those of the dressed themes (1.2). No photographs or anyone else's artwork.

    python3 tools/wallpapers.py OUTDIR [--size 1024x768] [--only "Name,Name"]

Needs numpy and Pillow. Deterministic. Each is drawn at twice the size and
scaled down. ("Flower Power" is tools/flowerpower.py.)
"""
import argparse, math, os
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

F = np.float32
W = H = 0                               # the drawing's size (twice the picture's)


# ---- colour: worked out in linear light ------------------------------------
def rgb(s):
    c = np.array([int(s[i:i + 2], 16) for i in (0, 2, 4)], F) / 255
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(F)


def mix(a, b, t):
    t = np.asarray(t, F)
    return a + (b - a) * (t[..., None] if t.ndim else t)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ramp(stops, t):
    """Colours along t: [(t, 'rrggbb'), ...], eased between."""
    t = np.asarray(t, F)
    ts = np.array([s[0] for s in stops], F)
    cs = np.array([rgb(s[1]) for s in stops], F)
    return np.stack([np.interp(t, ts, cs[:, k]) for k in range(3)], -1).astype(F)


def blur(a, r):
    """A Gaussian blur of a 2-D array, by three box blurs."""
    n = max(1, int(round(r * 1.0)))
    for _ in range(3):
        for ax in (0, 1):
            p = np.concatenate([np.repeat(a.take([0], ax), n + 1, ax), a, np.repeat(a.take([-1], ax), n, ax)], ax)
            c = np.cumsum(p, ax, dtype=np.float64)
            m = a.shape[ax]
            a = ((c.take(range(2 * n + 1, 2 * n + 1 + m), ax) - c.take(range(0, m), ax)) / (2 * n + 1)).astype(F)
    return a


def finish(img, path, grain=0.006, glow=0.0, quality=90):
    """Tone, a little glow round the lights, a whisper of grain, and saved."""
    if glow:
        for k in range(3):
            b = blur(np.maximum(img[::4, ::4, k] - 0.55, 0), W / 160)
            b = np.repeat(np.repeat(b, 4, 0), 4, 1)[:H, :W]
            img[..., k] += glow * b
    x = np.clip(img, 0, None)
    x = np.where(x > 0.8, 0.8 + 0.2 * (1 - np.exp(-(x - 0.8) / 0.2)), x)       # the lights roll off
    s = np.where(x <= 0.0031308, x * 12.92, 1.055 * np.maximum(x, 1e-6) ** (1 / 2.4) - 0.055)
    h, w = H // 2, W // 2
    s = s[:h * 2, :w * 2].reshape(h, 2, w, 2, 3).mean((1, 3))
    s = s + np.random.default_rng(9).normal(0, grain, (h, w, 1))
    Image.fromarray((np.clip(s, 0, 1) * 255 + 0.5).astype(np.uint8)).save(path, "JPEG", quality=quality, optimize=True, progressive=True)


# ---- noise -------------------------------------------------------------------
def lattice(i, j, seed):
    n = (i.astype(np.int64) * 374761393 + j.astype(np.int64) * 668265263 + seed * 1442695041) & 0xffffffff
    n = ((n ^ (n >> 13)) * 1274126177) & 0xffffffff
    return ((n ^ (n >> 16)) & 0xffffff).astype(F) / F(0xffffff)


def noised(x, y, seed=0):
    """Smooth noise from 0 to 1, and its slopes."""
    i, j = np.floor(x), np.floor(y)
    fx, fy = (x - i).astype(F), (y - j).astype(F)
    ux, uy = fx ** 3 * (fx * (fx * 6 - 15) + 10), fy ** 3 * (fy * (fy * 6 - 15) + 10)
    dx, dy = 30 * fx * fx * (fx * (fx - 2) + 1), 30 * fy * fy * (fy * (fy - 2) + 1)
    a, b, c, d = lattice(i, j, seed), lattice(i + 1, j, seed), lattice(i, j + 1, seed), lattice(i + 1, j + 1, seed)
    k1, k2, k3 = b - a, c - a, a - b - c + d
    return a + k1 * ux + k2 * uy + k3 * ux * uy, dx * (k1 + k3 * uy), dy * (k2 + k3 * ux)


def fbm(x, y, octaves=6, seed=0, gain=0.5):
    x, y = np.broadcast_arrays(np.asarray(x, np.float64), np.asarray(y, np.float64))
    s, a, tot = np.zeros(x.shape, F), 1.0, 0.0
    for o in range(octaves):
        s += a * noised(x, y, seed + o)[0]
        tot += a
        a *= gain
        x, y = 1.6 * x + 1.2 * y + 7.3, -1.2 * x + 1.6 * y + 3.1
    return s / F(tot)


def mountains(x, y, octaves, seed):
    """Noise that is rougher where it is flat and smoother on slopes, as
    water leaves mountains: ridges and gullies."""
    s, a, gx, gy = np.zeros(x.shape, F), 1.0, np.zeros(x.shape, F), np.zeros(x.shape, F)
    for o in range(octaves):
        n, dx, dy = noised(x, y, seed + o)
        gx += dx
        gy += dy
        s += F(a) * n / (1 + gx * gx + gy * gy)
        a *= 0.5
        x, y = 1.6 * x - 1.2 * y, 1.2 * x + 1.6 * y
    return s


def grid():
    y, x = np.mgrid[0:H, 0:W].astype(F)
    return x / W, y / H


# ---- the terrain renderer --------------------------------------------------------
class Land:
    """height(x, z, octaves) seen from (0, eye, 0), looking along z."""

    def __init__(self, height, eye, horizon, zoom, near, far, steps=1500):
        self.height, self.eye = height, eye
        self.hor, self.f = horizon * H, zoom * W
        u = (np.arange(W, dtype=F) - W / 2) / self.f
        ds = near * (far / near) ** (np.arange(steps) / (steps - 1.0))
        env = np.empty((steps, W), F)
        for a in range(0, steps, 100):
            d = ds[a:a + 100, None]
            env[a:a + 100] = self.hor - (height(u * d, np.repeat(d, W, 1), 9) - eye) / d * self.f
        low = np.minimum.accumulate(env, 0)
        dist = np.full((H, W), np.inf, F)
        rows = np.arange(H)
        for c in range(W):
            k = np.searchsorted(-low[:, c], -rows.astype(F))    # the first step that reaches this row
            ok = k < steps
            q = k[ok]
            p = np.maximum(q - 1, 0)
            t = (env[p, c] - rows[ok]) / np.maximum(env[p, c] - env[q, c], 1e-6)
            dist[ok, c] = ds[p] + (ds[q] - ds[p]) * np.clip(t, 0, 1)
        self.d, self.hit = dist, np.isfinite(dist)
        self.u = np.broadcast_to(u, (H, W))[self.hit]
        self.z = self.d[self.hit]
        self.x = self.u * self.z
        self.y = height(self.x, self.z, 9)

    def slopes(self, octaves=12, soft=1.0):
        e = np.maximum(self.z / self.f * soft, 1e-5)
        h0 = self.height(self.x, self.z, octaves)
        hx, hz = (self.height(self.x + e, self.z, octaves) - h0) / e, (self.height(self.x, self.z + e, octaves) - h0) / e
        n = np.stack([-hx, np.ones_like(hx), -hz], -1)
        return n / np.linalg.norm(n, axis=-1, keepdims=True)

    def shade(self, sun, reach, steps=40, soft=0.03):
        """How much of the sun each place sees (0 to 1)."""
        lit = np.ones_like(self.z)
        flat = math.hypot(sun[0], sun[2])
        for i in range(1, steps + 1):
            s = reach * (i / steps) ** 2
            gap = self.y + s * sun[1] - self.height(self.x + s * sun[0], self.z + s * sun[2], 6)
            lit = np.minimum(lit, 0.5 + gap / (soft * s * max(flat, 0.2) + 1e-4))
        return np.clip(lit, 0, 1)


def toward(az, el):
    """A direction: az degrees to the right of straight ahead, el up."""
    a, e = math.radians(az), math.radians(el)
    return np.array([math.sin(a) * math.cos(e), math.sin(e), math.cos(a) * math.cos(e)], F)


def clouds(horizon, scale, cover, seed, stretch=3.0, octaves=7):
    """Cloud over the sky, flattened towards the horizon as a real layer is."""
    X, Y = grid()
    up = np.maximum(horizon - Y, 0.0) + 0.05
    x, z = (X - 0.5) / up * scale, 1 / up * scale * 0.55
    w = fbm(x * 0.6, z * 0.6, 3, seed + 50)
    n = fbm(x / stretch + w * 1.6, z + w * 1.2, octaves, seed, 0.55)
    return step(cover, cover + 0.22, n) * step(0.0, 0.10, horizon - Y), n


def sea(img, sky, horizon, eye, zoom, sun_uv, sunlight, deep, rough=0.05, seed=5, glitter=60.0, where=None):
    """Water below the horizon: the sky upside down, broken up by waves."""
    X, Y = grid()
    m = Y > horizon
    if where is not None:
        m &= where
    yy, xx = (Y[m] - horizon) * H, (X[m] - 0.5) * W
    z = eye * zoom * W / np.maximum(yy, 0.7)
    x = xx / (zoom * W) * z
    fade = 1 / (1 + (z / (eye * 60)) ** 1.2)            # far waves are smaller than a dot
    a = (fbm(x / eye * 5.5, z / eye * 4.6, 7, seed, 0.66) - 0.5) * fade
    b = (fbm(x / eye * 6.0 + 40, z / eye * 4.2, 7, seed + 20, 0.66) - 0.5) * fade
    ry = np.clip(horizon - (Y[m] - horizon) * 0.8 - np.abs(a) * rough * 5 - 0.004, 0, 1)
    rx = np.clip(X[m] + b * rough * 1.6, 0, 1)
    refl = sky[(ry * (H - 1)).astype(int), (rx * (W - 1)).astype(int)]
    look = np.clip((Y[m] - horizon) / (1 - horizon), 0, 1)
    fres = 0.20 + 0.75 * (1 - look) ** 2.5 - a * 1.1 * (0.3 + look)
    col = mix(np.broadcast_to(deep, refl.shape), refl, np.clip(fres, 0.03, 1))
    if sun_uv is not None:                              # the glittering path
        sx = (X[m] - sun_uv[0]) * W / H
        width = 0.025 + 0.13 * look
        spark = np.exp(-((sx + b * 0.5) / width) ** 2)
        s = np.clip((a + 0.07 * (1 - look) - 0.05 * look) * 5.0, 0, 1) ** 2 * (1 - 0.55 * look)
        col += (spark * s * glitter * 0.05)[:, None] * sunlight
    img[m] = col
    return m


# ---- the pictures ---------------------------------------------------------------
def mountain_mist(path):
    hz = 0.50
    X, Y = grid()
    sky = ramp([(0, "6f7fc4"), (0.35, "a9a2d8"), (0.70, "e6b9d2"), (0.92, "fbd9c6"), (1, "ffe9d2")], Y / hz)
    c, n = clouds(hz, 0.8, 0.54, 11, 4.5)
    sky = mix(sky, mix(rgb("ffd3cf"), rgb("9c93c4"), step(0.55, 0.85, n)), c * 0.65)

    def rock_at(x, z, o):
        big = mountains(x * 0.36 + 8.2, z * 0.36 + 2.6, o, 33) * 1.9
        return big * (0.55 + 0.45 * step(2.5, 9, z)) - 0.45 + 0.012 * z
    gz, gx = np.mgrid[2:16:90j, -6:6:90j]
    level = float(np.percentile(rock_at(gx, gz, 5), 62))    # the sea of cloud the peaks stand out of

    def cloud(x, z, o=6):
        return level + 0.34 * (fbm(x * 0.55, z * 0.40, min(o, 7), 8) - 0.5) + 0.05 * (fbm(x * 2.6, z * 2.0, 4, 18) - 0.5)

    def h(x, z, o):
        return np.maximum(rock_at(x, z, o), cloud(x, z, o))
    land = Land(h, level + 0.75, hz, 0.95, 0.8, 40)
    sun = toward(-62, 17)
    nm = land.slopes()
    lit = land.shade(sun, 6) * np.clip(nm @ sun, 0, 1)
    ry, nn = land.y, fbm(land.x * 5, land.z * 5, 5, 3)
    rock = mix(rgb("4a4a66"), rgb("7d7488"), nn)
    wood = mix(rgb("1b2f3c"), rgb("33505a"), nn)
    snow = step(0.62, 0.80, nm[:, 1] + (nn - 0.5) * 0.25) * step(0.50, 0.80, ry + (nn - 0.5) * 0.4)
    col = mix(mix(wood, rock, step(0.25, 0.6, ry + (nn - 0.5) * 0.3)), np.broadcast_to(rgb("eef0fa"), rock.shape), snow)
    col = col * (rgb("6c7cb8") * (0.35 + 0.35 * nm[:, 1:2]) + lit[:, None] * rgb("ffd0a8") * 1.9)
    air = 1 - np.exp(-land.z / 14)
    above = rock_at(land.x, land.z, 9) - cloud(land.x, land.z)
    mist = step(0.16, 0.0, above)
    haze = ramp([(0, "8f9bd0"), (0.5, "c3b4dc"), (1, "f3cfd2")], step(3, 30, land.z))
    fluff = 0.45 + 0.55 * np.clip(nm @ toward(-62, 34), 0, 1) + 0.25 * lit
    white = mix(rgb("8f94cc"), rgb("ffe9e4"), np.clip(fluff * 1.1 - 0.15, 0, 1))
    col = mix(mix(col, white, mist), haze, air * (1 - 0.35 * mist))
    sky[land.hit] = col
    firs(sky, 0.865, "16233a", 26, 0.10, slope=-0.09)
    finish(sky, path, glow=0.3)


def coastal_dusk(path):
    hz = 0.44
    X, Y = grid()
    sun_uv = (0.64, hz - 0.035)
    r = np.hypot((X - sun_uv[0]) * W / H, (Y - sun_uv[1]) * 1.25)
    sky = ramp([(0, "3f3f86"), (0.35, "7a5fa8"), (0.68, "d58aa6"), (0.90, "ffb48a"), (1, "ffd09a")], Y / hz)
    sky += np.exp(-(r / 0.34) ** 1.3)[..., None] * rgb("ff9a50") * 0.55
    c, n = clouds(hz, 1.0, 0.47, 34, 2.6)
    rim = np.exp(-r / 0.45)
    sky = mix(sky, mix(rgb("5a4a86"), rgb("ff9f86"), np.clip(rim + 0.25 + (0.62 - n) * 1.6, 0, 1)), c * 0.85)
    disc = np.hypot((X - sun_uv[0]) * W / H, Y - sun_uv[1])
    sky += step(0.0235, 0.0215, disc)[..., None] * rgb("fff0c8") * 2.2

    def h(x, z, o):
        n1 = mountains(x * 0.42 + 9.1, z * 0.42 + 4.4, o, 61)
        coast = -0.42 * (x + 1.15 + 0.10 * z) + (fbm(z * 0.42, x * 0.25, 4, 4) - 0.5) * 2.3
        far = step(8, 12, z) * (0.95 - np.abs(x + 3.2) * 0.17)
        return np.minimum(np.maximum(coast, far), 0.34) * (0.55 + 0.9 * n1) + (n1 - 0.55) * 0.22 - 0.02
    eye = 0.62
    land = Land(h, eye, hz, 0.95, 0.75, 34)
    up = np.zeros((H, W), bool)
    up[land.hit] = land.y > 0.0
    img = sky.copy()
    sea(img, sky, hz, eye, 0.95, sun_uv, rgb("ffc080"), rgb("1b2c5c"), 0.06, 5, 70)
    sun = toward(10, 9)
    nm = land.slopes()
    lit = land.shade(sun, 4) * np.clip(nm @ sun, 0, 1)
    nn = fbm(land.x * 9, land.z * 9, 5, 3)
    grass = mix(mix(rgb("3a4a34"), rgb("6d6a3c"), nn), rgb("a86aa0"), step(0.50, 0.66, fbm(land.x * 6, land.z * 6, 5, 77)) * 0.75)
    col = mix(mix(rgb("37323f"), rgb("77666a"), nn), grass, step(0.70, 0.86, nm[:, 1]) * step(0.05, 0.12, land.y))
    col = col * (rgb("9c8cd0") * (0.55 + 0.75 * nm[:, 1:2]) + lit[:, None] * rgb("ffac70") * 3.2)
    col = mix(col, rgb("f2ece8") * rgb("d8a8c0"), step(0.022, 0.004, land.y + (nn - 0.5) * 0.02) * 0.85)       # surf
    col = mix(col, np.broadcast_to(rgb("c08aa8"), col.shape), 1 - np.exp(-land.z / 26))
    full = np.zeros((H, W, 3), F)
    full[land.hit] = col
    img[up] = full[up]
    finish(img, path, glow=0.45)


def desert_light(path):
    hz = 0.40
    X, Y = grid()
    r = np.hypot((X - 0.80) * W / H, Y - 0.26)
    sky = ramp([(0, "7fa3bf"), (0.45, "c9c3b4"), (0.8, "f3d3a4"), (1, "fbe0b4")], Y / hz)
    sky += np.exp(-(r / 0.38) ** 1.2)[..., None] * rgb("ffcf8c") * 0.55 + step(0.034, 0.030, r)[..., None] * rgb("fff4d8") * 1.5

    def h(x, z, o):
        w = (fbm(x * 0.35 + 4, z * 0.35, 3, 12) - 0.5) * 3.4
        s = 0
        for k, (f, a, tilt) in enumerate(((0.36, 0.62, 0.45), (0.83, 0.20, -0.35))):
            p = (z * 0.75 + x * tilt) * f + w * (0.7 + 0.5 * k) + k * 0.4
            t = p - np.floor(p)
            face = np.where(t < 0.74, (t / 0.74) ** 1.35, ((1 - t) / 0.26) ** 1.15)     # a long back, a steep slip face
            s = s + a * face * (0.35 + 0.9 * fbm(x * 0.22 + 9 * k, z * 0.22, 2, 40 + k))
        return s + (0.004 * np.sin((z * 1.1 + x * 0.5 + (fbm(x * 2, z * 2, 3, 70) - 0.5) * 0.5) * 95) if o > 10 else 0) - 0.1
    land = Land(h, 0.98, hz, 0.95, 0.7, 45, 1800)
    sun = toward(72, 17)
    nm = land.slopes(12, 1.0)
    fade = step(9, 2.5, land.z)[:, None]
    nm = nm * fade + land.slopes(9, 2.0) * (1 - fade)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    lit = land.shade(sun, 5, 48, 0.05) * np.clip(nm @ sun, 0, 1)
    sand = mix(rgb("c98f58"), rgb("e2b27a"), fbm(land.x * 1.4, land.z * 1.4, 5, 3))
    col = sand * (rgb("9c8fc0") * (0.22 + 0.36 * nm[:, 1:2]) + lit[:, None] * rgb("ffd9a0") * 2.5)
    col = mix(col, np.broadcast_to(rgb("f2cda0"), col.shape), (1 - np.exp(-land.z / 19)) * 0.95)
    sky[land.hit] = col
    finish(sky, path, glow=0.3)


def aurora_night(path):
    hz = 0.66
    X, Y = grid()
    sky = ramp([(0, "030716"), (0.5, "071a35"), (0.85, "0e3148"), (1, "1a4a58")], Y / hz)
    rng = np.random.default_rng(4)
    stars = np.zeros((H, W), F)
    k = 2600
    sx, sy = rng.integers(1, W - 1, k), rng.integers(1, int(H * hz), k)
    b = rng.pareto(2.2, k).clip(0, 9) * 0.22 + 0.05
    for ox, oy, v in ((0, 0, 1), (1, 0, 1), (0, 1, 1), (1, 1, 1)):
        np.maximum.at(stars, (sy + oy, sx + ox), (b * v).astype(F))
    sky += stars[..., None] * rgb("dfe8ff")
    glow = np.zeros((H, W, 3), F)
    cols = np.arange(W) / W
    for i, (y0, amp, tall, seed, power) in enumerate(((0.50, 0.17, 0.44, 5, 1.0), (0.40, 0.20, 0.34, 15, 0.7), (0.56, 0.08, 0.26, 27, 0.55))):
        foot = y0 + (fbm(cols * 2.1 + i, 0 * cols, 3, seed) - 0.5) * 2 * amp + 0.035 * np.sin(cols * 9 + i * 2)
        rays = 0.30 + 1.0 * fbm(cols * 46, 0 * cols, 4, seed + 1, 0.6) ** 1.5 * 1.5
        bright = step(0.30, 0.66, fbm(cols * 2.6 + 3, 0 * cols, 3, seed + 2)) + 0.12
        up = foot[None, :] - Y                          # how far above the curtain's foot
        t = up / (tall * (0.55 + 0.7 * fbm(cols * 12, 0 * cols, 3, seed + 3))[None, :])
        body = np.where(up > 0, np.exp(-np.maximum(t, 0) * 3.4) * step(0, 0.035, up), 0) * (rays * bright)[None, :]
        body = body + np.exp(-np.abs(up) / 0.10) * bright[None, :] * 0.10
        tint = ramp([(0, "5cffb0"), (0.30, "2fe39a"), (0.6, "2f9fb8"), (1.0, "8a4fd0")], np.clip(t, 0, 1))
        glow += body[..., None] * tint * power * 0.95
    sky += glow

    def h(x, z, o):
        return mountains(x * 0.34 + 14.2, z * 0.34 + 3.1, o, 91) * 1.5 * step(4.5, 9, z) - 0.36 * step(16, 4, z)
    eye = 0.30
    land = Land(h, eye, hz, 0.95, 3, 40)
    nm = land.slopes()
    nn = fbm(land.x * 6, land.z * 6, 5, 3)
    snow = step(0.50, 0.72, nm[:, 1] + (nn - 0.5) * 0.3)
    light = np.clip(nm @ toward(-30, 55), 0, 1) * 0.8 + 0.2
    col = mix(rgb("0a1420"), np.broadcast_to(rgb("9fc8d0"), (len(nn), 3)), snow * 0.85) * light[:, None] * rgb("5fb8b0") * 0.62
    col = mix(col, np.broadcast_to(rgb("12405a"), col.shape), 1 - np.exp(-land.z / 34))
    up = np.zeros((H, W), bool)
    up[land.hit] = land.y > 0.0
    full = np.zeros((H, W, 3), F)
    full[land.hit] = col
    scene = sky.copy()
    scene[up] = full[up]
    firs(scene, hz + 0.006, "030a12", 13, 0.030, seed=8, flat=True)
    img = scene.copy()
    m = Y > hz + 0.004                                   # the lake: a mirror, drawn out by ripples
    yy = (Y[m] - hz)
    x, z = (X[m] - 0.5) / (yy + 0.03), 1 / (yy + 0.03)
    rip = (fbm(x * 1.2, z * 1.5, 5, 6) - 0.5)
    ry = np.clip(hz - yy * 1.35 + rip * 0.10 * (0.15 + yy * 3), 0, hz - 0.002)
    rx = np.clip(X[m] + rip * 0.02, 0, 0.9999)
    img[m] = scene[(ry * H).astype(int), (rx * W).astype(int)] * rgb("b8d4dc") * 0.72 + rgb("04101c") * 0.5
    finish(img, path, glow=0.35)


def midnight_water(path):
    hz = 0.52
    X, Y = grid()
    moon = (0.66, 0.20)
    r = np.hypot((X - moon[0]) * W / H, Y - moon[1])
    sky = ramp([(0, "050b20"), (0.5, "0c1d42"), (0.85, "1c3a68"), (1, "31557f")], Y / hz)
    rng = np.random.default_rng(7)
    k = 900
    sx, sy = rng.integers(1, W - 1, k), rng.integers(1, int(H * hz), k)
    for ox in (0, 1):
        for oy in (0, 1):
            sky[sy + oy, sx + ox] += (rng.pareto(2.4, k).clip(0, 6) * 0.10)[:, None].astype(F) * rgb("dfe8ff")
    sky += np.exp(-(r / 0.26) ** 1.0)[..., None] * rgb("8fb4e8") * 0.40
    c, n = clouds(hz, 0.9, 0.50, 73, 3.2)
    near = np.exp(-r / 0.30)
    sky = mix(sky, mix(rgb("14233f"), rgb("b9cbe8"), np.clip(near * 1.25 * (1.45 - n) + 0.06, 0, 1)), c * 0.8)
    face = fbm((X - moon[0]) * 26, (Y - moon[1]) * 20, 5, 13)
    disc = step(0.0475, 0.0455, r)
    sky = mix(sky, mix(rgb("c9d2e4"), rgb("fffdf2"), step(0.35, 0.62, face)) * 1.25, disc * (1 - 0.35 * c))
    for y0, amp, seed, tone in ((hz - 0.012, 0.050, 3, "1d3558"), (hz - 0.004, 0.034, 9, "0c1a33")):    # islands
        cols = np.arange(W) / W
        top = y0 - amp * np.maximum(fbm(cols * 3.2, 0 * cols, 7, seed) - 0.50, 0) * 5
        sky = mix(sky, np.broadcast_to(rgb(tone), sky.shape), step(-0.0008, 0.0008, Y - top[None, :]) * (top[None, :] < y0 - 0.0005) * (Y <= hz + 0.001))
    img = sky.copy()
    sea(img, sky, hz, 1.0, 0.9, moon, rgb("dce9ff"), rgb("04102a"), 0.07, 31, 95)
    finish(img, path, glow=0.5)


# ---- trees ------------------------------------------------------------------------
def firs(img, base, tone, count, tall, seed=3, slope=0.0, flat=False):
    """A line of fir trees along the foot of the picture, dark against it."""
    rng = np.random.default_rng(seed)
    m = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(m)
    cols = np.arange(0, W + 8, 8) / W
    g = base + slope * (cols - 0.5) + (0 if flat else 0.06 * (fbm(cols * 2.2, 0 * cols, 4, seed + 9) - 0.5))
    d.polygon([(0, H if not flat else base * H + 3)] + [(c * W, y * H) for c, y in zip(cols, g)] + [(W, H if not flat else base * H + 3)], fill=255)
    for _ in range(count * 7):
        x = rng.random()
        if fbm(np.array([x * 5.0]), np.array([0.0]), 3, seed + 4)[0] < 0.44 + rng.random() * 0.12:
            continue
        fir(d, rng, x * W, float(np.interp(x, cols, g)) * H + 6, tall * H * (0.35 + 0.75 * rng.random() ** 1.4))
    a = np.asarray(m, F) / 255
    img[:] = mix(img, np.broadcast_to(rgb(tone), img.shape), a)


def fir(d, rng, x, foot, tall, fill=255, broad=1.0):
    """One fir: boughs that widen downwards, ragged at the tips."""
    n = int(max(7, min(26, tall / 9)))
    wide = tall * (0.17 + 0.06 * rng.random()) * broad
    d.line([(x, foot - tall * 0.6), (x, foot)], fill=fill, width=max(1, int(tall / 60)))
    left, right = [], []
    for i in range(n):
        t = (i + 1) / n
        y = foot - tall * (1 - 0.94 * t)
        for side, pts in ((-1, left), (1, right)):
            w = wide * t ** 0.85 * (0.62 + 0.5 * rng.random())
            pts += [(x + side * w, y + tall * 0.018), (x + side * w * 0.38, y - tall * 0.004)]
    d.polygon([(x, foot - tall)] + left + [(x, foot - tall * 0.05)] + right[::-1], fill=fill)


def autumn_woodland(path):
    X, Y = grid()
    sun = (0.70, 0.17)
    r = np.hypot((X - sun[0]) * W / H, Y - sun[1])
    img = ramp([(0, "c5cdb4"), (0.3, "e9dcb2"), (0.6, "f6e0ac"), (1, "f0d49c")], Y)
    img += np.exp(-(r / 0.30) ** 1.1)[..., None] * rgb("ffdf9a") * 0.8
    rng = np.random.default_rng(12)
    layers = 8
    leaf = ["d9822b", "c8571f", "e6a832", "b8892e", "7d8a3a", "a83e1c", "5f7a44"]
    for k in range(layers):
        t = k / (layers - 1)                            # 0 far, 1 near
        base = 0.36 + 0.56 * t ** 1.15
        cols = np.arange(0, W + 8, 8) / W
        g = base + (0.10 - 0.02 * t) * (fbm(cols * (2.4 - t) + k * 5, 0 * cols, 4, 30 + k) - 0.5) * 2 - 0.05 * np.sin(cols * 3 + k)
        size = (0.045 + 0.19 * t ** 1.5) * H
        art = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        d = ImageDraw.Draw(art)
        ground = (70, 84, 52, 255)
        d.polygon([(0, H)] + [(c * W, y * H) for c, y in zip(cols, g)] + [(W, H)], fill=ground)
        trees = sorted((rng.random() * 1.1 - 0.05, rng.random() ** 1.3) for _ in range(int(235 / (1 + 4.2 * t))))
        trees.sort(key=lambda q: q[1])                  # those further down the slope are in front
        for x, down in trees:
            foot = float(np.interp(x, cols, g)) * H + down * size * 1.5 + 4
            tall = size * (0.6 + 0.6 * rng.random())
            if rng.random() < 0.52:                     # a fir
                v = rng.random()
                fir(d, rng, x * W, foot, tall * 1.3, (int(44 + 26 * v), int(70 + 26 * v), int(50 + 14 * v), 255))
            else:                                       # a broad tree: a crown of dabs, lit from the right
                c = np.array([int(leaf[rng.integers(len(leaf))][i:i + 2], 16) for i in (0, 2, 4)], float)
                cx, cy, rad = x * W, foot - tall * 0.58, tall * 0.30
                d.line([(cx, cy), (cx, foot)], fill=(58, 44, 36, 255), width=max(2, int(tall / 26)))
                dabs = int(90 + 260 * t)
                for j in range(dabs):
                    a, q = rng.random() * 6.283, rng.random() ** 0.5
                    f = j / dabs
                    ox, oy = math.cos(a) * q * rad * (1.05 - 0.15 * f), math.sin(a) * q * rad * 1.28
                    lightness = 0.50 + 0.45 * f + 0.22 * (ox - oy) / rad * (0.4 + f)
                    s = rad * (0.10 + 0.10 * rng.random()) * (1.25 - 0.6 * f)
                    cc = tuple(int(max(0, min(255, v * lightness * (0.92 + 0.16 * rng.random())))) for v in c)
                    d.ellipse((cx + ox - s, cy + oy - s, cx + ox + s, cy + oy + s * 0.8), fill=cc + (255,))
        a = np.asarray(art, F) / 255
        lin = np.where(a[..., :3] <= 0.04045, a[..., :3] / 12.92, ((a[..., :3] + 0.055) / 1.055) ** 2.4)
        lin = lin * (0.55 + 0.9 * np.exp(-r / 0.55))[..., None]
        depth = (1 - t) ** 1.15
        gg = np.interp(np.arange(W) / W, cols, g)[None, :]
        pool = np.clip((Y - gg) / (0.16 + 0.1 * t), 0, 1) * (0.55 + 0.5 * fbm(X * 3 + k, Y * 7, 4, 60 + k)) * (1 - t) ** 0.6     # mist in the hollows
        air = ramp([(0, "e8cf94"), (1, "f4e0b0")], np.exp(-r / 0.5))
        lin = mix(lin, air, np.clip(depth * 0.80 + pool * 0.75, 0, 0.94))
        al = a[..., 3]
        img = img * (1 - al[..., None]) + lin * al[..., None]
    ang = np.arctan2(Y - sun[1], (X - sun[0]) * W / H)
    beams = step(0.46, 0.75, fbm(ang * 6.0, 0 * ang, 4, 88)) * np.exp(-r / 0.55) * step(0.03, 0.2, r)
    img += beams[..., None] * rgb("ffe2a0") * 0.30
    img *= (1 - 0.35 * step(0.55, 1.05, np.hypot(X - 0.55, (Y - 0.45) * 0.9)))[..., None]
    finish(img, path, glow=0.3)


# ---- silk, glass and metal ------------------------------------------------------------
def silk(path, colours, seed, turn, scale=1.0, sheen="ffffff", shine=0.55, folds=4.2):
    """A cloth in folds: a height field, lit softly from the upper left."""
    X, Y = grid()
    x, y = (X - 0.5) * W / H, Y - 0.5
    c, s = math.cos(turn), math.sin(turn)
    u, v = (c * x + s * y) * scale, (-s * x + c * y) * scale

    def cloth(u, v):
        w = fbm(u * 0.8 + 2, v * 0.55, 3, seed) - 0.5
        p = v * folds + w * 5.2 + 0.35 * np.sin(u * 2.1 + seed)
        a = 0.5 + 0.5 * np.sin(p * 1.9)
        b = 0.5 + 0.5 * np.sin(p * 3.7 + u * 1.7 + 1.2)
        return a ** 1.6 * 0.24 + b ** 2.2 * 0.075 * (0.4 + a), p
    e = 1.0 / H
    h0, p = cloth(u, v)
    hu, hv = (cloth(u + e, v)[0] - h0) / e, (cloth(u, v + e)[0] - h0) / e
    n = np.stack([-hu, -hv, np.ones_like(hu)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    light = np.array([-0.35, -0.62, 0.70], F)
    light /= np.linalg.norm(light)
    dif = np.clip(n @ light, 0, 1)
    half = light + np.array([0, 0, 1], F)
    half /= np.linalg.norm(half)
    spec = np.clip(n @ half, 0, 1)
    tone = np.clip(0.50 * h0 / 0.32 + 0.50 * (0.25 + 0.75 * Y) + 0.12 * (X - 0.5), 0, 1)
    col = ramp(colours, tone) * (0.30 + 0.95 * dif)[..., None]
    col += (spec ** 14 * 0.22 + spec ** 70 * shine)[..., None] * rgb(sheen)
    finish(col, path, glow=0.25)


def lavender_flow(path):
    silk(path, [(0, "3c2f86"), (0.35, "7566c4"), (0.7, "b3a4ea"), (1, "e6dcff")], 6, -0.52, 1.0, "f4ecff", 0.45, 5.4)


def curve(y0, y1, bow, wob=0.0, phase=0.0):
    t = np.arange(W, dtype=F) / W
    return y0 + (y1 - y0) * t - bow * np.sin(math.pi * t) + wob * np.sin(t * 6.283 + phase)


def sheet(img, edge, top, foot, shadow=0.45, soft=0.05, rim=0.6, sheen=0.0, depth=0.5, lean=0.0):
    """A smooth sheet from its edge down, its shadow on what is behind."""
    X, Y = grid()
    below = Y - edge[None, :]
    img *= (1 - shadow * np.exp(-np.maximum(-below, 0) / soft) * (below < 0))[..., None]
    t = np.clip(below / depth + lean * (X - 0.5), 0, 1)
    col = ramp([(0, top), (1, foot)], t)
    col += (np.exp(-np.maximum(below, 0) / 0.004) * rim + np.exp(-((below - 0.05) / 0.035) ** 2) * sheen
            * np.exp(-((X - 0.62) / 0.30) ** 2))[..., None] * F(0.8)
    a = step(-0.7 / H, 0.7 / H, below)
    img[:] = mix(img, col, a)


def blue_horizons(path):
    X, Y = grid()
    r = np.hypot((X - 0.70) * W / H, Y - 0.34)
    img = ramp([(0, "5f6f90"), (0.25, "95a3bf"), (0.5, "d5dbe6"), (1, "eef0f4")], Y * 1.1)
    img += np.exp(-(r / 0.35) ** 1.4)[..., None] * rgb("fff2e0") * 0.45
    tones = ["c3cbdb", "a5b1c9", "8492b2", "647498", "48587c", "303e60", "1c2744"]
    for k, tone in enumerate(tones):
        t = k / 6
        e = curve(0.44 + 0.085 * k, 0.46 + 0.082 * k + 0.05 * math.sin(k * 2.2), 0.055 * math.sin(k * 1.9 + 0.6), 0.020 + 0.018 * t, k * 1.7)
        foot = tones[min(k + 1, 6)] if k < 6 else "101830"
        sheet(img, e, tone, foot, 0.10 + 0.16 * t, 0.03 + 0.02 * t, 0.22 * (1 - 0.6 * t), 0.10 * (1 - t), 0.34)
        img = mix(img, np.broadcast_to(rgb("e6eaf2"), img.shape), step(0.02, 0.20, Y - e[None, :]) * 0.32 * (1 - t) * np.exp(-np.abs(X - 0.68) / 0.5))
    finish(img, path, glow=0.2)


def platinum_arc(path):
    X, Y = grid()
    img = ramp([(0, "f3f4f6"), (0.6, "cfd1d8"), (1, "a9acb8")], np.hypot((X - 0.30) * 1.1, Y - 0.10))
    cx, cy = 1.02, 1.42
    x, y = (X - cx) * W / H, Y - cy
    r, a = np.hypot(x, y), np.arctan2(-y, -x)
    brush = fbm(r * 420, a * 1.2, 3, 5) - 0.5
    rings = [(1.36, "d9dbe2", "9a9eac"), (1.20, "eceef2", "b2b6c4"), (1.00, "c4c8da", "7e86ac"), (0.76, "8f9ad0", "4a5698")]
    for k, (R, hi, lo) in enumerate(rings):
        out = r - R
        img *= (1 - 0.42 * np.exp(-np.maximum(out, 0) / 0.045) * (out > 0))[..., None]
        streak = 0.5 + 0.5 * np.cos((a - 0.95 - 0.09 * k) * 5.2)
        streak = streak ** 5 + 0.45 * (0.5 + 0.5 * np.cos((a - 0.35) * 9)) ** 9
        col = mix(rgb(lo), rgb(hi), 1 - np.exp(-1.5 * np.clip(streak * 0.95 + 0.14 + brush * 0.30, 0, None)))
        col = col + (np.exp(-np.maximum(-out, 0) / 0.0035) * 0.55 - 0.10 * np.exp(-((-out - 0.012) / 0.006) ** 2))[..., None]
        img = mix(img, col, step(0.7 / H, -0.7 / H, out))
    finish(img, path, grain=0.005, glow=0.15)


def glass_tides(path):
    X, Y = grid()
    x, y = X * W / H, Y
    img = ramp([(0, "bfe6f2"), (0.4, "7cc6e4"), (0.75, "3a93c8"), (1, "15609c")], np.clip(Y * 0.8 + 0.25 * (1 - X), 0, 1))
    img += np.exp(-(np.hypot(x - 1.1, y + 0.05) / 0.5) ** 1.5)[..., None] * rgb("ffffff") * 0.35
    discs = [(1.25, 1.22, 0.98, "9ff0ea", 0.30), (0.10, 1.30, 0.78, "3f86e0", 0.36), (1.50, 0.62, 0.52, "b8f4ff", 0.26),
             (0.62, 1.42, 0.72, "38d6c8", 0.40), (1.02, 1.52, 0.66, "1f6fd0", 0.42)]
    for k, (cx, cy, R, tint, body) in enumerate(discs):
        dx, dy = x - cx, y - cy
        r = np.hypot(dx, dy) + 0.010 * np.sin(np.arctan2(dy, dx) * 5 + k)
        q = r / R
        # what is behind, bent at the rim as thick glass bends it
        bend = np.clip((q - 0.80) / 0.20, 0, 1) ** 2 * 0.10 * (q < 1)
        sx = np.clip((x - dx / np.maximum(r, 1e-3) * bend) / (W / H), 0, 0.9999)
        sy = np.clip(y - dy / np.maximum(r, 1e-3) * bend, 0, 0.9999)
        behind = img[(sy * H).astype(int), (sx * W).astype(int)]
        shade = np.exp(-np.maximum(r - R, 0) / 0.05) * (q > 1)
        img = img * (1 - 0.22 * shade)[..., None]
        face = -(dx * -0.45 + dy * -0.89) / np.maximum(r, 1e-3)         # -1 towards the light
        col = mix(behind, np.broadcast_to(rgb(tint), behind.shape), body * (0.55 + 0.45 * np.clip(q, 0, 1) ** 3))
        rim = np.exp(-((q - 0.988) / 0.007) ** 2) * (0.25 + 0.75 * np.clip(-face, 0, 1) ** 2)
        inner = np.exp(-((q - 0.925) / 0.040) ** 2) * np.clip(-face, 0, 1) ** 3 * (0.55 + 0.45 * np.sin(np.arctan2(dy, dx) * 3 + k * 2))
        low = np.exp(-((q - 0.95) / 0.03) ** 2) * np.clip(face, 0, 1) ** 2
        col = col + (rim * 0.75 + inner * 0.42)[..., None] + low[..., None] * rgb(tint) * 0.5
        img = mix(img, col, step(1 + 0.8 / H, 1 - 0.8 / H, q))
    finish(img, path, glow=0.35)


LOGO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "brand", "Ninefold_OS_Logo_transparent_1024px.png")


def ninefold(path):
    """The default: the Ninefold OS logo (the owner's: art/brand/README.md)
    over sheets of satin, edged with the wordmark's colours."""
    X, Y = grid()
    r = np.hypot((X - 0.5) * 1.15, Y - 0.30)
    img = ramp([(0, "ffffff"), (0.35, "f1ecfd"), (0.75, "cfc4f0"), (1, "b3a4e4")], r)
    img += (0.05 * np.exp(-((Y - 0.95 + 0.75 * X) / 0.12) ** 2) + 0.04 * np.exp(-((Y - 0.42 + 0.55 * X) / 0.07) ** 2))[..., None]
    sheets = [(0.86, 0.60, 0.05, "f4efff", "c3b2ee"), (0.93, 0.645, 0.085, "d9c9fa", "9478d8"), (0.99, 0.72, 0.105, "a98cea", "5f3cb0"),
              (1.06, 0.80, 0.115, "7448c4", "2c1268")]
    for k, (y0, y1, bow, top, foot) in enumerate(sheets):
        e = curve(y0, y1, bow, 0.012, k * 0.9)
        sheet(img, e, top, foot, 0.22 + 0.10 * k, 0.045, 0.45 - 0.08 * k, 0.16, 0.34, 0.12)
        if k == 3:
            line = np.exp(-((Y - e[None, :]) / 0.0028) ** 2)
            img = mix(img, ramp([(0, "5c3abe"), (0.5, "e0409c"), (1, "ffc840")], X) * 1.15, np.clip(line * 1.3, 0, 1))
    logo = Image.open(LOGO).convert("RGBA")
    logo = logo.crop(logo.getbbox())
    lw = int(min(W, H * 4 / 3) * 0.40)
    lh = int(logo.height * lw / logo.width)
    a = np.asarray(logo.resize((lw, lh), Image.LANCZOS), F) / 255
    lx, ly = (W - lw) // 2, int(H * 0.35) - lh // 2
    glow = np.exp(-(np.hypot((X - 0.5) * W / H, Y - 0.33) / 0.30) ** 2)
    img = mix(img, np.ones_like(img), glow * 0.55)
    lin = np.where(a[..., :3] <= 0.04045, a[..., :3] / 12.92, ((a[..., :3] + 0.055) / 1.055) ** 2.4)
    img[ly:ly + lh, lx:lx + lw] = mix(img[ly:ly + lh, lx:lx + lw], lin, a[..., 3])
    finish(img, path, grain=0.004)


# ---- the dressed themes' pictures (1.2) -----------------------------------------------
def drawn(fn, z=1):
    """A mask from Pillow's drawing, smooth at the edges."""
    m = Image.new("L", (W * z, H * z), 0)
    fn(ImageDraw.Draw(m), W * z, H * z)
    return np.asarray(m.resize((W, H), Image.BOX) if z > 1 else m, F) / 255


def star_field(img, n, seed, below, power=0.12):
    rng = np.random.default_rng(seed)
    sx, sy = rng.integers(1, W - 2, n), (rng.random(n) ** 1.2 * H * below).astype(int) + 1
    b = (rng.pareto(2.3, n).clip(0, 7) * power + 0.03).astype(F)
    for oy in (0, 1):
        for ox in (0, 1):
            img[sy + oy, sx + ox] += b[:, None] * rgb("e6ecff")


def deco_sunburst(path):
    """Rays of black, green and gold over stepped towers and a fan of arcs."""
    X, Y = grid()
    ax, cx, cy = W / H, 0.5, 0.80
    dx, dy = (X - cx) * ax, cy - Y
    r, a = np.hypot(dx, dy), np.arctan2(dy, dx) / math.pi
    img = ramp([(0, "1a5a54"), (0.45, "0e3a38"), (1.1, "061413")], r)
    rays = 22
    k = a * rays
    edge = np.abs(k - np.round(k)) / rays * math.pi * r * H          # dots from the nearest ray's side
    odd = np.floor(k).astype(int) % 2 == 0
    metal = lambda t: ramp([(0, "6e4a14"), (0.35, "c9983a"), (0.55, "fbe6a4"), (0.75, "c08a2e"), (1, "7a5418")], t)
    up = dy > 0
    img = mix(img, mix(img * 0.35, img * 1.9, step(1.1, 0.1, r)), (odd & up) * 0.85)
    gold = metal(np.clip(0.55 + 0.5 * np.sin(a * 9 + r * 3), 0, 1))
    img = mix(img, gold, np.clip(2.6 - edge, 0, 1) * up * step(0.20, 0.24, r))
    for q, wd in ((0.205, 5), (0.222, 2), (0.42, 2.4), (0.432, 6), (0.445, 2.4), (0.70, 2), (0.712, 4), (0.95, 2)):
        img = mix(img, gold, np.clip(wd - np.abs(r - q) * H, 0, 1) * up)
    sun = step(0.2005, 0.1985, r) * up
    img = mix(img, metal(np.clip(0.95 - dy / 0.21 * 0.75 + 0.05 * np.cos(r * 160), 0, 1)) * 1.05, sun)
    # stepped towers, in pairs, their windows lit
    for side in (-1, 1):
        for x0, wd, top, tone in ((0.40, 0.050, 0.46, "102a2a"), (0.315, 0.060, 0.38, "0c2020"), (0.215, 0.055, 0.52, "0a1a1a"), (0.115, 0.075, 0.33, "071313"), (0.02, 0.06, 0.47, "050d0d")):
            u = (X - 0.5) * side + 0.5 - (1 - x0 - wd)
            inside = np.zeros((H, W), F)
            rim = np.zeros((H, W), F)
            for s in range(4):                              # set back towards the top
                in_ = s * wd * 0.13
                t = top + (3 - s) * 0.035
                box = (u > in_) & (u < wd - in_) & (Y > t) & (Y < cy)
                inside = np.maximum(inside, box)
                rim = np.maximum(rim, box * (np.maximum(np.maximum(1 - (Y - t) * H / 3, 1 - (u - in_) * W / 3), 1 - (wd - in_ - u) * W / 3) > 0))
            spire = (np.abs(u - wd / 2) * W < 2.2 + (Y - top + 0.07) * 40) & (Y > top - 0.07) & (Y <= top)
            img = mix(img, np.broadcast_to(rgb(tone), img.shape), inside)
            col, row = np.floor(u / wd * 11), np.floor(Y * 58)
            lit = lattice(col, row, int(x0 * 100)) > 0.55
            hole = (np.abs(u / wd * 11 % 1 - 0.5) < 0.22) & (np.abs(Y * 58 % 1 - 0.5) < 0.30) & (u > wd * 0.42 - 0) & lit
            hole |= (np.abs(u / wd * 11 % 1 - 0.5) < 0.22) & (np.abs(Y * 58 % 1 - 0.5) < 0.30) & lit
            img = mix(img, rgb("f0b850") * 0.8 * np.ones_like(img), hole * inside * (Y > top + 0.13))
            img = mix(img, gold, np.maximum(rim * inside, spire) * 0.9)
    # the floor: fans of arcs, and gold bands
    fl = Y >= cy
    v = (Y - cy) / (1 - cy)
    ground = np.broadcast_to(rgb("081615"), img.shape).copy()
    cell, rise = 0.10, 0.075
    for row in range(6, -1, -1):
        c0 = cy + 0.10 + row * rise * 0.5
        ux = (X + (row % 2) * cell / 2) % cell - cell / 2
        d = np.hypot(ux * ax, (Y - c0)) / (cell / 2 * ax)
        fan = (d < 1) & (Y < c0)
        lines = np.max([np.clip(2.2 - np.abs(d - q) * cell / 2 * ax * H, 0, 1) for q in (0.98, 0.80, 0.52, 0.26)], 0)
        ground = mix(ground, ramp([(0, "165049"), (1, "0a2422")], d), fan)
        ground = mix(ground, gold * 0.8, lines * fan)
    ground[Y < cy + 0.028] = rgb("0a1a1a")
    img[fl] = (ground * (1 - 0.45 * v)[..., None])[fl]
    for q, wd in ((cy, 6), (cy + 0.012, 2), (cy + 0.028, 3)):
        img = mix(img, gold, np.clip(wd - np.abs(Y - q) * H, 0, 1))
    finish(img, path, glow=0.35, grain=0.005)


def neon_sunset(path):
    """A sun in slices going down behind black hills, over a glowing grid."""
    hz = 0.62
    X, Y = grid()
    ax = W / H
    img = ramp([(0, "0a0524"), (0.35, "26105c"), (0.70, "8a1f8e"), (0.90, "f0508c"), (1, "ff9a5c")], Y / hz)
    star_field(img, 1500, 12, 0.42, 0.16)
    r = np.hypot((X - 0.5) * ax, Y - 0.42)
    img += np.exp(-(r / 0.36) ** 2)[..., None] * rgb("ff4fa0") * 0.42
    v = (Y - 0.18) / 0.48
    gap = np.zeros((H, W), bool)
    for i in range(8):
        y0 = 0.40 + i * 0.032
        gap |= (Y > y0) & (Y < y0 + 0.003 + i * 0.0021)
    disc = step(0.2405, 0.2390, r) * ~gap
    img = mix(img, ramp([(0, "fff2a0"), (0.35, "ffc24a"), (0.65, "ff5a8c"), (1, "d0259c")], v) * 1.12, disc)
    cols = np.arange(W) / W
    for amp, seed, tone, edge, q in ((0.24, 5, "2a1160", "a848e0", 5.0), (0.15, 11, "12072e", "30d8f0", 8.0)):
        n = fbm(cols * q, 0 * cols, 6, seed, 0.52)
        away = 0.22 + 0.9 * np.abs(cols - 0.5) * 2
        top = hz - amp * np.clip(n - 0.22, 0, 1) * 1.7 * np.clip(away, 0, 1)
        hill = (Y > top[None, :]) & (Y <= hz)
        img = mix(img, np.broadcast_to(rgb(tone), img.shape), hill)
        img += (np.exp(-np.abs(Y - top[None, :]) * H / 3.0) * (Y <= hz))[..., None] * rgb(edge) * 0.9
    m = Y > hz
    t = np.maximum(Y[m] - hz, 1e-4)
    z = 0.10 / t
    x = (X[m] - 0.5) * ax / t * 0.10
    wide = 0.0010 / t                                        # how much of the floor a dot covers
    lx, lz = np.abs(x * 7 - np.round(x * 7)) / 7, np.abs(z * 2.4 - np.round(z * 2.4)) / 2.4
    g = np.clip(1.25 - lx / (0.0022 + wide * 0.10), 0, 1) + np.clip(1.25 - lz / (0.004 + wide * z * 0.9), 0, 1)
    halo = np.exp(-lx / 0.012) * 0.30 + np.exp(-lz / 0.03) * 0.25
    fade = np.exp(-z * 0.32)
    floor = ramp([(0, "5a1478"), (0.25, "1c0a44"), (1, "080318")], t / (1 - hz))
    way = np.exp(-(((X[m] - 0.5) * ax) / (0.10 + t * 0.9)) ** 2)
    floor = floor + (way * np.exp(-t / 0.13))[:, None] * rgb("ff5c9c") * 0.55
    floor = floor + ((np.clip(g, 0, 1) + halo) * fade)[:, None] * mix(rgb("ff3ca8"), rgb("38d8ff"), step(0, 0.36, t))
    img[m] = floor
    img += np.exp(-np.abs(Y - hz) * H / 9)[..., None] * rgb("ffb0d8") * 0.7
    finish(img, path, glow=0.55, grain=0.007)


def walnut_boards(path):
    """A walnut table top by lamplight, a brass line let into it."""
    X, Y = grid()
    ax = W / H
    boards = 5
    b = np.floor(X * boards)
    u = X * boards - b
    shift = lattice(b, 0 * b, 3) * 40
    x, y = (u + b * 1.7) * 0.9, Y * 1.0 + shift
    warp = fbm(x * 1.3, y * 0.9, 4, 5) * 1.5
    centre = 0.5 + 0.3 * (lattice(b, 0 * b, 8) - 0.5)
    rings = np.sqrt(((u - centre) * 2.0 + 0.4 * (warp - 0.7)) ** 2 + (0.55 * (Y - 0.2 - 0.6 * lattice(b, 0 * b, 31))) ** 2 + 0.02) * 9 + warp * 1.5
    ring = 0.5 + 0.5 * np.sin(rings * 2 * math.pi * 0.62)
    ring = ring ** 1.3
    fibre = fbm(x * 150, y * 2.6, 4, 9, 0.62)
    pores = step(0.63, 0.74, fbm(x * 260, y * 6.0, 3, 21, 0.6))
    tone = 0.36 + 0.20 * ring + 0.55 * (fibre - 0.5) + 0.30 * (lattice(b, 0 * b, 14) - 0.5) + 0.25 * (fbm(x * 1.2, y * 0.7, 3, 40) - 0.5)
    wood = ramp([(0, "2a1408"), (0.3, "4a2811"), (0.6, "6e4020"), (0.85, "8e5a32"), (1, "aa744a")], np.clip(tone, 0, 1))
    wood = mix(wood, wood * 0.40, pores * 0.7)
    seam = np.minimum(u, 1 - u) / boards * W
    wood = wood * (0.35 + 0.65 * step(0.0, 5.0, seam))[..., None]
    lx, ly = (X - 0.30) * ax, Y - 0.16
    lamp = 1.55 * np.exp(-(np.hypot(lx, ly) / 0.62) ** 1.5) + 0.30
    img = wood * lamp[..., None] * rgb("ffe2b4") * 1.25
    img += (np.exp(-(np.hypot(lx, ly * 1.3) / 0.26) ** 2) * (0.10 + 0.10 * fibre))[..., None] * rgb("ffdca0")
    inset, wd = 0.052, 0.0062                                # the brass line, square at the corners
    d = np.minimum(np.minimum(X * ax, ax - X * ax), np.minimum(Y, 1 - Y)) - inset
    line = np.clip((wd - np.abs(d)) * H / 1.6, 0, 1)
    shine = np.clip(0.36 + 0.62 * np.exp(-(np.hypot(lx, ly) / 0.55) ** 2) + 0.05 * np.sin((X * ax + Y) * 90) + 0.05 * (fbm(X * 200, Y * 200, 2, 2) - 0.5), 0, 1)
    brass = ramp([(0, "4a300c"), (0.4, "a87a2c"), (0.75, "f0cc74"), (1, "fff2c4")], shine)
    img = img * (1 - 0.55 * np.exp(-np.abs(np.abs(d) - wd) * H / 4) * (np.abs(d) > wd))[..., None]
    img = mix(img, brass, line)
    finish(img, path, grain=0.006)


def saturday_night(path):
    """Under the floodlights: a striped pitch, full stands, a light mist."""
    hz = 0.47
    X, Y = grid()
    ax = W / H
    img = ramp([(0, "040a20"), (0.6, "0e2350"), (1, "2a4c80")], Y / hz)
    star_field(img, 300, 5, 0.25, 0.08)
    cols = np.arange(W) / W
    # the far stand: its roof, a dark wall, the crowd
    roof, foot = 0.335, hz + 0.012
    bend = 0.055 * (2 * np.abs(cols - 0.5)) ** 2
    top = roof - bend
    st = (Y > top[None, :]) & (Y < foot)
    v = np.clip((Y - top[None, :]) / (foot - top[None, :]), 0, 1)
    img = mix(img, ramp([(0, "2c3644"), (0.13, "161d28"), (0.16, "05070c"), (1, "10141c")], v), st)
    rng = np.random.default_rng(20)
    n = 15000
    cx, cv = rng.random(n), 0.32 + 0.66 * rng.random(n)
    cx, cv = (np.round(cx * 330) + 0.5 * (np.round(cv * 26) % 2)) / 330, np.round(cv * 26) / 26
    t0 = np.interp(cx, cols, top)
    py, px_ = t0 + cv * (foot - t0), cx * W
    shades = [rgb(c) for c in ("f4f4f4", "e4e4e8", "1a1a1e", "16161a", "c8a088", "b08870", "8a2a30", "3a4a70", "d8d8dc")]
    im = Image.new("RGB", (W, H))
    mk = Image.new("L", (W, H))
    d1, d2 = ImageDraw.Draw(im), ImageDraw.Draw(mk)
    for i in range(n):
        x, y = px_[i], py[i] * H
        c = shades[rng.integers(len(shades))]
        q = tuple(int(255 * min(1, float(k) * (0.45 + 0.6 * rng.random())) ** (1 / 2.2)) for k in c)
        d1.ellipse([x - 2.6, y - 1.0, x + 2.6, y + 5], fill=q)
        d1.ellipse([x - 1.6, y - 4.2, x + 1.6, y - 0.6], fill=(196, 150, 122))
        d2.ellipse([x - 2.6, y - 4.2, x + 2.6, y + 5], fill=255)
    lin = (np.asarray(im, F) / 255) ** 2.2
    img = mix(img, lin * 0.62, np.asarray(mk, F) / 255 * st)
    for k in range(9):                                       # the posts of the roof
        x0 = (k + 0.5) / 9
        img = mix(img, np.broadcast_to(rgb("3c4858"), img.shape), (np.abs(X - x0) * W < 2.4) * st * (v > 0.12))
    # the pitch
    m = Y > foot
    t = Y[m] - hz + 0.012
    z = 0.62 / t
    x = (X[m] - 0.5) * ax / t * 0.62
    s = np.floor(z * 1.05 + 40)
    band = np.where(s % 2 == 0, 1.0, 0.72)
    soft = np.clip(np.abs((z * 1.05) % 1 - 0.5) * 2 * 6 * np.minimum(t * 10, 1) + 0.4, 0, 1)
    grass = fbm(x * 40, z * 60, 4, 8, 0.7) - 0.5
    far = np.exp(-z / 40)
    g = mix(rgb("1c6a24"), rgb("4aa83a"), np.clip(band - 0.3 + grass * 0.5 * far, 0, 1))
    light = 0.75 + 0.75 * np.exp(-((x) / 9) ** 2) * np.exp(-((z - 6) / 7) ** 2)
    g = g * light[:, None]
    wide = 0.0016 / t
    def chalk(d, w):
        return np.clip((w + wide - np.abs(d)) / (wide + 0.002), 0, 1) * np.minimum(1, w / wide + 0.35)
    white = np.zeros(z.shape, F)
    zz = z
    half, touch = 5.2, 13.5
    white = np.maximum(white, chalk((zz - touch) / 1.0, 0.09) * (np.abs(x) < 11))
    white = np.maximum(white, chalk(x, 0.055) * (zz < touch))
    ring = np.hypot(x, (zz - half) * 1.0)
    white = np.maximum(white, chalk(ring - 1.95, 0.055))
    white = np.maximum(white, np.clip((0.12 - ring) / 0.03, 0, 1))
    for side in (-1, 1):
        white = np.maximum(white, chalk(x * side - 11, 0.06) * (zz < touch))
    g = mix(g, rgb("f4f8f0") * 1.0 * np.ones_like(g), white * 0.80)
    img[m] = g * (1 - 0.35 * step(0.25, 0.60, t))[:, None]
    # hoardings along the far side
    hb = (Y > foot - 0.004) & (Y < foot + 0.0135)
    q = np.floor(X * 14)
    tones = np.array([rgb(c) for c in ("f2f2f2", "15151a", "b8202c", "f2f2f2", "1c3c7c", "15151a", "e8b830")], F)
    img = mix(img, tones[(q.astype(int) * 3) % 7] * 0.7, hb)
    # floodlights: four pylons, their lamps and the light they throw into the mist
    for x0, y0, big in ((0.085, 0.085, 1.0), (0.915, 0.085, 1.0), (0.285, 0.175, 0.55), (0.715, 0.175, 0.55)):
        wdt = 0.0055 * big
        leg = np.abs(np.abs(X - x0) - wdt * (0.4 + (Y - y0) * 2.0)) * W < 1.6 * big + 0.6
        img = mix(img, np.broadcast_to(rgb("26303e"), img.shape), leg * (Y > y0) * (Y < 0.34))
        cross = np.abs(((Y - y0) * 40 / big) % 1 - 0.5) < 0.07
        img = mix(img, np.broadcast_to(rgb("26303e"), img.shape), cross * (np.abs(X - x0) < wdt * (0.4 + (Y - y0) * 2.0)) * (Y > y0) * (Y < 0.33))
        dx, dy = (X - x0) * ax, Y - y0
        lamps = np.zeros((H, W), F)
        for r_ in range(3):
            for c_ in range(5):
                lamps += np.exp(-(np.hypot(dx - (c_ - 2) * 0.0125 * big, dy + (1 - r_) * 0.0125 * big) / (0.0052 * big)) ** 2)
        far_ = np.hypot(dx, dy)
        img += (lamps * 2.4)[..., None] * rgb("f6fbff")
        img += (np.exp(-far_ / (0.045 * big)) * 0.85 + np.exp(-far_ / (0.24 * big)) * 0.20)[..., None] * rgb("cfe2ff")
        aim = np.arctan2(dy, dx * (1 if x0 < 0.5 else -1))
        beam = np.exp(-((aim - 0.62) / 0.30) ** 2) * np.exp(-far_ / 0.55) * (0.6 + 0.8 * fbm(X * 5, Y * 5, 4, 3))
        img += (beam * 0.065 * big)[..., None] * rgb("cfe2ff")
    img += (np.exp(-((Y - hz - 0.02) / 0.06) ** 2) * (0.10 + 0.22 * (fbm(X * 4, Y * 14, 5, 9) - 0.3)).clip(0, 1))[..., None] * rgb("b8d0e8")
    finish(img, path, glow=0.45, grain=0.006)


def cherry_blossom(path):
    """Branches in flower against a pale spring sky, petals coming down."""
    X, Y = grid()
    img = ramp([(0, "a8d4f0"), (0.5, "d4e8f6"), (0.8, "f9e6ee"), (1, "fbd8e4")], Y + 0.10 * (X - 0.5))
    c, n = clouds(1.05, 0.7, 0.55, 14, 3.0)
    img = mix(img, np.broadcast_to(rgb("ffffff"), img.shape), c * 0.45)
    rng = np.random.default_rng(31)
    for size, dim, count in ((0.055, 0.30, 46), (0.030, 0.40, 60)):                 # flowers far out of focus
        soft = np.zeros((H // 4, W // 4), F)
        yy, xx = np.mgrid[0:H // 4, 0:W // 4].astype(F)
        for _ in range(count):
            x, y = rng.random() * W / 4, (rng.random() ** 1.7 * 0.75) * H / 4
            q = size * H / 4 * (0.6 + 0.7 * rng.random())
            soft = np.maximum(soft, step(q, q * 0.72, np.hypot(xx - x, yy - y)) * (0.4 + 0.6 * rng.random()))
        soft = np.repeat(np.repeat(blur(soft, 2), 4, 0), 4, 1)[:H, :W]
        img = mix(img, np.broadcast_to(rgb("fff0f5") if dim > 0.35 else rgb("f7b8cc"), img.shape), soft * dim)
    im = Image.fromarray((np.clip(np.where(img <= 0.0031308, img * 12.92, 1.055 * np.maximum(img, 1e-6) ** (1 / 2.4) - 0.055), 0, 1) * 255).astype(np.uint8))
    d = ImageDraw.Draw(im, "RGBA")
    spots = []

    def branch(x, y, a, long, thick, deep):
        steps = max(4, int(long / H * 80))
        for i in range(steps):
            t = i / steps
            a += rng.normal(0, 0.085) + 0.003 * math.cos(a)
            x1, y1 = x + math.cos(a) * long / steps, y + math.sin(a) * long / steps
            w_ = max(2.0, thick * (1 - 0.72 * t))
            for off, tone in ((0, (58, 36, 38)), (-0.22, (104, 72, 68)), (-0.34, (140, 104, 96))):
                ww = w_ * (1 if not off else 0.42 if off > -0.3 else 0.14)
                oy = off * w_
                d.line([(x, y + oy), (x1, y1 + oy)], fill=tone + (255,), width=max(1, int(ww)))
                d.ellipse([x1 - ww / 2, y1 + oy - ww / 2, x1 + ww / 2, y1 + oy + ww / 2], fill=tone + (255,))
            if deep and rng.random() < 0.20 and t > 0.12:
                s_ = 1 if rng.random() < 0.5 else -1
                branch(x1, y1, a + s_ * (0.45 + 0.5 * rng.random()), long * (0.30 + 0.28 * rng.random()), w_ * 0.55, deep - 1)
            if (deep < 2 or t > 0.5) and rng.random() < 0.26:
                spots.append((x1, y1))
            x, y = x1, y1
        spots.append((x, y))
    k0 = H / 1280
    branch(-30, H * 0.13, 0.20, W * 0.72, 46 * k0, 3)
    branch(W + 30, H * 0.02, math.pi - 0.42, W * 0.42, 30 * k0, 2)
    branch(-20, H * 0.40, -0.10, W * 0.30, 20 * k0, 2)

    def flower(x, y, r, turn, flat, bud=False):
        tone = rng.random()
        for k in range(5 if not bud else 2):
            a = turn + k * math.tau / 5
            pts = []
            for j in range(21):                                # a petal, with a nick at its tip
                b = -1 + j / 10
                rr = r * (1 - 0.55 * abs(b) ** 2.6) * (0.86 if abs(b) < 0.10 else 1)
                pts.append((x + rr * math.cos(a + b * 0.60), y + rr * math.sin(a + b * 0.60) * flat))
            pts.append((x, y))
            shade = 0.86 + 0.14 * math.cos(a + 2.2)
            base = (255 * shade, (214 + 26 * tone) * shade, (226 + 18 * tone) * shade)
            d.polygon(pts, fill=tuple(int(v) for v in base) + (255,), outline=(238, 168, 190, 150))
            mx, my = x + r * 0.42 * math.cos(a), y + r * 0.42 * math.sin(a) * flat
            d.line([(x, y), (mx, my)], fill=(232, 120, 156, 130), width=max(1, int(r * 0.12)))
        if not bud:
            for k in range(9):
                a = turn + k * 0.7
                q = r * (0.28 + 0.14 * (k % 3))
                ex, ey = x + q * math.cos(a), y + q * math.sin(a) * flat
                d.line([(x, y), (ex, ey)], fill=(214, 90, 130, 200), width=2)
                d.ellipse([ex - 3 * k_, ey - 3 * k_, ex + 3 * k_, ey + 3 * k_], fill=(250, 214, 110, 255))
    k_ = H / 1280
    order = [(x + rng.normal(0, 24 * k_), y + rng.normal(0, 24 * k_)) for x, y in spots for _ in range(int(rng.integers(1, 4)))]
    rng.shuffle(order)
    order = order[:330]                                        # room for the sky and the branches
    for x, y in order:                                         # their shade first, then the flowers
        d.ellipse([x - 24 * k_, y - 14 * k_, x + 30 * k_, y + 36 * k_], fill=(170, 100, 130, 24))
    for x, y in order:
        flower(x, y, (26 + 17 * rng.random()) * k_, rng.random() * 6, 0.72 + 0.28 * rng.random(), rng.random() < 0.10)
    for _ in range(85):                                        # petals on the wind
        x, y, r, a = rng.random() * W, (0.25 + 0.75 * rng.random()) * H, (8 + 9 * rng.random()) * k_, rng.random() * 6
        pts = [(x + r * math.cos(q) * math.cos(a) - r * 0.5 * math.sin(q) * math.sin(a), y + r * math.cos(q) * math.sin(a) + r * 0.5 * math.sin(q) * math.cos(a)) for q in np.linspace(0, math.tau, 14)]
        d.polygon(pts, fill=(252, 206 + int(rng.random() * 30), 220, 215))
    lin = np.asarray(im, F) / 255
    finish(np.where(lin <= 0.04045, lin / 12.92, ((lin + 0.055) / 1.055) ** 2.4), path, grain=0.004)


def edwins_rooftop(path):
    """Edwin on a chimney, looking at the moon over the roofs of the town."""
    X, Y = grid()
    ax = W / H
    mx, my, mr = 0.655, 0.36, 0.215
    r = np.hypot((X - mx) * ax, Y - my)
    img = ramp([(0, "0a1030"), (0.5, "1c2a5c"), (0.85, "4a5a94"), (1, "7a7cb0")], Y / 0.9)
    star_field(img, 1100, 40, 0.7, 0.14)
    img += (np.exp(-(r / 0.42) ** 1.4) * 0.42)[..., None] * rgb("b8c8f8")
    c, n = clouds(0.95, 0.8, 0.52, 23, 4.0)
    img = mix(img, mix(rgb("26346a"), rgb("a8b4dc"), np.clip(np.exp(-r / 0.33) * 1.4, 0, 1)), c * 0.55)
    face = fbm((X - mx) * 9 * ax, (Y - my) * 9, 6, 77)
    craters = np.zeros((H, W), F)
    rng = np.random.default_rng(6)
    for _ in range(46):
        a, q, s = rng.random() * math.tau, mr * math.sqrt(rng.random()) * 0.92, 0.004 + 0.018 * rng.random() ** 3
        dd = np.hypot((X - mx) * ax - q * math.cos(a), Y - my - q * math.sin(a)) / s
        craters += np.exp(-((dd - 1) / 0.25) ** 2) * 0.05 - (dd < 1) * 0.05
    moon = mix(rgb("c8c4b8"), rgb("fffbe8"), step(0.36, 0.62, face)) * (1.05 + craters)[..., None] * (1 - 0.18 * step(mr * 0.5, mr, r))[..., None]
    img = mix(img, moon, step(mr + 0.0012, mr - 0.0012, r) * (1 - 0.25 * c))

    def houses(base, tall, seed, tone, lit, many):
        rng = np.random.default_rng(seed)
        m, win = Image.new("L", (W, H)), Image.new("L", (W, H))
        d, w_ = ImageDraw.Draw(m), ImageDraw.Draw(win)
        x = -40.0
        while x < W + 40:
            wd = W / many * (0.7 + 0.7 * rng.random())
            top = (base - tall * (0.3 + 0.7 * rng.random())) * H
            pitch = wd * (0.32 + 0.16 * rng.random())
            d.polygon([(x - 6, top), (x + wd / 2, top - pitch), (x + wd + 6, top)], fill=255)
            d.rectangle([x, top - 1, x + wd, H], fill=255)
            cx = x + wd * (0.18 if rng.random() < 0.5 else 0.72)
            cw = wd * 0.12
            d.rectangle([cx, top - pitch * 0.98, cx + cw, top], fill=255)
            d.rectangle([cx - 4, top - pitch * 1.0, cx + cw + 4, top - pitch * 0.92], fill=255)
            for k in range(2):
                d.rectangle([cx + cw * (0.12 + 0.46 * k), top - pitch * 1.12, cx + cw * (0.40 + 0.46 * k), top - pitch], fill=255)
            step_ = wd / 4
            for row in range(5):
                for k in range(3):
                    if rng.random() < lit:
                        a, b = x + step_ * (k + 0.68), top + wd * 0.14 + row * wd * 0.34
                        w_.rectangle([a, b, a + step_ * 0.62, b + wd * 0.18], fill=int(120 + 135 * rng.random()))
            x += wd + (6 if rng.random() < 0.7 else wd * 0.25)
        a, g = np.asarray(m, F) / 255, np.asarray(win, F) / 255
        img[:] = mix(img, mix(rgb(tone), rgb(tone) * 0.55, step(base - tall, 1, Y)), a)
        img[:] = mix(img, np.broadcast_to(rgb("ffc860"), img.shape), g)
        img[:] += (blur(g[::4, ::4], 5).repeat(4, 0).repeat(4, 1)[:H, :W] * 0.5)[..., None] * rgb("ff9a30")
    houses(0.86, 0.16, 3, "36447c", 0.20, 17)
    img = mix(img, np.broadcast_to(rgb("6a78b0"), img.shape), 0.22 * step(0.55, 0.9, Y))
    houses(0.97, 0.20, 9, "1a2450", 0.24, 10)

    # the near roof, its tiles, the chimney, and Edwin (larger than anybody expects)
    z = 1
    ridge = lambda x: 0.905 - 0.055 * x                        # its top edge
    roof = Y > ridge(X)
    v = (Y - ridge(X)) * H
    row = np.floor(v / 40)
    ux = (X * W + (row % 2) * 34) % 68 - 34
    scal = v % 40 - (ux / 34) ** 2 * -13
    tile = 0.70 + 0.30 * step(0, 46, v % 40 + (ux / 34) ** 2 * 10) - 0.30 * (np.abs(ux) > 32) + 0.25 * (lattice(np.floor((X * W + (row % 2) * 34) / 68), row, 5) - 0.5)
    img = mix(img, rgb("1c2140") * np.clip(tile, 0.2, 1.4)[..., None] * 1.25, roof)
    img = mix(img, np.broadcast_to(rgb("8898d0"), img.shape), np.clip(3 - np.abs(v), 0, 1) * 0.8)
    cx0, cx1, cy0 = 0.575, 0.735, 0.70
    ch = (X > cx0) & (X < cx1) & (Y > cy0) & (Y < ridge(X) + 0.03)
    bv, bu = (Y - cy0) * H, (X - cx0) * W
    br = np.floor(bv / 26)
    mort = (bv % 26 < 3) | ((bu + (br % 2) * 32) % 64 < 3)
    brick = mix(rgb("4a3040"), rgb("6a4450"), lattice(np.floor((bu + (br % 2) * 32) / 64), br, 3))
    side = 0.55 + 0.75 * step(cx0, cx1, X)
    img = mix(img, mix(brick, np.broadcast_to(rgb("2a2238"), img.shape), mort * 0.8) * side[..., None], ch)
    cap = (X > cx0 - 0.012) & (X < cx1 + 0.012) & (Y > cy0 - 0.026) & (Y < cy0 + 0.004)
    img = mix(img, mix(rgb("5a4a64"), rgb("8a86ac"), step(cy0, cy0 - 0.026, Y)), cap)

    def cat(d, w, h):
        s = h * 0.0088
        ox, oy = w * 0.655, h * (cy0 - 0.024)
        P = lambda pts: [(ox + a * s, oy + b * s) for a, b in pts]
        E = lambda x, y, rx, ry: d.ellipse([ox + (x - rx) * s, oy + (y - ry) * s, ox + (x + rx) * s, oy + (y + ry) * s], fill=255)
        E(0, -9.5, 8.6, 10)
        E(0, -17, 6.4, 9)
        E(-6, -2.8, 5, 3.2)
        E(6, -2.8, 5, 3.2)
        E(0, -29, 7.4, 6.4)
        d.polygon(P([(-7.2, -30), (-6.6, -39.5), (-1.0, -34.2)]), fill=255)
        d.polygon(P([(7.2, -30), (6.6, -39.5), (1.0, -34.2)]), fill=255)
        last = None
        for i in range(60):                                    # the tail, over the chimney's edge
            t = i / 59
            x, y = 7 + 11 * t + 2.5 * math.sin(t * 5), -2.4 + 21 * t ** 1.6 - 1.5 * math.sin(t * 3)
            E(x, y, 1.9 - 0.5 * t, 1.9 - 0.5 * t)
    m = drawn(cat, 2)
    rim = np.clip(blur(m, 5) * 0 + m - np.roll(np.roll(m, 5, 0), 0, 1), 0, 1)
    img = mix(img, np.broadcast_to(rgb("0d0d14"), img.shape), m)
    edge = np.clip(m - blur(m, 4), 0, 1) * 2
    img = mix(img, np.broadcast_to(rgb("9aa8e0"), img.shape), np.clip(edge * step(0.80, 0.30, Y), 0, 1) * 0.55 * m)
    finish(img, path, glow=0.45, grain=0.006)


def first_light(path):
    """Sheets of frosted glass, the first colours of the day behind them."""
    X, Y = grid()
    ax = W / H
    u, v = X * ax, Y
    w1, w2 = fbm(u * 0.9 + 3, v * 0.9, 3, 4), fbm(u * 0.8 + 9, v * 0.8 + 5, 3, 8)
    t = np.clip(0.95 * v - 0.25 * (u - 0.6) + 0.7 * (w1 - 0.5), 0, 1)
    img = ramp([(0, "9cc0fa"), (0.30, "c4d8ff"), (0.55, "f4dcf2"), (0.78, "ffc0cc"), (1, "ffa8a0")], t)
    for bx, by, q, tone, k in ((0.20, 0.16, 0.42, "8ab8ff", 0.65), (1.10, 0.86, 0.45, "ffb08c", 0.7), (0.98, 0.24, 0.34, "d4b8ff", 0.65), (0.26, 0.92, 0.36, "9ce4e4", 0.6)):
        img = mix(img, np.broadcast_to(rgb(tone), img.shape), np.exp(-(np.hypot(u - bx, v - by + 0.3 * (w2 - 0.5)) / q) ** 2) * k)
    turn = -0.42
    a, b = u * math.cos(turn) - v * math.sin(turn), u * math.sin(turn) + v * math.cos(turn)
    for pos, bow, lift in ((0.02, 0.10, 0.20), (0.24, -0.08, 0.17), (0.46, 0.11, 0.16), (0.70, -0.06, 0.15)):
        d = b - pos - bow * np.sin(a * 1.7 + pos * 9) + 0.10
        pane = step(-0.0008, 0.0008, d)
        shadow = np.exp(-np.maximum(-d, 0) / 0.045) * (d < 0)
        img = img * (1 - 0.10 * shadow)[..., None]
        img = mix(img, np.ones_like(img), pane * lift * np.exp(-np.maximum(d, 0) / 0.42))
        img = mix(img, np.ones_like(img), np.exp(-np.abs(d - 0.0018) * H / 2.4) * 0.8)
    finish(img, path, grain=0.005)


def christmas_eve(path):
    """A village in the snow, lights in its windows, a tree in the middle."""
    X, Y = grid()
    ax = W / H
    img = ramp([(0, "060c26"), (0.45, "152452"), (0.72, "3a4a84"), (0.85, "6a70a4")], Y)
    star_field(img, 1300, 8, 0.6, 0.15)
    r = np.hypot((X - 0.20) * ax, Y - 0.17)
    img += (np.exp(-(r / 0.24) ** 1.2) * 0.30)[..., None] * rgb("c8d4ff")
    img = mix(img, rgb("fff8e4") * 1.2 * np.ones_like(img), step(0.0462, 0.0448, r))
    cols = np.arange(W) / W
    line = lambda y0, amp, q, seed: y0 - amp * (fbm(cols * q, 0 * cols, 5, seed) - 0.5) * 2

    def drift(top, hi, lo, deep):
        d = Y - top[None, :]
        lump = fbm(X * 9, Y * 26, 4, int(deep * 100)) - 0.5
        img[:] = mix(img, ramp([(0, hi), (1, lo)], np.clip(d / deep + lump * 0.25, 0, 1)), step(-0.0008, 0.0008, d))
    drift(line(0.60, 0.13, 2.4, 5), "7c8cc0", "4a5890", 0.18)
    firs(img, 0.645, "1a2a52", 26, 0.075, seed=12)
    drift(line(0.665, 0.030, 3.0, 9), "a4b2dc", "6474ac", 0.14)
    rng = np.random.default_rng(17)
    glow = np.zeros((H, W, 3), F)

    def paint(fn, tone, dim=1.0):
        a = drawn(fn)
        img[:] = mix(img, rgb(tone) * dim * np.ones(3, F), a)
        return a

    def light(fn, tone, spread, power):
        a = drawn(fn)
        img[:] = mix(img, rgb(tone) * 1.25 * np.ones(3, F), a)
        g = blur(a[::4, ::4], spread / 4).repeat(4, 0).repeat(4, 1)[:H, :W]
        glow[:] += g[..., None] * rgb(tone) * power

    def house(x, y, s, wall, church=False):                 # x, y: the middle of its foot; s: its width, all in heights
        x0, x1, h_ = (x - s / 2) * H, (x + s / 2) * H, s * 0.62 * H
        yb = y * H
        yt = yb - h_
        pk = yt - s * 0.52 * H
        mid = (x0 + x1) / 2
        o = s * 0.09 * H
        paint(lambda d, *_: d.rectangle([x0, yt, x1, yb], fill=255), wall)
        paint(lambda d, *_: d.polygon([(x0, yt + 1), (mid, pk + o), (x1, yt + 1)], fill=255), wall, 1.1)
        if not church:
            cx = x0 + (x1 - x0) * 0.74
            paint(lambda d, *_: d.rectangle([cx, pk + o * 0.8, cx + o * 1.5, yt], fill=255), "3a2830")
            paint(lambda d, *_: d.rounded_rectangle([cx - 3, pk + o * 0.35, cx + o * 1.5 + 3, pk + o * 1.0], 5, fill=255), "eef2ff")
        paint(lambda d, *_: d.polygon([(x0 - o, yt + o * 0.7), (mid, pk), (x1 + o, yt + o * 0.7), (x1 + o, yt - o * 0.15), (mid, pk - o * 1.15), (x0 - o, yt - o * 0.15)], fill=255), "e4ebfc")
        w_ = (x1 - x0)
        wins = [(0.16, 0.30), (0.62, 0.30)] if s < 0.10 else [(0.10, 0.28), (0.40, 0.28), (0.70, 0.28)]
        light(lambda d, *_: [d.rectangle([x0 + w_ * a, yt + h_ * b, x0 + w_ * (a + 0.20), yt + h_ * (b + 0.36)], fill=255) for a, b in wins], "ffc45c", 22, 0.9)
        light(lambda d, *_: d.ellipse([mid - w_ * 0.07, yt - w_ * 0.20, mid + w_ * 0.07, yt - w_ * 0.06], fill=255), "ffc45c", 14, 0.6)
        paint(lambda d, *_: [(d.line([(x0 + w_ * (a + 0.10), yt + h_ * b), (x0 + w_ * (a + 0.10), yt + h_ * (b + 0.36))], fill=255, width=2), d.line([(x0 + w_ * a, yt + h_ * (b + 0.18)), (x0 + w_ * (a + 0.20), yt + h_ * (b + 0.18))], fill=255, width=2)) for a, b in wins], "5a3418")
        paint(lambda d, *_: [d.rectangle([x0 + w_ * a - 3, yt + h_ * (b + 0.36), x0 + w_ * (a + 0.20) + 3, yt + h_ * (b + 0.36) + 6], fill=255) for a, b in wins], "eef2ff")
    # the church, then the houses, those farther first
    cx, cy, cs = 0.80 * ax, 0.728, 0.060
    paint(lambda d, *_: d.rectangle([(cx - cs / 2) * H, (cy - 0.20) * H, (cx + cs / 2) * H, cy * H], fill=255), "4c4c68")
    paint(lambda d, *_: d.polygon([((cx - cs * 0.62) * H, (cy - 0.198) * H), (cx * H, (cy - 0.345) * H), ((cx + cs * 0.62) * H, (cy - 0.198) * H)], fill=255), "dbe4fa")
    light(lambda d, *_: d.ellipse([(cx - 0.012) * H, (cy - 0.172) * H, (cx + 0.012) * H, (cy - 0.148) * H], fill=255), "ffe08c", 20, 0.8)
    light(lambda d, *_: d.rounded_rectangle([(cx - 0.009) * H, (cy - 0.12) * H, (cx + 0.009) * H, (cy - 0.06) * H], 16, fill=255), "ffb84c", 24, 0.9)
    for x, y, s, wall in ((0.10, 0.725, 0.090, "5c3a40"), (0.215, 0.722, 0.078, "44506c"), (0.335, 0.728, 0.088, "6a4636"), (0.62, 0.726, 0.084, "4a4a66"), (0.905, 0.735, 0.105, "643c3c")):
        house(x * ax, y, s, wall)
    drift(line(0.742, 0.016, 3.5, 21), "cdd8f4", "8c9ccc", 0.16)
    for x, y, s, wall in ((0.045, 0.835, 0.150, "704038"), (0.225, 0.850, 0.135, "4c5470"), (0.80, 0.850, 0.150, "74483a"), (0.965, 0.840, 0.135, "4a5670")):
        house(x * ax, y, s, wall)
    drift(line(0.862, 0.018, 2.8, 33), "eef3ff", "a4b4e0", 0.20)
    # the tree
    tx, tb, tt = 0.52 * ax, 0.905, 0.455
    m = Image.new("L", (W, H))
    fir(ImageDraw.Draw(m), np.random.default_rng(3), tx * H, tb * H, (tb - tt) * H, broad=1.75)
    a = np.asarray(m.filter(ImageFilter.MaxFilter(5)), F) / 255
    img[:] = mix(img, mix(rgb("0f3a2a"), rgb("2a6a48"), fbm(X * 60, Y * 60, 3, 2)), a)
    n1 = np.roll(a, 7, 0)
    snow = np.clip(a - n1, 0, 1) + a * step(0.60, 0.72, fbm(X * 30, Y * 46, 4, 44)) * 0.55
    img[:] = mix(img, np.broadcast_to(rgb("e6eefc"), img.shape), np.clip(snow, 0, 1) * 0.85)
    tones = ["ff5a4c", "ffd04c", "5cd0ff", "7cf080", "ff8ce0"]
    pts = [[] for _ in tones]
    for i in range(170):
        t = 0.06 + 0.88 * rng.random() ** 0.7
        y = tt + (tb - tt) * t
        x = tx + (rng.random() * 2 - 1) * (tb - tt) * 0.33 * t ** 0.85
        if a[min(int(y * H), H - 1), min(int(x * H), W - 1)] > 0.5:
            pts[i % 5].append((x * H, y * H))
    for tone, ps in zip(tones, pts):
        light(lambda d, *_: [d.ellipse([x - 6, y - 6, x + 6, y + 6], fill=255) for x, y in ps], tone, 15, 1.5)

    def star(d, *_):
        d.polygon([((tx + (0.024 if k % 2 == 0 else 0.010) * math.sin(k * math.pi / 5)) * H, (tt - 0.008 - (0.024 if k % 2 == 0 else 0.010) * math.cos(k * math.pi / 5)) * H) for k in range(10)], fill=255)
    light(star, "ffe88c", 34, 2.4)
    img += glow
    lit = np.exp(-(((X * ax - tx) / 0.26) ** 2 + ((Y - 0.93) / 0.055) ** 2))
    img += (lit * (Y > 0.88) * 0.20)[..., None] * rgb("ffc070")
    k = 1500                                                 # it is snowing
    im = Image.new("L", (W, H))
    d = ImageDraw.Draw(im)
    for _ in range(k):
        x, y, q = rng.random() * W, rng.random() * H, 1.0 + 3.6 * rng.random() ** 3
        d.ellipse([x - q, y - q, x + q, y + q], fill=int(90 + 150 * rng.random()))
    img = mix(img, np.ones_like(img), np.asarray(im.filter(ImageFilter.GaussianBlur(0.8)), F) / 255 * 0.85)
    finish(img, path, glow=0.45, grain=0.005)


def current(path, deep, mid, light, seed=0.0):
    """Sheets of light that flow across the screen, for the Glass themes."""
    X, Y = np.meshgrid(np.linspace(0, 1, W, dtype=F), np.linspace(0, 1, H, dtype=F))
    d = np.clip(np.hypot((X - 0.62) * 1.15, Y - 0.46) / 0.95, 0, 1)
    d = d * d * (3 - 2 * d)
    img = mix(rgb(mid) * np.ones((H, W, 3), F), rgb(deep), d)
    sheets = [                              # height at the left, slope, bend, waves, how broad, how strong, up or down
        (0.86, -0.72, 0.42, 0.9, 0.55, 0.30, 1), (0.98, -0.60, 0.30, 1.3, 0.40, 0.34, 1),
        (0.40, 0.42, -0.62, 0.8, 0.46, 0.22, -1), (0.70, -0.20, -0.34, 1.1, 0.30, 0.40, 1),
        (0.62, -0.30, -0.22, 1.2, 0.16, 0.42, 1), (0.18, 0.30, 0.30, 0.7, 0.60, 0.16, -1),
    ]
    for i, (y0, slope, bend, waves, broad, power, way) in enumerate(sheets):
        c = y0 + slope * X + bend * X * X + 0.055 * np.sin((X * waves + seed + i * 0.37) * 2 * np.pi)
        w = broad * (0.45 + 0.75 * X)
        t = (Y - c) * way
        body = np.where(t > 0, np.exp(-t / (w * 0.42)), 0) * step(0, 0.0022, t)       # a clean edge, fading behind it
        rim = np.exp(-(np.abs(t) / 0.0035) ** 1.2) * 0.42 + np.exp(-np.abs(t) / 0.020) * 0.10
        shine = 0.40 + 0.60 * np.exp(-((X - 0.60 - 0.06 * i) / 0.36) ** 2)
        img = mix(img, rgb(light), np.clip(body * power * shine, 0, 1))
        img = mix(img, np.ones(3, F), np.clip(rim * power * shine * 1.5, 0, 1))
    finish(img, path, glow=0.18, grain=0.004)


def blue_current(path):
    current(path, "0b3f92", "3f8fe0", "bfe2ff")


def silver_current(path):
    current(path, "4d5868", "98a6b8", "f0f5fb", 0.21)


def laid(path, back, layers, shade, rim, lit):
    """Smooth sheets lying one over another, each with a lit edge and a soft shadow on what is behind it (2.0)."""
    w, h = W // 2, H // 2
    X, Y = np.meshgrid(np.linspace(0, 1, w), np.linspace(0, 1, h))
    rg = np.random.default_rng(4)

    def ramp(t, cs):
        t = np.clip(t, 0, 1) * (len(cs) - 1)
        i = np.minimum(t.astype(int), len(cs) - 2)
        f = (t - i)[..., None]
        c = np.array(cs, float)
        return c[i] * (1 - f) + c[i + 1] * f

    img = ramp(X * .45 + Y * .55, back)
    for (height, swing, waves, start, slope), cs in layers:
        edge = (height + slope * (X - .5) + swing * np.sin(2 * np.pi * (waves * X + start))
                + swing * .35 * np.sin(2 * np.pi * (waves * 2.1 * X + start * 1.7 + .2)))
        d = (Y - edge) * 1024
        img = img * (1 - (np.exp(-np.maximum(-d, 0) / 70.) * (d < 0) * shade)[..., None])
        cover = np.clip(d * h / 1024 + .5, 0, 1)[..., None]
        t = np.clip(d / 1024 * 1.7 + .28 * X + .10 * np.sin(2 * np.pi * (X * .8 + start) + d / 160.), 0, 1)
        c = ramp(t, cs)
        c = c + (np.array(lit) - c) * (np.exp(-np.maximum(d, 0) / 3.) * rim + np.exp(-np.maximum(d, 0) / 46.) * rim * .35)[..., None]
        img = img * (1 - cover) + c * cover
    img = img + rg.normal(0, 1.1, img.shape[:2])[..., None] + rg.uniform(-.5, .5, img.shape)
    Image.fromarray(np.clip(img, 0, 255).astype("u1")).save(path, quality=90, subsampling=0, optimize=True)


def porcelain(path):
    laid(path, [(236, 241, 252), (214, 226, 250), (226, 214, 248)], [
        ((.46, .10, .55, .10, -.30), [(206, 222, 252), (170, 188, 246), (150, 150, 236)]),
        ((.62, .09, .60, .42, -.20), [(255, 226, 214), (250, 186, 196), (214, 150, 226)]),
        ((.78, .08, .50, .72, -.16), [(196, 180, 250), (132, 116, 226), (96, 82, 200)]),
        ((.95, .05, .60, .20, -.10), [(120, 104, 220), (80, 66, 184), (60, 48, 150)])], .16, .85, (255, 255, 255))


def nocturne(path):
    laid(path, [(16, 12, 44), (38, 24, 92), (84, 30, 120)], [
        ((.34, .12, .50, .15, .28), [(58, 38, 150), (40, 26, 110), (20, 14, 64)]),
        ((.55, .11, .55, .50, .22), [(206, 58, 150), (112, 38, 150), (36, 22, 96)]),
        ((.72, .09, .60, .85, .14), [(44, 120, 220), (48, 60, 180), (24, 18, 84)]),
        ((.92, .06, .50, .30, .08), [(40, 24, 110), (20, 14, 64), (10, 8, 34)])], .42, .6, (190, 200, 255))


PICTURES = {
    "Porcelain": porcelain, "Nocturne": nocturne,
    "Blue Current": blue_current, "Silver Current": silver_current,
    "Ninefold": ninefold,
    "Platinum Arc": platinum_arc, "Blue Horizons": blue_horizons, "Autumn Woodland": autumn_woodland,
    "Desert Light": desert_light, "Lavender Flow": lavender_flow, "Glass Tides": glass_tides,
    "Coastal Dusk": coastal_dusk, "Mountain Mist": mountain_mist, "Aurora Night": aurora_night,
    "Midnight Water": midnight_water,
    "Deco Sunburst": deco_sunburst, "Neon Sunset": neon_sunset, "Walnut Boards": walnut_boards,
    "Saturday Night": saturday_night, "Cherry Blossom": cherry_blossom, "Edwin's Rooftop": edwins_rooftop,
    "First Light": first_light, "Christmas Eve": christmas_eve,
}


def one(job):
    global W, H
    name, out, w, h = job
    W, H = w * 2, h * 2
    path = os.path.join(out, name + ".jpg")
    PICTURES[name](path)
    return "%s: %d KB" % (path, os.path.getsize(path) // 1024)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--size", default="1024x768")
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    a = ap.parse_args()
    w, h = map(int, a.size.split("x"))
    os.makedirs(a.out, exist_ok=True)
    names = [n for n in a.only.split(",") if n] or list(PICTURES)
    with ProcessPoolExecutor(a.jobs) as ex:
        for said in ex.map(one, [(n, a.out, w, h) for n in names]):
            print(said, flush=True)
