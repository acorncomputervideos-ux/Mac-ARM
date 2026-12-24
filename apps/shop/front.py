"""The picture along the top of Corner Shop (original artwork): the shop
itself, open in the evening, in a street of purple houses.

    python3 apps/shop/front.py OUT.png      look at it

The shop's resources hold it: 256 colours (three bytes each), then a byte
for every pixel, W to a row."""
import math
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import edwin  # noqa: E402

W, H, Z = 760, 84, 4                    # Z: how much finer it is drawn first
GROUND = 77                             # where the walls meet the pavement
FONT = os.path.join(HERE, "..", "..", "third_party", "fonts", "ninefold-outline-serif-bold.ttf")


def ramp(*stops):                       # [(y, colour)]: a column of colour, made as wide as the street
    im = Image.new("RGB", (1, H * Z))
    for y in range(H * Z):
        v = y / Z
        for (y0, a), (y1, b) in zip(stops, stops[1:]):
            if v <= y1 or y1 == stops[-1][0]:
                t = min(max((v - y0) / (y1 - y0), 0), 1)
                im.putpixel((0, y), tuple(round(p + (q - p) * t) for p, q in zip(a, b)))
                break
    return im.resize((W * Z, H * Z))


class Street:
    def __init__(self):
        self.im = ramp((0, (40, 32, 92)), (34, (104, 74, 168)), (60, (214, 130, 176)), (80, (255, 190, 150)))

    def mask(self, draw):
        m = Image.new("L", self.im.size, 0)
        draw(ImageDraw.Draw(m))
        return m

    def fill(self, m, colour):          # a colour or a ramp
        self.im.paste(colour if isinstance(colour, Image.Image) else Image.new("RGB", self.im.size, colour), (0, 0), m)

    def poly(self, pts, colour):
        self.fill(self.mask(lambda d: d.polygon([(x * Z, y * Z) for x, y in pts], fill=255)), colour)

    def rect(self, x0, y0, x1, y1, colour, r=0):
        box = (round(x0 * Z), round(y0 * Z), round(x1 * Z) - 1, round(y1 * Z) - 1)
        if isinstance(colour, Image.Image) or r:
            self.fill(self.mask(lambda d: d.rounded_rectangle(box, r * Z, fill=255)), colour)
        else:
            ImageDraw.Draw(self.im).rectangle(box, fill=colour)

    def ball(self, x, y, rx, ry, colour):
        ImageDraw.Draw(self.im).ellipse(((x - rx) * Z, (y - ry) * Z, (x + rx) * Z, (y + ry) * Z), fill=colour)

    def glow(self, x, y, rx, ry, colour, strength):
        m = self.mask(lambda d: d.ellipse(((x - rx / 2) * Z, (y - ry / 2) * Z, (x + rx / 2) * Z, (y + ry / 2) * Z), fill=round(255 * strength)))
        m = m.filter(ImageFilter.GaussianBlur(min(rx, ry) * Z / 3))
        light = ImageChops.multiply(Image.merge("RGB", (m, m, m)), Image.new("RGB", m.size, colour))
        self.im = ImageChops.screen(self.im, light)


def window(s, x, y, w, h, lit):
    s.rect(x - 1, y - 1, x + w + 1, y + h + 1, (226, 214, 236) if lit else (120, 100, 168))
    s.rect(x, y, x + w, y + h, ramp((y, (255, 236, 164)), (y + h, (252, 186, 96))) if lit else ramp((y, (54, 44, 108)), (y + h, (96, 74, 150))))
    s.rect(x + w / 2 - 0.4, y, x + w / 2 + 0.4, y + h, (150, 104, 92) if lit else (120, 100, 168))
    s.rect(x, y + h / 2 - 0.4, x + w, y + h / 2 + 0.4, (150, 104, 92) if lit else (120, 100, 168))


def house(s, rnd, x, w, top, wall):
    """One of the row: a pitched roof, a chimney, two floors."""
    dark = tuple(c * 6 // 10 for c in wall)
    s.rect(x + w - 15, top - 15, x + w - 7, top + 1, dark)
    s.rect(x + w - 16, top - 17, x + w - 6, top - 14.5, wall)
    for k in (13.4, 9.6):
        s.rect(x + w - k, top - 20, x + w - k + 2.4, top - 17, (176, 96, 104))
    s.poly([(x - 1.5, top + 1), (x + 7, top - 10), (x + w - 7, top - 10), (x + w + 1.5, top + 1)],
           ramp((top - 10, (84, 66, 132)), (top + 1, (52, 40, 96))))
    for k in range(1, 4):               # courses of slate
        y = top - 10 + k * 2.75
        s.rect(x + 7 - k * 2.1, y, x + w - 7 + k * 2.1, y + 0.35, (44, 34, 84))
    s.rect(x, top + 1, x + w, GROUND, ramp((top, wall), (GROUND, tuple(c * 8 // 10 for c in wall))))
    s.rect(x, top + 1, x + w, top + 2.6, dark)
    s.rect(x + w - 0.6, top + 1, x + w, GROUND, dark)
    for k in range(2):
        window(s, x + 8 + k * (w - 28), top + 6, 12, 13, rnd.random() < 0.6)
    door = x + 9 if rnd.random() < 0.5 else x + w - 20
    other = x + w - 24 if door < x + w / 2 else x + 9
    s.rect(door - 1.4, GROUND - 21, door + 12.4, GROUND, (222, 210, 232))
    s.rect(door, GROUND - 19.6, door + 11, GROUND, rnd.choice([(150, 52, 70), (52, 104, 112), (62, 72, 150)]))
    s.rect(door + 2, GROUND - 18, door + 9, GROUND - 14, (255, 220, 140))
    s.ball(door + 9.4, GROUND - 9, 0.8, 0.8, (244, 206, 110))
    window(s, other, GROUND - 19, 14, 12, rnd.random() < 0.7)


def lamp(s, x):
    s.glow(x, 34, 54, 48, (255, 206, 130), 0.5)
    s.rect(x - 0.9, 38, x + 0.9, GROUND + 3, (30, 24, 56))
    s.rect(x - 2.2, GROUND - 5, x + 2.2, GROUND + 3, (30, 24, 56))
    s.rect(x - 4, 42, x + 4, 43, (30, 24, 56))
    s.poly([(x - 2.4, 39), (x + 2.4, 39), (x + 3.8, 30.5), (x - 3.8, 30.5)], (30, 24, 56))
    s.poly([(x - 1.6, 38), (x + 1.6, 38), (x + 2.8, 31.3), (x - 2.8, 31.3)], (255, 240, 184))
    s.poly([(x - 4.6, 30.6), (x + 4.6, 30.6), (x, 26.4)], (30, 24, 56))


def goods(s, rnd, x0, x1):
    """What is in the window: two shelves of boxes, jars and discs."""
    colours = [(214, 70, 74), (70, 120, 206), (74, 160, 104), (236, 164, 52), (142, 92, 190), (244, 244, 238), (44, 148, 160)]
    for base, tall in ((62.5, 6.2), (73, 7.6)):
        x = x0 + 2.5
        while x < x1 - 7:
            c, kind, w = rnd.choice(colours), rnd.random(), rnd.uniform(4.5, 7.5)
            h = rnd.uniform(tall * 0.65, tall)
            dark = tuple(v * 7 // 10 for v in c)
            if kind < 0.55:             # a box with a label
                s.rect(x, base - h, x + w, base, ramp((base - h, c), (base, dark)))
                s.rect(x + w * 0.2, base - h * 0.72, x + w * 0.8, base - h * 0.4, (255, 246, 220))
            elif kind < 0.8:            # a jar
                w = 4.6
                s.rect(x, base - h + 1.4, x + w, base, ramp((base - h, tuple((v + 255) // 2 for v in c)), (base, c)), 1)
                s.rect(x + 0.5, base - h, x + w - 0.5, base - h + 1.6, (120, 84, 60))
            else:                       # a disc on a stand
                r = min(h / 2, 3.4)
                w = 2 * r
                s.ball(x + r, base - r, r, r, (206, 214, 236))
                s.ball(x + r, base - r, r * 0.35, r * 0.35, dark)
            x += w + rnd.uniform(1.0, 2.2)
        s.rect(x0, base, x1, base + 0.9, (142, 88, 54))


def shop(s, rnd):
    x0, x1 = 254, 506
    s.glow(380, 68, 420, 60, (255, 190, 110), 0.4)
    s.rect(x0, 8, x1, GROUND, ramp((8, (92, 44, 92)), (GROUND, (62, 28, 70))))
    # what is above the sign: a ledge
    s.rect(x0 - 5, 4, x1 + 5, 6.4, (250, 240, 222))
    s.rect(x0 - 3.5, 6.4, x1 + 3.5, 8.2, (206, 184, 176))
    for k in range(43):
        s.rect(x0 + 1 + k * 5.9, 8.2, x0 + 3.8 + k * 5.9, 9.8, (228, 210, 196))
    # the sign
    s.rect(x0, 10, x1, 36, ramp((10, (112, 52, 108)), (22, (84, 34, 86)), (36, (58, 22, 64))))
    gold = ramp((12, (255, 246, 196)), (22, (246, 206, 104)), (23, (214, 156, 58)), (34, (250, 220, 132)))
    line = s.mask(lambda d: d.rounded_rectangle(((x0 + 5) * Z, 12.4 * Z, (x1 - 5) * Z, 33.8 * Z), 2.4 * Z, outline=255, width=3))
    s.fill(line, gold)
    f = ImageFont.truetype(FONT, 19 * Z)
    text, gap = "CORNER SHOP", 2.6 * Z
    wide = sum(f.getlength(c) for c in text) + gap * (len(text) - 1)
    for dx, dy, colour in ((1.1, 1.2, (34, 10, 40)), (0, 0, gold)):
        def letters(d, x=380 * Z - wide / 2 + dx * Z):
            for c in text:
                d.text((x, (29.6 + dy) * Z), c, fill=255, font=f, anchor="ls")
                x += f.getlength(c) + gap
        s.fill(s.mask(letters), colour)
    for x in (x0 + 16, x1 - 16):        # a small star each side
        s.poly([(x + (4.4 if k % 2 == 0 else 1.7) * math.sin(k * math.pi / 5), 23.2 - (4.4 if k % 2 == 0 else 1.7) * math.cos(k * math.pi / 5)) for k in range(10)], gold)
    # the windows and the door
    for a, b in ((x0 + 8, 350), (410, x1 - 8)):
        s.rect(a - 2, 44, b + 2, 75.5, (244, 230, 206))
        s.rect(a, 44, b, 73.9, ramp((46, (255, 232, 158)), (74, (255, 202, 112))))
        goods(s, rnd, a, b)
        for k in (1, 2):
            x = a + (b - a) * k / 3
            s.rect(x - 0.5, 44, x + 0.5, 74, (244, 230, 206))
    s.rect(358, 44, 402, GROUND, (244, 230, 206))
    s.rect(360.5, 44, 399.5, GROUND, (36, 104, 104))
    for a in (363, 382):
        s.rect(a, 48, a + 15, 69, ramp((48, (255, 238, 176)), (69, (255, 206, 120))))
        s.rect(a, 71, a + 15, 75, (26, 82, 84))
    s.rect(379.6, 44, 380.4, GROUND, (18, 62, 64))
    for x in (378.2, 381.8):
        s.rect(x - 0.5, 62, x + 0.5, 67, (250, 214, 116))
    s.rect(383.5, 57.5, 395.5, 64, (190, 44, 56), 1)
    small = ImageFont.truetype(FONT, round(4.6 * Z))
    s.fill(s.mask(lambda d: d.text((389.5 * Z, 60.8 * Z), "OPEN", fill=255, font=small, anchor="mm")), (255, 250, 236))
    # the awning, over it all: narrow stripes that spread, a frill and its shadow
    shade = s.mask(lambda d: d.rectangle((x0 * Z, 50 * Z, x1 * Z, 58 * Z), fill=110)).filter(ImageFilter.GaussianBlur(2 * Z))
    s.fill(ImageChops.multiply(shade, s.mask(lambda d: d.rectangle((x0 * Z, 50 * Z, x1 * Z, 75 * Z), fill=255))), (70, 30, 60))
    n, t0, t1, b0, b1 = 25, x0 + 1, x1 - 1, x0 - 9, x1 + 9
    for k in range(n):
        dark = k % 2 == 0
        top, low = ((124, 100, 232), (72, 54, 178)) if dark else ((255, 252, 244), (232, 220, 226))
        a, b = t0 + (t1 - t0) * k / n, t0 + (t1 - t0) * (k + 1) / n
        c, d = b0 + (b1 - b0) * k / n, b0 + (b1 - b0) * (k + 1) / n
        frill = tuple(v * 84 // 100 for v in low)
        s.ball((c + d) / 2, 50.6, (d - c) / 2, 4, frill)
        s.rect(c, 48.6, d, 50.8, frill)
        s.poly([(a, 36), (b, 36), (d, 48.8), (c, 48.8)], ramp((36, top), (49, low)))
    s.rect(t0 - 0.5, 35.4, t1 + 0.5, 36.6, (44, 16, 50))
    # a tub of flowers each side of the door
    for x in (353.5, 406.5):
        s.poly([(x - 4, 71), (x + 4, 71), (x + 3, 78.4), (x - 3, 78.4)], (168, 84, 60))
        s.ball(x, 68.4, 4.8, 3.8, (48, 120, 74))
        for dx, dy, c in ((-3, 67, (244, 96, 120)), (0.4, 65.4, (255, 214, 92)), (3.2, 67.6, (250, 240, 246)), (-0.6, 69.4, (244, 96, 120))):
            s.ball(x + dx, dy, 1.15, 1.15, c)


def cat(im, pose, x, y, flip=False):    # Edwin, at his own size
    for j, row in enumerate(pose.rows()):
        for i, c in enumerate(row):
            if c != ".":
                v = edwin.COLOURS[c]
                px = x + (edwin.W - 1 - i if flip else i), y + j - edwin.GROUND
                if 0 <= px[0] < W and 0 <= px[1] < H:
                    im.putpixel(px, (v >> 16, v >> 8 & 255, v & 255))


def picture():
    rnd, s = random.Random(9), Street()
    for _ in range(70):                 # stars, a moon, and hills of roofs far away
        x, y = rnd.uniform(0, W), rnd.uniform(1, 26)
        s.ball(x, y, 0.45, 0.45, rnd.choice([(255, 250, 230), (190, 176, 236), (226, 214, 255)]))
    s.glow(560, 13, 44, 44, (190, 180, 255), 0.7)
    s.ball(560, 13, 7, 7, (255, 246, 214))
    s.ball(557.6, 11.4, 1.5, 1.5, (238, 222, 194))
    s.ball(562.4, 15.6, 1.1, 1.1, (238, 222, 194))
    x = -4
    while x < W:
        w, h = rnd.uniform(16, 34), rnd.uniform(38, 50)
        s.poly([(x, 80), (x, h), (x + w / 2, h - 7), (x + w, h), (x + w, 80)], (126, 84, 160))
        x += w
    walls = [(166, 112, 158), (142, 104, 176), (182, 124, 148), (128, 100, 170)]
    for k, x in enumerate((-22, 41, 104, 167)):
        house(s, rnd, x, 63, 34 + (k * 3 + 1) % 5, walls[k % 4])
    for k, x in enumerate((530, 593, 656, 719)):
        house(s, rnd, x, 63, 34 + (k * 2 + 1) % 5, walls[(k + 1) % 4])
    s.rect(0, GROUND, W, H, ramp((GROUND, (142, 118, 164)), (H, (98, 78, 132))))
    s.rect(0, GROUND, W, GROUND + 0.7, (74, 56, 108))
    for k in range(39):                 # paving stones
        s.poly([(k * 20, GROUND + 0.7), (k * 20 + 0.7, GROUND + 0.7), (k * 20 + (k - 19) * 0.3 + 0.7, H), (k * 20 + (k - 19) * 0.3, H)], (92, 72, 126))
    shop(s, rnd)
    s.glow(380, 80, 300, 12, (255, 196, 110), 0.55)
    for x in (238, 522):
        lamp(s, x)
    im = s.im.resize((W, H), Image.LANCZOS)
    d = ImageDraw.Draw(im)
    poses = dict(edwin.POSES)
    cat(im, poses["SIT"][0], 186, 81)
    d.line((0, H - 1, W, H - 1), fill=(52, 38, 84))
    return im


def resource():
    p = picture().quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = (p.getpalette() or [])[:768]
    return bytes(pal + [0] * (768 - len(pal))) + p.tobytes()


if __name__ == "__main__":
    picture().save(sys.argv[1])
