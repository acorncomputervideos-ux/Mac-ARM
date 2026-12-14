/*
 * The PowerPC to AArch64 translator (src/ppc/jit.h, docs/PPC.md).
 *
 * Original code. The AArch64 encodings are from the Arm Architecture
 * Reference Manual for A-profile; the PowerPC semantics are the
 * interpreter's (src/ppc/ppc.c), which the host test compares it with.
 *
 * A translated block is a function
 *     int block(struct ppc_cpu *cpu, uint8_t *mem, uint32_t mem_size)
 * that keeps the PowerPC registers in *cpu, works in x0-x17 (which the
 * AAPCS64 lets it clobber; x18 is left alone), and returns 0 having run
 * to a branch (cpu->pc says where next), or 1 with cpu->pc at an
 * instruction for the interpreter. Either way cpu->instructions counts
 * what it ran.
 *
 * Registers in a block: x0 cpu, x1 mem, w2 mem_size, w15/w16/w17 the
 * highest addresses a halfword, word or doubleword may start at, plus
 * one; w3-w14 scratch.
 */
#include "ppc/jit.h"

#include <stdbool.h>
#include <stddef.h>

#define OFF_GPR   offsetof(struct ppc_cpu, gpr)
#define OFF_CR    offsetof(struct ppc_cpu, cr)
#define OFF_XER   offsetof(struct ppc_cpu, xer)
#define OFF_LR    offsetof(struct ppc_cpu, lr)
#define OFF_CTR   offsetof(struct ppc_cpu, ctr)
#define OFF_PC    offsetof(struct ppc_cpu, pc)
#define OFF_FPR   offsetof(struct ppc_cpu, fpr)
#define OFF_FPSCR offsetof(struct ppc_cpu, fpscr)
#define OFF_INS   offsetof(struct ppc_cpu, instructions)
#define OFF_LIMIT offsetof(struct ppc_cpu, jit_limit)
#define OFF_LINK  offsetof(struct ppc_cpu, jit_link)

_Static_assert(OFF_GPR == 0, "gpr first");
_Static_assert(OFF_FPR % 8 == 0 && OFF_INS % 8 == 0, "64-bit fields aligned");
_Static_assert(OFF_INS < 32760 && OFF_FPR + 256 < 32760, "fields within a scaled offset");
_Static_assert(OFF_LIMIT % 8 == 0 && OFF_LINK % 8 == 0 && OFF_LINK < 32760, "link fields aligned");

#define MAX_BLOCK   32                  /* PowerPC instructions in a block */
#define BLOCK_WORDS 8192                /* the most AArch64 words one may take */
#define MAX_FIX     160

/* ---- AArch64 encodings ---- */

enum { EQ = 0, NE = 1, HS = 2, LO = 3, HI = 8, LS = 9, GE = 10, LT = 11, GT = 12, LE = 13 };
enum { ZR = 31 };

#define RRR(base, d, n, m) ((uint32_t)(base) | (uint32_t)(m) << 16 | (uint32_t)(n) << 5 | (uint32_t)(d))
#define RR(base, d, n)     ((uint32_t)(base) | (uint32_t)(n) << 5 | (uint32_t)(d))

#define ADDW(d, n, m)   RRR(0x0B000000, d, n, m)
#define SUBW(d, n, m)   RRR(0x4B000000, d, n, m)
#define ADDSW(d, n, m)  RRR(0x2B000000, d, n, m)
#define SUBSW(d, n, m)  RRR(0x6B000000, d, n, m)
#define ADCSW(d, n, m)  RRR(0x3A000000, d, n, m)
#define SBCSW(d, n, m)  RRR(0x7A000000, d, n, m)
#define ANDW(d, n, m)   RRR(0x0A000000, d, n, m)
#define BICW(d, n, m)   RRR(0x0A200000, d, n, m)
#define ORRW(d, n, m)   RRR(0x2A000000, d, n, m)
#define ORNW(d, n, m)   RRR(0x2A200000, d, n, m)
#define EORW(d, n, m)   RRR(0x4A000000, d, n, m)
#define EONW(d, n, m)   RRR(0x4A200000, d, n, m)
#define LSLVX(d, n, m)  RRR(0x9AC02000, d, n, m)
#define LSRVX(d, n, m)  RRR(0x9AC02400, d, n, m)
#define ASRVX(d, n, m)  RRR(0x9AC02800, d, n, m)
#define RORVW(d, n, m)  RRR(0x1AC02C00, d, n, m)
#define SDIVW(d, n, m)  RRR(0x1AC00C00, d, n, m)
#define UDIVW(d, n, m)  RRR(0x1AC00800, d, n, m)
#define MULW(d, n, m)   RRR(0x1B007C00, d, n, m)
#define SMULL(d, n, m)  RRR(0x9B207C00, d, n, m)
#define UMULL(d, n, m)  RRR(0x9BA07C00, d, n, m)
#define CMPX(n, m)      RRR(0xEB00001F, 0, n, m)
#define CMPW(n, m)      SUBSW(ZR, n, m)
#define MOVW(d, m)      ORRW(d, ZR, m)
#define ORRW_LSL(d, n, m, sh) (ORRW(d, n, m) | (uint32_t)(sh) << 10)

/* loads and stores at x1 + w(m), zero-extended */
#define LDRW_R(t, m)    RRR(0xB8604800, t, 1, m)
#define STRW_R(t, m)    RRR(0xB8204800, t, 1, m)
#define LDRH_R(t, m)    RRR(0x78604800, t, 1, m)
#define STRH_R(t, m)    RRR(0x78204800, t, 1, m)
#define LDRB_R(t, m)    RRR(0x38604800, t, 1, m)
#define STRB_R(t, m)    RRR(0x38204800, t, 1, m)
#define LDRX_R(t, m)    RRR(0xF8604800, t, 1, m)
#define STRX_R(t, m)    RRR(0xF8204800, t, 1, m)

/* loads and stores of *cpu fields */
#define LDRW_C(t, off)  (0xB9400000u | (uint32_t)((off) / 4) << 10 | 0u << 5 | (uint32_t)(t))
#define STRW_C(t, off)  (0xB9000000u | (uint32_t)((off) / 4) << 10 | 0u << 5 | (uint32_t)(t))
#define LDRX_C(t, off)  (0xF9400000u | (uint32_t)((off) / 8) << 10 | 0u << 5 | (uint32_t)(t))
#define STRX_C(t, off)  (0xF9000000u | (uint32_t)((off) / 8) << 10 | 0u << 5 | (uint32_t)(t))

#define REVW(d, n)      RR(0x5AC00800, d, n)
#define REV16W(d, n)    RR(0x5AC00400, d, n)
#define REVX(d, n)      RR(0xDAC00C00, d, n)
#define CLZW(d, n)      RR(0x5AC01000, d, n)
#define SXTBW(d, n)     RR(0x13001C00, d, n)
#define SXTHW(d, n)     RR(0x13003C00, d, n)
#define SXTWX(d, n)     RR(0x93407C00, d, n)
#define LSRX32(d, n)    RR(0xD360FC00, d, n)
#define AND1W(d, n)     RR(0x12000000, d, n)
#define EOR1W(d, n)     RR(0x52000000, d, n)
#define AND63W(d, n)    RR(0x12001400, d, n)
#define ADDWI(d, n, i)  (RR(0x11000000, d, n) | (uint32_t)(i) << 10)
#define SUBWI(d, n, i)  (RR(0x51000000, d, n) | (uint32_t)(i) << 10)
#define ADDXI(d, n, i)  (RR(0x91000000, d, n) | (uint32_t)(i) << 10)
#define CMPWI(n, i)     (RR(0x7100001F, 0, n) | (uint32_t)(i) << 10)
#define CMNWI(n, i)     (RR(0x3100001F, 0, n) | (uint32_t)(i) << 10)
#define CCMPW(n, m, cond, nzcv) (0x7A400000u | (uint32_t)(m) << 16 | (uint32_t)(cond) << 12 | (uint32_t)(n) << 5 | (uint32_t)(nzcv))
#define EXTRW(d, n, m, lsb) (RRR(0x13800000, d, n, m) | (uint32_t)(lsb) << 10)
#define UBFXW(d, n, lsb, w) (RR(0x53000000, d, n) | (uint32_t)(lsb) << 16 | (uint32_t)((lsb) + (w) - 1) << 10)
#define BFIW(d, n, lsb, w)  (RR(0x33000000, d, n) | (uint32_t)((32 - (lsb)) & 31) << 16 | (uint32_t)((w) - 1) << 10)
#define CSET(d, cond)   (0x1A9F07E0u | (uint32_t)((cond) ^ 1) << 12 | (uint32_t)(d))
#define MOVZW(d, i)     (0x52800000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVZW16(d, i)   (0x52A00000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVKW16(d, i)   (0x72A00000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVNW(d, i)     (0x12800000u | (uint32_t)(i) << 5 | (uint32_t)(d))
#define BCOND(cond)     (0x54000000u | (uint32_t)(cond))
#define CBZW(t)         (0x34000000u | (uint32_t)(t))
#define RET             0xD65F03C0u
#define NOP             0xD503201Fu
#define MOVX(d, m)      (0xAA0003E0u | (uint32_t)(m) << 16 | (uint32_t)(d))
#define MOVZX(d, hw, i) (0xD2800000u | (uint32_t)(hw) << 21 | (uint32_t)(i) << 5 | (uint32_t)(d))
#define MOVKX(d, hw, i) (0xF2800000u | (uint32_t)(hw) << 21 | (uint32_t)(i) << 5 | (uint32_t)(d))
#define BLR_X16         0xD63F0200u
/* the frame around a call into C: x0-x3 and x30 */
#define SAVE1           0xA9BD07E0u     /* stp x0, x1, [sp, #-48]! */
#define SAVE2           0xA9010FE2u     /* stp x2, x3, [sp, #16] */
#define SAVE3           0xF90013FEu     /* str x30, [sp, #32] */
#define RESTORE3        0xF94013FEu     /* ldr x30, [sp, #32] */
#define RESTORE2        0xA9410FE2u     /* ldp x2, x3, [sp, #16] */
#define RESTORE1        0xA8C307E0u     /* ldp x0, x1, [sp], #48 */
#define B_TO(from, to)  (0x14000000u | ((uint32_t)((to) - (from)) & 0x3FFFFFFu))
#define ADR_BACK4(d)    (0x10000000u | (((uint32_t)-4 >> 2) & 0x7FFFF) << 5 | (uint32_t)(d))

/* ---- the emitter ---- */

struct ctx {
    uint32_t *p, *end;
    bool full;
    uint32_t pc;                    /* the instruction being translated */
    int n;                          /* instructions before it in the block */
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

/* d = n + v, using tmp if v does not fit an immediate */
static void add_imm(struct ctx *c, int d, int n, uint32_t v, int tmp)
{
    if (v == 0) {
        if (d != n)
            e(c, MOVW(d, n));
    } else if (v < 4096)
        e(c, ADDWI(d, n, v));
    else if (-v < 4096)
        e(c, SUBWI(d, n, -v));
    else {
        mov32(c, tmp, v);
        e(c, ADDW(d, n, tmp));
    }
}

static void get(struct ctx *c, int reg, int r) { e(c, LDRW_C(reg, OFF_GPR + 4 * r)); }
static void put(struct ctx *c, int reg, int r) { e(c, STRW_C(reg, OFF_GPR + 4 * r)); }
static void get0(struct ctx *c, int reg, int r)          /* rA, or 0 for r0 */
{
    if (r)
        get(c, reg, r);
    else
        e(c, MOVZW(reg, 0));
}

/* Calls into C. call_begin saves what a block keeps in caller-saved
 * registers (x0 cpu, x1 mem, w2 size, w3 an address, x30 the return);
 * the caller then sets the arguments, call_to calls, the caller takes the
 * result from x0, and call_end restores and recomputes w15-w17. */
static void call_begin(struct ctx *c)
{
    e(c, SAVE1);
    e(c, SAVE2);
    e(c, SAVE3);
}

static void call_to(struct ctx *c, const void *fn)
{
    uint64_t a = (uint64_t)(uintptr_t)fn;
    e(c, MOVZX(16, 0, a & 0xFFFF));
    for (int hw = 1; hw < 4; hw++)
        if ((a >> (16 * hw)) & 0xFFFF)
            e(c, MOVKX(16, hw, (a >> (16 * hw)) & 0xFFFF));
    e(c, BLR_X16);
}

static void call_end(struct ctx *c)
{
    e(c, RESTORE3);
    e(c, RESTORE2);
    e(c, RESTORE1);
    e(c, SUBWI(15, 2, 1));
    e(c, SUBWI(16, 2, 3));
    e(c, SUBWI(17, 2, 7));
}

/* a branch (B.cond or CBZ, imm19 still 0) to a side exit */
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

/* back to the interpreter for the instruction being translated */
static void fault_if(struct ctx *c, uint32_t insn) { side_exit(c, insn, c->pc, c->n, 1); }

/* store pc (in w9), count n instructions, return status */
static void exit_w9(struct ctx *c, int n, int status)
{
    e(c, STRW_C(9, OFF_PC));
    if (n) {
        e(c, LDRX_C(10, OFF_INS));
        e(c, ADDXI(10, 10, n));
        e(c, STRX_C(10, OFF_INS));
    }
    e(c, MOVZW(0, status));
    e(c, RET);
}

/* To a known pc, carrying on: while under cpu->jit_limit, through a slot
 * that ppc_jit_run later turns into a branch straight to the next block;
 * the return path leaves the slot's address in cpu->jit_link. */
static void exit_to(struct ctx *c, uint32_t pc, int n, int status)
{
    mov32(c, 9, pc);
    if (status) {
        exit_w9(c, n, status);
        return;
    }
    e(c, STRW_C(9, OFF_PC));
    e(c, LDRX_C(10, OFF_INS));
    if (n)
        e(c, ADDXI(10, 10, n));
    e(c, STRX_C(10, OFF_INS));
    e(c, LDRX_C(11, OFF_LIMIT));
    e(c, CMPX(10, 11));
    e(c, BCOND(HS) | 2u << 5);                  /* over the slot */
    e(c, NOP);                                  /* the slot */
    e(c, ADR_BACK4(12));
    e(c, STRX_C(12, OFF_LINK));
    e(c, MOVZW(0, 0));
    e(c, RET);
}

/* ---- condition register and XER ---- */

/* CR field f from the flags of a compare */
static void crf_from_flags(struct ctx *c, int f, bool sgn)
{
    e(c, CSET(11, sgn ? LT : LO));
    e(c, CSET(12, sgn ? GT : HI));
    e(c, CSET(13, EQ));
    e(c, LDRW_C(14, OFF_XER));
    e(c, UBFXW(14, 14, 31, 1));                 /* SO */
    e(c, ORRW_LSL(14, 14, 13, 1));
    e(c, ORRW_LSL(14, 14, 12, 2));
    e(c, ORRW_LSL(14, 14, 11, 3));
    e(c, LDRW_C(13, OFF_CR));
    e(c, BFIW(13, 14, 28 - 4 * f, 4));
    e(c, STRW_C(13, OFF_CR));
}

static void record(struct ctx *c, int reg)
{
    e(c, CMPWI(reg, 0));
    crf_from_flags(c, 0, true);
}

static void ca_from_reg(struct ctx *c, int reg)     /* XER[CA] = bit 0 of reg */
{
    e(c, LDRW_C(14, OFF_XER));
    e(c, BFIW(14, reg, 29, 1));
    e(c, STRW_C(14, OFF_XER));
}

static void ca_from_flags(struct ctx *c)            /* XER[CA] = C */
{
    e(c, CSET(11, HS));
    ca_from_reg(c, 11);
}

static void ca_to_flags(struct ctx *c)              /* C = XER[CA] */
{
    e(c, LDRW_C(12, OFF_XER));
    e(c, UBFXW(11, 12, 29, 1));
    e(c, CMPWI(11, 1));
}

/* ---- instruction fields (as ppc.c) ---- */

#define OPCD(i)  ((i) >> 26)
#define RD(i)    ((int)(((i) >> 21) & 31))
#define RA(i)    ((int)(((i) >> 16) & 31))
#define RB(i)    ((int)(((i) >> 11) & 31))
#define MB(i)    ((int)(((i) >> 6) & 31))
#define ME(i)    ((int)(((i) >> 1) & 31))
#define XO(i)    (((i) >> 1) & 0x3FF)
#define RC(i)    ((i) & 1)
#define OE(i)    (((i) >> 10) & 1)
#define SIMM(i)  ((uint32_t)(int32_t)(int16_t)(i))
#define UIMM(i)  ((i) & 0xFFFF)
#define CRFD(i)  ((int)(((i) >> 23) & 7))
#define CRFS(i)  ((int)(((i) >> 18) & 7))

static uint32_t ppc_mask(int mb, int me)
{
    uint32_t m1 = 0xFFFFFFFFu >> mb;
    uint32_t m2 = me == 31 ? 0 : 0xFFFFFFFFu >> (me + 1);
    return mb <= me ? m1 & ~m2 : m1 | ~m2;
}

/* ---- translation: 0 not translated, 1 translated, 2 translated and the block ends ---- */

enum { T_NO, T_OK, T_END };

static int t_branch(struct ctx *c, uint32_t bo, int bi, int kind, uint32_t target, bool lk)
{
    enum { IMM, TO_LR, TO_CTR };
    if (kind == TO_CTR && !(bo & 4))
        return T_NO;                            /* invalid: the interpreter raises it */
    if (kind != IMM) {
        e(c, LDRW_C(8, kind == TO_LR ? OFF_LR : OFF_CTR));
        mov32(c, 6, 0xFFFFFFFCu);
        e(c, ANDW(8, 8, 6));
    }
    if (lk) {
        mov32(c, 6, c->pc + 4);
        e(c, STRW_C(6, OFF_LR));
    }
    if (!(bo & 4)) {
        e(c, LDRW_C(6, OFF_CTR));
        e(c, SUBWI(6, 6, 1));
        e(c, STRW_C(6, OFF_CTR));
    }
    if (!(bo & 4) || !(bo & 0x10)) {
        bool have = false;
        if (!(bo & 4)) {
            e(c, CMPWI(6, 0));
            e(c, CSET(7, (bo & 2) ? EQ : NE));
            have = true;
        }
        if (!(bo & 0x10)) {
            e(c, LDRW_C(11, OFF_CR));
            e(c, UBFXW(11, 11, 31 - bi, 1));
            if (!(bo & 8))
                e(c, EOR1W(11, 11));
            e(c, have ? ANDW(7, 7, 11) : MOVW(7, 11));
        }
        side_exit(c, CBZW(7), c->pc + 4, c->n + 1, 0);
    }
    if (kind == IMM)
        exit_to(c, target, c->n + 1, 0);
    else {
        e(c, MOVW(9, 8));
        exit_w9(c, c->n + 1, 0);
    }
    return T_END;
}

/* loads and stores */
enum { LZ, LA, LBR, ST, STBR, LFD, STFD, LFS, STFS, STFIW };

static int t_mem(struct ctx *c, uint32_t i, int size, int kind, bool update, bool indexed)
{
    int rd = RD(i), ra = RA(i), rb = RB(i);
    if (update)
        get(c, 3, ra);
    else if (indexed && !ra) {
        get(c, 3, rb);
        indexed = false;
    } else
        get0(c, 3, ra);
    if (indexed) {
        get(c, 4, rb);
        e(c, ADDW(3, 3, 4));
    } else if (OPCD(i) != 31)
        add_imm(c, 3, 3, SIMM(i), 4);
    e(c, CMPW(3, size == 1 ? 2 : size == 2 ? 15 : size == 4 ? 16 : 17));
    fault_if(c, BCOND(HS));
    switch (kind) {
    case LZ: case LA: case LBR:
        e(c, size == 1 ? LDRB_R(5, 3) : size == 2 ? LDRH_R(5, 3) : LDRW_R(5, 3));
        if (kind != LBR && size == 2)
            e(c, REV16W(5, 5));
        else if (kind != LBR && size == 4)
            e(c, REVW(5, 5));
        if (kind == LA)
            e(c, SXTHW(5, 5));
        put(c, 5, rd);
        break;
    case ST: case STBR:
        get(c, 5, rd);
        if (kind != STBR && size == 2)
            e(c, REV16W(5, 5));
        else if (kind != STBR && size == 4)
            e(c, REVW(5, 5));
        e(c, size == 1 ? STRB_R(5, 3) : size == 2 ? STRH_R(5, 3) : STRW_R(5, 3));
        break;
    case LFD:
        e(c, LDRX_R(5, 3));
        e(c, REVX(5, 5));
        e(c, STRX_C(5, OFF_FPR + 8 * rd));
        break;
    case STFD:
        e(c, LDRX_C(5, OFF_FPR + 8 * rd));
        e(c, REVX(5, 5));
        e(c, STRX_R(5, 3));
        break;
    case LFS:                                   /* widened exactly, by the interpreter's routine */
        e(c, LDRW_R(5, 3));
        e(c, REVW(5, 5));
        call_begin(c);
        e(c, MOVW(0, 5));
        call_to(c, (const void *)ppc_single_to_double);
        e(c, MOVX(5, 0));
        call_end(c);
        e(c, STRX_C(5, OFF_FPR + 8 * rd));
        break;
    case STFS:
        e(c, LDRX_C(5, OFF_FPR + 8 * rd));
        call_begin(c);
        e(c, MOVX(0, 5));
        call_to(c, (const void *)ppc_double_to_single);
        e(c, MOVW(5, 0));
        call_end(c);
        e(c, REVW(5, 5));
        e(c, STRW_R(5, 3));
        break;
    case STFIW:                                 /* the low word of the register */
        e(c, LDRX_C(5, OFF_FPR + 8 * rd));
        e(c, REVW(5, 5));
        e(c, STRW_R(5, 3));
        break;
    }
    if (update)
        put(c, 3, ra);
    return T_OK;
}

static int t_multiple(struct ctx *c, uint32_t i, bool store)
{
    int rd = RD(i), n = 32 - rd;
    get0(c, 3, RA(i));
    add_imm(c, 3, 3, SIMM(i), 4);
    e(c, SUBWI(6, 2, 4 * n - 1));               /* the last word must start below size - 3 */
    e(c, CMPW(3, 6));
    fault_if(c, BCOND(HS));
    for (int k = rd; k < 32; k++) {
        if (store) {
            get(c, 5, k);
            e(c, REVW(5, 5));
            e(c, STRW_R(5, 3));
        } else {
            e(c, LDRW_R(5, 3));
            e(c, REVW(5, 5));
            put(c, 5, k);
        }
        if (k < 31)
            e(c, ADDWI(3, 3, 4));
    }
    return T_OK;
}

static int t_shift_right_algebraic(struct ctx *c, uint32_t i)
{
    /* w5 rS, w7 the shift (0-63): x6 = sign-extended rS >> sh, CA when
     * rS is negative and ones were shifted out */
    e(c, SXTWX(8, 5));
    e(c, ASRVX(6, 8, 7));
    e(c, LSLVX(13, 6, 7));
    e(c, CMPX(13, 8));
    e(c, CSET(11, NE));
    e(c, UBFXW(12, 5, 31, 1));
    e(c, ANDW(11, 11, 12));
    ca_from_reg(c, 11);
    put(c, 6, RA(i));
    if (RC(i))
        record(c, 6);
    return T_OK;
}

static int t_op31(struct ctx *c, uint32_t i)
{
    int rd = RD(i), ra = RA(i), rb = RB(i);
    uint32_t xo9 = (i >> 1) & 0x1FF;

    /* XO-form arithmetic (the interpreter's op31_arith) */
    switch (xo9) {
    case 266: case 10: case 138: case 234: case 202: case 40: case 8: case 136: case 232:
    case 200: case 104: case 235: case 75: case 11: case 491: case 459:
        if (OE(i))
            return T_NO;
        get(c, 3, ra);
        get(c, 4, rb);
        switch (xo9) {
        case 266: e(c, ADDW(5, 3, 4)); break;
        case 10:  e(c, ADDSW(5, 3, 4)); ca_from_flags(c); break;
        case 138: ca_to_flags(c); e(c, ADCSW(5, 3, 4)); ca_from_flags(c); break;
        case 234: ca_to_flags(c); mov32(c, 4, 0xFFFFFFFFu); e(c, ADCSW(5, 3, 4)); ca_from_flags(c); break;
        case 202: ca_to_flags(c); e(c, ADCSW(5, 3, ZR)); ca_from_flags(c); break;
        case 40:  e(c, SUBW(5, 4, 3)); break;
        case 8:   e(c, SUBSW(5, 4, 3)); ca_from_flags(c); break;
        case 136: ca_to_flags(c); e(c, SBCSW(5, 4, 3)); ca_from_flags(c); break;
        case 232: ca_to_flags(c); mov32(c, 4, 0xFFFFFFFFu); e(c, SBCSW(5, 4, 3)); ca_from_flags(c); break;
        case 200: ca_to_flags(c); e(c, SBCSW(5, ZR, 3)); ca_from_flags(c); break;
        case 104: e(c, SUBW(5, ZR, 3)); break;
        case 235: e(c, MULW(5, 3, 4)); break;
        case 75:  e(c, SMULL(5, 3, 4)); e(c, LSRX32(5, 5)); break;
        case 11:  e(c, UMULL(5, 3, 4)); e(c, LSRX32(5, 5)); break;
        case 491:                               /* divw: the undefined cases to the interpreter */
            fault_if(c, CBZW(4));
            mov32(c, 6, 0x80000000u);
            e(c, CMNWI(4, 1));
            e(c, CCMPW(3, 6, EQ, 0));
            fault_if(c, BCOND(EQ));
            e(c, SDIVW(5, 3, 4));
            break;
        case 459:
            fault_if(c, CBZW(4));
            e(c, UDIVW(5, 3, 4));
            break;
        }
        put(c, 5, rd);
        if (RC(i))
            record(c, 5);
        return T_OK;
    }

    switch (XO(i)) {
    case 0: case 32:                            /* cmp, cmpl */
        if (i & 0x00200000)
            return T_NO;
        get(c, 3, ra);
        get(c, 4, rb);
        e(c, CMPW(3, 4));
        crf_from_flags(c, CRFD(i), XO(i) == 0);
        return T_OK;

    case 28: case 60: case 444: case 412: case 316: case 476: case 124: case 284:
    case 26: case 954: case 922: case 24: case 536:
        get(c, 5, rd);
        get(c, 4, rb);
        switch (XO(i)) {
        case 28:  e(c, ANDW(6, 5, 4)); break;
        case 60:  e(c, BICW(6, 5, 4)); break;
        case 444: e(c, ORRW(6, 5, 4)); break;
        case 412: e(c, ORNW(6, 5, 4)); break;
        case 316: e(c, EORW(6, 5, 4)); break;
        case 476: e(c, ANDW(6, 5, 4)); e(c, ORNW(6, ZR, 6)); break;
        case 124: e(c, ORRW(6, 5, 4)); e(c, ORNW(6, ZR, 6)); break;
        case 284: e(c, EONW(6, 5, 4)); break;
        case 26:  e(c, CLZW(6, 5)); break;
        case 954: e(c, SXTBW(6, 5)); break;
        case 922: e(c, SXTHW(6, 5)); break;
        case 24:  e(c, AND63W(7, 4)); e(c, LSLVX(6, 5, 7)); break;
        case 536: e(c, AND63W(7, 4)); e(c, LSRVX(6, 5, 7)); break;
        }
        put(c, 6, ra);
        if (RC(i))
            record(c, 6);
        return T_OK;
    case 792:                                   /* sraw */
        get(c, 5, rd);
        get(c, 4, rb);
        e(c, AND63W(7, 4));
        return t_shift_right_algebraic(c, i);
    case 824:                                   /* srawi */
        get(c, 5, rd);
        e(c, MOVZW(7, rb));
        return t_shift_right_algebraic(c, i);

    case 19:                                    /* mfcr */
        e(c, LDRW_C(5, OFF_CR));
        put(c, 5, rd);
        return T_OK;
    case 144: {                                 /* mtcrf */
        uint32_t crm = (i >> 12) & 0xFF, m = 0;
        for (int f = 0; f < 8; f++)
            if (crm & (0x80 >> f))
                m |= 0xF0000000u >> (4 * f);
        get(c, 5, rd);
        e(c, LDRW_C(6, OFF_CR));
        mov32(c, 7, m);
        e(c, BICW(6, 6, 7));
        e(c, ANDW(5, 5, 7));
        e(c, ORRW(6, 6, 5));
        e(c, STRW_C(6, OFF_CR));
        return T_OK;
    }
    case 339: {                                 /* mfspr */
        uint32_t spr = (uint32_t)(ra | rb << 5);
        if (spr != 1 && spr != 8 && spr != 9)
            return T_NO;
        e(c, LDRW_C(5, spr == 1 ? OFF_XER : spr == 8 ? OFF_LR : OFF_CTR));
        put(c, 5, rd);
        return T_OK;
    }
    case 467: {                                 /* mtspr */
        uint32_t spr = (uint32_t)(ra | rb << 5);
        if (spr != 1 && spr != 8 && spr != 9)
            return T_NO;
        get(c, 5, rd);
        if (spr == 1) {
            mov32(c, 6, ~0x000C0000u);
            e(c, ANDW(5, 5, 6));
        }
        e(c, STRW_C(5, spr == 1 ? OFF_XER : spr == 8 ? OFF_LR : OFF_CTR));
        return T_OK;
    }

    case 23:  return t_mem(c, i, 4, LZ, false, true);      /* lwzx */
    case 55:  return t_mem(c, i, 4, LZ, true, true);       /* lwzux */
    case 87:  return t_mem(c, i, 1, LZ, false, true);      /* lbzx */
    case 119: return t_mem(c, i, 1, LZ, true, true);       /* lbzux */
    case 279: return t_mem(c, i, 2, LZ, false, true);      /* lhzx */
    case 311: return t_mem(c, i, 2, LZ, true, true);       /* lhzux */
    case 343: return t_mem(c, i, 2, LA, false, true);      /* lhax */
    case 375: return t_mem(c, i, 2, LA, true, true);       /* lhaux */
    case 534: return t_mem(c, i, 4, LBR, false, true);     /* lwbrx */
    case 790: return t_mem(c, i, 2, LBR, false, true);     /* lhbrx */
    case 151: return t_mem(c, i, 4, ST, false, true);      /* stwx */
    case 183: return t_mem(c, i, 4, ST, true, true);       /* stwux */
    case 215: return t_mem(c, i, 1, ST, false, true);      /* stbx */
    case 247: return t_mem(c, i, 1, ST, true, true);       /* stbux */
    case 407: return t_mem(c, i, 2, ST, false, true);      /* sthx */
    case 439: return t_mem(c, i, 2, ST, true, true);       /* sthux */
    case 662: return t_mem(c, i, 4, STBR, false, true);    /* stwbrx */
    case 918: return t_mem(c, i, 2, STBR, false, true);    /* sthbrx */
    case 599: return t_mem(c, i, 8, LFD, false, true);     /* lfdx */
    case 631: return t_mem(c, i, 8, LFD, true, true);      /* lfdux */
    case 727: return t_mem(c, i, 8, STFD, false, true);    /* stfdx */
    case 759: return t_mem(c, i, 8, STFD, true, true);     /* stfdux */
    case 535: return t_mem(c, i, 4, LFS, false, true);     /* lfsx */
    case 567: return t_mem(c, i, 4, LFS, true, true);      /* lfsux */
    case 663: return t_mem(c, i, 4, STFS, false, true);    /* stfsx */
    case 695: return t_mem(c, i, 4, STFS, true, true);     /* stfsux */
    case 983: return t_mem(c, i, 4, STFIW, false, true);   /* stfiwx */

    case 54: case 86: case 246: case 278: case 758: case 598: case 854:
        return T_OK;                            /* dcbst dcbf dcbtst dcbt dcba sync eieio */
    }
    return T_NO;
}

static int t_op19(struct ctx *c, uint32_t i)
{
    int xo = (int)XO(i);
    switch (xo) {
    case 0:                                     /* mcrf */
        e(c, LDRW_C(6, OFF_CR));
        e(c, UBFXW(7, 6, 28 - 4 * CRFS(i), 4));
        e(c, BFIW(6, 7, 28 - 4 * CRFD(i), 4));
        e(c, STRW_C(6, OFF_CR));
        return T_OK;
    case 16:  return t_branch(c, (uint32_t)RD(i), RA(i), 1, 0, RC(i));   /* bclr */
    case 528: return t_branch(c, (uint32_t)RD(i), RA(i), 2, 0, RC(i));   /* bcctr */
    case 150: return T_OK;                      /* isync */
    case 257: case 129: case 289: case 225: case 33: case 449: case 417: case 193:
        e(c, LDRW_C(6, OFF_CR));
        e(c, UBFXW(7, 6, 31 - RA(i), 1));
        e(c, UBFXW(8, 6, 31 - RB(i), 1));
        switch (xo) {                           /* only bit 0 of w5 matters */
        case 257: e(c, ANDW(5, 7, 8)); break;
        case 129: e(c, BICW(5, 7, 8)); break;
        case 289: e(c, EONW(5, 7, 8)); break;
        case 225: e(c, ANDW(5, 7, 8)); e(c, EOR1W(5, 5)); break;
        case 33:  e(c, ORRW(5, 7, 8)); e(c, EOR1W(5, 5)); break;
        case 449: e(c, ORRW(5, 7, 8)); break;
        case 417: e(c, ORNW(5, 7, 8)); break;
        case 193: e(c, EORW(5, 7, 8)); break;
        }
        e(c, BFIW(6, 5, 31 - RD(i), 1));
        e(c, STRW_C(6, OFF_CR));
        return T_OK;
    }
    return T_NO;
}

/* ---- floating point on the Pi's own FPU ----
 *
 * The common arithmetic (fadd, fsub, fmul, fdiv, the four fused forms,
 * double and single, and frsp) is done by the FPU when it can be shown to
 * give exactly the interpreter's result and FPSCR: in round to nearest,
 * with no exception enabled and not the record form, and with every
 * operand and the result well inside the normal range (so nothing can be
 * a NaN, an infinity, a denormal or zero, and nothing can overflow or
 * underflow). Then the only FPSCR news is XX and FI (inexact) and FR
 * (rounded up in magnitude), and those come from the exact rounding error,
 * found with error-free transformations in the same round-to-nearest mode
 * (so the code needs nothing of the FPU's state but FPCR = 0, and never
 * changes it):
 *   a + b    TwoSum: s + e = a + b exactly
 *   a * c    e = fma(a, c, -p)
 *   a / b    r = fma(-q, b, a) = a - q*b, so a/b - q has the sign of r/b
 *   a*c + b  ErrFma (Boldo and Muller, "Exact and approximated error of
 *            the FMA", IEEE TC 60(2), 2011): the error as a sum whose
 *            sign is that of one last addition
 * The interpreter rounds single-precision operations once, from the exact
 * value; here the double result is made round-to-odd (truncated, with the
 * last bit set if anything was lost), which rounded to single is the same
 * (53 >= 24 + 2). Anything else, at run time, goes to ppc_fp_exec as
 * before.
 */
#define FADD(d, n, m)  RRR(0x1E602800, d, n, m)
#define FSUB(d, n, m)  RRR(0x1E603800, d, n, m)
#define FMUL(d, n, m)  RRR(0x1E600800, d, n, m)
#define FDIV(d, n, m)  RRR(0x1E601800, d, n, m)
#define FMADD(d, n, m, a)  (RRR(0x1F400000, d, n, m) | (uint32_t)(a) << 10)   /* a + n*m */
#define FMSUB(d, n, m, a)  (RRR(0x1F408000, d, n, m) | (uint32_t)(a) << 10)   /* a - n*m */
#define FNMSUB(d, n, m, a) (RRR(0x1F608000, d, n, m) | (uint32_t)(a) << 10)   /* n*m - a */
#define FNEG(d, n)     RR(0x1E614000, d, n)
#define FMOV_DD(d, n)  RR(0x1E604000, d, n)
#define FCVT_SD(d, n)  RR(0x1E624000, d, n)    /* single from double */
#define FCVT_DS(d, n)  RR(0x1E22C000, d, n)    /* double from single */
#define FMOV_XD(d, n)  RR(0x9E660000, d, n)
#define FMOV_DX(d, n)  RR(0x9E670000, d, n)
#define LDRD_C(t, off) (0xFD400000u | (uint32_t)((off) / 8) << 10 | (uint32_t)(t))
#define STRD_C(t, off) (0xFD000000u | (uint32_t)((off) / 8) << 10 | (uint32_t)(t))
#define UBFX_EXP(d, n) RR(0xD374F800, d, n)    /* ubfx xd, xn, #52, #11 */
#define LSRX63(d, n)   RR(0xD37FFC00, d, n)
#define ANDX_MAG(d, n) RR(0x9240F800, d, n)    /* and xd, xn, #0x7FFFFFFFFFFFFFFF */
#define SUBX(d, n, m)  RRR(0xCB000000, d, n, m)
#define EORX(d, n, m)  RRR(0xCA000000, d, n, m)
#define ANDSW(n, m)    RRR(0x6A000000, ZR, n, m)
#define LSLVW(d, n, m) RRR(0x1AC02000, d, n, m)
#define TST_FF(n)      RR(0x72001C1F, 0, n)    /* tst wn, #0xFF */
#define B_FWD          0x14000000u

/* branches to one place, filled in when it is known */
struct pending { uint32_t *at[24]; int n; };

static void branch_to_later(struct ctx *c, struct pending *pd, uint32_t insn)
{
    if (pd->n < 24 && c->p < c->end)
        pd->at[pd->n++] = c->p;
    else
        c->full = true;
    e(c, insn);
}

static void land(struct ctx *c, struct pending *pd)
{
    for (int k = 0; k < pd->n; k++) {
        int32_t d = (int32_t)(c->p - pd->at[k]);
        if ((*pd->at[k] & 0xFC000000u) == B_FWD)
            *pd->at[k] |= (uint32_t)d & 0x3FFFFFF;
        else
            *pd->at[k] |= ((uint32_t)d & 0x7FFFF) << 5;
    }
    pd->n = 0;
}

/* to `soft` unless the exponent field of the double in xn is in [lo, hi] */
static void exp_in(struct ctx *c, struct pending *soft, int n, uint32_t lo, uint32_t hi)
{
    e(c, UBFX_EXP(9, n));
    e(c, SUBWI(9, 9, lo));
    e(c, CMPWI(9, hi - lo));
    branch_to_later(c, soft, BCOND(HI));
}

#define EXP_LO 0x200    /* operands and double results: 2^-511 <= |x| < 2^513 */
#define EXP_HI 0x600
#define SEXP_LO 0x382   /* single results: 2^-125 <= |x| < 2^127 */
#define SEXP_HI 0x47D

/* Emit the FPU form of i, or return false if it has none: the result in
 * fpr[D] and the FPSCR brought up to date, or a branch to `soft`. */
static bool fp_fast(struct ctx *c, uint32_t i, struct pending *soft)
{
    bool single = OPCD(i) == 59, frsp = false;
    int x = (int)((i >> 1) & 31);
    if (RC(i))
        return false;
    if (OPCD(i) == 63 && !(i & 0x20)) {
        if (XO(i) != 12)
            return false;
        frsp = single = true;
    } else if (!(x == 18 || x == 20 || x == 21 || x == 25 || x >= 28)) {
        return false;
    }
    e(c, LDRW_C(3, OFF_FPSCR));
    e(c, TST_FF(3));                            /* round to nearest, nothing enabled, not NI */
    branch_to_later(c, soft, BCOND(NE));

    /* the operands, each checked: d0 a, d1 b, d2 c */
    if (frsp) {
        e(c, LDRD_C(1, OFF_FPR + 8 * RB(i)));
    } else {
        e(c, LDRD_C(0, OFF_FPR + 8 * RA(i)));
        if (x != 25)
            e(c, LDRD_C(1, OFF_FPR + 8 * RB(i)));
        if (x == 25 || x >= 28)
            e(c, LDRD_C(2, OFF_FPR + 8 * MB(i)));
    }
    for (int d = 0; d < 3; d++) {
        bool used = frsp ? d == 1 : d == 0 || (d == 1 && x != 25) || (d == 2 && (x == 25 || x >= 28));
        if (used) {
            e(c, FMOV_XD(4, d));
            exp_in(c, soft, 4, EXP_LO, EXP_HI);
        }
    }

    /* d3: the result in double, rounded to nearest; d5: a value with the
     * sign of (exact - d3), zero if d3 is exact (flip: then times b's sign) */
    bool flip = false;
    if (frsp) {
        e(c, FMOV_DD(3, 1));                    /* b */
        e(c, FSUB(5, 1, 1));                    /* +0: nothing lost yet */
    } else if (x == 20 || x == 21) {            /* TwoSum(a, ±b) */
        if (x == 20)
            e(c, FNEG(1, 1));
        e(c, FADD(3, 0, 1));                    /* s */
        e(c, FSUB(4, 3, 0));                    /* bb = s - a */
        e(c, FSUB(5, 3, 4));
        e(c, FSUB(5, 0, 5));                    /* a - (s - bb) */
        e(c, FSUB(6, 1, 4));                    /* b - bb */
        e(c, FADD(5, 5, 6));                    /* the error, exactly */
    } else if (x == 25) {                       /* a * c */
        e(c, FMUL(3, 0, 2));
        e(c, FNMSUB(5, 0, 2, 3));               /* a*c - p, exactly */
    } else if (x == 18) {                       /* a / b */
        e(c, FDIV(3, 0, 1));
        e(c, FMSUB(5, 3, 1, 0));                /* a - q*b, exactly */
        flip = true;
    } else {                                    /* a*c ± b: ErrFma(a, c, y) */
        if (x == 28 || x == 30)                 /* the msub forms: y = -b */
            e(c, FNEG(1, 1));
        e(c, FMADD(3, 0, 2, 1));                /* r1 = a*c + y */
        e(c, FMUL(4, 0, 2));                    /* u1 */
        e(c, FNMSUB(5, 0, 2, 4));               /* u2 = a*c - u1 */
        e(c, FADD(6, 1, 5));                    /* alpha1 = y + u2 */
        e(c, FSUB(7, 6, 1));                    /* bb */
        e(c, FSUB(16, 6, 7));
        e(c, FSUB(16, 1, 16));                  /* y - (alpha1 - bb) */
        e(c, FSUB(17, 5, 7));                   /* u2 - bb */
        e(c, FADD(16, 16, 17));                 /* alpha2 */
        e(c, FADD(18, 4, 6));                   /* beta1 = u1 + alpha1 */
        e(c, FSUB(19, 18, 4));                  /* bb */
        e(c, FSUB(20, 18, 19));
        e(c, FSUB(20, 4, 20));                  /* u1 - (beta1 - bb) */
        e(c, FSUB(21, 6, 19));                  /* alpha1 - bb */
        e(c, FADD(20, 20, 21));                 /* beta2 */
        e(c, FSUB(21, 18, 3));                  /* beta1 - r1 */
        e(c, FADD(21, 21, 20));                 /* gamma */
        e(c, FADD(5, 21, 16));                  /* gamma + alpha2: the error's sign */
    }

    /* x4 the result's bits; w5 inexact; w6 rounded up (in magnitude) */
    e(c, FMOV_XD(4, 3));
    exp_in(c, soft, 4, single ? SEXP_LO : EXP_LO, single ? SEXP_HI : EXP_HI);
    e(c, FMOV_XD(7, 5));
    e(c, ANDX_MAG(8, 7));
    e(c, CMPX(8, ZR));
    e(c, CSET(5, NE));
    e(c, LSRX63(7, 7));
    if (flip) {
        e(c, FMOV_XD(8, 1));
        e(c, LSRX63(8, 8));
        e(c, EORW(7, 7, 8));
    }
    e(c, LSRX63(8, 4));
    e(c, EORW(6, 7, 8));                        /* exact - result against result: opposite signs */
    e(c, ANDW(6, 6, 5));

    if (single) {
        /* round to odd: back to the truncation, the sticky bit set; then to single */
        e(c, SUBX(4, 4, 6));
        e(c, RRR(0xAA000000, 4, 4, 5));         /* orr x4, x4, x5 */
        e(c, FMOV_DX(3, 4));
        e(c, FCVT_SD(3, 3));
        e(c, FCVT_DS(3, 3));
        e(c, FMOV_XD(7, 3));
        e(c, CMPX(7, 4));
        e(c, CSET(5, NE));                      /* inexact */
        e(c, ANDX_MAG(8, 7));
        e(c, ANDX_MAG(9, 4));
        e(c, CMPX(8, 9));
        e(c, CSET(6, HI));                      /* rounded up */
        e(c, MOVX(4, 7));
    }
    if (!frsp && x >= 30) {                     /* fnmadd, fnmsub: negated after rounding */
        e(c, MOVZX(8, 3, 0x8000));
        e(c, EORX(4, 4, 8));
    }
    e(c, STRX_C(4, OFF_FPR + 8 * RD(i)));

    /* FPSCR: FR, FI, FPRF afresh; XX (and FX if it is new) if inexact; VX
     * and FEX as the interpreter's summary leaves them (nothing enabled) */
    mov32(c, 8, 0x6007F000);                    /* FEX VX FR FI FPRF */
    e(c, BICW(9, 3, 8));
    e(c, UBFXW(10, 3, 25, 1));                  /* XX before */
    e(c, BICW(10, 5, 10));
    e(c, ORRW_LSL(9, 9, 10, 31));               /* FX */
    e(c, ORRW_LSL(9, 9, 5, 25));                /* XX */
    e(c, ORRW_LSL(9, 9, 5, 17));                /* FI */
    e(c, ORRW_LSL(9, 9, 6, 18));                /* FR */
    e(c, LSRX63(10, 4));
    e(c, MOVZW(11, 4));
    e(c, LSLVW(11, 11, 10));                    /* a normal number: 0x04, or 0x08 if negative */
    e(c, ORRW_LSL(9, 9, 11, 12));
    mov32(c, 8, 0x01F80700);                    /* the VX causes */
    e(c, ANDSW(3, 8));
    e(c, CSET(10, NE));
    e(c, ORRW_LSL(9, 9, 10, 29));               /* VX */
    e(c, STRW_C(9, OFF_FPSCR));
    return true;
}

/* Floating-point arithmetic, compares, moves and the FPSCR: a call to the
 * interpreter's own routine (exact IEEE arithmetic in integers, with the
 * FPSCR), without leaving the block. Only the forms the interpreter takes
 * as valid; the rest it raises as illegal, so they are left to it. */
static int t_fp(struct ctx *c, uint32_t i)
{
    bool ok;
    if (OPCD(i) == 59) {
        uint32_t x = (i >> 1) & 31;
        ok = (i & 0x20) && (x == 18 || x == 20 || x == 21 || x == 25 || x == 24 || x >= 28);
    } else if (i & 0x20) {
        uint32_t x = (i >> 1) & 31;
        ok = x == 18 || x == 20 || x == 21 || x == 25 || x == 23 || x == 26 || x >= 28;
    } else {
        switch (XO(i)) {
        case 72:                                /* fmr, without the record form: a move */
            if (!RC(i)) {
                e(c, LDRX_C(5, OFF_FPR + 8 * RB(i)));
                e(c, STRX_C(5, OFF_FPR + 8 * RD(i)));
                return T_OK;
            }
            ok = true;
            break;
        case 0: case 32: case 12: case 14: case 15: case 40: case 264: case 136: case 583:
        case 64: case 38: case 70: case 134: case 711:
            ok = true;
            break;
        default:
            ok = false;
        }
    }
    if (!ok)
        return T_NO;
    struct pending soft = { .n = 0 }, done = { .n = 0 };
    bool fast = fp_fast(c, i, &soft);
    if (fast) {
        branch_to_later(c, &done, B_FWD);
        land(c, &soft);
    }
    call_begin(c);
    mov32(c, 1, i);
    call_to(c, (const void *)ppc_fp_exec);
    call_end(c);
    if (fast)
        land(c, &done);
    return T_OK;
}

static int translate(struct ctx *c, uint32_t i)
{
    int rd = RD(i), ra = RA(i);
    uint32_t simm = SIMM(i), uimm = UIMM(i);

    switch (OPCD(i)) {
    case 7:                                     /* mulli */
        get(c, 3, ra);
        mov32(c, 4, simm);
        e(c, MULW(5, 3, 4));
        put(c, 5, rd);
        return T_OK;
    case 8:                                     /* subfic */
        get(c, 3, ra);
        mov32(c, 4, simm);
        e(c, SUBSW(5, 4, 3));
        ca_from_flags(c);
        put(c, 5, rd);
        return T_OK;
    case 10: case 11:                           /* cmpli, cmpi */
        if (i & 0x00200000)
            return T_NO;
        get(c, 3, ra);
        mov32(c, 4, OPCD(i) == 10 ? uimm : simm);
        e(c, CMPW(3, 4));
        crf_from_flags(c, CRFD(i), OPCD(i) == 11);
        return T_OK;
    case 12: case 13:                           /* addic, addic. */
        get(c, 3, ra);
        mov32(c, 4, simm);
        e(c, ADDSW(5, 3, 4));
        ca_from_flags(c);
        put(c, 5, rd);
        if (OPCD(i) == 13)
            record(c, 5);
        return T_OK;
    case 14:                                    /* addi */
        if (ra) {
            get(c, 3, ra);
            add_imm(c, 5, 3, simm, 4);
        } else
            mov32(c, 5, simm);
        put(c, 5, rd);
        return T_OK;
    case 15:                                    /* addis */
        if (ra) {
            get(c, 3, ra);
            add_imm(c, 5, 3, uimm << 16, 4);
        } else
            mov32(c, 5, uimm << 16);
        put(c, 5, rd);
        return T_OK;
    case 16: {                                  /* bc */
        uint32_t target = (uint32_t)(int32_t)(int16_t)(i & 0xFFFC) + (i & 2 ? 0 : c->pc);
        return t_branch(c, (uint32_t)rd, ra, 0, target, i & 1);
    }
    case 18: {                                  /* b */
        uint32_t li = (uint32_t)((int32_t)(i << 6) >> 6) & ~3u;
        return t_branch(c, 0x14, 0, 0, li + (i & 2 ? 0 : c->pc), i & 1);
    }
    case 19:
        return t_op19(c, i);
    case 20: case 21: case 23: {                /* rlwimi, rlwinm, rlwnm */
        uint32_t m = ppc_mask(MB(i), ME(i));
        get(c, 5, rd);
        int src = 5;
        if (OPCD(i) == 23) {
            get(c, 4, RB(i));
            e(c, SUBW(7, ZR, 4));
            e(c, RORVW(6, 5, 7));
            src = 6;
        } else if (RB(i)) {
            e(c, EXTRW(6, 5, 5, (32 - RB(i)) & 31));
            src = 6;
        }
        if (m != 0xFFFFFFFFu) {
            mov32(c, 7, m);
            e(c, ANDW(6, src, 7));
            src = 6;
        }
        if (OPCD(i) == 20) {
            get(c, 3, ra);
            if (m != 0xFFFFFFFFu)
                e(c, BICW(3, 3, 7));
            else
                e(c, MOVZW(3, 0));
            e(c, ORRW(6, src, 3));
            src = 6;
        }
        put(c, src, ra);
        if (RC(i))
            record(c, src);
        return T_OK;
    }
    case 24: case 25: case 26: case 27: case 28: case 29: {   /* ori oris xori xoris andi. andis. */
        uint32_t v = OPCD(i) & 1 ? uimm << 16 : uimm;
        get(c, 5, rd);
        mov32(c, 6, v);
        e(c, OPCD(i) < 26 ? ORRW(5, 5, 6) : OPCD(i) < 28 ? EORW(5, 5, 6) : ANDW(5, 5, 6));
        put(c, 5, ra);
        if (OPCD(i) >= 28)
            record(c, 5);
        return T_OK;
    }
    case 31:
        return t_op31(c, i);
    case 32: return t_mem(c, i, 4, LZ, false, false);      /* lwz */
    case 33: return t_mem(c, i, 4, LZ, true, false);       /* lwzu */
    case 34: return t_mem(c, i, 1, LZ, false, false);      /* lbz */
    case 35: return t_mem(c, i, 1, LZ, true, false);       /* lbzu */
    case 36: return t_mem(c, i, 4, ST, false, false);      /* stw */
    case 37: return t_mem(c, i, 4, ST, true, false);       /* stwu */
    case 38: return t_mem(c, i, 1, ST, false, false);      /* stb */
    case 39: return t_mem(c, i, 1, ST, true, false);       /* stbu */
    case 40: return t_mem(c, i, 2, LZ, false, false);      /* lhz */
    case 41: return t_mem(c, i, 2, LZ, true, false);       /* lhzu */
    case 42: return t_mem(c, i, 2, LA, false, false);      /* lha */
    case 43: return t_mem(c, i, 2, LA, true, false);       /* lhau */
    case 44: return t_mem(c, i, 2, ST, false, false);      /* sth */
    case 45: return t_mem(c, i, 2, ST, true, false);       /* sthu */
    case 46: return t_multiple(c, i, false);               /* lmw */
    case 47: return t_multiple(c, i, true);                /* stmw */
    case 48: return t_mem(c, i, 4, LFS, false, false);     /* lfs */
    case 49: return t_mem(c, i, 4, LFS, true, false);      /* lfsu */
    case 52: return t_mem(c, i, 4, STFS, false, false);    /* stfs */
    case 53: return t_mem(c, i, 4, STFS, true, false);     /* stfsu */
    case 59: case 63:
        return t_fp(c, i);
    case 50: return t_mem(c, i, 8, LFD, false, false);     /* lfd */
    case 51: return t_mem(c, i, 8, LFD, true, false);      /* lfdu */
    case 54: return t_mem(c, i, 8, STFD, false, false);    /* stfd */
    case 55: return t_mem(c, i, 8, STFD, true, false);     /* stfdu */
    }
    return T_NO;
}

/* ---- the block cache ---- */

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

void ppc_jit_flush(struct ppc_jit *jit)
{
    __builtin_memset(jit->table, 0, sizeof jit->table);
    jit->used = 0;
    jit->flushes++;
}

void ppc_jit_init(struct ppc_jit *jit, struct ppc_cpu *cpu, void *code, size_t code_bytes)
{
    __builtin_memset(jit, 0, sizeof *jit);
    jit->code = code;
    jit->code_words = (uint32_t)(code_bytes / 4);
    jit->icbi_seen = cpu->icbi;
    cpu->jit = jit;
    cpu->fast_run = ppc_jit_run;
}

static uint32_t *compile(struct ppc_jit *jit, struct ppc_cpu *cpu, uint32_t pc)
{
    if (jit->code_words < BLOCK_WORDS)
        return NULL;
    if (jit->used + BLOCK_WORDS > jit->code_words)
        ppc_jit_flush(jit);
    static struct ctx c;                        /* large; one translation at a time */
    uint32_t *start = jit->code + jit->used;
    c.p = start;
    c.end = start + BLOCK_WORDS;
    c.full = false;
    c.nfix = 0;

    e(&c, SUBWI(15, 2, 1));
    e(&c, SUBWI(16, 2, 3));
    e(&c, SUBWI(17, 2, 7));
    int n = 0;
    bool ended = false;
    for (; n < MAX_BLOCK; n++) {
        uint32_t a = pc + 4 * (uint32_t)n;
        if ((a & 3) || cpu->mem_size < 4 || a > cpu->mem_size - 4)
            break;
        const uint8_t *q = cpu->mem + a;
        uint32_t i = (uint32_t)q[0] << 24 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 8 | q[3];
        uint32_t *mark = c.p;
        int nfix = c.nfix;
        c.pc = a;
        c.n = n;
        int r = translate(&c, i);
        if (r == T_NO || c.full) {
            c.p = mark;
            c.nfix = nfix;
            c.full = false;
            break;
        }
        if (r == T_END) {
            ended = true;
            n++;
            break;
        }
    }
    if (!ended)                                 /* the interpreter goes on, unless the block was just long */
        exit_to(&c, pc + 4 * (uint32_t)n, n, n < MAX_BLOCK ? 1 : 0);
    for (int k = 0; k < c.nfix; k++) {
        int64_t d = c.p - c.fix[k].at;
        *c.fix[k].at |= ((uint32_t)d & 0x7FFFF) << 5;
        exit_to(&c, c.fix[k].pc, c.fix[k].n, c.fix[k].status);
    }
    if (c.full)
        return NULL;
    sync_code(start, c.p);
    jit->used += (uint32_t)(c.p - start);
    uint32_t h = (pc >> 2) & (PPC_JIT_ENTRIES - 1);
    jit->table[h].pc = pc;
    jit->table[h].off = (uint32_t)(start - jit->code) + 1;
    jit->blocks++;
    return start;
}

typedef int (*block_fn)(struct ppc_cpu *cpu, uint8_t *mem, uint32_t mem_size);

uint64_t ppc_jit_run(struct ppc_cpu *cpu, uint64_t n)
{
    struct ppc_jit *jit = cpu->jit;
    uint64_t start = cpu->instructions;
    cpu->ex.vector = 0;
    cpu->jit_limit = start + n;
    cpu->jit_link = 0;                          /* the host may have moved pc since */
    while (cpu->instructions - start < n) {
        if (cpu->icbi != jit->icbi_seen) {
            jit->icbi_seen = cpu->icbi;
            ppc_jit_flush(jit);
            cpu->jit_link = 0;
        }
        uint32_t pc = cpu->pc, h = (pc >> 2) & (PPC_JIT_ENTRIES - 1);
        uint32_t *code;
        uint64_t flushes = jit->flushes;
        if (jit->table[h].off && jit->table[h].pc == pc)
            code = jit->code + jit->table[h].off - 1;
        else
            code = compile(jit, cpu, pc);
        /* the block before ended at this one's pc: link them */
        uint32_t *slot = (uint32_t *)cpu->jit_link;
        cpu->jit_link = 0;
        if (code && slot && jit->flushes == flushes && *slot == NOP) {
            *slot = B_TO(slot, code);
            sync_code(slot, slot + 1);
            jit->links++;
        }
        if (code && ((block_fn)(void *)code)(cpu, cpu->mem, cpu->mem_size) == 0)
            continue;
        cpu->jit_link = 0;
        jit->fallbacks++;
        if (ppc_step(cpu))
            break;
    }
    return cpu->instructions - start;
}
