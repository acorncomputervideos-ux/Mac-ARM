/*
 * The 68k to AArch64 translator (src/m68k/jit.h, docs/M68K.md).
 *
 * Original code. The AArch64 encodings are from the Arm Architecture
 * Reference Manual for A-profile; the 68k semantics are the interpreter's
 * (src/m68k/m68k.c), which the host test compares it with.
 *
 * A translated block is a function
 *     int block(struct m68k_cpu *cpu, uint8_t *mem, uint32_t mem_size, uint8_t *map)
 * that keeps the data and address registers in *cpu and the condition
 * codes in host registers while it runs, and returns 0 having run to a
 * branch (cpu->pc says where next), 1 with cpu->pc at an instruction for
 * the interpreter, or 2 if its generation is old (it ran nothing). The
 * word before a block's first instruction is the generation it was last
 * checked in.
 *
 * Registers in a block: x0 cpu, x1 mem, x2 mem_size, x3 the code map;
 * w4-w8 the condition codes X, N, Z, V, C (0 or 1); w9-w17 scratch. In an
 * instruction: w9 and w10 the addresses of its operands, w11 and w12
 * their values, w13 the result, w14 and w15 address registers it updates,
 * w16 and w17 for checks and index registers.
 *
 * An instruction is translated so that nothing is changed until nothing
 * can go wrong: its addresses are worked out and checked first (inside
 * guest memory; for a write, not where translated code is), then it
 * reads, computes and writes, and last its address registers are updated.
 * So a check that fails can give the instruction to the interpreter.
 */
#include "m68k/jit.h"

#include <stdbool.h>
#include <stddef.h>

#define OFF_D     offsetof(struct m68k_cpu, d)
#define OFF_A     offsetof(struct m68k_cpu, a)
#define OFF_PC    offsetof(struct m68k_cpu, pc)
#define OFF_X     offsetof(struct m68k_cpu, x)
#define OFF_N     offsetof(struct m68k_cpu, n)
#define OFF_Z     offsetof(struct m68k_cpu, z)
#define OFF_V     offsetof(struct m68k_cpu, v)
#define OFF_C     offsetof(struct m68k_cpu, c)
#define OFF_EPOCH offsetof(struct m68k_cpu, jit_epoch)
#define OFF_LIMIT offsetof(struct m68k_cpu, jit_limit)
#define OFF_LINK  offsetof(struct m68k_cpu, jit_link)
#define OFF_INS   offsetof(struct m68k_cpu, instructions)

_Static_assert(OFF_D == 0 && OFF_A == 32 && OFF_PC == 64, "registers first");
_Static_assert(OFF_C < 4096 && OFF_EPOCH % 4 == 0 && OFF_EPOCH < 16380, "fields reachable");
_Static_assert(OFF_INS % 8 == 0 && OFF_LIMIT % 8 == 0 && OFF_LINK % 8 == 0 && OFF_INS < 32760, "64-bit fields");

#define MAX_BLOCK   40                  /* 68k instructions in a block */
#define BLOCK_WORDS 12288               /* the most AArch64 words one may take */
#define MAX_FIX     400

enum { B = 1, W = 2, L = 4 };

/* ---- AArch64 encodings ---- */

enum { EQ = 0, NE = 1, HS = 2, LO = 3, MI = 4, PL = 5, VS = 6, VC = 7, HI = 8, LS = 9 };
enum { ZR = 31 };

#define RRR(base, d, n, m) ((uint32_t)(base) | (uint32_t)(m) << 16 | (uint32_t)(n) << 5 | (uint32_t)(d))
#define RR(base, d, n)     ((uint32_t)(base) | (uint32_t)(n) << 5 | (uint32_t)(d))

#define ADDW(d, n, m)   RRR(0x0B000000, d, n, m)
#define SUBW(d, n, m)   RRR(0x4B000000, d, n, m)
#define ADDSW(d, n, m)  RRR(0x2B000000, d, n, m)
#define SUBSW(d, n, m)  RRR(0x6B000000, d, n, m)
#define ANDW(d, n, m)   RRR(0x0A000000, d, n, m)
#define ANDSW(d, n, m)  RRR(0x6A000000, d, n, m)
#define BICW(d, n, m)   RRR(0x0A200000, d, n, m)
#define ORRW(d, n, m)   RRR(0x2A000000, d, n, m)
#define EORW(d, n, m)   RRR(0x4A000000, d, n, m)
#define ORNW(d, n, m)   RRR(0x2A200000, d, n, m)
#define LSLVW(d, n, m)  RRR(0x1AC02000, d, n, m)
#define LSRVW(d, n, m)  RRR(0x1AC02400, d, n, m)
#define RORVW(d, n, m)  RRR(0x1AC02C00, d, n, m)
#define SDIVW(d, n, m)  RRR(0x1AC00C00, d, n, m)
#define UDIVW(d, n, m)  RRR(0x1AC00800, d, n, m)
#define MULW(d, n, m)   RRR(0x1B007C00, d, n, m)
#define MSUBW(d, n, m, a) (RRR(0x1B008000, d, n, m) | (uint32_t)(a) << 10)
#define CMPW(n, m)      SUBSW(ZR, n, m)
#define CMPX(n, m)      RRR(0xEB00001F, 0, n, m)
#define TSTW(n)         ANDSW(ZR, n, n)
#define MOVW(d, m)      ORRW(d, ZR, m)
#define NEGW(d, m)      SUBW(d, ZR, m)
#define ADDW_LSL(d, n, m, sh) (ADDW(d, n, m) | (uint32_t)(sh) << 10)
#define ORRW_LSL(d, n, m, sh) (ORRW(d, n, m) | (uint32_t)(sh) << 10)

/* guest memory at x1 + w(m); the code map at x3 + w(m) */
#define LDRW_R(t, m)    RRR(0xB8604800, t, 1, m)
#define STRW_R(t, m)    RRR(0xB8204800, t, 1, m)
#define LDRH_R(t, m)    RRR(0x78604800, t, 1, m)
#define STRH_R(t, m)    RRR(0x78204800, t, 1, m)
#define LDRB_R(t, m)    RRR(0x38604800, t, 1, m)
#define STRB_R(t, m)    RRR(0x38204800, t, 1, m)
#define LDRB_MAP(t, m)  RRR(0x38604800, t, 3, m)

/* fields of *cpu */
#define LDRW_C(t, off)  (0xB9400000u | (uint32_t)((off) / 4) << 10 | (uint32_t)(t))
#define STRW_C(t, off)  (0xB9000000u | (uint32_t)((off) / 4) << 10 | (uint32_t)(t))
#define LDRB_C(t, off)  (0x39400000u | (uint32_t)(off) << 10 | (uint32_t)(t))
#define STRB_C(t, off)  (0x39000000u | (uint32_t)(off) << 10 | (uint32_t)(t))
#define LDRX_C(t, off)  (0xF9400000u | (uint32_t)((off) / 8) << 10 | (uint32_t)(t))
#define STRX_C(t, off)  (0xF9000000u | (uint32_t)((off) / 8) << 10 | (uint32_t)(t))
#define LDRW_LIT(t, words) (0x18000000u | ((uint32_t)(words) & 0x7FFFF) << 5 | (uint32_t)(t))

#define REVW(d, n)      RR(0x5AC00800, d, n)
#define REV16W(d, n)    RR(0x5AC00400, d, n)
#define SXTBW(d, n)     RR(0x13001C00, d, n)
#define SXTHW(d, n)     RR(0x13003C00, d, n)
#define LSLWI(d, n, s)  (RR(0x53000000, d, n) | (uint32_t)((32 - (s)) & 31) << 16 | (uint32_t)(31 - (s)) << 10)
#define LSRWI(d, n, s)  (RR(0x53000000, d, n) | (uint32_t)(s) << 16 | 31u << 10)
#define ASRWI(d, n, s)  (RR(0x13000000, d, n) | (uint32_t)(s) << 16 | 31u << 10)
#define UBFXW(d, n, lsb, w) (RR(0x53000000, d, n) | (uint32_t)(lsb) << 16 | (uint32_t)((lsb) + (w) - 1) << 10)
#define BFIW(d, n, lsb, w)  (RR(0x33000000, d, n) | (uint32_t)((32 - (lsb)) & 31) << 16 | (uint32_t)((w) - 1) << 10)
#define EXTRW(d, n, m, lsb) (RRR(0x13800000, d, n, m) | (uint32_t)(lsb) << 10)
#define ADDWI(d, n, i)  (RR(0x11000000, d, n) | (uint32_t)(i) << 10)
#define SUBWI(d, n, i)  (RR(0x51000000, d, n) | (uint32_t)(i) << 10)
#define ADDXI(d, n, i)  (RR(0x91000000, d, n) | (uint32_t)(i) << 10)
#define CMPWI(n, i)     (RR(0x7100001F, 0, n) | (uint32_t)(i) << 10)
#define CSET(d, cond)   (0x1A9F07E0u | (uint32_t)((cond) ^ 1) << 12 | (uint32_t)(d))
#define MOVZW(d, i)     (0x52800000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVZW16(d, i)   (0x52A00000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVKW16(d, i)   (0x72A00000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVNW(d, i)     (0x12800000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define BCOND(cond)     (0x54000000u | (uint32_t)(cond))
#define CBZW(t)         (0x34000000u | (uint32_t)(t))
#define CBNZW(t)        (0x35000000u | (uint32_t)(t))
#define RET             0xD65F03C0u
#define NOP             0xD503201Fu
#define B_TO(from, to)  (0x14000000u | ((uint32_t)((to) - (from)) & 0x3FFFFFFu))
#define ADR_BACK4(d)    (0x10000000u | (((uint32_t)-4 >> 2) & 0x7FFFF) << 5 | (uint32_t)(d))
#define ADR(d, bytes)   (0x10000000u | ((uint32_t)(bytes) & 3) << 29 | (((uint32_t)(bytes) >> 2) & 0x7FFFF) << 5 | (uint32_t)(d))

/* ---- the emitter ---- */

struct ctx {
    struct m68k_jit *jit;
    uint32_t *p, *end;
    bool full, bad;
    const uint8_t *mem;
    uint32_t mem_size;
    uint32_t pc;                    /* the instruction being translated */
    uint32_t fpc;                   /* where its next extension word is */
    int n;                          /* instructions before it in the block */
    int areg[8];                    /* the host register holding An's new value, or -1 */
    int ntmp;                       /* w14, w15 used for address registers */
    struct { uint32_t *at; uint32_t pc; int n, status; } fix[MAX_FIX];
    int nfix;
};

static void e(struct ctx *c, uint32_t w)
{
    if (c->p < c->end)
        *c->p++ = w;
    else
        c->full = true;
}

static void mov32(struct ctx *c, int d, uint32_t v)
{
    if (!(v & 0xFFFF0000u))
        e(c, MOVZW(d, v));
    else if (!(v & 0xFFFF))
        e(c, MOVZW16(d, v >> 16));
    else if ((v & 0xFFFF0000u) == 0xFFFF0000u)
        e(c, MOVNW(d, ~v & 0xFFFF));
    else {
        e(c, MOVZW(d, v & 0xFFFF));
        e(c, MOVKW16(d, v >> 16));
    }
}

/* d = n + v (w17 if v needs a register) */
static void add_imm(struct ctx *c, int d, int n, uint32_t v)
{
    if (v == 0) {
        if (d != n)
            e(c, MOVW(d, n));
    } else if (v < 4096)
        e(c, ADDWI(d, n, v));
    else if (-v < 4096)
        e(c, SUBWI(d, n, -v));
    else {
        mov32(c, 17, v);
        e(c, ADDW(d, n, 17));
    }
}

/* the instruction stream, at translation time */
static uint16_t fw(struct ctx *c)
{
    if (c->fpc > c->mem_size - 2 || c->mem_size < 2) {
        c->bad = true;
        return 0;
    }
    uint16_t v = (uint16_t)(c->mem[c->fpc] << 8 | c->mem[c->fpc + 1]);
    c->fpc += 2;
    return v;
}
static uint32_t fl(struct ctx *c)
{
    uint32_t hi = fw(c);
    return hi << 16 | fw(c);
}

static void get_d(struct ctx *c, int reg, int r) { e(c, LDRW_C(reg, OFF_D + 4 * r)); }
static void put_d(struct ctx *c, int reg, int r) { e(c, STRW_C(reg, OFF_D + 4 * r)); }
static void get_a(struct ctx *c, int reg, int r)
{
    if (c->areg[r] >= 0) {
        if (c->areg[r] != reg)
            e(c, MOVW(reg, c->areg[r]));
    } else
        e(c, LDRW_C(reg, OFF_A + 4 * r));
}
static void put_a(struct ctx *c, int reg, int r)        /* an address register set outright */
{
    e(c, STRW_C(reg, OFF_A + 4 * r));
    c->areg[r] = -1;
}

/* Dn's low byte, word or all of it from reg */
static void put_d_sized(struct ctx *c, int reg, int r, int sz)
{
    if (sz == L) {
        put_d(c, reg, r);
        return;
    }
    get_d(c, 16, r);
    e(c, BFIW(16, reg, 0, 8 * sz));
    put_d(c, 16, r);
}

/* ---- leaving the block ---- */

static void side_exit(struct ctx *c, uint32_t insn, uint32_t pc, int n, int status)
{
    if (c->nfix >= MAX_FIX) {
        c->full = true;
        return;
    }
    c->fix[c->nfix].at = c->p;
    c->fix[c->nfix].pc = pc;
    c->fix[c->nfix].n = n;
    c->fix[c->nfix].status = status;
    c->nfix++;
    e(c, insn);
}

/* to the interpreter, for the instruction being translated */
static void fault_if(struct ctx *c, uint32_t insn) { side_exit(c, insn, c->pc, c->n, 1); }

static void save_flags(struct ctx *c)
{
    e(c, STRB_C(4, OFF_X));
    e(c, STRB_C(5, OFF_N));
    e(c, STRB_C(6, OFF_Z));
    e(c, STRB_C(7, OFF_V));
    e(c, STRB_C(8, OFF_C));
}

static void count(struct ctx *c, int n)
{
    e(c, LDRX_C(10, OFF_INS));
    if (n)
        e(c, ADDXI(10, 10, n));
    e(c, STRX_C(10, OFF_INS));
}

/* store pc (in w9), count n, return status */
static void exit_w9(struct ctx *c, int n, int status)
{
    e(c, STRW_C(9, OFF_PC));
    save_flags(c);
    if (n)
        count(c, n);
    e(c, MOVZW(0, status));
    e(c, RET);
}

/* to a known pc, carrying on: while under cpu->jit_limit, through a slot
 * that m68k_jit_run turns into a branch straight to the next block */
static void exit_to(struct ctx *c, uint32_t pc, int n, int status)
{
    mov32(c, 9, pc);
    if (status) {
        exit_w9(c, n, status);
        return;
    }
    e(c, STRW_C(9, OFF_PC));
    save_flags(c);
    count(c, n);
    e(c, LDRX_C(11, OFF_LIMIT));
    e(c, CMPX(10, 11));
    e(c, BCOND(HS) | 2u << 5);                  /* over the slot */
    e(c, NOP);                                  /* the slot */
    e(c, ADR_BACK4(12));
    e(c, STRX_C(12, OFF_LINK));
    e(c, MOVZW(0, 0));
    e(c, RET);
}

/* ---- condition codes ---- */

static void nz_flags(struct ctx *c)             /* from the host flags of a result at the top of a word */
{
    e(c, CSET(5, MI));
    e(c, CSET(6, EQ));
}
static void clear_vc(struct ctx *c)
{
    e(c, MOVZW(7, 0));
    e(c, MOVZW(8, 0));
}
/* N and Z of reg's low sz bytes, V = C = 0 (as logic_flags) */
static void logic_flags(struct ctx *c, int reg, int sz)
{
    if (sz == L)
        e(c, TSTW(reg));
    else {
        e(c, LSLWI(16, reg, 32 - 8 * sz));
        e(c, TSTW(16));
    }
    nz_flags(c);
    clear_vc(c);
}

/* d op s at size sz into r, with the flags of ADD or SUB (CMP: no X, no result) */
enum { F_ADD, F_SUB, F_CMP };
static void arith(struct ctx *c, int kind, int r, int d, int s, int sz)
{
    int sh = 32 - 8 * sz;
    int td = d, ts = s;
    if (sz != L) {
        if (d != ZR) {
            e(c, LSLWI(16, d, sh));
            td = 16;
        }
        e(c, LSLWI(17, s, sh));
        ts = 17;
    }
    e(c, kind == F_ADD ? ADDSW(r, td, ts) : SUBSW(r, td, ts));
    nz_flags(c);
    e(c, CSET(7, VS));
    e(c, CSET(8, kind == F_ADD ? HS : LO));
    if (kind != F_CMP)
        e(c, MOVW(4, 8));
    if (sz != L)
        e(c, LSRWI(r, r, sh));
}

/* condition cc into w16: returns true if it holds when w16 is nonzero,
 * false if when zero; -1 / -2 for always / never */
static int cond(struct ctx *c, int cc)
{
    switch (cc) {
    case 0: return -1;
    case 1: return -2;
    case 2: e(c, ORRW(16, 8, 6)); return 0;                     /* HI */
    case 3: e(c, ORRW(16, 8, 6)); return 1;                     /* LS */
    case 4: e(c, MOVW(16, 8)); return 0;                        /* CC */
    case 5: e(c, MOVW(16, 8)); return 1;                        /* CS */
    case 6: e(c, MOVW(16, 6)); return 0;                        /* NE */
    case 7: e(c, MOVW(16, 6)); return 1;                        /* EQ */
    case 8: e(c, MOVW(16, 7)); return 0;                        /* VC */
    case 9: e(c, MOVW(16, 7)); return 1;                        /* VS */
    case 10: e(c, MOVW(16, 5)); return 0;                       /* PL */
    case 11: e(c, MOVW(16, 5)); return 1;                       /* MI */
    case 12: e(c, EORW(16, 5, 7)); return 0;                    /* GE */
    case 13: e(c, EORW(16, 5, 7)); return 1;                    /* LT */
    case 14: e(c, EORW(16, 5, 7)); e(c, ORRW(16, 16, 6)); return 0;   /* GT */
    default: e(c, EORW(16, 5, 7)); e(c, ORRW(16, 16, 6)); return 1;   /* LE */
    }
}

/* w16 = 1 if cc holds, else 0 */
static void cond_bool(struct ctx *c, int cc)
{
    int k = cond(c, cc);
    if (k < 0)
        e(c, MOVZW(16, k == -1 ? 1 : 0));
    else {
        e(c, CMPWI(16, 0));
        e(c, CSET(16, k ? NE : EQ));
    }
}

/* ---- memory ---- */

/* the access of n bytes at w(a) must be inside guest memory, and a write
 * not where translated code is; otherwise the interpreter does it */
static void check(struct ctx *c, int a, int n, bool write)
{
    e(c, ADDXI(16, a, n));
    e(c, CMPX(16, 2));
    fault_if(c, BCOND(HI));
    if (write) {
        e(c, LSRWI(16, a, 4));
        e(c, LDRB_MAP(16, 16));
        fault_if(c, CBNZW(16));
    }
}

static void load(struct ctx *c, int t, int a, int sz)
{
    if (sz == B)
        e(c, LDRB_R(t, a));
    else if (sz == W) {
        e(c, LDRH_R(t, a));
        e(c, REV16W(t, t));
    } else {
        e(c, LDRW_R(t, a));
        e(c, REVW(t, t));
    }
}

static void store(struct ctx *c, int v, int a, int sz)
{
    if (sz == B)
        e(c, STRB_R(v, a));
    else if (sz == W) {
        e(c, REV16W(16, v));
        e(c, STRH_R(16, a));
    } else {
        e(c, REVW(16, v));
        e(c, STRW_R(16, a));
    }
}

/* ---- effective addresses ---- */

enum { O_D, O_A, O_MEM, O_IMM };
struct op {
    int kind, reg;
    int addr;                       /* O_MEM: the host register with the address */
    uint32_t imm;                   /* O_IMM; also an address known when translating (abs, PC-relative) */
    bool known;
};

/* mode classes, as the interpreter's */
enum {
    M_DN = 1 << 0, M_AN = 1 << 1, M_AI = 1 << 2, M_PI = 1 << 3, M_PD = 1 << 4, M_DI = 1 << 5, M_IX = 1 << 6,
    M_AW = 1 << 7, M_AL = 1 << 8, M_PCD = 1 << 9, M_PCX = 1 << 10, M_IM = 1 << 11,
    M_ALL = 0xfff,
    M_DATA = M_ALL & ~M_AN,
    M_CTRL = M_AI | M_DI | M_IX | M_AW | M_AL | M_PCD | M_PCX,
    M_ALT = M_DN | M_AN | M_AI | M_PI | M_PD | M_DI | M_IX | M_AW | M_AL,
    M_DALT = M_ALT & ~M_AN,
    M_MALT = M_ALT & ~(M_DN | M_AN),
};

static int mode_bit(int mode, int reg) { return mode < 7 ? 1 << mode : reg <= 4 ? 1 << (7 + reg) : 0; }

static int new_tmp(struct ctx *c)
{
    if (c->ntmp >= 2) {
        c->bad = true;
        return 14;
    }
    return 14 + c->ntmp++;
}

/* t = base + d8 + scaled index, from a brief extension word (the 68020's
 * full format goes to the interpreter) */
static void indexed(struct ctx *c, int t, uint16_t ext)
{
    if (ext & 0x100) {
        c->bad = true;
        return;
    }
    int r = (ext >> 12) & 7;
    if (ext & 0x8000)
        get_a(c, 17, r);
    else
        get_d(c, 17, r);
    if (!(ext & 0x800))
        e(c, SXTHW(17, 17));
    e(c, ADDW_LSL(t, t, 17, (ext >> 9) & 3));
    add_imm(c, t, t, (uint32_t)(int32_t)(int8_t)ext);
}

/* Decode an operand of size sz; for memory, its address goes in host
 * register `a` and is checked (for writing too if `write`). Address
 * register updates ((An)+, -(An)) are held in w14/w15 until commit. */
static void decode(struct ctx *c, int mode, int reg, int sz, unsigned allowed, int a, bool write, struct op *o)
{
    o->known = false;
    if (!(mode_bit(mode, reg) & allowed)) {
        c->bad = true;
        return;
    }
    o->reg = reg;
    o->addr = a;
    int step = reg == 7 && sz == B ? 2 : sz;
    switch (mode) {
    case 0: o->kind = O_D; return;
    case 1: o->kind = O_A; return;
    case 2:
        get_a(c, a, reg);
        break;
    case 3: {
        get_a(c, a, reg);
        int t = new_tmp(c);
        e(c, ADDWI(t, a, step));
        c->areg[reg] = t;
        break;
    }
    case 4:
        get_a(c, a, reg);
        e(c, SUBWI(a, a, step));
        {
            int t = new_tmp(c);
            e(c, MOVW(t, a));
            c->areg[reg] = t;
        }
        break;
    case 5: {
        uint32_t d = (uint32_t)(int32_t)(int16_t)fw(c);
        get_a(c, a, reg);
        add_imm(c, a, a, d);
        break;
    }
    case 6: {
        uint16_t ext = fw(c);
        get_a(c, a, reg);
        indexed(c, a, ext);
        break;
    }
    default:
        switch (reg) {
        case 0: o->imm = (uint32_t)(int32_t)(int16_t)fw(c); o->known = true; break;
        case 1: o->imm = fl(c); o->known = true; break;
        case 2: {
            uint32_t base = c->fpc;
            o->imm = base + (uint32_t)(int32_t)(int16_t)fw(c);
            o->known = true;
            break;
        }
        case 3: {
            uint32_t base = c->fpc;
            uint16_t ext = fw(c);
            mov32(c, a, base);
            indexed(c, a, ext);
            break;
        }
        case 4:
            o->kind = O_IMM;
            o->imm = sz == B ? fw(c) & 0xff : sz == W ? fw(c) : fl(c);
            return;
        default:
            c->bad = true;
            return;
        }
        if (o->known)
            mov32(c, a, o->imm);
        break;
    }
    o->kind = O_MEM;
    check(c, a, sz, write);
}

/* the operand's value (low sz bytes meaningful) into host register t */
static void read_op(struct ctx *c, const struct op *o, int sz, int t)
{
    switch (o->kind) {
    case O_D: get_d(c, t, o->reg); break;
    case O_A: get_a(c, t, o->reg); break;
    case O_MEM: load(c, t, o->addr, sz); break;
    default: mov32(c, t, o->imm); break;
    }
}

static void write_op(struct ctx *c, const struct op *o, int sz, int v)
{
    switch (o->kind) {
    case O_D: put_d_sized(c, v, o->reg, sz); break;
    case O_A: put_a(c, v, o->reg); break;
    case O_MEM: store(c, v, o->addr, sz); break;
    default: break;
    }
}

/* the instruction's address register updates */
static void commit(struct ctx *c)
{
    for (int r = 0; r < 8; r++)
        if (c->areg[r] >= 0) {
            e(c, STRW_C(c->areg[r], OFF_A + 4 * r));
            c->areg[r] = -1;
        }
}

/* push the 32-bit w(v) on A7 (checked before anything is changed: call
 * push_check first, which leaves the new A7 in w14) */
static void push_check(struct ctx *c)
{
    get_a(c, 14, 7);
    e(c, SUBWI(14, 14, 4));
    check(c, 14, 4, true);
}
static void push_do(struct ctx *c, int v)
{
    store(c, v, 14, L);
    e(c, STRW_C(14, OFF_A + 28));
    c->areg[7] = -1;
}

/* ---- translation: T_NO not translated, T_OK, T_END the block ends ---- */

enum { T_NO, T_OK, T_END };

static int size_of(int bits) { return bits == 0 ? B : bits == 1 ? W : bits == 2 ? L : 0; }

/* MOVE, MOVEA */
static int t_move(struct ctx *c, uint16_t op)
{
    int sz = (op >> 12) == 1 ? B : (op >> 12) == 3 ? W : L;
    int smode = (op >> 3) & 7, sreg = op & 7, dmode = (op >> 6) & 7, dreg = (op >> 9) & 7;
    struct op s, d;
    decode(c, smode, sreg, sz, sz == B ? M_DATA : M_ALL, 9, false, &s);
    if (dmode == 1) {
        if (sz == B || c->bad)
            return T_NO;
        read_op(c, &s, sz, 11);
        if (sz == W)
            e(c, SXTHW(11, 11));
        commit(c);
        put_a(c, 11, dreg);
        return T_OK;
    }
    bool reg_src = s.kind == O_D || s.kind == O_A;
    if (reg_src)                    /* before -(An) of the destination changes An (MOVE An,-(An)) */
        read_op(c, &s, sz, 11);
    decode(c, dmode, dreg, sz, M_DALT, 10, true, &d);
    if (c->bad)
        return T_NO;
    if (!reg_src)
        read_op(c, &s, sz, 11);
    write_op(c, &d, sz, 11);
    logic_flags(c, 11, sz);
    commit(c);
    return T_OK;
}

/* ADD/SUB/CMP/AND/OR/EOR of a source into a destination; kind:
 * 0 ADD 1 SUB 2 CMP 3 AND 4 OR 5 EOR */
static void alu(struct ctx *c, int kind, int r, int dv, int sv, int sz)
{
    switch (kind) {
    case 0: arith(c, F_ADD, r, dv, sv, sz); break;
    case 1: arith(c, F_SUB, r, dv, sv, sz); break;
    case 2: arith(c, F_CMP, ZR, dv, sv, sz); break;
    case 3: e(c, ANDW(r, dv, sv)); logic_flags(c, r, sz); break;
    case 4: e(c, ORRW(r, dv, sv)); logic_flags(c, r, sz); break;
    default: e(c, EORW(r, dv, sv)); logic_flags(c, r, sz); break;
    }
}

/* <ea> op Dn -> Dn, or Dn op <ea> -> <ea> */
static int t_alu_ea(struct ctx *c, int kind, uint16_t op, bool to_ea)
{
    int mode = (op >> 3) & 7, reg = op & 7, rn = (op >> 9) & 7;
    int sz = size_of((op >> 6) & 3);
    if (!sz)
        return T_NO;
    struct op o;
    if (!to_ea) {
        unsigned ok = kind >= 3 || sz == B ? M_DATA : M_ALL;
        decode(c, mode, reg, sz, ok, 9, false, &o);
        if (c->bad)
            return T_NO;
        read_op(c, &o, sz, 11);
        get_d(c, 12, rn);
        alu(c, kind, 13, 12, 11, sz);
        if (kind != 2)
            put_d_sized(c, 13, rn, sz);
        commit(c);
        return T_OK;
    }
    decode(c, mode, reg, sz, kind == 5 ? M_DALT : M_ALT & ~(M_DN | M_AN), 9, true, &o);
    if (c->bad)
        return T_NO;
    read_op(c, &o, sz, 12);
    get_d(c, 11, rn);
    alu(c, kind, 13, 12, 11, sz);
    write_op(c, &o, sz, 13);
    commit(c);
    return T_OK;
}

/* ADDA, SUBA, CMPA */
static int t_alu_a(struct ctx *c, int kind, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7, rn = (op >> 9) & 7;
    int sz = op & 0x100 ? L : W;
    struct op o;
    decode(c, mode, reg, sz, M_ALL, 9, false, &o);
    if (c->bad)
        return T_NO;
    read_op(c, &o, sz, 11);
    if (sz == W)
        e(c, SXTHW(11, 11));
    get_a(c, 12, rn);
    if (kind == 2) {
        arith(c, F_CMP, ZR, 12, 11, L);
        commit(c);
        return T_OK;
    }
    e(c, kind == 0 ? ADDW(13, 12, 11) : SUBW(13, 12, 11));
    commit(c);
    put_a(c, 13, rn);
    return T_OK;
}

/* the immediate forms: ORI ANDI SUBI ADDI EORI CMPI */
static int t_imm(struct ctx *c, uint16_t op)
{
    static const signed char kinds[8] = { 4, 3, 1, 0, -1, 5, 2, -1 };
    int kind = kinds[(op >> 9) & 7];
    int sz = size_of((op >> 6) & 3);
    int mode = (op >> 3) & 7, reg = op & 7;
    if (kind < 0 || !sz || (mode == 7 && reg == 4))
        return T_NO;
    uint32_t imm = sz == B ? fw(c) & 0xff : sz == W ? fw(c) : fl(c);
    struct op o;
    unsigned ok = kind == 2 ? M_DATA & ~M_IM : M_DALT;
    decode(c, mode, reg, sz, ok, 9, kind != 2, &o);
    if (c->bad)
        return T_NO;
    read_op(c, &o, sz, 12);
    mov32(c, 11, imm);
    alu(c, kind, 13, 12, 11, sz);
    if (kind != 2)
        write_op(c, &o, sz, 13);
    commit(c);
    return T_OK;
}


/* the address of a control mode into host register t: *known says it is
 * fixed (*val); false if the mode is not a control mode */
static bool ctrl(struct ctx *c, int mode, int reg, unsigned allowed, int t, bool *known, uint32_t *val)
{
    *known = false;
    if (!(mode_bit(mode, reg) & allowed & M_CTRL))
        return false;
    switch (mode) {
    case 2:
        get_a(c, t, reg);
        break;
    case 5: {
        uint32_t d = (uint32_t)(int32_t)(int16_t)fw(c);
        get_a(c, t, reg);
        add_imm(c, t, t, d);
        break;
    }
    case 6: {
        uint16_t ext = fw(c);
        get_a(c, t, reg);
        indexed(c, t, ext);
        break;
    }
    default:
        if (reg == 0) {
            *val = (uint32_t)(int32_t)(int16_t)fw(c);
            *known = true;
        } else if (reg == 1) {
            *val = fl(c);
            *known = true;
        } else if (reg == 2) {
            uint32_t base = c->fpc;
            *val = base + (uint32_t)(int32_t)(int16_t)fw(c);
            *known = true;
        } else {
            uint32_t base = c->fpc;
            uint16_t ext = fw(c);
            mov32(c, t, base);
            indexed(c, t, ext);
        }
        if (*known)
            mov32(c, t, *val);
        break;
    }
    return !c->bad;
}

/* forward branches inside a block: emitted with no offset, landed later */
static uint32_t *fwd(struct ctx *c, uint32_t insn)
{
    uint32_t *at = c->p;
    e(c, insn);
    return at;
}
static void land(struct ctx *c, uint32_t *at)
{
    if (!c->full && at < c->end)
        *at |= ((uint32_t)(c->p - at) & 0x7FFFF) << 5;
}

/* BTST BCHG BCLR BSET, with the bit number in Dn (dyn) or the next word */
static int t_bit(struct ctx *c, uint16_t op, bool dyn)
{
    int kind = (op >> 6) & 3, mode = (op >> 3) & 7, reg = op & 7;
    uint32_t bitimm = 0;
    if (!dyn)
        bitimm = fw(c) & 0xff;
    if (mode == 1 || c->bad)
        return T_NO;
    if (mode == 0) {                                /* the bit mod 32 */
        if (dyn)
            get_d(c, 12, (op >> 9) & 7);
        else
            mov32(c, 12, bitimm & 31);
        get_d(c, 11, reg);
        e(c, LSRVW(16, 11, 12));                    /* LSRV takes the count mod 32 */
        e(c, MOVZW(17, 1));
        e(c, BICW(6, 17, 16));                      /* z = !bit */
        if (kind) {
            e(c, LSLVW(17, 17, 12));
            e(c, kind == 1 ? EORW(11, 11, 17) : kind == 2 ? BICW(11, 11, 17) : ORRW(11, 11, 17));
            put_d(c, 11, reg);
        }
        return T_OK;
    }
    struct op o;
    unsigned ok = kind == 0 ? (dyn ? M_DATA : M_DATA & ~M_IM) : M_DALT;
    decode(c, mode, reg, B, ok, 9, kind != 0, &o);
    if (c->bad)
        return T_NO;
    if (dyn)
        get_d(c, 12, (op >> 9) & 7);
    else
        mov32(c, 12, bitimm);
    read_op(c, &o, B, 11);
    e(c, UBFXW(12, 12, 0, 3));                      /* the bit mod 8 */
    e(c, LSRVW(16, 11, 12));
    e(c, MOVZW(17, 1));
    e(c, BICW(6, 17, 16));                          /* z = !bit */
    if (kind) {
        e(c, LSLVW(17, 17, 12));
        e(c, kind == 1 ? EORW(11, 11, 17) : kind == 2 ? BICW(11, 11, 17) : ORRW(11, 11, 17));
        write_op(c, &o, B, 11);
    }
    commit(c);
    return T_OK;
}

static int t_line0(struct ctx *c, uint16_t op)
{
    if (op & 0x100)
        return ((op >> 3) & 7) == 1 ? T_NO : t_bit(c, op, true);     /* MOVEP: the interpreter */
    if (((op >> 9) & 7) == 4)
        return t_bit(c, op, false);
    return t_imm(c, op);
}

/* the range [w9, w9 + bytes) inside guest memory (w17 = its end) */
static void check_range(struct ctx *c, uint32_t bytes)
{
    mov32(c, 17, bytes);
    e(c, ADDW(17, 9, 17));
    e(c, CMPW(17, 9));
    fault_if(c, BCOND(LO));                         /* wraps around */
    e(c, CMPX(17, 2));
    fault_if(c, BCOND(HI));
}

/* MOVEM */
static int t_movem(struct ctx *c, uint16_t op)
{
    bool to_regs = op & 0x400;
    int sz = op & 0x40 ? L : W;
    int mode = (op >> 3) & 7, reg = op & 7;
    uint16_t mask = fw(c);
    int n = __builtin_popcount(mask);
    bool known;
    uint32_t val;
    if (c->bad || !n)
        return T_NO;
    uint32_t bytes = (uint32_t)(n * sz);
    if (to_regs) {
        if (mode == 3) {
            if (mask >> (8 + reg) & 1)
                return T_NO;
            get_a(c, 9, reg);
        } else if (!ctrl(c, mode, reg, M_CTRL, 9, &known, &val))
            return T_NO;
        check_range(c, bytes);
        e(c, MOVW(10, 9));
        for (int i = 0; i < 16; i++) {
            if (!(mask & (1 << i)))
                continue;
            load(c, 11, 10, sz);
            if (sz == W)
                e(c, SXTHW(11, 11));
            if (i < 8)
                put_d(c, 11, i);
            else
                put_a(c, 11, i - 8);
            e(c, ADDWI(10, 10, sz));
        }
        if (mode == 3)
            put_a(c, 10, reg);
        return T_OK;
    }
    if (mode == 4) {
        if (mask >> (7 - reg) & 1)
            return T_NO;
        get_a(c, 9, reg);
        mov32(c, 17, bytes);
        e(c, SUBW(9, 9, 17));                       /* the lowest address */
    } else if (!ctrl(c, mode, reg, M_CTRL & ~(M_PCD | M_PCX), 9, &known, &val))
        return T_NO;
    /* inside memory, and no translated code anywhere in it */
    check_range(c, bytes);
    for (uint32_t k = 0; k < bytes; k += M68K_JIT_LINE / 2) {
        e(c, ADDWI(16, 9, k));
        e(c, LSRWI(16, 16, 4));
        e(c, LDRB_MAP(16, 16));
        fault_if(c, CBNZW(16));
    }
    e(c, SUBWI(16, 17, 1));
    e(c, LSRWI(16, 16, 4));
    e(c, LDRB_MAP(16, 16));
    fault_if(c, CBNZW(16));
    e(c, MOVW(10, 9));
    for (int i = 0; i < 16; i++) {
        /* D0 is lowest in memory either way; for -(An) the mask is reversed */
        int r = i;
        int bit = mode == 4 ? 15 - i : i;
        if (!(mask & (1 << bit)))
            continue;
        if (r < 8)
            get_d(c, 11, r);
        else
            get_a(c, 11, r - 8);
        store(c, 11, 10, sz);
        e(c, ADDWI(10, 10, sz));
    }
    if (mode == 4)
        put_a(c, 9, reg);
    return T_OK;
}

/* JMP, JSR */
static int t_jump(struct ctx *c, uint16_t op, bool call)
{
    bool known;
    uint32_t val;
    if (!ctrl(c, (op >> 3) & 7, op & 7, M_CTRL, 9, &known, &val))
        return T_NO;
    if (call) {
        push_check(c);
        mov32(c, 11, c->fpc);
        push_do(c, 11);
    }
    if (known)
        exit_to(c, val, c->n + 1, 0);
    else
        exit_w9(c, c->n + 1, 0);
    return T_END;
}

static int t_line4(struct ctx *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    bool known;
    uint32_t val;
    if (op == 0x4e71)                                       /* NOP */
        return T_OK;
    if (op == 0x4e75) {                                     /* RTS */
        get_a(c, 10, 7);
        check(c, 10, 4, false);
        load(c, 9, 10, L);
        e(c, ADDWI(10, 10, 4));
        put_a(c, 10, 7);
        exit_w9(c, c->n + 1, 0);
        return T_END;
    }
    if ((op & 0xfff0) == 0x4e70 || (op & 0xfff0) == 0x4e40 || (op & 0xfff0) == 0x4e60)
        return T_NO;                                        /* RTE, STOP, TRAP, MOVE USP ... */
    if ((op & 0xfff8) == 0x4e50) {                          /* LINK.W */
        uint32_t d = (uint32_t)(int32_t)(int16_t)fw(c);
        if (c->bad)
            return T_NO;
        push_check(c);
        if (reg == 7)
            e(c, MOVW(11, 14));
        else
            get_a(c, 11, reg);
        store(c, 11, 14, L);
        put_a(c, 14, reg);
        add_imm(c, 13, 14, d);
        put_a(c, 13, 7);
        return T_OK;
    }
    if ((op & 0xfff8) == 0x4e58) {                          /* UNLK */
        get_a(c, 10, reg);
        check(c, 10, 4, false);
        load(c, 11, 10, L);
        e(c, ADDWI(10, 10, 4));
        put_a(c, 10, 7);
        put_a(c, 11, reg);
        return T_OK;
    }
    if ((op & 0xffc0) == 0x4e80)
        return t_jump(c, op, true);
    if ((op & 0xffc0) == 0x4ec0)
        return t_jump(c, op, false);
    if ((op & 0xfff8) == 0x4840) {                          /* SWAP */
        get_d(c, 11, reg);
        e(c, EXTRW(11, 11, 11, 16));
        put_d(c, 11, reg);
        logic_flags(c, 11, L);
        return T_OK;
    }
    if ((op & 0xfff8) == 0x4848)                            /* BKPT */
        return T_NO;
    if ((op & 0xffc0) == 0x4840) {                          /* PEA */
        if (!ctrl(c, mode, reg, M_CTRL, 11, &known, &val))
            return T_NO;
        push_check(c);
        push_do(c, 11);
        return T_OK;
    }
    if ((op & 0xffb8) == 0x4880) {                          /* EXT.W, EXT.L */
        get_d(c, 11, reg);
        if (op & 0x40) {
            e(c, SXTHW(11, 11));
            put_d(c, 11, reg);
            logic_flags(c, 11, L);
        } else {
            e(c, SXTBW(11, 11));
            put_d_sized(c, 11, reg, W);
            logic_flags(c, 11, W);
        }
        return T_OK;
    }
    if ((op & 0xfff8) == 0x49c0) {                          /* EXTB.L */
        get_d(c, 11, reg);
        e(c, SXTBW(11, 11));
        put_d(c, 11, reg);
        logic_flags(c, 11, L);
        return T_OK;
    }
    if ((op & 0xfb80) == 0x4880)
        return t_movem(c, op);
    if ((op & 0xf1c0) == 0x41c0) {                          /* LEA */
        if (!ctrl(c, mode, reg, M_CTRL, 11, &known, &val))
            return T_NO;
        put_a(c, 11, (op >> 9) & 7);
        return T_OK;
    }
    if ((op & 0xf100) == 0x4100)                            /* CHK */
        return T_NO;
    int sz = size_of((op >> 6) & 3);
    if (!sz)
        return T_NO;
    struct op o;
    switch (op & 0xff00) {
    case 0x4200:                                            /* CLR */
        decode(c, mode, reg, sz, M_DALT, 9, true, &o);
        if (c->bad)
            return T_NO;
        e(c, MOVZW(11, 0));
        write_op(c, &o, sz, 11);
        e(c, MOVZW(5, 0));
        e(c, MOVZW(6, 1));
        clear_vc(c);
        commit(c);
        return T_OK;
    case 0x4400:                                            /* NEG */
        decode(c, mode, reg, sz, M_DALT, 9, true, &o);
        if (c->bad)
            return T_NO;
        read_op(c, &o, sz, 12);
        arith(c, F_SUB, 13, ZR, 12, sz);
        write_op(c, &o, sz, 13);
        commit(c);
        return T_OK;
    case 0x4600:                                            /* NOT */
        decode(c, mode, reg, sz, M_DALT, 9, true, &o);
        if (c->bad)
            return T_NO;
        read_op(c, &o, sz, 12);
        e(c, ORNW(13, ZR, 12));
        write_op(c, &o, sz, 13);
        logic_flags(c, 13, sz);
        commit(c);
        return T_OK;
    case 0x4a00:                                            /* TST */
        decode(c, mode, reg, sz, sz == B ? M_DATA : M_ALL, 9, false, &o);
        if (c->bad)
            return T_NO;
        read_op(c, &o, sz, 11);
        logic_flags(c, 11, sz);
        commit(c);
        return T_OK;
    default:
        return T_NO;
    }
}

/* ADDQ, SUBQ, Scc, DBcc */
static int t_line5(struct ctx *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    struct op o;
    if (((op >> 6) & 3) == 3) {
        int cc = (op >> 8) & 15;
        if (mode == 1) {                                    /* DBcc */
            uint32_t base = c->fpc;
            uint32_t target = base + (uint32_t)(int32_t)(int16_t)fw(c);
            if (c->bad)
                return T_NO;
            if (cc == 0)
                return T_OK;
            uint32_t *holds = 0;
            if (cc != 1) {
                int k = cond(c, cc);
                holds = fwd(c, k ? CBNZW(16) : CBZW(16));
            }
            get_d(c, 11, reg);
            e(c, SUBWI(12, 11, 1));
            e(c, BFIW(11, 12, 0, 16));
            put_d(c, 11, reg);
            e(c, UBFXW(12, 12, 0, 16));
            mov32(c, 17, 0xffff);
            e(c, CMPW(12, 17));
            uint32_t *expired = fwd(c, BCOND(EQ));
            exit_to(c, target, c->n + 1, 0);
            if (holds)
                land(c, holds);
            land(c, expired);
            return T_OK;
        }
        if (mode == 7 && reg >= 2)                          /* TRAPcc */
            return T_NO;
        decode(c, mode, reg, B, M_DALT, 9, true, &o);       /* Scc */
        if (c->bad)
            return T_NO;
        cond_bool(c, cc);
        e(c, NEGW(11, 16));
        write_op(c, &o, B, 11);
        commit(c);
        return T_OK;
    }
    int sz = size_of((op >> 6) & 3);
    uint32_t q = (op >> 9) & 7;
    if (!q)
        q = 8;
    bool sub = op & 0x100;
    if (mode == 1) {                                        /* to An: all of it, no flags */
        if (sz == B)
            return T_NO;
        get_a(c, 11, reg);
        e(c, sub ? SUBWI(11, 11, q) : ADDWI(11, 11, q));
        put_a(c, 11, reg);
        return T_OK;
    }
    decode(c, mode, reg, sz, M_DALT, 9, true, &o);
    if (c->bad)
        return T_NO;
    read_op(c, &o, sz, 12);
    e(c, MOVZW(11, q));
    arith(c, sub ? F_SUB : F_ADD, 13, 12, 11, sz);
    write_op(c, &o, sz, 13);
    commit(c);
    return T_OK;
}

/* Bcc, BRA, BSR */
static int t_line6(struct ctx *c, uint16_t op)
{
    int cc = (op >> 8) & 15;
    uint32_t base = c->fpc;
    uint32_t disp = (uint32_t)(int32_t)(int8_t)(op & 0xff);
    if ((op & 0xff) == 0)
        disp = (uint32_t)(int32_t)(int16_t)fw(c);
    else if ((op & 0xff) == 0xff)
        disp = fl(c);
    if (c->bad)
        return T_NO;
    uint32_t target = base + disp;
    if (cc == 0) {
        exit_to(c, target, c->n + 1, 0);
        return T_END;
    }
    if (cc == 1) {
        push_check(c);
        mov32(c, 11, c->fpc);
        push_do(c, 11);
        exit_to(c, target, c->n + 1, 0);
        return T_END;
    }
    int k = cond(c, cc);
    uint32_t *not_taken = fwd(c, k ? CBZW(16) : CBNZW(16));
    exit_to(c, target, c->n + 1, 0);
    land(c, not_taken);
    return T_OK;
}

/* lines 8 (OR, DIVU/DIVS) and C (AND, MULU/MULS, EXG) */
static int t_line8c(struct ctx *c, uint16_t op)
{
    bool is_and = (op >> 12) == 0xc;
    int mode = (op >> 3) & 7, reg = op & 7, dn = (op >> 9) & 7, opm = (op >> 6) & 7;
    struct op o;
    if (opm == 3 || opm == 7) {
        bool sgn = opm == 7;
        decode(c, mode, reg, W, M_DATA, 9, false, &o);
        if (c->bad)
            return T_NO;
        read_op(c, &o, W, 11);
        e(c, sgn ? SXTHW(11, 11) : UBFXW(11, 11, 0, 16));
        get_d(c, 12, dn);
        if (is_and) {                                       /* MULU.W, MULS.W */
            e(c, sgn ? SXTHW(12, 12) : UBFXW(12, 12, 0, 16));
            e(c, MULW(13, 12, 11));
            put_d(c, 13, dn);
            logic_flags(c, 13, L);
            commit(c);
            return T_OK;
        }
        /* DIVU.W, DIVS.W: division by zero and overflow to the interpreter */
        fault_if(c, CBZW(11));
        e(c, sgn ? SDIVW(13, 12, 11) : UDIVW(13, 12, 11));
        if (sgn) {
            e(c, SXTHW(16, 13));
            e(c, CMPW(16, 13));
            fault_if(c, BCOND(NE));
        } else {
            e(c, LSRWI(16, 13, 16));
            fault_if(c, CBNZW(16));
        }
        e(c, MSUBW(10, 13, 11, 12));                        /* the remainder */
        e(c, UBFXW(17, 13, 0, 16));
        e(c, ORRW_LSL(17, 17, 10, 16));
        put_d(c, 17, dn);
        logic_flags(c, 13, W);
        commit(c);
        return T_OK;
    }
    if (opm == 4 && mode <= 1)                              /* ABCD, SBCD */
        return T_NO;
    if (is_and && ((opm == 5 && mode <= 1) || (opm == 6 && mode == 1))) {   /* EXG */
        if (opm == 5 && mode == 0) {
            get_d(c, 11, dn);
            get_d(c, 12, reg);
            put_d(c, 12, dn);
            put_d(c, 11, reg);
        } else if (opm == 5) {
            get_a(c, 11, dn);
            get_a(c, 12, reg);
            put_a(c, 12, dn);
            put_a(c, 11, reg);
        } else {
            get_d(c, 11, dn);
            get_a(c, 12, reg);
            put_d(c, 12, dn);
            put_a(c, 11, reg);
        }
        return T_OK;
    }
    if (!is_and && (opm == 5 || opm == 6) && mode <= 1)     /* PACK, UNPK */
        return T_NO;
    return t_alu_ea(c, is_and ? 3 : 4, op, opm & 4);
}

/* lines 9 (SUB) and D (ADD) */
static int t_line9d(struct ctx *c, uint16_t op)
{
    int kind = (op >> 12) == 0xd ? 0 : 1, mode = (op >> 3) & 7, opm = (op >> 6) & 7;
    if (opm == 3 || opm == 7)
        return t_alu_a(c, kind, op);
    if ((opm & 4) && mode <= 1)                             /* ADDX, SUBX */
        return T_NO;
    return t_alu_ea(c, kind, op, opm & 4);
}

/* line B: CMP, CMPA, EOR (CMPM to the interpreter) */
static int t_lineb(struct ctx *c, uint16_t op)
{
    int mode = (op >> 3) & 7, opm = (op >> 6) & 7;
    if (opm == 3 || opm == 7)
        return t_alu_a(c, 2, op);
    if (!(opm & 4))
        return t_alu_ea(c, 2, op, false);
    if (mode == 1)
        return T_NO;
    return t_alu_ea(c, 5, op, true);
}

/* line E: AS, LS and RO of a data register by a constant (ROX, counts in
 * a register and memory shifts to the interpreter) */
static int t_linee(struct ctx *c, uint16_t op)
{
    int sz = size_of((op >> 6) & 3);
    int type = (op >> 3) & 3, reg = op & 7;
    if (!sz || (op & 0x20) || type == 2)
        return T_NO;
    int k = (op >> 9) & 7;
    if (!k)
        k = 8;
    int s = 8 * sz;
    bool left = op & 0x100;
    get_d(c, 11, reg);
    if (type == 3) {                                        /* ROL, ROR: X unchanged */
        e(c, UBFXW(12, 11, 0, s));
        if (left) {
            e(c, LSLWI(13, 12, k));
            e(c, LSRWI(17, 12, s - k));
        } else {
            e(c, LSRWI(13, 12, k));
            e(c, LSLWI(17, 12, s - k));
        }
        e(c, ORRW(13, 13, 17));
        e(c, UBFXW(13, 13, 0, s));
        e(c, UBFXW(8, 13, left ? 0 : s - 1, 1));
    } else if (left) {                                      /* ASL, LSL */
        e(c, LSLWI(12, 11, 32 - s));                        /* at the top of the word */
        if (type == 0) {                                    /* V: the top k + 1 bits not all the same */
            e(c, ASRWI(16, 12, 31 - k));
            e(c, ADDWI(16, 16, 1));
            e(c, CMPWI(16, 1));
            e(c, CSET(7, HI));
        } else
            e(c, MOVZW(7, 0));
        e(c, UBFXW(8, 12, 32 - k, 1));
        e(c, LSLWI(13, 12, k));
        e(c, LSRWI(13, 13, 32 - s));
        e(c, MOVW(4, 8));
    } else {                                                /* ASR, LSR */
        if (type == 0) {
            e(c, LSLWI(12, 11, 32 - s));
            e(c, ASRWI(12, 12, 32 - s));
        } else
            e(c, UBFXW(12, 11, 0, s));
        e(c, UBFXW(8, 12, k - 1, 1));
        e(c, type == 0 ? ASRWI(13, 12, k) : LSRWI(13, 12, k));
        if (s != 32)
            e(c, UBFXW(13, 13, 0, s));
        e(c, MOVZW(7, 0));
        e(c, MOVW(4, 8));
    }
    if (type == 3)
        e(c, MOVZW(7, 0));
    e(c, LSLWI(16, 13, 32 - s));
    e(c, TSTW(16));
    nz_flags(c);
    put_d_sized(c, 13, reg, sz);
    return T_OK;
}

static int translate(struct ctx *c, uint16_t op)
{
    switch (op >> 12) {
    case 0x0: return t_line0(c, op);
    case 0x1: case 0x2: case 0x3: return t_move(c, op);
    case 0x4: return t_line4(c, op);
    case 0x5: return t_line5(c, op);
    case 0x6: return t_line6(c, op);
    case 0x7:                                               /* MOVEQ */
        if (op & 0x100)
            return T_NO;
        mov32(c, 11, (uint32_t)(int32_t)(int8_t)(op & 0xff));
        put_d(c, 11, (op >> 9) & 7);
        logic_flags(c, 11, L);
        return T_OK;
    case 0x8: case 0xc: return t_line8c(c, op);
    case 0x9: case 0xd: return t_line9d(c, op);
    case 0xb: return t_lineb(c, op);
    case 0xe: return t_linee(c, op);
    default: return T_NO;                                   /* A-line traps, F-line (the FPU) */
    }
}

/* ---- blocks ---- */

static void sync_code(uint32_t *start, uint32_t *end)
{
#if defined(__aarch64__)
    uint64_t ctr;
    __asm__ volatile("mrs %0, ctr_el0" : "=r"(ctr));
    uintptr_t dline = (uintptr_t)4 << ((ctr >> 16) & 15), iline = (uintptr_t)4 << (ctr & 15);
    for (uintptr_t a = (uintptr_t)start & ~(dline - 1); a < (uintptr_t)end; a += dline)
        __asm__ volatile("dc cvau, %0" : : "r"(a) : "memory");
    __asm__ volatile("dsb ish" : : : "memory");
    for (uintptr_t a = (uintptr_t)start & ~(iline - 1); a < (uintptr_t)end; a += iline)
        __asm__ volatile("ic ivau, %0" : : "r"(a) : "memory");
    __asm__ volatile("dsb ish\n\tisb" : : : "memory");
#else
    (void)start;
    (void)end;
#endif
}

static uint32_t hash(uint32_t pc) { return (pc >> 1) & (M68K_JIT_ENTRIES - 1); }

static bool is_stop(const struct m68k_jit *jit, uint32_t pc)
{
    for (int i = 0; i < jit->nstops; i++)
        if (jit->stops[i] == pc)
            return true;
    return false;
}

void m68k_jit_flush(struct m68k_jit *jit)
{
    __builtin_memset(jit->table, 0, sizeof jit->table);
    __builtin_memset(jit->map, 0, M68K_JIT_MAP_BYTES(jit->mem_size));
    jit->used = 0;
    jit->src_used = 0;
    if (++jit->epoch == 0)
        jit->epoch = 1;
    jit->flushes++;
}

void m68k_jit_init(struct m68k_jit *jit, uint8_t *mem, uint32_t mem_size, void *code, size_t code_bytes,
                   uint8_t *map, uint8_t *src, size_t src_bytes)
{
    __builtin_memset(jit, 0, sizeof *jit);
    jit->code = code;
    jit->code_words = (uint32_t)(code_bytes / 4);
    jit->src = src;
    jit->src_bytes = (uint32_t)src_bytes;
    jit->map = map;
    jit->mem = mem;
    jit->mem_size = mem_size;
    m68k_jit_flush(jit);
    jit->flushes = 0;
}

void m68k_jit_changed(struct m68k_jit *jit)
{
    if (++jit->epoch == 0)
        m68k_jit_flush(jit);
}

void m68k_jit_written(struct m68k_jit *jit, uint32_t addr, uint32_t n)
{
    if (!jit || !n || addr >= jit->mem_size)
        return;
    uint32_t last = addr + n - 1 < addr || addr + n - 1 >= jit->mem_size ? jit->mem_size - 1 : addr + n - 1;
    for (uint32_t l = addr / M68K_JIT_LINE; l <= last / M68K_JIT_LINE; l++)
        if (jit->map[l]) {
            m68k_jit_changed(jit);
            return;
        }
}

static struct ctx cx;                   /* big (the fix list); translation is never re-entered */

#define RESERVE 2500                    /* words kept for the last instruction and the stubs */

/* Translate the block at pc; NULL if it would not fit (the interpreter
 * runs it then). May flush everything first. */
static uint32_t *compile(struct m68k_jit *jit, uint32_t pc)
{
    if (jit->used + BLOCK_WORDS + 1 > jit->code_words || jit->src_used + MAX_BLOCK * 22 + 2 > jit->src_bytes)
        m68k_jit_flush(jit);
    if (BLOCK_WORDS + 1 > jit->code_words)
        return 0;
    struct ctx *c = &cx;
    uint32_t *lit = jit->code + jit->used;
    uint32_t *start = lit + 1;
    c->jit = jit;
    c->p = start;
    c->end = start + BLOCK_WORDS;
    c->full = c->bad = false;
    c->mem = jit->mem;
    c->mem_size = jit->mem_size;
    c->nfix = 0;
    c->n = 0;
    for (int r = 0; r < 8; r++)
        c->areg[r] = -1;
    *lit = jit->epoch;

    /* the generation check; an old block says so and runs nothing */
    e(c, LDRW_C(9, OFF_EPOCH));
    e(c, LDRW_LIT(10, -2));
    e(c, CMPW(9, 10));
    uint32_t *current = fwd(c, BCOND(EQ));
    mov32(c, 9, pc);
    e(c, STRW_C(9, OFF_PC));
    e(c, ADR(10, (int32_t)(start - c->p) * 4));
    e(c, STRX_C(10, OFF_LINK));
    e(c, MOVZW(0, 2));
    e(c, RET);
    land(c, current);
    e(c, MOVW(2, 2));                   /* mem_size, a 32-bit argument */
    e(c, LDRB_C(4, OFF_X));
    e(c, LDRB_C(5, OFF_N));
    e(c, LDRB_C(6, OFF_Z));
    e(c, LDRB_C(7, OFF_V));
    e(c, LDRB_C(8, OFF_C));

    uint32_t at = pc, end = pc;
    for (;;) {
        c->pc = at;
        c->fpc = at;
        if (c->n && (c->n >= MAX_BLOCK || is_stop(jit, at) || c->p > start + BLOCK_WORDS - RESERVE)) {
            exit_to(c, at, c->n, 0);
            break;
        }
        uint32_t *p0 = c->p;
        int nfix0 = c->nfix;
        c->ntmp = 0;
        uint16_t op = fw(c);
        int r = c->bad ? T_NO : translate(c, op);
        if (r == T_NO || c->bad) {
            c->p = p0;
            c->nfix = nfix0;
            c->bad = false;
            for (int i = 0; i < 8; i++)
                c->areg[i] = -1;
            mov32(c, 9, at);
            exit_w9(c, c->n, 1);
            if (at <= jit->mem_size - 2 && jit->mem_size >= 2)
                end = at + 2;           /* the instruction is part of what the block depends on */
            break;
        }
        c->n++;
        at = end = c->fpc;
        if (r == T_END)
            break;
    }

    /* the stubs that leave for the interpreter */
    uint32_t *stub = 0;
    uint32_t spc = 0;
    int sn = -1, sst = -1;
    for (int i = 0; i < c->nfix; i++) {
        if (!stub || c->fix[i].pc != spc || c->fix[i].n != sn || c->fix[i].status != sst) {
            stub = c->p;
            spc = c->fix[i].pc;
            sn = c->fix[i].n;
            sst = c->fix[i].status;
            mov32(c, 9, spc);
            exit_w9(c, sn, sst);
        }
        if (!c->full)
            *c->fix[i].at |= ((uint32_t)(stub - c->fix[i].at) & 0x7FFFF) << 5;
    }
    if (c->full)
        return 0;

    uint32_t len = end - pc;
    if (len) {
        __builtin_memcpy(jit->src + jit->src_used, jit->mem + pc, len);
        uint32_t first = pc / M68K_JIT_LINE, last = (end - 1) / M68K_JIT_LINE;
        if (first)
            first--;                    /* a write that starts before the block can reach into it */
        for (uint32_t l = first; l <= last; l++)
            jit->map[l] = 1;
    }
    sync_code(lit, c->p);
    jit->used += (uint32_t)(c->p - lit);
    uint32_t h = hash(pc);
    jit->table[h].pc = pc;
    jit->table[h].off = (uint32_t)(start - jit->code) + 1;
    jit->table[h].src = jit->src_used;
    jit->table[h].len = len;
    jit->src_used += (len + 3) & ~3u;
    jit->blocks++;
    return start;
}

static uint32_t *lookup(struct m68k_jit *jit, uint32_t pc)
{
    uint32_t h = hash(pc);
    return jit->table[h].off && jit->table[h].pc == pc ? jit->code + jit->table[h].off - 1 : 0;
}

/* A block's generation was old: if its code is as it was, it is current
 * again, else translated afresh. `old` is the code that said so (it may
 * be a translation that has since been replaced, reached by a link): it
 * is sent on to the current one. Returns false if everything was flushed. */
static bool revalidate(struct m68k_jit *jit, uint32_t pc, uint32_t *old)
{
    uint64_t flushes = jit->flushes;
    uint32_t h = hash(pc);
    uint32_t *code = lookup(jit, pc);
    if (code) {
        jit->checks++;
        if (__builtin_memcmp(jit->mem + pc, jit->src + jit->table[h].src, jit->table[h].len) == 0)
            code[-1] = jit->epoch;
        else {
            jit->changed++;
            code = 0;
        }
    }
    if (!code)
        code = compile(jit, pc);
    if (jit->flushes != flushes)
        return false;
    if (old && code && old != code && old >= jit->code && old < jit->code + jit->used) {
        *old = B_TO(old, code);
        sync_code(old, old + 1);
    }
    return true;
}

typedef int (*block_fn)(struct m68k_cpu *cpu, uint8_t *mem, uint32_t mem_size, uint8_t *map);

/* one instruction in the interpreter; true if the run must stop */
static bool step(struct m68k_jit *jit, struct m68k_cpu *cpu)
{
    jit->fallbacks++;
    if (cpu->pc < jit->mem_size)
        jit->fallback_lines[jit->mem[cpu->pc] >> 4]++;
    int v = m68k_step(cpu);
    if (v) {
        m68k_jit_changed(jit);          /* a trap: the Toolbox may have written anything */
        if (cpu->test_mode)
            return true;
    }
    return false;
}

uint64_t m68k_jit_run(struct m68k_jit *jit, struct m68k_cpu *cpu, uint64_t n, uint32_t stop_pc)
{
    uint64_t start = cpu->instructions;
    if (stop_pc && !is_stop(jit, stop_pc)) {
        if (jit->nstops < (int)(sizeof jit->stops / sizeof jit->stops[0]))
            jit->stops[jit->nstops++] = stop_pc;
        m68k_jit_flush(jit);
    }
    cpu->jit_limit = start + n;
    uintptr_t link = 0;
    while (cpu->instructions - start < n && !cpu->halted) {
        uint32_t pc = cpu->pc;
        if (stop_pc && pc == stop_pc)
            break;
        if (cpu->stopped || cpu->irq_level || (cpu->sr & (M68K_SR_T0 | M68K_SR_T1)) || cpu->model != M68K_68020 ||
            (pc & 1) || pc >= jit->mem_size || is_stop(jit, pc)) {
            link = 0;
            if (cpu->stopped && !cpu->irq_level)
                break;
            if (step(jit, cpu))
                break;
            continue;
        }
        uint32_t *code = lookup(jit, pc);
        if (!code) {
            uint64_t flushes = jit->flushes;
            code = compile(jit, pc);
            if (jit->flushes != flushes)
                link = 0;
        }
        if (!code) {
            link = 0;
            if (step(jit, cpu))
                break;
            continue;
        }
        if (link) {
            uint32_t *slot = (uint32_t *)link;
            *slot = B_TO(slot, code);
            sync_code(slot, slot + 1);
            jit->links++;
            link = 0;
        }
        cpu->jit_epoch = jit->epoch;
        cpu->jit_link = 0;
        int st = ((block_fn)(void *)code)(cpu, jit->mem, jit->mem_size, jit->map);
        if (st == 0) {
            link = cpu->jit_link;
            continue;
        }
        if (st == 2) {
            revalidate(jit, cpu->pc, (uint32_t *)cpu->jit_link);
            continue;
        }
        if (step(jit, cpu))
            break;
    }
    return cpu->instructions - start;
}
