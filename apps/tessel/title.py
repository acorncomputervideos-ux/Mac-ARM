"""The first picture (original; docs/TESSEL.md): the clock tower in the fog,
and a man with an umbrella who knows what time it is."""
from rooms import *  # noqa: F401,F403


# Letters of the nineteen-twenties: one stroke of each fat, with a bright
# line let into it, the others thin; waists worn very low or very high.
def deco(ch, h, fat, thin):
    """(the letter, the line let into it), in dots, each h high."""
    k = 8
    wide = {"D": .60, "E": .44, "A": .68, "T": .58, "H": .60, "K": .60, "P": .54, "S": .52, "I": 0, "M": .84,
            "B": .54, "C": .66, "F": .44, "G": .70, "L": .44, "N": .66, "O": .78, "R": .56, "U": .62, "V": .66, "W": .98, "Y": .62}[ch]
    w = max(fat, round(h * wide))
    im, il = Image.new("1", (w * k, h * k)), Image.new("1", (w * k, h * k))
    d, e = ImageDraw.Draw(im), ImageDraw.Draw(il)

    def bar(q, x, y, ww, hh):
        q.rectangle([x * k, y * k, (x + ww) * k - 1, (y + hh) * k - 1], fill=1)

    def ring(x0, y0, x1, y1, a0, a1):
        d.arc([x0 * k, y0 * k, x1 * k - 1, y1 * k - 1], a0, a1, fill=1, width=thin * k)

    inset = fat // 2
    if ch in "BDEFHKLPIRT":
        x = (w - fat) // 2 if ch == "T" else 0
        bar(d, x, 0, fat, h), bar(e, x + inset, 2, 1, h - 4)
    low, high = round(h * .62), round(h * .36)
    if ch == "D":
        ring(2 * fat - w, 0, w, h, -90, 90), bar(d, fat - 1, 0, 2, thin), bar(d, fat - 1, h - thin, 2, thin)
    elif ch == "E":
        for y in (0, high, h - thin):
            bar(d, fat, y, w - fat - (2 if y == high else 0), thin)
    elif ch == "F":
        for y in (0, high):
            bar(d, fat, y, w - fat - (2 if y else 0), thin)
    elif ch == "L":
        bar(d, fat, h - thin, w - fat, thin), bar(d, w - 1, h - thin - 2, 1, 2)
    elif ch in "BR":
        waist = round(h * .46)
        ring(2 * fat - w + 2, 0, w - 1, waist + thin, -90, 90), bar(d, fat - 1, 0, 2, thin), bar(d, fat - 1, waist, 2, thin)
        if ch == "B":
            ring(2 * fat - w, waist, w, h, -90, 90), bar(d, fat - 1, h - thin, 2, thin)
        else:
            d.polygon([(fat * k, (waist + 1) * k), ((fat + thin + 2) * k, (waist + 1) * k), (w * k, h * k), ((w - fat + 1) * k, h * k)], fill=1)
    elif ch in "COG":
        d.ellipse([0, 0, w * k - 1, h * k - 1], fill=1), d.ellipse([fat * k, thin * k, (w - thin) * k - 1, (h - thin) * k - 1], fill=0)
        e.arc([inset * k, inset * k, (2 * w - inset) * k, (h - inset) * k], 125, 235, fill=1, width=k)
        if ch != "O":
            bar_y = round(h * .54) if ch == "G" else round(h * .74)
            d.rectangle([w * .66 * k, h * .24 * k, w * k, bar_y * k - 1], fill=0)
            if ch == "G":
                bar(d, round(w * .56), bar_y, w - round(w * .56), thin), bar(d, w - thin, bar_y, thin, round(h * .3))
    elif ch == "N":
        bar(d, 0, 0, thin, h), bar(d, w - thin, 0, thin, h)
        d.polygon([(0, 0), (fat * k, 0), (w * k, h * k), ((w - fat) * k, h * k)], fill=1)
        e.line([(fat * .55 * k, 2 * k), ((w - fat * .55) * k, (h - 2) * k)], fill=1, width=k)
    elif ch == "U":
        r = round(h * .34)
        bar(d, 0, 0, fat, h - r + 1), bar(d, w - thin, 0, thin, h - r + 1), bar(e, inset, 2, 1, h - r - 1)
        d.pieslice([0, (h - 2 * r) * k, w * k - 1, h * k - 1], 0, 180, fill=1), d.pieslice([fat * k, (h - 2 * r) * k, (w - thin) * k - 1, (h - thin) * k - 1], 0, 180, fill=0)
    elif ch in "VW":
        n, v = (2, w * .56) if ch == "W" else (1, w)
        for q in range(n):
            o = q * (w - v)
            m = o + v * .60
            d.polygon([(o * k, 0), ((o + fat + .5) * k, 0), ((m + fat * .35) * k, h * k), ((m - fat * .45) * k, h * k)], fill=1)
            d.line([((o + v) * k - thin * k / 2 - 1, 0), (m * k, (h - 1) * k)], fill=1, width=thin * k + 2)
            e.line([((o + fat * .55) * k, 2 * k), ((m - 0) * k, (h - 3) * k)], fill=1, width=k)
    elif ch == "Y":
        m, x = round(h * .56), (w - fat) // 2
        d.polygon([(0, 0), ((fat + .5) * k, 0), ((x + fat) * k, m * k), (x * k, m * k)], fill=1)
        d.line([(w * k - thin * k / 2 - 1, 0), ((x + fat - 1) * k, m * k)], fill=1, width=thin * k + 2)
        bar(d, x, m - 1, fat, h - m + 1), bar(e, x + inset, m, 1, h - m - 2)
    elif ch == "T":
        bar(d, 0, 0, w, thin), bar(d, 0, 0, 1, thin + 2), bar(d, w - 1, 0, 1, thin + 2)
    elif ch == "H":
        bar(d, w - thin, 0, thin, h), bar(d, fat, high, w - fat - thin, thin)
    elif ch == "P":
        ring(2 * fat - w, 0, w, low, -90, 90), bar(d, fat - 1, 0, 2, thin), bar(d, fat - 1, low - thin, 2, thin)
    elif ch == "K":
        d.line([(w * k - 10, 0), (fat * k - 4, high * k + 12)], fill=1, width=thin * k + 2)
        d.polygon([(fat * k + 4, high * k - 4), ((fat + thin + 1) * k, (high - 2) * k), (w * k, h * k), ((w - fat + 1) * k, h * k)], fill=1)
    elif ch == "A":
        m = w * .42
        d.polygon([(m * k, 0), ((m + fat * .8) * k, 0), (w * k, h * k), ((w - fat - 1) * k, h * k)], fill=1)
        d.line([(m * k + 6, 0), (thin * k / 2, h * k)], fill=1, width=thin * k + 2)
        bar(d, round(w * .2), low, round(w * .55), thin)
        e.line([((m + fat * .45) * k, 3 * k), ((w - fat * .55 - .5) * k, (h - 2) * k)], fill=1, width=k)
    elif ch == "M":
        bar(d, 0, 0, thin, h), bar(d, w - fat, 0, fat, h), bar(e, w - fat + inset, 2, 1, h - 4)
        d.polygon([(0, 0), (fat * k, 0), ((w - fat) * .62 * k + 8, low * k), ((w - fat) * .62 * k - 12, low * k)], fill=1)
        d.line([((w - fat) * .62 * k - 4, low * k), ((w - fat) * k, 4)], fill=1, width=thin * k + 2)
    elif ch == "S":
        r = round(h * .52)
        ring(0, 0, w, r, 170, 350), ring(0, h - r, w, h, -10, 170)
        d.polygon([(0, r * .42 * k), (fat * k, r * .36 * k), (w * k, (h - r * .42) * k), ((w - fat) * k, (h - r * .36) * k)], fill=1)
        d.pieslice([0, 0, fat * 2 * k, r * k], 90, 200, fill=1), d.pieslice([(w - fat * 2) * k, (h - r) * k, w * k, h * k], -90, 20, fill=1)
        e.line([(fat * .55 * k, r * .5 * k), ((w - fat * .6) * k, (h - r * .5) * k)], fill=1, width=k)
    out = [np.array(q.convert("L").resize((w, h), Image.BOX)) > 115 for q in (im, il)]
    return out[0], out[1] & out[0]


def words(p, x, y, s, h, fat, thin, gap=2):
    """Gold in four flat tones, on a dark edge."""
    tones = (0xfff4c8, 0xf4cc70, 0xd89838, 0xa86424)
    glyphs = []
    for ch in s:
        if ch == " ":
            x += h // 3
            continue
        g = deco(ch, h, fat, thin)
        glyphs.append((x, g))
        x += g[0].shape[1] + gap
    for x0, (g, _) in glyphs:
        for yy, xx in zip(*np.nonzero(g)):
            for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1), (1, 1), (2, 2), (1, 2), (2, 1)):
                p.px[y + yy + b, x0 + xx + a] = rgb(0x100a1c)
    for x0, (g, line) in glyphs:
        for yy, xx in zip(*np.nonzero(g)):
            p.px[y + yy, x0 + xx] = rgb(0x5c2c1c) if line[yy, xx] else rgb(tones[min(3, yy * 4 // h)])
    return x


LETTERS = "ABCDEFGHIKLMNOPRSTUVWY"


def alphabet(h=22, fat=6, thin=2):
    """The same letters one by one, for the names in the opening titles: each
    with its dark edge, one dot before it and two after."""
    out = []
    for ch in LETTERS:
        g = Pic(0xffffff)
        g.px[:] = -1
        w = deco(ch, h, fat, thin)[0].shape[1]
        words(g, 1, 1, ch, h, fat, thin)
        a = np.zeros((h + 3, w + 3, 4), np.uint8)
        v = g.px[:h + 3, :w + 3]
        a[..., :3], a[..., 3] = np.clip(v, 0, 255), (v[..., 0] >= 0) * 255
        out.append(a)
    return out


def width(s, h, fat, thin, gap=2):
    return sum(h // 3 if c == " " else deco(c, h, fat, thin)[0].shape[1] + gap for c in s) - gap


def fan(p, cx, cy, r1):
    """A rising sun of the cinema-front kind, flat."""
    for y in range(max(0, cy - r1), cy):
        for x in range(cx - r1, cx + r1 + 1):
            d, a = math.hypot(x + .5 - cx, y + .5 - cy), math.degrees(math.atan2(cy - y - .5, x + .5 - cx))
            if d < r1 and int(a / 180 * 19) % 2 == 0:
                p.px[y, x] = p.px[y, x] * .74 + rgb(0xa87048) * .26
            if r1 <= d < r1 + 2 or r1 + 4 <= d < r1 + 5:
                p.px[y, x] = p.px[y, x] * .4 + rgb(0xb88448) * .6


def title():
    p = Pic(0x7c84a8)
    p.ramp(p.rect(0, 0, W, 144), 0x080c20, 0x54587c)
    r = np.random.RandomState(5)
    for i in range(50):
        p.dot(r.randint(W), r.randint(50), 0x8088a8)
    for i in range(30):             # the roofs
        x, h = i * 12 - 6, 18 + r.randint(22)
        p.fill(p.rect(x, 118 - h, 13, h + 6), 0x181e38), p.fill(p.rect(x + 3, 112 - h, 3, 7), 0x181e38)
        for q in range(3):
            if r.rand() < .4:
                p.fill(p.rect(x + 2 + r.randint(8), 116 - r.randint(4, h), 1, 2), 0xe8a850)
    # the tower, large, its face at five to nine
    p.fill(p.rect(228, 40, 42, 90), 0x2c2838, .05, STREAKV, .25)
    for x in range(231, 268, 6):
        p.vline(x, 78, 52, 0x3c384c), p.vline(x + 1, 78, 52, 0x181624)
    p.box(224, 32, 50, 44, 0x4c4050, 1.4), p.box(222, 28, 54, 5, 0x6c5c64), p.box(222, 75, 54, 4, 0x6c5c64)
    p.fill(p.poly((226, 28), (238, 8), (244, -4), (254, -4), (260, 8), (272, 28)), 0x242438), p.fill(p.rect(240, 12, 18, 12), 0x483c30), p.fill(p.rect(242, 14, 3, 9), 0xf0b050), p.fill(p.rect(247, 14, 3, 9), 0xf0b050), p.fill(p.rect(252, 14, 3, 9), 0xf0b050)
    p.fill(p.oval(249, 54, 20, 20), 0x181018), p.fill(p.oval(249, 54, 18.5, 18.5), 0xc89048), p.fill(p.oval(249, 54, 17, 17), 0xfff0c0)
    for k in range(12):
        a = math.radians(k * 30)
        p.line(249 + 13 * math.sin(a), 54 - 13 * math.cos(a), 249 + 15.5 * math.sin(a), 54 - 15.5 * math.cos(a), 0x382018, 2 if k % 3 == 0 else 1)
    for a, ln, w in ((math.radians(8 * 30 + 27.5), 8, 3), (math.radians(330), 13, 2)):
        p.line(249, 54, 249 + ln * math.sin(a), 54 - ln * math.cos(a), 0x201018, w)
    p.fill(p.oval(249.5, 54.5, 2, 2), 0x201018)
    fogbank(p, 0x7c84a4, .55, 74, 150, 8)
    # the parapet, a lamp, and him
    p.box(0, 122, 320, 6, 0x3c3c4c, 1.5), p.fill(p.rect(0, 128, 320, 16), 0x24242f, .06, CLOUD, .3), p.mul(p.rect(0, 128, 320, 16) & (XX % 26 == 0), .6)
    lamppost(p, 20, 142, 104)
    p.lamp(249, 54, 120, 0xffd890, 1.1), p.shine(249, 54, 60, 0xffc060, .5), p.lamp(20, 46, 130, 0xffd080, 1.3), p.shine(20, 46, 48, 0xffc878, .6)
    g = Pic(0xffffff)               # the letters are lit by themselves
    g.px[:] = -1
    top, foot = ("DEATH KEEPS", 27, 6, 2), ("TIME", 34, 8, 2)
    xb = 124 - width(*foot) // 2
    for i, (n, q) in enumerate(((44, 0xf4cc70), (36, 0xd89838), (26, 0xa86424), (14, 0x7c4824))):     # stepped bars each side of the second word
        for x0 in (xb - 8 - n, xb + width(*foot) + 8):
            g.px[62 + i * 5:64 + i * 5, x0:x0 + n] = rgb(q)
    words(g, 124 - width(*top) // 2, 20, *top), words(g, xb, 55, *foot)
    m = g.px[..., 0] >= 0
    fan(p, 124, 98, 92)
    p.px[m], p.light[m], p.glow[m] = (g.px * .72)[m], 1, 0
    return p
