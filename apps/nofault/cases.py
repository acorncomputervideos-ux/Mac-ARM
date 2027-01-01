"""The eight computers that come across the counter (original designs, in the
manner of the decade; none of them was ever made). Each is about 340 by 220
and says where its screen is."""
from ega import *          # noqa: F401,F403
import ega

W, H = 344, 226
CREAM = (GREY, WHITE, .62)
SHADE = (DARK, GREY, .62)


def keys(a, x, y, cols, rows, w, h, c, under, gap=2, skew=0):
    for r in range(rows):
        for k in range(cols):
            px, py = x + k * (w + gap) + r * skew, y + r * (h + gap)
            a.box(under, px, py + 1, w, h)
            a.box(c, px, py, w, h - 1)


def shadow(a, x, y, w):
    a.ball((NONE, K, .5), x + w / 2, y, w / 2, 9)


def telly(a, x, y, w=190, h=138):
    """The shop's own portable, which everything without a screen borrows."""
    a.line(GREY, (x + w * .45, y + 2), (x + w * .2, y - 30)), a.line(GREY, (x + w * .5, y + 2), (x + w * .78, y - 26))
    a.round((BROWN, K, down(.5, .25)), x, y, w, h, 7)
    a.round((BROWN, YELLOW, wave(2, .1)), x + 2, y + 2, w - 4, 5, 2)
    a.round((DARK, K, .45), x + 6, y + 9, w - 48, h - 18, 8)
    s = (x + 13, y + 16, w - 62, h - 32)
    a.round((K, DARK, lit(.3, .2, -1.2, .7)), *s, 7)
    a.box((GREY, DARK, across(1)), x + w - 37, y + 9, 30, h - 18)
    for k in range(2):
        a.ball(K, x + w - 22, y + 26 + k * 27, 10), a.ball((GREY, WHITE, lit(.3, .2, -1.2, 1)), x + w - 22, y + 25 + k * 27, 8)
        a.line(K, (x + w - 22, y + 25 + k * 27), (x + w - 18, y + 19 + k * 27))
    for k in range(7):
        a.box(K, x + w - 34, y + 74 + k * 5, 24, 2)
    a.box(RED, x + w - 34, y + h - 20, 8, 6)
    return tuple(int(v) for v in s)


def thistle():
    """Thistle 48: rubber keys, no moving parts, and a power supply like a brick."""
    a = Art(W, H)
    shadow(a, 30, 216, 290)
    s = telly(a, 76, 32)
    a.poly((DARK, K, down(1, .1)), (62, 176), (284, 176), (300, 214), (46, 214))
    a.poly(K, (46, 214), (300, 214), (298, 220), (48, 220))
    a.poly((DARK, GREY, .25), (62, 176), (284, 176), (285, 179), (61, 179))
    for r in range(4):
        for k in range(10):
            x, y = 68 - r * 3 + k * (18.4 + r * .5), 183 + r * 7.4
            a.box(K, x, y + 1, 15, 5), a.box((GREY, DARK, .45), x, y, 15, 4)
            a.dots(WHITE, (x + 4, y + 1), (x + 6, y + 1), (x + 4, y + 2))
    for k, c in enumerate((PURPLE, MAGENTA, GREEN)):
        a.poly(c, (262 + k * 7, 214), (268 + k * 7, 214), (256 + k * 7, 177), (250 + k * 7, 177))
    a.text(WHITE, 66, 169, "")
    a.line(DARK, (290, 180), (318, 182), (322, 200), (338, 206), w=2)
    return a, s


def haddock():
    """Haddock 64: a loaf with keys in."""
    a = Art(W, H)
    shadow(a, 20, 216, 310)
    s = telly(a, 70, 28)
    a.round((BROWN, GREY, down(-.9, .85)), 44, 166, 250, 52, 16)
    a.poly((GREY, BROWN, down(.5, .2)), (50, 190), (288, 190), (296, 212), (42, 212))
    a.round((BROWN, K, .35), 44, 206, 250, 13, 6)
    for r in range(4):
        for k in range(15 - r % 2):
            x, y = 62 + r * 3 - (r == 3) * 4 + k * 12.4, 184 + r * 7
            a.box(K, x, y + 1, 11, 6), a.box((BROWN, K, .6), x, y, 11, 4), a.dots(GREY, (x + 4, y + 1), (x + 5, y + 1))
    for r in range(4):
        a.box(K, 262, 185 + r * 7, 18, 6), a.box((GREY, BROWN, .45), 262, 184 + r * 7, 18, 4)
    a.box(GREY, 60, 171, 52, 7), a.box(BROWN, 61, 172, 50, 5)
    for k, c in enumerate((RED, YELLOW, GREEN, BLUE)):
        a.box(c, 64 + k * 4, 173, 3, 3)
    a.box(RED, 268, 172, 7, 3)
    return a, s


def kelso():
    """Kelso Model 2: every school had one, and every one had been leant on."""
    a = Art(W, H)
    shadow(a, 14, 216, 320)
    s = telly(a, 78, 22)
    a.poly((GREY, WHITE, down(-.6, .9)), (40, 158), (304, 158), (316, 192), (28, 192))
    a.poly((GREY, WHITE, .4), (28, 192), (316, 192), (320, 216), (24, 216))
    a.box((DARK, GREY, .4), 24, 214, 297, 5)
    for k in range(18):
        a.box((GREY, DARK, .5), 196 + k * 6, 163, 3, 17)
    a.box(K, 44, 181, 256, 1)
    for k in range(10):
        a.box(RED, 70 + k * 15, 186, 13, 5), a.box(PINK, 70 + k * 15, 185, 13, 2)
    for r in range(4):
        keys(a, 48 + r * 3, 193 + r * 5.6, 17 - r % 2, 1, 12, 5, (K, DARK, .5), K)
    a.text(DARK, 46, 166, "KELSO"), a.box(RED, 90, 166, 3, 8)
    return a, s


def mercat():
    """Mercat PC: a beige box. There is nothing else to say about it, which was the idea."""
    a = Art(W, H)
    shadow(a, 6, 214, 332)
    a.round((GREY, WHITE, across(-.5, .9)), 88, 4, 168, 118, 6)
    a.round((GREY, DARK, .4), 96, 11, 130, 102, 7)
    s = (103, 18, 116, 88)
    a.round((K, DARK, lit(.3, .2, -1.2, .7)), *s, 6)
    for k in range(2):
        a.ball(DARK, 241, 88 + k * 16, 5), a.ball(GREY, 240, 87 + k * 16, 4)
    a.box(K, 230, 14, 21, 7), a.box(GREY, 232, 16, 9, 2)
    a.poly((GREY, DARK, .5), (126, 122), (218, 122), (228, 130), (116, 130))
    a.round((GREY, WHITE, down(-.7, 1)), 42, 130, 260, 56, 3)
    a.box((DARK, GREY, .3), 42, 183, 260, 4)
    for k in range(20):
        a.box((DARK, GREY, .3), 52 + k * 5, 140, 2, 34)
    for k in range(2):
        x = 170 + k * 64
        a.box(DARK, x, 137, 60, 40), a.box((K, DARK, .25), x + 1, 138, 58, 38), a.box(K, x + 5, 155, 50, 3), a.box(GREY, x + 26, 150, 9, 13), a.box(DARK, x + 27, 151, 7, 11)
        a.box(RED, x + 6, 167, 5, 3)
    a.box(K, 52, 133, 42, 5), a.box(CYAN, 54, 135, 24, 1)
    a.box(RED, 290, 178, 8, 6)
    a.poly((GREY, WHITE, .5), (56, 196), (288, 196), (302, 218), (42, 218)), a.box(DARK, 42, 217, 260, 4)
    for r in range(4):
        keys(a, 62 - r * 3, 199 + r * 4.6, 13, 1, 11, 4, WHITE, DARK)
        keys(a, 238 + r, 199 + r * 4.6, 4, 1, 10, 4, (GREY, WHITE, .3), DARK)
    return a, s


def tourist():
    """Tourist Luggable: twenty-eight pounds, with a handle, for people with two sorts of shoulder."""
    a = Art(W, H)
    shadow(a, 20, 214, 304)
    a.round(K, 128, 10, 88, 22, 8), a.round(NONE, 138, 17, 68, 20, 5)
    a.round((GREY, TEAL, .28), 40, 26, 264, 138, 6)
    a.round((DARK, GREY, .25), 40, 156, 264, 10, 4)
    a.round((DARK, K, .35), 50, 35, 244, 120, 4)
    s = (112, 46, 120, 88)
    a.round(K, 106, 41, 132, 98, 6), a.round((K, BROWN, lit(.3, .2, -1.2, .5)), *s, 5)
    for x in (55, 243):
        a.box((GREY, DARK, .45), x, 44, 46, 92), a.box(K, x + 20, 50, 4, 80), a.box(GREY, x + 15, 82, 14, 16), a.box(DARK, x + 16, 83, 12, 14), a.box(RED, x + 5, 126, 5, 3)
    for k in range(2):
        a.ball((GREY, DARK, .3), 150 + k * 40, 147, 5), a.line(WHITE, (150 + k * 40, 147), (153 + k * 40, 144))
    a.poly((GREY, TEAL, .28), (48, 176), (296, 176), (314, 212), (30, 212)), a.box(DARK, 30, 211, 285, 5)
    for r in range(5):
        keys(a, 62 - r * 3, 181 + r * 5.8, 15, 1, 12 + r * .3, 5, (GREY, WHITE, .5) if r else (DARK, GREY, .5), K)
    for k in range(6):
        a.line(K, (160 + k * 5, 166), (162 + k * 5, 169), (160 + k * 5, 172), (162 + k * 5, 176))
    return a, s


def ledger():
    """Ledger 80: does the wages on Thursdays and nothing on Fridays."""
    a = Art(W, H)
    shadow(a, 10, 212, 324)
    a.round((GREY, WHITE, .25), 46, 6, 252, 160, 14)
    a.poly((DARK, GREY, .5), (46, 140), (298, 140), (298, 158), (290, 166), (54, 166), (46, 158))
    a.round(K, 60, 18, 168, 122, 10)
    s = (72, 28, 144, 102)
    a.round((K, GREEN, lit(.3, .2, -1.2, .45)), *s, 8)
    for k in range(2):
        a.box(DARK, 238, 24 + k * 52, 50, 44), a.box(K, 242, 45 + k * 52, 42, 3), a.box(GREY, 257, 40 + k * 52, 11, 13), a.box(LIME, 242, 60 + k * 52, 5, 3)
    a.box(K, 238, 132, 50, 2)
    a.text(DARK, 62, 147, "LEDGER 80")
    a.poly((GREY, WHITE, .25), (44, 172), (300, 172), (316, 210), (28, 210)), a.box(DARK, 28, 209, 289, 5)
    for r in range(5):
        keys(a, 54 - r * 3, 177 + r * 6, 14, 1, 11 + r * .2, 5, (BROWN, K, .55), K)
        keys(a, 246 + r * 2, 177 + r * 6, 4, 1, 11, 5, (TEAL, K, .3), K)
    return a, s


def scrivener():
    """Scrivener: a typewriter's idea of a computer. The printer weighs more than the thinking part."""
    a = Art(W, H)
    shadow(a, 4, 216, 336)
    a.round((GREY, WHITE, .8), 24, 14, 186, 142, 6)
    a.round(DARK, 32, 22, 140, 112, 6)
    s = (38, 28, 128, 100)
    a.round((K, GREEN, lit(.3, .2, -1.2, .45)), *s, 6)
    for k in range(2):
        a.box(DARK, 177, 26 + k * 52, 28, 46), a.box(K, 188, 30 + k * 52, 4, 38), a.box(GREY, 185, 42 + k * 52, 10, 11)
    a.box((DARK, GREY, .5), 24, 150, 186, 8), a.box(GREEN, 36, 141, 22, 3)
    a.round((GREY, WHITE, .7), 222, 92, 116, 64, 5), a.box(K, 230, 98, 100, 8), a.box((DARK, GREY, .5), 222, 146, 116, 11)
    a.poly(WHITE, (240, 100), (240, 34), (246, 26), (324, 22), (318, 34), (318, 100))
    for k in range(8):
        a.box((GREY, DARK, .5), 247, 42 + k * 7, (60, 64, 40, 62, 58, 64, 30, 50)[k], 2)
    a.ball(K, 222, 102, 4, 8), a.ball(K, 338, 102, 4, 8)
    a.poly((GREY, WHITE, .7), (34, 172), (310, 172), (326, 210), (18, 210)), a.box(DARK, 18, 209, 309, 5)
    for r in range(5):
        keys(a, 46 - r * 3, 177 + r * 6, 15, 1, 11 + r * .2, 5, (GREY, WHITE, .15), DARK)
        keys(a, 258 + r * 2, 177 + r * 6, 4, 1, 11, 5, GREEN if r == 4 else (GREY, WHITE, .15), DARK)
    return a, s


def indigo():
    """Indigo One: nine inches of screen, one button, and somebody's whole heart."""
    a = Art(W, H)
    shadow(a, 60, 214, 236)
    a.round((GREY, WHITE, across(-.35, .95)), 96, 8, 142, 178, 9)
    a.poly((GREY, WHITE, .3), (100, 168), (234, 168), (228, 186), (106, 186))
    a.round((GREY, DARK, .45), 108, 21, 118, 94, 7)
    s = (116, 28, 102, 80)
    a.round((K, BLUE, lit(.3, .2, -1.2, .4)), *s, 5)
    a.box(DARK, 166, 142, 54, 4), a.box(K, 168, 143, 50, 2), a.box((GREY, DARK, .4), 186, 139, 14, 10), a.box(K, 168, 143, 50, 2)
    for k, c in enumerate((BLUE, PURPLE, NAVY)):
        a.box(c, 110 + k * 4, 140, 4, 10)
    for k in range(9):
        a.box((DARK, GREY, .5), 112 + k * 13, 176, 9, 3)
    a.poly((GREY, WHITE, .6), (84, 194), (236, 194), (246, 212), (74, 212)), a.box(DARK, 74, 211, 173, 4)
    for r in range(4):
        keys(a, 92 - r * 2.4, 197 + r * 3.8, 13, 1, 9 + r * .3, 3, WHITE, DARK)
    a.round((GREY, WHITE, .6), 268, 190, 30, 24, 5), a.round(DARK, 273, 193, 20, 7, 2), a.round(WHITE, 274, 194, 18, 5, 2)
    a.line(GREY, (283, 190), (280, 176), (256, 180), (238, 172), w=2)
    return a, s


ALL = (thistle, haddock, kelso, mercat, tourist, ledger, scrivener, indigo)
if __name__ == "__main__":
    import sys
    sys.path.insert(0, "../common")
    sheet = Image.new("RGB", (W * 4, H * 2), (60, 90, 110))
    for k, f in enumerate(ALL):
        a, s = f()
        a.rim(K)
        im = a.image().convert("RGB")
        m = Image.fromarray(((a.a != NONE) * 255).astype("uint8"))
        sheet.paste(im, (k % 4 * W, k // 4 * H), m)
    sheet.save(sys.argv[1])
