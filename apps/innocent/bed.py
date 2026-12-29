"""The human upstairs (original): asleep, not quite asleep, and on the way."""
from scene import Scene
from things import GOWN, HAIR, INK, PYJ, SKIN

BW, BH = 150, 66                                # its corner is at 160, 13 upstairs


def _head(p, x, y, awake):                      # x, y: the middle
    p.oval(x - 11, y - 10, 21, 20, HAIR, -.5), p.oval(x - 7, y - 9, 18, 19, SKIN)
    p.poly([(x - 9, y + 2), (x - 11, y - 6), (x - 5, y - 11), (x + 5, y - 11), (x + 9, y - 6), (x + 2, y - 6), (x - 4, y - 2)], HAIR)
    for a, b in ((-10, -10), (-4, -13), (3, -13)):
        p.poly([(x + a, y + b + 5), (x + a + 1, y + b - 1), (x + a + 5, y + b + 4)], HAIR, .5)


def bed(n):
    """0-3 asleep, breathing; 4 an eye open; 5 sitting up; 6 gone"""
    p = Scene(BW, BH, True)
    c, up = 0xc84860, (0, 1, 2, 1, 0, 0, 0)[n]
    if n == 6:
        p.poly([(44, 60), (50, 45), (62, 42), (70, 48), (90, 44), (138, 48), (141, 61)], c, -.3), p.poly([(44, 60), (50, 45), (62, 42), (66, 50), (56, 60)], 0xf8e8e0, 0)
    else:
        if n == 5:
            p.poly([(42, 50), (44, 26), (64, 26), (68, 50)], PYJ), p.lit(60, 26, 8, 24, -1), _head(p, 53, 17, True)
            for e in (54, 60):
                p.box(e - 2, 13, 5, 6, 0xffffff), p.box(e, 15, 2, 3, INK)
            p.box(55, 22, 6, 1, 0x702838)
        else:
            _head(p, 34, 36, False)             # lying: the face is up
            for e in (35, 41):
                if n == 4 and e == 41:
                    p.box(e - 1, 33, 4, 4, 0xffffff), p.box(e + 1, 34, 2, 2, INK)
                else:
                    p.box(e - 1, 35, 4, 1, INK, 2)
            p.oval(37, 40, 5, 4 + (n in (1, 2)), 0x702838)
        p.poly([(44, 60), (46, 47), (58, 42 - up), (84, 38 - up), (106, 42 - up), (128, 36), (136, 42), (141, 61)], c)
        p.poly([(44, 60), (46, 47), (58, 42 - up), (66, 42 - up), (60, 60)], 0xf8e8e0, 0)
        p.line([(58, 43 - up), (84, 39 - up), (106, 43 - up), (128, 37)], c, 1.5)
    for x in range(70, 138, 17):                # the quilt
        p.line([(x, 46), (x - 4, 60)], c, -1.4)
    p.line([(62, 53), (140, 53)], c, -1.4)
    for x in range(76, 136, 17):
        p.oval(x, 47, 4, 4, 0xf8d070, -.3)
    p.poly([(44, 60), (141, 60), (141, 64), (46, 64)], c, -1.2)
    p.outline(INK)
    return p


def beds():
    return [("BED", [bed(n) for n in range(7)])]
