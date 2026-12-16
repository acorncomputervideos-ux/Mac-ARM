#!/usr/bin/env python3
"""Mugshot's face parts, cut from the face-kit sheet the user drew up
(apps/mugshot/kit.png: a police e-fit sheet of face shapes, haircuts, eyes,
eyebrows, noses, mouths, ears, facial hair, glasses and extra features).

    python3 tools/mugkit.py apps/mugshot/kit.png apps/mugshot/parts.dat [preview.png]

Each part is cut from its box on the sheet, its paper taken away, scaled to
fit one head, and dithered to one bit (Atkinson's dither, as on a
black-and-white Mac). Most parts also get a mask, the shape they cover, so
a haircut hides the top of the head under it. The build does not run this
(it needs numpy and Pillow): parts.dat is kept in the tree.

The picture is 280 x 404. 'MGPT' resource IDs: category * 1000 + style * 10
(style 0 is "none" where a part can be left out). Data, big-endian: top,
left, height, width, flags (1: no mask stored, the bitmap is its own
mask), then each row of the bitmap and of the mask, (width + 7) / 8 bytes,
PackBits-compressed row by row.
"""
import struct
import sys

import numpy as np
from PIL import Image, ImageFilter

W, H = 280, 404
CX = 140

# the categories, as the application numbers them
C_FACE, C_HAIR, C_EARS, C_BROWS, C_EYES, C_NOSE, C_MOUTH, C_FHAIR, C_GLASSES, C_EXTRAS = range(10)


def row(xs, y0, y1):
    return [(a, y0, b, y1) for a, b in xs]


# where each part is on the sheet (x0, y0, x1, y1)
CELLS = {
    C_FACE: row([(396, 486), (487, 576), (577, 666), (667, 755), (756, 846), (847, 937)], 58, 194),
    C_HAIR: [(962, 50, 1084, 134), (1090, 46, 1226, 134), (1234, 30, 1370, 134), (1376, 30, 1512, 134)] +
            row([(962, 1090), (1092, 1226), (1234, 1370), (1376, 1512)], 138, 226),
    C_EYES: [b for y0, y1 in ((272, 337), (342, 406), (412, 478))
             for b in row([(406, 536), (544, 670), (686, 806), (812, 934)], y0, y1)],
    C_BROWS: [b for y0, y1 in ((268, 326), (338, 398), (412, 474))
              for b in row([(964, 1098), (1102, 1238), (1240, 1384), (1384, 1516)], y0, y1)],
    C_NOSE: [b for y0, y1 in ((527, 601), (601, 683))
             for b in row([(408, 492), (510, 594), (614, 704), (720, 810), (828, 920)], y0, y1)],
    C_MOUTH: [b for y0, y1 in ((532, 596), (604, 680))
              for b in row([(958, 1094), (1098, 1234), (1242, 1378), (1384, 1514)], y0, y1)],
    C_EARS: row([(404, 468), (469, 532), (533, 598), (598, 664)], 740, 854),
    C_FHAIR: row([(684, 790), (792, 892), (894, 994), (994, 1092)], 734, 792) +
             row([(680, 790), (790, 892), (894, 994), (994, 1092)], 794, 873),
    C_GLASSES: row([(1112, 1250), (1250, 1384), (1384, 1518)], 738, 800) +
               row([(1112, 1250), (1250, 1384), (1384, 1518)], 800, 862),
    C_EXTRAS: row([(424, 578), (598, 724), (746, 794), (814, 892), (930, 990), (1020, 1104), (1124, 1236)], 918, 1000) +
              [(1276, 893, 1352, 1000), (1384, 918, 1494, 1000)],
}

# how each kind of part is scaled and where it goes: scale, the point of the
# part (fx, fy as fractions of its inked box) and where that lands on the
# picture; mask: how it covers what is under it
EYE_Y = 156
ZOOM, ZOOM_EYE_Y = 1.12, 164     # the whole face, made bigger about the eyes and moved down
# how far each part goes up the head from where the kit's grid puts it:
# the features sit higher than the grid had them, the mouth most, so the
# forehead is shorter and the chin has room
LIFT = {C_HAIR: 8, C_EARS: 14, C_BROWS: 14, C_EYES: 14, C_GLASSES: 14, C_EXTRAS: 14,
        C_NOSE: 18, C_MOUTH: 24, C_FHAIR: 24}
PLACE = {
    C_FACE: dict(scale=2.05, at=(CX, 34), anchor=(0.5, 0.0), mask="fill"),
    C_HAIR: dict(scale=1.55, at=(CX, 18), anchor=(0.5, 0.0), mask="solid"),
    C_EARS: dict(scale=0.62, at=(CX + 80, EYE_Y + 20), anchor=(0.5, 0.5), mask="fill", both=True),
    C_BROWS: dict(scale=0.42, at=(CX + 31, EYE_Y - 20), anchor=(0.5, 0.5), mask="ink", both=True),
    C_EYES: dict(scale=0.47, at=(CX + 31, EYE_Y), anchor=(0.5, 0.5), mask="ink", both=True, tone=1.5),
    C_NOSE: dict(scale=0.62, at=(CX, EYE_Y + 52), anchor=(0.5, 1.0), mask="ink"),
    C_MOUTH: dict(scale=0.5, at=(CX, EYE_Y + 80), anchor=(0.5, 0.5), mask="ink"),
    C_FHAIR: dict(scale=0.8, at=(CX, EYE_Y + 58), anchor=(0.5, 0.0), mask="solid"),
    C_GLASSES: dict(scale=1.12, at=(CX, EYE_Y + 2), anchor=(0.5, 0.5), mask="ink"),
    C_EXTRAS: dict(scale=0.7, at=(CX, EYE_Y), anchor=(0.5, 0.5), mask="ink"),
}
# parts that need their own place or size
OWN = {
    (C_FHAIR, 5): dict(scale=1.05),                          # beards: wider than a moustache
    (C_FHAIR, 6): dict(scale=1.35, at=(CX, EYE_Y + 40)),
    (C_FHAIR, 7): dict(scale=1.5, at=(CX, EYE_Y + 23)),     # mutton chops: up only as far as the eyes
    (C_EXTRAS, 0): dict(at=(CX, EYE_Y - 52), scale=0.62),    # forehead lines
    (C_EXTRAS, 1): dict(at=(CX, EYE_Y + 40), scale=0.8),     # freckles
    (C_EXTRAS, 2): dict(at=(CX - 36, EYE_Y + 66), scale=0.4),  # a mole
    (C_EXTRAS, 3): dict(at=(CX + 46, EYE_Y + 50), scale=0.55),  # a stitched scar
    (C_EXTRAS, 4): dict(at=(CX - 44, EYE_Y + 44), scale=0.6),   # a scar
    (C_EXTRAS, 5): dict(at=(CX + 60, EYE_Y + 4), scale=0.5, both=True),   # crow's feet
    (C_EXTRAS, 6): dict(at=(CX + 40, EYE_Y + 46), scale=0.45, mask="fill"),  # a plaster
    (C_EXTRAS, 7): dict(at=(CX + 42, EYE_Y + 8), scale=0.5),    # a black eye
    (C_EXTRAS, 8): dict(at=(CX + 34, EYE_Y + 16), scale=0.32, both=True),  # bags under the eyes
}


def darkness(sheet, box):
    """the drawing in a box as darkness, 0 for the paper and 1 for black"""
    g = np.asarray(sheet.crop(box).convert("L"), np.float32)
    paper = np.asarray(sheet.crop(box).convert("L").filter(ImageFilter.MaxFilter(15)).filter(ImageFilter.GaussianBlur(8)),
                       np.float32)
    ink = np.percentile(g, 0.5)
    d = np.clip((paper - g) / np.maximum(paper - ink, 30), 0, 1)
    return np.clip((d - 0.14) / 0.86, 0, 1)                  # the paper's grain goes


def earless(d):
    """a face outline without the little ears the sheet drew on it. Down
    each side, the ear is where the head's silhouette jumps outwards (its
    top) and back in (its lobe); between the two everything outside a
    straight cheek line goes, and the line is drawn instead. The Ears part
    takes their place."""
    d = d.copy()
    h, w = d.shape
    for flip in (False, True):
        e = d[:, ::-1] if flip else d                        # a view: the left side, or the right mirrored
        shape = fill_holes(grow(e > 0.2, 1))
        edge = np.array([np.argmax(r) if r.any() else w for r in shape], float)
        lo, mid, hi = int(h * 0.3), int(h * 0.5), int(h * 0.78)
        out = edge[lo + 3:mid + 3] - edge[lo:mid]           # moves over three rows
        back = edge[mid + 4:hi + 4] - edge[mid:hi]          # and four
        a, b = lo + int(np.argmin(out)), mid + int(np.argmax(back))
        if out[a - lo] > -2 or back[b - mid] < 2:
            continue
        top, bot = a + 1, b + 3                              # the rows the ear is on
        x0, x1 = edge[top - 1], edge[bot + 1]
        for y in range(top, bot + 1):
            x = x0 + (x1 - x0) * (y - top + 1) / (bot - top + 2)
            xi = int(round(x))
            e[y, :xi] = 0
            e[y, xi:xi + 2] = np.maximum(e[y, xi:xi + 2], 0.85)
    return d


def bald(d):
    """a face outline without the hair the sheet drew on it. Above the
    temples everything goes and a bare crown is drawn instead, from one
    side of the head to the other; down to the cheeks the sideburns go and
    only the head's own line stays. The Hair part (or None, for a bald
    man) takes their place."""
    d = d.copy()
    h, w = d.shape
    ys = np.nonzero((d > 0.2).any(axis=1))[0]
    top, yh, ys = ys[0] + 5, int(h * 0.36), int(h * 0.56)    # the crown; the temples; the sideburns' end
    for y in range(yh, ys):                                  # just the head's line, 2 dots thick
        xs = np.nonzero(d[y] > 0.2)[0]
        if len(xs):
            l, r = xs.min(), xs.max()
            d[y, l + 2:r - 1] = np.where(d[y, l + 2:r - 1] > 0, 0, 0)
            d[y, l:l + 2] = d[y, r - 1:r + 1] = 0.85
    xs = np.nonzero(d[yh] > 0.2)[0]
    x0, x1 = xs.min(), xs.max() - 1
    d[:yh] = 0
    cx, a, b = (x0 + x1) / 2, (x1 - x0) / 2, yh - top
    n = 2.4                                                  # a little squarer than an ellipse
    for i in range(400):                                     # the crown, point by point
        th = np.pi * i / 399
        c, s = np.cos(th), np.sin(th)
        x = cx + a * np.sign(c) * abs(c) ** (2 / n)
        y = yh - b * abs(s) ** (2 / n)
        xi, yi = int(round(x)), int(round(y))
        d[yi:yi + 2, max(0, xi):xi + 2] = 0.85
    return d


def scaled(d, s):
    h, w = d.shape
    im = Image.fromarray((d * 255).astype(np.uint8))
    im = im.resize((max(1, round(w * s)), max(1, round(h * s))), Image.LANCZOS)
    return np.asarray(im, np.float32) / 255


def fill_holes(m):
    """m with every region not reachable from the edge filled"""
    h, w = m.shape
    outside = np.zeros((h + 2, w + 2), bool)
    free = np.ones((h + 2, w + 2), bool)
    free[1:-1, 1:-1] = ~m
    stack = [(0, 0)]
    outside[0, 0] = True
    while stack:
        y, x = stack.pop()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            a, b = y + dy, x + dx
            if 0 <= a < h + 2 and 0 <= b < w + 2 and free[a, b] and not outside[a, b]:
                outside[a, b] = True
                stack.append((a, b))
    return ~outside[1:-1, 1:-1]


def despeckle(d, smallest=30):
    """d without the specks (bits of the sheet's lettering and borders)"""
    ink = d > 0.15
    h, w = ink.shape
    seen = np.zeros((h, w), bool)
    keep = np.zeros((h, w), bool)
    for y0 in range(h):
        for x0 in range(w):
            if ink[y0, x0] and not seen[y0, x0]:
                comp, stack = [], [(y0, x0)]
                seen[y0, x0] = True
                while stack:
                    y, x = stack.pop()
                    comp.append((y, x))
                    for dy in (-1, 0, 1):
                        for dx in (-1, 0, 1):
                            a, b = y + dy, x + dx
                            if 0 <= a < h and 0 <= b < w and ink[a, b] and not seen[a, b]:
                                seen[a, b] = True
                                stack.append((a, b))
                if len(comp) >= smallest:
                    for y, x in comp:
                        keep[y, x] = True
    return d * grow(keep, 2)


def grow(m, r):
    im = Image.fromarray(m.astype(np.uint8) * 255)
    return np.asarray(im.filter(ImageFilter.MaxFilter(2 * r + 1))) > 0


def shrink(m, r):
    im = Image.fromarray(m.astype(np.uint8) * 255)
    return np.asarray(im.filter(ImageFilter.MinFilter(2 * r + 1))) > 0


def atkinson(grey):
    g = (1.0 - grey).astype(np.float32).copy()
    h, w = g.shape
    out = np.zeros((h, w), bool)
    for y in range(h):
        r = g[y]
        for x in range(w):
            old = r[x]
            new = 1.0 if old > 0.5 else 0.0
            out[y, x] = new == 0.0
            e = (old - new) / 8.0
            if e == 0:
                continue
            if x + 1 < w: r[x + 1] += e
            if x + 2 < w: r[x + 2] += e
            if y + 1 < h:
                if x > 0: g[y + 1, x - 1] += e
                g[y + 1, x] += e
                if x + 1 < w: g[y + 1, x + 1] += e
            if y + 2 < h: g[y + 2, x] += e
    return out


def make_mask(d, kind):
    ink = d > 0.2
    if kind == "ink":
        return None
    if kind == "fill":                                       # an outline and all inside it
        return fill_holes(grow(ink, 1))
    if kind == "solid":                                      # hair: its mass, gaps closed
        return fill_holes(shrink(grow(ink, 3), 2))


def place(bits, mask, d, p):
    """put the part's bitmap and mask on the picture"""
    ys, xs = np.nonzero(d > 0.2)
    if len(xs) == 0:
        return None
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    ax = x0 + (x1 - x0) * p["anchor"][0]
    ay = y0 + (y1 - y0) * p["anchor"][1]
    left, top = int(round(p["at"][0] - ax)), int(round(p["at"][1] - ay))
    B = np.zeros((H, W), bool)
    M = np.zeros((H, W), bool)
    h, w = bits.shape
    for src, dst in ((bits, B), (mask, M)):
        sy0, sx0 = max(0, -top), max(0, -left)
        sy1, sx1 = min(h, H - top), min(w, W - left)
        if sy1 > sy0 and sx1 > sx0:
            dst[top + sy0:top + sy1, left + sx0:left + sx1] = src[sy0:sy1, sx0:sx1]
    return B, M


def make_part(sheet, cat, i):
    p = dict(PLACE[cat])
    p.update(OWN.get((cat, i), {}))
    p["scale"] *= ZOOM
    p["at"] = (CX + (p["at"][0] - CX) * ZOOM, ZOOM_EYE_Y + (p["at"][1] - EYE_Y) * ZOOM - LIFT.get(cat, 0))
    d = darkness(sheet, CELLS[cat][i])
    if cat == C_FACE:
        d = bald(earless(d))
    if cat != C_EXTRAS:
        d = despeckle(d)
    if cat == C_HAIR:                                        # the sideburns thin out, not stop
        ys = np.nonzero((d > 0.2).any(axis=1))[0]
        y0, y1 = ys[0], ys[-1]
        n = max(4, int((y1 - y0) * 0.22))
        ramp = np.clip((y1 + 1 - np.arange(d.shape[0])) / n, 0, 1) ** 0.8
        d = d * ramp[:, None]
    d = scaled(d, p["scale"])
    d = np.clip(d * p.get("tone", 1.25), 0, 1)
    strong = d > 0.55
    bits = atkinson(np.where(strong, 0, d * 0.9)) | strong
    m = make_mask(d, p["mask"])
    mask = bits.copy() if m is None else (m | bits)
    out = place(bits, mask, d, p)
    if out and p.get("both"):                                # the same on the other side, mirrored
        q = dict(p, at=(2 * CX - p["at"][0], p["at"][1]))
        other = place(bits[:, ::-1], mask[:, ::-1], d[:, ::-1], q)
        out = (out[0] | other[0], out[1] | other[1])
    return out


def packbits(r):
    out = bytearray()
    i, n = 0, len(r)
    while i < n:
        j = i
        while j + 1 < n and r[j + 1] == r[i] and j - i < 127:
            j += 1
        if j > i:
            out += bytes([257 - (j - i + 1), r[i]])
            i = j + 1
            continue
        j = i
        while j < n and j - i < 128 and not (j + 2 < n and r[j] == r[j + 1] == r[j + 2]):
            j += 1
        out += bytes([j - i - 1]) + bytes(r[i:j])
        i = j
    return bytes(out)


def encode(bits, mask):
    ys, xs = np.nonzero(mask)
    if len(xs) == 0:
        return None
    t, b, l, r = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    bits, mask = bits[t:b, l:r], mask[t:b, l:r]
    self_mask = bool((bits == mask).all())
    out = struct.pack(">hhhhh", t, l, b - t, r - l, 1 if self_mask else 0)
    for plane in ([bits] if self_mask else [bits, mask]):
        for rw in np.packbits(plane, axis=1):
            out += packbits(bytes(rw))
    return out


# the order the application lays parts down in, back to front
ORDER = [C_EARS, C_FACE, C_HAIR, C_EXTRAS, C_EYES, C_BROWS, C_NOSE, C_MOUTH, C_FHAIR, C_GLASSES]
# style 0 is "none" for these: their parts are numbered from 1
OPTIONAL = {C_HAIR, C_FHAIR, C_GLASSES, C_EXTRAS}


def all_parts(sheet):
    parts = {}
    for cat, cells in CELLS.items():
        for i in range(len(cells)):
            style = i + 1 if cat in OPTIONAL else i
            r = make_part(sheet, cat, i)
            if r:
                parts[cat * 1000 + style * 10] = r
    return parts


def face(parts, st):
    img = np.zeros((H, W), bool)
    for cat in ORDER:
        p = parts.get(cat * 1000 + (st[cat] if cat < len(st) else 0) * 10)
        if p:
            img = (img & ~p[1]) | p[0]
    return img


def preview(parts, out, faces):
    cols = 4
    big = np.zeros(((len(faces) + cols - 1) // cols * (H + 6), cols * (W + 6)), bool)
    for i, st in enumerate(faces):
        y, x = (i // cols) * (H + 6), (i % cols) * (W + 6)
        big[y:y + H, x:x + W] = face(parts, st)
    Image.fromarray((~big).astype(np.uint8) * 255).save(out)


def main():
    sheet = Image.open(sys.argv[1])
    parts = all_parts(sheet)
    data = bytearray(b"MUGP\0\0")
    count = 0
    for pid, (bits, mask) in sorted(parts.items()):
        e = encode(bits, mask)
        if e:
            data += struct.pack(">hI", pid, len(e)) + e
            count += 1
    struct.pack_into(">H", data, 4, count)
    with open(sys.argv[2], "wb") as f:
        f.write(data)
    print("%d parts, %d bytes" % (count, len(data)), file=sys.stderr)
    if len(sys.argv) > 3:
        import random
        rnd = random.Random(3)
        n = [6, 9, 4, 12, 12, 10, 8, 9, 7, 10]
        faces = [[0, 3, 0, 0, 0, 0, 0, 1, 0, 0]] + [[rnd.randrange(k) for k in n] for _ in range(7)]
        preview(parts, sys.argv[3], faces)


if __name__ == "__main__":
    main()
