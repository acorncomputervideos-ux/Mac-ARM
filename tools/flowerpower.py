#!/usr/bin/env python3
"""Draws "Flower Power.jpg", an original 1960s-style desktop picture:
bold flat daisies with rounded petals, scattered and overlapping.

    python3 tools/flowerpower.py OUT.jpg [WIDTH HEIGHT]

Deterministic (fixed seed), drawn at 2x and scaled down for smooth edges.
"""
import math, random, sys
from PIL import Image, ImageDraw, ImageFilter

out = sys.argv[1]
W, H = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 3 else (1920, 1080)
S = 2
rnd = random.Random(1969)

BG = (250, 244, 228)
PALETTE = [  # (petal, centre)
    ((236, 64, 122), (255, 213, 79)),
    ((255, 112, 67), (255, 241, 118)),
    ((255, 202, 40), (239, 108, 0)),
    ((124, 179, 66), (255, 235, 59)),
    ((38, 166, 154), (255, 112, 67)),
    ((126, 87, 194), (255, 202, 40)),
    ((66, 165, 245), (255, 255, 255)),
    ((255, 255, 255), (236, 64, 122)),
]

img = Image.new("RGB", (W * S, H * S), BG)
shadow = Image.new("L", img.size, 0)


def flower(d, cx, cy, r, petals, rot, petal, centre, sd):
    pr = r * 1.7 / petals + r * 0.12            # petal radius: touching, not merged
    edge = tuple(max(0, c - 28) for c in petal) if isinstance(petal, tuple) else petal
    w = max(2, int(r * 0.025))
    for i in range(petals):
        a = rot + i * 2 * math.pi / petals
        px, py = cx + math.cos(a) * (r - pr), cy + math.sin(a) * (r - pr)
        d.ellipse((px - pr, py - pr, px + pr, py + pr), fill=petal, outline=edge, width=w)
        sd.ellipse((px - pr, py - pr, px + pr, py + pr), fill=90)
    cr = r * 0.3
    d.ellipse((cx - cr, cy - cr, cx + cr, cy + cr), fill=centre)
    ring = tuple(max(0, c - 40) for c in centre) if isinstance(centre, tuple) else centre
    d.ellipse((cx - cr * 0.55, cy - cr * 0.55, cx + cr * 0.55, cy + cr * 0.55), outline=ring, width=max(2, int(r * 0.04)))


# Big flowers first, small ones on top; a loose grid with jitter keeps them spread.
layers = [(250, 6), (160, 11), (90, 22)]
for size, n in layers:
    layer = Image.new("RGB", img.size)
    mask = Image.new("L", img.size, 0)
    sh = Image.new("L", img.size, 0)
    d, m, sd = ImageDraw.Draw(layer), ImageDraw.Draw(mask), ImageDraw.Draw(sh)
    cols = max(1, round(math.sqrt(n * W / H)))
    rows = math.ceil(n / cols)
    for k in range(n):
        gx, gy = k % cols, k // cols
        cx = (gx + 0.5 + rnd.uniform(-0.45, 0.45)) * W * S / cols
        cy = (gy + 0.5 + rnd.uniform(-0.45, 0.45)) * H * S / rows
        r = size * S * rnd.uniform(0.8, 1.2) * W / 1920
        petals = rnd.choice([5, 6, 7, 8])
        petal, centre = rnd.choice(PALETTE)
        rot = rnd.uniform(0, math.pi)
        flower(d, cx, cy, r, petals, rot, petal, centre, sd)
        flower(m, cx, cy, r, petals, rot, 255, 255, ImageDraw.Draw(Image.new("L", (1, 1))))
    # soft drop shadow under this layer
    sh = sh.filter(ImageFilter.GaussianBlur(12 * S)).transform(img.size, Image.AFFINE, (1, 0, -6 * S, 0, 1, -8 * S))
    img.paste((120, 90, 60), (0, 0), sh.point(lambda v: v * 45 // 90))
    img.paste(layer, (0, 0), mask)

img = img.resize((W, H), Image.LANCZOS)
img.save(out, "JPEG", quality=88, optimize=True)
print(out, W, H)
