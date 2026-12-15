/*
 * Host test for the 68k translator (src/m68k/jit.c, docs/M68K.md).
 *
 * The translator's code is AArch64, so this is built with an AArch64
 * compiler and run under qemu-aarch64 (make test-m68kjit). Each case is a
 * random 68020 program (the instructions the translator takes, mostly,
 * with every addressing mode, and others the interpreter must take over;
 * branches forwards and back, calls and returns, writes into the program
 * itself; an A-line trap at the end) run from the same random state
 * twice: by the translator for a random number of instructions, then by
 * the interpreter alone for as many. Every register, the condition codes,
 * the instruction count, the exception that stopped it (if any) and every
 * byte of memory must agree. Then hand-written programs: a loop (blocks
 * are linked), code that changes itself, and code changed from outside.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "m68k/jit.h"
#include "m68k/m68k.h"

#define MEM_SIZE 0x100000u
#define CODE 0xF0000u
#define STACK 0xC0000u
#define CODE_BYTES (4u << 20)
#define SRC_BYTES (1u << 20)

static uint8_t mem_a[MEM_SIZE], mem_b[MEM_SIZE];
static uint8_t map[M68K_JIT_MAP_BYTES(MEM_SIZE)];
static uint8_t src_buf[SRC_BYTES];
static struct m68k_jit jit;
static int failures;

/* the bus: ctx is one of these */
struct sys { struct m68k_cpu cpu; uint8_t *mem; bool jit; };
static struct sys sa, sb;

static void need(struct sys *s, uint32_t a, uint32_t n, bool write)
{
    if (a >= MEM_SIZE || MEM_SIZE - a < n)
        m68k_bus_error(&s->cpu, a, write);
}
static uint8_t r8(void *c, uint32_t a) { struct sys *s = c; need(s, a, 1, false); return s->mem[a]; }
static uint16_t r16(void *c, uint32_t a)
{
    struct sys *s = c;
    need(s, a, 2, false);
    return (uint16_t)(s->mem[a] << 8 | s->mem[a + 1]);
}
static uint32_t r32(void *c, uint32_t a)
{
    struct sys *s = c;
    need(s, a, 4, false);
    return (uint32_t)s->mem[a] << 24 | (uint32_t)s->mem[a + 1] << 16 | (uint32_t)s->mem[a + 2] << 8 | s->mem[a + 3];
}
static void written(struct sys *s, uint32_t a, uint32_t n)
{
    if (s->jit)
        m68k_jit_written(&jit, a, n);
}
static void w8(void *c, uint32_t a, uint8_t v)
{
    struct sys *s = c;
    need(s, a, 1, true);
    s->mem[a] = v;
    written(s, a, 1);
}
static void w16(void *c, uint32_t a, uint16_t v)
{
    struct sys *s = c;
    need(s, a, 2, true);
    s->mem[a] = (uint8_t)(v >> 8);
    s->mem[a + 1] = (uint8_t)v;
    written(s, a, 2);
}
static void w32(void *c, uint32_t a, uint32_t v)
{
    struct sys *s = c;
    need(s, a, 4, true);
    s->mem[a] = (uint8_t)(v >> 24);
    s->mem[a + 1] = (uint8_t)(v >> 16);
    s->mem[a + 2] = (uint8_t)(v >> 8);
    s->mem[a + 3] = (uint8_t)v;
    written(s, a, 4);
}

static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)rs; }
static uint32_t pick(uint32_t n) { return rnd() % n; }

/* ---- making programs ---- */

#define MAXI 80
#define MAXW 12
struct insn {
    uint16_t w[MAXW];
    int nw;
    int branch;         /* 0, or: 1 disp8 in w[0], 2 disp16 in w[1], 3 disp32 in w[1..2],
                         * 4 DBcc disp16 in w[1], 5 abs.L in w[1..2], 6 (d16,PC) in w[1] */
    int target;         /* an instruction index */
    int write_at;       /* MOVE.W #x,abs.L into the program: the abs.L in w[2..3] */
};
static struct insn prog[MAXI];
static int nprog;
static struct insn *cur;

static void w(uint16_t v) { if (cur->nw < MAXW) cur->w[cur->nw++] = v; }
static void wl(uint32_t v) { w((uint16_t)(v >> 16)); w((uint16_t)v); }

static int size_bits(int sz) { return sz == 1 ? 0 : sz == 2 ? 1 : 2; }

/* An effective address: returns mode << 3 | reg and appends its extension
 * words. kind: 0 data (any), 1 alterable data, 2 memory alterable,
 * 3 control, 4 any including An */
static int ea(int kind, int sz)
{
    for (;;) {
        int mode = (int)pick(8), reg = (int)pick(8);
        if (mode == 7)
            reg = (int)pick(5);
        if (mode == 1 && (kind != 4 || sz == 1))
            continue;
        if (mode == 0 && (kind == 2 || kind == 3))
            continue;
        if ((mode == 3 || mode == 4) && kind == 3)
            continue;
        if (mode == 7 && reg >= 2 && (kind == 1 || kind == 2))
            continue;
        if (mode == 7 && reg == 4 && kind == 3)
            continue;
        switch (mode) {
        case 5: w((uint16_t)(pick(4) ? pick(256) - 128 : rnd())); break;
        case 6:
        case 7:
            if (mode == 7 && reg == 0) {
                w((uint16_t)(0x2000 + pick(0x5000)));               /* low memory */
                break;
            }
            if (mode == 7 && reg == 1) {
                wl(pick(8) ? 0x40000 + pick(0x40000) : CODE + pick(0x400));
                break;
            }
            if (mode == 7 && reg == 2) {
                w((uint16_t)(pick(0x200) - 0x100));
                break;
            }
            if (mode == 7 && reg == 4) {
                if (sz == 4)
                    wl(rnd());
                else
                    w((uint16_t)(sz == 1 ? pick(256) : rnd()));
                break;
            }
            /* (d8,An,Xn) or (d8,PC,Xn): mostly a word index; sometimes the full format */
            {
                int xr = (int)pick(16);
                bool lng = pick(5) == 0;
                int scale = (int)pick(4);
                if (pick(25) == 0)
                    w((uint16_t)(xr << 12 | 0x100 | 0x20 | scale << 9 | (lng ? 0x800 : 0))), w((uint16_t)pick(64));
                else
                    w((uint16_t)(xr << 12 | (lng ? 0x800 : 0) | scale << 9 | (pick(256) & 0xff)));
            }
            break;
        default: break;
        }
        return mode << 3 | reg;
    }
}

static int rsz(void) { int k = (int)pick(3); return k == 0 ? 1 : k == 1 ? 2 : 4; }

static void gen(int index)
{
    cur = &prog[index];
    memset(cur, 0, sizeof *cur);
    cur->write_at = -1;
    int sz = rsz(), dn = (int)pick(8), r = (int)pick(8);
    switch (pick(46)) {
    case 0: case 1: case 2: case 3: case 4: {            /* MOVE, MOVEA */
        int top = sz == 1 ? 1 : sz == 2 ? 3 : 2;
        w(0);
        int s = ea(sz == 1 ? 0 : 4, sz);
        int d = pick(6) == 0 && sz != 1 ? 1 << 3 | (int)pick(8) : ea(1, sz);
        cur->w[0] = (uint16_t)(top << 12 | (d & 7) << 9 | (d >> 3) << 6 | s);
        break;
    }
    case 5: w((uint16_t)(0x7000 | dn << 9 | pick(256))); break;                     /* MOVEQ */
    case 6: w(0); cur->w[0] = (uint16_t)(0x41c0 | dn << 9 | ea(3, 4)); break;       /* LEA */
    case 7: w(0); cur->w[0] = (uint16_t)(0x4840 | ea(3, 4)); break;                 /* PEA */
    case 8: {                                                                        /* CLR NEG NOT TST NEGX */
        static const uint16_t base[] = { 0x4200, 0x4400, 0x4600, 0x4a00, 0x4000 };
        int k = (int)pick(5);
        w(0);
        cur->w[0] = (uint16_t)(base[k] | size_bits(sz) << 6 | ea(k == 3 ? (sz == 1 ? 0 : 4) : 1, sz));
        break;
    }
    case 9: {
        static const uint16_t ops[] = { 0x4880, 0x48c0, 0x49c0, 0x4840, 0x4e71 };   /* EXT.W EXT.L EXTB SWAP NOP */
        int k = (int)pick(5);
        w((uint16_t)(ops[k] | (k < 4 ? r : 0)));
        break;
    }
    case 10: case 11: case 12: case 13: case 14: case 15: {   /* ADD SUB CMP AND OR, <ea>,Dn */
        static const uint16_t line[] = { 0xd000, 0x9000, 0xb000, 0xc000, 0x8000, 0xd000 };
        int k = (int)pick(6);
        w(0);
        int s = ea(k <= 2 && sz != 1 ? 4 : 0, sz);
        cur->w[0] = (uint16_t)(line[k] | dn << 9 | size_bits(sz) << 6 | s);
        break;
    }
    case 16: case 17: case 18: {                         /* ADD SUB AND OR EOR Dn,<ea> */
        static const uint16_t line[] = { 0xd000, 0x9000, 0xc000, 0x8000, 0xb000 };
        int k = (int)pick(5);
        w(0);
        int d = ea(k == 4 ? 1 : 2, sz);
        cur->w[0] = (uint16_t)(line[k] | dn << 9 | (4 + size_bits(sz)) << 6 | d);
        break;
    }
    case 19: {                                           /* ADDA SUBA CMPA */
        static const uint16_t line[] = { 0xd000, 0x9000, 0xb000 };
        int l = pick(2) ? 4 : 2;
        w(0);
        int s = ea(4, l);
        cur->w[0] = (uint16_t)(line[pick(3)] | r << 9 | (l == 4 ? 7 : 3) << 6 | s);
        break;
    }
    case 20: case 21: case 22: {                         /* ORI ANDI SUBI ADDI EORI CMPI, to CCR */
        static const int which[] = { 0, 1, 2, 3, 5, 6 };
        int k = which[pick(6)];
        if (pick(20) == 0) {
            w((uint16_t)(k == 1 ? 0x023c : k == 5 ? 0x0a3c : 0x003c));
            w((uint16_t)pick(32));
            break;
        }
        w(0);
        if (sz == 4)
            wl(rnd());
        else
            w((uint16_t)(sz == 1 ? pick(256) : rnd()));
        int d = ea(k == 6 ? 0 : 1, sz);
        if (k == 6 && (d >> 3) == 7 && (d & 7) == 4)
            d = 0;
        cur->w[0] = (uint16_t)(k << 9 | size_bits(sz) << 6 | d);
        break;
    }
    case 23: case 24: {                                  /* ADDQ SUBQ */
        w(0);
        int d = pick(5) == 0 && sz != 1 ? 1 << 3 | r : ea(1, sz);
        cur->w[0] = (uint16_t)(0x5000 | pick(8) << 9 | pick(2) << 8 | size_bits(sz) << 6 | d);
        break;
    }
    case 25: case 26: {                                  /* bits, static and dynamic */
        int kind = (int)pick(4);
        if (pick(2)) {
            w(0);
            int d = ea(kind ? 1 : 0, 1);
            if ((d >> 3) == 1)
                d = 0;
            cur->w[0] = (uint16_t)(0x0100 | dn << 9 | kind << 6 | d);
        } else {
            w(0);
            w((uint16_t)pick(64));
            int d = ea(1, 1);
            cur->w[0] = (uint16_t)(0x0800 | kind << 6 | d);
        }
        break;
    }
    case 27: case 28: {                                  /* shifts and rotates */
        int type = (int)pick(4), left = (int)pick(2);
        if (pick(6) == 0) {                              /* memory, or a register count */
            if (pick(2)) {
                w(0);
                cur->w[0] = (uint16_t)(0xe0c0 | type << 9 | left << 8 | ea(2, 2));
            } else
                w((uint16_t)(0xe000 | dn << 9 | left << 8 | size_bits(sz) << 6 | 0x20 | type << 3 | r));
            break;
        }
        w((uint16_t)(0xe000 | pick(8) << 9 | left << 8 | size_bits(sz) << 6 | type << 3 | r));
        break;
    }
    case 29: {                                           /* MOVEM */
        int l = pick(2), to_regs = pick(2);
        uint16_t mask = (uint16_t)(rnd() & rnd());
        if (!mask)
            mask = 1;
        int mode = to_regs ? (int)pick(3) : (int)pick(3);
        int d;
        w(0);
        w(mask);
        if (to_regs)
            d = mode == 0 ? 3 << 3 | r : ea(3, 4);
        else
            d = mode == 0 ? 4 << 3 | r : ea(3, 4);
        if (!to_regs && ((d >> 3) == 7 && (d & 7) >= 2))
            d = 2 << 3 | r;
        cur->w[0] = (uint16_t)(0x4880 | to_regs << 10 | l << 6 | d);
        break;
    }
    case 30: case 31: {                                  /* MULU MULS DIVU DIVS */
        static const uint16_t ops[] = { 0xc0c0, 0xc1c0, 0x80c0, 0x81c0 };
        w(0);
        cur->w[0] = (uint16_t)(ops[pick(4)] | dn << 9 | ea(0, 2));
        break;
    }
    case 32: {                                           /* EXG */
        static const uint16_t ops[] = { 0xc140, 0xc148, 0xc188 };
        w((uint16_t)(ops[pick(3)] | dn << 9 | r));
        break;
    }
    case 33: case 34: case 35: case 36: {               /* Bcc BRA BSR */
        int cc = (int)pick(16);
        int form = (int)pick(4);
        cur->target = (int)pick((uint32_t)nprog);
        if (form == 0) {
            w((uint16_t)(0x6000 | cc << 8));
            cur->branch = 1;
        } else if (form == 3) {
            w((uint16_t)(0x6000 | cc << 8 | 0xff));
            wl(0);
            cur->branch = 3;
        } else {
            w((uint16_t)(0x6000 | cc << 8));
            w(0);
            cur->branch = 2;
        }
        break;
    }
    case 37: case 38:                                    /* DBcc */
        w((uint16_t)(0x50c8 | pick(16) << 8 | dn));
        w(0);
        cur->branch = 4;
        cur->target = (int)pick((uint32_t)nprog);
        break;
    case 39:                                             /* Scc */
        w(0);
        cur->w[0] = (uint16_t)(0x50c0 | pick(16) << 8 | ea(1, 1));
        break;
    case 40: {                                           /* JMP JSR to an instruction, or through An */
        uint16_t op = pick(2) ? 0x4e80 : 0x4ec0;
        cur->target = (int)pick((uint32_t)nprog);
        int k = (int)pick(4);
        if (k == 0) {
            w((uint16_t)(op | 0x39));
            wl(0);
            cur->branch = 5;
        } else if (k == 1) {
            w((uint16_t)(op | 0x3a));
            w(0);
            cur->branch = 6;
        } else {
            w(0);
            cur->w[0] = (uint16_t)(op | ea(3, 4));
        }
        break;
    }
    case 41: w(0x4e75); break;                                                       /* RTS */
    case 42: w((uint16_t)(0x4e50 | r)); w((uint16_t)(pick(2) ? (uint32_t)-(int)pick(64) & ~1u : pick(64))); break; /* LINK */
    case 43: w((uint16_t)(0x4e58 | r)); break;                                       /* UNLK */
    case 44: {                                           /* MOVE.W #x into the program */
        w(0x33fc);
        static const uint16_t pokes[] = { 0x4e71, 0x5280, 0x7001, 0xd081, 0x4a80, 0x6002 };
        w(pokes[pick(6)]);
        wl(0);
        cur->write_at = (int)pick(MAXI);
        break;
    }
    default: {                                           /* for the interpreter: ADDX ABCD MULU.L bit fields CMPM */
        static const uint16_t ops[] = { 0xd180, 0xc100, 0x4c00, 0xe8c0, 0xb108 };
        int k = (int)pick(5);
        if (k == 2) {
            w(0x4c00);
            w((uint16_t)(dn << 12 | pick(2) << 11));
            cur->w[0] |= (uint16_t)r;
        } else if (k == 3) {
            w((uint16_t)(0xe8c0 | r));
            w((uint16_t)rnd() & 0x0fff);
        } else
            w((uint16_t)(ops[k] | dn << 9 | size_bits(sz) << 6 | r));
        break;
    }
    }
}

static uint32_t addr_of[MAXI + 1];

static void layout(uint8_t *m)
{
    uint32_t a = CODE;
    for (int i = 0; i < nprog; i++) {
        addr_of[i] = a;
        a += 2 * (uint32_t)prog[i].nw;
    }
    addr_of[nprog] = a;
    for (int i = 0; i < nprog; i++) {
        struct insn *p = &prog[i];
        uint32_t t = addr_of[p->target];
        uint32_t base = addr_of[i] + 2;
        switch (p->branch) {
        case 1: {
            int32_t d = (int32_t)(t - base);
            if (d == 0 || d == -1 || d < -128 || d > 127)
                d = 2;
            p->w[0] = (uint16_t)((p->w[0] & 0xff00) | (d & 0xff));
            break;
        }
        case 2: case 4: case 6: p->w[1] = (uint16_t)(t - base); break;
        case 3: p->w[1] = (uint16_t)((t - base) >> 16); p->w[2] = (uint16_t)(t - base); break;
        case 5: p->w[1] = (uint16_t)(t >> 16); p->w[2] = (uint16_t)t; break;
        default: break;
        }
        if (p->write_at >= 0) {
            uint32_t at = addr_of[p->write_at % (nprog + 1)];
            p->w[2] = (uint16_t)(at >> 16);
            p->w[3] = (uint16_t)at;
        }
        for (int k = 0; k < p->nw; k++) {
            m[addr_of[i] + 2 * k] = (uint8_t)(p->w[k] >> 8);
            m[addr_of[i] + 2 * k + 1] = (uint8_t)p->w[k];
        }
    }
    m[a] = 0xa0;                                         /* an A-line trap ends it */
    m[a + 1] = 0x00;
}

/* ---- running and comparing ---- */

static void setup(struct sys *s, uint8_t *m, bool use_jit)
{
    static const struct m68k_bus tmpl = { 0, r8, r16, r32, w8, w16, w32 };
    struct m68k_bus bus = tmpl;
    bus.ctx = s;
    s->mem = m;
    s->jit = use_jit;
    m68k_init(&s->cpu, M68K_68020, &bus);
    s->cpu.test_mode = true;
}

static void state(struct m68k_cpu *c)
{
    for (int i = 0; i < 8; i++)
        c->d[i] = pick(4) ? rnd() : pick(4) ? pick(16) : (uint32_t)-(int32_t)pick(16);
    for (int i = 0; i < 7; i++)
        c->a[i] = 0x40000 + (pick(0x40000) & ~(pick(4) ? 1u : 0u));
    if (pick(4) == 0)
        c->a[6] = CODE + (pick(0x100) & ~1u);
    c->a[7] = STACK;
    c->pc = CODE;
    m68k_set_sr(c, 0x2700);
    c->a[7] = STACK;
    c->x = (uint8_t)pick(2); c->n = (uint8_t)pick(2); c->z = (uint8_t)pick(2);
    c->v = (uint8_t)pick(2); c->c = (uint8_t)pick(2);
    c->instructions = 0;
    c->last_vector = 0;
}

static bool same(const char *what, int n)
{
    struct m68k_cpu *a = &sa.cpu, *b = &sb.cpu;
    bool ok = true;
    char msg[512];
    int len = 0;
    for (int i = 0; i < 8; i++) {
        if (a->d[i] != b->d[i]) { ok = false; len += snprintf(msg + len, sizeof msg - len, " D%d %08x/%08x", i, a->d[i], b->d[i]); }
        if (a->a[i] != b->a[i]) { ok = false; len += snprintf(msg + len, sizeof msg - len, " A%d %08x/%08x", i, a->a[i], b->a[i]); }
    }
    if (a->pc != b->pc) { ok = false; len += snprintf(msg + len, sizeof msg - len, " pc %08x/%08x", a->pc, b->pc); }
    if (m68k_get_sr(a) != m68k_get_sr(b)) { ok = false; len += snprintf(msg + len, sizeof msg - len, " sr %04x/%04x", m68k_get_sr(a), m68k_get_sr(b)); }
    if (a->instructions != b->instructions) { ok = false; len += snprintf(msg + len, sizeof msg - len, " count %llu/%llu", (unsigned long long)a->instructions, (unsigned long long)b->instructions); }
    if (a->last_vector != b->last_vector) { ok = false; len += snprintf(msg + len, sizeof msg - len, " vector %d/%d", a->last_vector, b->last_vector); }
    if (memcmp(mem_a, mem_b, MEM_SIZE)) {
        uint32_t i = 0;
        while (mem_a[i] == mem_b[i])
            i++;
        ok = false;
        len += snprintf(msg + len, sizeof msg - len, " memory at %06x %02x/%02x", i, mem_a[i], mem_b[i]);
    }
    if (!ok) {
        if (failures < 12)
            printf("FAIL %s %d:%s\n", what, n, msg);
        failures++;
    }
    return ok;
}

static void dump(void)
{
    for (int i = 0; i < nprog; i++) {
        printf("  %06x:", addr_of[i]);
        for (int k = 0; k < prog[i].nw; k++)
            printf(" %04x", prog[i].w[k]);
        printf("\n");
    }
}

/* the interpreter alone, for as many instructions as the translator ran
 * (and then the instruction that raised its exception, if one did) */
static void interpret(uint64_t count, bool vec)
{
    struct m68k_cpu *b = &sb.cpu;
    for (int guard = 0; guard < 10000000; guard++) {
        if (b->instructions >= count && !vec)
            break;
        if (getenv("TRACE"))
            printf("  pc %06x d %08x %08x %08x %08x %08x %08x %08x %08x a %08x %08x %08x %08x %08x %08x %08x %08x\n", b->pc,
                   b->d[0], b->d[1], b->d[2], b->d[3], b->d[4], b->d[5], b->d[6], b->d[7],
                   b->a[0], b->a[1], b->a[2], b->a[3], b->a[4], b->a[5], b->a[6], b->a[7]);
        if (m68k_step(b) || b->halted)
            break;
    }
}

static uint64_t force_budget;

static void random_case(int n)
{
    nprog = 1 + (int)pick(MAXI);
    for (int i = 0; i < nprog; i++)
        gen(i);
    for (uint32_t i = 0x2000; i < MEM_SIZE; i += 4) {
        uint32_t v = rnd();
        memcpy(mem_a + i, &v, 4);
    }
    memset(mem_a + STACK - 0x1000, 0, 0x2000);
    layout(mem_a);
    memcpy(mem_b, mem_a, MEM_SIZE);
    uint64_t seed = rs;
    state(&sa.cpu);
    rs = seed;
    state(&sb.cpu);
    m68k_jit_changed(&jit);                              /* the harness wrote memory */
    uint64_t budget = 1 + pick(pick(4) ? 200 : 5000);
    if (force_budget)
        budget = force_budget;
    m68k_jit_run(&jit, &sa.cpu, budget, 0);
    interpret(sa.cpu.instructions, sa.cpu.last_vector != 0);
    if (!same("random", n) && failures <= 3)
        dump();
}

/* hand-written programs */
static void load_words(const uint16_t *wds, int n)
{
    for (int i = 0; i < n; i++) {
        mem_a[CODE + 2 * i] = (uint8_t)(wds[i] >> 8);
        mem_a[CODE + 2 * i + 1] = (uint8_t)wds[i];
    }
    memcpy(mem_b, mem_a, MEM_SIZE);
    uint64_t seed = rs;
    state(&sa.cpu);
    rs = seed;
    state(&sb.cpu);
    m68k_jit_changed(&jit);
}

static void run_both(const char *name, uint64_t budget)
{
    m68k_jit_run(&jit, &sa.cpu, budget, 0);
    interpret(sa.cpu.instructions, sa.cpu.last_vector != 0);
    same(name, 0);
}

static void hand_tests(void)
{
    /* a loop: D0 counts 20000 down, D1 adds up; blocks linked */
    static const uint16_t loop[] = {
        0x203c, 0x0000, 0x4e20,         /* move.l #20000,d0 */
        0x7200,                         /* moveq #0,d1 */
        0xd280,                         /* L: add.l d0,d1 */
        0x5380,                         /* subq.l #1,d0 */
        0x66fa,                         /* bne L */
        0xa000,
    };
    uint64_t links = jit.links;
    load_words(loop, 8);
    run_both("loop", 1000000);
    if (sa.cpu.d[1] != 200010000u || sa.cpu.last_vector != 10) {
        printf("FAIL loop: d1 %u vector %d\n", sa.cpu.d[1], sa.cpu.last_vector);
        failures++;
    }
    if (jit.links == links) {
        printf("FAIL loop: no blocks linked\n");
        failures++;
    }

    /* code that changes itself: the second time round, an ADDQ becomes NOP */
    static const uint16_t smc[] = {
        0x7000,                         /* moveq #0,d0 */
        0x7401,                         /* moveq #1,d2 */
        0x5280,                         /* L: addq.l #1,d0   (at CODE+4) */
        0x33fc, 0x4e71, 0x000f, 0x0004, /* move.w #$4e71,CODE+4 */
        0x51ca, 0xfff4,                 /* dbf d2,L */
        0xa000,
    };
    load_words(smc, 10);
    run_both("self-modifying", 1000);
    if (sa.cpu.d[0] != 1) {
        printf("FAIL self-modifying: d0 %u (1 wanted)\n", sa.cpu.d[0]);
        failures++;
    }

    /* the same code run again after the harness changed it */
    static const uint16_t first[] = { 0x7005, 0xa000 };   /* moveq #5,d0 */
    static const uint16_t second[] = { 0x7009, 0xa000 };  /* moveq #9,d0 */
    load_words(first, 2);
    run_both("changed 1", 100);
    load_words(second, 2);
    run_both("changed 2", 100);
    if (sa.cpu.d[0] != 9) {
        printf("FAIL changed: d0 %u (9 wanted)\n", sa.cpu.d[0]);
        failures++;
    }

    /* stopping at a return address, as callbacks into 68k code do */
    static const uint16_t call[] = {
        0x4eb9, 0x000f, 0x000c,         /* jsr CODE+12 */
        0x7203,                         /* moveq #3,d1 (not run: stop_pc) */
        0xa000, 0x4e71,
        0x7007,                         /* CODE+12: moveq #7,d0 */
        0x4e75,                         /* rts */
    };
    load_words(call, 8);
    m68k_jit_run(&jit, &sa.cpu, 1000, CODE + 6);
    if (sa.cpu.pc != CODE + 6 || sa.cpu.d[0] != 7 || sa.cpu.instructions != 3) {
        printf("FAIL stop_pc: pc %06x d0 %u count %llu\n", sa.cpu.pc, sa.cpu.d[0], (unsigned long long)sa.cpu.instructions);
        failures++;
    }
}

int main(int argc, char **argv)
{
    int cases = argc > 1 ? atoi(argv[1]) : 3000;
    void *code = mmap(NULL, CODE_BYTES, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (code == MAP_FAILED) {
        printf("test_m68kjit: no executable memory\n");
        return 1;
    }
    setup(&sa, mem_a, true);
    setup(&sb, mem_b, false);
    m68k_jit_init(&jit, mem_a, MEM_SIZE, code, CODE_BYTES, map, src_buf, SRC_BYTES);
    hand_tests();
    uint64_t total = 0;
    if (argc > 2) {                     /* debugging: case argv[2], with budgets 1, 2, ... */
        int which = atoi(argv[2]);
        for (int n = 0; n < which; n++)
            random_case(n);
        uint64_t seed = rs;
        for (force_budget = 1; force_budget < 400; force_budget++) {
            rs = seed;
            m68k_jit_flush(&jit);
            int f = failures;
            random_case(which);
            if (failures != f) {
                printf("first failing budget %llu (ran %llu)\n", (unsigned long long)force_budget,
                       (unsigned long long)sa.cpu.instructions);
                break;
            }
        }
        return 1;
    }
    for (int n = 0; n < cases; n++) {
        random_case(n);
        total += sa.cpu.instructions;
    }
    printf("test_m68kjit: %d cases, %llu instructions; %llu blocks, %llu links, %llu fallbacks, %llu checks, "
           "%llu changed, %llu flushes\n",
           cases, (unsigned long long)total, (unsigned long long)jit.blocks, (unsigned long long)jit.links,
           (unsigned long long)jit.fallbacks, (unsigned long long)jit.checks, (unsigned long long)jit.changed,
           (unsigned long long)jit.flushes);
    if (failures) {
        printf("test_m68kjit: %d failures\n", failures);
        return 1;
    }
    printf("test_m68kjit: all passed\n");
    return 0;
}
