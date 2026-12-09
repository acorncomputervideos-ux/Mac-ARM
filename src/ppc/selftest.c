/*
 * A boot-time check that the PowerPC interpreter runs on this machine
 * (original code; docs/PPC.md). The full tests are host-side
 * (tests/host/test_ppc.c); this one makes sure the kernel build works,
 * the assembly setjmp/longjmp that ends a faulting instruction included:
 *
 *   0000  li r3,0            0010  stw r3,0x100(0)
 *   0004  li r4,100          0014  lwz r5,0x1000(0)     -> DSI, dar 0x1000
 *   0008  add r3,r3,r4
 *   000c  addic. r4,r4,-1 ; bne 0008   (0x000c, 0x0010; stw follows)
 *
 * and, first, a little floating point in software: in single precision,
 * (1/3) * 3 rounds back to exactly 1 (lfs, fdivs, fmadds, stfs).
 */
#include "kprintf.h"
#include "ppc/ppc.h"
#include "ppc/selftest.h"

#include <stddef.h>

#define MEM_SIZE 0x200

static uint8_t mem[MEM_SIZE];
static struct ppc_cpu cpu;

static void need(uint32_t a, uint32_t n, bool write)
{
    if (a >= MEM_SIZE || MEM_SIZE - a < n)
        ppc_bus_error(&cpu, a, write);
}
static uint8_t r8(void *c, uint32_t a) { (void)c; need(a, 1, false); return mem[a]; }
static uint16_t r16(void *c, uint32_t a) { (void)c; need(a, 2, false); return (uint16_t)(mem[a] << 8 | mem[a + 1]); }
static uint32_t r32(void *c, uint32_t a) { return (uint32_t)r16(c, a) << 16 | r16(c, a + 2); }
static void w8(void *c, uint32_t a, uint8_t v) { (void)c; need(a, 1, true); mem[a] = v; }
static void w16(void *c, uint32_t a, uint16_t v) { w8(c, a, (uint8_t)(v >> 8)); w8(c, a + 1, (uint8_t)v); }
static void w32(void *c, uint32_t a, uint32_t v) { w16(c, a, (uint16_t)(v >> 16)); w16(c, a + 2, (uint16_t)v); }

bool ppc_selftest(void)
{
    static const uint32_t code[] = {
        0xC0200180,     /* lfs f1,0x180(0)      1.0 */
        0xC0400184,     /* lfs f2,0x184(0)      3.0 */
        0xEC611024,     /* fdivs f3,f1,f2 */
        0xECA3F8BA,     /* fmadds f5,f3,f2,f31 (f31 = 0): 1/3 * 3 */
        0xD0A00188,     /* stfs f5,0x188(0) */
        0x38600000,     /* li r3,0 */
        0x38800064,     /* li r4,100 */
        0x7C632214,     /* add r3,r3,r4 */
        0x3484FFFF,     /* addic. r4,r4,-1 */
        0x4082FFF8,     /* bne -8 */
        0x90600100,     /* stw r3,0x100(0) */
        0x80A01000,     /* lwz r5,0x1000(0) */
    };
    for (unsigned i = 0; i < MEM_SIZE; i++)
        mem[i] = 0;
    for (unsigned i = 0; i < sizeof code / sizeof code[0]; i++)
        w32(NULL, 4 * i, code[i]);
    w32(NULL, 0x180, 0x3F800000);
    w32(NULL, 0x184, 0x40400000);

    struct ppc_bus bus = { NULL, r8, r16, r32, w8, w16, w32 };
    ppc_init(&cpu, &bus);
    ppc_run(&cpu, 1000);

    bool ok = cpu.ex.vector == PPC_EXC_DSI && cpu.ex.dar == 0x1000 && cpu.pc == 0x2C &&
              cpu.gpr[3] == 5050 && r32(NULL, 0x100) == 5050 && r32(NULL, 0x188) == 0x3F800000;
    kprintf("ppc: interpreter self-test %s\n", ok ? "ok" : "FAILED");
    return ok;
}
