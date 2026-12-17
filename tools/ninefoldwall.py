#!/usr/bin/env python3
"""Draws "Ninefold.jpg", the default desktop picture: the Ninefold OS logo
on a soft lavender ground crossed by folds of paper, edged with the
wordmark's indigo-to-amber colours.

    python3 tools/ninefoldwall.py OUT.jpg [WIDTH HEIGHT]

The background is drawn from code (deterministic); the logo is the
owner-supplied art/brand/Ninefold_OS_Logo_transparent_1024px.png (see
art/brand/README.md). Drawn at 2x and scaled down for smooth edges.
"""
import math, os, random, sys
from PIL import Image, ImageDraw, ImageFilter

out = sys.argv[1]
W, H = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 3 else (1024, 768)
S = 2
SW, SH = W * S, H * S
LOGO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "brand",
                    "Ninefold_OS_Logo_transparent_1024px.png")


def lerp(a, b, t):
    return tuple(int(round(x + (y - x) * t)) for x, y in zip(a, b))


def ramp(stops, t):
    t = min(1.0, max(0.0, t))
    for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
        if t <= t1:
            return lerp(c0, c1, (t - t0) / (t1 - t0) if t1 > t0 else 0)
    return stops[-1][1]


# ---- ground: light at the top centre, lavender towards the corners ----
TOP, MID, EDGE = (250, 248, 255), (228, 224, 246), (196, 188, 232)
small = Image.new("RGB", (W // 4, H // 4))
px = small.load()
for y in range(small.height):
    for x in range(small.width):
        dx = (x / small.width - 0.5) * 1.25
        dy = y / small.height - 0.30
        r = math.hypot(dx, dy)
        px[x, y] = ramp([(0, TOP), (0.45, MID), (1.0, EDGE)], r)
img = small.resize((SW, SH), Image.BICUBIC).convert("RGBA")


# ---- folds: broad curves sweeping up from the lower left ----
def band_points(y0, y1, bow, lift):
    """The upper edge of a fold: a curve from the left edge to the right."""
    pts = []
    for i in range(201):
        t = i / 200
        x = t * SW
        y = (y0 + (y1 - y0) * t - bow * math.sin(math.pi * t) - lift * t * t) * SH
        pts.append((x, y))
    return pts


def fold(edge, fill_top, fill_bottom, shadow_alpha, rim):
    global img
    poly = edge + [(SW, SH), (0, SH)]
    mask = Image.new("L", (SW, SH), 0)
    ImageDraw.Draw(mask).polygon(poly, fill=255)
    # its shadow on what lies behind, cast upwards like a lifted sheet
    sh = mask.filter(ImageFilter.GaussianBlur(18 * S))
    sh = sh.transform(sh.size, Image.AFFINE, (1, 0, 0, 0, 1, 10 * S))
    dark = Image.new("RGBA", (SW, SH), (80, 50, 150, 0))
    dark.putalpha(sh.point(lambda v: v * shadow_alpha // 255))
    img = Image.alpha_composite(img, dark)
    # the sheet: a vertical blend from its edge down
    top = min(y for _, y in edge)
    sheet = Image.new("RGBA", (1, SH))
    for y in range(SH):
        t = (y - top) / max(1, SH - top)
        sheet.putpixel((0, y), lerp(fill_top, fill_bottom, max(0.0, t)) + (255,))
    sheet = sheet.resize((SW, SH))
    img.paste(sheet, (0, 0), mask)
    # a light rim along the fold, as where paper bends
    if rim:
        r = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
        ImageDraw.Draw(r).line(edge, fill=rim, width=3 * S)
        img = Image.alpha_composite(img, r.filter(ImageFilter.GaussianBlur(1.2 * S)))


fold(band_points(0.92, 0.60, 0.10, 0.06), (234, 228, 252), (212, 202, 244), 45, (255, 255, 255, 200))
fold(band_points(0.97, 0.66, 0.12, 0.05), (178, 158, 232), (120, 86, 196), 90, (236, 226, 255, 170))
fold(band_points(1.06, 0.80, 0.10, 0.04), (98, 58, 170), (52, 26, 104), 110, None)

# ---- the wordmark's colours as a thin ribbon along the last fold ----
edge = band_points(1.06, 0.80, 0.10, 0.04)
ribbon = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
rd = ImageDraw.Draw(ribbon)
BAR = [(0, (92, 58, 190)), (0.5, (214, 64, 160)), (1.0, (248, 196, 64))]
for (x0, y0), (x1, y1) in zip(edge, edge[1:]):
    t = x0 / SW
    rd.line([(x0, y0 - 2 * S), (x1, y1 - 2 * S)], fill=ramp(BAR, t) + (255,), width=5 * S)
img = Image.alpha_composite(img, ribbon.filter(ImageFilter.GaussianBlur(0.8 * S)))

# ---- the logo, a little above the middle, on a soft light ----
logo = Image.open(LOGO).convert("RGBA")
logo = logo.crop(logo.getbbox())
lw = int(SW * 0.40)
lh = int(logo.height * lw / logo.width)
logo = logo.resize((lw, lh), Image.LANCZOS)
lx, ly = (SW - lw) // 2, int(SH * 0.37) - lh // 2
glow = Image.new("L", (SW, SH), 0)
gd = ImageDraw.Draw(glow)
gx, gy = SW // 2, ly + lh * 0.42
gd.ellipse((gx - lw * 0.75, gy - lh * 0.75, gx + lw * 0.75, gy + lh * 0.75), fill=150)
glow = glow.filter(ImageFilter.GaussianBlur(70 * S))
light = Image.new("RGBA", (SW, SH), (255, 255, 255, 0))
light.putalpha(glow)
img = Image.alpha_composite(img, light)
img.alpha_composite(logo, (lx, ly))

# ---- a whisper of grain, so the JPEG doesn't band ----
img = img.convert("RGB").resize((W, H), Image.LANCZOS)
rnd = random.Random(9)
noise = Image.new("L", (W, H))
noise.putdata([128 + rnd.randint(-3, 3) for _ in range(W * H)])
px = img.load()
nd = noise.load()
for y in range(H):
    for x in range(W):
        n = nd[x, y] - 128
        px[x, y] = tuple(min(255, max(0, c + n)) for c in px[x, y])
img.save(out, "JPEG", quality=90, optimize=True)
print(out, W, H)
