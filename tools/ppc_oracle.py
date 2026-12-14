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
in user state (MSR[PR] and MSR[FP] set, FE0 and FE1 clear) and writes what happened to
OUT, which tests/host/test_ppc.c replays through the interpreter: the
registers after (the floating-point ones and the FPSCR too), the bytes
stored, or the exception taken.

Floating-point values are drawn from the cases that matter (zeros,
denormals, infinities, quiet and signalling NaNs, numbers near overflow
and underflow, single-precision values, small integers) as well as at
random, and the FPSCR's rounding mode, enable bits and sticky bits at
random. Each record says which FPSCR bits not to compare: FR always
(QEMU does not compute it), FPRF after fctiw and fctiwz (undefined), and
FI and FPRF's C bit after fcmpu and fcmpo (QEMU clears FI and sets C
for an unordered result; the architecture changes neither), FI after
fctiw, fctiwz, mtfsb0, mtfsb1, mtfsf and mtfsfi (QEMU leaves it after
an exact fctiw, clears it after mtfsb and will not set it with mtfsf), mtfsb1 of NI (QEMU will not set it),
FPRF after a single-precision result that is a single-precision
denormal (QEMU classifies it as a double), and
FX when an exception bit was set already (QEMU sets FX for an exception
that recurs; the architecture only when an exception bit goes from 0 to
1). A floating-point program exception in QEMU makes a record
"undefined": QEMU takes one for an enabled exception even with
MSR[FE0,FE1] clear, where the architecture (and Mac OS) take none.

A record whose instruction strays outside the test memory is marked
"skip", and one the architecture calls an invalid form, or whose result
it leaves undefined (a load with update into its own base register, lmw
over its base register, a divide by zero...), "undefined". So are two
cases where QEMU does not do what the architecture says: an enabled
invalid operation or zero divide (QEMU writes the target, which should
be left alone), and fctiw/fctiwz of a number out of range (QEMU gives
0x80000000 for a large positive number as well). The third: fnmadd and
fnmsub round toward +infinity or -infinity (QEMU negates before
rounding; the 750 manual defines them as fmadd or fmsub, then negate).
The fourth: fres and frsqrte of zero (QEMU raises no zero-divide
exception). The fifth: a multiply-add of infinity times zero (or a NaN) plus an
infinity, where QEMU raises VXISI as well (the product is not an
infinity; the books don't settle it). The sixth: a single-precision
result at or below 2^-126 (QEMU rounds single-precision arithmetic to
24 bits but with the double exponent range, so it never denormalizes a
single-precision result or reports its underflow). The seventh: a
double denormal result with UE enabled (QEMU raises underflow only for
an inexact one; the architecture, for any tiny result when UE is set).
"""
import random
import re
import struct
import sys

from unicorn import Uc, UcError, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, \
    UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_WRITE
from unicorn.ppc_const import UC_CPU_PPC32_750_V3_1, UC_PPC_REG_0, UC_PPC_REG_CR, \
    UC_PPC_REG_XER, UC_PPC_REG_LR, UC_PPC_REG_CTR, UC_PPC_REG_PC, UC_PPC_REG_MSR, UC_PPC_REG_FPR0, \
    UC_PPC_REG_FPSCR

MAGIC = b"PPCV"
VERSION = 2
MEM_SIZE = 0x100000
CODE = 0x80000
AUX = 0x80100                # mtxer/mfxer, see Oracle.aux
MSR_USER = 0x6000            # PR: user state; FP: floating point available

ST_OK, ST_EXCEPTION, ST_SKIP, ST_UNDEFINED = 0, 1, 2, 3
FLAG_FPR_LOW = 1             # compare only the low words of the FPRs (fctiw's high word is undefined)
FPSCR_FR, FPSCR_FPRF = 0x00040000, 0x0001F000
FPSCR_FI, FPSCR_C, FPSCR_UE = 0x00020000, 0x00010000, 0x20
FPSCR_FX, FPSCR_EXC = 0x80000000, 0x1FF80700        # FX; the sticky exception bits
FP_OP = re.compile(r"f|mtfs|mcrfs")
FPSCR_VX, FPSCR_ZX, FPSCR_VXCVI, FPSCR_VE, FPSCR_ZE = 0x20000000, 0x04000000, 0x100, 0x80, 0x10

# fields of the instruction word
D, A, B = 0x03E00000, 0x001F0000, 0x0000F800
C = 0x000007C0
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
] + [(n, op << 26, ALL) for n, op in (
    ("lfs", 48), ("lfsu", 49), ("lfd", 50), ("lfdu", 51), ("stfs", 52), ("stfsu", 53), ("stfd", 54),
    ("stfdu", 55))] + [
    (n, 31 << 26 | x(xo), D | A | B) for n, xo in (
        ("lfsx", 535), ("lfsux", 567), ("lfdx", 599), ("lfdux", 631), ("stfsx", 663), ("stfsux", 695),
        ("stfdx", 727), ("stfdux", 759), ("stfiwx", 983))] + [
    # A-form arithmetic, double (63) and single (59)
] + [(n + sfx, op << 26 | xo << 1, fields) for op, sfx in ((63, ""), (59, "s")) for n, xo, fields in (
    ("fdiv", 18, D | A | B | RC), ("fsub", 20, D | A | B | RC), ("fadd", 21, D | A | B | RC),
    ("fmul", 25, D | A | C | RC), ("fmsub", 28, D | A | B | C | RC), ("fmadd", 29, D | A | B | C | RC),
    ("fnmsub", 30, D | A | B | C | RC), ("fnmadd", 31, D | A | B | C | RC), ("fsqrt", 22, D | B | RC))] + [
    ("fres", 59 << 26 | 24 << 1, D | B | RC), ("frsqrte", 63 << 26 | 26 << 1, D | B | RC),
    ("fsel", 63 << 26 | 23 << 1, D | A | B | C | RC),
] + [(n, 63 << 26 | x(xo), f) for n, xo, f in (
    ("fcmpu", 0, CRFD | A | B), ("fcmpo", 32, CRFD | A | B), ("frsp", 12, D | B | RC),
    ("fctiw", 14, D | B | RC), ("fctiwz", 15, D | B | RC), ("fmr", 72, D | B | RC), ("fneg", 40, D | B | RC),
    ("fabs", 264, D | B | RC), ("fnabs", 136, D | B | RC), ("mffs", 583, D | RC), ("mcrfs", 64, CRFD | CRFS),
    ("mtfsb0", 70, D | RC), ("mtfsb1", 38, D | RC), ("mtfsfi", 134, CRFD | 0xF000 | RC),
    ("mtfsf", 711, 0x01FE0000 | B | RC))] + [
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
    if name in ("stwu", "stbu", "sthu", "stwux", "stbux", "sthux", "lfsu", "lfdu", "stfsu", "stfdu",
                "lfsux", "lfdux", "stfsux", "stfdux"):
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


def bits_of(sign, exp, frac):
    return sign << 63 | (exp & 0x7FF) << 52 | frac & ((1 << 52) - 1)


def random_fp(rnd, single):
    """a double, as bits, from the cases that matter"""
    s = rnd.getrandbits(1)
    frac = rnd.getrandbits(52)
    k = rnd.random()
    if k < 0.30:
        v = bits_of(s, 1023 + rnd.randrange(-40, 41), frac)
    elif k < 0.40:
        v = rnd.getrandbits(64)
    elif k < 0.50:
        v = struct.unpack(">Q", struct.pack(">d", rnd.randrange(-64, 65) / rnd.choice((1, 2, 4, 3))))[0]
    elif k < 0.56:
        v = s << 63
    elif k < 0.60:
        v = bits_of(s, 0x7FF, 0)
    elif k < 0.64:
        v = bits_of(s, 0x7FF, frac | 1 << 51)
    elif k < 0.67:
        v = bits_of(s, 0x7FF, (frac & ~(1 << 51)) or 1)
    elif k < 0.74:
        v = bits_of(s, 0, frac)
    elif k < 0.80:
        v = bits_of(s, rnd.choice((rnd.randrange(1990, 2047), rnd.randrange(1, 60))), frac)
    elif k < 0.90:
        v = bits_of(s, 1023 + rnd.choice((rnd.randrange(100, 130), -rnd.randrange(110, 155))), frac)
    else:
        v = bits_of(s, 1023 + rnd.randrange(-3, 4), frac & ~((1 << 40) - 1))     # few significant bits
    if single and rnd.random() < 0.8:
        v = to_single(v)
    return v


def to_single(v):
    """the nearest value with a single-precision mantissa and range (not for NaNs)"""
    if (v >> 52 & 0x7FF) == 0x7FF:
        return v & ~((1 << 29) - 1) if v & ((1 << 52) - 1) else v
    try:
        f = struct.unpack(">f", struct.pack(">f", struct.unpack(">d", struct.pack(">Q", v))[0]))[0]
    except OverflowError:
        return bits_of(v >> 63, 0x7FF, 0)
    return struct.unpack(">Q", struct.pack(">d", f))[0]


FMA = re.compile(r"fn?m(add|sub)s?$")
ARITH = re.compile(r"f(n?m(add|sub)|add|sub|mul|div|res|rsqrte|rsp)s?$")


def is_inf(v):
    return v & ~(1 << 63) == 0x7FF << 52


def inf_times_zero(a, c):
    """infinity times zero, or times a NaN"""
    zero_or_nan = lambda v: v & ~(1 << 63) == 0 or (v >> 52 & 0x7FF == 0x7FF and v & ((1 << 52) - 1))
    return (is_inf(a) and zero_or_nan(c)) or (zero_or_nan(a) and is_inf(c))


def single_denormal(v):
    e = v >> 52 & 0x7FF
    return 0 < e < 1023 - 126 or (e == 0 and v & ((1 << 52) - 1))


def random_fpscr(rnd):
    f = rnd.randrange(4)                                   # RN
    if rnd.random() < 0.25:
        f |= rnd.getrandbits(5) << 3                       # VE OE UE ZE XE
    if rnd.random() < 0.25:
        f |= rnd.getrandbits(32) & 0x9FFFFF00               # sticky bits (FEX, VX computed)
    return f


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

    def run(self, w, g, cr, xer, lr, ctr, fpr, fpscr, diff=False):
        u = self.u
        u.mem_write(CODE, struct.pack(">I", w))
        u.ctl_remove_cache(CODE, CODE + 4)
        for k in range(32):
            u.reg_write(UC_PPC_REG_0 + k, g[k])
        self.aux(0x7C0103A6, 0, xer)            # mtxer r0
        u.reg_write(UC_PPC_REG_0, g[0])
        u.reg_write(UC_PPC_REG_CR, cr)
        for k in range(32):
            u.reg_write(UC_PPC_REG_FPR0 + k, fpr[k])
        u.reg_write(UC_PPC_REG_FPSCR, fpscr)
        fpscr_in = u.reg_read(UC_PPC_REG_FPSCR)          # FEX and VX as QEMU computes them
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
        fout = [u.reg_read(UC_PPC_REG_FPR0 + k) for k in range(32)] + [u.reg_read(UC_PPC_REG_FPSCR)]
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
            return ST_EXCEPTION, self.intr, out, fout, fpscr_in, writes
        if err is not None and not (self.steps == 1 and "FETCH_UNMAPPED" in str(err)):
            return ST_SKIP, 0, out, fout, fpscr_in, writes
        return ST_OK, 0, out, fout, fpscr_in, writes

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
        self.run(31 << 26 | x(150, 1), [0x10000] * 32, 0, 0, 0, 0, [0] * 32, 0)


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
            single = name.endswith("s") and name not in ("fabs", "fnabs", "fres")
            fpr = [random_fp(rnd, single or name == "fres") for _ in range(32)]
            fpscr = random_fpscr(rnd)
            status, intr, out, fout, fpscr_in, writes = o.run(
                w, g, cr, xer, lr, ctr, fpr, fpscr, diff=name in ("stmw", "stswi", "stswx", "dcbz"))
            if status != ST_SKIP and undefined(name, w, g, xer):
                status = ST_UNDEFINED
            flags, ignore = 0, FPSCR_FR
            if name in ("fctiw", "fctiwz"):
                flags |= FLAG_FPR_LOW
                ignore |= FPSCR_FPRF
                if fout[32] & FPSCR_VXCVI:
                    status = ST_UNDEFINED if status == ST_OK else status
            if status == ST_OK and name.startswith("f") and name not in ("fmr", "fneg", "fabs", "fnabs", "fsel") \
                    and ((fpscr_in & FPSCR_VE and fout[32] & FPSCR_VX) or (fpscr_in & FPSCR_ZE and fout[32] & FPSCR_ZX)):
                status = ST_UNDEFINED
            if fpscr_in & FPSCR_EXC and not fpscr_in & FPSCR_FX:
                ignore |= FPSCR_FX
            rd, rb = w >> 21 & 31, w >> 11 & 31
            if name in ("fcmpu", "fcmpo"):
                ignore |= FPSCR_FI | FPSCR_C
            if name in ("fctiw", "fctiwz", "mtfsb0", "mtfsb1", "mtfsf", "mtfsfi"):
                ignore |= FPSCR_FI
            if name == "mtfsb1" and rd == 29:
                status = ST_UNDEFINED if status == ST_OK else status
            if (w >> 26 == 59 or name == "frsp") and single_denormal(fout[rd]):
                ignore |= FPSCR_FPRF
            if name in ("fres", "frsqrte") and fpr[rb] & ~(1 << 63) == 0:
                status = ST_UNDEFINED if status == ST_OK else status
            if w >> 26 == 59 and (single_denormal(fout[rd]) or fout[rd] & ~(1 << 63) == 897 << 52):
                status = ST_UNDEFINED if status == ST_OK else status
            if fpscr_in & FPSCR_UE and ARITH.match(name) and (fout[rd] >> 52 & 0x7FF) == 0 and fout[rd] << 1:
                status = ST_UNDEFINED if status == ST_OK else status
            if FMA.match(name) and is_inf(fpr[w >> 11 & 31]) and inf_times_zero(fpr[w >> 16 & 31], fpr[w >> 6 & 31]):
                status = ST_UNDEFINED if status == ST_OK else status
            if name.startswith("fnm") and fpscr_in & 3 >= 2:
                status = ST_UNDEFINED if status == ST_OK else status
            if status == ST_EXCEPTION and intr == 6 and FP_OP.match(name):
                status = ST_UNDEFINED
            if name == "lwarx":
                o.clear_reservation()
            counts[status] += 1
            recs.append(struct.pack("<BBHIII", status, intr, len(writes), w, flags, ignore) +
                        struct.pack("<36I", *g, cr, xer, lr, ctr) + struct.pack("<I32Q", fpscr_in, *fpr) +
                        struct.pack("<37I", *out) + struct.pack("<I32Q", fout[32], *fout[:32]) +
                        b"".join(struct.pack("<IB", a, b) for a, b in writes))
    with open(out_path, "wb") as f:
        f.write(MAGIC + struct.pack("<II", VERSION, len(recs)))
        f.writelines(recs)
    print("%s: %d records (%d ok, %d exceptions, %d skipped, %d undefined)" %
          (out_path, len(recs), *counts))


if __name__ == "__main__":
    main()
