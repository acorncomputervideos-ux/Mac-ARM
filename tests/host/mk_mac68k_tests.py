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
        self.fix8 = []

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
    def move_w_imm_a5(self, v, off): self.words(0x3B7C, v, off)            # move.w #v,(off,A5)
    def rts(self): self.words(0x4E75)
    def trap(self, word): self.words(word)

    def bcc_s(self, cond, label):                                          # Bcc.S label
        self.fix8.append((len(self.w), label))
        self.words(0x6000 | cond << 8)

    def pea_pc(self, label):                                               # pea (label,PC)
        self.words(0x487A)
        self.fix.append((len(self.w), label))
        self.words(0)

    def code(self):
        for i, lab in self.fix:
            self.w[i] = (self.labels[lab] - 2 * i) & 0xffff
        for i, lab in self.fix8:
            d = self.labels[lab] - (2 * i + 2)
            assert -128 <= d <= 127 and d != 0
            self.w[i] |= d & 0xff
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
    a.move_l_imm_d(0xA9F2, 0); a.trap(0xA746); a.move_l_a_a5(0, -32)     # ... (Launch: not there)
    a.lea_a5(-96, 0); a.move_l_imm_d(-1234 & 0xffffffff, 0)
    a.move_w_imm_push(0); a.trap(0xA9EE)                   # NumToString(-1234, buf)
    a.lea_a5(-96, 0); a.move_w_imm_push(1); a.trap(0xA9EE) # StringToNum(buf)
    a.move_l_d_a5(0, -36)
    a.move_l_imm_d(0x70726F63, 0); a.trap(0xA1AD); a.move_l_a_a5(0, -48)  # Gestalt('proc')
    a.moveq(0, 0); a.words(0x1038, 0x012F); a.move_l_d_a5(0, -52)        # move.b CPUFlag,d0
    a.words(0xF4F8)                                        # cpusha bc: a 68040's, in supervisor state as Mac programs run
    # a full-screen program hides the menu bar: MBarHeight 0, as BigMaclock does
    a.words(0x31FC, 0, 0x0BAA); a.trap(0xA937)             # move.w #0,MBarHeight; DrawMenuBar
    a.moveq(-1, 0); a.words(0x3038, 0x0BAA); a.move_l_d_a5(0, -56)   # it is still 0 after a trap
    a.words(0x31FC, 20, 0x0BAA); a.trap(0xA937)            # and shows it again
    a.moveq(-1, 0); a.words(0x3038, 0x0BAA); a.move_l_d_a5(0, -60)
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
    # missing.rsrc: a trap Ninefold lacks (_Launch)
    a = Asm(); a.move_l_imm_push(0); a.move_l_imm_push(0); a.trap(0xA9F2)
    write(os.path.join(out, "missing.rsrc"), [(a.code(), 1)], [(1, 0)])
    # buserr.rsrc: a read from an address with no memory
    a = Asm(); a.words(0x2039); a.long(0xF0000000)         # move.l ($F0000000).l,d0
    write(os.path.join(out, "buserr.rsrc"), [(a.code(), 1)], [(1, 0)])
    # files.rsrc: _Open with a parameter block naming no file: an error in
    # D0 (and ioResult), and the program goes on to ExitToShell
    a = Asm(); a.lea_a5(-80, 0); a.trap(0xA000); a.move_l_d_a5(0, -4)
    a.trap(0xA9F4)
    write(os.path.join(out, "files.rsrc"), [(a.code(), 1)], [(1, 0)])

    # folder.rsrc: FindFolder (_AliasDispatch, selector 0 in D0), run with
    # the card mounted. Results below A5: -64 vRefNum, -68 dirID, -72 the
    # result for 'pref' (created); -76 the result for a type with no folder.
    a = Asm()
    # FindFolder(kOnSystemDisk, 'pref', kCreateFolder, VAR vRefNum, VAR dirID): -64 vRefNum, -68 dirID, -72 result
    a.clr_w_push(); a.move_w_imm_push(0x8000); a.words(0x2F3C, 0x7072, 0x6566); a.move_w_imm_push(0x0100)
    a.pea_a5(-64); a.pea_a5(-68); a.moveq(0, 0); a.trap(0xA823)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -72)
    # FindFolder(kOnSystemDisk, 'zzzz', kDontCreateFolder, ...): a type there is no folder for, -76
    a.clr_w_push(); a.move_w_imm_push(0x8000); a.words(0x2F3C, 0x7A7A, 0x7A7A); a.move_w_imm_push(0)
    a.pea_a5(-80); a.pea_a5(-84); a.moveq(0, 0); a.trap(0xA823)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -76)
    # an FSSpec at -200 for "p" in Preferences: its vRefNum and dirID from FindFolder
    a.words(0x3B6D, -64 & 0xffff, -200 & 0xffff)               # move.w (-64,a5),(-200,a5)
    a.words(0x2B6D, -68 & 0xffff, -198 & 0xffff)               # move.l (-68,a5),(-198,a5)
    a.words(0x3B7C, 0x0170, -194 & 0xffff)                     # move.w #$0170,(-194,a5): "p"
    # NewAliasMinimal(&spec, VAR alias): -204 the alias, -88 the result
    a.clr_w_push(); a.pea_a5(-200); a.pea_a5(-204); a.moveq(8, 0); a.trap(0xA823)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -88)
    # ResolveAlias(nil, alias, VAR spec at -290, VAR wasChanged at -292): -92 the result
    a.clr_w_push(); a.clr_l_push(); a.push_l_a5(-204); a.pea_a5(-290); a.pea_a5(-292)
    a.moveq(3, 0); a.trap(0xA823)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -92)
    # _FontDispatch: SetOutlinePreferred(TRUE), then GetOutlinePreferred at -96, IsOutline(1/1, 1/1) at -100
    a.move_w_imm_push(0x0100); a.moveq(1, 0); a.trap(0xA854)
    a.clr_w_push(); a.moveq(9, 0); a.trap(0xA854); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -96)
    a.clr_w_push(); a.move_l_imm_push(0x00010001); a.move_l_imm_push(0x00010001); a.moveq(0, 0)
    a.trap(0xA854); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -100)
    # HMGetHelpMenuHandle(VAR menu at -108): the result at -104
    a.move_l_imm_a5(0x12345678, -108)
    a.clr_w_push(); a.pea_a5(-108); a.words(0x303C, 0x0200); a.trap(0xA830)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -104)
    a.trap(0xA9F4)
    write(os.path.join(out, "folder.rsrc"), [(a.code(), 1)], [(1, 0)], below=320)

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

    wdef_app(out)
    cdef_app(out)
    mdef_app(out)
    sane_app(out)
    sound_app(out)
    compat_app(out)


def wdef_code():
    """A 'WDEF' (original): counts each message in a word at CurrentA5 - 120
    + 2 * message, makes both regions the rectangle (100,100,200,300) for
    wCalcRgns, and answers wInContent to wHit. FUNCTION MyWDEF(varCode:
    INTEGER; theWindow: WindowPtr; message: INTEGER; param: LONGINT): LONGINT"""
    a = Asm()
    a.words(0x2078, 0x0904)                    # movea.l (CurrentA5).w,a0
    a.words(0x302F, 8)                         # move.w (8,sp),d0      ; message
    a.words(0xD040)                            # add.w d0,d0
    a.words(0x43E8, -120 & 0xffff)             # lea (-120,a0),a1
    a.words(0x5271, 0x0000)                    # addq.w #1,(0,a1,d0.w)
    a.words(0x0C40, 4)                         # cmpi.w #2*wCalcRgns,d0
    a.bcc_s(6, "notcalc")                      # bne.s
    a.words(0x226F, 10)                        # movea.l (10,sp),a1    ; theWindow
    a.words(0x2F29, 114)                       # move.l (strucRgn,a1),-(sp)
    a.pea_pc("rect")
    a.trap(0xA8DF)                             # RectRgn
    a.words(0x226F, 10)
    a.words(0x2F29, 118)                       # move.l (contRgn,a1),-(sp)
    a.pea_pc("rect")
    a.trap(0xA8DF)
    a.moveq(0, 1)
    a.bcc_s(0, "done")                         # bra.s
    a.label("notcalc")
    a.moveq(0, 1)
    a.words(0x0C40, 2)                         # cmpi.w #2*wHit,d0
    a.bcc_s(6, "done")
    a.moveq(1, 1)                              # wInContent
    a.label("done")
    a.words(0x2F41, 16)                        # move.l d1,(16,sp)     ; the result
    a.words(0x205F)                            # movea.l (sp)+,a0
    a.words(0x4FEF, 12)                        # lea (12,sp),sp
    a.words(0x4ED0)                            # jmp (a0)
    a.label("rect")
    a.words(100, 100, 200, 300)
    return a.code()


def wdef_app(out):
    """wdef.rsrc: NewWindow with procID 32 (WDEF 2, variant 0), FindWindow
    inside and outside it, DisposeWindow. Below A5: -4 the window, -8 what
    FindWindow gave back, -12 its part inside, -16 its part outside."""
    a = Asm()
    a.clr_l_push(); a.clr_l_push(); a.pea_pc("bounds"); a.pea_pc("title")
    a.move_w_imm_push(0x0100); a.move_w_imm_push(32); a.move_l_imm_push(0xFFFFFFFF)
    a.move_w_imm_push(0x0100); a.clr_l_push()
    a.trap(0xA913); a.pop_l_d(0); a.move_l_d_a5(0, -4)          # NewWindow
    a.clr_w_push(); a.move_l_imm_push(0x00960096); a.pea_a5(-8)
    a.trap(0xA92C); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -12)   # FindWindow((150,150))
    a.clr_w_push(); a.move_l_imm_push(0x00500032); a.pea_a5(-20)
    a.trap(0xA92C); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -16)   # FindWindow((80,50))
    a.push_l_a5(-4); a.trap(0xA914)                              # DisposeWindow
    a.trap(0xA9F4)
    a.label("bounds")
    a.words(110, 110, 190, 290)
    a.label("title")
    a.words(0x0157)                                              # "W"
    write(os.path.join(out, "wdef.rsrc"), [(a.code(), 1)], [(1, 0)], extra=[(b"WDEF", 2, wdef_code())])


def cdef_code():
    """A 'CDEF' (original): counts each message in a word at CurrentA5 - 160
    + 2 * message, paints its rectangle for drawCntl and answers inButton
    (10) to testCntl. Same calling convention as a 'WDEF'."""
    a = Asm()
    a.words(0x2078, 0x0904)                    # movea.l (CurrentA5).w,a0
    a.words(0x302F, 8)                         # move.w (8,sp),d0      ; message
    a.words(0xD040)                            # add.w d0,d0
    a.words(0x43E8, -160 & 0xffff)             # lea (-160,a0),a1
    a.words(0x5271, 0x0000)                    # addq.w #1,(0,a1,d0.w)
    a.moveq(0, 1)
    a.words(0x0C40, 2)                         # cmpi.w #2*testCntl,d0
    a.bcc_s(6, "notest")
    a.moveq(10, 1)                             # inButton
    a.bcc_s(0, "done")
    a.label("notest")
    a.words(0x4A40)                            # tst.w d0              ; drawCntl
    a.bcc_s(6, "done")
    a.words(0x226F, 10)                        # movea.l (10,sp),a1    ; theControl
    a.words(0x2251)                            # movea.l (a1),a1
    a.words(0x4869, 8)                         # pea (contrlRect,a1)
    a.trap(0xA8A2)                             # PaintRect
    a.moveq(0, 1)
    a.label("done")
    a.words(0x2F41, 16)                        # move.l d1,(16,sp)
    a.words(0x205F)                            # movea.l (sp)+,a0
    a.words(0x4FEF, 12)                        # lea (12,sp),sp
    a.words(0x4ED0)                            # jmp (a0)
    return a.code()


def cdef_app(out):
    """cdef.rsrc: a window, NewControl with procID 48 (CDEF 3), the colour
    at the control's middle, TestControl, DisposeControl. Below A5: -4 the
    window, -8 the control, -12 TestControl's part, -16 GetPixel there
    (black: true)."""
    a = Asm()
    a.clr_l_push(); a.clr_l_push(); a.pea_pc("bounds"); a.pea_pc("title")
    a.move_w_imm_push(0x0100); a.move_w_imm_push(0); a.move_l_imm_push(0xFFFFFFFF)
    a.move_w_imm_push(0); a.clr_l_push()
    a.trap(0xA913); a.pop_l_d(0); a.move_l_d_a5(0, -4)          # NewWindow
    a.push_l_a5(-4); a.trap(0xA873)                              # SetPort
    a.clr_l_push(); a.push_l_a5(-4); a.pea_pc("crect"); a.pea_pc("title")
    a.move_w_imm_push(0x0100); a.clr_w_push(); a.clr_w_push(); a.move_w_imm_push(1)
    a.move_w_imm_push(48); a.clr_l_push()
    a.trap(0xA954); a.pop_l_d(0); a.move_l_d_a5(0, -8)          # NewControl
    a.clr_w_push(); a.move_w_imm_push(30); a.move_w_imm_push(20)
    a.trap(0xA865); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -16)   # GetPixel(30, 20)
    a.clr_w_push(); a.push_l_a5(-8); a.move_l_imm_push(0x0014001E)
    a.trap(0xA966); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -12)   # TestControl((20,30))
    a.push_l_a5(-8); a.trap(0xA955)                              # DisposeControl
    a.push_l_a5(-4); a.trap(0xA914)                              # DisposeWindow
    a.trap(0xA9F4)
    a.label("bounds")
    a.words(60, 60, 140, 240)
    a.label("crect")
    a.words(10, 10, 30, 50)
    a.label("title")
    a.words(0x0143)                                              # "C"
    write(os.path.join(out, "cdef.rsrc"), [(a.code(), 1)], [(1, 0)], extra=[(b"CDEF", 3, cdef_code())])


def mdef_code():
    """A 'MDEF' (original): counts each message in a word at CurrentA5 - 180
    + 2 * message; mSizeMsg makes the menu 100 by 40; mChooseMsg picks item
    2 anywhere in the menu, none outside. PROCEDURE MyMDEF(message: INTEGER;
    theMenu: MenuHandle; VAR menuRect: Rect; hitPt: Point; VAR whichItem:
    INTEGER)"""
    a = Asm()
    a.words(0x2078, 0x0904)                    # movea.l (CurrentA5).w,a0
    a.words(0x302F, 20)                        # move.w (20,sp),d0     ; message
    a.words(0xD040)                            # add.w d0,d0
    a.words(0x43E8, -180 & 0xffff)             # lea (-180,a0),a1
    a.words(0x5271, 0x0000)                    # addq.w #1,(0,a1,d0.w)
    a.words(0x0C40, 4)                         # cmpi.w #2*mSizeMsg,d0
    a.bcc_s(6, "notsize")
    a.words(0x226F, 16)                        # movea.l (16,sp),a1    ; theMenu
    a.words(0x2251)                            # movea.l (a1),a1
    a.words(0x337C, 100, 2)                    # move.w #100,(menuWidth,a1)
    a.words(0x337C, 40, 4)                     # move.w #40,(menuHeight,a1)
    a.bcc_s(0, "done")
    a.label("notsize")
    a.words(0x0C40, 2)                         # cmpi.w #2*mChooseMsg,d0
    a.bcc_s(6, "done")
    a.clr_w_push()                             # PtInRect(hitPt, menuRect^)
    a.words(0x2F2F, 10)                        # move.l (10,sp),-(sp)  ; hitPt
    a.words(0x2F2F, 18)                        # move.l (18,sp),-(sp)  ; menuRect
    a.trap(0xA8AD)
    a.words(0x121F)                            # move.b (sp)+,d1
    a.words(0x226F, 4)                         # movea.l (4,sp),a1     ; whichItem
    a.words(0x4251)                            # clr.w (a1)
    a.words(0x4A01)                            # tst.b d1
    a.bcc_s(7, "done")                         # beq.s
    a.words(0x32BC, 2)                         # move.w #2,(a1)
    a.label("done")
    a.words(0x205F)                            # movea.l (sp)+,a0
    a.words(0x4FEF, 18)                        # lea (18,sp),sp
    a.words(0x4ED0)                            # jmp (a0)
    return a.code()


def mdef_app(out):
    """mdef.rsrc: GetMenu 200 (whose 'MENU' names MDEF 5), InsertMenu,
    DrawMenuBar, MenuSelect at (5,30), DeleteMenu. Below A5: -4 the menu,
    -8 MenuSelect's result, -12 menuWidth and menuHeight."""
    a = Asm()
    a.clr_l_push(); a.move_w_imm_push(200)
    a.trap(0xA9BF); a.pop_l_d(0); a.move_l_d_a5(0, -4)          # GetMenu
    a.push_l_a5(-4); a.clr_w_push(); a.trap(0xA935)              # InsertMenu
    a.trap(0xA937)                                               # DrawMenuBar
    a.clr_l_push(); a.move_l_imm_push(0x0005001E)
    a.trap(0xA93D); a.pop_l_d(0); a.move_l_d_a5(0, -8)          # MenuSelect
    a.words(0x206D, -4 & 0xffff)                                 # movea.l (-4,a5),a0
    a.words(0x2050)                                              # movea.l (a0),a0
    a.words(0x2028, 2)                                           # move.l (2,a0),d0
    a.move_l_d_a5(0, -12)
    a.clr_w_push(); a.trap(0xA938)                               # HiliteMenu(0)
    a.move_w_imm_push(200); a.trap(0xA936)                       # DeleteMenu
    a.trap(0xA9F4)
    menu = (struct.pack(">hhhhhI", 200, 0, 0, 5, 0, 0xFFFFFFFF) + b"\x01M"
            + b"\x03One\0\0\0\0" + b"\x03Two\0\0\0\0" + b"\0")
    write(os.path.join(out, "mdef.rsrc"), [(a.code(), 1)], [(1, 0)],
          extra=[(b"MDEF", 5, mdef_code()), (b"MENU", 200, menu)])


def sane_app(out):
    """sane.rsrc: SANE through _FP68K, _Elems68K and _Pack7. Below A5:
    -20 x (extended), -40 y, -52 an integer, -54 another, -56 an index,
    -100 a decimal, -104 a decform, -140 another decimal, -142 validPrefix,
    -150 a double, -160 the environment, -162 and -164 Scc results of a
    compare, -200 a string (Dec2Str), -300 a Pascal string to scan."""
    def fp(a, op, *addrs):            # push the operand addresses, last first, then the opword
        for off in reversed(addrs):
            a.pea_a5(off)
        a.move_w_imm_push(op)
    a = Asm()
    a.move_l_imm_a5(0x3FFF8000, -20); a.move_l_imm_a5(0, -16); a.move_w_imm_a5(0, -12)   # x = 1
    a.move_w_imm_a5(3, -52)
    fp(a, 0x2006, -20, -52); a.trap(0xA9EB)                      # FDIVI: x /= 3
    a.move_l_imm_a5(0x0000000A, -104)                            # decform: float, 10 digits
    fp(a, 0x000B, -100, -20, -104); a.trap(0xA9EB)               # FX2DEC
    a.push_l_a5(-104); a.pea_a5(-100); a.pea_a5(-200)
    a.move_w_imm_push(3); a.trap(0xA9EE)                         # Dec2Str(f, d, s)
    a.move_l_imm_a5(0x3FFE8000, -40); a.move_l_imm_a5(0, -36); a.move_w_imm_a5(0, -32)   # y = 0.5
    fp(a, 0x0008, -20, -40); a.trap(0xA9EB)                      # FCMPX x, y
    a.words(0x5DED, -162 & 0xffff)                               # slt (-162,a5)
    a.words(0x55ED, -164 & 0xffff)                               # scs (-164,a5)
    a.move_l_imm_a5(0x40028000, -40)                             # y = 8
    fp(a, 0x0002, -40); a.trap(0xA9EC)                           # Elems68K log2: y = 3
    fp(a, 0x2010, -54, -40); a.trap(0xA9EB)                      # FX2I
    text = b"  -12.5e2x"
    pstr = bytes([len(text)]) + text + b"\0"
    for i in range(0, len(pstr), 4):
        a.move_l_imm_a5(int.from_bytes(pstr[i:i + 4].ljust(4, b"\0"), "big"), -300 + i)
    a.move_w_imm_a5(1, -56)
    a.pea_a5(-300); a.pea_a5(-56); a.pea_a5(-140); a.pea_a5(-142)
    a.move_w_imm_push(2); a.trap(0xA9EE)                         # PStr2Dec(s, index, d, valid)
    fp(a, 0x0809, -150, -140); a.trap(0xA9EB)                    # FDEC2D
    fp(a, 0x0003, -160); a.trap(0xA9EB)                          # FGETENV
    a.trap(0xA9F4)
    write(os.path.join(out, "sane.rsrc"), [(a.code(), 1)], [(1, 0)], below=512)


def sound_app(out):
    """sound.rsrc: the Sound Manager through its own traps and
    _SoundDispatch (11e). Below A5: -4 the channel, -8 SndNewChannel's
    result, -12 SndSoundManagerVersion, -16 SndDoCommand's result, -20
    SndChannelStatus's, -24 SndDisposeChannel's, -40 a SndCommand, -80 an
    SCStatus."""
    a = Asm()
    a.move_l_imm_a5(0, -4)
    a.clr_w_push(); a.pea_a5(-4); a.move_w_imm_push(1)          # squareWaveSynth
    a.move_l_imm_push(0); a.move_l_imm_push(0)
    a.trap(0xA807)                                               # SndNewChannel(&chan, 1, 0, nil)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -8)
    a.clr_l_push(); a.move_l_imm_d(0x000C0008, 0); a.trap(0xA800)   # SndSoundManagerVersion
    a.pop_l_d(0); a.move_l_d_a5(0, -12)
    a.move_w_imm_a5(40, -40); a.move_w_imm_a5(2000, -38); a.move_l_imm_a5(60, -36)   # freqDurationCmd, 1 s, note 60
    a.clr_w_push(); a.push_l_a5(-4); a.pea_a5(-40); a.move_w_imm_push(0x0100)
    a.trap(0xA803)                                               # SndDoCommand(chan, cmd, true)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -16)
    a.clr_w_push(); a.push_l_a5(-4); a.move_w_imm_push(24); a.pea_a5(-80)
    a.move_l_imm_d(0x05100008, 0); a.trap(0xA800)                # SndChannelStatus(chan, 24, &status)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -20)
    a.clr_w_push(); a.push_l_a5(-4); a.move_w_imm_push(0x0100)
    a.trap(0xA801)                                               # SndDisposeChannel(chan, true)
    a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -24)
    a.trap(0xA9F4)
    write(os.path.join(out, "sound.rsrc"), [(a.code(), 1)], [(1, 0)])


def compat_app(out):
    """compat.rsrc: traps added for compatibility (12), checking their
    results and that each takes its parameters off the stack. Below A5:
    -4 FixDiv(3, 2), -8 BitShift(1, 4), -12 PinRect, -16 SystemEdit,
    -20 the stack pointer before, -24 after, -40 LongMul's Int64Bit,
    -48 a Rect (10,20,30,40)."""
    a = Asm()
    a.words(0x2B4F, -20 & 0xffff)                                # move.l sp,(-20,a5)
    a.clr_l_push(); a.move_l_imm_push(0x30000); a.move_l_imm_push(0x20000)
    a.trap(0xA84D); a.pop_l_d(0); a.move_l_d_a5(0, -4)           # FixDiv
    a.clr_l_push(); a.move_l_imm_push(1); a.move_w_imm_push(4)
    a.trap(0xA85C); a.pop_l_d(0); a.move_l_d_a5(0, -8)           # BitShift
    a.move_l_imm_a5(0x000A0014, -48); a.move_l_imm_a5(0x001E0028, -44)
    a.clr_l_push(); a.pea_a5(-48); a.move_l_imm_push(0x00630000)   # v 99, h 0
    a.trap(0xA94E); a.pop_l_d(0); a.move_l_d_a5(0, -12)          # PinRect
    a.clr_w_push(); a.move_w_imm_push(3)
    a.trap(0xA9C2); a.moveq(0, 0); a.pop_w_d(0); a.move_l_d_a5(0, -16)   # SystemEdit
    a.move_l_imm_push(0x40000000); a.move_l_imm_push(-8 & 0xffffffff); a.pea_a5(-40)
    a.trap(0xA867)                                               # LongMul
    a.move_w_imm_push(0x0100); a.trap(0xA814)                    # SetFractEnable(true)
    a.trap(0xA9E6)                                               # InitAllPacks
    a.words(0x2B4F, -24 & 0xffff)                                # move.l sp,(-24,a5)
    a.trap(0xA9F4)
    write(os.path.join(out, "compat.rsrc"), [(a.code(), 1)], [(1, 0)])


if __name__ == "__main__":
    main(sys.argv)
