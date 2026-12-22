#!/usr/bin/env python3
"""Draws Ninefold's desktop pictures (0.91), all from code: mountains, dunes,
coasts and seas from a small terrain renderer, a wood from drawn trees, and
folds of silk, glass and metal. No photographs or anyone else's artwork.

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


def fir(d, rng, x, foot, tall, fill=255):
    """One fir: boughs that widen downwards, ragged at the tips."""
    n = int(max(7, min(26, tall / 9)))
    wide = tall * (0.17 + 0.06 * rng.random())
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


PICTURES = {
    "Ninefold": ninefold,
    "Platinum Arc": platinum_arc, "Blue Horizons": blue_horizons, "Autumn Woodland": autumn_woodland,
    "Desert Light": desert_light, "Lavender Flow": lavender_flow, "Glass Tides": glass_tides,
    "Coastal Dusk": coastal_dusk, "Mountain Mist": mountain_mist, "Aurora Night": aurora_night,
    "Midnight Water": midnight_water,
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
