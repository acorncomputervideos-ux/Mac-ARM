"""The shop, the bench and what is under the lid (original)."""
from ega import *          # noqa: F401,F403

W, H = 640, 400


def wood(a, x, y, w, h, t=.35, every=46):
    a.box((BROWN, K, t), x, y, w, h)
    for k in range(int(w // every) + 1):
        gx = x + k * every
        if gx < x + w:
            a.box(K, gx, y, 1, h)
    rng = np.random.RandomState(4)
    for _ in range(int(w * h / 900)):
        px, py, l = rng.randint(x, x + w - 12), rng.randint(y, y + h - 1), rng.randint(5, 30)
        a.box(K if rng.rand() < .7 else BROWN, px, py, min(l, x + w - px), 1)


def books(a, x, y, w, rng):
    while w > 5:
        t, h = rng.randint(4, 9), rng.randint(16, 25)
        c = [RED, NAVY, GREEN, TEAL, PURPLE, GREY, YELLOW, BROWN][rng.randint(8)]
        a.box(c, x, y - h, t - 1, h), a.box(WHITE if c != YELLOW else K, x + 1, y - h + 4, max(1, t - 3), 2), a.box(K, x + t - 1, y - h, 1, h)
        x += t
        w -= t


def little_telly(a, x, y, w, h, c, s):
    a.round(c, x, y - h, w, h, 3), a.round(K, x + 3, y - h + 3, w - 15, h - 6, 3), a.round(s, x + 5, y - h + 5, w - 19, h - 10, 2)
    a.box(K, x + w - 9, y - h + 5, 5, 5), a.box(K, x + w - 9, y - h + 13, 5, 5)


def carton(a, x, y, w, h, s, c=(BROWN, YELLOW, .3)):
    a.box(c, x, y - h, w, h), a.box((BROWN, K, .3), x + w - 4, y - h, 4, h), a.box(GREY, x + w // 2 - 3, y - h, 6, h // 2)
    a.text(K, x + 4, y - 12, s)


def shop():
    """Seen from behind the counter: the door, the window, the street; the day goes by in it."""
    a = Art(W, H)
    a.box((TEAL, DARK, down(.5, .05)), 0, 0, W, 300)
    for k in range(0, W, 20):                   # the wallpaper was here first
        for y in range(6, 210, 24):
            a.dots((YELLOW), (k + 10 * (y // 24 % 2), y)), a.dots(CYAN, (k + 10 * (y // 24 % 2), y - 2), (k + 10 * (y // 24 % 2) - 2, y), (k + 10 * (y // 24 % 2) + 2, y), (k + 10 * (y // 24 % 2), y + 2))
    a.box((BROWN, K, .45), 0, 212, W, 90), a.box((BROWN, YELLOW, .3), 0, 208, W, 4), a.box(K, 0, 212, W, 1)
    for k in range(0, W, 40):
        a.bevel(k + 5, 222, 30, 66, K, BROWN)
    # the window: left open (NONE) for the street and its weather
    a.box((BROWN, YELLOW, .2), 14, 34, 212, 172), a.bevel(14, 34, 212, 172, YELLOW, K)
    a.box(NONE, 22, 42, 196, 156), a.box((BROWN, YELLOW, .2), 117, 42, 5, 156)
    a.box((BROWN, YELLOW, .45), 8, 200, 224, 9), a.box(K, 8, 208, 224, 2)
    a.poly((RED, K, .25), (8, 24), (232, 24), (232, 42), (8, 42))
    for k in range(8):
        a.poly(RED if k % 2 else WHITE, (8 + k * 28, 24), (36 + k * 28, 24), (36 + k * 28, 44), (22 + k * 28, 50), (8 + k * 28, 44))
    # the door, with a bell on a spring
    a.box((BROWN, K, .15), 250, 26, 96, 270), a.bevel(250, 26, 96, 270, YELLOW, K), a.box(K, 346, 26, 2, 270)
    a.box(NONE, 262, 40, 72, 130), a.bevel(261, 39, 74, 132, K, YELLOW)
    a.bevel(264, 190, 68, 92, K, YELLOW), a.ball((YELLOW, BROWN, .3), 337, 182, 4)
    a.round(WHITE, 274, 62, 48, 20, 2), a.text(RED, 278, 68, "NEPO"[::-1] if False else "SHUT"), a.line(K, (284, 62), (298, 50), (312, 62))
    a.line(GREY, (252, 30), (264, 20), (272, 24)), a.ball((YELLOW, BROWN, .3), 275, 27, 6, 5), a.dots(K, (275, 33))
    # shelves, and everything nobody came back for
    rng = np.random.RandomState(11)
    for y in (92, 150, 206):
        a.box((BROWN, YELLOW, .25), 420, y, 212, 5), a.box(K, 420, y + 5, 212, 3)
        for x in (430, 616):
            a.poly(K, (x, y + 5), (x + 6, y + 5), (x, y + 16))
    books(a, 424, 92, 56, rng), little_telly(a, 486, 92, 50, 38, (RED, K, .2), (TEAL, K, .6)), carton(a, 542, 92, 46, 28, "BITS"), carton(a, 592, 92, 38, 40, "BOBS")
    little_telly(a, 424, 150, 60, 44, (BROWN, K, .3), (DARK, K, .4)), a.round((GREY, WHITE, .6), 490, 130, 70, 20, 3), a.box(K, 496, 140, 46, 5), a.box(RED, 548, 134, 6, 3), books(a, 564, 150, 40, rng)
    for k in range(5):
        a.ball(K, 612, 148 - k * 4, 10, 3), a.ball(DARK, 612, 147 - k * 4, 9, 2)
    carton(a, 424, 206, 60, 42, "SPARES"), a.poly((GREY, WHITE, .5), (492, 190), (552, 190), (558, 206), (486, 206))
    for r in range(3):
        for k in range(8):
            a.box(K, 495 + k * 7 - r, 192 + r * 4, 5, 3)
    little_telly(a, 566, 206, 58, 42, (GREY, DARK, .4), (GREEN, K, .7))
    # a calendar from the coal merchant, and the clock
    a.box(WHITE, 372, 96, 38, 50), a.box((CYAN, WHITE, .4), 374, 98, 34, 22), a.poly(GREEN, (374, 120), (384, 106), (392, 114), (400, 104), (408, 120)), a.text(RED, 375, 123, "1985"), a.box(K, 376, 134, 30, 1), a.box(GREY, 376, 138, 30, 1), a.box(GREY, 376, 142, 22, 1), a.bevel(371, 95, 40, 52, K, K)
    a.ball(K, 391, 58, 23), a.ball(BROWN, 391, 58, 21), a.ball(WHITE, 391, 58, 18)
    for k in range(12):
        t = k / 12 * math.tau
        a.box(K, 391 + 15 * math.cos(t) - .5, 58 + 15 * math.sin(t) - .5, 2, 2)
    return a


def counter():
    a = Art(W, 130)
    wood(a, 0, 14, W, 116, .5, 64)
    a.poly((BROWN, YELLOW, down(-.5, .6)), (0, 0), (W, 0), (W, 20), (0, 20)), a.box(YELLOW, 0, 0, W, 1), a.box(K, 0, 20, W, 2), a.box((BROWN, YELLOW, .3), 0, 22, W, 4), a.box(K, 0, 26, W, 1)
    for k in range(0, W, 64):
        a.bevel(k + 8, 36, 48, 86, K, BROWN)
    return a


def till():
    a = Art(96, 92)
    a.poly((RED, K, .2), (10, 34), (84, 34), (92, 80), (4, 80)), a.box((RED, K, .5), 4, 78, 89, 12), a.box(YELLOW, 40, 83, 16, 3)
    a.round((RED, K, .2), 22, 4, 52, 24, 4), a.box(K, 26, 8, 44, 15), a.text(LIME, 30, 12, "0.00"), a.box(DARK, 42, 28, 12, 6)
    for r in range(4):
        for k in range(5):
            x, y = 20 + k * 11 - r, 40 + r * 9
            a.box(K, x, y + 1, 9, 6), a.box((WHITE, YELLOW, RED, GREY)[(k > 3) + (k > 3 and r > 2)], x, y, 9, 5)
    a.poly(WHITE, (64, 34), (64, 24), (80, 20), (80, 34)), a.box(GREY, 67, 26, 10, 1), a.box(GREY, 67, 29, 8, 1)
    a.rim(K)
    return a


def phone(up=False):
    a = Art(70, 48)
    a.poly((GREEN, K, .2), (16, 20), (54, 20), (64, 42), (6, 42)), a.box((GREEN, K, .6), 6, 41, 58, 5)
    a.ball(WHITE, 35, 31, 11, 9), a.ball((GREEN, K, .2), 35, 31, 4, 3)
    for k in range(9):
        t = -2.2 + k * .55
        a.ball(K, 35 + 8 * math.cos(t), 31 + 6 * math.sin(t), 1.3)
    y = -6 if up else 0
    a.line((GREEN, K, .05), (10, 17 + y), (16, 12 + y), (54, 12 + y), (60, 17 + y), w=7)
    for k in range(6):
        a.line(DARK, (4 + k % 2 * 3, 22 + k * 3), (7 - k % 2 * 3, 25 + k * 3))
    a.rim(K)
    return a


def cat(kind):
    """Edwin, in 1985. It is best not to ask."""
    a = Art(92, 60)
    C = (K, DARK, .16)
    if kind < 2:                                # asleep, breathing
        a.ball(C, 44, 42 - kind, 34, 15 + kind), a.ball(C, 20, 44, 14, 11)
        a.poly(C, (9, 38), (10, 26), (18, 34)), a.poly(C, (22, 34), (30, 26), (31, 40))
        a.line(C, (72, 48), (84, 54), (60, 57), (30, 56), w=6), a.line(GREY, (12, 45), (16, 46)), a.line(GREY, (22, 46), (26, 45)), a.dots(PINK, (19, 48), (20, 48))
    else:                                       # awake, and about to have an opinion
        a.poly(C, (30, 58), (28, 34), (40, 24), (56, 30), (62, 58)), a.ball(C, 58, 52, 15, 7), a.ball(C, 38, 22, 15, 13)
        a.poly(C, (24, 18), (24, 2), (35, 11)), a.poly(C, (42, 11), (52, 2), (52, 18)), a.poly(MAGENTA, (26, 12), (26, 6), (31, 11))
        for s in (-1, 1):
            a.ball(LIME, 38 + s * 6, 21, 3.4, 3.2 if kind == 2 else 1), a.box(K, 38 + s * 6, 19, 1, 4)
        a.dots(PINK, (37, 27), (38, 27), (39, 27), (38, 28)), a.ball(WHITE, 40, 39, 5, 4)
        for s in (-1, 1):
            a.line(GREY, (38 + s * 8, 27), (38 + s * 18, 25)), a.line(GREY, (38 + s * 8, 29), (38 + s * 18, 30))
        a.line(C, (70, 54), (84, 48), (82, 32 if kind == 2 else 40), (88, 26 if kind == 2 else 36), w=5)
        if kind == 4:
            a.ball(RED, 38, 31, 3, 3)
    a.rim(GREY)
    return a


def street(kind):
    """What goes by: 0 to 2, morning to dusk."""
    a = Art(330, 160)
    a.box(((BLUE, CYAN, down(1.1)), (CYAN, WHITE, down(.9)), (PURPLE, PINK, down(1.2)))[kind], 0, 0, 330, 120)
    for k, (x, y) in enumerate(((40, 22), (150, 14), (270, 26))):
        for dx, r in ((-14, 7), (0, 11), (14, 8)):
            a.ball((WHITE, CYAN, .25) if kind < 2 else (PINK, YELLOW, .4), x + dx, y, r * 1.5, r * .7)
    rng = np.random.RandomState(3)
    x = 0
    while x < 330:
        w, h = rng.randint(44, 64), rng.randint(64, 88)
        c = ((RED, K, .35), (BROWN, GREY, .3), (GREY, DARK, .5), (BROWN, K, .3))[rng.randint(4)]
        a.box(c, x, 120 - h, w, h), a.poly((DARK, K, .3), (x - 2, 121 - h), (x + 6, 107 - h), (x + w - 6, 107 - h), (x + w + 2, 121 - h)), a.box(K, x + w - 1, 120 - h, 1, h), a.box((RED, K, .4), x + 9, 98 - h, 8, 12)
        for r in range(2):
            for k in range(3):
                a.box(WHITE, x + 5 + k * (w // 3), 126 - h + r * 20, 10, 13), a.box(YELLOW if kind == 2 and rng.rand() < .6 else (NAVY, K, .3) if kind == 2 else (CYAN, WHITE, .3), x + 6 + k * (w // 3), 127 - h + r * 20, 8, 11)
        x += w
    # the competition
    a.box((MAGENTA, PURPLE, .3), 118, 74, 92, 46), a.box(YELLOW, 114, 70, 100, 15), a.text(RED, 132, 74, "MEGABYTE"), a.box((CYAN, WHITE, .5), 124, 90, 50, 26), a.box((CYAN, WHITE, .5), 182, 90, 20, 30), a.box(WHITE, 138, 98, 16, 11), a.box(K, 140, 100, 12, 7)
    a.box((GREY, DARK, .3), 0, 120, 330, 9), a.box(K, 0, 129, 330, 1), a.box((DARK, K, .35), 0, 130, 330, 30)
    for k in range(8):
        a.box(WHITE, k * 44 + 4, 144, 22, 2)
    return a


def car(c):
    a = Art(64, 26)
    a.poly(c, (2, 12), (14, 10), (22, 2), (44, 2), (52, 10), (62, 12), (62, 21), (2, 21)), a.poly((CYAN, WHITE, .4), (18, 10), (24, 4), (32, 4), (32, 10)), a.poly((CYAN, WHITE, .4), (35, 10), (35, 4), (43, 4), (48, 10))
    for x in (14, 50):
        a.ball(K, x, 21, 5), a.ball(GREY, x, 21, 2)
    a.box(YELLOW, 60, 14, 3, 3), a.box(RED, 1, 14, 2, 3)
    a.rim(K)
    return a


def bench():
    a = Art(W, 304)
    a.box((GREEN, K, down(.35, .35)), 0, 0, W, 190)
    for y in range(8, 186, 12):
        for x in range(8, W, 12):
            a.box(K, x, y, 2, 2)
    # what hangs there
    a.line((GREY, WHITE, .4), (172, 24), (172, 62), w=4), a.line(RED, (172, 64), (172, 88), w=8)
    a.line((GREY, WHITE, .4), (194, 30), (194, 60), w=3), a.line(YELLOW, (194, 62), (194, 82), w=6)
    a.line(DARK, (214, 22), (222, 52), w=4), a.line(DARK, (232, 22), (224, 52), w=4), a.line(RED, (222, 52), (214, 88), w=5), a.line(RED, (224, 52), (234, 88), w=5)
    a.ball(K, 452, 46, 20), a.ball((GREEN, K, .3), 452, 46, 12), a.ball(K, 452, 46, 6)
    for k in range(5):
        a.ball((NONE, (RED, YELLOW, BLUE, K, WHITE)[k], .9), 404 - 0, 34, 1, 1)
        a.line((RED, YELLOW, BLUE, K, WHITE)[k], (398 + k * 5, 20), (396 + k * 6, 70 + k * 5), w=2)
    a.box(WHITE, 250, 18, 62, 44), a.text(K, 254, 23, "UNPLUG"), a.text(K, 254, 34, "IT"), a.text(RED, 254, 46, "FIRST"), a.bevel(249, 17, 64, 46, K, K)
    # the lamp, and the light it gives
    wood(a, 0, 190, W, 114, .3, 160)
    a.put((a.y >= 190) & (np.hypot((a.x - 320) / 2.6, a.y - 232) < 60) & (a.a != K), (BROWN, YELLOW, .32))
    a.box((BROWN, YELLOW, .5), 0, 186, W, 5), a.box(K, 0, 191, W, 2)
    a.line(GREY, (478, 190), (492, 120), (450, 84), w=4), a.ball(K, 478, 190, 20, 6), a.poly((RED, K, .2), (436, 74), (462, 70), (478, 96), (430, 104)), a.poly(YELLOW, (434, 104), (474, 97), (470, 103), (440, 108))
    return a


# ---- under the lid: a part is a picture, and another of it when it is poorly ----
def chip(a, x, y, w, h, s="", c=(K, DARK, .25), pins=True):
    if pins:
        for k in range(int(x) + 2, int(x + w) - 2, 4):
            a.box(GREY, k, y - 2, 2, h + 4)
    a.box(c, x, y, w, h), a.ball(DARK, x + 1, y + h / 2, 2, 2)
    a.text(GREY, int(x + (w - len(s) * 8) / 2), int(y + (h - 8) / 2), s) if s else None


def part(kind, bad):
    w, h = PARTS[kind][1:]
    a = Art(w, h)
    n = PARTS[kind][0]
    if n == "fuse":
        a.box(DARK, 0, 5, w, 10), a.box((WHITE, CYAN, .4), 8, 5, w - 16, 10), a.box(GREY, 0, 3, 9, 14), a.box(GREY, w - 9, 3, 9, 14)
        a.line(K if bad else RED, (8, 10), (w - 9, 10)) if not bad else (a.ball((DARK, K, .5), w / 2, 10, 9, 4), a.line(K, (8, 10), (14, 12)))
    elif n == "psu":
        a.box((GREY, WHITE, .2), 0, 0, w, h), a.bevel(0, 0, w, h, WHITE, K)
        for k in range(9):
            a.box(K, 8, 9 + k * 5, 44, 2)
        a.box(YELLOW, 58, 8, 34, 24), a.poly(K, (77, 10), (68, 21), (74, 21), (70, 30), (82, 18), (76, 18)), a.box(K, 58, 38, 34, 8), a.ball(K, 75, 52, 3)
        if bad == 1:
            a.ball((NONE, K, .7), 30, 26, 24, 15)
        if bad == 2:                            # a mouse has moved in
            a.ball((BROWN, YELLOW, .5), 30, 44, 25, 11), a.ball((GREY, DARK, .3), 30, 38, 10, 7), a.ball((PINK, GREY, .3), 24, 32, 4), a.ball((PINK, GREY, .3), 35, 32, 4), a.dots(K, (27, 37), (33, 37)), a.dots(PINK, (30, 40)), a.line(PINK, (40, 42), (50, 38), (54, 44))
    elif n == "caps":
        for k in range(3):
            x = 3 + k * 20
            u = bad and k == 1
            a.round((NAVY, BLUE, across(1)), x, 9 - 3 * u, 16, h - 10 + 3 * u, 3), a.box(WHITE, x + 11, 12, 2, h - 16), a.ball((GREY, WHITE, .5), x + 8, 9 - 4 * u, 8, 4 + 2 * u), a.line(K, (x + 4, 9 - 4 * u), (x + 12, 9 - 4 * u)), a.line(K, (x + 8, 6 - 4 * u), (x + 8, 11 - 4 * u))
            if u:
                a.ball((BROWN, YELLOW, .3), x + 7, h - 3, 13, 3), a.line((BROWN, YELLOW, .3), (x + 4, 8), (x + 3, h - 3), w=3)
    elif n == "cpu":
        chip(a, 2, 5, w - 4, h - 10, "Z-BRAIN"), a.ball((NONE, BROWN, .6), w / 2, h / 2, 18, 7) if bad == 1 else None
        if bad == 2:
            b = Art(w, h)
            b.paste(a, 0, 0)
            a.a[:] = NONE
            for x in range(w):
                d = int(x / w * 7) - 3
                col = b.a[:, x]
                a.a[max(0, d):h + min(0, d), x] = col[max(0, -d):h - max(0, d)]
    elif n == "rom":
        chip(a, 2, 5, w - 4, h - 10), a.box(WHITE if not bad == 1 else (YELLOW, BROWN, .4), 10, 7, w - 20, h - 14), a.text(K, 14, h // 2 - 4, "ROM")
        if bad == 2:
            b = a.a.copy()
            for x in range(w):
                d = int(x / w * 6)
                a.a[:, x] = NONE
                a.a[:h - d, x] = b[d:, x]
    elif n == "ram":
        for k in range(8):
            chip(a, 2 + k % 4 * 27, 4 + k // 4 * 20, 24, 11, "", (K, DARK, .25)), a.text(DARK, 7 + k % 4 * 27, 6 + k // 4 * 20, "64")
        if bad:
            a.ball((BROWN, K, .4), 68, 10, 8, 5), a.ball(K, 68, 9, 3, 2)
    elif n == "video":
        chip(a, 2, 2, w - 4, h - 4, "", (K, DARK, .25))
        for k in range(6):
            a.box((GREY, WHITE, .3) if not bad else (BROWN, K, .4), 7 + k * 6, 7, 4, h - 14)
    elif n == "crystal":
        a.round((GREY, WHITE, down(.9, .1)), 0, 4, w, h - 8, 7), a.text(K, 5, h // 2 - 4, "8MHZ"), a.line(K, (20, 4), (25, 10), (19, 15), (24, h - 5)) if bad else None
    elif n == "battery":
        a.round((GREEN, LIME, down(-.9, .6)), 4, 3, w - 8, h - 6, 5), a.box(GREY, 0, 7, 5, h - 14), a.box(GREY, w - 5, 7, 5, h - 14), a.text(WHITE, 10, h // 2 - 4, "3.6V")
        if bad == 2:
            a.ball((CYAN, WHITE, .5), w - 8, h - 6, 10, 6), a.ball((CYAN, WHITE, .3), w - 18, h - 3, 9, 3)
    elif n == "keyb":
        a.box(WHITE, 0, 10, w, 12), a.bevel(0, 10, w, 12, GREY, K)
        d = -7 if bad == 2 else 0
        for k in range(12):
            a.line((GREY, WHITE, .5) if k else RED, (5 + k * 5, 12 + d), (5 + k * 5, 2 + d)), a.box((GREY, WHITE, .5) if k else RED, 4 + k * 5, 0, 4, 14 + d)
        if bad == 1:
            a.ball((BROWN, RED, .3), 40, 19, 22, 7), a.ball((BROWN, YELLOW, .3), 36, 18, 13, 3)
    elif n == "drive":
        a.box((GREY, DARK, .35), 0, 0, w, h), a.bevel(0, 0, w, h, WHITE, K), a.box(K, 6, h - 15, w - 12, 5), a.ball((GREY, WHITE, .6), w / 2, 26, 18), a.ball(K, w / 2, 26, 7), a.ball(GREY, w / 2, 26, 4), a.box(BROWN, w / 2 + 14, 22, 22, 8)
        if bad == 1:
            a.ball((NONE, BROWN, .7), w / 2 + 22, 27, 14, 9)
        if bad == 2:                            # lunch
            a.poly((YELLOW, BROWN, .4), (18, h - 20), (66, h - 23), (70, h - 7), (20, h - 5)), a.poly(WHITE, (20, h - 17), (68, h - 19), (69, h - 11), (20, h - 9)), a.poly(RED, (20, h - 14), (69, h - 16), (69, h - 13), (20, h - 11)), a.ball(RED, 50, h - 7, 4, 3)
    elif n == "fan":
        a.round((DARK, K, .4), 0, 0, w, h, 4), a.ball((GREY, DARK, .5), w / 2, h / 2, w / 2 - 4)
        for k in range(5):
            t = k / 5 * math.tau
            a.poly(K, (w / 2, h / 2), (w / 2 + 21 * math.cos(t), h / 2 + 21 * math.sin(t)), (w / 2 + 21 * math.cos(t + .7), h / 2 + 21 * math.sin(t + .7)))
        a.ball(RED if bad != 2 else BROWN, w / 2, h / 2, 6)
        if bad == 1:                            # no cat has been named
            rng = np.random.RandomState(2)
            for _ in range(46):
                x, y, t = rng.randint(6, w - 6), rng.randint(6, h - 6), rng.rand() * 6.3
                a.line(K if rng.rand() < .7 else GREY, (x, y), (x + 9 * math.cos(t), y + 9 * math.sin(t)), (x + 12 * math.cos(t + .8), y + 12 * math.sin(t + .8)))
    a.rim(K)
    return a


PARTS = [("fuse", 52, 20), ("psu", 100, 62), ("caps", 64, 36), ("cpu", 104, 26), ("rom", 66, 24), ("ram", 110, 40), ("video", 48, 44), ("crystal", 42, 28), ("battery", 54, 24), ("keyb", 72, 24), ("drive", 104, 60), ("fan", 56, 56)]
BADS = [1, 2, 1, 2, 2, 1, 1, 1, 2, 2, 2, 2]


def board(c=(GREEN, K, .3), tray=(GREY, WHITE, .4), seed=1):
    a = Art(344, 226)
    a.round(tray, 2, 2, 340, 222, 6), a.round((DARK, K, .4), 9, 9, 326, 208, 3), a.box(c, 14, 14, 316, 198)
    rng = np.random.RandomState(seed)
    L = (LIME if c[0] == GREEN else YELLOW if c[0] == BROWN else CYAN)
    for _ in range(64):
        x, y = rng.randint(4, 78) * 4, rng.randint(4, 50) * 4
        p = [(x, y)]
        for k in range(3):
            d, l = rng.randint(4), rng.randint(2, 9) * 4
            x, y = np.clip(x + (l, -l, l, 0)[d], 18, 324), np.clip(y + (0, 0, l, l)[d], 18, 206)
            p.append((int(x), int(y)))
        a.line(L if rng.rand() < .5 else c, *p), a.box(GREY, p[-1][0] - 1, p[-1][1] - 1, 3, 3), a.box(GREY, p[0][0] - 1, p[0][1] - 1, 3, 3)
    for _ in range(16):
        x, y = rng.randint(20, 310), rng.randint(20, 200)
        a.box((BROWN, YELLOW, .4), x, y, 10, 4), a.box(RED, x + 2, y, 1, 4), a.box(K, x + 5, y, 1, 4), a.box(GREY, x - 3, y + 1, 3, 1), a.box(GREY, x + 10, y + 1, 3, 1)
    for x, y in ((18, 18), (325, 18), (18, 207), (325, 207)):
        a.ball(GREY, x, y, 4), a.line(K, (x - 2, y - 2), (x + 2, y + 2))
    a.rim(K)
    return a


if __name__ == "__main__":
    import people, cases
    p = Art(W, H)
    st = street(1)
    p.paste(st, 14, 42), p.paste(car((RED, K, .1)), 60, 168)
    p.paste(shop(), 0, 0)
    p.paste(people.make("granny"), 350 - 90, 92)
    p.paste(counter(), 0, 288), p.paste(till(), 530, 204), p.paste(phone(), 20, 250), p.paste(cat(2), 430, 236)
    p.image().convert("RGB").resize((1280, 800), 0).save(sys.argv[1] + "_shop.png")
    b = Art(W, H, NAVY)
    b.paste(bench(), 0, 16)
    b.paste(board(), 148, 52)
    x = y = 0
    for k in range(12):
        w, h = PARTS[k][1:]
        if x + w > 300:
            x, y = 0, y + 66
        b.paste(part(k, BADS[k]), 166 + x, 70 + y)
        x += w + 10
    b.image().convert("RGB").resize((1280, 800), 0).save(sys.argv[1] + "_bench.png")
