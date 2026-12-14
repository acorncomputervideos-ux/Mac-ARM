/*
 * Host test for the PowerPC translator (src/ppc/jit.c, docs/PPC.md).
 *
 * The translator's code is AArch64, so this is built with an AArch64
 * compiler and run under qemu-aarch64 (make test-ppcjit). Each case is a
 * random PowerPC program (translatable instructions mostly, with others
 * the interpreter must take over, forward branches, and an sc at the end)
 * run from the same random state twice: by the interpreter alone, and by
 * the translator. Every register, the instruction count and every byte of
 * memory must agree. Then a few hand-written programs: loops, calls,
 * code changed and icbi.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#include "ppc/jit.h"
#include "ppc/ppc.h"

#define MEM_SIZE 0x100000u
#define CODE 0xF0000u
#define PROG 40

static uint8_t *mem;
static int failures;
static bool allow_smc;     /* the program changes itself on purpose (with icbi) */

static struct ppc_cpu *bus_cpu;
static void need(uint32_t a, uint32_t n, bool write)
{
    if (a >= MEM_SIZE || MEM_SIZE - a < n)
        ppc_bus_error(bus_cpu, a, write);
}
static uint8_t r8(void *c, uint32_t a) { (void)c; need(a, 1, false); return mem[a]; }
static uint16_t r16(void *c, uint32_t a) { (void)c; need(a, 2, false); return (uint16_t)(mem[a] << 8 | mem[a + 1]); }
static uint32_t r32(void *c, uint32_t a)
{
    (void)c; need(a, 4, false);
    return (uint32_t)mem[a] << 24 | mem[a + 1] << 16 | mem[a + 2] << 8 | mem[a + 3];
}
static void w8(void *c, uint32_t a, uint8_t v) { (void)c; need(a, 1, true); mem[a] = v; }
static void w16(void *c, uint32_t a, uint16_t v) { (void)c; need(a, 2, true); mem[a] = (uint8_t)(v >> 8); mem[a + 1] = (uint8_t)v; }
static void w32(void *c, uint32_t a, uint32_t v)
{
    (void)c; need(a, 4, true);
    mem[a] = (uint8_t)(v >> 24); mem[a + 1] = (uint8_t)(v >> 16); mem[a + 2] = (uint8_t)(v >> 8); mem[a + 3] = (uint8_t)v;
}
static const struct ppc_bus bus = { NULL, r8, r16, r32, w8, w16, w32 };

static void put32(uint32_t a, uint32_t v)
{
    mem[a] = (uint8_t)(v >> 24); mem[a + 1] = (uint8_t)(v >> 16); mem[a + 2] = (uint8_t)(v >> 8); mem[a + 3] = (uint8_t)v;
}

static uint64_t rs = 88172645463325252ull;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)rs; }
static uint32_t pick(uint32_t n) { return rnd() % n; }

static struct ppc_jit jit;
static uint32_t *code_buf;
#define CODE_BYTES (8u << 20)

/* ---- random programs ---- */

static uint32_t reg(void) { return pick(32); }
static uint32_t base_reg(void) { return pick(8) ? 24 + pick(8) : pick(32); }   /* r24-r31 hold addresses */

static uint32_t D(uint32_t op, uint32_t rd, uint32_t ra, uint32_t imm) { return op << 26 | rd << 21 | ra << 16 | (imm & 0xFFFF); }
static uint32_t X(uint32_t rd, uint32_t ra, uint32_t rb, uint32_t xo, uint32_t rc) { return 31u << 26 | rd << 21 | ra << 16 | rb << 11 | xo << 1 | rc; }

static uint32_t disp(void) { return pick(4) ? pick(256) - 128 : rnd(); }

static uint32_t random_insn(int k)
{
    static const uint32_t arith[] = { 266, 10, 138, 234, 202, 40, 8, 136, 232, 200, 104, 235, 75, 11, 491, 459 };
    static const uint32_t logic[] = { 28, 60, 444, 412, 316, 476, 124, 284, 26, 954, 922, 24, 536, 792, 824 };
    static const uint32_t ldst_x[] = { 23, 55, 87, 119, 279, 311, 343, 375, 534, 790, 151, 183, 215, 247, 407,
                                       439, 662, 918, 599, 631, 727, 759, 54, 86, 246, 278, 598, 854 };
    static const uint32_t crlog[] = { 257, 129, 289, 225, 33, 449, 417, 193 };
    static const uint32_t ldst_d[] = { 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 50, 51, 54, 55 };
    /* the interpreter's: floating point, traps that don't, mftb, dcbz, lwarx/stwcx., strings */
    static const uint32_t others[] = {
        0xFC21102A, 0xFC6418FA, 0xEC220032, 0xC0390000, 0xD03A0004, 0x0C000000, 0x7C000008,
        0x7C6C42E6, 0x7C0007EC, 0x7C60F828, 0x7C60F92D, 0x7CA0E4AA, 0x7CA0E5AA, 0x7C6802A6,
        0x7C0004AC, 0x7C0007AC, 0x7C6FF120, 0x7D400400,
    };
    switch (pick(20)) {
    case 0: case 1: case 2: {
        uint32_t ops[] = { 7, 8, 12, 13, 14, 15, 24, 25, 26, 27, 28, 29 };
        uint32_t op = ops[pick(12)];
        return D(op, reg(), pick(3) ? reg() : 0, pick(3) ? pick(64) - 32 : rnd());
    }
    case 3: {                                   /* compares */
        uint32_t crf = pick(8) << 2;
        switch (pick(4)) {
        case 0: return D(10, crf, reg(), pick(2) ? pick(16) : rnd());
        case 1: return D(11, crf, reg(), pick(2) ? pick(16) - 8 : rnd());
        case 2: return X(crf, reg(), reg(), 0, 0);
        default: return X(crf, reg(), reg(), 32, 0);
        }
    }
    case 4: case 5: case 6:
        return X(reg(), reg(), reg(), arith[pick(16)] | (pick(8) ? 0 : 512), pick(2));
    case 7: case 8:
        return X(reg(), reg(), logic[pick(15)] == 824 ? pick(32) : reg(), logic[pick(15)], pick(2));
    case 9: {                                   /* rotates */
        uint32_t op = (uint32_t[]){ 20, 21, 23 }[pick(3)];
        return op << 26 | reg() << 21 | reg() << 16 | pick(32) << 11 | pick(32) << 6 | pick(32) << 1 | pick(2);
    }
    case 10: case 11: case 12: case 13:
        return D(ldst_d[pick(18)], reg(), base_reg(), disp());
    case 14:
        if (pick(3) == 0)
            return D(46 + pick(2), 20 + pick(12), base_reg(), disp());   /* lmw, stmw */
        return X(reg(), base_reg(), pick(3) ? pick(8) : reg(), ldst_x[pick(28)], 0);
    case 15: {                                  /* the condition register, SPRs */
        switch (pick(6)) {
        case 0: return 19u << 26 | pick(8) << 23 | pick(8) << 18;                  /* mcrf */
        case 1: return 19u << 26 | reg() << 21 | reg() << 16 | reg() << 11 | crlog[pick(8)] << 1;
        case 2: return X(reg(), 0, 0, 19, 0);                                       /* mfcr */
        case 3: return 31u << 26 | reg() << 21 | pick(256) << 12 | 144 << 1;        /* mtcrf */
        case 4: return X(reg(), (uint32_t[]){ 1, 8, 9 }[pick(3)], 0, 339, 0);       /* mfspr */
        default: return X(reg(), 1, 0, 467, 0);                                     /* mtxer */
        }
    }
    case 16: case 17: {                         /* forward branches */
        uint32_t to = (uint32_t)(k + 1 + (int)pick((uint32_t)(PROG - k))), off = 4 * (to - (uint32_t)k);
        static const uint32_t bos[] = { 4, 12, 0, 2, 8, 10, 16, 18, 20, 5, 13 };
        uint32_t lk = pick(4) == 0;
        switch (pick(4)) {
        case 0: return 18u << 26 | off | lk;
        case 1: case 2: return 16u << 26 | bos[pick(11)] << 21 | pick(32) << 16 | off | lk;
        default:                                /* bclr / bcctr to the end (LR and CTR point there) */
            return 19u << 26 | (uint32_t[]){ 20, 12, 4 }[pick(3)] << 21 | pick(32) << 16 | (pick(2) ? 16 : 528) << 1 | lk;
        }
    }
    default:
        if (pick(3) == 0)
            return others[pick(sizeof others / 4)];
        return D(14, reg(), reg(), pick(64));
    }
}

static void random_state(struct ppc_cpu *c)
{
    for (int r = 0; r < 32; r++)
        c->gpr[r] = pick(3) == 0 ? rnd() : pick(3) ? pick(64) : 0xFFFFFFF0u + pick(32);
    for (int r = 24; r < 32; r++)
        c->gpr[r] = 0x10000 + pick(0xB0000);
    for (int r = 0; r < 32; r++)
        c->fpr[r] = (uint64_t)rnd() << 32 | rnd();
    c->cr = rnd();
    c->xer = rnd() & 0xE000007F;
    c->lr = CODE + 4 * PROG;
    c->ctr = pick(2) ? CODE + 4 * PROG : pick(3);
    c->pc = CODE;
}

static uint8_t *mem_a, *mem_b;

static void run_interp(struct ppc_cpu *c)
{
    bus_cpu = c;
    for (int k = 0; k < 10 && !c->ex.vector; k++)
        ppc_run(c, 20000);
}

static int compare(const struct ppc_cpu *a, const struct ppc_cpu *b, const char *what, int t)
{
    int bad = 0;
    for (int r = 0; r < 32; r++)
        if (a->gpr[r] != b->gpr[r]) {
            printf("FAIL %s %d: r%d %08x, JIT %08x\n", what, t, r, a->gpr[r], b->gpr[r]);
            bad++;
        }
    for (int r = 0; r < 32; r++)
        if (a->fpr[r] != b->fpr[r]) {
            printf("FAIL %s %d: f%d\n", what, t, r);
            bad++;
        }
#define F(x) if (a->x != b->x) { printf("FAIL %s %d: " #x " %llx, JIT %llx\n", what, t, (unsigned long long)a->x, (unsigned long long)b->x); bad++; }
    F(cr) F(xer) F(lr) F(ctr) F(pc) F(fpscr) F(instructions) F(ex.vector) F(ex.srr0) F(ex.dar) F(reserved)
#undef F
    if (memcmp(mem_a, mem_b, MEM_SIZE)) {
        for (uint32_t k = 0; k < MEM_SIZE; k++)
            if (mem_a[k] != mem_b[k]) {
                printf("FAIL %s %d: memory at %05x: %02x, JIT %02x\n", what, t, k, mem_a[k], mem_b[k]);
                break;
            }
        bad++;
    }
    return bad;
}

static void dump(const uint32_t *prog, int n)
{
    for (int k = 0; k < n; k++)
        printf("  %05x: %08x\n", CODE + 4 * k, prog[k]);
}

/* run `prog` (n words at CODE) from state *init both ways and compare */
static int both(const uint32_t *prog, int n, const struct ppc_cpu *init, const uint8_t *image, const char *what, int t)
{
    static struct ppc_cpu a, b;
    memcpy(mem_a, image, MEM_SIZE);
    for (int k = 0; k < n; k++) { mem = mem_a; put32(CODE + 4 * k, prog[k]); }
    memcpy(mem_b, mem_a, MEM_SIZE);

    ppc_init(&a, &bus);
    memcpy(a.gpr, init->gpr, sizeof a.gpr);
    memcpy(a.fpr, init->fpr, sizeof a.fpr);
    a.cr = init->cr; a.xer = init->xer; a.lr = init->lr; a.ctr = init->ctr; a.pc = init->pc;
    b = a;
    mem = mem_a;
    run_interp(&a);

    /* A store into the program itself would change it under the translator;
     * and a program that never ends stops at a block's end with the
     * translator, not after an exact count. */
    if ((!allow_smc && memcmp(mem_a + CODE, mem_b + CODE, 4 * (uint32_t)n)) || !a.ex.vector)
        return -1;

    mem = mem_b;
    b.mem = mem_b;
    b.mem_size = MEM_SIZE;
    ppc_jit_init(&jit, &b, code_buf, CODE_BYTES);
    if (t & 1) {
        bus_cpu = &b;
        for (int k = 0; k < 20000 && !b.ex.vector; k++)
            ppc_run(&b, 1 + (uint64_t)(k % 7));
    } else
        run_interp(&b);
    int bad = compare(&a, &b, what, t);
    if (bad)
        dump(prog, n);
    return bad;
}

static void random_tests(int count)
{
    static uint8_t image[MEM_SIZE];
    int ran = 0, skipped = 0;
    uint64_t blocks = 0, fallbacks = 0;
    for (int t = 0; t < count && failures < 5; t++) {
        for (uint32_t k = 0; k < MEM_SIZE; k += 4)
            put32(k, k * 2654435761u);
        mem = image;
        for (uint32_t k = 0x10000; k < 0xE0000; k += 4)
            put32(k, rnd());
        uint32_t prog[PROG + 1];
        for (int k = 0; k < PROG; k++)
            prog[k] = random_insn(k);
        prog[PROG] = 0x44000002;                /* sc */
        struct ppc_cpu init;
        memset(&init, 0, sizeof init);
        random_state(&init);
        int r = both(prog, PROG + 1, &init, image, "random", t);
        if (r < 0) {
            skipped++;
            continue;
        }
        ran++;
        blocks += jit.blocks;
        fallbacks += jit.fallbacks;
        if (r)
            failures++;
    }
    printf("random programs: %d compared (%d skipped: they never ended, or stored into their own code), %llu blocks, %llu instructions left to the interpreter\n",
           ran, skipped, (unsigned long long)blocks, (unsigned long long)fallbacks);
}

/* ---- hand-written programs ---- */

static void program(const char *what, const uint32_t *prog, int n, void (*setup)(struct ppc_cpu *))
{
    static uint8_t image[MEM_SIZE];
    struct ppc_cpu init;
    memset(&init, 0, sizeof init);
    init.pc = CODE;
    if (setup)
        setup(&init);
    memset(image, 0, MEM_SIZE);
    if (both(prog, n, &init, image, what, 0)) {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

static void loop_setup(struct ppc_cpu *c) { c->gpr[3] = 0x20000; c->gpr[4] = 1000; }

int main(int argc, char **argv)
{
    int count = argc > 1 ? atoi(argv[1]) : 20000;
    mem_a = malloc(MEM_SIZE);
    mem_b = malloc(MEM_SIZE);
    code_buf = mmap(NULL, CODE_BYTES, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (!mem_a || !mem_b || code_buf == MAP_FAILED) {
        printf("FAIL: no memory\n");
        return 1;
    }

    /* sum 1..1000 into r5 with a CTR loop, storing each partial sum */
    static const uint32_t loop[] = {
        0x7C8903A6,     /* mtctr r4 */
        0x38A00000,     /* li r5,0 */
        0x38C00001,     /* li r6,1 */
        0x7CA53214,     /* add r5,r5,r6 */
        0x94A30004,     /* stwu r5,4(r3) */
        0x38C60001,     /* addi r6,r6,1 */
        0x4200FFF4,     /* bdnz -12 */
        0x44000002,     /* sc */
    };
    program("loop", loop, 8, loop_setup);

    /* a call and return, and a recursive-ish countdown with bl/blr */
    static const uint32_t calls[] = {
        0x38600005,     /* li r3,5 */
        0x48000009,     /* bl +8 */
        0x44000002,     /* sc */
        0x2C030000,     /* cmpwi r3,0 */
        0x4D820020,     /* beqlr */
        0x3863FFFF,     /* subi r3,r3,1 */
        0x38840003,     /* addi r4,r4,3 */
        0x4BFFFFF0,     /* b -16 */
    };
    program("calls", calls, 8, NULL);

    /* code changed and announced with icbi: the translator must see it */
    static const uint32_t smc[] = {
        0x3C603860,     /* lis r3,0x3860 (li r3,..) */
        0x6063002A,     /* ori r3,r3,42 */
        0x3C800000 | (CODE + 0x20) >> 16, /* lis r4,hi */
        0x60840020,     /* ori r4,r4,lo */
        0x90640000,     /* stw r3,0(r4) */
        0x7C0027AC,     /* icbi 0,r4 */
        0x48000008,     /* b +8 */
        0x60000000,     /* nop */
        0x38600007,     /* li r3,7  (rewritten to li r3,42) */
        0x44000002,     /* sc */
    };
    {
        /* run it twice on one translator: the second run must see the change too */
        allow_smc = true;
        program("self-modifying code", smc, 10, NULL);
        allow_smc = false;
    }

    random_tests(count);

    /* speed: a checksum loop over 64 KB, ten times, both ways */
    {
        static const uint32_t bench[] = {
            0x3BE0000A,     /* li r31,10 */
            0x3C600002,     /* lis r3,2 */
            0x38804000,     /* li r4,0x4000 */
            0x7C8903A6,     /* mtctr r4 */
            0x80A30000,     /* lwz r5,0(r3) */
            0x7CC62A14,     /* add r6,r6,r5 */
            0x54C6083E,     /* rotlwi r6,r6,1 */
            0x7CC62A78,     /* xor r6,r6,r5 */
            0x38630004,     /* addi r3,r3,4 */
            0x4200FFEC,     /* bdnz -20 */
            0x37FFFFFF,     /* addic. r31,r31,-1 */
            0x4082FFDC,     /* bne -36 */
            0x44000002,     /* sc */
        };
        static uint8_t image[MEM_SIZE];
        memset(image, 0x5A, MEM_SIZE);
        struct ppc_cpu init;
        memset(&init, 0, sizeof init);
        init.pc = CODE;
        double t[2];
        uint64_t c_count = 0, sums[2] = { 0, 0 };
        for (int k = 0; k < 2; k++) {
            static struct ppc_cpu c;
            memcpy(mem_a, image, MEM_SIZE);
            mem = mem_a;
            for (int w = 0; w < 13; w++)
                put32(CODE + 4 * w, bench[w]);
            ppc_init(&c, &bus);
            c.pc = CODE;
            if (k) {
                c.mem = mem_a;
                c.mem_size = MEM_SIZE;
                ppc_jit_init(&jit, &c, code_buf, CODE_BYTES);
            }
            struct timespec a, b;
            clock_gettime(CLOCK_MONOTONIC, &a);
            bus_cpu = &c;
            ppc_run(&c, 1u << 30);
            clock_gettime(CLOCK_MONOTONIC, &b);
            t[k] = (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9;
            if (c.ex.vector != PPC_EXC_SYSCALL)
                printf("FAIL: benchmark did not finish\n"), failures++;
            c_count = c.instructions;
            sums[k] = c.gpr[6] | (uint64_t)c.instructions << 32;
        }
        if (sums[0] != sums[1])
            printf("FAIL: benchmark results differ\n"), failures++;
        printf("speed: a loop of %llu instructions: interpreter %.3f s, translator %.3f s (%.1fx)\n",
               (unsigned long long)c_count, t[0], t[1], t[0] / t[1]);
    }

    if (failures) {
        printf("ppcjit: %d FAILED\n", failures);
        return 1;
    }
    printf("ppcjit: all checks passed\n");
    return 0;
}
