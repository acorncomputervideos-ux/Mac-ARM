#!/usr/bin/env python3
"""The people of Death Takes the Sleeper (original pixel art;
docs/SLEEPER.md), cut out with the scissors of the first case
(apps/tessel/cast.py).
    python3 apps/sleeper/folk.py OUT.png     everybody"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tessel"))
import cast  # noqa: E402
from cast import Fig, X0, arm, bow, hands, leg, suit, tessel  # noqa: E402

cast.HEADS.update({
    # a turban with a brooch, a long nose, and eyebrows that have read everything
    "thorne": ("s f4d0b4 S cc987c h 3c2430 b 5c2c74 B 8c50a8 g f0d068 e 203040 w ffffff m a82040 k 2c1c28 r e8a090", """
....BBBBb....
..BBBbbbbbb..
.BBbbBBbbbbb.
.BbbbbbgBbbb.
.bbBBbbgbbbB.
.hhbbbbbbbbb.
.hhskksskks..
.hhsswesswe..
.hhssssssSss.
..ssrssssSS..
...ssmmmms...
...Ssssss....
....SSSS.....
"""),
    "rannoch": ("s f8d8c4 S d8a08c h a04420 H d07838 e 2c5c44 w ffffff m b84c50 r f0a898 f e0a080", """
...HHHHhh....
..HHhhHHhhh..
.HHhhhhhHhhh.
.HhhhssshhhH.
.HhhsssssshH.
.HhsSSssSSs..
.HhsswesswesH
.HhsfssssSsh.
.hhsrssssrsh.
.hh.ssmmms...
.h..Ssssss...
.....SSS.....
"""),
    "tulloch": ("s ec9c80 S bc6c54 h d89048 H f0b870 e 283040 w ffffff m 8c3028 n e0786c b 2c4c3c B 4c7c5c r c83038", """
.....rr......
...BBrrbb....
..BBbbbbbbb..
.Bbbbbbbbbbb.
.rbrbrbrbrbr.
.hhssssssssS.
.hhShhsshhS..
.hssswesswes.
.hssssssnnss.
.HHssHHHHHHH.
.HHHHHHhHHHHH
.HHHHHmmmHHH.
..HHHHHHHHH..
...HHHHHHH...
"""),
    "kilbrannan": ("s f0ccb8 S c8988c h d8d8e0 H f8f8ff e 304868 w ffffff m a83850 g f0d880 r e8a8a0 k a0a0b0", """
....HHHHh....
...HHhhHHh...
..gHggHggHg..
.HHHhhHHhhHh.
.HhhhssshhhH.
.HhssssssshH.
.hhsSSssSSsh.
.hhsswesswe..
.hhSsssssSs..
..ssrssssSS..
...ssmmmss...
...SsssssS...
....SSSS.....
"""),
    "tibbs": ("s f4c8a8 S cc9474 h 4c2c1c H 7c5034 e 201820 w ffffff m a04840 k 3c2418 n f0a890", """
...hhhhhh....
..hHHhhhhh...
.hHhhhhhhhh..
.hhhhssssh...
.hhsssssssS..
..hskkskkkS..
..hsswesswe..
..ssssssnns..
...ssskkkss..
...sswwwwms..
...Ssmmmms...
....SssssS...
.....SSS.....
"""),
    "sinclair": ("s 9c6844 S 6c442c h 18141c H 3c3440 e 140c10 w ffffff m 7c2c34 g c8d0d8 r b07850", """
....hhhhh....
...hhHHhhh...
..hhHhhhhhh..
.hhhhhhhhhhh.
.hhhsssssshh.
.hhssssssssh.
.hhggggsgggg.
.hhsgwegsgweg
..hsggggsggg.
..sssssssSs..
...ssmmmms...
...Ssssss....
....SSSS.....
"""),
    "mcphee": ("s ecb898 S bc8064 h b0a8a0 H d8d0c8 b 1c2c50 B 3c5484 g e8c050 k 101018 e 283850 w ffffff m 8c4038", """
...BBBBBB....
..Bbbbbbbbb..
..bbggggbbb..
..kkkkkkkkkk.
..hkkkkkkkkkk
..hssssssss..
..hSSSssSSS..
..hsswesswe..
..hssssssSs..
..hsssssSSs..
...sSmmmmS...
...SsssssS...
....SssS.....
.....SS......
"""),
    "tosh": ("s ec9880 S b86850 h f0f0f0 H ffffff b 24302c B 44584c g e8c050 k 101410 e 203040 w ffffff m 8c3028 n e06c60", """
...BBBBBBB...
..Bbbbbbbbbb.
..bbbbggbbbb.
.kkkkkkkkkkkk
..sssssssss..
.hssSSssSSsh.
.hssswesswesh
.hsssssnnnsh.
.HHsnssnnnHH.
.HHHHHHHHHHHH
..HHHHmmHHHH.
..HHHHHHHHHH.
...HHHHHHHH..
.....HHHH....
"""),
    "pocock": ("s f4ccac S d09878 h 201820 H 484050 b f8f8ff B d0d4e4 e 201820 w ffffff m a84848 r f0a090", """
...bbbbbb....
.bbbBbbbbbb..
bbbbbbBbbbbb.
.bBbbbbbbBb..
..BBBBBBBBB..
..bbbbbbbbb..
..hssssssss..
..hsHHssHHs..
..hsswesswe..
..hssssssSs..
..sshhsshhs..
...hsmmmssh..
...Ssssss....
....SSSS.....
"""),
    "rab": ("s c88c70 S 8c5844 h 34282c H 5c4c50 b 28303c B 48566c e 101018 w ffffff m 7c2c28 d 50383a", """
..BBBBBBB....
.BBbbbbbbbb..
.Bbbbbbbbbbb.
.bbbbbbbbbbbb
..hdsssssss..
..hsSSssSSS..
..hsswesswe..
..dssssssSss.
..ddsssssSs..
..hdhhhhhhd..
..hhhhmmmhh..
...hhhhhhhh..
....hhhhh....
"""),
    "orr": ("s f0c0a4 S c08870 h c8a878 H e8cca0 g b8c8d0 e 304858 w ffffff m a05048 n f09888 b 6c4c3c B 94705c", """
.....BB......
...BBBBbb....
..BBbbbbbb...
.BbBbBbBbBb..
.bBbBbBbBbB..
..hssssssss..
.hhggggsggg..
.HhgwegsgweH.
..hggggsgggH.
..ssssssnns..
..Hssssssss..
..HHsmmmmsH..
...HHHHHHH...
....HHHH.....
"""),
    "mackay": ("s f4b89c S c8806c h c86830 H e89858 b 1c2440 B 3c4c7c t d8dce4 e 285038 w ffffff m a84840 r f08878 k 101420 n e88878", """
...BBBBBB....
..Bbbbbbbbb..
..bbbttbbbb..
..kkkkkkkkkk.
.hhkkkkkkkkkk
.hhssssssss..
.hhsSSssSSs..
..hsswesswe..
..rrssssnrr..
..rrsssssrr..
...ssmmmms...
...Sssssss...
....SSSSS....
"""),
    "crole": ("s e8c4a4 S b8886c h 5c5058 H 8c8088 e 384028 w e8e8d8 m 8c4048 g e8c860 k 3c3040", """
.............
....hhhhh....
..hhHHHhhhh..
.hhhHhhhhhhh.
.hhssssssshh.
.hsssssssss..
..skkSsSkkk..
..sswesgggg..
..sssssgweg..
..SssssgggS..
..sssssSSs...
...skkkkks...
...SsmmmsS...
....SssSg....
....SSSS.g...
"""),
})

PEOPLE = "freddie lawes thorne rannoch tulloch kilbrannan tibbs sinclair mcphee tosh pocock rab orr mackay crole".split()


def gown(f, sh, hy, c, trim, low=9, w=5, folds=.08):
    for dx in (-2, 2):
        leg(f, X0 + dx, hy + 4, 0, 0, 0xc8a890, 0x201820, 3, 2)
    f.cut([(X0 - w, sh + 2), (X0 - 2, sh), (X0 + 2, sh), (X0 + w, sh + 2), (X0 + w, sh + 9), (X0 + w + 2, hy + low), (X0 - w - 2, hy + low), (X0 - w, sh + 9)], c, folds)
    f.cut([(X0 - 2, sh), (X0 + 2, sh), (X0, sh + 5)], trim)


def person(name, mouth=0, blink=False, g=0):
    if name in ("freddie", "lawes"):
        return cast.person(name, mouth, blink, g)
    f = Fig()
    sh, hy, hx = 25, 40, X0 - 6
    if name == "thorne":                # plum velvet, a fur that has seen better foxes, and jet to the waist
        gown(f, sh, hy, 0x4c1c5c, 0xf4d0b4, 12, 6)
        f.cut([(X0 - 7, sh + 1), (X0 - 2, sh - 1), (X0 + 2, sh - 1), (X0 + 7, sh + 1), (X0 + 6, sh + 5), (X0 + 2, sh + 3), (X0 - 2, sh + 3), (X0 - 6, sh + 5)], 0x8c5838, .2)
        for k in range(13):
            f.dot(X0 - 3 + k * .5, sh + 13 - abs(k - 6) * 1.5, 0x100c18 if k % 3 else 0x9888b8)
        hands(f, 6, sh, 0x5c2470, 0xf4d0b4, g, 0x8c5838)
        if g == 0:
            f.line(X0 + 8, sh + 14, X0 + 11, sh + 9, 0x181018), f.dot(X0 + 11, sh + 8, 0xe8c860)
    elif name == "rannoch":             # good grey tweed, mended
        gown(f, sh, hy, 0x6c7c80, 0xf0e8d8, 9)
        f.line(X0 - 5, sh + 13, X0 + 5, sh + 13, 0x3c484c), f.dot(X0, sh + 5, 0x58a878), f.dot(X0 + 1, sh + 5, 0x98e0b0)
        hands(f, 5, sh, 0x7c8c90, 0xf8d8c4, g, 0xf0e8d8, 3)
    elif name == "tulloch":
        sh, hy = 27, 42
        for dx in (-4, 4):
            leg(f, X0 + dx, hy + 2, 0, 0, 0xe8c0a8, 0x201814, 4, 3, 0xe8e4d8)
            f.cut([(X0 + dx - 2, 49), (X0 + dx + 2, 49), (X0 + dx + 1.5, 54), (X0 + dx - 1.5, 54)], 0x8c3034)
        f.cut([(X0 - 7, hy - 1), (X0 + 7, hy - 1), (X0 + 10, hy + 8), (X0 - 10, hy + 8)], 0x2c5040, .1)
        for y in range(hy, hy + 9):
            for x in range(X0 - 11, X0 + 12):
                if f.on[y, x] and ((x + 40) % 5 == 0 or (y - hy) % 4 == 1):
                    f.dot(x, y, 0xa83038 if (x + 40) % 5 else 0x1c2c4c)
        f.cut([(X0 - 8, sh + 1), (X0 - 4, sh), (X0 + 4, sh), (X0 + 8, sh + 1), (X0 + 9, sh + 9), (X0 + 9, hy + 1), (X0 - 9, hy + 1), (X0 - 9, sh + 9)], 0x54503c, .04)
        f.cut([(X0 - 3, sh), (X0 + 3, sh), (X0 + 1, sh + 9), (X0 - 1, sh + 9)], 0xf0ecdc), f.line(X0, sh + 1, X0, sh + 7, 0x8c3034)
        f.cut([(X0 - 2, hy + 2), (X0 + 2, hy + 2), (X0 + 2, hy + 6), (X0 - 2, hy + 6)], 0xe0d8c8), f.dot(X0, hy + 2, 0xe8c860), f.dot(X0 - 1, hy + 6, 0x201820), f.dot(X0 + 1, hy + 6, 0x201820)
        hands(f, 9, sh, 0x54503c, 0xec9c80, g, 0xf0ecdc, 5)
    elif name == "kilbrannan":
        gown(f, sh, hy, 0x384868, 0xf0ccb8, 14, 6, .1)
        f.cut([(X0 - 8, sh + 3), (X0 - 2, sh), (X0 + 2, sh), (X0 + 8, sh + 3), (X0 + 7, sh + 11), (X0, sh + 7), (X0 - 7, sh + 11)], 0xb8a8c0, .12)
        for k in range(7):
            f.dot(X0 - 3 + k, sh + 5 - abs(k - 3), 0xc82840)
        arm(f, X0 - 6, sh + 6, X0 - 8, sh + 14, 0x384868, 0xf0ccb8, 4, 0xf0ece8, (-1, 0))
        if g:
            arm(f, X0 + 6, sh + 5, X0 + 10, sh + 7, 0x384868, 0xf0ccb8, 4, 0xf0ece8, (2, 3))
        else:
            arm(f, X0 + 6, sh + 6, X0 + 9, sh + 14, 0x384868, 0xf0ccb8, 4, 0xf0ece8, (1, 0)), f.line(X0 + 10, sh + 16, X0 + 11, 57, 0x2c1c18), f.dot(X0 + 9, sh + 15, 0xe8e0d0), f.dot(X0 + 10, sh + 15, 0xe8e0d0)
    elif name == "tibbs":
        suit(f, 7, sh, hy, 0xb09868, tie=0xc84888, trouser=0x9c8458, belly=1)
        for y in range(sh, hy + 6, 4):
            for x in range(X0 - 8, X0 + 9):
                if f.on[y, x] and abs(x - X0) > 3:
                    f.dot(x, y, 0x8c7848)
        f.dot(X0 + 4, sh + 5, 0xd83048), f.dot(X0 + 5, sh + 5, 0xf86078), hands(f, 8, sh, 0xb09868, 0xf4c8a8, g)
    elif name == "sinclair":
        gown(f, sh, hy, 0x783038, 0xf0ece0, 9)
        f.cut([(X0 - 6, sh + 1), (X0 - 2, sh), (X0 - 1, hy + 2), (X0 - 6, hy + 2)], 0x40485c), f.cut([(X0 + 2, sh), (X0 + 6, sh + 1), (X0 + 6, hy + 2), (X0 + 1, hy + 2)], 0x343c50)
        f.line(X0 - 3, sh + 1, X0 - 2, sh + 9, 0xc0c8d0), f.line(X0 + 3, sh + 1, X0 + 2, sh + 9, 0xc0c8d0), f.dot(X0 - 2, sh + 10, 0xf0f4f8), f.dot(X0 + 2, sh + 10, 0xf0f4f8)
        hands(f, 6, sh, 0x40485c, 0x9c6844, g, 0xf0ece0)
    elif name == "mcphee":
        sh, hy = 24, 40
        suit(f, 6, sh, hy, 0x24386c, tie=0x101828, trouser=0x1c2848, long=6)
        for k in (4, 7, 10, 13):
            f.dot(X0 - 2, sh + k, 0xf0c860), f.dot(X0 + 2, sh + k, 0xf0c860)
        f.dot(X0 - 5, sh + 3, 0xf0c860), f.dot(X0 + 5, sh + 3, 0xf0c860), hands(f, 7, sh, 0x24386c, 0xf4f4f4, g, 0xf0c860, 4, 15)
    elif name == "tosh":
        sh, hy = 27, 42
        suit(f, 9, sh, hy, 0x2c3c34, tie=0x181c18, belly=3, trouser=0x202c28, waist=0x3c5044, long=8)
        for k in range(8):
            f.dot(X0 - 5 + k, sh + 11 + (k * (7 - k)) // 5, 0xe8c050)
        f.dot(X0 + 6, sh + 4, 0xd84050), hands(f, 10, sh, 0x2c3c34, 0xec9880, g, 0xd8d0c0, 5)
    elif name == "pocock":
        sh, hy = 26, 41
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0x70788c, 0x181418, 5, 3)
        f.cut([(X0 - 7, sh + 1), (X0 - 3, sh), (X0 + 3, sh), (X0 + 7, sh + 1), (X0 + 8, sh + 9), (X0 + 8, hy + 3), (X0 - 8, hy + 3), (X0 - 8, sh + 9)], 0xe8e8f0)
        f.cut([(X0 - 6, hy - 3), (X0 + 6, hy - 3), (X0 + 7, hy + 11), (X0 - 7, hy + 11)], 0xf8f8ff, .05), f.line(X0 - 7, hy - 3, X0 + 7, hy - 3, 0xb0b4c4)
        for k in (4, 8, 12):
            f.dot(X0 - 2, sh + k, 0x3c4058), f.dot(X0 + 2, sh + k, 0x3c4058)
        f.cut([(X0 - 3, sh - 1), (X0 + 3, sh - 1), (X0, sh + 3)], 0xc83840), hands(f, 8, sh, 0xe8e8f0, 0xf4ccac, g, 0xffffff)
    elif name == "rab":
        sh, hy = 26, 41
        suit(f, 9, sh, hy, 0x343c50, shirt=0x6c5c50, tie=0xb03838, belly=1, trouser=0x283044, long=7)
        f.cut([(X0 - 3, sh - 1), (X0 + 3, sh - 1), (X0 + 2, sh + 2), (X0 - 2, sh + 2)], 0xc04040), hands(f, 10, sh, 0x343c50, 0x9c6c58, g, 0x50586c, 5)
    elif name == "orr":
        sh, hy = 27, 42
        suit(f, 7, sh, hy, 0x4c5c6c, shirt=0xe8dcc0, tie=0x7c5c30, waist=0xb06038, trouser=0x4c4438, long=6)
        f.cut([(X0 - 5, sh - 1), (X0 + 5, sh - 1), (X0 + 4, sh + 3), (X0 - 4, sh + 3)], 0x3c8c70), f.cut([(X0 + 2, sh + 2), (X0 + 5, sh + 2), (X0 + 5, sh + 13), (X0 + 2, sh + 13)], 0x3c8c70), f.line(X0 + 2, sh + 10, X0 + 5, sh + 10, 0xe8d8a0)
        hands(f, 8, sh, 0x4c5c6c, 0xf0c0a4, g, 0xe8dcc0)
    elif name == "mackay":
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0x1c2440, 0x3c2820, 5, 3)
        f.cut([(X0 - 8, sh + 1), (X0, sh - 1), (X0 + 8, sh + 1), (X0 + 8, hy + 8), (X0 - 8, hy + 8)], 0x24305c)
        f.line(X0 - 8, sh + 13, X0 + 8, sh + 13, 0x101420), f.dot(X0, sh + 13, 0xe0e0e8)
        for y in (3, 6, 9, 16, 19):
            f.dot(X0, sh + y, 0xe0e0e8)
        for x, y in ((-6, 1), (-4, 1), (5, 2), (-7, 8), (6, 17), (-5, 20), (3, 21)):     # he came over the hill
            f.dot(X0 + x, sh + y, 0xf0f4ff)
        f.cut([(X0 - 4, sh - 1), (X0 + 4, sh - 1), (X0 + 4, sh + 2), (X0 - 4, sh + 2)], 0xd8a048), hands(f, 8, sh, 0x24305c, 0x9c3434, g, 0x8c94b0, 5)
    elif name == "crole":
        suit(f, 6, sh, hy, 0x382c40, tie=0xd8a040, trouser=0x4c4854, waist=0x9c7838)
        f.dot(X0 + 4, sh + 5, 0xf0f0f0), f.dot(X0 + 5, sh + 4, 0xffffff), hands(f, 7, sh, 0x382c40, 0xe8c4a4, g)
    f.head(name, hx, sh + 1, mouth, blink)
    return f.image()


def frames():
    d = {k: v for k, v in cast.frames().items() if k.startswith("t_")}
    for n in PEOPLE:
        d[n] = [person(n), person(n, 1), person(n, 2), person(n, 0, True), person(n, 1, False, 1), person(n, 2, False, 2), person(n, 0, False, 1)]
    return d


if __name__ == "__main__":
    from PIL import Image
    k = 4
    s = Image.new("RGB", (8 * cast.CW * k, 4 * cast.CH * k), (84, 76, 92))
    for i, n in enumerate(PEOPLE):
        for q, a in enumerate((person(n), person(n, 1, False, 1))):
            im = Image.fromarray(a).resize((cast.CW * k, cast.CH * k), 0)
            s.paste(im, (i % 8 * cast.CW * k, (i // 8 + q * 2) * cast.CH * k), im)
    s.save(sys.argv[1])
