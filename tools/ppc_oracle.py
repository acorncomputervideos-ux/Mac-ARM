#!/usr/bin/env python3
"""Reference results for the PowerPC interpreter (original code;
docs/PPC.md).

    ppc_oracle.py OUT [STATES]

Needs the Unicorn engine (pip install unicorn): QEMU's PowerPC CPU models
as a library. It is used here only as an independent reference while
testing; nothing from it is built into Ninefold.

For every instruction in the table below it makes STATES random
instruction words (the instruction's own fields random, its reserved bits
clear) and random register states, runs each in Unicorn as a PowerPC 750
in user state (MSR[PR] set, MSR[FP] clear) and writes what happened to
OUT, which tests/host/test_ppc.c replays through the interpreter: the
registers after, the bytes stored, or the exception taken.

A record whose instruction strays outside the test memory is marked
"skip", and one the architecture calls an invalid form, or whose result
it leaves undefined (a load with update into its own base register, lmw
over its base register, a divide by zero...), "undefined".
"""
import random
import struct
import sys

from unicorn import Uc, UcError, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, \
    UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_WRITE
from unicorn.ppc_const import UC_CPU_PPC32_750_V3_1, UC_PPC_REG_0, UC_PPC_REG_CR, \
    UC_PPC_REG_XER, UC_PPC_REG_LR, UC_PPC_REG_CTR, UC_PPC_REG_PC, UC_PPC_REG_MSR

MAGIC = b"PPCV"
VERSION = 1
MEM_SIZE = 0x100000
CODE = 0x80000
AUX = 0x80100                # mtxer/mfxer, see Oracle.aux
MSR_USER = 0x4000            # PR: user state; FP clear

ST_OK, ST_EXCEPTION, ST_SKIP, ST_UNDEFINED = 0, 1, 2, 3

# fields of the instruction word
D, A, B = 0x03E00000, 0x001F0000, 0x0000F800
CRFD, CRFS = 0x03800000, 0x001C0000
RC, OE = 1, 0x400
ALL = 0x03FFFFFF


def x(xo, rc=0):
    """an opcode-31 or opcode-19 extended opcode in place"""
    return xo << 1 | rc


# (name, fixed bits, random fields)
TABLE = [
    ("twi", 3 << 26, ALL), ("mulli", 7 << 26, ALL), ("subfic", 8 << 26, ALL),
    ("cmpli", 10 << 26, CRFD | A | 0xFFFF), ("cmpi", 11 << 26, CRFD | A | 0xFFFF),
    ("addic", 12 << 26, ALL), ("addic.", 13 << 26, ALL), ("addi", 14 << 26, ALL), ("addis", 15 << 26, ALL),
    ("bc", 16 << 26, ALL), ("sc", 17 << 26 | 2, 0), ("b", 18 << 26, ALL),
    ("mcrf", 19 << 26, CRFD | CRFS), ("bclr", 19 << 26 | x(16), D | A | 1),
    ("bcctr", 19 << 26 | x(528), D | A | 1), ("isync", 19 << 26 | x(150), 0), ("rfi", 19 << 26 | x(50), 0),
] + [(n, 19 << 26 | x(xo), D | A | B) for n, xo in (
    ("crnor", 33), ("crandc", 129), ("crxor", 193), ("crnand", 225), ("crand", 257),
    ("creqv", 289), ("crorc", 417), ("cror", 449))] + [
    ("rlwimi", 20 << 26, ALL), ("rlwinm", 21 << 26, ALL), ("rlwnm", 23 << 26, ALL),
    ("ori", 24 << 26, ALL), ("oris", 25 << 26, ALL), ("xori", 26 << 26, ALL), ("xoris", 27 << 26, ALL),
    ("andi.", 28 << 26, ALL), ("andis.", 29 << 26, ALL),
] + [(n, op << 26, ALL) for n, op in (
    ("lwz", 32), ("lwzu", 33), ("lbz", 34), ("lbzu", 35), ("stw", 36), ("stwu", 37), ("stb", 38),
    ("stbu", 39), ("lhz", 40), ("lhzu", 41), ("lha", 42), ("lhau", 43), ("sth", 44), ("sthu", 45),
    ("lmw", 46), ("stmw", 47))] + [
    (n, 31 << 26 | xo << 1, D | A | B | OE | RC) for n, xo in (
        ("add", 266), ("addc", 10), ("adde", 138), ("subf", 40), ("subfc", 8), ("subfe", 136),
        ("mullw", 235), ("mulhw", 75), ("mulhwu", 11), ("divw", 491), ("divwu", 459))] + [
    (n, 31 << 26 | xo << 1, D | A | OE | RC) for n, xo in (
        ("addme", 234), ("addze", 202), ("subfme", 232), ("subfze", 200), ("neg", 104))] + [
    (n, 31 << 26 | x(xo), D | A | B | RC) for n, xo in (
        ("and", 28), ("andc", 60), ("or", 444), ("orc", 412), ("xor", 316), ("nand", 476),
        ("nor", 124), ("eqv", 284), ("slw", 24), ("srw", 536), ("sraw", 792), ("srawi", 824))] + [
    (n, 31 << 26 | x(xo), D | A | RC) for n, xo in (("cntlzw", 26), ("extsh", 922), ("extsb", 954))] + [
    ("cmp", 31 << 26 | x(0), CRFD | A | B), ("cmpl", 31 << 26 | x(32), CRFD | A | B),
    ("tw", 31 << 26 | x(4), D | A | B),
    ("mfcr", 31 << 26 | x(19), D), ("mtcrf", 31 << 26 | x(144), D | 0x000FF000),
    ("mcrxr", 31 << 26 | x(512), CRFD),
    ("mfspr", 31 << 26 | x(339), D), ("mtspr", 31 << 26 | x(467), D),
] + [(n, 31 << 26 | x(xo), D | A | B) for n, xo in (
    ("lwzx", 23), ("lwzux", 55), ("lbzx", 87), ("lbzux", 119), ("lhzx", 279), ("lhzux", 311),
    ("lhax", 343), ("lhaux", 375), ("stwx", 151), ("stwux", 183), ("stbx", 215), ("stbux", 247),
    ("sthx", 407), ("sthux", 439), ("lwbrx", 534), ("stwbrx", 662), ("lhbrx", 790), ("sthbrx", 918),
    ("lwarx", 20), ("lswi", 597), ("lswx", 533), ("stswi", 725), ("stswx", 661))] + [
    ("stwcx.", 31 << 26 | x(150, 1), D | A | B),
] + [(n, 31 << 26 | x(xo), A | B) for n, xo in (
    ("dcbst", 54), ("dcbf", 86), ("dcbtst", 246), ("dcbt", 278), ("icbi", 982), ("dcbz", 1014))] + [
    ("sync", 31 << 26 | x(598), 0), ("eieio", 31 << 26 | x(854), 0),
    # supervisor-only: a program exception in user state
    ("mfmsr", 31 << 26 | x(83), D), ("mtmsr", 31 << 26 | x(146), D), ("dcbi", 31 << 26 | x(470), A | B),
    ("tlbie", 31 << 26 | x(306), B), ("mfsr", 31 << 26 | x(595), D | 0x000F0000),
    # floating point with MSR[FP] clear
] + [("fp%d" % op, op << 26, ALL) for op in (48, 50, 52, 54)] + [
    ("fadds", 59 << 26 | 21 << 1, D | A | B | RC), ("fadd", 63 << 26 | 21 << 1, D | A | B | RC),
    ("fmr", 63 << 26 | x(72), D | B | RC),
    ("lfsx", 31 << 26 | x(535), D | A | B), ("stfiwx", 31 << 26 | x(983), D | A | B),
    # illegal on a 750
] + [("illegal%d" % op, op << 26, ALL) for op in (0, 1, 2, 4, 5, 6, 9, 22, 30, 56, 57, 58, 60, 61, 62)]

SPRS = (1, 8, 9, 1, 8, 9, 26, 272, 287)       # XER LR CTR, and some supervisor ones


def image():
    """the memory the tests start from: xorshift32 bytes from seed 1"""
    out = bytearray(MEM_SIZE)
    v = 1
    for k in range(MEM_SIZE):
        v ^= (v << 13) & 0xFFFFFFFF
        v ^= v >> 17
        v ^= (v << 5) & 0xFFFFFFFF
        out[k] = v & 0xFF
    return bytes(out)


def string_regs(rd, nbytes):
    """the registers lswi/lswx fill"""
    return {(rd + k) & 31 for k in range((nbytes + 3) // 4)}


def undefined(name, w, g, xer):
    rd, ra, rb = w >> 21 & 31, w >> 16 & 31, w >> 11 & 31
    if name in ("lwzu", "lbzu", "lhzu", "lhau", "lwzux", "lbzux", "lhzux", "lhaux"):
        return ra == 0 or ra == rd
    if name in ("stwu", "stbu", "sthu", "stwux", "stbux", "sthux"):
        return ra == 0
    if name == "lmw":
        return ra >= rd
    if name == "lswi":
        return ra in string_regs(rd, rb or 32)
    if name == "lswx":
        n = xer & 0x7F
        return n == 0 or ra in string_regs(rd, n) or rb in string_regs(rd, n)
    if name in ("divw", "divwu"):
        a, b = g[ra], g[rb]
        return b == 0 or (name == "divw" and a == 0x80000000 and b == 0xFFFFFFFF)
    if name in ("mulhw", "mulhwu"):
        return bool(w & OE)
    if name == "stwcx.":
        # Not undefined: a 750 takes an alignment exception, which QEMU
        # does only when the store would happen.
        return ((g[ra] if ra else 0) + g[rb]) & 3 != 0
    if name == "bcctr":
        return not (rd & 4)
    return False


def random_reg(rnd):
    k = rnd.random()
    if k < 0.4:
        return rnd.getrandbits(32)
    if k < 0.8:
        return rnd.randrange(0x20000, 0xE0000)
    return rnd.randrange(-64, 64) & 0xFFFFFFFF


def make_word(rnd, name, fixed, free):
    w = fixed | (rnd.getrandbits(32) & free)
    if name in ("mfspr", "mtspr"):
        spr = rnd.choice(SPRS)
        w |= ((spr & 31) << 5 | spr >> 5) << 11
    return w


class Oracle:
    def __init__(self):
        self.mem = image()
        self.steps, self.intr, self.written = 0, None, set()
        self.fresh()

    def fresh(self):
        """A new Unicorn: one that has run many thousands of records can
        crash (a segmentation fault inside the library)."""
        u = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        u.ctl_set_cpu_model(UC_CPU_PPC32_750_V3_1)
        u.mem_map(0, MEM_SIZE)
        u.mem_write(0, self.mem)
        u.hook_add(UC_HOOK_CODE, self.on_code)
        u.hook_add(UC_HOOK_INTR, self.on_intr)
        u.hook_add(UC_HOOK_MEM_WRITE, self.on_write)
        self.u = u

    def on_code(self, uc, addr, size, ud):
        self.steps += 1
        if self.steps > 1:
            uc.emu_stop()

    def on_intr(self, uc, n, ud):
        self.intr = n
        uc.emu_stop()

    def on_write(self, uc, access, addr, size, value, ud):
        self.written.update(range(addr, addr + size))

    def run(self, w, g, cr, xer, lr, ctr, diff=False):
        u = self.u
        u.mem_write(CODE, struct.pack(">I", w))
        u.ctl_remove_cache(CODE, CODE + 4)
        for k in range(32):
            u.reg_write(UC_PPC_REG_0 + k, g[k])
        self.aux(0x7C0103A6, 0, xer)            # mtxer r0
        u.reg_write(UC_PPC_REG_0, g[0])
        u.reg_write(UC_PPC_REG_CR, cr)
        u.reg_write(UC_PPC_REG_LR, lr)
        u.reg_write(UC_PPC_REG_CTR, ctr)
        u.reg_write(UC_PPC_REG_MSR, MSR_USER)
        self.steps, self.intr, self.written = 0, None, set()
        err = None
        try:
            u.emu_start(CODE, 0xFFFFFFFF, count=2)
        except UcError as e:
            err = e
        out = [u.reg_read(UC_PPC_REG_0 + k) for k in range(32)] + \
              [u.reg_read(r) for r in (UC_PPC_REG_CR, UC_PPC_REG_XER, UC_PPC_REG_LR, UC_PPC_REG_CTR,
                                       UC_PPC_REG_PC)]
        out[33] = self.aux(0x7C0102A6, 0, 0)    # mfxer r0
        if diff:
            self.written |= self.changed()
        writes = []
        for a in sorted(self.written):
            if a < MEM_SIZE:
                b = u.mem_read(a, 1)[0]
                writes.append((a, b))
                u.mem_write(a, self.mem[a:a + 1])
        if self.written:
            u.ctl_remove_cache(CODE, CODE + 4)
        if self.intr is not None:
            return ST_EXCEPTION, self.intr, out, writes
        if err is not None and not (self.steps == 1 and "FETCH_UNMAPPED" in str(err)):
            return ST_SKIP, 0, out, writes
        return ST_OK, 0, out, writes

    def changed(self):
        """The bytes that differ from the image. QEMU's helpers for stmw,
        the string stores and dcbz store without Unicorn's write hook."""
        now = self.u.mem_read(0, MEM_SIZE)
        out = set()
        for base in range(0, MEM_SIZE, 0x1000):
            if now[base:base + 0x1000] != self.mem[base:base + 0x1000]:
                out.update(a for a in range(base, base + 0x1000) if now[a] != self.mem[a])
        out.difference_update(range(CODE, CODE + 4))
        return out

    def aux(self, w, r, v):
        """Run one helper instruction with r = v and return r after.

        Unicorn's XER register reads and writes leave out SO, OV and CA,
        which QEMU keeps apart, so XER is set and read with mtxer and
        mfxer instead."""
        u = self.u
        u.mem_write(AUX, struct.pack(">I", w))
        u.ctl_remove_cache(AUX, AUX + 4)
        u.reg_write(UC_PPC_REG_0 + r, v)
        u.reg_write(UC_PPC_REG_MSR, MSR_USER)
        steps, self.steps = self.steps, -10       # the code hook lets it run
        u.emu_start(AUX, AUX + 4, count=1)
        self.steps = steps
        v = u.reg_read(UC_PPC_REG_0 + r)
        u.mem_write(AUX, self.mem[AUX:AUX + 4])
        return v

    def clear_reservation(self):
        """a stwcx. that fails or not, so no reservation is left over"""
        self.run(31 << 26 | x(150, 1), [0x10000] * 32, 0, 0, 0, 0)


def main():
    out_path = sys.argv[1]
    states = int(sys.argv[2]) if len(sys.argv) > 2 else 200
    o = Oracle()
    recs = []
    counts = [0, 0, 0, 0]
    for idx, (name, fixed, free) in enumerate(TABLE):
        rnd = random.Random(idx * 7919 + 17)
        for _ in range(states):
            if len(recs) % 1000 == 0:
                o.fresh()
            w = make_word(rnd, name, fixed, free)
            g = [random_reg(rnd) for _ in range(32)]
            cr = rnd.getrandbits(32)
            xer = rnd.getrandbits(32) & 0xE000007F
            lr = rnd.choice((rnd.getrandbits(32), rnd.randrange(0x20000, 0xE0000)))
            ctr = rnd.choice((rnd.getrandbits(32), rnd.randrange(0, 4), rnd.randrange(0x20000, 0xE0000)))
            status, intr, out, writes = o.run(w, g, cr, xer, lr, ctr,
                                              diff=name in ("stmw", "stswi", "stswx", "dcbz"))
            if status != ST_SKIP and undefined(name, w, g, xer):
                status = ST_UNDEFINED
            if name == "lwarx":
                o.clear_reservation()
            counts[status] += 1
            recs.append(struct.pack("<BBHI", status, intr, len(writes), w) +
                        struct.pack("<36I", *g, cr, xer, lr, ctr) + struct.pack("<37I", *out) +
                        b"".join(struct.pack("<IB", a, b) for a, b in writes))
    with open(out_path, "wb") as f:
        f.write(MAGIC + struct.pack("<II", VERSION, len(recs)))
        f.writelines(recs)
    print("%s: %d records (%d ok, %d exceptions, %d skipped, %d undefined)" %
          (out_path, len(recs), *counts))


if __name__ == "__main__":
    main()
