/*
 * A 68000 / 68020 integer interpreter (original code; docs/M68K.md).
 *
 * Written from Motorola's M68000 Family Programmer's Reference Manual and
 * the MC68020 User's Manual: the instruction set, addressing modes,
 * condition codes and exception processing as those books describe them.
 * Checked one instruction at a time against an independent 68020 model
 * and hand-written cases (tests/host/test_m68k.c).
 *
 * Structure: m68k_step fetches an instruction word and dispatches on its
 * top four bits. Effective addresses are decoded once into a struct ea,
 * then read and written through it. Exceptions raised inside an
 * instruction (and bus and address errors from memory) end it with a
 * longjmp back to m68k_step, which builds the stack frame.
 */
#include "m68k.h"

/* ---- sizes ---- */
enum { B = 1, W = 2, L = 4 };

static inline uint32_t size_mask(int sz) { return sz == B ? 0xffu : sz == W ? 0xffffu : 0xffffffffu; }
static inline uint32_t size_msb(int sz) { return sz == B ? 0x80u : sz == W ? 0x8000u : 0x80000000u; }
static inline uint32_t sext(uint32_t v, int sz)
{
    return sz == B ? (uint32_t)(int32_t)(int8_t)v : sz == W ? (uint32_t)(int32_t)(int16_t)v : v;
}
static inline bool is020(const struct m68k_cpu *c) { return c->model >= M68K_68020; }   /* or later */
static inline bool is040(const struct m68k_cpu *c) { return c->model == M68K_68040; }

/* ---- exceptions raised inside an instruction ---- */
/* What m68k_step does once the instruction has been abandoned. */
enum { EX_NONE, EX_PLAIN, EX_FORMAT2, EX_GROUP0 };
#define pending ex_record
struct pending { int vector, kind; uint32_t pc, fault_addr; uint16_t fault_info; };
static inline struct pending *pend_of(struct m68k_cpu *c) { return (struct pending *)&c->ex; }

static void __attribute__((noreturn)) raise_ex(struct m68k_cpu *c, int vector, int kind, uint32_t pc)
{
    struct pending *p = pend_of(c);
    p->vector = vector;
    p->kind = kind;
    p->pc = pc;
    m68k_longjmp(c->abort);
}

/* Instruction-type exceptions: the PC stacked is the instruction's own. */
static void __attribute__((noreturn)) illegal(struct m68k_cpu *c) { raise_ex(c, M68K_VEC_ILLEGAL, EX_PLAIN, c->insn_pc); }
static void __attribute__((noreturn)) privilege(struct m68k_cpu *c) { raise_ex(c, M68K_VEC_PRIVILEGE, EX_PLAIN, c->insn_pc); }
/* Trap-type: the PC stacked is the next instruction's; the 68020 also
 * stacks the instruction's address (format 2). */
static void __attribute__((noreturn)) trap2(struct m68k_cpu *c, int vector) { raise_ex(c, vector, EX_FORMAT2, c->pc); }

static void __attribute__((noreturn)) address_error(struct m68k_cpu *c, uint32_t addr, bool write, bool ifetch)
{
    struct pending *p = pend_of(c);
    p->fault_addr = addr;
    /* 68000 status word: R/W (bit 4), I/N (bit 3), function code (bits 2-0) */
    uint16_t fc = (c->sr & M68K_SR_S ? 4 : 0) | (ifetch ? 2 : 1);
    p->fault_info = (uint16_t)((write ? 0 : 0x10) | (ifetch ? 0 : 0x08) | fc);
    raise_ex(c, M68K_VEC_ADDRESS_ERROR, EX_GROUP0, c->pc);
}

void m68k_bus_error(struct m68k_cpu *c, uint32_t addr, bool write)
{
    struct pending *p = pend_of(c);
    p->fault_addr = addr;
    uint16_t fc = (c->sr & M68K_SR_S ? 4 : 0) | 1;
    p->fault_info = (uint16_t)((write ? 0 : 0x10) | 0x08 | fc);
    raise_ex(c, M68K_VEC_BUS_ERROR, EX_GROUP0, c->pc);
}

/* ---- memory ---- */
static inline uint32_t am(const struct m68k_cpu *c, uint32_t a) { return a & c->addr_mask; }

static uint8_t rb(struct m68k_cpu *c, uint32_t a) { return c->bus.read8(c->bus.ctx, am(c, a)); }
static uint16_t rw(struct m68k_cpu *c, uint32_t a)
{
    if ((a & 1) && !is020(c))
        address_error(c, a, false, false);
    return c->bus.read16(c->bus.ctx, am(c, a));
}
static uint32_t rl(struct m68k_cpu *c, uint32_t a)
{
    if ((a & 1) && !is020(c))
        address_error(c, a, false, false);
    return c->bus.read32(c->bus.ctx, am(c, a));
}
static void wb(struct m68k_cpu *c, uint32_t a, uint32_t v) { c->bus.write8(c->bus.ctx, am(c, a), (uint8_t)v); }
static void ww(struct m68k_cpu *c, uint32_t a, uint32_t v)
{
    if ((a & 1) && !is020(c))
        address_error(c, a, true, false);
    c->bus.write16(c->bus.ctx, am(c, a), (uint16_t)v);
}
static void wl(struct m68k_cpu *c, uint32_t a, uint32_t v)
{
    if ((a & 1) && !is020(c))
        address_error(c, a, true, false);
    c->bus.write32(c->bus.ctx, am(c, a), v);
}
static uint32_t rsz(struct m68k_cpu *c, uint32_t a, int sz) { return sz == B ? rb(c, a) : sz == W ? rw(c, a) : rl(c, a); }
static void wsz(struct m68k_cpu *c, uint32_t a, int sz, uint32_t v)
{
    if (sz == B)
        wb(c, a, v);
    else if (sz == W)
        ww(c, a, v);
    else
        wl(c, a, v);
}

/* the instruction stream */
static uint16_t fw(struct m68k_cpu *c)
{
    if (c->pc & 1)
        address_error(c, c->pc, false, true);
    uint16_t v = c->bus.read16(c->bus.ctx, am(c, c->pc));
    c->pc += 2;
    return v;
}
static uint32_t fl(struct m68k_cpu *c)
{
    uint32_t hi = fw(c);
    return hi << 16 | fw(c);
}

static void push16(struct m68k_cpu *c, uint32_t v) { c->a[7] -= 2; ww(c, c->a[7], v); }
static void push32(struct m68k_cpu *c, uint32_t v) { c->a[7] -= 4; wl(c, c->a[7], v); }
static uint16_t pop16(struct m68k_cpu *c) { uint16_t v = rw(c, c->a[7]); c->a[7] += 2; return v; }
static uint32_t pop32(struct m68k_cpu *c) { uint32_t v = rl(c, c->a[7]); c->a[7] += 4; return v; }

/* ---- status register and stacks ---- */
static uint16_t sr_mask(const struct m68k_cpu *c) { return is020(c) ? 0xf71f : 0xa71f; }

uint16_t m68k_get_sr(const struct m68k_cpu *c)
{
    return (uint16_t)((c->sr & 0xff00) | c->x << 4 | c->n << 3 | c->z << 2 | c->v << 1 | c->c);
}

static uint32_t *stack_slot(struct m68k_cpu *c, uint16_t sr)
{
    if (!(sr & M68K_SR_S))
        return &c->usp;
    return (sr & M68K_SR_M) && is020(c) ? &c->msp : &c->isp;
}

void m68k_set_sr(struct m68k_cpu *c, uint16_t sr)
{
    sr &= sr_mask(c);
    *stack_slot(c, c->sr) = c->a[7];
    c->sr = sr & 0xff00;
    c->x = (sr >> 4) & 1;
    c->n = (sr >> 3) & 1;
    c->z = (sr >> 2) & 1;
    c->v = (sr >> 1) & 1;
    c->c = sr & 1;
    c->a[7] = *stack_slot(c, c->sr);
}

static void set_ccr(struct m68k_cpu *c, uint32_t v)
{
    c->x = (v >> 4) & 1;
    c->n = (v >> 3) & 1;
    c->z = (v >> 2) & 1;
    c->v = (v >> 1) & 1;
    c->c = v & 1;
}

uint32_t m68k_get_usp(const struct m68k_cpu *c) { return c->sr & M68K_SR_S ? c->usp : c->a[7]; }
uint32_t m68k_get_ssp(const struct m68k_cpu *c)
{
    if (!(c->sr & M68K_SR_S))
        return (c->sr & M68K_SR_M) && is020(c) ? c->msp : c->isp;
    return c->a[7];
}

static bool line_f_040(struct m68k_cpu *c, uint16_t op);
static void need_super(struct m68k_cpu *c)
{
    if (!(c->sr & M68K_SR_S))
        privilege(c);
}

/* ---- condition codes ---- */
static bool cond(const struct m68k_cpu *c, int cc)
{
    switch (cc & 15) {
    case 0: return true;
    case 1: return false;
    case 2: return !c->c && !c->z;
    case 3: return c->c || c->z;
    case 4: return !c->c;
    case 5: return c->c;
    case 6: return !c->z;
    case 7: return c->z;
    case 8: return !c->v;
    case 9: return c->v;
    case 10: return !c->n;
    case 11: return c->n;
    case 12: return c->n == c->v;
    case 13: return c->n != c->v;
    case 14: return !c->z && c->n == c->v;
    default: return c->z || c->n != c->v;
    }
}

static void set_nz(struct m68k_cpu *c, uint32_t r, int sz)
{
    r &= size_mask(sz);
    c->n = (r & size_msb(sz)) != 0;
    c->z = r == 0;
}
static void logic_flags(struct m68k_cpu *c, uint32_t r, int sz)
{
    set_nz(c, r, sz);
    c->v = c->c = 0;
}

static uint32_t do_add(struct m68k_cpu *c, uint32_t s, uint32_t d, int sz, int xin, bool extend)
{
    uint32_t m = size_mask(sz), msb = size_msb(sz);
    uint64_t r64 = (uint64_t)(s & m) + (d & m) + (uint64_t)xin;
    uint32_t r = (uint32_t)r64 & m;
    c->c = c->x = (uint8_t)((r64 >> (8 * sz)) & 1);
    c->v = ((s ^ r) & (d ^ r) & msb) != 0;
    c->n = (r & msb) != 0;
    if (extend) {
        if (r)
            c->z = 0;
    } else {
        c->z = r == 0;
    }
    return r;
}

static uint32_t do_sub(struct m68k_cpu *c, uint32_t s, uint32_t d, int sz, int xin, bool extend)
{
    uint32_t m = size_mask(sz), msb = size_msb(sz);
    uint64_t r64 = (uint64_t)(d & m) - (s & m) - (uint64_t)xin;
    uint32_t r = (uint32_t)r64 & m;
    c->c = c->x = (uint8_t)((r64 >> (8 * sz)) & 1);
    c->v = ((s ^ d) & (r ^ d) & msb) != 0;
    c->n = (r & msb) != 0;
    if (extend) {
        if (r)
            c->z = 0;
    } else {
        c->z = r == 0;
    }
    return r;
}

static void do_cmp(struct m68k_cpu *c, uint32_t s, uint32_t d, int sz)
{
    uint8_t x = c->x;
    do_sub(c, s, d, sz, 0, false);
    c->x = x;
}

/* ---- effective addresses ---- */
enum { K_DREG, K_AREG, K_MEM, K_IMM };
struct ea {
    int kind, reg;
    uint32_t addr;              /* K_MEM */
    uint32_t imm;               /* K_IMM */
};

/* Addressing mode classes (a bit per mode, mode 7 split by register). */
enum {
    M_DN = 1 << 0, M_AN = 1 << 1, M_AI = 1 << 2, M_PI = 1 << 3, M_PD = 1 << 4, M_DI = 1 << 5, M_IX = 1 << 6,
    M_AW = 1 << 7, M_AL = 1 << 8, M_PCD = 1 << 9, M_PCX = 1 << 10, M_IM = 1 << 11,
    M_ALL = 0xfff,
    M_DATA = M_ALL & ~M_AN,
    M_MEMORY = M_ALL & ~(M_DN | M_AN),
    M_CTRL = M_AI | M_DI | M_IX | M_AW | M_AL | M_PCD | M_PCX,
    M_ALT = M_DN | M_AN | M_AI | M_PI | M_PD | M_DI | M_IX | M_AW | M_AL,
    M_DALT = M_ALT & ~M_AN,
    M_MALT = M_ALT & ~(M_DN | M_AN),
    M_CALT = M_CTRL & M_ALT,
};

static int mode_bit(int mode, int reg)
{
    if (mode < 7)
        return 1 << mode;
    return reg <= 4 ? 1 << (7 + reg) : 0;
}
static void need_mode(struct m68k_cpu *c, int mode, int reg, unsigned allowed)
{
    if (!(mode_bit(mode, reg) & allowed))
        illegal(c);
}

static uint32_t index_reg(const struct m68k_cpu *c, uint16_t ext)
{
    int r = (ext >> 12) & 7;
    uint32_t v = ext & 0x8000 ? c->a[r] : c->d[r];
    if (!(ext & 0x800))
        v = (uint32_t)(int32_t)(int16_t)v;
    if (is020(c))
        v <<= (ext >> 9) & 3;
    return v;
}

/* (d8,base,Xn) and, on the 68020, the full extension word formats;
 * `base` is An, or for PC-relative modes the extension word's address. */
static uint32_t indexed(struct m68k_cpu *c, uint32_t base)
{
    uint16_t ext = fw(c);
    if (!is020(c) && (ext & 0x700))
        c->notes |= M68K_NOTE_INDEX_BITS;
    if (!is020(c) || !(ext & 0x100))
        return base + (uint32_t)(int32_t)(int8_t)ext + index_reg(c, ext);
    /* full format */
    bool bs = ext & 0x80, is = ext & 0x40;
    int bdsz = (ext >> 4) & 3, iis = ext & 7;
    if ((ext & 8) || bdsz == 0 || (is && iis > 3) || (!is && iis == 4))
        illegal(c);
    uint32_t bd = bdsz == 2 ? (uint32_t)(int32_t)(int16_t)fw(c) : bdsz == 3 ? fl(c) : 0;
    uint32_t od = (iis & 3) == 2 ? (uint32_t)(int32_t)(int16_t)fw(c) : (iis & 3) == 3 ? fl(c) : 0;
    uint32_t b = bs ? 0 : base;
    uint32_t x = is ? 0 : index_reg(c, ext);
    if (iis == 0)
        return b + bd + x;
    if (!is && iis < 4)
        return rl(c, b + bd + x) + od;          /* pre-indexed */
    if (!is)
        return rl(c, b + bd) + x + od;          /* post-indexed */
    return rl(c, b + bd) + od;                  /* memory indirect, no index */
}

static void ea_decode(struct m68k_cpu *c, int mode, int reg, int sz, struct ea *e)
{
    e->reg = reg;
    switch (mode) {
    case 0: e->kind = K_DREG; return;
    case 1: e->kind = K_AREG; return;
    case 2: e->kind = K_MEM; e->addr = c->a[reg]; return;
    case 3:
        e->kind = K_MEM;
        e->addr = c->a[reg];
        c->a[reg] += reg == 7 && sz == B ? 2 : (uint32_t)sz;
        return;
    case 4:
        e->kind = K_MEM;
        c->a[reg] -= reg == 7 && sz == B ? 2 : (uint32_t)sz;
        e->addr = c->a[reg];
        return;
    case 5: {
        e->kind = K_MEM;
        uint32_t d = (uint32_t)(int32_t)(int16_t)fw(c);
        e->addr = c->a[reg] + d;
        return;
    }
    case 6: e->kind = K_MEM; e->addr = indexed(c, c->a[reg]); return;
    default:
        break;
    }
    e->kind = K_MEM;
    switch (reg) {
    case 0: e->addr = (uint32_t)(int32_t)(int16_t)fw(c); return;
    case 1: e->addr = fl(c); return;
    case 2: {
        uint32_t base = c->pc;
        e->addr = base + (uint32_t)(int32_t)(int16_t)fw(c);
        return;
    }
    case 3: e->addr = indexed(c, c->pc); return;
    case 4:
        e->kind = K_IMM;
        e->imm = sz == B ? fw(c) & 0xff : sz == W ? fw(c) : fl(c);
        return;
    default:
        illegal(c);
    }
}

static uint32_t ea_get(struct m68k_cpu *c, const struct ea *e, int sz)
{
    switch (e->kind) {
    case K_DREG: return c->d[e->reg] & size_mask(sz);
    case K_AREG: return c->a[e->reg] & size_mask(sz);
    case K_MEM: return rsz(c, e->addr, sz);
    default: return e->imm;
    }
}

static void ea_put(struct m68k_cpu *c, const struct ea *e, int sz, uint32_t v)
{
    uint32_t m = size_mask(sz);
    switch (e->kind) {
    case K_DREG: c->d[e->reg] = (c->d[e->reg] & ~m) | (v & m); break;
    case K_AREG: c->a[e->reg] = v; break;
    case K_MEM: wsz(c, e->addr, sz, v); break;
    default: break;
    }
}

/* Decode, check the mode is allowed, and read. */
static uint32_t read_ea(struct m68k_cpu *c, int mode, int reg, int sz, unsigned allowed, struct ea *e)
{
    need_mode(c, mode, reg, allowed);
    ea_decode(c, mode, reg, sz, e);
    return ea_get(c, e, sz);
}

/* The address of a control mode (LEA, PEA, JMP, JSR, MOVEM, bit fields ...). */
static uint32_t ctrl_addr(struct m68k_cpu *c, int mode, int reg, unsigned allowed)
{
    struct ea e;
    need_mode(c, mode, reg, allowed);
    ea_decode(c, mode, reg, L, &e);
    return e.addr;
}

static int size_of(int bits)            /* the usual 00/01/10 size field */
{
    return bits == 0 ? B : bits == 1 ? W : bits == 2 ? L : 0;
}

/* ---- the instructions, by line ---- */

/* Shifts and rotates: type 0 AS, 1 LS, 2 ROX, 3 RO. */
static uint32_t shift(struct m68k_cpu *c, int type, bool left, uint32_t v, int count, int sz)
{
    uint32_t m = size_mask(sz), msb = size_msb(sz);
    v &= m;
    c->v = 0;
    if (count == 0) {
        c->c = type == 2 ? c->x : 0;
        set_nz(c, v, sz);
        return v;
    }
    uint8_t carry = 0;
    for (int i = 0; i < count; i++) {
        if (left) {
            carry = (v & msb) != 0;
            uint32_t nv = (v << 1) & m;
            if (type == 2)
                nv |= c->x;
            else if (type == 3)
                nv |= carry;
            if (type == 0 && ((nv ^ v) & msb))
                c->v = 1;
            v = nv;
        } else {
            carry = v & 1;
            uint32_t nv = v >> 1;
            if (type == 0)
                nv |= v & msb;
            else if (type == 2)
                nv |= c->x ? msb : 0;
            else if (type == 3)
                nv |= carry ? msb : 0;
            v = nv;
        }
        if (type == 2)
            c->x = carry;
    }
    c->c = carry;
    if (type < 2)
        c->x = carry;
    set_nz(c, v, sz);
    return v;
}

/* Bit fields (68020). */
static void op_bitfield(struct m68k_cpu *c, int op, int mode, int reg)
{
    uint16_t ext = fw(c);
    int32_t offset = ext & 0x800 ? (int32_t)c->d[(ext >> 6) & 7] : (ext >> 6) & 31;
    int width = ext & 0x20 ? (int)(c->d[ext & 7] & 31) : ext & 31;
    if (width == 0)
        width = 32;
    int dn = (ext >> 12) & 7;
    bool writes = op == 2 || op == 4 || op == 6 || op == 7;
    uint32_t wmask = width == 32 ? 0xffffffffu : (1u << width) - 1;
    uint32_t field, nf = 0;

    if (mode == 0) {
        uint32_t full = c->d[reg];
        int off = offset & 31;
        uint32_t rot = off ? (full << off) | (full >> (32 - off)) : full;
        field = rot >> (32 - width);
        if (width == 32)
            field = rot;
        if (op == 7)
            nf = c->d[dn] & wmask;
        else
            nf = op == 2 ? ~field & wmask : op == 4 ? 0 : wmask;
        if (writes) {
            uint32_t fm = width == 32 ? 0xffffffffu : wmask << (32 - width);
            uint32_t nrot = (rot & ~fm) | (width == 32 ? nf : nf << (32 - width));
            c->d[reg] = off ? (nrot >> off) | (nrot << (32 - off)) : nrot;
        }
    } else {
        uint32_t addr = ctrl_addr(c, mode, reg, writes ? M_CALT : M_CTRL);
        addr += (uint32_t)(offset >> 3);       /* arithmetic: negative offsets go back */
        int bo = offset & 7;
        int nbytes = (bo + width + 7) / 8;
        uint64_t v = 0;
        for (int i = 0; i < nbytes; i++)
            v = v << 8 | rb(c, addr + (uint32_t)i);
        int shift_r = nbytes * 8 - bo - width;
        field = (uint32_t)(v >> shift_r) & wmask;
        if (op == 7)
            nf = c->d[dn] & wmask;
        else
            nf = op == 2 ? ~field & wmask : op == 4 ? 0 : wmask;
        if (writes) {
            uint64_t fm = (uint64_t)wmask << shift_r;
            v = (v & ~fm) | ((uint64_t)nf << shift_r);
            for (int i = nbytes - 1; i >= 0; i--) {
                wb(c, addr + (uint32_t)i, (uint32_t)v & 0xff);
                v >>= 8;
            }
        }
    }
    uint32_t flagv = op == 7 ? nf : field;
    c->n = (flagv >> (width - 1)) & 1;
    c->z = flagv == 0;
    c->v = c->c = 0;
    switch (op) {
    case 1: c->d[dn] = field; break;                                     /* BFEXTU */
    case 3: c->d[dn] = width == 32 ? field : (field ^ (1u << (width - 1))) - (1u << (width - 1)); break;
    case 5: {                                                            /* BFFFO */
        int i = 0;
        while (i < width && !((field >> (width - 1 - i)) & 1))
            i++;
        /* in a data register the offset counts modulo 32 (as QEMU has it; the manuals don't say) */
        c->d[dn] = (uint32_t)(mode == 0 ? offset & 31 : offset) + (uint32_t)i;
        break;
    }
    default: break;
    }
}

static void line_e(struct m68k_cpu *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    if ((op & 0xc0) == 0xc0) {
        if (op & 0x800) {                                   /* bit fields */
            if (!is020(c))
                illegal(c);
            int bf = (op >> 8) & 7;
            unsigned ok = bf == 0 || bf == 1 || bf == 3 || bf == 5 ? M_DN | M_CTRL : M_DN | M_CALT;
            need_mode(c, mode, reg, ok);
            op_bitfield(c, bf, mode, reg);
            return;
        }
        /* memory: one bit, word */
        struct ea e;
        uint32_t v = read_ea(c, mode, reg, W, M_MALT, &e);
        ea_put(c, &e, W, shift(c, (op >> 9) & 3, op & 0x100, v, 1, W));
        return;
    }
    int sz = size_of((op >> 6) & 3);
    int cnt = (op >> 9) & 7;
    int count = op & 0x20 ? (int)(c->d[cnt] & 63) : cnt ? cnt : 8;
    int type = (op >> 3) & 3;
    uint32_t r = shift(c, type, op & 0x100, c->d[reg], count, sz);
    uint32_t m = size_mask(sz);
    c->d[reg] = (c->d[reg] & ~m) | r;
}

/* MOVEM */
static void op_movem(struct m68k_cpu *c, uint16_t op)
{
    bool to_regs = op & 0x400;
    int sz = op & 0x40 ? L : W;
    int mode = (op >> 3) & 7, reg = op & 7;
    uint16_t mask = fw(c);
    if (to_regs) {
        need_mode(c, mode, reg, M_CTRL | M_PI);
        uint32_t addr;
        if (mode == 3) {
            addr = c->a[reg];
        } else {
            struct ea e;
            ea_decode(c, mode, reg, sz, &e);
            addr = e.addr;
        }
        for (int i = 0; i < 16; i++) {
            if (!(mask & (1 << i)))
                continue;
            uint32_t v = sz == W ? sext(rw(c, addr), W) : rl(c, addr);
            if (i < 8)
                c->d[i] = v;
            else
                c->a[i - 8] = v;
            addr += (uint32_t)sz;
        }
        if (mode == 3)
            c->a[reg] = addr;
        return;
    }
    need_mode(c, mode, reg, M_CALT | M_PD);
    if (mode == 4) {
        uint32_t start = c->a[reg];
        uint32_t addr = start;
        for (int i = 0; i < 16; i++) {          /* bit 0 is A7, bit 15 D0 */
            if (!(mask & (1 << i)))
                continue;
            int r = 15 - i;
            uint32_t v = r < 8 ? c->d[r] : c->a[r - 8];
            if (r - 8 == reg)
                v = is020(c) ? start - (uint32_t)sz : start;
            addr -= (uint32_t)sz;
            wsz(c, addr, sz, v);
        }
        c->a[reg] = addr;
        return;
    }
    struct ea e;
    ea_decode(c, mode, reg, sz, &e);
    uint32_t addr = e.addr;
    for (int i = 0; i < 16; i++) {
        if (!(mask & (1 << i)))
            continue;
        wsz(c, addr, sz, i < 8 ? c->d[i] : c->a[i - 8]);
        addr += (uint32_t)sz;
    }
}

static void do_rte(struct m68k_cpu *c)
{
    need_super(c);
    for (;;) {
        uint32_t sp = c->a[7];
        uint16_t nsr = rw(c, sp);
        uint32_t npc = rl(c, sp + 2);
        uint32_t size = 6;
        int fmt = 0;
        if (is020(c)) {
            fmt = rw(c, sp + 6) >> 12;
            static const uint8_t extra[16] = { 2, 2, 6, 0xff, 0xff, 0xff, 0xff, 0xff,
                                               0xff, 14, 26, 86, 0xff, 0xff, 0xff, 0xff };
            if (extra[fmt] == 0xff)
                raise_ex(c, M68K_VEC_FORMAT, EX_PLAIN, c->insn_pc);
            size += extra[fmt];
        }
        c->a[7] = sp + size;
        m68k_set_sr(c, nsr);
        c->pc = npc;
        if (fmt != 1 || !(c->sr & M68K_SR_S))
            return;
        /* a throwaway frame: the real one is on the stack just selected */
    }
}

static uint32_t *ctl_reg(struct m68k_cpu *c, int r, uint32_t *tmp)
{
    switch (r) {
    case 0x000: return &c->sfc;
    case 0x001: return &c->dfc;
    case 0x800: return &c->usp;
    case 0x801: return &c->vbr;
    default: break;
    }
    if (!is020(c))
        return 0;
    if (is040(c)) {
        switch (r) {
        case 0x003: return &c->tc;
        case 0x004: return &c->itt[0];
        case 0x005: return &c->itt[1];
        case 0x006: return &c->dtt[0];
        case 0x007: return &c->dtt[1];
        case 0x805: return &c->mmusr;
        case 0x806: return &c->urp;
        case 0x807: return &c->srp;
        case 0x802: return 0;                       /* no CAAR on the 68040 */
        default: break;
        }
    }
    switch (r) {
    case 0x002: return &c->cacr;
    case 0x802: return &c->caar;
    case 0x803:
        if (c->sr & M68K_SR_M)
            return &c->a[7];
        return &c->msp;
    case 0x804:
        if (!(c->sr & M68K_SR_M))
            return &c->a[7];
        return &c->isp;
    default: (void)tmp; return 0;
    }
}

static void line_4(struct m68k_cpu *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    struct ea e;

    switch (op) {
    case 0x4afc: illegal(c);
    case 0x4e70: need_super(c); return;                    /* RESET: no devices to reset */
    case 0x4e71: return;                                    /* NOP */
    case 0x4e72: {                                          /* STOP */
        need_super(c);
        uint16_t v = fw(c);
        m68k_set_sr(c, v);
        c->stopped = true;
        return;
    }
    case 0x4e73: do_rte(c); return;
    case 0x4e74: {                                          /* RTD */
        if (!is020(c))
            illegal(c);
        int16_t d = (int16_t)fw(c);
        c->pc = pop32(c);
        c->a[7] += (uint32_t)(int32_t)d;
        return;
    }
    case 0x4e75: c->pc = pop32(c); return;                  /* RTS */
    case 0x4e76:                                            /* TRAPV */
        if (c->v)
            trap2(c, M68K_VEC_TRAPV);
        return;
    case 0x4e77: {                                          /* RTR */
        uint16_t ccr = pop16(c);
        set_ccr(c, ccr);
        c->pc = pop32(c);
        return;
    }
    case 0x4e7a:
    case 0x4e7b: {                                          /* MOVEC */
        if (!is020(c))
            illegal(c);
        need_super(c);
        uint16_t ext = fw(c);
        uint32_t tmp, *cr = ctl_reg(c, ext & 0xfff, &tmp);
        if (!cr)
            illegal(c);
        uint32_t *rn = ext & 0x8000 ? &c->a[(ext >> 12) & 7] : &c->d[(ext >> 12) & 7];
        if (op & 1) {
            *cr = *rn;
            if (cr == &c->cacr)
                c->cacr &= is040(c) ? 0x80008000u : 0x0f;  /* the 68040's DE and IE; the 68020's four */
            else if (cr == &c->tc)
                c->tc &= 0xc000;
            else if (cr == &c->mmusr)
                c->mmusr &= 0xfffff3ffu;
        } else {
            *rn = *cr;
        }
        return;
    }
    default: break;
    }

    if ((op & 0xfff0) == 0x4e40) {                          /* TRAP #n */
        raise_ex(c, M68K_VEC_TRAP + (op & 15), EX_PLAIN, c->pc);
    }
    if ((op & 0xfff8) == 0x4e50) {                          /* LINK.W */
        int16_t d = (int16_t)fw(c);
        push32(c, reg == 7 ? c->a[7] - 4 : c->a[reg]);
        c->a[reg] = c->a[7];
        c->a[7] += (uint32_t)(int32_t)d;
        return;
    }
    if ((op & 0xfff8) == 0x4808) {                          /* LINK.L */
        if (!is020(c))
            illegal(c);
        uint32_t d = fl(c);
        push32(c, reg == 7 ? c->a[7] - 4 : c->a[reg]);
        c->a[reg] = c->a[7];
        c->a[7] += d;
        return;
    }
    if ((op & 0xfff8) == 0x4e58) {                          /* UNLK */
        c->a[7] = c->a[reg];
        uint32_t v = rl(c, c->a[7]);
        c->a[7] += 4;
        c->a[reg] = v;
        return;
    }
    if ((op & 0xfff0) == 0x4e60) {                          /* MOVE An,USP / USP,An */
        need_super(c);
        if (op & 8)
            c->a[reg] = c->usp;
        else
            c->usp = c->a[reg];
        return;
    }
    if ((op & 0xffc0) == 0x4e80) {                          /* JSR */
        uint32_t t = ctrl_addr(c, mode, reg, M_CTRL);
        push32(c, c->pc);
        c->pc = t;
        return;
    }
    if ((op & 0xffc0) == 0x4ec0) {                          /* JMP */
        c->pc = ctrl_addr(c, mode, reg, M_CTRL);
        return;
    }
    if ((op & 0xfff8) == 0x4840) {                          /* SWAP */
        uint32_t v = c->d[reg];
        v = v << 16 | v >> 16;
        c->d[reg] = v;
        logic_flags(c, v, L);
        return;
    }
    if ((op & 0xfff8) == 0x4848)                            /* BKPT: no debugger */
        illegal(c);
    if ((op & 0xffc0) == 0x4840) {                          /* PEA */
        uint32_t a = ctrl_addr(c, mode, reg, M_CTRL);
        push32(c, a);
        return;
    }
    if ((op & 0xffb8) == 0x4880) {                         /* EXT.W, EXT.L */
        if (op & 0x40) {
            c->d[reg] = sext(c->d[reg], W);
            logic_flags(c, c->d[reg], L);
        } else {
            uint32_t v = sext(c->d[reg], B) & 0xffff;
            c->d[reg] = (c->d[reg] & 0xffff0000u) | v;
            logic_flags(c, v, W);
        }
        return;
    }
    if ((op & 0xfff8) == 0x49c0) {                          /* EXTB.L */
        if (!is020(c))
            illegal(c);
        c->d[reg] = sext(c->d[reg], B);
        logic_flags(c, c->d[reg], L);
        return;
    }
    if ((op & 0xfb80) == 0x4880) {                          /* MOVEM */
        op_movem(c, op);
        return;
    }
    if ((op & 0xffc0) == 0x4c00 || (op & 0xffc0) == 0x4c40) {  /* MULx.L, DIVx.L */
        if (!is020(c))
            illegal(c);
        uint16_t ext = fw(c);
        uint32_t s = read_ea(c, mode, reg, L, M_DATA, &e);
        bool sgn = ext & 0x800, quad = ext & 0x400;
        int dl = (ext >> 12) & 7, dh = ext & 7;
        if (!(op & 0x40)) {
            uint64_t r;
            if (sgn)
                r = (uint64_t)((int64_t)(int32_t)c->d[dl] * (int64_t)(int32_t)s);
            else
                r = (uint64_t)c->d[dl] * s;
            c->c = 0;
            if (quad) {
                c->d[dl] = (uint32_t)r;
                c->d[dh] = (uint32_t)(r >> 32);
                c->n = (r >> 63) & 1;
                c->z = r == 0;
                c->v = 0;
            } else {
                c->d[dl] = (uint32_t)r;
                c->n = (r >> 31) & 1;
                c->z = (uint32_t)r == 0;
                c->v = sgn ? (int64_t)r != (int64_t)(int32_t)r : (r >> 32) != 0;
            }
            return;
        }
        int dq = dl, dr = dh;
        if (s == 0) {
            c->c = 0;
            trap2(c, M68K_VEC_ZERO_DIVIDE);
        }
        c->c = 0;
        if (sgn) {
            int64_t dividend = quad ? (int64_t)((uint64_t)c->d[dr] << 32 | c->d[dq]) : (int64_t)(int32_t)c->d[dq];
            int64_t divisor = (int32_t)s;
            if (dividend == INT64_MIN && divisor == -1) {
                c->v = 1;
                return;
            }
            int64_t q = dividend / divisor, r = dividend % divisor;
            if (q != (int64_t)(int32_t)q) {
                c->v = 1;
                return;
            }
            c->v = 0;
            c->n = q < 0;
            c->z = q == 0;
            if (dr != dq || quad)
                c->d[dr] = (uint32_t)r;
            c->d[dq] = (uint32_t)q;
        } else {
            uint64_t dividend = quad ? (uint64_t)c->d[dr] << 32 | c->d[dq] : c->d[dq];
            uint64_t q = dividend / s, r = dividend % s;
            if (q > 0xffffffffu) {
                c->v = 1;
                return;
            }
            c->v = 0;
            c->n = (q >> 31) & 1;
            c->z = q == 0;
            if (dr != dq || quad)
                c->d[dr] = (uint32_t)r;
            c->d[dq] = (uint32_t)q;
        }
        return;
    }
    if ((op & 0xf1c0) == 0x41c0) {                          /* LEA */
        c->a[(op >> 9) & 7] = ctrl_addr(c, mode, reg, M_CTRL);
        return;
    }
    if ((op & 0xf140) == 0x4100) {                          /* CHK.W (11), CHK.L (10) */
        int sz = op & 0x80 ? W : L;
        if (sz == L && !is020(c))
            illegal(c);
        uint32_t bound = read_ea(c, mode, reg, sz, M_DATA, &e);
        int32_t v = (int32_t)sext(c->d[(op >> 9) & 7], sz), b = (int32_t)sext(bound, sz);
        c->z = (c->d[(op >> 9) & 7] & size_mask(sz)) == 0;    /* undefined; as the 68020 */
        c->v = c->c = 0;
        if (v < 0) {
            c->n = 1;
            trap2(c, M68K_VEC_CHK);
        }
        if (v > b) {
            c->n = 0;
            trap2(c, M68K_VEC_CHK);
        }
        return;
    }

    int sz = size_of((op >> 6) & 3);
    switch (op & 0xff00) {
    case 0x4000:                                            /* NEGX, MOVE from SR */
        if (!sz) {
            need_mode(c, mode, reg, M_DALT);     /* an invalid encoding is illegal in any state */
            if (is020(c))
                need_super(c);
            ea_decode(c, mode, reg, W, &e);
            ea_put(c, &e, W, m68k_get_sr(c));
            return;
        } else {
            uint32_t v = read_ea(c, mode, reg, sz, M_DALT, &e);
            ea_put(c, &e, sz, do_sub(c, v, 0, sz, c->x, true));
            return;
        }
    case 0x4200:                                            /* CLR, MOVE from CCR */
        if (!sz) {
            if (!is020(c))
                illegal(c);
            need_mode(c, mode, reg, M_DALT);
            ea_decode(c, mode, reg, W, &e);
            ea_put(c, &e, W, m68k_get_sr(c) & 0xff);
            return;
        }
        need_mode(c, mode, reg, M_DALT);
        ea_decode(c, mode, reg, sz, &e);
        if (!is020(c) && e.kind == K_MEM)
            (void)ea_get(c, &e, sz);                        /* the 68000 reads before it clears */
        ea_put(c, &e, sz, 0);
        c->n = c->v = c->c = 0;
        c->z = 1;
        return;
    case 0x4400:                                            /* NEG, MOVE to CCR */
        if (!sz) {
            uint32_t v = read_ea(c, mode, reg, W, M_DATA, &e);
            set_ccr(c, v);
            return;
        } else {
            uint32_t v = read_ea(c, mode, reg, sz, M_DALT, &e);
            ea_put(c, &e, sz, do_sub(c, v, 0, sz, 0, false));
            return;
        }
    case 0x4600:                                            /* NOT, MOVE to SR */
        if (!sz) {
            need_mode(c, mode, reg, M_DATA);
            need_super(c);
            uint32_t v = read_ea(c, mode, reg, W, M_DATA, &e);
            m68k_set_sr(c, (uint16_t)v);
            return;
        } else {
            uint32_t v = ~read_ea(c, mode, reg, sz, M_DALT, &e);
            ea_put(c, &e, sz, v);
            logic_flags(c, v, sz);
            return;
        }
    case 0x4800:                                            /* NBCD (size 00) */
        if (((op >> 6) & 3) == 0) {
            uint32_t v = read_ea(c, mode, reg, B, M_DALT, &e);
            uint32_t r = 0u - (v & 0x0f) - c->x;
            if (r > 9)
                r -= 6;
            r += 0u - (v & 0xf0);
            c->c = c->x = r > 0x99;
            if (c->c)
                r += 0xa0;
            r &= 0xff;
            c->n = (r >> 7) & 1;
            c->v = 0;
            if (r)
                c->z = 0;
            ea_put(c, &e, B, r);
            return;
        }
        break;
    case 0x4a00:                                            /* TST, TAS */
        if (!sz) {
            uint32_t v = read_ea(c, mode, reg, B, M_DALT, &e);
            logic_flags(c, v, B);
            ea_put(c, &e, B, v | 0x80);
            return;
        } else {
            unsigned ok = is020(c) ? (sz == B ? M_DATA : M_ALL) : M_DALT;
            uint32_t v = read_ea(c, mode, reg, sz, ok, &e);
            logic_flags(c, v, sz);
            return;
        }
    default: break;
    }
    illegal(c);
}

/* line 0: immediates, bit operations, MOVEP, CAS, CMP2/CHK2 */
static void op_bit(struct m68k_cpu *c, int kind, uint32_t bit, int mode, int reg)
{
    struct ea e;
    unsigned ok = kind == 0 ? M_DATA : M_DALT;
    if (mode == 0) {
        need_mode(c, mode, reg, ok);
        bit &= 31;
        uint32_t v = c->d[reg];
        c->z = !((v >> bit) & 1);
        if (kind == 1) v ^= 1u << bit;
        else if (kind == 2) v &= ~(1u << bit);
        else if (kind == 3) v |= 1u << bit;
        c->d[reg] = v;
        return;
    }
    uint32_t v = read_ea(c, mode, reg, B, ok, &e);
    bit &= 7;
    c->z = !((v >> bit) & 1);
    if (kind == 0)
        return;
    if (kind == 1) v ^= 1u << bit;
    else if (kind == 2) v &= ~(1u << bit);
    else v |= 1u << bit;
    ea_put(c, &e, B, v);
}

static void op_cmp2(struct m68k_cpu *c, int sz, int mode, int reg)
{
    uint16_t ext = fw(c);
    uint32_t a = ctrl_addr(c, mode, reg, M_CTRL);
    int32_t lo = (int32_t)sext(rsz(c, a, sz), sz), hi = (int32_t)sext(rsz(c, a + (uint32_t)sz, sz), sz);
    int r = (ext >> 12) & 7;
    int32_t v = ext & 0x8000 ? (int32_t)c->a[r] : (int32_t)sext(c->d[r], sz);
    c->z = v == lo || v == hi;
    c->c = lo <= hi ? (v < lo || v > hi) : (v > hi && v < lo);
    if (c->c && (ext & 0x800))
        trap2(c, M68K_VEC_CHK);
}

static void op_cas(struct m68k_cpu *c, int sz, int mode, int reg)
{
    uint16_t ext = fw(c);
    struct ea e;
    uint32_t d = read_ea(c, mode, reg, sz, M_MALT, &e);
    int dc = ext & 7, du = (ext >> 6) & 7;
    do_cmp(c, c->d[dc], d, sz);
    if (c->z) {
        ea_put(c, &e, sz, c->d[du]);
    } else {
        uint32_t m = size_mask(sz);
        c->d[dc] = (c->d[dc] & ~m) | (d & m);
    }
}

static void op_cas2(struct m68k_cpu *c, int sz)
{
    uint16_t e1 = fw(c), e2 = fw(c);
    uint32_t r1 = e1 & 0x8000 ? c->a[(e1 >> 12) & 7] : c->d[(e1 >> 12) & 7];
    uint32_t r2 = e2 & 0x8000 ? c->a[(e2 >> 12) & 7] : c->d[(e2 >> 12) & 7];
    uint32_t v1 = rsz(c, r1, sz), v2 = rsz(c, r2, sz);
    int dc1 = e1 & 7, dc2 = e2 & 7, du1 = (e1 >> 6) & 7, du2 = (e2 >> 6) & 7;
    do_cmp(c, c->d[dc1], v1, sz);
    if (c->z) {
        do_cmp(c, c->d[dc2], v2, sz);
        if (c->z) {
            wsz(c, r1, sz, c->d[du1]);
            wsz(c, r2, sz, c->d[du2]);
            return;
        }
    }
    uint32_t m = size_mask(sz);
    c->d[dc1] = (c->d[dc1] & ~m) | (v1 & m);
    c->d[dc2] = (c->d[dc2] & ~m) | (v2 & m);
}

static void line_0(struct m68k_cpu *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    struct ea e;

    if (op & 0x100) {
        if (mode == 1) {                                    /* MOVEP */
            uint32_t a = c->a[reg] + (uint32_t)(int32_t)(int16_t)fw(c);
            int dn = (op >> 9) & 7;
            switch ((op >> 6) & 3) {
            case 0: c->d[dn] = (c->d[dn] & 0xffff0000u) | (uint32_t)rb(c, a) << 8 | rb(c, a + 2); break;
            case 1:
                c->d[dn] = (uint32_t)rb(c, a) << 24 | (uint32_t)rb(c, a + 2) << 16 | (uint32_t)rb(c, a + 4) << 8 |
                           rb(c, a + 6);
                break;
            case 2: wb(c, a, c->d[dn] >> 8); wb(c, a + 2, c->d[dn]); break;
            default:
                wb(c, a, c->d[dn] >> 24); wb(c, a + 2, c->d[dn] >> 16);
                wb(c, a + 4, c->d[dn] >> 8); wb(c, a + 6, c->d[dn]);
                break;
            }
            return;
        }
        int kind = (op >> 6) & 3;
        if (kind == 0 && mode == 7 && reg == 4) {           /* BTST Dn,#imm */
            uint32_t v = fw(c) & 0xff;
            c->z = !((v >> (c->d[(op >> 9) & 7] & 7)) & 1);
            return;
        }
        op_bit(c, kind, c->d[(op >> 9) & 7], mode, reg);
        return;
    }

    int which = (op >> 9) & 7;
    if (which == 4) {                                       /* static bit operations */
        int kind = (op >> 6) & 3;
        uint32_t bit = fw(c) & 0xff;
        if (mode == 7 && reg == 4)
            illegal(c);
        op_bit(c, kind, bit, mode, reg);
        return;
    }
    int szbits = (op >> 6) & 3;
    if (szbits == 3) {
        if (!is020(c))
            illegal(c);
        if (op == 0x0cfc || op == 0x0efc) {
            op_cas2(c, op == 0x0cfc ? W : L);
            return;
        }
        if (which <= 2 && !(op & 0x800)) {
            op_cmp2(c, which == 0 ? B : which == 1 ? W : L, mode, reg);
            return;
        }
        if (which >= 5) {
            op_cas(c, which == 5 ? B : which == 6 ? W : L, mode, reg);
            return;
        }
        illegal(c);                                         /* CALLM/RTM: not provided */
    }
    int sz = size_of(szbits);
    if (which == 7) {                                       /* MOVES */
        if (!is020(c))
            illegal(c);
        need_mode(c, mode, reg, M_MALT);
        need_super(c);
        uint16_t ext = fw(c);
        ea_decode(c, mode, reg, sz, &e);
        int r = (ext >> 12) & 7;
        if (ext & 0x800) {
            uint32_t v = ext & 0x8000 ? c->a[r] : c->d[r];
            ea_put(c, &e, sz, v);
        } else {
            uint32_t v = ea_get(c, &e, sz);
            if (ext & 0x8000)
                c->a[r] = sext(v, sz);
            else
                c->d[r] = (c->d[r] & ~size_mask(sz)) | v;
        }
        return;
    }
    if (mode == 7 && reg == 4 && (which == 0 || which == 1 || which == 5)) {   /* to CCR / SR */
        uint16_t imm = fw(c);
        uint16_t cur = m68k_get_sr(c);
        if (sz == B) {
            uint16_t ccr = cur & 0xff;
            ccr = which == 0 ? ccr | imm : which == 1 ? ccr & imm : ccr ^ imm;
            set_ccr(c, ccr & 0xff);
            return;
        }
        if (sz == W) {
            need_super(c);
            uint16_t v = which == 0 ? cur | imm : which == 1 ? cur & imm : cur ^ imm;
            m68k_set_sr(c, v);
            return;
        }
        illegal(c);
    }
    if (which == 6 || which == 3 || which == 2 || which == 5 || which == 1 || which == 0) {
        uint32_t imm = sz == B ? fw(c) & 0xff : sz == W ? fw(c) : fl(c);
        unsigned ok = M_DALT;
        if (which == 6 && is020(c))
            ok = M_DATA & ~M_IM;                            /* CMPI: PC-relative too */
        uint32_t d = read_ea(c, mode, reg, sz, ok, &e);
        uint32_t r;
        switch (which) {
        case 0: r = d | imm; logic_flags(c, r, sz); break;
        case 1: r = d & imm; logic_flags(c, r, sz); break;
        case 2: r = do_sub(c, imm, d, sz, 0, false); break;
        case 3: r = do_add(c, imm, d, sz, 0, false); break;
        case 5: r = d ^ imm; logic_flags(c, r, sz); break;
        default: do_cmp(c, imm, d, sz); return;
        }
        ea_put(c, &e, sz, r);
        return;
    }
    illegal(c);
}

static void op_move(struct m68k_cpu *c, uint16_t op)
{
    int sz = (op >> 12) == 1 ? B : (op >> 12) == 3 ? W : L;
    int smode = (op >> 3) & 7, sreg = op & 7, dmode = (op >> 6) & 7, dreg = (op >> 9) & 7;
    struct ea s, d;
    uint32_t v = read_ea(c, smode, sreg, sz, sz == B ? M_DATA : M_ALL, &s);
    if (dmode == 1) {                                       /* MOVEA */
        if (sz == B)
            illegal(c);
        c->a[dreg] = sext(v, sz);
        return;
    }
    need_mode(c, dmode, dreg, M_DALT);
    ea_decode(c, dmode, dreg, sz, &d);
    ea_put(c, &d, sz, v);
    logic_flags(c, v, sz);
}

static void line_5(struct m68k_cpu *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7;
    struct ea e;
    if (((op >> 6) & 3) == 3) {
        int cc = (op >> 8) & 15;
        if (mode == 1) {                                    /* DBcc */
            int16_t disp = (int16_t)fw(c);
            if (cond(c, cc))
                return;
            uint16_t cnt = (uint16_t)(c->d[reg] - 1);
            c->d[reg] = (c->d[reg] & 0xffff0000u) | cnt;
            if (cnt != 0xffff)
                c->pc = c->insn_pc + 2 + (uint32_t)(int32_t)disp;
            return;
        }
        if (mode == 7 && reg >= 2 && reg <= 4) {            /* TRAPcc */
            if (!is020(c))
                illegal(c);
            if (reg == 2)
                (void)fw(c);
            else if (reg == 3)
                (void)fl(c);
            if (cond(c, cc))
                trap2(c, M68K_VEC_TRAPV);
            return;
        }
        need_mode(c, mode, reg, M_DALT);                    /* Scc */
        ea_decode(c, mode, reg, B, &e);
        if (!is020(c) && e.kind == K_MEM)
            (void)ea_get(c, &e, B);
        ea_put(c, &e, B, cond(c, cc) ? 0xff : 0);
        return;
    }
    int sz = size_of((op >> 6) & 3);
    uint32_t q = (op >> 9) & 7;
    if (!q)
        q = 8;
    if (mode == 1) {                                        /* ADDQ/SUBQ to An: whole register, no flags */
        if (sz == B)
            illegal(c);
        c->a[reg] = op & 0x100 ? c->a[reg] - q : c->a[reg] + q;
        return;
    }
    uint32_t d = read_ea(c, mode, reg, sz, M_DALT, &e);
    ea_put(c, &e, sz, op & 0x100 ? do_sub(c, q, d, sz, 0, false) : do_add(c, q, d, sz, 0, false));
}

static void line_6(struct m68k_cpu *c, uint16_t op)
{
    int cc = (op >> 8) & 15;
    uint32_t base = c->pc;
    int32_t disp = (int8_t)(op & 0xff);
    if ((op & 0xff) == 0)
        disp = (int16_t)fw(c);
    else if ((op & 0xff) == 0xff && is020(c))
        disp = (int32_t)fl(c);
    if (cc == 1) {                                          /* BSR */
        push32(c, c->pc);
        c->pc = base + (uint32_t)disp;
        return;
    }
    if (cond(c, cc))
        c->pc = base + (uint32_t)disp;
}

/* BCD: as the hardware does it, including the carry rules */
static uint32_t abcd(struct m68k_cpu *c, uint32_t s, uint32_t d)
{
    uint32_t lo = (s & 0x0f) + (d & 0x0f) + c->x;
    uint32_t r = lo;
    if (lo > 9)
        r += 6;
    r += (s & 0xf0) + (d & 0xf0);
    uint32_t pre = r;
    c->c = c->x = r > 0x99;
    if (c->c)
        r -= 0xa0;
    c->v = ((~pre & r) & 0x80) != 0;
    r &= 0xff;
    c->n = (r >> 7) & 1;
    if (r)
        c->z = 0;
    return r;
}

static uint32_t sbcd(struct m68k_cpu *c, uint32_t s, uint32_t d)
{
    uint32_t r = (d & 0x0f) - (s & 0x0f) - c->x;
    if (r > 9)
        r -= 6;
    r += (d & 0xf0) - (s & 0xf0);
    uint32_t pre = r;
    c->c = c->x = r > 0x99;
    if (c->c)
        r += 0xa0;
    c->v = ((pre & ~r) & 0x80) != 0;
    r &= 0xff;
    c->n = (r >> 7) & 1;
    if (r)
        c->z = 0;
    return r;
}

/* lines 8 (OR, DIV, SBCD, PACK, UNPK) and C (AND, MUL, ABCD, EXG) */
static void line_8c(struct m68k_cpu *c, uint16_t op)
{
    bool is_and = (op >> 12) == 0xc;
    int mode = (op >> 3) & 7, reg = op & 7, dn = (op >> 9) & 7, opm = (op >> 6) & 7;
    struct ea e;

    if (opm == 3 || opm == 7) {                             /* DIVU/DIVS.W, MULU/MULS.W */
        bool sgn = opm == 7;
        uint32_t s = read_ea(c, mode, reg, W, M_DATA, &e);
        if (is_and) {
            uint32_t r = sgn ? (uint32_t)((int32_t)(int16_t)c->d[dn] * (int32_t)(int16_t)s)
                             : (c->d[dn] & 0xffff) * s;
            c->d[dn] = r;
            logic_flags(c, r, L);
            return;
        }
        if (s == 0) {
            c->c = 0;
            trap2(c, M68K_VEC_ZERO_DIVIDE);
        }
        c->c = 0;
        if (sgn) {
            int32_t dv = (int32_t)c->d[dn], sv = (int16_t)s;
            if (dv == INT32_MIN && sv == -1) {
                c->v = 1;
                c->n = c->z = 0;
                return;
            }
            int32_t q = dv / sv, r = dv % sv;
            if (q < -32768 || q > 32767) {
                c->v = 1;
                return;
            }
            c->d[dn] = (uint32_t)(r & 0xffff) << 16 | (uint32_t)(q & 0xffff);
            c->v = 0;
            c->n = q < 0;
            c->z = q == 0;
        } else {
            uint32_t q = c->d[dn] / s, r = c->d[dn] % s;
            if (q > 0xffff) {
                c->v = 1;
                return;
            }
            c->d[dn] = r << 16 | q;
            c->v = 0;
            c->n = (q >> 15) & 1;
            c->z = q == 0;
        }
        return;
    }
    if (opm == 4 && mode <= 1) {                            /* SBCD / ABCD */
        uint32_t s, d;
        if (mode == 0) {
            s = c->d[reg] & 0xff;
            d = c->d[dn] & 0xff;
            uint32_t r = is_and ? abcd(c, s, d) : sbcd(c, s, d);
            c->d[dn] = (c->d[dn] & ~0xffu) | r;
        } else {
            c->a[reg] -= reg == 7 ? 2 : 1;
            s = rb(c, c->a[reg]);
            c->a[dn] -= dn == 7 ? 2 : 1;
            d = rb(c, c->a[dn]);
            wb(c, c->a[dn], is_and ? abcd(c, s, d) : sbcd(c, s, d));
        }
        return;
    }
    if (is_and && opm == 5 && mode <= 1) {                  /* EXG Dx,Dy / Ax,Ay */
        uint32_t *x = mode ? &c->a[dn] : &c->d[dn], *y = mode ? &c->a[reg] : &c->d[reg];
        uint32_t t = *x;
        *x = *y;
        *y = t;
        return;
    }
    if (is_and && opm == 6 && mode == 1) {                  /* EXG Dx,Ay */
        uint32_t t = c->d[dn];
        c->d[dn] = c->a[reg];
        c->a[reg] = t;
        return;
    }
    if (!is_and && (opm == 5 || opm == 6) && mode <= 1) {   /* PACK / UNPK */
        if (!is020(c))
            illegal(c);
        uint16_t adj = fw(c);
        if (opm == 5) {
            uint32_t src;
            if (mode == 0) {
                src = (c->d[reg] + adj) & 0xffff;
                c->d[dn] = (c->d[dn] & ~0xffu) | (((src >> 4) & 0xf0) | (src & 0x0f));
            } else {
                c->a[reg] -= reg == 7 ? 2 : 1;
                src = rb(c, c->a[reg]);
                c->a[reg] -= reg == 7 ? 2 : 1;
                src = ((src | (uint32_t)rb(c, c->a[reg]) << 8) + adj) & 0xffff;
                c->a[dn] -= dn == 7 ? 2 : 1;
                wb(c, c->a[dn], ((src >> 4) & 0xf0) | (src & 0x0f));
            }
        } else {
            if (mode == 0) {
                uint32_t s = c->d[reg] & 0xff;
                uint32_t r = ((((s << 4) & 0x0f00) | (s & 0x0f)) + adj) & 0xffff;
                c->d[dn] = (c->d[dn] & 0xffff0000u) | r;
            } else {
                c->a[reg] -= reg == 7 ? 2 : 1;
                uint32_t s = rb(c, c->a[reg]);
                uint32_t r = ((((s << 4) & 0x0f00) | (s & 0x0f)) + adj) & 0xffff;
                c->a[dn] -= dn == 7 ? 2 : 1;
                wb(c, c->a[dn], r);
                c->a[dn] -= dn == 7 ? 2 : 1;
                wb(c, c->a[dn], r >> 8);
            }
        }
        return;
    }
    int sz = size_of(opm & 3);
    if (!sz)
        illegal(c);
    if (!(opm & 4)) {                                       /* <ea> op Dn -> Dn */
        uint32_t s = read_ea(c, mode, reg, sz, M_DATA, &e);
        uint32_t r = is_and ? c->d[dn] & s : c->d[dn] | s;
        uint32_t m = size_mask(sz);
        c->d[dn] = (c->d[dn] & ~m) | (r & m);
        logic_flags(c, r, sz);
        return;
    }
    uint32_t d = read_ea(c, mode, reg, sz, M_MALT, &e);     /* Dn op <ea> -> <ea> */
    uint32_t r = is_and ? d & c->d[dn] : d | c->d[dn];
    ea_put(c, &e, sz, r);
    logic_flags(c, r, sz);
}

/* lines 9 (SUB) and D (ADD) */
static void line_9d(struct m68k_cpu *c, uint16_t op)
{
    bool add = (op >> 12) == 0xd;
    int mode = (op >> 3) & 7, reg = op & 7, rn = (op >> 9) & 7, opm = (op >> 6) & 7;
    struct ea e;
    if (opm == 3 || opm == 7) {                             /* ADDA / SUBA */
        int sz = opm == 3 ? W : L;
        uint32_t s = sext(read_ea(c, mode, reg, sz, M_ALL, &e), sz);
        c->a[rn] = add ? c->a[rn] + s : c->a[rn] - s;
        return;
    }
    int sz = size_of(opm & 3);
    if ((opm & 4) && mode <= 1) {                           /* ADDX / SUBX */
        uint32_t s, d, r;
        if (mode == 0) {
            s = c->d[reg];
            d = c->d[rn];
            r = add ? do_add(c, s, d, sz, c->x, true) : do_sub(c, s, d, sz, c->x, true);
            uint32_t m = size_mask(sz);
            c->d[rn] = (c->d[rn] & ~m) | r;
        } else {
            uint32_t step = reg == 7 && sz == B ? 2 : (uint32_t)sz;
            c->a[reg] -= step;
            s = rsz(c, c->a[reg], sz);
            step = rn == 7 && sz == B ? 2 : (uint32_t)sz;
            c->a[rn] -= step;
            d = rsz(c, c->a[rn], sz);
            r = add ? do_add(c, s, d, sz, c->x, true) : do_sub(c, s, d, sz, c->x, true);
            wsz(c, c->a[rn], sz, r);
        }
        return;
    }
    if (!(opm & 4)) {                                       /* <ea> op Dn -> Dn */
        uint32_t s = read_ea(c, mode, reg, sz, sz == B ? M_DATA : M_ALL, &e);
        uint32_t d = c->d[rn];
        uint32_t r = add ? do_add(c, s, d, sz, 0, false) : do_sub(c, s, d, sz, 0, false);
        uint32_t m = size_mask(sz);
        c->d[rn] = (c->d[rn] & ~m) | r;
        return;
    }
    uint32_t d = read_ea(c, mode, reg, sz, M_MALT, &e);
    uint32_t s = c->d[rn];
    ea_put(c, &e, sz, add ? do_add(c, s, d, sz, 0, false) : do_sub(c, s, d, sz, 0, false));
}

/* line B: CMP, CMPA, CMPM, EOR */
static void line_b(struct m68k_cpu *c, uint16_t op)
{
    int mode = (op >> 3) & 7, reg = op & 7, rn = (op >> 9) & 7, opm = (op >> 6) & 7;
    struct ea e;
    if (opm == 3 || opm == 7) {                             /* CMPA */
        int sz = opm == 3 ? W : L;
        uint32_t s = sext(read_ea(c, mode, reg, sz, M_ALL, &e), sz);
        do_cmp(c, s, c->a[rn], L);
        return;
    }
    int sz = size_of(opm & 3);
    if (!(opm & 4)) {                                       /* CMP */
        uint32_t s = read_ea(c, mode, reg, sz, sz == B ? M_DATA : M_ALL, &e);
        do_cmp(c, s, c->d[rn], sz);
        return;
    }
    if (mode == 1) {                                        /* CMPM (Ay)+,(Ax)+ */
        uint32_t s = rsz(c, c->a[reg], sz);
        c->a[reg] += reg == 7 && sz == B ? 2 : (uint32_t)sz;
        uint32_t d = rsz(c, c->a[rn], sz);
        c->a[rn] += rn == 7 && sz == B ? 2 : (uint32_t)sz;
        do_cmp(c, s, d, sz);
        return;
    }
    uint32_t d = read_ea(c, mode, reg, sz, M_DALT, &e);     /* EOR */
    uint32_t r = d ^ c->d[rn];
    ea_put(c, &e, sz, r);
    logic_flags(c, r, sz);
}

#include "fpu.inc"

static void execute(struct m68k_cpu *c, uint16_t op)
{
    switch (op >> 12) {
    case 0x0: line_0(c, op); return;
    case 0x1: case 0x2: case 0x3: op_move(c, op); return;
    case 0x4: line_4(c, op); return;
    case 0x5: line_5(c, op); return;
    case 0x6: line_6(c, op); return;
    case 0x7:
        if (op & 0x100)
            illegal(c);
        c->d[(op >> 9) & 7] = sext(op & 0xff, B);
        logic_flags(c, c->d[(op >> 9) & 7], L);
        return;
    case 0x8: case 0xc: line_8c(c, op); return;
    case 0x9: case 0xd: line_9d(c, op); return;
    case 0xa: raise_ex(c, M68K_VEC_LINE_A, EX_PLAIN, c->insn_pc);
    case 0xb: line_b(c, op); return;
    case 0xe: line_e(c, op); return;
    default:
        if (is040(c) && line_f_040(c, op))
            return;
        if (c->has_fpu && is020(c) && fpu_line_f(c, op))
            return;
        raise_ex(c, M68K_VEC_LINE_F, EX_PLAIN, c->insn_pc);
    }
}

/* ---- taking exceptions ---- */
static void take(struct m68k_cpu *c, const struct pending *p)
{
    if (c->on_exception && p->vector >= M68K_VEC_BUS_ERROR && c->on_exception(c, p->vector))
        return;
    uint16_t old = m68k_get_sr(c);
    uint16_t nsr = (uint16_t)((old | M68K_SR_S) & ~(M68K_SR_T1 | M68K_SR_T0));
    m68k_set_sr(c, nsr);
    if (is020(c)) {
        if (p->kind == EX_GROUP0) {                         /* format $A, short bus cycle fault */
            for (int i = 0; i < 4; i++)
                push16(c, 0);                               /* internal registers */
            push32(c, 0);                                   /* data output buffer */
            push32(c, 0);                                   /* internal */
            push32(c, p->fault_addr);                       /* data cycle fault address */
            push32(c, 0);                                   /* instruction pipe stages C, B */
            push16(c, (uint16_t)((p->fault_info & 0x10) << 2 | (p->fault_info & 7)));   /* SSW (R/W, FC) */
            push16(c, 0);                                   /* internal */
            push16(c, (uint16_t)(0xa000 | p->vector * 4));
        } else {
            if (p->kind == EX_FORMAT2)
                push32(c, c->insn_pc);
            push16(c, (uint16_t)((p->kind == EX_FORMAT2 ? 0x2000 : 0) | p->vector * 4));
        }
        push32(c, p->pc);
        push16(c, old);
    } else {
        push32(c, p->pc);
        push16(c, old);
        if (p->kind == EX_GROUP0) {
            push16(c, c->ir);
            push32(c, p->fault_addr);
            push16(c, p->fault_info);
        }
    }
    c->pc = rl(c, c->vbr + (uint32_t)p->vector * 4);
}

static int run_exception(struct m68k_cpu *c, const struct pending *p)
{
    struct pending copy = *p;
    if (m68k_setjmp(c->abort) == 0) {
        take(c, &copy);
        return copy.vector;
    }
    c->halted = true;                                      /* a fault while stacking: double fault */
    return copy.vector;
}

/* ---- interrupts ---- */
static int interrupt(struct m68k_cpu *c)
{
    volatile int level = c->irq_level;
    int mask = (c->sr >> 8) & 7;
    if (level == 0 || (level <= mask && level != 7))
        return 0;
    static int nmi_seen;
    if (level == 7 && mask == 7) {
        if (nmi_seen)
            return 0;
        nmi_seen = 1;
    } else if (level != 7) {
        nmi_seen = 0;
    }
    struct pending p = { M68K_VEC_AUTOVECTOR + level, EX_PLAIN, c->pc, 0, 0 };
    c->stopped = false;
    if (m68k_setjmp(c->abort) != 0) {
        c->halted = true;
        return p.vector;
    }
    uint16_t old = m68k_get_sr(c);
    bool was_m = is020(c) && (old & M68K_SR_M);
    m68k_set_sr(c, (uint16_t)(((old | M68K_SR_S) & ~(M68K_SR_T1 | M68K_SR_T0) & ~M68K_SR_I) | level << 8));
    if (is020(c)) {
        push16(c, (uint16_t)(p.vector * 4));
        push32(c, p.pc);
        push16(c, old);
        if (was_m) {                                       /* a throwaway frame on the interrupt stack */
            uint16_t s2 = m68k_get_sr(c) & (uint16_t)~M68K_SR_M;
            m68k_set_sr(c, s2);
            push16(c, (uint16_t)(0x1000 | p.vector * 4));
            push32(c, p.pc);
            push16(c, s2);
        }
    } else {
        push32(c, p.pc);
        push16(c, old);
    }
    c->pc = rl(c, c->vbr + (uint32_t)p.vector * 4);
    return p.vector;
}

/* ---- the outside ---- */
/* The 68040's own line F instructions (MC68040 User's Manual): the
 * caches (CINV, CPUSH), the MMU (PFLUSH, PTEST) and MOVE16. Ninefold has
 * no caches to keep and no MMU: the translator notices code being
 * written by itself (src/m68k/jit.c), so the cache instructions only
 * check that they may run, and PTEST finds every address resident at
 * itself. Returns false for what isn't one of them. */
static bool line_f_040(struct m68k_cpu *c, uint16_t op)
{
    int reg = op & 7;
    if ((op & 0xff00) == 0xf400) {                  /* CINV, CPUSH */
        if (!(op & 0x18))
            return false;                           /* scope 0 is not an instruction */
        need_super(c);
        return true;
    }
    if ((op & 0xffe0) == 0xf500) {                  /* PFLUSHN, PFLUSH, PFLUSHAN, PFLUSHA */
        need_super(c);
        return true;
    }
    if ((op & 0xffd8) == 0xf548) {                  /* PTESTW, PTESTR (An) */
        need_super(c);
        c->mmusr = (c->a[reg] & 0xfffff000u) | 1;   /* the physical address; R: resident */
        return true;
    }
    if ((op & 0xffe0) == 0xf600 || (op & 0xfff8) == 0xf620) {   /* MOVE16 */
        uint32_t from, to;
        int ay = reg, ax = -1;
        if ((op & 0xfff8) == 0xf620) {              /* (Ax)+,(Ay)+ */
            uint16_t ext = fw(c);
            if ((ext & 0x8fff) != 0x8000)
                return false;
            ax = reg;
            ay = (ext >> 12) & 7;
            from = c->a[ax];
            to = c->a[ay];
        } else {
            int opm = (op >> 3) & 3;
            uint32_t abs = fl(c);
            from = opm & 1 ? abs : c->a[reg];
            to = opm & 1 ? c->a[reg] : abs;
        }
        uint32_t line[4];
        from &= ~15u;
        to &= ~15u;
        for (int i = 0; i < 4; i++)
            line[i] = rl(c, from + 4u * (uint32_t)i);
        for (int i = 0; i < 4; i++)
            wl(c, to + 4u * (uint32_t)i, line[i]);
        if (ax >= 0) {
            c->a[ax] += 16;
            if (ay != ax)
                c->a[ay] += 16;
        } else if (!((op >> 4) & 1)) {              /* opmodes 0 and 1: (Ay)+ */
            c->a[reg] += 16;
        }
        return true;
    }
    return false;
}

void m68k_init(struct m68k_cpu *c, enum m68k_model model, const struct m68k_bus *bus)
{
    uint8_t *p = (uint8_t *)c;
    for (unsigned i = 0; i < sizeof *c; i++)
        p[i] = 0;
    c->model = model;
    c->addr_mask = model >= M68K_68020 ? 0xffffffffu : 0x00ffffffu;
    c->bus = *bus;
    c->sr = M68K_SR_S | M68K_SR_I;
    fpu_reset_state(c);
}

void m68k_reset(struct m68k_cpu *c)
{
    c->sr = M68K_SR_S | M68K_SR_I;
    c->x = c->n = c->z = c->v = c->c = 0;
    c->vbr = 0;
    c->stopped = c->halted = false;
    fpu_reset_state(c);
    if (m68k_setjmp(c->abort) != 0) {
        c->halted = true;
        return;
    }
    c->a[7] = rl(c, 0);
    c->pc = rl(c, 4);
}

void m68k_set_irq(struct m68k_cpu *c, int level) { c->irq_level = level & 7; }

int m68k_step(struct m68k_cpu *c)
{
    if (c->halted)
        return 0;
    if (c->irq_level) {
        int v = interrupt(c);
        if (v)
            return v;
    }
    if (c->stopped)
        return 0;
    struct pending *p = pend_of(c);
    p->vector = 0;
    bool tracing = c->sr & M68K_SR_T1;
    if (m68k_setjmp(c->abort) == 0) {
        c->insn_pc = c->pc;
        c->ir = fw(c);
        execute(c, c->ir);
        c->instructions++;
        if (!tracing || c->test_mode)
            return 0;
        p->vector = M68K_VEC_TRACE;
        p->kind = EX_FORMAT2;
        p->pc = c->pc;
    }
    if (c->test_mode) {
        c->last_vector = p->vector;
        return p->vector;
    }
    return run_exception(c, p);
}

uint64_t m68k_run(struct m68k_cpu *c, uint64_t n)
{
    uint64_t start = c->instructions;
    while (c->instructions - start < n && !c->halted && !c->stopped)
        m68k_step(c);
    return c->instructions - start;
}
