/* The 3D core of the BCM2711 (V3D 4.2, "VideoCore VI"): power, its own
 * memory map, and jobs of control lists (original; docs/3D.md). Register
 * places and the order of things are facts read from the open Linux driver
 * (drivers/gpu/drm/v3d, bcm2835-power.c); no code is taken from it.
 *
 * The core sees memory only through its page table, and ours shows it one
 * block and nothing else: a mistake in a list cannot reach the rest of the
 * machine. Everything is tried out on a small picture before a program may
 * use it; if that comes out wrong, 3D stays with the processor. */
#include "v3d.h"
#include "board.h"
#include "cache.h"
#include "kprintf.h"
#include "mbox.h"
#include "mmio.h"
#include "pmm.h"
#include "timer.h"

const char *v3d_status = "not tried";

/* ---- registers ---- */
enum {
    PM_GRAFX = 0x10010c, V3D_OUT_OF_RESET = 1 << 6,     /* power management */
    ASB_SLAVE = 0xc11008, ASB_MASTER = 0xc1100c, ASB_STOP = 1, ASB_STOPPED = 2,         /* the bridge to memory */
    PASSWORD = 0x5a000000,

    HUB = 0xc00000,
    HUB_IDENT1 = HUB + 0x0c, HUB_INT_STATUS = HUB + 0x50, HUB_INT_CLEAR = HUB + 0x58, HUB_INT_HIDE = HUB + 0x60, HUB_INT_SHOW = HUB + 0x64,
    MMU_CACHE = HUB + 0x1000, MMU = HUB + 0x1200, MMU_TABLE = HUB + 0x1204, MMU_WHO = HUB + 0x122c, MMU_ILLEGAL = HUB + 0x1230, MMU_WHERE = HUB + 0x1234,

    CORE = 0xc04000,
    CORE_IDENT0 = CORE + 0x00, CORE_IDENT1 = CORE + 0x04,
    SLICE_CACHES = CORE + 0x24, L2_CONTROL = CORE + 0x30, L2_FROM = CORE + 0x34, L2_TO = CORE + 0x38,
    INT_STATUS = CORE + 0x50, INT_CLEAR = CORE + 0x58, INT_HIDE = CORE + 0x60, INT_SHOW = CORE + 0x64,
    BIN_STATE = CORE + 0x15c, BIN_START = CORE + 0x160, RENDER_START = CORE + 0x164, BIN_END = CORE + 0x168, RENDER_END = CORE + 0x16c,
    BIN_TILES = CORE + 0x170, BIN_TILES_SIZE = CORE + 0x174,
    MORE_AT = CORE + 0x308, MORE_SIZE = CORE + 0x30c, ERRORS = CORE + 0xf20
};
enum { RENDERED = 1, BINNED = 2, WANTS_MORE = 4, CORE_INTS = 0x2f };            /* INT_* */
enum { HUB_BAD = 1 << 3 | 1 << 4 | 1 << 5 };                                    /* a stray address, of three kinds */
enum { CLOCK_V3D = 5, TABLE_PAGES = 1024, MB_LIMIT = 1 << 30 };

static uint8_t *block;                  /* the memory the core may see: the same address for it and for us */
static uint32_t *table;                 /* a word for each 4 KB of the core's 4 GB */
static bool ready;
static int failures;
static uint32_t took;

/* ---- waiting ---- */
static bool until_clear(uint32_t reg, uint32_t bits, uint32_t us)
{
    uint64_t t = timer_us();
    while (mmio_read(reg) & bits)
        if (timer_us() - t > us)
            return !(mmio_read(reg) & bits);
    return true;
}

/* ---- power ---- */
void v3d_clock_on(void)
{
    if (board.soc != SOC_BCM2711)
        return;
    uint32_t id = CLOCK_V3D, rate = 0;
    if (!mbox_tag(TAG_GET_MAX_CLOCK_RATE, &id, &rate, 1) || rate < 100000000 || rate > 1000000000)
        rate = 500000000;
    mbox_begin();
    mbox[0] = 9 * 4; mbox[1] = MBOX_REQUEST;
    mbox[2] = TAG_SET_CLOCK_RATE; mbox[3] = 12; mbox[4] = 0;
    mbox[5] = CLOCK_V3D; mbox[6] = rate; mbox[7] = 0;
    mbox[8] = MBOX_TAG_LAST;
    uint32_t hz = mbox_call(MBOX_CH_PROP) ? mbox[6] : 0;
    mbox_end();
    if (hz)
        kprintf("3d: clock %u MHz\n", hz / 1000000);
    else
        kprintf("3d: the firmware would not set the clock to %u MHz\n", rate / 1000000);
}

static bool bridge(uint32_t reg, bool open)
{
    uint32_t v = mmio_read(reg) & 0xffffff;
    mmio_write(reg, PASSWORD | (open ? v & ~(uint32_t)ASB_STOP : v | ASB_STOP));
    if (open)
        return until_clear(reg, ASB_STOPPED, 100);
    uint64_t t = timer_us();
    while (!(mmio_read(reg) & ASB_STOPPED))
        if (timer_us() - t > 100)
            return false;
    return true;
}

static bool power_cycle(void)
{
    bridge(ASB_SLAVE, false);
    bridge(ASB_MASTER, false);
    mmio_write(PM_GRAFX, PASSWORD | (mmio_read(PM_GRAFX) & 0xffffff & ~(uint32_t)V3D_OUT_OF_RESET));
    delay_us(10);
    mmio_write(PM_GRAFX, PASSWORD | (mmio_read(PM_GRAFX) & 0xffffff) | V3D_OUT_OF_RESET);
    delay_us(10);
    return bridge(ASB_MASTER, true) && bridge(ASB_SLAVE, true);
}

/* ---- the core's memory map ---- */
static bool map_on(void)
{
    mmio_write(MMU_TABLE, (uint32_t)((uintptr_t)table >> 12));
    mmio_write(MMU, 1 | 1 << 10 | 1 << 11 | 1 << 16 | 1 << 18 | 1 << 19 | 1 << 25 | 1 << 26);   /* on; stop at any stray address, and say so */
    mmio_write(MMU_ILLEGAL, (uint32_t)((uintptr_t)(block + V3D_BLOCK) >> 12) | 1u << 31);       /* strays land in a spare page */
    mmio_write(MMU_CACHE, 1);
    if (!until_clear(MMU, 1 << 7, 100))
        return false;
    mmio_write(MMU, mmio_read(MMU) | 1 << 2);           /* forget old entries */
    mmio_write(MMU_CACHE, 1 | 2);
    return until_clear(MMU, 1 << 7, 100) && until_clear(MMU_CACHE, 4, 100);
}

static const char *bring_up(void)
{
    if (!power_cycle())
        return "the bridge to memory did not open";
    uint32_t id = mmio_read(HUB_IDENT1), c0 = mmio_read(CORE_IDENT0), c1 = mmio_read(CORE_IDENT1);
    if ((c0 & 0xffffff) != 0x443356 || c0 >> 24 != 4) {         /* "V3D", 4 */
        kprintf("3d: core says %08x %08x, hub %08x\n", c0, c1, id);
        return "this is not a core I know";
    }
    mmio_write(L2_FROM, 0);
    mmio_write(L2_TO, ~0u);
    if (!map_on())
        return "its memory map did not start";
    /* Reported in the status registers, where we look: no interrupt is taken. */
    mmio_write(INT_CLEAR, CORE_INTS);
    mmio_write(HUB_INT_CLEAR, HUB_BAD);
    mmio_write(INT_HIDE, ~(uint32_t)CORE_INTS);
    mmio_write(INT_SHOW, CORE_INTS);
    mmio_write(HUB_INT_HIDE, ~(uint32_t)HUB_BAD);
    mmio_write(HUB_INT_SHOW, HUB_BAD);
    return NULL;
}

/* ---- jobs ---- */
static void forget_caches(void)
{
    mmio_write(L2_CONTROL, 1);
    mmio_write(SLICE_CACHES, 0x0f0f0f0f);
}

static bool wait_for(uint32_t what, uint32_t us, const char *name)
{
    uint64_t t = timer_us();
    uint32_t given = 0;
    for (;;) {
        uint32_t s = mmio_read(INT_STATUS);
        if (s & WANTS_MORE && what == BINNED) {
            mmio_write(INT_CLEAR, WANTS_MORE);
            if (given < V3D_MORE_SIZE && !(s & BINNED)) {
                mmio_write(MORE_AT, (uint32_t)(uintptr_t)block + V3D_MORE + given);
                mmio_write(MORE_SIZE, V3D_MORE_SIZE / 4);
                given += V3D_MORE_SIZE / 4;
            }
        }
        uint32_t bad = mmio_read(HUB_INT_STATUS) & HUB_BAD;
        if ((s & what) && !bad) {
            mmio_write(INT_CLEAR, what);
            return true;
        }
        if (bad || timer_us() - t > us) {
            kprintf("3d: the %s pass %s: int %x, errors %x, stray %x by %x at %x\n", name, bad ? "reached outside its memory" : "did not finish",
                    s, mmio_read(ERRORS), bad, mmio_read(MMU_WHO), mmio_read(MMU_WHERE));
            return false;
        }
    }
}

static bool run(const struct v3d_job *j)
{
    mmio_write(INT_CLEAR, CORE_INTS);
    mmio_write(HUB_INT_CLEAR, HUB_BAD);
    mmio_write(MORE_SIZE, 0);
    forget_caches();
    mmio_write(BIN_TILES, j->tiles);
    mmio_write(BIN_TILES_SIZE, j->tiles_size);
    mmio_write(BIN_STATE, j->state | 1 << 1);
    mmio_write(BIN_START, j->bin);
    mmio_write(BIN_END, j->bin_end);                    /* off it goes */
    if (!wait_for(BINNED, 250000, "bin"))
        return false;
    forget_caches();
    mmio_write(RENDER_START, j->render);
    mmio_write(RENDER_END, j->render_end);
    return wait_for(RENDERED, 250000, "render");
}

static const uint32_t *draw(const struct v3d_scene *s, const struct v3d_vertex *v, uint32_t nv)
{
    struct v3d_job j;
    if (nv > V3D_MAX_VERTICES || !v3d_put_lists(block, (uint32_t)(uintptr_t)block, s, &j))
        return NULL;
    uint64_t t = timer_us();
    memcpy(block + V3D_VERTS, v, nv * sizeof *v);
    dcache_clean_range((uintptr_t)block + V3D_VERTS, nv * sizeof *v);
    dcache_clean_range((uintptr_t)block + V3D_LISTS, V3D_LISTS_END - V3D_LISTS);
    uintptr_t px = (uintptr_t)block + V3D_PIXELS;
    size_t bytes = v3d_stride(s->w) * s->h;
    dcache_invalidate_range(px, bytes);                 /* nothing of ours may be written over it later ... */
    if (!run(&j))
        return NULL;
    dcache_invalidate_range(px, bytes);                 /* ... and nothing read ahead meanwhile counts */
    took = (uint32_t)(timer_us() - t);
    return (const uint32_t *)px;
}

/* ---- trying it out ---- */
enum { TW = 96, TH = 64 };
static const char *try_out(void)
{
    /* Eye 48 pixels from the picture: at z 4800 a pixel is 100 across.
     * A red square far off; a green one nearer, over its lower right, drawn
     * first; half-clear blue over the left of both; a white triangle partly
     * behind the eye, which must be cut off, not turned over. */
#define SQUARE(x0, y0, x1, y1, z, r, g, b, a) \
    { x0, y0, z, r, g, b, a }, { x1, y0, z, r, g, b, a }, { x1, y1, z, r, g, b, a }, { x0, y0, z, r, g, b, a }, { x1, y1, z, r, g, b, a }, { x0, y1, z, r, g, b, a }
    static const struct v3d_vertex v[] = {
        SQUARE(0, -1000, 2000, 1000, 4800, 0, 255, 0, 255),
        SQUARE(-4000, -2000, 2000, 4000, 9600, 255, 0, 0, 255),
        { 3300, 6000, 4800, 255, 255, 255, 255 }, { 4300, 6000, 4800, 255, 255, 255, 255 }, { -6396, -19600, -9600, 255, 255, 255, 255 },
        SQUARE(-3000, -1500, 1000, 500, 4000, 0, 0, 128, 128),
    };
    static const struct v3d_batch b[] = { { 0, 15, 1 }, { 15, 6, 0 } };
    static const struct { uint8_t x, y, r, g, b, a; } want[] = {
        { 2, 2, 0, 0, 0, 0 }, { 93, 61, 255, 255, 255, 255 }, { 75, 61, 0, 0, 0, 0 }, { 30, 14, 255, 0, 0, 255 }, { 54, 16, 255, 0, 0, 255 },
        { 64, 26, 0, 255, 0, 255 }, { 64, 38, 0, 255, 0, 255 }, { 54, 39, 0, 127, 128, 255 }, { 30, 39, 127, 0, 128, 255 },
        { 30, 46, 0, 0, 128, 128 }, { 14, 39, 0, 0, 128, 128 }, { 64, 52, 0, 0, 0, 0 }, { 89, 2, 255, 255, 255, 255 }, { 80, 32, 0, 0, 0, 0 },
    };
    struct v3d_scene s = { TW, TH, 48, 300, 1 << 22, b, 2 };
    memset(block + V3D_PIXELS, 0x55, TW * TH * 4);
    dcache_clean_range((uintptr_t)block + V3D_PIXELS, v3d_stride(TW) * TH);
    const uint32_t *px = draw(&s, v, ARRAY_SIZE(v));
    if (!px)
        return "the test picture was not finished";
    int wrong = 0;
    for (int i = 0; i < (int)ARRAY_SIZE(want); i++) {
        const uint8_t *p = (const uint8_t *)(px + want[i].y * TW + want[i].x), *q = &want[i].r;
        bool ok = true;
        for (int k = 0; k < 4; k++)
            ok = ok && p[k] <= q[k] + 2 && p[k] + 2 >= q[k];
        if (!ok) {
            if (!wrong++)
                kprintf("3d: at %d,%d the test picture is %u %u %u %u, not %u %u %u %u\n", want[i].x, want[i].y, p[0], p[1], p[2], p[3], q[0], q[1], q[2], q[3]);
        }
    }
    if (wrong) {
        kprintf("3d: %d of %d dots wrong\n", wrong, (int)ARRAY_SIZE(want));
        return "the test picture came out wrong";
    }
    return NULL;
}

bool v3d_start(void)
{
    if (ready)
        return true;
    if (board.soc != SOC_BCM2711) {
        v3d_status = "by the processor (this board's 3D chip has no driver)";
        return false;
    }
    size_t pages = V3D_BLOCK / 4096 + 1;
    if (!table)
        table = (uint32_t *)(uintptr_t)pmm_alloc_below(TABLE_PAGES, MB_LIMIT);
    if (!block)
        block = (uint8_t *)(uintptr_t)pmm_alloc_below(pages, MB_LIMIT);
    if (!table || !block) {
        v3d_status = "by the processor (no memory for the 3D chip)";
        return false;
    }
    memset(table, 0, TABLE_PAGES * 4096);
    for (size_t i = 0; i < pages; i++) {
        uint32_t page = (uint32_t)((uintptr_t)block >> 12) + (uint32_t)i;
        table[page] = page | 1u << 28 | 1u << 29;       /* there, and may be written */
    }
    dcache_clean_range((uintptr_t)table, TABLE_PAGES * 4096);
    memset(block, 0, V3D_BLOCK + 4096);
    v3d_put_code(block);
    dcache_clean_range((uintptr_t)block, V3D_BLOCK + 4096);

    const char *wrong = bring_up();
    if (!wrong) {
        uint32_t id = mmio_read(HUB_IDENT1);
        kprintf("3d: V3D %u.%u, %u core, %08x\n", id & 15, id >> 4 & 15, id >> 8 & 15, mmio_read(CORE_IDENT1));
        wrong = try_out();
    }
    if (wrong) {
        static char s[96];
        ksnprintf(s, sizeof s, "by the processor (3D chip: %s)", wrong);
        v3d_status = s;
        kprintf("3d: %s\n", wrong);
        return false;
    }
    kprintf("3d: the test picture is right (%u us)\n", took);
    v3d_status = "by the 3D chip";
    ready = true;
    return true;
}

bool v3d_ready(void) { return ready; }
uint32_t v3d_last_us(void) { return took; }

const uint32_t *v3d_draw(const struct v3d_scene *s, const struct v3d_vertex *v, uint32_t nv)
{
    if (!ready)
        return NULL;
    if (!s->w || !s->h || s->w > V3D_MAXW || s->h > V3D_MAXH || !s->focal || !s->near || s->far <= s->near ||
        s->nbatches > V3D_MAX_BATCHES || nv > V3D_MAX_VERTICES)
        return NULL;                    /* the caller's mistake, not the chip's */
    for (uint32_t i = 0; i < s->nbatches; i++)
        if (s->batches[i].first > nv || s->batches[i].count > nv - s->batches[i].first)
            return NULL;
    const uint32_t *px = draw(s, v, nv);
    if (px) {
        failures = 0;
        return px;
    }
    if (++failures >= 3 || bring_up()) {
        kprintf("3d: given up on the chip\n");
        v3d_status = "by the processor (the 3D chip stopped)";
        ready = false;
    }
    return NULL;
}
