"""The customers (original): heads and shoulders behind a counter, 120 by 210."""
from ega import *          # noqa: F401,F403

W, H = 130, 214
FAIR, TAN, DEEP = (PINK, WHITE, .5), (BROWN, PINK, .5), (BROWN, K, .25)
LINE = {FAIR: BROWN, TAN: K, DEEP: K}


def person(skin=FAIR, hair=None, hat=None, body=None, face=None, build=1.0, mouth="smile", brow=BROWN):
    a = Art(W, H)
    cx, hw = 64, 23 * (.9 + .1 * build)
    if hair:
        hair(a, cx, True)
    a.poly(skin, (cx - 9, 78), (cx + 9, 78), (cx + 12, 104), (cx - 12, 104))
    body(a, cx, build)
    a.ball((BROWN, RED, .2) if skin == FAIR else (K, BROWN, .5), cx, 90, 11, 6) if False else None
    a.ball(skin, cx, 58, hw, 29), a.ball(skin, cx, 68, hw * .86, 22)
    for s in (-1, 1):
        a.ball(skin, cx + s * hw, 60, 4, 7)
    L = LINE[skin]
    for s in (-1, 1):                           # eyes
        a.ball(WHITE, cx + s * 9, 57, 4.4, 3.2), a.box(K, cx + s * 9 - 1, 55, 3, 5), a.dots(WHITE, (cx + s * 9 + 1, 56))
        a.line(brow, (cx + s * 4, 50), (cx + s * 9, 48), (cx + s * 14, 50), w=2)
    a.line(L, (cx, 57), (cx - 3, 67), (cx + 2, 69))
    {"smile": lambda: (a.line(L, (cx - 8, 76), (cx - 3, 79), (cx + 4, 79), (cx + 9, 75), w=1.6)),
     "flat": lambda: a.line(L, (cx - 7, 78), (cx + 7, 78), w=1.6),
     "sad": lambda: a.line(L, (cx - 8, 80), (cx, 76), (cx + 8, 80), w=1.6),
     "grin": lambda: (a.poly(K, (cx - 10, 74), (cx + 10, 74), (cx + 5, 82), (cx - 5, 82)), a.box(WHITE, cx - 7, 75, 15, 3)),
     "lips": lambda: (a.ball(RED, cx, 78, 7, 2.6), a.box(K, cx - 5, 78, 11, 1))}[mouth]()
    if hair:
        hair(a, cx, False)
    if face:
        face(a, cx)
    if hat:
        hat(a, cx)
    a.rim(K)
    return a


def shoulders(c, top=100, wide=50, neck=14):
    def f(a, cx, b):
        w = wide * b
        a.poly(c, (cx - neck, top), (cx + neck, top), (cx + w * .8, top + 10), (cx + w, top + 26), (cx + w * 1.06, H), (cx - w * 1.06, H), (cx - w, top + 26), (cx - w * .8, top + 10))
        for s in (-1, 1):
            a.line(K, (cx + s * w * .72, H), (cx + s * w * .7, top + 46))
    return f


def suit(c, shirt, tie, pads=1.0):
    def f(a, cx, b):
        shoulders(c, wide=50 * pads)(a, cx, b)
        a.poly(shirt, (cx - 13, 99), (cx + 13, 99), (cx, 160))
        a.poly(tie, (cx - 4, 104), (cx + 4, 104), (cx + 6, 145), (cx, 154), (cx - 6, 145)), a.box(K, cx - 4, 110, 9, 1)
        for s in (-1, 1):
            a.line(K, (cx + s * 14, 100), (cx + s * 24, 122), (cx + s * 16, 126), (cx, 164))
        a.line(K, (cx, 164), (cx, H)), a.ball(K, cx + 5, 180, 2), a.box(WHITE, cx + 26, 132, 12, 4)
    return f


def jumper(c, stripe=None, zig=False):
    def f(a, cx, b):
        shoulders(c)(a, cx, b)
        m = a.a.copy()
        if stripe is not None:
            for y in range(118, H, 16):
                if zig:
                    a.line(stripe, *[(x, y + (6 if (x // 8) % 2 else 0)) for x in range(0, W, 8)], w=3)
                else:
                    a.box(stripe, 0, y, W, 7)
            a.a[m == NONE] = NONE
        a.poly((DARK, K, .3), (cx - 15, 99), (cx + 15, 99), (cx + 9, 110), (cx - 9, 110)), a.poly(WHITE, (cx - 14, 97), (cx - 1, 104), (cx - 8, 112)), a.poly(WHITE, (cx + 14, 97), (cx + 1, 104), (cx + 8, 112))
    return f


def cardigan(a, cx, b):
    shoulders((PURPLE, MAGENTA, .25))(a, cx, b)
    a.poly((WHITE, PINK, .2), (cx - 12, 99), (cx + 12, 99), (cx + 5, H), (cx - 5, H))
    for k in range(13):
        a.ball(WHITE, cx - 18 + k * 3, 106 + 9 * math.sin(k / 12 * math.pi), 2)
    for k in range(5):
        a.ball(YELLOW, cx + 9, 132 + k * 17, 2.5)


def boiler(a, cx, b):
    shoulders((NAVY, BLUE, .35))(a, cx, b)
    a.poly(GREY, (cx - 12, 99), (cx + 12, 99), (cx, 122)), a.line(WHITE, (cx, 122), (cx, H))
    a.box(K, cx + 16, 136, 24, 22), a.box((NAVY, BLUE, .6), cx + 17, 137, 22, 20), a.box(YELLOW, cx + 22, 128, 3, 12), a.box(RED, cx + 28, 130, 3, 10)


def leather(a, cx, b):
    shoulders((K, DARK, .35))(a, cx, b)
    a.poly(WHITE, (cx - 13, 99), (cx + 13, 99), (cx + 8, H), (cx - 8, H)), a.text(RED, cx - 8, 134, "NO")
    for s in (-1, 1):
        a.line(GREY, (cx + s * 12, 104), (cx + s * 10, H))
        for k in range(5):
            a.dots(WHITE, *[(cx + s * (22 + k * 5) + q, 116 + k * 2) for q in (0, 1)])


def leggings(a, cx, b):                         # an aerobics teacher, in everything at once
    shoulders((MAGENTA, PINK, .3), wide=44)(a, cx, b)
    a.poly(CYAN, (cx - 30, 104), (cx - 20, 101), (cx + 4, H), (cx - 12, H))


def gown(a, cx, b):
    shoulders((BROWN, GREEN, .3))(a, cx, b)
    m = a.a.copy()
    for k in range(14):                         # tweed
        a.line((BROWN, K, .5), (cx - 60 + k * 9, H), (cx - 50 + k * 9, 110))
    a.a[m == NONE] = NONE
    a.poly(WHITE, (cx - 13, 99), (cx + 13, 99), (cx, 128))
    a.poly(RED, (cx - 11, 106), (cx, 111), (cx - 11, 118)), a.poly(RED, (cx + 11, 106), (cx, 111), (cx + 11, 118)), a.ball(PINK, cx, 112, 3)


# ---- hair: called for what is behind the head, and again for what is in front ----
def perm(c, big=1.0):
    def f(a, cx, back):
        n = 15 if back else 9
        for k in range(n):
            t = math.pi * (1.16 - 1.32 * k / (n - 1)) if not back else math.pi * (1.35 - 1.7 * k / (n - 1))
            r = (29 if back else 24) * big
            a.ball(c, cx + r * math.cos(t), (52 if back else 46) - r * .95 * math.sin(t), 10 * big if back else 7)
    return f


def mullet(c):
    def f(a, cx, back):
        if back:
            a.round(c, cx - 28, 34, 56, 74, 14)
        else:
            a.poly(c, (cx - 25, 58), (cx - 26, 36), (cx - 14, 24), (cx + 14, 24), (cx + 26, 36), (cx + 25, 58), (cx + 20, 42), (cx + 6, 38), (cx - 2, 44), (cx - 10, 37), (cx - 20, 43))
    return f


def short(c, part=-6):
    def f(a, cx, back):
        if not back:
            a.poly(c, (cx - 24, 56), (cx - 25, 38), (cx - 14, 27), (cx + 12, 26), (cx + 25, 38), (cx + 24, 56), (cx + 20, 44), (cx + part + 4, 36), (cx + part, 42), (cx - 20, 45))
    return f


def bald(c):
    def f(a, cx, back):
        if not back:
            for s in (-1, 1):
                a.ball(c, cx + s * 23, 52, 5, 10)
            a.line(WHITE, (cx - 8, 34), (cx - 3, 32))
    return f


def bun(c):
    def f(a, cx, back):
        if back:
            a.ball(c, cx, 26, 14, 11), a.ball(c, cx, 46, 27, 22)
        else:
            a.poly(c, (cx - 25, 56), (cx - 24, 38), (cx, 27), (cx + 24, 38), (cx + 25, 56), (cx + 18, 42), (cx, 36), (cx - 18, 42))
    return f


def spikes(c, d):
    def f(a, cx, back):
        if not back:
            for k in range(7):
                x = cx - 21 + k * 7
                a.poly(c if k % 2 else d, (x - 6, 42), (x + (k - 3) * 3.4, 8 + abs(k - 3) * 4), (x + 6, 42))
            a.ball(c, cx, 40, 22, 7)
    return f


def fringe(c, long=40):
    def f(a, cx, back):
        if back:
            a.round(c, cx - 30, 28, 60, 38 + long, 16)
        else:
            a.poly(c, (cx - 27, 66), (cx - 27, 38), (cx - 12, 25), (cx + 12, 25), (cx + 27, 38), (cx + 27, 66), (cx + 22, 48), (cx - 22, 48))
    return f


# ---- things on faces ----
def specs(c=K, big=0, chain=False):
    def f(a, cx):
        for s in (-1, 1):
            m = a.a.copy()
            a.round(c, cx + s * 10 - 8 - big, 50 - big, 17 + 2 * big, 14 + 2 * big, 5)
            x0, y0, w, h = cx + s * 10 - 6 - big, 52 - big, 13 + 2 * big, 10 + 2 * big
            q = (a.x >= x0) & (a.x < x0 + w) & (a.y >= y0) & (a.y < y0 + h)
            a.a[q] = m[q]
            a.line(WHITE, (x0 + 2, y0 + 3), (x0 + 4, y0 + 1))
            a.line(c, (cx + s * (18 + big), 55), (cx + s * 24, 54), w=1.5)
        a.box(c, cx - 2, 55, 5, 2)
    return f


def tash(c, beard=False):
    def f(a, cx):
        if beard:
            a.poly(c, (cx - 24, 62), (cx - 15, 72), (cx + 15, 72), (cx + 24, 62), (cx + 20, 86), (cx, 98), (cx - 20, 86)), a.ball(RED, cx, 79, 6, 2)
        a.poly(c, (cx, 70), (cx + 8, 70), (cx + 14, 77), (cx, 75), (cx - 14, 77), (cx - 8, 70))
    return f


def blush(a, cx):
    for s in (-1, 1):
        a.ball((PINK, RED, .4), cx + s * 15, 67, 4, 3), a.ball(YELLOW, cx + s * 24, 70, 3)
        a.line(BLUE, (cx + s * 4, 52), (cx + s * 9, 50.5), (cx + s * 14, 52), w=2)


def both(*fs):
    return lambda a, cx: [f(a, cx) for f in fs]


def bobble(c, d):
    def f(a, cx):
        m = a.a.copy()
        a.ball(c, cx, 36, 27, 20), a.a.__setitem__(slice(46, None), m[46:]), a.box(d, cx - 28, 37, 56, 9), a.ball(d, cx, 14, 8)
        for k in range(8):
            a.box(c, cx - 26 + k * 7, 38, 2, 7)
    return f


def cap(c):
    def f(a, cx):
        a.ball(c, cx, 37, 26, 16), a.poly(c, (cx - 27, 36), (cx + 27, 36), (cx + 34, 45), (cx - 27, 45)), a.line(K, (cx - 26, 41), (cx + 32, 44))
    return f


def band(c):
    return lambda a, cx: (a.poly(c, (cx - 25, 37), (cx + 25, 37), (cx + 25, 44), (cx - 25, 44)), a.line(WHITE, (cx - 23, 40), (cx + 23, 40)))


def helmet(a, cx):
    a.poly((NAVY, K, .5), (cx - 25, 46), (cx - 20, 18), (cx - 8, 4), (cx + 8, 4), (cx + 20, 18), (cx + 25, 46)), a.poly(K, (cx - 30, 48), (cx, 42), (cx + 30, 48), (cx, 51))
    a.ball(GREY, cx, 28, 7), a.ball(WHITE, cx, 28, 3), a.box(GREY, cx - 2, 2, 4, 5)


def police(a, cx, b):
    shoulders((NAVY, K, .5))(a, cx, b)
    for k in range(5):
        a.ball(GREY, cx, 114 + k * 20, 3)
    a.box(WHITE, cx - 46, 116, 14, 4), a.box(WHITE, cx + 33, 116, 14, 4), a.line(GREY, (cx + 4, 134), (cx + 18, 140), (cx + 26, 132))


def wizard(a, cx):
    a.poly((PURPLE, NAVY, .4), (cx - 30, 42), (cx + 6, -6), (cx + 30, 42)), a.ball((PURPLE, NAVY, .6), cx, 42, 38, 7)
    for x, y in ((cx - 8, 26), (cx + 9, 32), (cx + 4, 12)):
        a.line(YELLOW, (x - 3, y), (x + 3, y)), a.line(YELLOW, (x, y - 3), (x, y + 3))


ALL = {
    "granny": dict(hair=perm((GREY, WHITE, .75)), body=cardigan, face=both(blush, specs(PURPLE, 2)), mouth="smile", brow=GREY),
    "yuppie": dict(hair=short((BROWN, K, .6), 8), body=suit((DARK, GREY, .25), (WHITE, CYAN, .3), RED, 1.16), mouth="grin", brow=K),
    "kid": dict(hair=mullet((BROWN, YELLOW, .25)), body=jumper((RED, PINK, .2), WHITE, True), hat=bobble(NAVY, YELLOW), build=.8, mouth="smile"),
    "punk": dict(hair=spikes(LIME, GREEN), body=leather, mouth="flat", brow=K),
    "teacher": dict(hair=bald((GREY, WHITE, .4)), body=gown, face=specs(K), mouth="flat", brow=GREY),
    "plumber": dict(hair=short(K), body=boiler, face=tash(K), hat=cap((DARK, GREY, .4)), build=1.14, mouth="flat", brow=K),
    "keepfit": dict(skin=TAN, hair=perm((BROWN, YELLOW, .4), 1.18), body=leggings, hat=band(CYAN), mouth="grin"),
    "doctor": dict(skin=DEEP, hair=bun(K), body=suit((WHITE, GREY, .2), (CYAN, WHITE, .4), NAVY), face=specs(RED, 1), mouth="smile", brow=K),
    "author": dict(hair=fringe((RED, BROWN, .4)), body=jumper((GREEN, K, .35), LIME), face=blush, mouth="lips"),
    "bobby": dict(hair=short((BROWN, K, .3)), body=police, hat=helmet, face=tash((BROWN, K, .3)), build=1.08, mouth="flat"),
    "wizard": dict(hair=fringe((GREY, WHITE, .5), 60), body=shoulders((PURPLE, NAVY, .4)), hat=wizard, face=tash((GREY, WHITE, .6), True), mouth="flat", brow=WHITE),
    "rival": dict(skin=FAIR, hair=mullet((YELLOW, BROWN, .3)), body=suit((CYAN, WHITE, .35), (MAGENTA, PINK, .4), YELLOW, 1.2), face=tash(BROWN), mouth="grin"),
    "stranger": dict(skin=TAN, hair=fringe((K, PURPLE, .4), 24), body=jumper((PURPLE, NAVY, .4)), face=specs(K, 1), mouth="smile", brow=K),
}


def make(name):
    return person(**ALL[name])


if __name__ == "__main__":
    import sys
    sheet = Image.new("RGB", (W * 7, H * 2), (110, 90, 60))
    for k, n in enumerate(ALL):
        a = make(n)
        sheet.paste(a.image().convert("RGB"), (k % 7 * W, k // 7 * H), Image.fromarray(((a.a != NONE) * 255).astype("uint8")))
    sheet.save(sys.argv[1])
