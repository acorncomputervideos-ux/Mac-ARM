#!/usr/bin/env python3
"""The people of Death Keeps Time (original pixel art; docs/TESSEL.md).
Heads are drawn letter by letter, turned a little to the right; clothes are
cut to measure below them, for every step of a walk.
    python3 apps/tessel/cast.py OUT.png     everybody"""
import math
import sys

import numpy as np
from PIL import Image, ImageDraw

CW, CH = 44, 60                         # a figure's box; it stands at (22, 58)
OUT = 0x18121c

HEADS = {
    "tessel": ("s f0c4a0 S c88c68 h 8c8c98 W f0f0f4 w c4c4d0 b 6c7484 B 9ca4b4 t 2c3040 g f0c860 e 201820 m 8c3c34", """
...BBBBBB....
..Bbbbbbbb...
..Bbbbbbbb...
..tttttttt...
bBBBBBBBBBBb.
..hhssssss...
..hssgegsge..
..hSssssSss..
..hssWWWWWW..
...ssWmmWw...
...SsWWWWw...
....SWWWw....
......Ww.....
"""),
    "tessel_front": ("s f0c4a0 S c88c68 h 8c8c98 W f0f0f4 w c4c4d0 b 6c7484 B 9ca4b4 t 2c3040 g f0c860 e 201820 m 8c3c34", """
...BBBBBBb...
..Bbbbbbbbb..
..Bbbbbbbbb..
..ttttttttt..
bBBBBBBBBBBBb
..hssssssSh..
..hgegsgegh..
..SssSSsssS..
..sWWWWWWws..
...SWmmmwS...
...SWWWWwS...
....WWWww....
.....Ww......
"""),
    "tessel_back": ("s f0c4a0 S c88c68 h 8c8c98 H a8a8b4 b 6c7484 B 9ca4b4 t 2c3040", """
...BBBBBBb...
..Bbbbbbbbb..
..Bbbbbbbbb..
..ttttttttt..
bBBBBBBBBBBBb
..HhhhhhhhS..
..shhhhhhhS..
..shhhhhhhS..
...hhhhhhh...
...ShhhhhS...
....sSSSS....
....sSSS.....
.............
"""),
    "tessel_side": ("s f0c4a0 S c88c68 h 8c8c98 W f0f0f4 w c4c4d0 b 6c7484 B 9ca4b4 t 2c3040 g f0c860 e 201820 m 8c3c34", """
...BBBBB.....
..Bbbbbbb....
..Bbbbbbb....
..ttttttt....
.BBBBBBBBBBb.
..hhhsssss...
..hhsssgeg...
..hShsssSss..
..hhssWWWWW..
...ssssWmm...
...SssWWWw...
....SSWWWw...
......SWw....
"""),
    "freddie": ("s f0bc98 S c48060 h 6c3820 H 8c5030 b 8c7448 B b89c64 k 4c3c28 e 201820 w ffffff m b83c3c r e89080", """
...BBBBBB....
.BBbbbbbbbb..
.bbbbbbbbbbk.
.bbbbbbbkkkkk
.Hhkkkkkkk...
.HhhsssssS...
.HhsswesweS..
.hhsrssssss..
.hhsrsssSss..
..hhssmmms...
...hSssss....
.....SSS.....
"""),
    "grubb": ("s ecac88 S c07858 h b85c28 H e08840 b 3c3434 B 6c5c58 t 14100f e 201820 w ffffff m 7c2c28 n d88870", """
...BBBBBBb...
..Bbbbbbbbb..
..bbbbbbbbb..
..ttttttttt..
.Bbbbbbbbbbbb
..hsssssssS..
..hsswesswes.
..hSssssnnss.
..ssHHHHnHHH.
.sshHHhHHhHh.
.sssShmmmhS..
.sssssssssS..
..SssSSSSS...
...SSSSS.....
"""),
    "wimple": ("s f4c8a8 S cc8c6c h a86c38 b 1c2440 B 3c4c7c t d0d4dc e 201820 w ffffff m a84c44 r f0a088", """
.....tt......
....Bbbb.....
...Bbbbbb....
...Bbttbb....
..Bbbttbbb...
..Bbbbbbbb...
.BBBBBBBBBbb.
..hsssssss...
..hsswessweS.
..hSsssSsss..
..srsssssr...
...ssmmms....
...Sssss.....
....SSS......
"""),
    "stokes": ("s e8c0a0 S b88868 h 787880 H a0a0a8 e 201820 w e8e8e8 m 8c4c40 k 34343c", """
....sssss....
...sssssss...
..Hssssssss..
..hsssssssS..
..hkksskkk...
..hsswesswe..
..hSsssSsss..
...ssssSSs...
...SssssssS..
....smmmss...
....Sssss....
.....SSS.....
"""),
    "cordelia": ("s f8d8c0 S d8a088 h d8a040 H f8d880 e 285070 w ffffff m c02840 k 201828 K 483860 r f0a898", """
...HHHHhh....
..HHHhHHHhh..
.HHhHHHhHHh..
.kKkkkkkkkkk.
.HhHhsssssS..
.hHhskksskk..
.HhsswessweS.
.hHsssssSss..
.HhsrssssrsS.
..hhssmmms...
...hSssss....
.....sSS.....
"""),
    "carrow": ("s e8b890 S b87c58 h 28201c H 584840 e 201820 w ffffff m 9c4038", """
...HHhhhh....
..HHhhhhhh...
..HhhhhhhhH..
..hhhhhsssh..
..hhssssssS..
..hshhssshh..
..hsswesswe..
..hSsssSsss..
..ssshhhhh...
...ssmmmss...
...SssssS....
....SSSS.....
"""),
    "ivy": ("s f8d8c4 S d4988a h 181420 H 484058 e 204838 w ffffff m d02848 k e8e8f0 K 9ca0c0 r f0a0a0 f 58c8c0", """
.......f.....
...HHHhf.....
..HHhhhhhh...
.HHhhhhhhhh..
.kkKkkKkkKk..
.hhhhhhhhhh..
.hhhskksskk..
.hhsswesswe..
.hhssssssss..
.hhsrssssr...
.hhsssmmms...
..hhSssss....
.....sSS.....
"""),
    "moule": ("s f0b8a0 S c88070 h d8d4cc H f4f0e8 e 201820 w ffffff m 8c3c38 n e87868 k b8b4ac", """
..HH.HHHH....
.HhHHhhhHHH..
.HHhhssshhH..
.HhhssssssH..
.hhsskksskk..
.hhssSSsswe..
.hSssssnnss..
.hhssssnnns..
..sskkkkkk...
...ssmmmss...
...SssssS....
....SSSS.....
"""),
    "pettigrew": ("s f4c0a4 S cc8c70 h a8a0a0 H c8c4c4 e 201820 w ffffff m a84040 r f09080 b f8f8f8 B d0d4e0", """
....bbbbb....
..bbbbBbbbb..
.bbBbbbbbBbb.
.BBBBBBBBBBB.
.HhhHHHHhhH..
.hhssssssshh.
.hhsswessweh.
.hSssssSsssS.
.ssrrsssrrs..
.ssssmmmsss..
.SsssssssS...
..SSSSSSS....
"""),
    "finch": ("s ecc4a4 S bc8868 h e8e4dc H ffffff e 201820 w ffffff m 8c4038 g f0c860 k 302830 n e09880", """
....sssss....
...sssssss...
.H.ssssssss..
HHhssssssss..
HhhshhsskkkH.
hhhsswesgekg.
.hhSssnskkk..
..hssnnnsss..
..SsHHHHHs...
...sHmmmH....
...SsssS.....
....SSS......
"""),
    "pottle": ("s f4d0b0 S cc9c78 h 3c2820 H 6c4c3c e 201820 w ffffff m a04c44 g b8c8d8", """
...hhhhhh....
..HhhshhhH...
.Hhhhshhhhh..
.HhhssssshH..
.hhssssssss..
..hggggsggg..
..hgwegsgwe..
..hgggsSggs..
...ssssSs....
...ssmmms....
...Sssss.....
....sSS......
.....S.......
"""),
    "crumb": ("s f8d8c0 S d49c80 h a83c1c H d8683c e 204030 w ffffff m b84848 g 302028 r f0a890", """
.....HHh.....
....HHhhh....
...HHhhhh....
..HHHhhhhh...
.HHhhhhhhhh..
.HhhhssssshH.
.hhgggsggg...
.hhgwgggwg...
.hSgggsggg...
..srssssSr...
...ssmmms....
...Sssss.....
....SSS......
"""),
    "tuppence": ("s e8b490 S b87858 h b86c30 H d89048 b 6c5c4c B 8c7c64 e 201820 w ffffff m 9c4038 d a08060", """
..BBBBBBb....
.BBbbbbbbb...
.Bbbbbbbbbb..
.bbbbbbbbbbbb
.HhhhhhhhS...
.HhsswesweS..
HhhsdsssdsS..
HhhssdSSss...
hh.ssmmmm....
hh.Sssss.....
....SSS......
"""),
    "sable": ("s f0cca8 S c49470 h 302c34 H a8a8b4 e 203828 w ffffff m a04c44 k 484450", """
...hhhhhh....
..hhkkkkhh...
.Hhhkkkhhhh..
.HHhhhhsshh..
.HHhsssssss..
..Hshhssshh..
..HsswesswE..
..hSsssSsss..
...ssssSSs...
...sssmmms...
...SssssS....
....sSSS.....
"""),
    "trundle": ("s f0b494 S bc7c60 h 8c8078 H c8c0b8 b 24345c B 44588c k 14141c t d8b050 e 201820 w ffffff m 8c4040 n e08870", """
...BBBBBB....
..Bbbbbbbb...
.Bbbbttbbbb..
.kkkkkkkkkk..
..hkkkkkkkkk.
..hsssssssS..
..hsswesswe..
..hSsssnnss..
..ssHHHHHHHs.
..sHHhmmhHH..
...SsssssS...
....SSSS.....
"""),
    "gus": ("s 8c5c3c S 643c28 h 18141c H 3c3438 e 100c10 w ffffff m 502018 r 7c4c34", """
...hhhhh.....
..hhHhhhh....
.hhhhhhhhh...
.hhhhhhhhhh..
.hhsssssssh..
..hshhsshhs..
..hsswesswe..
..SssssSsss..
...sssSSSs...
...sssmmms...
...SsssssS...
....SSSS.....
"""),
    "elsie": ("s f4ccb0 S cc9478 h 8c5030 H b07040 b f8f8ff B c8d0e0 e 201820 w ffffff m b04848 r f09890", """
....bbbbb....
...bbBbBbb...
..BBBBBBBBB..
..HhhhhhhhH..
.Hhhsssssh...
.hhsssssssS..
.hhsweeswee..
.hhsssssSss..
..hsrssssr...
...ssmmmS....
...SssssS....
....SSS......
"""),
    "dole": ("s e4b898 S b07c5c h c8c8c8 H f0f0f0 b 4c4438 B 6c6454 e 201820 w ffffff m 8c4c40 n d88c78", """
....bbbbb....
...BbbbbbB...
..Bbbbbbbbb..
.HbbbbbbbbbH.
.HhsssssssSh.
HHhshhsshhsh.
.hhsswesswe..
.hhSsssnnss..
..HHssnnnsH..
..HHHHHHHHH..
..hHHHmmHHh..
...HHHHHHH...
....HHHHh....
.....hhh.....
"""),
    "vane": ("s f4d0b4 S cc9c7c h 6c4420 H a06c34 e 283048 w ffffff m a84c48", """
...HHHhhh....
..HHHhhhhh...
.HHhhhhhhhh..
.Hhhhhhhsss..
.hhhsssssss..
..hsShhsshh..
..hsswesswe..
..hssssssSss.
...ssssssSS..
...ssmmmms...
...Ssssss....
....SSSS.....
"""),
    "noakes": ("s e09c78 S a8684c h 5c5450 H 8c8480 b 4c4034 B 74644c e 201820 w ffffff m 7c3028 n e0786c", """
..BBBBBBB....
.Bbbbbbbbb...
.bbbbbbbbbbb.
.bbbbbbbbbbbb
.hhsssssssS..
.hhsswesswe..
.hhSsssnnss..
.hsssssnnnss.
.HhHhhhhhhH..
.HHhhmmmhhH..
..HhhhhhhhH..
..sSsssssS...
....SSSS.....
"""),
    "olga": ("s f0c8ac S c08c70 h 9c2c5c H d04c80 e 283020 w ffffff m c81c38 k 201420 t 8c3cb0 T c070e0 g f0c850 r f08878", """
...TTTTTT....
..TTtgtttt...
.TTtttgtttt..
.TttttttgttT.
.TtttttttttT.
.HhhsssssshH.
.hhskkkskkkh.
.hhsswesswes.
.ghSsssSsssg.
.gsrrsssrrsg.
..sssmmmmss..
..SsssssssS..
...SSSSSS....
"""),
    # after somebody's mum: the curls, the green spectacles, the smile
    "lawes": ("s f0c4a4 S cc9070 h a87840 H d8ac68 d 74502c g 2c6c50 e 302018 w f4ece0 m d02848 n e0a088 p e8e8f0 r f0a898", """
....hHhHh......
..hHHhHhHHh....
.hHhHhhHhHHh...
.HhHhsshhHhHh..
hHhhsssssshHh..
Hdhssssssssdh..
hHhggggsgggdHh.
hdhgwegggwehhH.
Hhhggggsggghdh.
hHhsrsnnsrShHhh
HhdssmwwmsShdHh
hHhssmmmmSdHhdh
dHhhsSssShhhHhh
hhHdhsSShdHhdHh
.dhHh....hHhhd.
.hdh......dHhd.
..h........hd..
"""),
    "huckaby": ("s f0b898 S c88468 h 8c4c28 H b86c38 e 201820 w ffffff m a04838 n f09888", """
...HHhhhh....
..HHhhhhhhh..
.hhhhhhhhhhh.
.hhhssssssS..
.hhsssssssS..
.hsShhsshhS..
.hssswesswe..
..sssssnnss..
..ssshhhhhhh.
..sshhhmmhhh.
..SssssssssS.
...SsssssS...
....SSSS.....
"""),
    "zambini": ("s ecc09c S c08c6c h 18141c H 403848 e 201820 w ffffff m b83c44 g f0c850 r d83048", """
...HHHHhhhh..
..HHhhhhhhhh.
.Hhhhhhhhhhh.
.hhhshhsssS..
.hhsssssssS..
.hssShhsshh..
.hssswesswe..
..ssssssSsss.
.hh.sshhhs.hh
..hhhhmmhhhh.
...sssshhsS..
....ssshhS...
....SSShh....
"""),
    "tansy": ("s dcd4c8 S a8a098 h c8c8d0 H f0f0f8 b 24344c B 40587c g d8b050 e 304060 w ffffff m 8c5c5c", """
...BBBBBBb...
..BBbbbbbbbb.
..bbbbggbbbb.
.bbbbbbbbbbbb
..hsssssssS..
..hssSSsSSs..
..hsswesswe..
..hsssssSss..
.HhhsssssS...
.HhhhsmmmsS..
..HhhhsssS...
...hhhhhS....
....HhH......
"""),
    "quill": ("s f8d8bc S d0a080 h 4c3428 H 7c5840 g e0c060 e 283048 w ffffff m b84050 n f0b0a0", """
.....HHh.....
....HhhhH....
...HHhhhhh...
..HHhhhhhhhh.
.HhhhssssshS.
.hhhsssssssS.
.hhssgggsgggs
.hhssgwegwegs
.hsssgggsgggs
..sssssssSss.
...sssmmmms..
...SsssssS...
....SSSS.....
"""),
    "bristow": ("s e89c80 S b86c54 h f0f0f4 H ffffff b 1c2440 B 34406c r c83038 g e8c050 e 202030 w ffffff m 902c28 n e88070", """
..rrrrrrrrr..
.BBbbbbbbbbb.
.bbbbbggbbbbb
.bbbbbbbbbbbb
..sssssssssS.
.hssShhsshhS.
.hssswesswes.
.hsssssnnnss.
..sHHHhhhhHHH
..HHHHHmmHHHH
..HsHsssssHsH
...SsssssS...
....SSSS.....
"""),
    "kit": ("s f4caa8 S cc9874 l 7c4828 L a86c3c g b8d8e8 G e8f8ff k 302420 h d89848 e 283858 w ffffff m c84048 n f0a890", """
...LLLLLl....
..LLlllllll..
.LlkkkkkkkkS.
.LlkgGgkgGgk.
.LlkgggkgggkS
.LllkkkkkkkS.
.lllshsssssS.
.lllsswesswe.
..llssssnSss.
..llsssssss..
...lssmmmmS..
...LSssssS...
....LSSS.....
"""),
    "oakapple": ("s e8b494 S b87c5c h a8a098 H d8d0c4 e 283040 w ffffff m 8c3c34 n e09078 k 5c4c44", """
....ssssss...
...sssssssS..
..ssssssssss.
..sskssssssS.
.hssShhsshhS.
.Hhsswesswes.
.HhsssssnnSs.
.Hhhssssnnss.
..HhhksmmmsS.
..HHhhhsssS..
...HHhhhhS...
....SSSS.....
"""),
}
HEADS["sable"] = (HEADS["sable"][0], HEADS["sable"][1].replace("E", "e"))
BLINK = {"w": "s", "e": "S", "g": None}


def rgb(v):
    return np.array([v >> 16 & 255, v >> 8 & 255, v & 255], float)


class Fig:
    def __init__(self):
        self.px = np.zeros((CH, CW, 3))
        self.on = np.zeros((CH, CW), bool)

    def mask(self, pts):
        im = Image.new("1", (CW, CH))
        ImageDraw.Draw(im).polygon([(round(x), round(y)) for x, y in pts], fill=1)
        return np.array(im)

    def cut(self, pts, c, folds=0.0, seed=0):
        """A piece of cloth: light on its left, dark on its right."""
        self.lay(self.mask(pts), c, folds, seed)

    def lay(self, m, c, folds=0.0, seed=0):
        c = rgb(c)
        for y in range(CH):
            xs = np.nonzero(m[y])[0]
            if not len(xs):
                continue
            a, b = xs[0], xs[-1]
            for x in xs:
                t = (x - a) / max(b - a, 1)
                k = 1.28 if t < .22 else 1.0 if t < .68 else 0.72
                if b - a < 3:
                    k = 1.15 if x == a else .85
                if folds:
                    k *= 1 + folds * math.sin(x * 1.9 + seed + y * .12)
                self.px[y, x] = np.clip(c * k, 0, 255)
                self.on[y, x] = True

    def dot(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < CW and 0 <= y < CH:
            self.px[y, x], self.on[y, x] = rgb(c), True

    def line(self, x0, y0, x1, y1, c, w=1):
        im = Image.new("1", (CW, CH))
        ImageDraw.Draw(im).line([(round(x0), round(y0)), (round(x1), round(y1))], fill=1, width=w)
        m = np.array(im)
        if w > 1:
            self.lay(m, c)
        else:
            self.px[m], self.on[m] = rgb(c), True

    def head(self, name, x, y, mouth=0, blink=False):
        pal, art = HEADS[name]
        pal = pal.split()
        pal = {pal[i]: int(pal[i + 1], 16) for i in range(0, len(pal), 2)}
        rows = art.strip("\n").split("\n")
        n = len(rows)
        ms = [(c, r) for r, row in enumerate(rows) for c, q in enumerate(row) if q == "m"]
        for r, row in enumerate(rows):
            for c, q in enumerate(row):
                if q == ".":
                    continue
                if blink and q in "we" and name != "tessel_back":
                    q = "S" if q == "e" else "s"
                self.dot(x + c, y - n + r, pal[q])
        if mouth and ms:
            for i, (c, r) in enumerate(ms):
                self.dot(x + c, y - n + r, 0x401018)
                if mouth == 2 or 0 < i < len(ms) - 1:
                    self.dot(x + c, y - n + r + 1, 0x401018 if mouth == 1 else 0xb84850)

    def image(self):
        """With a thin dark line round it all."""
        o = np.zeros_like(self.on)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            o |= np.roll(np.roll(self.on, dy, 0), dx, 1)
        o &= ~self.on
        a = np.zeros((CH, CW, 4), np.uint8)
        a[..., :3] = np.clip(self.px, 0, 255)
        a[o, :3] = [OUT >> 16, OUT >> 8 & 255, OUT & 255]
        a[..., 3] = (self.on | o) * 255
        return a


X0, FOOT = 22, 57


def leg(f, hx, hy, foot, lift, c, shoe, w=4, toe=3, spat=None, bend=0):
    """From the hip to a foot `foot` dots forward."""
    kx, ky = hx + foot * .5 + bend, (hy + FOOT) / 2
    ax, ay = hx + foot, FOOT - 2 - lift
    f.cut([(hx - w / 2, hy), (hx + w / 2, hy), (kx + w / 2, ky), (ax + w / 2 - .5, ay), (ax - w / 2 + .5, ay), (kx - w / 2, ky)], c)
    if spat:
        f.cut([(ax - 1.5, ay - 1), (ax + 1.5, ay - 1), (ax + 1.5, ay), (ax - 1.5, ay)], spat)
    f.cut([(ax - 2, ay + 1), (ax + toe, ay + 1), (ax + toe, ay + 2), (ax - 2, ay + 2)], shoe)


def arm(f, sx, sy, hx, hy, c, skin, w=4, cuff=None, bend=(-2, 0)):
    ex, ey = (sx + hx) / 2 + bend[0], (sy + hy) / 2 + bend[1]
    f.line(sx, sy, ex, ey, c, w), f.line(ex, ey, hx, hy, c, max(3, w - 1))
    if cuff:
        f.line(hx - 1, hy, hx + 1, hy, cuff)
    f.cut([(hx - 1, hy + 1), (hx + 1, hy + 1), (hx + 1, hy + 3), (hx - 1, hy + 3)], skin)


# ---- Tessel, who walks ----
GREY, GREY2, TROU, SPAT = 0x6c7488, 0x545a6c, 0x34384c, 0xe8e4d8


def tessel(view, step=None, mouth=0, blink=False, reach=0):
    f = Fig()
    s = 0 if step is None else math.sin(step * math.pi / 4)
    c = 0 if step is None else math.cos(step * math.pi / 4)
    bob = 0 if step is None else (1 if step % 4 in (1, 2) else 0)
    hy, sh = 41 - bob, 27 - bob
    if view == "side":
        far, near = (0, 0) if step is None else (-s * 7, s * 7)
        lf, ln = (0, 0) if step is None else (max(0, -c) * 3, max(0, c) * 3)
        leg(f, X0, hy, far + (1 if step is None else 0), lf, 0x282c3c, 0x181418, 4, 4, 0xb8b4a8, 1)
        arm(f, X0 + 1, sh + 3, X0 + 2 + s * 5, sh + 14, GREY2, 0xc88c68, 3)
        leg(f, X0, hy, near - (1 if step is None else 0), ln, TROU, 0x201c24, 4, 4, SPAT, 1)
        f.cut([(X0 - 4, sh), (X0 + 3, sh), (X0 + 5, sh + 5), (X0 + 6, sh + 11), (X0 + 5 + s * 1.5, hy + 5), (X0 - 5 - abs(s) * 1.5, hy + 5), (X0 - 5, sh + 8)], GREY)
        f.line(X0 + 3, sh + 1, X0 + 6, sh + 10, GREY2), f.dot(X0 + 5, sh + 9, 0xf0c860), f.dot(X0 + 5, sh + 12, 0xf0c860)
        f.dot(X0 + 3, sh + 4, 0xa858d0), f.dot(X0 + 4, sh + 4, 0xc888e8)
        f.line(X0 + 1, sh, X0 + 3, sh + 1, 0xf4f4f8)
        if reach:
            arm(f, X0, sh + 3, X0 + 10, sh + 5, GREY, 0xf0c4a0, 4, 0xf4f4f8, (0, 1))
        else:
            arm(f, X0 - 1, sh + 3, X0 - s * 6, sh + 14, 0x788094, 0xf0c4a0, 4, 0xf4f4f8, (-1.5, 0))
        f.head("tessel_side", X0 - 6, sh + 1, mouth, blink)
    else:
        back = view == "back"
        l1, l2 = max(0, s) * 3, max(0, -s) * 3
        for dx, l in ((-3, l1), (3, l2)):
            leg(f, X0 + dx, hy, 0, l, TROU, 0x201c24, 4, 2, None if back else SPAT)
        f.cut([(X0 - 6, sh + 1), (X0 - 3, sh), (X0 + 3, sh), (X0 + 6, sh + 1), (X0 + 7, sh + 9), (X0 + 7, hy + 5), (X0 - 7, hy + 5), (X0 - 7, sh + 9)], GREY)
        if back:
            f.line(X0, sh + 12, X0, hy + 5, GREY2), f.dot(X0 - 2, sh + 11, GREY2), f.dot(X0 + 2, sh + 11, GREY2)
        else:
            f.cut([(X0 - 2, sh), (X0 + 2, sh), (X0, sh + 6)], 0xf4f4f8), f.dot(X0, sh + 1, 0x7c3c8c), f.dot(X0 - 1, sh + 1, 0x9c58ac), f.dot(X0 + 1, sh + 1, 0x7c3c8c), f.dot(X0, sh + 3, 0x5c4c84)
            f.line(X0 - 3, sh, X0, sh + 7, GREY2), f.line(X0 + 3, sh, X0, sh + 7, GREY2), f.line(X0, sh + 8, X0, hy + 5, GREY2)
            f.dot(X0 + 4, sh + 4, 0xa858d0), f.dot(X0 + 5, sh + 4, 0xc888e8), f.dot(X0 - 1, sh + 10, 0xf0c860), f.dot(X0 - 1, sh + 13, 0xf0c860)
        arm(f, X0 - 7, sh + 3, X0 - 8, sh + 14 - s * 2, 0x788094, 0xf0c4a0, 4, 0xf4f4f8, (-1, 0))
        if reach:
            arm(f, X0 + 7, sh + 3, X0 + 9, sh + (0 if back else 4), GREY2, 0xc88c68, 4, 0xf4f4f8, (2, 1))
        else:
            arm(f, X0 + 7, sh + 3, X0 + 8, sh + 14 + s * 2, GREY2, 0xc88c68, 4, 0xd0d0dc, (1, 0))
        f.head("tessel_back" if back else "tessel_front", X0 - 6, sh + 1, mouth, blink)
    return f.image()


# ---- the others stand about, and use their hands ----
def suit(f, w, sh, hy, c, shirt=0xf4f4f8, tie=0x8c2430, tails=False, trouser=None, shoe=0x181418, belly=0, waist=None, long=5):
    t = trouser if trouser is not None else c
    for dx in (-w * .42, w * .42):
        leg(f, X0 + dx, hy, 0, 0, t, shoe, max(4, w * .75), 2 if dx < 0 else 3)
    f.cut([(X0 - w, sh + 1), (X0 - w * .5, sh), (X0 + w * .5, sh), (X0 + w, sh + 1), (X0 + w + belly, sh + 9), (X0 + w + belly * .7, hy + long), (X0 - w - belly * .5, hy + long), (X0 - w - belly * .4, sh + 9)], c)
    dk = int(sum(int(v * .6) << s for v, s in zip(rgb(c), (16, 8, 0))))
    v = 6 if waist is None else 11
    f.cut([(X0 - 2.6, sh), (X0 + 2.6, sh), (X0 + .5, sh + v), (X0 - .5, sh + v)], shirt)
    if waist is not None:
        f.cut([(X0 - 3, sh + 4), (X0 + 3, sh + 4), (X0 + 2, sh + 13), (X0 - 2, sh + 13)], waist), f.dot(X0, sh + 6, 0xf0c860), f.dot(X0, sh + 9, 0xf0c860)
        f.cut([(X0 - 1.6, sh), (X0 + 1.6, sh), (X0, sh + 4)], shirt)
    f.line(X0 - 3, sh, X0 - 1, sh + v, dk), f.line(X0 + 3, sh, X0 + 1, sh + v, dk)
    if tie:
        f.dot(X0, sh + 1, tie), f.dot(X0, sh + 2, tie), f.dot(X0, sh + 3, tie)
    if v == 6:
        f.line(X0, sh + 7, X0, hy + long, dk), f.dot(X0 - 1, sh + 9, dk)
    if tails:
        f.cut([(X0 - 2, sh + 12), (X0 + 2, sh + 12), (X0 + 1, hy + long), (X0 - 1, hy + long)], t)


def bow(f, sh, c):
    for dx in (-2, -1, 1, 2):
        f.dot(X0 + dx, sh + 1, c)
    f.dot(X0 - 2, sh, c), f.dot(X0 + 2, sh, c), f.dot(X0 - 2, sh + 2, c), f.dot(X0 + 2, sh + 2, c), f.dot(X0, sh + 1, 0x101010)


def hands(f, w, sh, c, skin, g, cuff=0xf4f4f8, aw=4, lo=14, sleeve=None):
    """Arms: g 0 hanging, 1 one raised, 2 both open."""
    c2 = sleeve if sleeve is not None else c
    arm(f, X0 - w, sh + 3, X0 - w - 1 if g < 2 else X0 - w - 4, sh + (lo if g < 2 else 9), c2, skin, aw, cuff, (-1.5, 1))
    if g == 0:
        arm(f, X0 + w, sh + 3, X0 + w + 1, sh + lo, c2, skin, aw, cuff, (1.5, 0))
    else:
        arm(f, X0 + w, sh + 3, X0 + w + 4, sh + (6 if g == 1 else 9), c2, skin, aw, cuff, (2.5, 3))


def person(name, mouth=0, blink=False, g=0):
    f = Fig()
    sk = {"gus": 0x8c5c3c, "tuppence": 0xe8b490}.get(name, 0xf0c4a4)
    hx = X0 - 6
    if name == "freddie":
        sh, hy = 25, 40
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0x6c5c40, 0x2c1c14, 4, 2, 0x3c2418)
        f.cut([(X0 - 5, sh + 1), (X0 - 2, sh), (X0 + 2, sh), (X0 + 5, sh + 1), (X0 + 5, sh + 9), (X0 + 8, hy + 7), (X0 - 8, hy + 7), (X0 - 5, sh + 9)], 0x7c4c2c)
        f.line(X0 + 1, sh + 2, X0 + 1, hy + 6, 0x4c2c1c), f.line(X0 - 5, sh + 11, X0 + 5, sh + 11, 0x3c2418), f.dot(X0 + 1, sh + 11, 0xf0c860)
        for y in (3, 6, 9, 14):
            f.dot(X0 + 2, sh + y, 0xd8b060)
        f.cut([(X0 - 3, sh - 1), (X0 + 3, sh - 1), (X0 + 4, sh + 2), (X0 - 4, sh + 2)], 0xc83c3c), f.dot(X0 - 3, sh + 4, 0xc83c3c), f.dot(X0 - 3, sh + 5, 0x9c2c30)
        hands(f, 5, sh, 0x7c4c2c, 0x4c3020, g, 0xb88850)
    elif name == "grubb":
        sh, hy = 27, 42
        suit(f, 9, sh, hy, 0x8c7454, tie=0x34506c, belly=2, trouser=0x4c4438, long=8)
        hands(f, 10, sh, 0x8c7454, 0xecac88, g, 0xd8d0c0, 5)
    elif name == "wimple":
        sh, hy = 26, 41
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0x1c2440, 0x101014, 5, 3)
        f.cut([(X0 - 7, sh + 1), (X0, sh - 1), (X0 + 7, sh + 1), (X0 + 7, hy + 4), (X0 - 7, hy + 4)], 0x24305c)
        f.line(X0 - 7, sh + 13, X0 + 7, sh + 13, 0x101420), f.dot(X0, sh + 13, 0xe0e0e8), f.dot(X0 + 1, sh + 13, 0xe0e0e8)
        for y in (3, 6, 9, 16):
            f.dot(X0, sh + y, 0xe0e0e8)
        f.dot(X0 - 2, sh, 0xc8ccd4), f.dot(X0 + 2, sh, 0xc8ccd4)
        hands(f, 7, sh, 0x24305c, sk, g, 0x8c94b0)
        f.lay(f.mask([(X0 - 8, sh + 1), (X0, sh - 1), (X0 + 8, sh + 1), (X0 + 10, sh + 7), (X0 - 10, sh + 7)]), 0x1c2444) if g == 0 else None
    elif name == "stokes":
        sh, hy = 23, 39
        suit(f, 6, sh, hy, 0x201c28, tails=True, trouser=0x484450, waist=0xe8e8ec, tie=None, long=9)
        bow(f, sh, 0xf8f8ff), hands(f, 7, sh, 0x282430, 0xf4f4f4, g, 0xf4f4f8, 4, 15)
    elif name == "cordelia":
        sh, hy = 25, 40
        for dx in (-2, 2):
            leg(f, X0 + dx, hy + 6, 0, 0, 0xd8b0a0, 0x181018, 3, 2)
        f.cut([(X0 - 5, sh + 2), (X0 - 2, sh), (X0 + 2, sh), (X0 + 5, sh + 2), (X0 + 4, sh + 9), (X0 + 6, hy + 2), (X0 + 7, hy + 11), (X0 - 6, hy + 11), (X0 - 5, hy + 2), (X0 - 4, sh + 9)], 0x241c34, .12)
        f.cut([(X0 - 2, sh), (X0 + 2, sh), (X0, sh + 5)], 0xf8d8c0)
        for k in range(9):
            f.dot(X0 - 3 + abs(k - 4) * 0 + (k - 4) * .7 + 3, sh + 2 + 8 - abs(k - 4) * 2, 0xf8f4f0)
        f.line(X0 - 5, hy, X0 + 6, hy - 1, 0x6c4c84)
        arm(f, X0 - 5, sh + 3, X0 - 7, sh + 13, 0xf0ccb4, sk, 3, 0xf0c860, (-1, 0))
        arm(f, X0 + 5, sh + 3, X0 + 8, sh + (4 if g else 7), 0xf0ccb4, sk, 3, 0xf0c860, (2, 3))
        y = sh + (6 if g else 9)
        f.line(X0 + 9, y, X0 + 14, y - 4, 0x181018), f.dot(X0 + 15, y - 5, 0xffa040)
    elif name == "carrow":
        sh, hy = 24, 39
        suit(f, 7, sh, hy, 0x2c3c5c, tie=0xc83c3c, trouser=0xc8bca0)
        f.dot(X0 + 4, sh + 5, 0xf0c860), f.dot(X0 + 5, sh + 5, 0xf0c860), f.dot(X0, sh + 2, 0xf0e0b0)
        hands(f, 8, sh, 0x2c3c5c, sk, g)
    elif name == "ivy":
        sh, hy = 26, 40
        for dx in (-2, 2):
            leg(f, X0 + dx, hy + 2, 0, 0, 0xf0c8b0, 0xc8ccd8, 3, 2)
        f.cut([(X0 - 4, sh + 2), (X0 - 2, sh + 1), (X0 + 2, sh + 1), (X0 + 4, sh + 2), (X0 + 5, hy - 1), (X0 + 7, hy + 7), (X0 - 7, hy + 7), (X0 - 5, hy - 1)], 0x9ca4c8)
        for y in range(sh + 3, hy + 7):
            for x in range(X0 - 7, X0 + 8):
                if f.on[y, x] and (x + y * 2) % 5 == 0 and y < hy:
                    f.dot(x, y, 0xf4f8ff)
                elif f.on[y, x] and y > hy and x % 2:
                    f.dot(x, y, 0xe0e8f8)
        f.line(X0 - 5, hy, X0 + 5, hy, 0x58c8c0), f.dot(X0, sh, sk)
        arm(f, X0 - 4, sh + 3, X0 - 6 - (g == 2) * 3, sh + 13 - (g == 2) * 7, 0xf8d8c4, 0xf8d8c4, 3, 0x58c8c0, (-1, 0)), arm(f, X0 + 4, sh + 3, X0 + 6 + (g > 0) * 3, sh + 13 - (g > 0) * 9, 0xecc4b0, 0xecc4b0, 3, 0x58c8c0, (2, 1))
    elif name == "moule":
        sh, hy = 26, 41
        suit(f, 8, sh, hy, 0x7c6848, tie=0x4c6c4c, belly=1, trouser=0x5c5044, waist=0x8c4838)
        hands(f, 8, sh, 0x7c6848, 0xf0b8a0, g)
        f.cut([(X0 + 9, sh + 13), (X0 + 12, sh + 13), (X0 + 12, sh + 17), (X0 + 9, sh + 17)], 0xc87830) if g == 0 else None
    elif name == "pettigrew":
        sh, hy = 28, 43
        for dx in (-4, 4):
            leg(f, X0 + dx, hy + 6, 0, 0, 0x8c8c98, 0x201418, 5, 2)
        f.cut([(X0 - 9, sh + 2), (X0 - 3, sh), (X0 + 3, sh), (X0 + 9, sh + 2), (X0 + 11, sh + 12), (X0 + 13, hy + 10), (X0 - 13, hy + 10), (X0 - 11, sh + 12)], 0x6c84b0, .06)
        f.cut([(X0 - 5, sh + 4), (X0 + 5, sh + 4), (X0 + 8, sh + 13), (X0 + 9, hy + 9), (X0 - 9, hy + 9), (X0 - 8, sh + 13)], 0xf4f4f8, .05), f.line(X0 - 9, sh + 13, X0 + 9, sh + 13, 0xc8ccd8), f.line(X0 - 4, sh + 5, X0 - 6, sh + 1, 0xf4f4f8), f.line(X0 + 4, sh + 5, X0 + 6, sh + 1, 0xd8d8e4)
        hands(f, 10, sh, 0x6c84b0, 0xf4c0a4, g, 0xf4f4f8, 5, 13)
        if g:
            f.line(X0 + 14, sh + 8, X0 + 17, sh - 5, 0xc89860, 2), f.cut([(X0 + 16, sh - 9), (X0 + 19, sh - 9), (X0 + 19, sh - 5), (X0 + 16, sh - 5)], 0xd8a870)
    elif name == "finch":
        sh, hy = 28, 43
        suit(f, 6, sh, hy, 0xe8e0cc, tie=0x4c4c5c, trouser=0x4c4438, waist=0x3c5044, long=0)
        f.cut([(X0 - 6, sh + 2), (X0 - 2, sh + 1), (X0, sh + 8), (X0 + 2, sh + 1), (X0 + 6, sh + 2), (X0 + 6, hy), (X0 - 6, hy)], 0x3c5044), f.line(X0 - 4, sh + 10, X0 + 3, sh + 11, 0xf0c860), f.dot(X0, sh + 9, 0xf0c860)
        hands(f, 7, sh, 0xe8e0cc, sk, g, 0x302838, 4, 13)
    elif name in ("pottle", "crumb"):
        sh, hy = (25, 40) if name == "pottle" else (26, 41)
        for dx in (-3, 3):
            leg(f, X0 + dx, hy + (6 if name == "crumb" else 0), 0, 0, 0x4c4c58 if name == "pottle" else 0xd0a898, 0x201418, 4, 2)
        w = 6
        f.cut([(X0 - w, sh + 1), (X0 - 3, sh), (X0 + 3, sh), (X0 + w, sh + 1), (X0 + w, sh + 9), (X0 + w + 2, hy + 9), (X0 - w - 2, hy + 9), (X0 - w, sh + 9)], 0xe8ecf4, .04)
        inner, tie = (0xd8e0f0, 0x3c7058) if name == "pottle" else (0x2c5c5c, None)
        f.cut([(X0 - 2, sh), (X0 + 2, sh), (X0, sh + 6)], inner), f.line(X0, sh + 7, X0, hy + 8, 0xa8b0c4)
        if tie:
            f.dot(X0, sh + 1, tie), f.dot(X0, sh + 2, tie), f.dot(X0, sh + 3, tie), f.dot(X0 + 4, sh + 6, 0x3050a0), f.dot(X0 + 4, sh + 5, 0x3050a0)
        else:
            f.dot(X0 - 4, sh + 13, 0xb83848), f.dot(X0 - 3, sh + 14, 0xb83848), f.dot(X0 - 4, sh + 14, 0xd86070), f.dot(X0 + 3, sh + 11, 0x58a068)
        hands(f, w, sh, 0xdce2ee, sk, g, 0xb0b8cc)
    elif name == "tuppence":
        sh, hy = 38, 48
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0xc89070, 0x5c4434, 3, 2)
        f.cut([(X0 - 5, sh + 1), (X0 + 5, sh + 1), (X0 + 7, hy + 5), (X0 - 7, hy + 5)], 0x5c6c58, .1), f.cut([(X0 - 2, sh), (X0 + 2, sh), (X0 + 1, sh + 3), (X0 - 1, sh + 3)], 0xb85038)
        f.cut([(X0 + 1, sh + 8), (X0 + 4, sh + 8), (X0 + 4, sh + 11), (X0 + 1, sh + 11)], 0x8c4c3c)
        hands(f, 5, sh, 0x5c6c58, sk, g, None, 3, 10)
    elif name == "sable":
        sh, hy = 23, 39
        suit(f, 6, sh, hy, 0x3c404c, tie=None, waist=0x54586c, trouser=0x3c404c)
        for x in range(X0 - 9, X0 + 10, 3):
            for y in range(sh + 2, FOOT - 3):
                if f.on[y, x] and abs(x - X0) > 3 and y % 1 == 0:
                    f.px[y, x] = np.clip(f.px[y, x] * 1.25 + 12, 0, 255)
        bow(f, sh, 0x2c9c60), f.dot(X0 + 4, sh + 4, 0xf8f8ff), f.dot(X0 + 5, sh + 4, 0xf8f8ff), f.dot(X0 + 5, sh + 3, 0xf8f8ff)
        hands(f, 7, sh, 0x3c404c, sk, g)
    elif name == "trundle":
        sh, hy = 27, 42
        suit(f, 8, sh, hy, 0xd8dce4, tie=0x24345c, trouser=0x24345c, waist=0x24345c, belly=1, long=0)
        f.cut([(X0 - 8, sh + 2), (X0 - 2, sh + 1), (X0, sh + 6), (X0 + 2, sh + 1), (X0 + 8, sh + 2), (X0 + 9, hy + 1), (X0 - 9, hy + 1)], 0x24345c)
        for y in (8, 11, 14):
            f.dot(X0, sh + y, 0xf0c860)
        hands(f, 9, sh, 0xd8dce4, sk, g, 0x24345c, 4)
    elif name == "gus":             # at the piano, seen from the side
        sh = 27
        f.cut([(X0 - 7, 45), (X0 + 4, 45), (X0 + 4, 47), (X0 - 7, 47)], 0x5c2c24)
        for x in (-6, 3):
            f.line(X0 + x, 47, X0 + x, FOOT, 0x3c1c18)
        f.cut([(X0 - 3, 41), (X0 + 9, 42), (X0 + 10, 45), (X0 - 4, 46)], 0x181824), f.cut([(X0 + 7, 43), (X0 + 11, 43), (X0 + 10, 55), (X0 + 7, 55)], 0x181824), f.cut([(X0 + 7, 56), (X0 + 13, 56), (X0 + 13, 57), (X0 + 7, 57)], 0x101014)
        f.cut([(X0 - 4, sh + 1), (X0 + 4, sh), (X0 + 6, sh + 7), (X0 + 5, 44), (X0 - 5, 45), (X0 - 6, sh + 9)], 0x282838)
        f.cut([(X0 + 2, sh), (X0 + 5, sh), (X0 + 5, sh + 6)], 0xf4f4f8), f.dot(X0 + 4, sh, 0xc83048), f.dot(X0 + 5, sh + 1, 0xc83048)
        arm(f, X0, sh + 4, X0 + 12, sh + 9 + (g == 1), 0x34344c, sk, 4, 0xf4f4f8, (0, 4))
    elif name == "elsie":
        sh, hy = 27, 41
        for dx in (-2, 2):
            leg(f, X0 + dx, hy + 6, 0, 0, 0x2c2830, 0x18141c, 3, 2)
        f.cut([(X0 - 5, sh + 1), (X0 - 2, sh), (X0 + 2, sh), (X0 + 5, sh + 1), (X0 + 5, sh + 11), (X0 + 9, hy + 10), (X0 - 9, hy + 10), (X0 - 5, sh + 11)], 0x34303c, .08)
        f.cut([(X0 - 3, sh + 3), (X0 + 3, sh + 3), (X0 + 4, sh + 11), (X0 + 6, hy + 8), (X0 - 6, hy + 8), (X0 - 4, sh + 11)], 0xf4f4fc, .05), f.line(X0 - 4, sh + 11, X0 + 4, sh + 11, 0xc0c8dc), f.dot(X0 - 1, sh, 0xf4f4fc), f.dot(X0 + 1, sh, 0xf4f4fc)
        hands(f, 5, sh, 0x34303c, sk, g, 0xf4f4fc, 3, 13)
    elif name == "dole":
        sh, hy = 28, 43
        suit(f, 7, sh, hy, 0x3c3c34, tie=0x5c4c3c, trouser=0x4c4438, long=9), f.cut([(X0 - 4, sh), (X0 + 4, sh), (X0 + 5, sh + 3), (X0 - 5, sh + 3)], 0x7c4c34), f.dot(X0 + 3, sh + 4, 0x7c4c34), f.dot(X0 + 3, sh + 6, 0x5c3424)
        hands(f, 7, sh, 0x3c3c34, sk, g, None, 4)
    elif name == "vane":
        sh, hy = 23, 39
        suit(f, 6, sh, hy, 0x1c1c28, trouser=0x20202c, waist=0xf8f8fc, tie=None), bow(f, sh, 0x101018), f.line(X0 + 4, sh + 1, X0 + 3, sh + 9, 0x50506c), f.dot(X0 + 5, sh + 4, 0xe83848), f.dot(X0 + 5, sh + 3, 0xf87080)
        hands(f, 7, sh, 0x1c1c28, sk, g)
    elif name == "noakes":
        sh, hy = 27, 42
        suit(f, 9, sh, hy, 0x5c4c38, tie=0xb84838, belly=3, trouser=0x3c3430, long=9), f.cut([(X0 - 10, sh + 1), (X0, sh - 1), (X0 + 10, sh + 1), (X0 + 12, sh + 7), (X0, sh + 9), (X0 - 12, sh + 7)], 0x6c5a40), f.dot(X0, sh + 3, 0xc8a858), f.dot(X0, sh + 6, 0xc8a858), f.dot(X0 - 5, sh + 5, 0xe8d8a0), f.dot(X0 - 5, sh + 6, 0xc8a858)
        hands(f, 11, sh, 0x5c4c38, sk, g, 0x9c4c3c, 5)
    elif name == "olga":
        sh, hy = 27, 42
        for dx in (-3, 3):
            leg(f, X0 + dx, hy + 6, 0, 0, 0x302430, 0x201418, 4, 2)
        f.cut([(X0 - 8, sh + 1), (X0 - 3, sh), (X0 + 3, sh), (X0 + 8, sh + 1), (X0 + 9, sh + 11), (X0 + 11, hy + 10), (X0 - 11, hy + 10), (X0 - 9, sh + 11)], 0x2c7c74, .1)
        f.cut([(X0 - 9, sh + 2), (X0, sh + 9), (X0 + 9, sh + 2), (X0 + 11, sh + 8), (X0, sh + 16), (X0 - 11, sh + 8)], 0xb83860, .1)
        for k in range(-10, 11, 2):
            f.dot(X0 + k, sh + 17 - abs(k) * .8, 0xf0c850)
        for k in range(-4, 5):
            f.dot(X0 + k, sh + 5 - abs(k) * 1.1, 0xf8f4e8)
        f.dot(X0 - 9, sh + 13, 0xe8e8f0), f.dot(X0 + 6, hy, 0xf0c850), f.dot(X0 - 4, hy + 5, 0xf0c850), f.dot(X0 + 2, hy + 7, 0xf0c850)
        hands(f, 9, sh, 0x2c7c74, sk, g, 0xf0c850, 4, 13)
    elif name == "huckaby":
        sh, hy = 26, 41
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0x1c2440, 0x101014, 5, 3)
        f.cut([(X0 - 8, sh + 1), (X0, sh - 1), (X0 + 8, sh + 1), (X0 + 10, sh + 11), (X0 + 9, hy + 5), (X0 - 9, hy + 5), (X0 - 9, sh + 11)], 0x283460), f.line(X0 - 9, sh + 13, X0 + 9, sh + 13, 0x101420), f.cut([(X0 - 1, sh + 12), (X0 + 2, sh + 12), (X0 + 2, sh + 15), (X0 - 1, sh + 15)], 0xc8c8d0)
        for y in (3, 6, 9):
            f.dot(X0, sh + y, 0xe0e0e8)
        hands(f, 9, sh, 0x283460, sk, g, 0x8c94b0, 5)
        for k in range(3):              # a sergeant's stripes
            f.dot(X0 - 9, sh + 5 + k * 2, 0xf0f0f8), f.dot(X0 - 10, sh + 4 + k * 2, 0xf0f0f8)
        if g == 0:
            f.line(X0 + 10, sh + 16, X0 + 12, sh + 20, 0xd8b050), f.dot(X0 + 11, sh + 21, 0xd8b050), f.dot(X0 + 13, sh + 21, 0xb08830)
    elif name == "zambini":
        sh, hy = 24, 40
        f.cut([(X0 - 8, sh), (X0 + 8, sh), (X0 + 14, hy + 13), (X0 - 14, hy + 13)], 0xa82040, .1)     # the cloak, and its lining
        suit(f, 6, sh, hy, 0x1c1828, tails=True, waist=0xf4f4f8, tie=None), bow(f, sh, 0xf8f8ff), f.line(X0 - 5, sh + 4, X0 + 5, sh + 9, 0xd83048), f.dot(X0 + 3, sh + 9, 0xf8d860)
        if g == 0:                      # the handcuffs
            arm(f, X0 - 6, sh + 3, X0 - 1, sh + 13, 0x1c1828, 0xf8f8ff, 4, 0xf4f4f8, (-3, 2)), arm(f, X0 + 6, sh + 3, X0 + 3, sh + 13, 0x1c1828, 0xf8f8ff, 4, 0xf4f4f8, (3, 2))
        else:
            hands(f, 6, sh, 0x1c1828, 0xf8f8ff, g)
    elif name == "tansy":
        sh, hy = 27, 42
        suit(f, 7, sh, hy, 0x3c5070, tie=0x4c4c54, trouser=0x34405c, long=9)
        for y in (3, 6, 9, 12):
            f.dot(X0 + 2, sh + y, 0xd8b050)
        hands(f, 7, sh, 0x3c5070, 0xdcd4c8, g, 0xc8c8c8)
        f.line(X0 - 11, sh - 3, X0 - 11, FOOT - 3, 0x9c7448), f.cut([(X0 - 14, FOOT - 5), (X0 - 8, FOOT - 5), (X0 - 7, FOOT), (X0 - 15, FOOT)], 0xc8a058)
    elif name == "quill":
        sh, hy = 25, 40
        for dx in (-2, 2):
            leg(f, X0 + dx, hy + 6, 0, 0, 0x6c5c64, 0x2c1c18, 3, 2)
        f.cut([(X0 - 5, hy), (X0 + 5, hy), (X0 + 7, hy + 11), (X0 - 7, hy + 11)], 0x5c4050, .08)
        f.cut([(X0 - 6, sh + 1), (X0 - 2, sh), (X0 + 2, sh), (X0 + 6, sh + 1), (X0 + 6, hy + 1), (X0 - 6, hy + 1)], 0xe8dcc0, .05), f.cut([(X0 - 1, sh), (X0 + 1, sh), (X0 + 1, sh + 9), (X0 - 1, sh + 9)], 0x5c7c9c)
        f.line(X0 - 5, sh + 14, X0 + 5, sh + 14, 0x3c2c38), f.dot(X0 + 4, sh + 5, 0xe0c060), f.dot(X0 + 4, sh + 6, 0xc83838), f.dot(X0 + 4, sh + 7, 0x3c5cc8)
        hands(f, 6, sh, 0xe8dcc0, sk, g, 0x34343c, 3, 13)
        if g == 0:
            f.cut([(X0 + 6, sh + 13), (X0 + 11, sh + 11), (X0 + 11, sh + 19), (X0 + 6, sh + 20)], 0x7c5438), f.cut([(X0 + 7, sh + 14), (X0 + 10, sh + 12), (X0 + 10, sh + 18), (X0 + 7, sh + 19)], 0xf4f0e0)
    elif name == "bristow":
        sh, hy = 25, 41
        suit(f, 9, sh, hy, 0x303c68, tie=None, trouser=0x202844, long=9, belly=1)
        f.cut([(X0 - 3, sh), (X0 + 3, sh), (X0 + 3, sh + 6), (X0 - 3, sh + 6)], 0x303c68), f.line(X0 - 9, sh + 13, X0 + 10, sh + 13, 0xf4f4f8), f.dot(X0, sh + 13, 0xe8c050), f.dot(X0 + 1, sh + 13, 0xe8c050)
        for y in (2, 5, 8, 11, 17):
            f.dot(X0, sh + y, 0xe8c050)
        for i, col in enumerate((0xc83038, 0xf0f0f0, 0x3c5cc8, 0xe8c050)):
            f.dot(X0 + 3 + i, sh + 5, col), f.dot(X0 + 3 + i, sh + 6, 0xe0e0e8 if i % 2 else 0xe8c050)
        hands(f, 10, sh, 0x303c68, 0xf4f4f4, g, 0xc83038, 5, 15)
    elif name == "kit":
        sh, hy = 25, 41
        for dx in (-3, 3):
            leg(f, X0 + dx, hy, 0, 0, 0xc8b088, 0x4c2c18, 4, 3, 0x4c2c18)
        f.cut([(X0 - 7, sh + 1), (X0 - 2, sh), (X0 + 2, sh), (X0 + 7, sh + 1), (X0 + 7, sh + 12), (X0 + 8, hy + 5), (X0 - 8, hy + 5), (X0 - 7, sh + 12)], 0x7c4828)
        f.cut([(X0 - 4, sh - 1), (X0 + 5, sh - 1), (X0 + 4, sh + 3), (X0 - 4, sh + 3)], 0xe8d8b8), f.line(X0 + 1, sh + 4, X0 + 1, hy + 4, 0x4c2818), f.line(X0 - 7, sh + 13, X0 + 7, sh + 13, 0x4c2818), f.dot(X0 + 1, sh + 13, 0xe0c060)
        f.cut([(X0 - 7, sh + 1), (X0 - 10, sh + 5), (X0 - 12, sh + 4), (X0 - 9, sh)], 0xf8f0e0)        # a white scarf, going the other way
        hands(f, 7, sh, 0x7c4828, 0x5c3820, g, 0xe8d8b8, 5)
    elif name == "oakapple":
        sh, hy = 28, 43
        suit(f, 7, sh, hy, 0x5c6c84, tie=0xc84038, trouser=0x5c6c84, long=2, belly=1), f.cut([(X0 - 4, sh + 5), (X0 + 4, sh + 5), (X0 + 6, hy + 3), (X0 - 6, hy + 3)], 0x4c5c74), f.line(X0 - 4, sh + 5, X0 - 5, sh, 0x3c4c60), f.line(X0 + 4, sh + 5, X0 + 5, sh, 0x3c4c60), f.dot(X0 - 4, sh + 5, 0xe0c060), f.dot(X0 + 4, sh + 5, 0xe0c060), f.dot(X0 + 2, sh + 12, 0x302828), f.dot(X0 - 3, sh + 14, 0x302828)
        hands(f, 7, sh, 0xd8d4c8, sk, g, 0x8c8c94, 4)
        if g == 0:
            f.line(X0 + 9, sh + 12, X0 + 9, sh + 19, 0xc0c8d0), f.dot(X0 + 8, sh + 11, 0xc0c8d0), f.dot(X0 + 10, sh + 11, 0xc0c8d0)
    elif name == "lawes":
        sh, hy = 25, 41
        for dx in (-3, 3):
            leg(f, X0 + dx, hy + 5, 0, 0, 0x5c5860, 0x2c1c24, 4, 2)
        f.cut([(X0 - 6, hy + 2), (X0 + 6, hy + 2), (X0 + 8, hy + 10), (X0 - 8, hy + 10)], 0x8c8c98, .1)
        body = f.mask([(X0 - 7, sh + 1), (X0 - 3, sh), (X0 + 3, sh), (X0 + 7, sh + 1), (X0 + 7, sh + 10), (X0 + 8, hy + 4), (X0 - 8, hy + 4), (X0 - 7, sh + 10)])
        f.lay(body, 0xd83c34)
        knit = (0xd83c34, 0xe8dcc8, 0x484450, 0xb094c8, 0xe8dcc8, 0xd83c34, 0xd83c34, 0x484450)
        for y in range(sh, hy + 5):             # Fair Isle, row by row
            for x in range(X0 - 9, X0 + 10):
                if body[y, x]:
                    k = (y - sh) % 8
                    c = knit[(k + (x % 4 in (1, 2))) % 8] if k % 2 else knit[k]
                    f.px[y, x] = rgb(c) * (1.12 if x < X0 - 3 else .74 if x > X0 + 4 else .97)
                    if y > hy + 2:
                        f.px[y, x] = rgb(0x4c4854)

        def sleeve(x0, y0, x1, y1, x2, y2, dark):
            m = np.zeros((CH, CW), bool)
            for a, b, c, d in ((x0, y0, x1, y1), (x1, y1, x2, y2)):
                im = Image.new("1", (CW, CH))
                ImageDraw.Draw(im).line([(round(a), round(b)), (round(c), round(d))], fill=1, width=4)
                m |= np.array(im)
            for y, x in zip(*np.nonzero(m)):
                t = int(abs(x - x0) * .9 + abs(y - y0)) // 2 % 5
                f.px[y, x], f.on[y, x] = rgb((0xd83c34, 0xe8dcc8, 0xb094c8, 0xe8dcc8, 0x5c5464)[t]) * dark, True
        # the gin, with ice and lemon, in one hand; the cigarette in the other
        sleeve(X0 - 7, sh + 3, X0 - 10, sh + 9, X0 - 9, sh + (12 if g < 2 else 8), 1.08)
        y = sh + (12 if g < 2 else 8)
        f.cut([(X0 - 11, y), (X0 - 8, y), (X0 - 8, y + 2), (X0 - 11, y + 2)], sk)
        f.cut([(X0 - 14, y - 4), (X0 - 10, y - 4), (X0 - 11, y + 2), (X0 - 13, y + 2)], 0xc0dce8), f.dot(X0 - 13, y - 3, 0xffffff), f.dot(X0 - 11, y - 2, 0xffffff), f.dot(X0 - 10, y - 5, 0xf8e050), f.dot(X0 - 11, y - 5, 0xf8e050)
        q = sh + (4 if g else 7)
        sleeve(X0 + 7, sh + 3, X0 + 10, sh + 9, X0 + 13, q + 2, .85)
        f.cut([(X0 + 12, q - 1), (X0 + 15, q - 1), (X0 + 15, q + 1), (X0 + 12, q + 1)], sk)
        f.line(X0 + 15, q - 2, X0 + 18, q - 4, 0xf8f8f4), f.dot(X0 + 19, q - 5, 0xff8030)
        for k in range(5):
            f.dot(X0 - 2 + k, sh + 2 + (4 - abs(k - 2) * 2), 0xe8e8f0)
        f.cut([(X0 - 1, sh + 7), (X0 + 1, sh + 7), (X0 + 1, sh + 9), (X0 - 1, sh + 9)], 0xc8c8d8), f.dot(X0, sh + 8, 0x605c70)
        f.head("lawes", X0 - 7, sh + 5, mouth, blink)
        return f.image()
    if name == "gus":
        hx += 2
    f.head(name, hx, sh + (0 if name in ("cordelia", "ivy") else 1), mouth, blink)
    return f.image()


PEOPLE = ["freddie", "grubb", "wimple", "stokes", "cordelia", "carrow", "ivy", "moule", "pettigrew", "finch", "pottle", "crumb", "tuppence", "sable", "trundle", "gus", "elsie", "dole", "vane", "noakes", "olga", "lawes", "huckaby", "zambini", "tansy", "quill", "bristow", "kit", "oakapple"]


def frames():
    """Every picture: {name: [frames]}."""
    d = {"t_side": [tessel("side"), tessel("side", None, 1), tessel("side", None, 2), tessel("side", None, 0, True), tessel("side", reach=1)] + [tessel("side", k) for k in range(8)],
         "t_front": [tessel("front"), tessel("front", None, 1), tessel("front", None, 2), tessel("front", None, 0, True), tessel("front", reach=1)] + [tessel("front", k) for k in range(8)],
         "t_back": [tessel("back")] * 4 + [tessel("back", reach=1)] + [tessel("back", k) for k in range(8)]}
    for n in PEOPLE:
        d[n] = [person(n), person(n, 1), person(n, 2), person(n, 0, True), person(n, 1, False, 1), person(n, 2, False, 2), person(n, 0, False, 1)]
    return d


if __name__ == "__main__":
    d = frames()
    rows = [d["t_side"], d["t_front"], d["t_back"]] + [sum((d[n][:1] + d[n][4:6] for n in PEOPLE[k:k + 4]), []) for k in range(0, len(PEOPLE), 4)]
    s = Image.new("RGB", (13 * CW * 3, len(rows) * CH * 3), (84, 76, 92))
    for r, row in enumerate(rows):
        for c, a in enumerate(row):
            im = Image.fromarray(a).resize((CW * 3, CH * 3), Image.Resampling.NEAREST)
            s.paste(im, (c * CW * 3, r * CH * 3), im)
    s.save(sys.argv[1])
