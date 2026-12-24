#!/usr/bin/env python3
"""The fifteen levels of Edwin's Night Out (original): a town built from
left to right, a house at a time (the last three, a tower from the bottom
up). tests/host/test_nightout.c finds a way through each and to every fish
and bell in it.

    levels.py OUT.bin
"""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art  # noqa: E402

T = {n: i for i, n in enumerate(art.TILES)}
KIND = {n: i + 1 for i, n in enumerate("fish bell milk catnip lamp home sign pigeon hog dog owl plank barge wheel bird".split())}
SAY = []                                        # what the signs say; play.h's `arg`


class Level:
    def __init__(self, name, zone, h=24, w=None, water=None):
        self.name, self.zone, self.h, self.water = name, zone, h, water
        self.t, self.things, self.x, self.base, self.bells = {}, [], 0, 0, 0
        self.w, self.start = w, (3, 10)
        self.rs = random.Random(name)

    # -- tiles
    def put(self, x, y, name):
        if 0 <= y < self.h and x >= 0:
            self.t[x, y] = T[name]

    def at(self, x, y):
        return self.t.get((x, y), 0)

    def fill(self, x, y, w, h, name):
        for j in range(h):
            for i in range(w):
                self.put(x + i, y + j, name)

    # -- pieces of town; each one moves along
    def _next(self, w):
        self.base = self.x
        self.x += w
        return self.base

    def gap(self, n):
        b = self._next(n)
        if self.water:
            self.fill(b, self.water, n, 1, "water")
            for y in range(self.water + 1, self.h):
                for x in range(b, b + n):
                    self.put(x, y, "deep2" if (x * 7 + y * 3) % 5 == 0 else "deep")
        return self

    def house(self, w, top, roof="flat", lit=.5, windows=True, stacks=(), wall="wall"):
        b = self._next(w)
        for y in range(top, self.h):
            for x in range(b, b + w):
                self.put(x, y, wall + "_l" if x == b and wall == "wall" else wall + "_r" if x == b + w - 1 and wall == "wall" else "wall2" if wall == "wall" and self.rs.random() < .12 else wall)
        body = top + 1
        if roof == "flat":
            for x in range(b, b + w):
                self.put(x, top, "cap_l" if x == b else "cap_r" if x == b + w - 1 else "cap")
        elif roof == "slate":
            for x in range(b, b + w):
                self.put(x, top, "ridge_l" if x == b else "ridge_r" if x == b + w - 1 else "ridge")
                self.put(x, top + 1, "slate"), self.put(x, top + 2, "slate2" if x % 3 else "slate"), self.put(x, top + 3, "gutter")
            body = top + 4
        elif roof == "stone":
            for x in range(b, b + w):
                self.put(x, top, "stone_top")
                for y in range(top + 1, self.h):
                    self.put(x, y, "stone")
            windows = False
        if windows and w >= 4:
            n = (w - 1) // 3
            off = (w - (n * 3 - 1)) // 2
            for y in range(body + 1, self.h - 2, 4):
                for i in range(n):
                    self.window(b + off + i * 3, y, self.rs.random() < lit)
        for s in stacks:
            self.stack(*s)
        return self

    def window(self, x, y, lit=True):
        for i, c in enumerate("abcd"):
            self.put(x + i % 2, y + i // 2, ("win_" if lit else "dark_") + c)

    def stack(self, dx, h, pots=1, w=2):        # a chimney on this house, h high
        b, top = self.base + dx, self.roof(self.base + dx)
        h = min(h, 3 - (pots > 0))              # as high as he can jump
        for i in range(w):
            for j in range(1, h + 1):
                self.put(b + i, top - j, "stack_top" if j == h else "stack")
        for i in range(pots):
            self.put(b + i, top - h - 1, "pot")
        return self

    def roof(self, x):                          # the row of the first solid tile
        for y in range(self.h):
            if art.KIND.get(art.TILES[self.at(x, y)]) in (art.SOLID, art.LEDGE):
                return y
        return self.h

    def door(self, dx, floor):
        self.put(self.base + dx, floor - 2, "door_a"), self.put(self.base + dx, floor - 1, "door_b")
        return self

    def plank(self, dx, y, w):
        for i in range(w):
            self.put(self.base + dx + i, y, "plank_l" if i == 0 and w > 1 else "plank_r" if i == w - 1 and w > 1 else "plank")
        return self

    def crumble(self, dx, y, w):
        self.fill(self.base + dx, y, w, 1, "crumble")
        return self

    def line(self, dx, y, w, washing=True):     # a washing line: it throws him up
        for i in range(w):
            self.put(self.base + dx + i, y, "line_l" if i == 0 else "line_r" if i == w - 1 else "line")
            if washing and 0 < i < w - 1 and not self.at(self.base + dx + i, y + 1):
                self.put(self.base + dx + i, y + 1, ("shirt", "sock", "sheet", "sheet2", "shirt")[self.rs.randrange(5)])
        return self

    def awning(self, dx, y, w):
        for i in range(w):
            self.put(self.base + dx + i, y, "awn_l" if i == 0 else "awn_r" if i == w - 1 else "awn")
        return self

    def up(self, dx, y0, y1, what="pipe"):
        for y in range(y0, y1 + 1):
            self.put(self.base + dx, y, what)
        return self

    def rail(self, dx, w=1):
        for i in range(w):
            self.put(self.base + dx + i, self.roof(self.base + dx + i) - 1, "rail")
        return self

    def box(self, dx, n=1, what="crate", up=0):
        r = self.roof(self.base + dx)
        for j in range(n):
            self.put(self.base + dx, r - 1 - j - up, what)
        return self

    def deco(self, dx, y, *names):
        for i, n in enumerate(names):
            if not self.at(self.base + dx + i, y):
                self.put(self.base + dx + i, y, n)
        return self

    # -- things; a row is where their feet are
    def add(self, kind, dx, row, a=0, b=0, c=0, half=True):
        self.things.append((KIND[kind], int((self.base + dx) * 16 + (8 if half else 0)), int(row * 16), a, b, c))
        return self

    def on(self, kind, dx, a=0, b=0, c=0):      # standing on what is there
        return self.add(kind, dx, self.roof(int(self.base + dx)), a, b, c)

    def fish(self, dx, row, n=1, step=1, arc=0):
        for i in range(n):
            u = (2 * i / (n - 1) - 1) if n > 1 else 0
            self.add("fish", dx + i * step, row + .75 - arc * (1 - u * u))
        return self

    def bell(self, dx, row):
        self.add("bell", dx, row + .9, self.bells)
        self.bells += 1
        return self

    def sign(self, dx, text):
        if text not in SAY:
            SAY.append(text)
        self.on("sign", dx, SAY.index(text))
        return self

    def home(self, dx):
        return self.on("home", dx)

    def lamp(self, dx):
        return self.on("lamp", dx)

    def blob(self, n):
        assert self.bells == 3, (self.name, self.bells)
        w = self.w or self.x
        sx, sy = self.start
        out = struct.pack(">8h", w, self.h, self.zone, sx * 16 + 8, sy * 16, len(self.things), n, 0)
        out += bytes(self.at(x, y) for y in range(self.h) for x in range(w))
        for k, x, y, a, b, c in self.things:
            out += struct.pack(">6h", k, x, y, a, b, c)
        return out


def out_of_the_window():
    L = Level("Out of the Window", 0)
    L.start = (3, 13)
    L.house(14, 13, lit=.8).sign(5, "Left and Right to prowl. Space to jump: hold it to jump higher.").fish(8, 11, 3).on("pigeon", 11, 20)
    L.gap(3).fish(0, 9, 3, arc=1)
    L.house(9, 13, "slate").stack(4, 2).fish(4, 9, 2).fish(7, 12)
    L.gap(3)
    L.house(12, 15).sign(2, "The magpie has Edwin's bell! Find the three golden bells on every roof along the way.").box(6).box(7, 2).fish(6, 12).fish(8, 11, 3).plank(9, 12, 3).on("pigeon", 4, 20)
    L.gap(4).fish(0, 9, 4, arc=1.2)
    L.house(11, 14, "slate").lamp(2).sign(4, "A lamp stays lit: Edwin comes back to the last one.").fish(5, 13, 3)
    L.stack(8, 3).bell(8, 6.6)
    L.gap(4)
    L.house(8, 16).fish(1, 15, 3).plank(4, 13, 3).fish(4, 12, 3)
    L.gap(7).sign(-2, "X to pounce, on the roof or in the air. It goes a long way!").fish(1, 12, 5, arc=1)
    L.house(13, 16, lit=.9).on("hog", 6, 36).sign(1, "Hedgehogs are for jumping over. Pounce on anybody else.").fish(4, 12, 4, arc=.8)
    L.up(12, 9, 15).plank(9, 9, 3).bell(9, 8).fish(10, 8)
    L.gap(3)
    L.house(12, 14, "slate").on("pigeon", 3, 24).on("pigeon", 7, 24).fish(2, 13, 6)
    L.gap(5).line(0, 16, 5).fish(1, 9, 3)
    L.house(9, 10, lit=.7).sign(1, "Washing lines are bouncy. Hold Space for a really good one.").fish(4, 9, 3).bell(8, 5)
    L.gap(4).fish(0, 8, 4)
    L.house(16, 14).lamp(2).fish(5, 13, 5).home(13)
    return L


def washing_day():
    L = Level("Washing Day", 0, 26)
    L.start = (2, 14)
    L.house(10, 14, "slate").fish(5, 13, 3)
    L.gap(6).line(0, 17, 6).fish(1, 11, 4, arc=1)
    L.house(8, 13).box(5).on("pigeon", 2, 20).fish(5, 11)
    L.gap(5).line(0, 16, 5).line(0, 10, 5).fish(1, 7, 3).bell(2, 3)
    L.house(10, 12, "slate", stacks=((4, 2, 2),)).fish(4, 8, 2).on("pigeon", 8, 10)
    L.gap(4)
    L.house(14, 17, lit=.8).lamp(1).on("dog", 8, 70).fish(5, 14, 6, arc=1).plank(4, 14, 3).plank(9, 14, 3).door(12, 21)
    L.gap(11).line(1, 18, 4).line(6, 15, 4).fish(1, 13, 4).fish(6, 10, 4)
    L.house(7, 11).fish(2, 10, 3).up(6, 8, 10, "ladder").plank(5, 7, 1)
    L.up(6, 7, 10, "ladder").fish(5, 6)
    L.gap(9).fish(1, 7, 7, arc=1.5).plank(3, 13, 3).bell(4, 12)
    L.house(12, 14, "slate").lamp(2).add("owl", 7, 10, 56, 10, 190).fish(5, 13, 5)
    L.gap(5).line(0, 17, 5).fish(1, 10, 3)
    L.house(9, 11, lit=.9).rail(4).fish(3, 8, 3, arc=.6).on("pigeon", 7, 10)
    L.gap(13).line(0, 15, 4).line(4, 12, 5).line(9, 15, 4).fish(1, 11, 2).fish(5, 6, 3).fish(10, 11, 2).bell(6, 5)
    L.house(15, 13).fish(3, 12, 6).home(12)
    return L


def chimney_pots():
    L = Level("Chimney Pots", 0, 28)
    L.start = (2, 18)
    L.house(9, 18, "slate").stack(5, 3, 2).fish(5, 13, 2)
    L.gap(3)
    L.house(6, 15).stack(2, 3).fish(2, 10, 2)
    L.gap(5).crumble(1, 13, 3).sign(-1, "Loose slates won't wait for a cat who stops to wash.").fish(1, 12, 3)
    L.house(8, 13, "slate").stack(1, 2).stack(5, 4, 2).fish(3, 12, 2).bell(6, 5)
    L.gap(6).crumble(0, 14, 2).crumble(4, 12, 2).fish(0, 13, 2).fish(4, 11, 2)
    L.house(10, 11, lit=.8).lamp(1).add("owl", 6, 8, 70, 14, 170).fish(4, 10, 5)
    L.gap(4)
    L.house(5, 8, "slate").fish(1, 7, 3)
    L.gap(12).plank(1, 12, 2).crumble(4, 15, 3).plank(8, 13, 3).fish(1, 11, 2).fish(4, 14, 3).fish(8, 12, 3).crumble(4, 21, 3).bell(5, 20).line(8, 23, 4)
    L.house(11, 15).on("hog", 5, 40).stack(8, 5).fish(3, 11, 4, arc=.7).up(7, 10, 14).fish(8, 8, 2)
    L.gap(6).fish(0, 8, 6, arc=1).add("owl", 3, 12, 40, 18, 150)
    L.house(9, 13, "slate").lamp(1).stack(4, 3, 1).stack(6, 6, 2).fish(6, 5, 2).on("pigeon", 3, 10)
    L.gap(13).crumble(1, 11, 2).crumble(5, 11, 2).crumble(9, 11, 2).fish(1, 10, 2).fish(5, 10, 2).fish(9, 10, 2).plank(6, 8, 2).bell(6, 7)
    L.line(3, 17, 7)
    L.house(14, 12, lit=1).fish(2, 11, 6).home(11)
    return L


def the_market():
    L = Level("The Market", 1, 22)
    L.start = (3, 17)
    L.house(22, 17, "stone").fish(5, 16, 3).awning(9, 13, 4).up(9, 14, 16, "pole").up(12, 14, 16, "pole").box(10, 1, "barrel").fish(9, 8, 4).box(15).box(16, 2).box(17, 1).fish(16, 13).on("pigeon", 7, 20).on("pigeon", 19, 20)
    L.house(12, 17, "stone").on("hog", 5, 60).awning(3, 12, 5).fish(3, 7, 5).box(1, 2).box(10, 2).fish(3, 16, 5)
    L.house(6, 12).fish(1, 11, 4)
    L.house(18, 17, "stone").lamp(1).on("dog", 9, 80).awning(4, 13, 3).awning(9, 10, 3).awning(14, 13, 3).fish(4, 9, 3).fish(9, 5, 3).fish(14, 9, 3).bell(10, 2).deco(6, 16, "bush").deco(12, 16, "bush")
    L.gap(4)
    L.house(20, 15, "stone").box(2, 1, "barrel").box(3, 2, "barrel").on("hog", 9, 44).plank(6, 11, 4).fish(6, 10, 4).plank(12, 8, 4).fish(12, 7, 4).up(17, 8, 14, "ladder").bell(18, 5).plank(18, 7, 2)
    L.gap(5).awning(0, 17, 5).fish(1, 11, 3)
    L.house(15, 13).lamp(2).add("owl", 8, 10, 70, 10, 200).fish(5, 12, 7).box(7).box(11)
    L.gap(5).fish(0, 10, 5, arc=1)
    L.house(24, 17, "stone").on("dog", 9, 70).on("hog", 18, 36).awning(5, 13, 4).awning(15, 13, 4).fish(5, 9, 4).fish(15, 9, 4).plank(10, 9, 3).bell(11, 8).box(22, 2)
    L.house(14, 15).fish(2, 14, 5).home(11)
    return L


def kitchen_gardens():
    L = Level("The Kitchen Gardens", 1, 28)
    L.start = (2, 21)
    L.house(12, 21, "stone").deco(5, 20, "bush").deco(9, 20, "bush").on("hog", 7, 30).fish(5, 17, 4, arc=.6).sign(3, "Up climbs ivy, pipes and ladders.")
    L.house(8, 12).up(0, 12, 20, "ivy").up(1, 12, 20, "ivy").fish(0, 18).fish(1, 16).fish(0, 14).fish(3, 11, 4)
    L.house(14, 21, "stone").up(0, 13, 20, "ivy").on("catnip", 3).on("hog", 6, 16).on("hog", 9, 16).on("dog", 11, 30).fish(4, 20, 8).sign(1, "Catnip! For eight seconds nothing on earth can stop him.")
    L.house(9, 14, "slate").up(0, 14, 20, "ivy").fish(2, 13, 5)
    L.gap(5).up(2, 14, 24, "ivy").fish(2, 22).bell(2, 25).plank(1, 27, 3)
    L.house(6, 17).lamp(2).fish(1, 16, 1)
    L.house(5, 9).up(0, 9, 16, "ivy").fish(0, 14).fish(0, 11).fish(2, 8, 2)
    L.gap(10).plank(2, 13, 2).plank(6, 10, 2).fish(2, 12, 2).fish(6, 9, 2).add("owl", 5, 9, 60, 20, 200)
    L.house(16, 19, "stone").on("hog", 4, 20).on("hog", 11, 20).plank(5, 15, 6).fish(5, 14, 6).deco(2, 18, "bush").deco(8, 18, "bush").up(15, 8, 18, "ivy").fish(15, 12).plank(11, 8, 4).bell(11, 7)
    L.house(7, 13).up(0, 13, 18, "ivy").lamp(3).fish(4, 12, 2)
    L.gap(6).line(1, 17, 4).fish(1, 11, 4)
    L.house(15, 11, "slate").on("pigeon", 4, 16).on("pigeon", 7, 16).on("pigeon", 10, 16).fish(2, 10, 9).stack(13, 5).up(12, 6, 10, "ivy").bell(13, 2)
    L.gap(4)
    L.house(14, 17).fish(2, 16, 6).home(11)
    return L


def the_dog_next_door():
    L = Level("The Dog Next Door", 1, 24)
    L.start = (2, 13)
    L.house(8, 13).fish(4, 12, 3)
    L.house(20, 18, "stone").on("dog", 10, 130).plank(3, 14, 3).plank(8, 13, 3).plank(13, 14, 3).fish(3, 13, 3).fish(8, 12, 3).fish(13, 13, 3).fish(5, 17, 10).sign(1, "Land on a dog and he sees stars. Not for long, though.").box(18, 2)
    L.house(6, 13).lamp(3).up(0, 13, 17, "ivy")
    L.house(16, 18, "stone").on("dog", 5, 50).on("dog", 12, 50).awning(6, 14, 4).fish(6, 9, 4).bell(7, 7).box(8, 1, "barrel")
    L.house(9, 14, "slate").up(0, 14, 17, "ladder").stack(4, 3, 2).fish(4, 9, 2).fish(7, 13)
    L.gap(8).add("plank", 1, 14, 80, 0, 200).fish(2, 12, 4)
    L.house(8, 14).fish(2, 13, 4).on("hog", 4, 30)
    L.house(14, 20, "stone").on("dog", 7, 90).up(0, 15, 19, "ivy").crumble(3, 15, 2).crumble(7, 14, 2).crumble(11, 15, 2).fish(3, 14, 2).fish(7, 13, 2).fish(11, 14, 2).bell(7, 19)
    L.house(8, 15).lamp(2).up(0, 15, 19, "ivy").fish(4, 14, 3)
    L.gap(5).fish(0, 11, 5, arc=1)
    L.house(22, 18, "stone").on("catnip", 2).on("dog", 6, 40).on("dog", 11, 40).on("dog", 16, 40).on("hog", 19, 16).fish(4, 17, 14).plank(8, 13, 5).fish(8, 12, 5).plank(13, 9, 3).bell(14, 8)
    L.house(13, 14).up(0, 14, 17, "ivy").fish(3, 13, 5).home(10)
    return L


def low_tide():
    L = Level("Low Tide", 2, 22, water=18)
    L.start = (2, 14)
    L.house(10, 14, "stone").fish(4, 13, 4).sign(3, "Cats do not swim. Edwin especially does not swim.")
    L.gap(12).add("barge", 2, 16.4, 110, 0, 320).fish(3, 13, 6)
    L.house(8, 14, "stone").box(3).box(4, 2, "barrel").on("pigeon", 6, 12).fish(4, 10)
    L.gap(9).plank(2, 13, 2).plank(6, 11, 2).fish(2, 12, 2).fish(6, 10, 2).add("barge", 1, 16.4, 60, 0, 260).bell(4, 15)
    L.house(12, 13).lamp(2).on("hog", 7, 30).fish(5, 9, 5, arc=.7).door(9, 17)
    L.gap(16).add("barge", 1, 16.4, 100, 0, 300).add("barge", 14, 16.4, -90, 0, 300).add("owl", 8, 11, 80, 12, 200).fish(2, 14, 3).fish(10, 14, 3)
    L.house(6, 14, "stone").up(5, 6, 13, "ladder").plank(2, 6, 3).fish(2, 5, 3)
    L.gap(12).plank(1, 6, 3).fish(1, 5, 3).crumble(6, 8, 3).fish(6, 7, 3).bell(10, 3).plank(10, 4, 2).add("barge", 4, 16.4, 70, 0, 280)
    L.house(14, 12, "slate").lamp(2).on("dog", 8, 60).fish(4, 8, 7, arc=1).plank(6, 9, 3)
    L.gap(18).add("plank", 1, 12, 64, 0, 200).add("plank", 9, 12, 0, -56, 220).add("barge", 11, 16.4, 70, 0, 260).fish(2, 10, 4).fish(8, 7, 3).fish(12, 14, 4).bell(16, 8).plank(15, 9, 3)
    L.house(14, 13, "stone").fish(2, 12, 6).home(11)
    return L


def cranes():
    L = Level("Cranes", 2, 30, water=27)
    L.start = (2, 22)
    L.house(8, 22, "stone").fish(4, 21, 3)
    L.gap(5).add("plank", 2, 22, 0, -112, 260).fish(2, 20).fish(2, 17)
    L.house(7, 14).fish(1, 13, 5).up(6, 9, 13, "ladder").plank(4, 9, 2).bell(4, 8)
    L.gap(14).add("plank", 1, 14, 90, 0, 240).add("plank", 12, 14, -60, -64, 260).fish(3, 12, 4).fish(9, 9, 3)
    L.house(9, 11, "stone").lamp(2).box(5).box(6, 2).fish(5, 9).fish(6, 8).on("pigeon", 4, 10)
    L.gap(16).add("wheel", 7, 13, 72, 0, 420).add("wheel", 7, 13, 72, 85, 420).add("wheel", 7, 13, 72, 171, 420).fish(6, 12, 3).fish(6, 7, 3).fish(6, 18, 3)
    L.house(8, 15).on("hog", 4, 26).fish(2, 11, 4, arc=.6)
    L.gap(9).line(0, 20, 4).line(5, 17, 4).fish(1, 15, 2).fish(6, 12, 2).bell(2, 23).add("barge", 1, 25.4, 60, 0, 240)
    L.house(12, 13, "slate").lamp(2).add("owl", 7, 9, 90, 12, 180).fish(4, 12, 6)
    L.gap(19).add("plank", 1, 13, 72, 48, 220).add("plank", 9, 16, 0, -96, 240).add("plank", 12, 10, 72, 0, 220).fish(2, 12, 4).fish(9, 8, 2).fish(13, 8, 4).bell(15, 4).crumble(14, 6, 3)
    L.house(14, 12, "stone").fish(2, 11, 6).home(11)
    return L


def the_long_bridge():
    L = Level("The Long Bridge", 2, 26, water=23)
    L.start = (2, 15)
    L.house(9, 15, "stone").fish(4, 14, 4)
    L.gap(9).crumble(0, 15, 9).fish(0, 14, 9)
    L.house(4, 15, "stone").fish(1, 11, 2).stack(1, 2, 0)
    L.gap(12).crumble(0, 15, 3).crumble(5, 14, 2).crumble(9, 15, 3).fish(0, 14, 3).fish(5, 12, 2).fish(9, 14, 3).add("owl", 6, 11, 80, 14, 170)
    L.house(7, 15, "stone").lamp(1).up(4, 6, 14, "ladder").plank(2, 6, 2).fish(2, 5, 2).plank(5, 6, 2)
    L.gap(14).line(1, 12, 3).line(6, 9, 3).crumble(0, 17, 5).crumble(9, 17, 5).fish(1, 8, 3).fish(6, 5, 3).fish(0, 16, 5).fish(9, 16, 5).bell(11, 4).plank(10, 6, 3)
    L.house(10, 15, "stone").on("dog", 5, 50).box(8, 2).fish(2, 14, 5)
    L.gap(15).add("plank", 1, 15, 96, 0, 210).add("plank", 13, 15, 0, -80, 230).fish(3, 13, 6).add("barge", 5, 21.4, 60, 0, 250).fish(6, 20, 4).bell(8, 18).add("plank", 14, 21, 0, -80, 200)
    L.house(8, 12).lamp(2).on("pigeon", 5, 20).fish(4, 11, 3)
    L.gap(6).fish(0, 9, 6, arc=1.2).add("owl", 3, 6, 44, 10, 150)
    L.house(6, 12, "slate").stack(2, 3).fish(2, 7, 2)
    L.gap(18).crumble(0, 12, 2).crumble(4, 11, 2).crumble(8, 10, 2).crumble(12, 11, 2).crumble(16, 12, 2).fish(0, 11, 2).fish(4, 10, 2).fish(8, 9, 2).fish(12, 10, 2).fish(16, 11, 2).bell(8, 6).line(5, 15, 7)
    L.house(14, 13, "stone").fish(2, 12, 6).home(11)
    return L


def first_snow():
    L = Level("First Snow", 3, 24)
    L.start = (2, 14)
    L.house(13, 14, "slate").sign(4, "Snow! Lovely to look at, slippery to stop on.").fish(6, 13, 5)
    L.gap(4).fish(0, 11, 4, arc=1)
    L.house(8, 15).on("pigeon", 5, 16).fish(2, 14, 4)
    L.gap(3)
    L.house(5, 13, "slate").fish(1, 12, 3)
    L.gap(3)
    L.house(12, 11).lamp(2).rail(6).rail(10).fish(5, 8, 3, arc=.6).fish(9, 8, 3, arc=.6).deco(3, 10, "bush")
    L.gap(9).line(1, 17, 3).awning(5, 14, 3).fish(1, 11, 3).fish(5, 8, 3).bell(2, 5)
    L.house(9, 12, "slate", stacks=((4, 2, 1),)).fish(3, 8, 3).on("hog", 7, 14)
    L.gap(5)
    L.house(18, 17, "stone").lamp(1).on("dog", 9, 80).deco(5, 16, "bush").deco(13, 16, "bush").plank(4, 13, 4).plank(10, 10, 4).fish(4, 12, 4).fish(10, 9, 4).bell(16, 6).awning(15, 13, 3)
    L.gap(6).fish(0, 13, 6, arc=1.4)
    L.house(7, 15).stack(4, 4, 2).fish(4, 9, 2)
    L.gap(6).add("plank", 1, 15, 50, 0, 200).fish(1, 13, 4).crumble(2, 20, 2).bell(2, 19)
    L.house(16, 13, "slate").add("owl", 6, 10, 70, 8, 210).fish(3, 12, 7).home(13)
    return L


def the_icy_strand():
    L = Level("The Icy Strand", 3, 28)
    L.start = (2, 20)
    L.house(10, 20, "stone").fish(4, 19, 4).deco(7, 19, "bush")
    L.house(5, 14).up(0, 14, 19, "ladder").fish(0, 17).fish(2, 13, 2)
    L.gap(4).crumble(1, 13, 2).fish(1, 12, 2)
    L.house(6, 12, "slate").rail(5).fish(1, 11, 3)
    L.gap(6).fish(0, 8, 6, arc=1)
    L.house(6, 14).lamp(1).stack(4, 4, 0).fish(4, 9, 2)
    L.gap(11).add("plank", 1, 12, 64, -64, 230).fish(2, 9, 5).line(5, 20, 5).fish(6, 15, 3).bell(9, 5).plank(9, 6, 2)
    L.house(20, 16, "stone").on("dog", 5, 50).on("hog", 13, 40).awning(8, 12, 4).fish(8, 7, 4).fish(3, 15, 4).fish(12, 12, 4, arc=.6).box(18, 3)
    L.house(6, 12, "slate").lamp(3)
    L.gap(13).crumble(1, 12, 2).crumble(5, 10, 2).crumble(9, 12, 2).fish(1, 11, 2).fish(5, 9, 2).fish(9, 11, 2).add("owl", 6, 7, 70, 14, 180).line(3, 19, 6).bell(5, 22).plank(4, 24, 3)
    L.house(9, 13).on("hog", 4, 34).fish(2, 9, 5, arc=.6)
    L.gap(9).add("wheel", 4, 14, 56, 0, 360).add("wheel", 4, 14, 56, 128, 360).fish(3, 10, 3).fish(3, 17, 3)
    L.house(7, 11, "slate", stacks=((3, 3, 2),)).fish(3, 6, 2)
    L.gap(5)
    L.house(16, 17, "stone").lamp(1).on("pigeon", 5, 20).on("pigeon", 8, 20).fish(4, 16, 6).up(11, 9, 16, "ladder").plank(8, 9, 3).bell(8, 8).home(14)
    return L


def carol_night():
    L = Level("Carol Night", 3, 28)
    L.start = (2, 18)
    L.house(9, 18, lit=1).fish(4, 17, 4)
    L.gap(5).line(0, 18, 5, False).fish(1, 14, 3)
    L.house(7, 14, "slate", lit=1).stack(3, 3).fish(3, 9, 2)
    L.gap(12).awning(0, 18, 3).awning(5, 15, 3).awning(9, 11, 3).fish(0, 12, 3).fish(5, 9, 3).fish(9, 5, 3).bell(10, 4).deco(3, 9, "light", "light")
    L.house(8, 11, lit=1).lamp(1).rail(5).fish(4, 8, 3, arc=.6)
    L.gap(8).fish(1, 10, 6, arc=1).add("owl", 4, 14, 48, 12, 170)
    L.house(20, 18, "stone").on("dog", 6, 60).on("dog", 14, 60).awning(3, 14, 3).awning(9, 12, 3).awning(15, 14, 3).fish(3, 10, 3).fish(9, 7, 3).fish(15, 10, 3).plank(9, 5, 3).bell(10, 4).deco(7, 17, "bush").deco(12, 17, "bush")
    L.house(7, 14, "slate", lit=1).up(0, 14, 17, "ivy").lamp(3).fish(4, 13, 2)
    L.gap(17).add("plank", 1, 14, 64, 0, 200).add("plank", 8, 14, 0, -72, 210).add("plank", 11, 9, 64, 24, 220).fish(2, 12, 4).fish(8, 7, 2).fish(12, 7, 4).crumble(6, 21, 3).bell(7, 20).line(10, 23, 4)
    L.house(8, 13, lit=1).on("hog", 4, 28).fish(2, 9, 4, arc=.6)
    L.gap(6).add("owl", 3, 9, 50, 8, 160).crumble(2, 13, 2).fish(2, 12, 2)
    L.house(8, 13, "slate", lit=1).lamp(1).on("catnip", 3).fish(4, 12, 3)
    L.house(16, 18, "stone").on("dog", 4, 24).on("dog", 8, 24).on("hog", 12, 20).fish(2, 17, 12)
    L.house(14, 14, lit=1).up(0, 14, 17, "ladder").fish(3, 13, 5).home(11)
    return L


def tower(name, h, w=26):
    L = Level(name, 4, h, w)
    for y in range(h):
        for x in list(range(3)) + list(range(w - 3, w)):
            L.put(x, y, "cog" if (x in (1, w - 2) and y % 9 == 4) else "wall")
        L.put(2, y, "wall_r"), L.put(w - 3, y, "wall_l")
        if y % 9 in (0, 1):
            L.window(0, y, True) if y % 9 == 0 else None
    L.fill(3, h - 2, w - 6, 2, "stone")
    L.fill(3, h - 2, w - 6, 1, "stone_top")
    L.x = w
    L.base = 0
    L.start = (5, h - 2)
    return L


def block(L, x, y, w, h=1):
    L.fill(x, y, w, h, "stone")
    L.fill(x, y, w, 1, "stone_top")


def cogs():
    L = tower("Cogs and Wheels", 78)
    f = 76
    L.fish(8, f - 1, 6).up(20, f - 9, f - 1, "ladder").plank(16, f - 9, 4).fish(20, f - 6).fish(20, f - 4)
    L.fish(16, f - 10, 4).plank(10, f - 11, 4).plank(4, f - 13, 4).fish(10, f - 12, 4).bell(3, f - 5).plank(3, f - 4, 2)
    L.add("wheel", 13, f - 21, 80, 0, 480).add("wheel", 13, f - 21, 80, 64, 480).add("wheel", 13, f - 21, 80, 128, 480).add("wheel", 13, f - 21, 80, 192, 480)
    L.fish(12, f - 22, 3).fish(4, f - 14, 4).fish(12, f - 17, 3)
    L.plank(3, f - 26, 5).add("lamp", 4, f - 26).fish(5, f - 27, 3).bell(21, f - 21).plank(20, f - 20, 3)
    L.crumble(10, f - 28, 2).crumble(14, f - 30, 2).plank(18, f - 32, 5).fish(10, f - 29, 2).fish(14, f - 31, 2).fish(18, f - 33, 4)
    L.up(22, f - 41, f - 33, "ladder").fish(22, f - 36).fish(22, f - 39)
    block(L, 8, f - 41, 14)
    L.add("hog", 14, f - 41, 70).fish(10, f - 45, 8, arc=.6).plank(3, f - 44, 3).fish(3, f - 45, 3)
    L.line(8, f - 47, 4, False).fish(8, f - 52, 4).plank(13, f - 53, 4).add("lamp", 15, f - 53)
    L.add("plank", 19, f - 54, 0, -80, 240).fish(19, f - 57, 2).plank(12, f - 61, 5).fish(12, f - 62, 5).add("owl", 11, f - 57, 90, 16, 220)
    L.bell(3, f - 57).plank(3, f - 56, 2).crumble(7, f - 55, 2)
    L.up(11, f - 69, f - 62, "ladder")
    block(L, 3, f - 69, 8)
    L.fish(5, f - 70, 5).add("home", 4, f - 69)
    return L


def pendulum():
    L = tower("The Pendulum", 84, 28)
    f = 82
    L.start = (22, f)
    L.fish(8, f - 1, 10).add("hog", 13, f, 60).up(3, f - 8, f - 1, "ladder").plank(4, f - 8, 3).fish(3, f - 5).fish(4, f - 9, 3)
    L.add("plank", 9, f - 9, 130, 0, 230).fish(9, f - 11, 7).plank(21, f - 10, 4).bell(23, f - 4).plank(23, f - 3, 2)
    L.plank(17, f - 13, 3).fish(17, f - 14, 3).plank(21, f - 16, 4).fish(21, f - 17, 4).add("lamp", 23, f - 16)
    L.crumble(17, f - 18, 2).crumble(13, f - 20, 2).crumble(9, f - 22, 2).fish(17, f - 19, 2).fish(13, f - 21, 2).fish(9, f - 23, 2).add("owl", 13, f - 25, 90, 14, 200)
    block(L, 3, f - 24, 4)
    L.up(3, f - 33, f - 25, "ladder").fish(3, f - 28).fish(3, f - 31).bell(5, f - 29).plank(5, f - 28, 1)
    block(L, 4, f - 33, 16)
    L.add("dog", 12, f - 33, 90).fish(6, f - 34, 12).plank(9, f - 37, 3).plank(14, f - 37, 3)
    L.plank(22, f - 35, 3).add("lamp", 23, f - 35).add("plank", 20, f - 37, 0, -96, 220).fish(20, f - 40, 2).fish(20, f - 43, 2)
    L.plank(14, f - 43, 4).fish(14, f - 44, 4).plank(14, f - 48, 2).bell(23, f - 47).plank(22, f - 46, 3)
    L.add("wheel", 8, f - 50, 56, 0, 340).add("wheel", 8, f - 50, 56, 85, 340).add("wheel", 8, f - 50, 56, 171, 340).fish(7, f - 51, 3).fish(7, f - 55, 3)
    L.plank(13, f - 55, 5).fish(13, f - 56, 5).add("lamp", 15, f - 55)
    L.line(19, f - 57, 4, False).fish(19, f - 62, 4).plank(14, f - 63, 4).fish(14, f - 64, 4).add("owl", 9, f - 61, 70, 12, 190)
    L.crumble(10, f - 65, 2).crumble(6, f - 67, 2).fish(10, f - 66, 2).fish(6, f - 68, 2)
    block(L, 9, f - 70, 16)
    L.fish(12, f - 71, 6).add("hog", 15, f - 70, 40).add("home", 22, f - 70)
    return L


def midnight():
    L = tower("Midnight", 58, 34)
    f = 56
    L.start = (5, f)
    L.fish(8, f - 1, 8).add("dog", 15, f, 80).line(22, f - 3, 5, False).fish(22, f - 9, 5).plank(28, f - 8, 3).add("hog", 27, f, 30).bell(29, f - 1)
    L.fish(28, f - 9, 3).crumble(23, f - 10, 2).crumble(18, f - 11, 2).crumble(13, f - 12, 2).fish(23, f - 11, 2).fish(18, f - 12, 2).fish(13, f - 13, 2).add("owl", 17, f - 15, 100, 12, 190)
    L.plank(5, f - 13, 5).add("lamp", 7, f - 13).fish(5, f - 14, 2).up(3, f - 22, f - 13, "ladder").fish(3, f - 17).fish(3, f - 20).bell(9, f - 21).plank(8, f - 20, 2)
    L.plank(4, f - 22, 3)
    L.add("wheel", 14, f - 25, 72, 0, 400).add("wheel", 14, f - 25, 72, 128, 400).add("wheel", 24, f - 25, 72, 64, 400).add("wheel", 24, f - 25, 72, 192, 400)
    L.fish(13, f - 26, 3).fish(23, f - 26, 3).fish(18, f - 27, 3).plank(27, f - 32, 4).fish(27, f - 33, 3).bell(30, f - 24).plank(29, f - 23, 2)
    L.up(26, f - 38, f - 32, "ladder")
    block(L, 3, f - 38, 23)
    block(L, 27, f - 38, 4)
    L.add("lamp", 24, f - 38).add("milk", 28, f - 38)
    L.plank(6, f - 42, 4).plank(20, f - 42, 4).fish(6, f - 43, 4).fish(20, f - 43, 4)
    L.add("bird", 14, f - 49, 150, 176, 0).add("home", 4, f - 38)
    return L


LEVELS = [out_of_the_window, washing_day, chimney_pots, the_market, kitchen_gardens, the_dog_next_door, low_tide, cranes, the_long_bridge,
          first_snow, the_icy_strand, carol_night, cogs, pendulum, midnight]


def blob():
    """The number of levels, where each begins, its name and the signs' words, each ended by a zero."""
    ls = [f() for f in LEVELS]
    bs = [l.blob(i) for i, l in enumerate(ls)]
    text = b"".join(l.name.encode("mac_roman") + b"\0" for l in ls) + b"".join(s.encode("mac_roman") + b"\0" for s in SAY)
    text += b"\0" * (-len(text) % 4)
    at = 8 + 8 * len(bs)
    head = struct.pack(">HHI", len(bs), len(SAY), at)
    at += len(text)
    body = b""
    for b in bs:
        b += b"\0" * (-len(b) % 4)
        head += struct.pack(">II", at + len(body), len(b))
        body += b
    return head + text + body


if __name__ == "__main__":
    data = blob()
    open(sys.argv[1], "wb").write(data)
    print("nightout levels: %d, %d KB" % (len(LEVELS), len(data) // 1024))
