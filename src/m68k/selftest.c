/*
 * A boot-time check that the 68k interpreter runs on this machine
 * (original code; docs/M68K.md). The full tests are host-side
 * (tests/host/test_m68k.c); this one makes sure the kernel build works,
 * the assembly m68k_setjmp/m68k_longjmp included, by running a few
 * instructions on each model:
 *
 *   0400  moveq #0,d0              0408  bne.s 0404
 *   0402  moveq #100,d1            040a  trap #0          -> 0520
 *   0404  add.w d1,d0              040c  move.w $1001,d1  (68000: address error -> 0500)
 *   0406  subq.w #1,d1             0410  stop #$2700
 *   0500  stop #$2700              0520  move.w d0,$0800 ; rte
 */
#include "kprintf.h"
#include "m68k/m68k.h"
#include "m68k/selftest.h"

#define MEM_SIZE 0x1100

static uint8_t mem[MEM_SIZE];

static uint8_t r8(void *ctx, uint32_t a)
{
    if (a >= MEM_SIZE) m68k_bus_error(ctx, a, false);
    return mem[a];
}
static uint16_t r16(void *ctx, uint32_t a)
{
    if (a + 1 >= MEM_SIZE) m68k_bus_error(ctx, a, false);
    return (uint16_t)(mem[a] << 8 | mem[a + 1]);
}
static uint32_t r32(void *ctx, uint32_t a)
{
    return (uint32_t)r16(ctx, a) << 16 | r16(ctx, a + 2);
}
static void w8(void *ctx, uint32_t a, uint8_t v)
{
    if (a >= MEM_SIZE) m68k_bus_error(ctx, a, true);
    mem[a] = v;
}
static void w16(void *ctx, uint32_t a, uint16_t v)
{
    w8(ctx, a, (uint8_t)(v >> 8));
    w8(ctx, a + 1, (uint8_t)v);
}
static void w32(void *ctx, uint32_t a, uint32_t v)
{
    w16(ctx, a, (uint16_t)(v >> 16));
    w16(ctx, a + 2, (uint16_t)v);
}

static void put(uint32_t at, const uint8_t *b, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        mem[at + i] = b[i];
}

static bool run(enum m68k_model model)
{
    static const uint8_t vec[] = { 0, 0, 0x10, 0x00, 0, 0, 0x04, 0x00 };
    static const uint8_t code[] = { 0x70, 0x00, 0x72, 0x64, 0xd0, 0x41, 0x53, 0x41, 0x66, 0xfa, 0x4e, 0x40,
                                    0x32, 0x38, 0x10, 0x01, 0x4e, 0x72, 0x27, 0x00 };
    static const uint8_t addr_err[] = { 0x4e, 0x72, 0x27, 0x00 };
    static const uint8_t trap0[] = { 0x31, 0xc0, 0x08, 0x00, 0x4e, 0x73 };
    static const uint8_t v3[] = { 0, 0, 0x05, 0x00 }, v32[] = { 0, 0, 0x05, 0x20 };
    static const uint8_t marker[] = { 0xab, 0xcd };
    static struct m68k_cpu cpu;

    for (unsigned i = 0; i < MEM_SIZE; i++)
        mem[i] = 0;
    put(0, vec, sizeof vec);
    put(3 * 4, v3, 4);
    put(32 * 4, v32, 4);
    put(0x400, code, sizeof code);
    put(0x500, addr_err, sizeof addr_err);
    put(0x520, trap0, sizeof trap0);
    put(0x1001, marker, sizeof marker);

    struct m68k_bus bus = { &cpu, r8, r16, r32, w8, w16, w32 };
    m68k_init(&cpu, model, &bus);
    m68k_reset(&cpu);
    m68k_run(&cpu, 1000);

    bool ok = cpu.stopped && !cpu.halted && cpu.d[0] == 5050 && mem[0x800] == 0x13 && mem[0x801] == 0xba;
    if (model == M68K_68000) {
        /* the address error's frame: status word, then the address it tried */
        uint32_t sp = cpu.a[7];
        ok = ok && cpu.pc == 0x504 && sp == 0x1000 - 14 && r32(&cpu, sp + 2) == 0x1001;
    } else {
        ok = ok && cpu.pc == 0x414 && (cpu.d[1] & 0xffff) == 0xabcd;   /* the 68020 reads odd addresses */
    }
    return ok;
}

bool m68k_selftest(void)
{
    bool ok0 = run(M68K_68000), ok20 = run(M68K_68020);
    kprintf("m68k: interpreter self-test: 68000 %s, 68020 %s\n", ok0 ? "ok" : "FAILED",
            ok20 ? "ok" : "FAILED");
    return ok0 && ok20;
}
