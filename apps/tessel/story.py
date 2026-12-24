#!/usr/bin/env python3
"""Packs story.txt for play.h (original; docs/TESSEL.md).
    python3 apps/tessel/story.py OUT.bin     and says what it found"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OPS = "end say jmp jz set clear get lose note goto call ask wait card sound music hide reach credits alt paper".split()
OP = {n: i for i, n in enumerate(OPS)}
VERBS = ["look", "talk", "take", "open", "use", "show", "walk", "usewith", "enter"]
DIRS = {"down": 0, "up": 1, "left": 2, "right": 3}
MUSIC = ["none", "home", "street", "house", "club", "shop", "finale", "title", "bells", "hunt", "tower"]
SOUNDS = ["click", "chime", "bell", "phone", "type", "glass", "whistle", "note", "steps", "bong", "pips"]
FX = ["fire", "lamp", "pend", "spark", "spot", "tick", "water", "steam", "mist", "bigpend", "red", "motes", "gear"]
NONE = 0xffff
# The flags of the story as it was in 1.0, in its order: a case saved then goes on now (play.h, OLD_STORY).
FLAGS10 = """
watch telegram cocoa glass cake monocle drops report revolver key carbon harmonia order bbc sample blotter ticket bonds trumpet waybill card diary
handbill hairpin penny plan pass ink match f_shot f_pips f_left f_taxi out seen_body lab slow caught twenty hasbonds f_elsie capt doc cook hasorder
f_bell f_bbc f_said p_elsie tookticket jammed took_cocoa p5go ended begun p5 really p_square bet crewe p_chemist p_clocks p_belfry p_club p_office
p_shelter p_studio p_river p_station p_lab mapped part2 part3 drive decoy arrived letin seen_feet in_hall fingermark seen_book seen_yard gone_harm
took_glass took_cake took_mono noblood drawered white in_draw boots goodnight parroted in_kit seen_tin cakelab in_club metivy met_lawes gotdrops
gotgun gus_nine in_bed sneezed in_bel tooktrumpet in_stu in_she in_dre photo in_clocks saw_small trusted in_chem hasblot inkwell in_lab in_river
hungry sable_out in_off decoyed allgot seen905 began6 case in_sta z1 z2 z3 y1 y2 y3 y4 z_told z_stuck grounded guarded in_works oak p_bank told_go
in_cell cellknown seenclock in_theatre in_tube through in_wk riddled forged in_bank in_aero hung w1 w2 w3""".split()


class Bad(Exception):
    pass


class Story:
    def __init__(self, text, pictures, props):
        self.pictures, self.props = pictures, props
        self.strings, self.stroff, self.pool = {}, [], bytearray()
        self.code, self.conds, self.condat = bytearray(), bytearray(), {}
        self.speakers, self.items, self.rooms, self.notes, self.rows, self.goals, self.objs = [], [], [], [], [], [], {}
        self.flags, self.subs, self.calls, self.scripts, self.once, self.alts = {f: i for i, f in enumerate(FLAGS10)}, {}, [], [], 0, 0
        self.pins, self.links = {}, []
        self.used, self.set_ = {}, set()
        lines = []
        for n, s in enumerate(text.split("\n"), 1):
            if s.strip() and not s.lstrip().startswith("#"):
                lines.append((n, len(s) - len(s.lstrip()), s.strip()))
        self.lines = lines
        self.line = 0
        try:
            self.read()
        except Bad as e:
            raise SystemExit("story.txt:%d: %s" % (self.line, e))
        except (ValueError, IndexError, KeyError, AttributeError) as e:
            raise SystemExit("story.txt:%d: cannot read this (%r)" % (self.line, e))

    # ---- words ----
    def text(self, s):
        if s not in self.strings:
            self.strings[s] = len(self.stroff)
            self.stroff.append(len(self.pool))
            self.pool += s.encode("ascii") + b"\0"
        return self.strings[s]

    def flag(self, n, setting=False):
        if not re.fullmatch(r"[a-z]\w*", n):
            raise Bad("not a flag: %r" % n)
        if n not in self.flags:
            self.flags[n] = len(self.flags)
        (self.set_.add(n) if setting else self.used.setdefault(n, self.line))
        return self.flags[n]

    def cond(self, s):
        s = s.strip()
        if not s:
            return NONE
        out = bytearray()
        toks = re.findall(r"room:\w+|\w+|[!&|()]", s)
        if "".join(toks) != s.replace(" ", ""):
            raise Bad("a strange condition: " + s)
        i = 0

        def one():
            nonlocal i
            t = toks[i]
            i += 1
            if t == "!":
                one()
                out.append(3)
            elif t == "(":
                either()
                i += 1
            elif t.startswith("room:"):
                out.extend((2, [r["id"] for r in self.roomheads].index(t[5:])))
            else:
                out.extend((1, self.flag(t)))

        def both():
            nonlocal i
            one()
            while i < len(toks) and toks[i] == "&":
                i += 1
                one()
                out.append(4)

        def either():
            nonlocal i
            both()
            while i < len(toks) and toks[i] == "|":
                i += 1
                both()
                out.append(5)

        either()
        if i != len(toks):
            raise Bad("a strange condition: " + s)
        out.append(0)
        k = bytes(out)
        if k not in self.condat:
            self.condat[k] = len(self.conds)
            self.conds += k
        return self.condat[k]

    # ---- the page ----
    def read(self):
        L = self.lines
        self.roomheads = [{"id": s.split()[1]} for _, d, s in L if d == 0 and s.startswith("room ")]
        for n, d, s in L:       # things have to be known before they are spoken of
            self.line = n
            if d == 0 and s.startswith("item "):
                m = re.fullmatch(r'item (\w+) "(.+)"', s)
                self.items.append((m[1], self.text(m[2])))
                self.flag(m[1], True)
                self.objs[m[1]] = len(self.objs)
        for n, d, s in L:
            self.line = n
            if d == 0 and s.startswith("speaker "):
                m = re.fullmatch(r'speaker (\w+) "(.+)" ([0-9a-f]{6})', s)
                self.objs.setdefault(m[1], len(self.objs))
                self.speakers.append((m[1], self.text(m[2]), int(m[3], 16)))
            elif d == 0 and s.startswith("note "):
                m = re.fullmatch(r'note (\w+) "(.+)"', s)
                self.notes.append((m[1], self.text(m[2])))
            elif d and s.startswith("hot "):
                self.objs.setdefault(s.split()[1], len(self.objs))
        self.sp = {q[0]: i for i, q in enumerate(self.speakers)}
        self.nt = {q[0]: i for i, q in enumerate(self.notes)}
        i = 0
        while i < len(L):
            self.line, d, s = L[i]
            if d:
                raise Bad("set too far in")
            j = i + 1
            while j < len(L) and L[j][1]:
                j += 1
            w = s.split()[0]
            if w in ("item", "speaker", "note"):
                pass
            elif w == "pin":        # a note's card on the board: its title, whose or what picture, and on which board
                m = re.fullmatch(r'pin (\w+) "(.+)" (\w+) ([123])', s)
                self.pins[self.nt[m[1]]] = (self.text(m[2]), self.objs[m[3]], int(m[4]))
            elif w == "link":       # two cards that go together, and what Tessel says of it
                m = re.fullmatch(r'link (\w+) (\w+) (\w+) "(.+)"', s)
                self.links.append((self.nt[m[1]], self.nt[m[2]], self.flag(m[3], True), self.text(m[4])))
            elif w == "row":
                m = re.fullmatch(r'row (\w+) "(.+)" "(.+)" "(.+)"', s)
                self.rows.append((self.flag(m[1]), self.text(m[2]), self.text(m[3]), self.text(m[4])))
            elif w == "goal":
                m = re.fullmatch(r'goal (only )?"(.+)"(?: if (.+))?', s)
                self.goals.append((self.text(m[2]), self.cond(m[3] or ""), 1 if m[1] else 0))
            elif w == "room":
                self.room(s, L[i + 1:j])
            elif w == "sub":
                self.subs[s[4:].rstrip(":")] = len(self.code)
                self.script(L[i + 1:j])
            elif w == "on":
                self.on(s, L[i + 1:j])
            else:
                raise Bad("what is %r?" % w)
            i = j
        for at, name, n in self.calls:
            self.line = n
            if name not in self.subs:
                raise Bad("no sub " + name)
            self.code[at:at + 2] = struct.pack("<H", self.subs[name])
        for f, n in self.used.items():
            self.line = n
            if f not in self.set_:
                raise Bad("nothing ever sets " + f)

    def on(self, s, body):
        m = re.fullmatch(r"on (\w+) ([\w*]+)(?: (to|with) ([\w*]+))?:", s)
        v, a, b = m[1], m[2], m[4]
        if m[3] == "with":
            v = "usewith"
        if v == "enter":
            r = next(r for r in self.roomheads if r["id"] == a)
            r["enter"] = len(self.code)
        else:
            def ob(q):
                if q is None or q == "*":
                    return NONE
                if q not in self.objs:
                    raise Bad("nobody knows " + q)
                return self.objs[q]
            key = (VERBS.index(v), ob(a), ob(b))
            if key in [q[:3] for q in self.scripts]:
                raise Bad("told twice")
            self.scripts.append(key + (len(self.code),))
        self.script(body)

    def script(self, body):
        self.loops = []
        self.block(body)
        self.code.append(OP["end"])

    def op(self, name, *a):
        self.code.append(OP[name])
        self.code += b"".join(struct.pack("<H", v) if isinstance(v, int) else v for v in a)

    def hole(self):
        self.code += b"\0\0"
        return len(self.code) - 2

    def fill(self, at):
        self.code[at:at + 2] = struct.pack("<H", len(self.code))

    @staticmethod
    def inside(B, i):
        j = i + 1
        while j < len(B) and B[j][1] > B[i][1]:
            j += 1
        return j

    def block(self, B):
        i = 0
        while i < len(B):
            self.line, d, s = B[i]
            if d != B[0][1]:
                raise Bad("set too far in")
            j = self.inside(B, i)
            sub = B[i + 1:j]
            w = s.split()[0]
            m = re.match(r"(\w+): (.+)", s)
            if s.startswith("if "):
                ends = []
                c = s[3:].rstrip(":")
                while True:
                    self.op("jz", self.cond(c))
                    no = self.hole()
                    self.block(sub)
                    i = j
                    more = i < len(B) and (B[i][2].startswith("elif ") or B[i][2] == "else")
                    if more:
                        self.op("jmp")
                        ends.append(self.hole())
                    self.fill(no)
                    if not more:
                        break
                    self.line = B[i][0]
                    j = self.inside(B, i)
                    sub = B[i + 1:j]
                    if B[i][2] == "else":
                        self.block(sub)
                        i = j
                        break
                    c = B[i][2][5:].rstrip(":")
                for e in ends:
                    self.fill(e)
                continue
            if i + 1 < len(B) and B[i + 1][2].startswith("| ") or s.startswith("| "):
                alts = [(B[i][0], d, s)]
                while j < len(B) and B[j][2].startswith("| "):
                    alts.append((B[j][0], d, B[j][2][2:]))
                    j += 1
                self.op("alt", self.alts, len(alts))
                self.alts += 1
                holes, ends = [self.hole() for _ in alts], []
                for h, a in zip(holes, alts):
                    self.fill(h)
                    self.block([a])
                    self.op("jmp")
                    ends.append(self.hole())
                for e in ends:
                    self.fill(e)
            elif s == "ask:":
                self.ask(sub)
            elif s == "end":
                if not self.loops:
                    raise Bad("the end of what?")
                self.op("jmp")
                self.loops[-1].append(self.hole())
            elif m and m[1] in self.sp:
                self.op("say", self.sp[m[1]], self.text(m[2]))
            elif w in ("set", "clear", "get", "lose"):
                self.op(w, self.flag(s.split()[1], w in ("set", "get")))
                if w in ("get", "lose") and s.split()[1] not in [q[0] for q in self.items]:
                    raise Bad("not a thing to carry")
            elif w == "note":
                self.op("note", self.nt[s.split()[1]])
            elif w == "goto":
                m = re.fullmatch(r"goto (\w+)(?: (\d+),(\d+),(\w+))?", s)
                r = [r["id"] for r in self.roomheads].index(m[1])
                self.op("goto", r, *((int(m[2]), int(m[3]), DIRS[m[4]]) if m[2] else (NONE, 0, 0)))
            elif w == "sub":
                self.op("call")
                self.calls.append((self.hole(), s[4:], self.line))
            elif w == "wait":
                self.op("wait", int(s.split()[1]))
            elif w == "card":
                self.op("card", self.text(re.fullmatch(r'card "(.+)"', s)[1]))
            elif w == "paper":      # the front page of a newspaper, with somebody's picture
                m = re.fullmatch(r'paper (\w+) "(.+)" "(.+)"', s)
                self.op("paper", self.sp[m[1]], self.text(m[2]), self.text(m[3]))
            elif w == "sound":
                self.op("sound", SOUNDS.index(s.split()[1]))
            elif w == "music":
                self.op("music", MUSIC.index(s.split()[1]))
            elif w == "hide":
                self.op("hide", self.sp[s.split()[1]])
            elif s in ("reach", "credits"):
                self.op(s)
            else:
                raise Bad("what is this? " + s)
            i = j

    def ask(self, B):
        opts, i = [], 0
        while i < len(B):
            j = self.inside(B, i)
            m = re.fullmatch(r'"(.+?)"(?: if (.+?))?( once)?:', B[i][2])
            self.line = B[i][0]
            if not m:
                raise Bad("a strange question")
            opts.append((m[1], m[2] or "", bool(m[3]), B[i + 1:j]))
            i = j
        top = len(self.code)
        self.op("ask", len(opts))
        holes = []
        for t, c, o, _ in opts:
            self.code += struct.pack("<HHH", self.text(t), self.cond(c), self.once if o else NONE)
            self.once += o
            holes.append(self.hole())
        after = self.hole()
        self.loops.append([after])
        for (t, c, o, b), h in zip(opts, holes):
            self.fill(h)
            self.block(b)
            self.op("jmp", top)
        for e in self.loops.pop():
            self.fill(e)

    def room(self, s, B):
        m = re.fullmatch(r'room (\w+) "(.+)" (\w+) (\w+)', s)
        r = next(r for r in self.roomheads if r["id"] == m[1])
        r.update(name=self.text(m[2]), pic=self.pictures.index(m[3]), music=MUSIC.index(m[4]), bits=0, tint=0xffffff,
                 walk=[], start=(160, 120, 0), hots=[], whos=[], props=[], fx=[])
        for self.line, _, s in B:
            w = s.split()
            c = self.cond(s.split(" if ")[1]) if " if " in s else NONE
            if w[0] == "walk":
                r["walk"] = [tuple(int(v) for v in re.fullmatch(r"(\d+):(\d+)-(\d+)", q).groups()) for q in w[1:]]
            elif w[0] == "start":
                x, y, d = w[1].split(",")
                r["start"] = (int(x), int(y), DIRS[d])
            elif w[0] == "nohero":
                r["bits"] |= 1
            elif w[0] == "tint":
                r["tint"] = int(w[1], 16)
            elif w[0] == "hot":
                m = re.fullmatch(r'hot (\w+) "(.+)" ([\d,]+) at (\d+),(\d+),(\w+)(?: (exit|walk|take|open|use|talk|look))?(?: if .+)?', s)
                v = m[7] or "look"
                x, y, ww, hh = (int(q) for q in m[3].split(","))
                r["hots"].append((self.objs[m[1]], self.text(m[2]), x, y, ww, hh, int(m[4]), int(m[5]), DIRS[m[6]], VERBS.index("walk" if v == "exit" else v) | (16 if v == "exit" else 0), c))
            elif w[0] == "who":
                m = re.fullmatch(r"who (\w+) (\d+),(\d+),(\w+)(?: at (\d+),(\d+),(\w+))?(?: if .+)?", s)
                at = (int(m[5]), int(m[6]), DIRS[m[7]]) if m[5] else (160, 126, 0)
                r["whos"].append((self.sp[m[1]], self.objs[m[1]], int(m[2]), int(m[3]), DIRS[m[4]]) + at + (c,))
            elif w[0] in ("prop", "patch"):
                at = [int(v) for v in w[2].split(",")] if w[0] == "prop" else (NONE, 0, 0)
                r["props"].append((self.props.index(w[1]), *at, c))
            elif w[0] == "fx":
                at = [int(v) for v in w[2].split(",")]
                r["fx"].append((FX.index(w[1]), at[0], at[1], (at[2] if at[2] >= 0 else 256 - at[2]) if len(at) > 2 else 0, c))
            else:
                raise Bad("not part of a room: " + s)

    # ---- everything, one after another ----
    def settle(self, r):
        """People stand on the floor: a place a little way off it is moved, a mistake is told."""
        off = []

        def floor(x, y, name):
            pts = r["walk"]
            nx = min(max(x, pts[0][0]), pts[-1][0])
            lo, hi = pts[0][1:]
            for (x0, a0, b0), (x1, a1, b1) in zip(pts, pts[1:]):
                if x0 <= nx <= x1:
                    # as the engine has it: towards nought, and the later piece where two meet
                    lo, hi = a0 + int((a1 - a0) * (nx - x0) / (x1 - x0)), b0 + int((b1 - b0) * (nx - x0) / (x1 - x0))
            ny = min(max(y, lo), hi)
            if abs(nx - x) > 12 or abs(ny - y) > 12:
                off.append("%s: %d,%d is off the floor (%d,%d)" % (name, x, y, nx, ny))
            return nx, ny
        says = {v: k for k, v in self.strings.items()}
        r["hots"] = [h[:6] + floor(h[6], h[7], says[h[1]]) + h[8:] for h in r["hots"]]
        r["whos"] = [w[:5] + floor(w[5], w[6], self.speakers[w[0]][0]) + w[7:] for w in r["whos"]]
        if off:
            raise SystemExit("\n".join(off))
        r["start"] = floor(r["start"][0], r["start"][1], "start") + tuple(r["start"][2:])

    def blob(self):
        def table(rows):
            return struct.pack("<H", len(rows)) + b"".join(struct.pack("<%dH" % len(q), *q) for q in rows)
        rooms, offs = bytearray(), []
        for r in self.roomheads:
            if r["walk"] and not r["bits"] & 1:
                self.settle(r)
            for k, most in (("walk", 16), ("hots", 40), ("whos", 12), ("props", 12), ("fx", 10)):      # as many as play.h has room for
                if len(r[k]) > most:
                    raise Bad("%d of %s in a room" % (len(r[k]), k))
            offs.append(len(rooms))
            rooms += struct.pack("<10H", r["name"], r["pic"], r["music"], r["bits"], r["tint"] >> 16, r["tint"] >> 8 & 255, r["tint"] & 255, *r["start"])
            rooms += struct.pack("<H", r.get("enter", NONE))
            for k in ("walk", "hots", "whos", "props", "fx"):
                rooms += table(r[k])
        strs = b"".join(struct.pack("<I", o) for o in self.stroff) + bytes(self.pool)
        parts = [table([(self.once, self.alts, len(self.flags), len(self.stroff))]), strs, bytes(self.code), bytes(self.conds),
                 table([(self.objs[a], b) for a, b in self.items]), table([(b, c >> 16, c >> 8 & 255, c & 255) for a, b, c in self.speakers]),
                 table([(b,) for a, b in self.notes]), table(self.rows), table(self.goals), table(sorted(self.scripts)),
                 struct.pack("<H", len(offs)) + b"".join(struct.pack("<I", o) for o in offs) + bytes(rooms),
                 table([self.pins[i] for i in range(len(self.notes))]), table(self.links), table([(i,) for f, i in self.flags.items() if f.startswith("e_")])]
        head, at = b"", 8 + 4 * len(parts)
        body = b""
        for p in parts:
            p += b"\0" * (-len(p) % 4)
            head += struct.pack("<I", at + len(body))
            body += p
        return b"DKT2" + struct.pack("<I", len(parts)) + head + body


def fits(st):                       # as much as play.h has room for
    assert len(st.flags) <= 256 and st.once <= 448 and st.alts <= 64 and len(st.items) <= 32 and len(st.notes) <= 32 and len(st.code) < 65535


def pack(art):
    st = Story("".join(open(os.path.join(HERE, n), encoding="ascii").read() for n in ("story.txt", "story5.txt")), art.PICTURES, art.PROPS)
    assert [a for a, _ in st.items] == art.ITEMS and [a[0] for a in st.speakers] == ["t"] + art.FIGURES[3:] + ["parrot", "voice"]
    fits(st)
    return st


if __name__ == "__main__":
    import art
    st = pack(art)
    b = st.blob()
    if len(sys.argv) > 1:
        open(sys.argv[1], "wb").write(b)
    print("%d rooms, %d scripts, %d flags, %d strings (longest %d), %d bytes" %
          (len(st.roomheads), len(st.scripts), len(st.flags), len(st.stroff), max(len(s) for s in st.strings), len(b)))
