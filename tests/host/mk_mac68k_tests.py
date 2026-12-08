#!/usr/bin/env python3
"""Small 68k applications for tests/host/test_mac68k.c, written as machine
code by hand (original), so the trap dispatcher is tested without a 68k
compiler. Each is a resource fork with CODE resources; the encodings are
from the M68000 Programmer's Reference Manual.

    mk_mac68k_tests.py OUTDIR ALRT_ID
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import rsrc  # noqa: E402


class Asm:
    def __init__(self):
        self.w = []
        self.labels = {}
        self.fix = []

    def here(self):
        return 2 * len(self.w)

    def label(self, name):
        self.labels[name] = self.here()

    def words(self, *ws):
        for v in ws:
            self.w.append(v & 0xffff)

    def long(self, v):
        self.words(v >> 16, v)

    # instructions (D = data register number, A = address register number)
    def move_l_imm_d(self, v, d): self.words(0x203C | d << 9); self.long(v)
    def moveq(self, v, d): self.words(0x7000 | d << 9 | (v & 0xff))
    def move_l_d_a5(self, d, off): self.words(0x2B40 | d, off)              # move.l Dd,(off,A5)
    def move_l_a_a5(self, a, off): self.words(0x2B48 | a, off)              # move.l Aa,(off,A5)
    def lea_a5(self, off, a): self.words(0x41ED | a << 9, off)              # lea (off,A5),Aa
    def clr_l_push(self): self.words(0x42A7)
    def clr_w_push(self): self.words(0x4267)
    def move_w_imm_push(self, v): self.words(0x3F3C, v)
    def move_l_imm_push(self, v): self.words(0x2F3C); self.long(v)
    def pop_l_d(self, d): self.words(0x201F | d << 9)
    def pop_w_d(self, d): self.words(0x301F | d << 9)
    def jsr_a5(self, off): self.words(0x4EAD, off)
    def push_l_a5(self, off): self.words(0x2F2D, off)                        # move.l (off,A5),-(sp)
    def pea_a5(self, off): self.words(0x486D, off)                          # pea (off,A5)
    def move_l_imm_a5(self, v, off): self.words(0x2B7C); self.long(v); self.words(off)  # move.l #v,(off,A5)
    def rts(self): self.words(0x4E75)
    def trap(self, word): self.words(word)

    def pea_pc(self, label):                                               # pea (label,PC)
        self.words(0x487A)
        self.fix.append((len(self.w), label))
        self.words(0)

    def code(self):
        for i, lab in self.fix:
            self.w[i] = (self.labels[lab] - 2 * i) & 0xffff
        return struct.pack(">%dH" % len(self.w), *self.w)


def jump_table(entries, below):
    jt = b"".join(struct.pack(">HHHH", off, 0x3F3C, seg, 0xA9F0) for seg, off in entries)
    return struct.pack(">IIII", 32 + len(jt), below, len(jt), 32) + jt


def write(path, segments, entries, below=256, extra=()):
    rf = rsrc.ResourceFork()
    rf.add(b"CODE", 0, jump_table(entries, below))
    for typ, rid, data in extra:
        rf.add(typ, rid, data)
    first = 0
    for n, (code, count) in enumerate(segments, 1):
        rf.add(b"CODE", n, struct.pack(">HH", first, count) + code)
        first += 8 * count
    with open(path, "wb") as f:
        f.write(rf.to_bytes())


def main(argv):
    out, alrt = argv[1], int(argv[2])
    os.makedirs(out, exist_ok=True)

    # traps.rsrc: memory, segments, Gestalt, trap addresses, Pack7, a 68k
    # filter called back from Alert. Results go below A5 (see test_mac68k.c).
    a = Asm()
    a.move_l_imm_d(100, 0); a.trap(0xA122)                 # NewHandle(100)
    a.move_l_a_a5(0, -4)
    a.move_l_imm_d(300, 0); a.trap(0xA024)                 # SetHandleSize(h, 300)
    a.trap(0xA025); a.move_l_d_a5(0, -8)                   # GetHandleSize
    a.jsr_a5(32 + 8 + 2)                                   # jump table entry 1: CODE 2
    a.move_l_d_a5(0, -12)
    a.clr_l_push(); a.trap(0xA975); a.pop_l_d(0); a.move_l_d_a5(0, -16)  # TickCount
    a.move_l_imm_d(0x73797376, 0); a.trap(0xA1AD); a.move_l_a_a5(0, -20)  # Gestalt('sysv')
    a.move_l_imm_d(0xA860, 0); a.trap(0xA746); a.move_l_a_a5(0, -24)     # GetToolTrapAddress(WaitNextEvent)
    a.move_l_imm_d(0xA89F, 0); a.trap(0xA746); a.move_l_a_a5(0, -28)     # ... (_Unimplemented)
    a.move_l_imm_d(0xA9EB, 0); a.trap(0xA746); a.move_l_a_a5(0, -32)     # ... (Pack4: not there)
    a.lea_a5(-96, 0); a.move_l_imm_d(-1234 & 0xffffffff, 0)
    a.move_w_imm_push(0); a.trap(0xA9EE)                   # NumToString(-1234, buf)
    a.lea_a5(-96, 0); a.move_w_imm_push(1); a.trap(0xA9EE) # StringToNum(buf)
    a.move_l_d_a5(0, -36)
    a.clr_w_push(); a.move_w_imm_push(alrt); a.pea_pc("filter"); a.trap(0xA985)   # Alert(id, filter)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -40)
    a.trap(0xA9F4)                                         # ExitToShell
    a.label("filter")
    # FUNCTION filter(d: DialogPtr; VAR e: EventRecord; VAR item: INTEGER): BOOLEAN
    a.words(0x206F, 4)                                     # movea.l (4,sp),a0   ; &item
    a.words(0x30BC, 2)                                     # move.w #2,(a0)
    a.words(0x202F, 12)                                    # move.l (12,sp),d0   ; the dialog
    a.move_l_d_a5(0, -44)
    a.words(0x1F7C, 0x0001, 16)                            # move.b #1,(16,sp)   ; result: true
    a.words(0x205F)                                        # movea.l (sp)+,a0    ; return address
    a.words(0x4FEF, 12)                                    # lea (12,sp),sp      ; parameters
    a.words(0x4ED0)                                        # jmp (a0)
    seg2 = Asm()
    seg2.moveq(42, 0); seg2.rts()
    write(os.path.join(out, "traps.rsrc"), [(a.code(), 1), (seg2.code(), 1)], [(1, 0), (2, 0)])

    # illegal.rsrc: an illegal instruction
    a = Asm(); a.moveq(1, 0); a.words(0x4AFC)
    write(os.path.join(out, "illegal.rsrc"), [(a.code(), 1)], [(1, 0)])
    # missing.rsrc: a trap Ninefold lacks (Pack4, SANE)
    a = Asm(); a.move_l_imm_push(0); a.move_l_imm_push(0); a.trap(0xA9EB)
    write(os.path.join(out, "missing.rsrc"), [(a.code(), 1)], [(1, 0)])
    # buserr.rsrc: a read from an address with no memory
    a = Asm(); a.words(0x2039); a.long(0xF0000000)         # move.l ($F0000000).l,d0
    write(os.path.join(out, "buserr.rsrc"), [(a.code(), 1)], [(1, 0)])
    # files.rsrc: _Open with a parameter block naming no file: an error in
    # D0 (and ioResult), and the program goes on to ExitToShell
    a = Asm(); a.lea_a5(-80, 0); a.trap(0xA000); a.move_l_d_a5(0, -4)
    a.trap(0xA9F4)
    write(os.path.join(out, "files.rsrc"), [(a.code(), 1)], [(1, 0)])

    # dialog.rsrc: GetNewDialog, then SetDialogItem gives item 1 a new type
    # and box, and GetDialogItem reads them back. Below A5: -4 the dialog,
    # -8 the type and -12 the handle GetDialogItem gave, -20 the new box.
    dlog = struct.pack(">4hhBBBBihB", 60, 60, 160, 260, 1, 1, 0, 0, 0, 0, 128, 0) + b"\0"
    ditl = struct.pack(">hI4hB", 0, 0, 10, 10, 30, 100, 136) + bytes([2]) + b"Hi"
    a = Asm()
    a.clr_l_push(); a.move_w_imm_push(128); a.clr_l_push(); a.move_l_imm_push(0xFFFFFFFF)
    a.trap(0xA97C); a.pop_l_d(0); a.move_l_d_a5(0, -4)          # GetNewDialog(128, nil, -1)
    a.move_l_imm_a5(0x0014001E, -20); a.move_l_imm_a5(0x002800C8, -16)   # box (20,30,40,200)
    a.push_l_a5(-4); a.move_w_imm_push(1); a.move_w_imm_push(8)
    a.move_l_imm_push(0x12345678); a.pea_a5(-20); a.trap(0xA98E)     # SetDialogItem(d, 1, 8, h, &box)
    a.push_l_a5(-4); a.move_w_imm_push(1); a.pea_a5(-8); a.pea_a5(-12); a.pea_a5(-28)
    a.trap(0xA98D)                                               # GetDialogItem(d, 1, &type, &h, &box)
    a.push_l_a5(-4); a.trap(0xA983)                              # DisposeDialog(d)
    a.trap(0xA9F4)
    write(os.path.join(out, "dialog.rsrc"), [(a.code(), 1)], [(1, 0)],
          extra=[(b"DLOG", 128, dlog), (b"DITL", 128, ditl)])


if __name__ == "__main__":
    main(sys.argv)
