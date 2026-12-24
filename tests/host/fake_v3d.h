/* A pretend V3D 4.2 core for tests on the host (original; docs/3D.md). It
 * answers the registers src/drivers/v3d.c uses, sees memory only through
 * the page table it is given, reads the control lists packet by packet and
 * draws what they say in its own way (floating point, four samples).
 *
 * It holds this project's understanding of the chip, so it checks that the
 * driver is consistent and complete, not that the chip agrees. It does not
 * run the shaders' machine words: it does what they are meant to do, with
 * the numbers from their uniform streams. The lists themselves were
 * compared with those of the Mesa driver for the same scene.
 *
 * Include this once; it brings in the driver. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <sys/mman.h>
#define mmio_read real_mmio_read
#define mmio_write real_mmio_write
#include "mmio.h"
#undef mmio_read
#undef mmio_write
static uint32_t mmio_read(uint32_t reg);
static void mmio_write(uint32_t reg, uint32_t v);
#include "../../src/gfx/v3dlist.c"
#undef PAIR
#include "../../src/drivers/v3d.c"

/* ---- the kernel around the driver ---- */
struct board_info board = { .soc = SOC_BCM2711 };
uintptr_t mmio_base;
volatile uint32_t mbox[64];
static uint64_t now;
static bool fk_quiet = true;
static char fk_said[4096];
int kprintf(const char *fmt, ...)
{
    size_t n = strlen(fk_said);
    va_list ap; va_start(ap, fmt); int r = vsnprintf(fk_said + n, sizeof fk_said - n, fmt, ap); va_end(ap);
    if (!fk_quiet) fputs(fk_said + n, stdout);
    return r;
}
int ksnprintf(char *b, size_t n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(b, n, fmt, ap); va_end(ap); return r; }
uint64_t timer_us(void) { return now++; }
void delay_us(uint64_t us) { now += us; }
void mbox_begin(void) { }
void mbox_end(void) { }
bool mbox_call(uint8_t ch) { (void)ch; return true; }
bool mbox_tag(uint32_t tag, uint32_t *a, uint32_t *b, int n) { (void)tag; (void)a; (void)n; *b = 500000000; return true; }
uint64_t pmm_alloc_below(size_t pages, uint64_t limit)
{
    static uintptr_t at = 0x10000000;
    void *p = mmap((void *)at, pages * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p != (void *)at || at + pages * 4096 > limit) { perror("mmap"); exit(1); }
    memset(p, 0xa5, pages * 4096);
    at += pages * 4096 + 65536;
    return (uintptr_t)p;
}
void dcache_clean_range(uintptr_t a, size_t n) { (void)a; (void)n; }
void dcache_invalidate_range(uintptr_t a, size_t n) { (void)a; (void)n; }

/* ---- what can be made to go wrong ---- */
static struct { bool stuck_bridge, other_core, no_bin, no_render, stray, colours, no_depth, hungry; } fault;
static int fk_errors;
#define FK(c, ...) do { if (!(c)) { fk_errors++; printf("pretend chip: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- registers ---- */
static uint32_t reg_[0x20000 / 4];      /* the hub and the core */
#define R(r) reg_[((r) - HUB) / 4]
static uint32_t pm, asb_m = 3, asb_s = 3, more_given, more_left;
static bool chip_on(void) { return (pm & V3D_OUT_OF_RESET) && !(asb_m & 3) && !(asb_s & 3); }
static uint8_t *gpu_mem(uint32_t a, uint32_t n, bool write)
{
    uint32_t *t = (uint32_t *)(uintptr_t)((uint64_t)R(MMU_TABLE) << 12);
    FK(R(MMU) & 1, "memory used before its map is on");
    for (uint32_t p = a >> 12; p <= (a + n - 1) >> 12; p++)
        if (!(t[p] & 1u << 28) || (write && !(t[p] & 1u << 29)) || (t[p] & 0xffffff) != p) {
            R(HUB_INT_STATUS) |= 1 << 4;
            R(MMU_WHERE) = a;
            return NULL;
        }
    return (uint8_t *)(uintptr_t)a;
}

static struct fk_draw { uint32_t first, count, record, config; } fk_draws[1000];
static int fk_ndraws, fk_w, fk_h;
static float fk_f(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
static uint32_t fkw(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static int packet_size(int c)
{
    static const struct { uint8_t c, n; } t[] = { { 4, 0 }, { 6, 0 }, { 13, 0 }, { 18, 0 }, { 19, 0 }, { 20, 8 }, { 21, 1 }, { 23, 2 }, { 25, 1 }, { 26, 0 }, { 27, 0 }, { 29, 12 },
        { 36, 9 }, { 54, 4 }, { 56, 1 }, { 64, 4 }, { 71, 1 }, { 74, 1 }, { 83, 1 }, { 84, 4 }, { 86, 8 }, { 87, 4 }, { 88, 0 }, { 91, 4 }, { 92, 4 }, { 96, 3 }, { 98, 4 }, { 99, 0 },
        { 104, 4 }, { 105, 4 }, { 107, 8 }, { 108, 8 }, { 109, 8 }, { 110, 8 }, { 111, 8 }, { 119, 1 }, { 120, 8 }, { 121, 8 }, { 122, 8 }, { 123, 4 }, { 124, 3 }, { 125, 0 }, { 126, 1 } };
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (t[i].c == c) return t[i].n;
    return -1;
}

static void fk_bin(uint32_t at, uint32_t end)
{
    const uint8_t *p = gpu_mem(at, end - at, false), *e = p + (end - at);
    if (!p) return;
    uint32_t config = 0, record = 0;
    bool started = false, flushed = false, clip = false, layers = false;
    fk_ndraws = 0;
    while (p < e) {
        int n = packet_size(*p);
        const uint8_t *q = p + 1;
        FK(n >= 0 && q + n <= e, "bin list: packet %d", *p);
        if (n < 0) return;
        FK(!flushed, "bin list: something after the flush");
        switch (*p) {
        case P_LAYERS: layers = true; break;
        case P_BIN_MODE:
            FK(layers, "no layer count");
            fk_w = (q[4] | q[5] << 8) + 1, fk_h = (q[6] | q[7] << 8) + 1;
            FK(q[1] == 1 << 6 && q[0] == 0, "bin mode %x %x", q[0], q[1]);
            break;
        case P_START_BINNING: started = true; break;
        case P_CLIP: FK(!fkw(q) && fkw(q + 4) == ((uint32_t)fk_w | (uint32_t)fk_h << 16), "clip window"); clip = true; break;
        case P_CONFIG: config = (uint32_t)(q[0] | q[1] << 8 | q[2] << 16); break;
        case P_VIEW_XY: FK(fk_f(fkw(q)) == fk_w * 128 && fk_f(fkw(q + 4)) == fk_h * 128, "viewport size"); break;
        case P_VIEW_OFFSET: FK(fkw(q) == (uint32_t)fk_w * 128 && fkw(q + 4) == (uint32_t)fk_h * 128, "viewport middle"); break;
        case P_SHADER: record = fkw(q) & ~31u; FK((fkw(q) & 31) == 2, "number of attributes"); break;
        case P_DRAW:
            FK(started && clip && record && config && q[0] == 4, "a draw too early");
            fk_draws[fk_ndraws++] = (struct fk_draw){ fkw(q + 5), fkw(q + 1), record, config };
            break;
        case P_FLUSH: flushed = true; break;
        }
        p = q + n;
    }
    FK(flushed, "bin list: no flush");
    int tiles = ((fk_w + 31) / 32) * ((fk_h + 31) / 32);
    FK((int)R(BIN_TILES_SIZE) >= tiles * 64 + 8192 && !(R(BIN_TILES) & 4095), "room for the tile lists");
    gpu_mem(R(BIN_TILES), R(BIN_TILES_SIZE), true);
    FK(R(BIN_STATE) & 2 && !(R(BIN_STATE) & 255 & ~2u), "tile state");
    gpu_mem(R(BIN_STATE) & ~2u, (uint32_t)tiles * 256, true);
}

struct fk_v { double x, y, z, w; uint8_t c[4]; };
static float *fk_depth, *fk_col;
static void fk_tri(const struct fk_v *v, uint32_t config)
{
    double x[3], y[3], z[3];
    for (int i = 0; i < 3; i++)
        x[i] = (v[i].x / v[i].w + 1) * fk_w / 2, y[i] = (v[i].y / v[i].w + 1) * fk_h / 2, z[i] = v[i].z / v[i].w / 2 + .5;
    double a = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (!a) return;
    int x0 = (int)fmax(floor(fmin(x[0], fmin(x[1], x[2]))), 0), x1 = (int)fmin(ceil(fmax(x[0], fmax(x[1], x[2]))), fk_w);
    int y0 = (int)fmax(floor(fmin(y[0], fmin(y[1], y[2]))), 0), y1 = (int)fmin(ceil(fmax(y[0], fmax(y[1], y[2]))), fk_h);
    static const double sx[4] = { .375, .875, .125, .625 }, sy[4] = { .125, .375, .625, .875 };
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++)
            for (int s = 0; s < 4; s++) {
                double px = i + sx[s], py = j + sy[s];
                double b1 = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / a, b2 = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / a;
                if (b1 < 0 || b2 < 0 || b1 + b2 >= 1) continue;
                double d = z[0] + (z[1] - z[0]) * b1 + (z[2] - z[0]) * b2;
                if (d < 0 || d > 1) continue;
                size_t k = ((size_t)j * (size_t)fk_w + (size_t)i) * 4 + (size_t)s;
                if (!fault.no_depth && !((float)d < fk_depth[k])) continue;
                if (config & 1 << 15) fk_depth[k] = (float)d;
                float *c = fk_col + k * 4, keep = 1 - v[2].c[3] / 255.f;
                for (int n = 0; n < 4; n++) c[n] = v[2].c[n] / 255.f + c[n] * keep;
            }
}
static void fk_render(uint32_t at, uint32_t end)
{
    const uint8_t *p = gpu_mem(at, end - at, false), *e = p + (end - at), *tile = NULL, *tile_end = NULL;
    if (!p) return;
    int modes = 0, stores = 0, fw = 0, fh = 0, done = 0, sw = 0, sh = 0;
    bool finished = false;
    while (p < e) {
        int n = packet_size(*p);
        const uint8_t *q = p + 1;
        FK(n >= 0 && q + n <= e && !finished, "render list: packet %d", *p);
        if (n < 0) return;
        switch (*p) {
        case P_RENDER_MODE:
            FK(modes || !(q[0] & 15), "the common mode must be first");
            if (!(q[0] & 15)) FK((q[1] | q[2] << 8) == fk_w && (q[3] | q[4] << 8) == fk_h && q[5] == (1 << 2 | 1 << 7) && !q[6], "render mode");
            modes |= 1 << (q[0] & 15);
            break;
        case P_TILE_LISTS: FK(fkw(q) == R(BIN_TILES), "tile lists"); break;
        case P_SUPERTILES: {
            sw = q[0] + 1, sh = q[1] + 1, fw = q[2], fh = q[3];
            int tw = q[4] | (q[5] & 15) << 8, th = q[5] >> 4 | q[6] << 4;
            FK(modes == 15 && tw == (fk_w + 31) / 32 && th == (fk_h + 31) / 32 && fw == (tw + sw - 1) / sw && fh == (th + sh - 1) / sh && fw * fh <= 256, "supertiles");
            break; }
        case P_STORE: FK((q[0] & 15) == 8, "a store outside the tiles' list"); stores++; break;
        case P_TILE_LIST: tile = gpu_mem(fkw(q), fkw(q + 4) - fkw(q), false), tile_end = tile + (fkw(q + 4) - fkw(q)); break;
        case P_SUPERTILE: FK(tile && stores == 2 && q[0] == done % fw && q[1] == done / fw, "supertile order"); done++; break;
        case P_END_RENDERING: finished = true; break;
        }
        p = q + n;
    }
    FK(finished && done == fw * fh, "render list: %d of %d tile groups", done, fw * fh);
    uint32_t to = 0, stride = 0;
    bool drawn = false;
    static const uint8_t order[] = { P_TILE_HERE, P_END_LOADS, P_LIST_FORMAT, P_INSTANCE, P_TILE_BRANCH, P_STORE, P_CLEAR, P_END_TILE, P_RETURN };
    size_t o = 0;
    for (p = tile; p && p < tile_end; p += 1 + packet_size(*p), o++) {
        FK(o < sizeof order && *p == order[o], "tile list: packet %d at %d", *p, (int)o);
        if (*p == P_TILE_BRANCH) drawn = true;
        if (*p == P_STORE) {
            uint32_t w = fkw(p + 1), more = fkw(p + 5);
            FK(w << 4 == (uint32_t)(1 << 10 | 27 << 12) << 4, "store %x", w);
            stride = w >> 28 | (more & 0xffff) << 4, to = fkw(p + 9);
        }
    }
    FK(drawn && to && o == sizeof order, "tile list");
    uint8_t *out = gpu_mem(to, stride * (uint32_t)fk_h, true);
    if (!out) return;
    size_t n = (size_t)fk_w * (size_t)fk_h * 4;
    fk_depth = realloc(fk_depth, n * 4), fk_col = realloc(fk_col, n * 16);
    for (size_t i = 0; i < n; i++) fk_depth[i] = 1;
    memset(fk_col, 0, n * 16);
    for (int d = 0; d < fk_ndraws; d++) {
        const uint8_t *r = gpu_mem(fk_draws[d].record, 0x24 + 32, false);
        if (!r) return;
        const uint8_t *vu = gpu_mem(fkw(r + 24), 80, false), *cu = gpu_mem(fkw(r + 32), 52, false);
        FK(gpu_mem(fkw(r + 12) & ~7u, 72, false) && gpu_mem(fkw(r + 20) & ~7u, 248, false) && gpu_mem(fkw(r + 28) & ~7u, 184, false), "shaders");
        if (!vu || !cu) return;
        float kx = fk_f(fkw(vu + 32)), ky = fk_f(fkw(vu + 36)), kz = fk_f(fkw(vu + 40)), kw = fk_f(fkw(vu + 44));
        FK(!memcmp(cu + 16, vu + 32, 16) && !memcmp(cu + 32, vu + 48, 4) && !memcmp(cu + 12, vu + 12, 4), "the two shaders differ");
        uint32_t pa = fkw(r + 0x24), ps = fkw(r + 0x2c), ca = fkw(r + 0x34), cs = fkw(r + 0x3c);
        for (uint32_t i = 0; i + 2 < fk_draws[d].count; i += 3) {
            struct fk_v v[3], c[4];
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t at = fk_draws[d].first + i + k;
                const uint8_t *vp = gpu_mem(pa + at * ps, 12, false), *vc = gpu_mem(ca + at * cs, 4, false);
                if (!vp || !vc) return;
                double x = (int32_t)fkw(vp), y = (int32_t)fkw(vp + 4), z = (int32_t)fkw(vp + 8);
                v[k] = (struct fk_v){ x * kx, y * ky, z * kz + kw, z, { vc[0], vc[1], vc[2], vc[3] } };
            }
            int m = 0;                          /* cut at the near side */
            for (int k = 0; k < 3; k++) {
                const struct fk_v *a = &v[k], *b = &v[(k + 1) % 3];
                double da = a->z + a->w, db = b->z + b->w;
                if (da >= 0) c[m++] = *a;
                if ((da >= 0) != (db >= 0)) {
                    double t = da / (da - db);
                    c[m] = *a;
                    c[m].x += (b->x - a->x) * t, c[m].y += (b->y - a->y) * t, c[m].z += (b->z - a->z) * t, c[m].w += (b->w - a->w) * t;
                    m++;
                }
            }
            for (int k = 2; k < m; k++) fk_tri((struct fk_v[]){ c[0], c[k - 1], c[k] }, fk_draws[d].config);
        }
    }
    for (int y = 0; y < fk_h; y++)
        for (int x = 0; x < fk_w; x++)
            for (int k = 0; k < 4; k++) {
                const float *c = fk_col + ((size_t)y * (size_t)fk_w + (size_t)x) * 16 + k;
                out[(uint32_t)y * stride + (uint32_t)x * 4 + (uint32_t)(fault.colours && k < 3 ? 2 - k : k)] = (uint8_t)lrintf((c[0] + c[4] + c[8] + c[12]) / 4 * 255);
            }
}

static uint32_t mmio_read(uint32_t reg)
{
    if (reg == PM_GRAFX) return pm;
    if (reg == ASB_MASTER) return asb_m;
    if (reg == ASB_SLAVE) return asb_s;
    FK(reg >= HUB && reg < HUB + sizeof reg_, "read of %x", reg);
    FK(chip_on(), "read of %x while the core is off (the real machine would stop here)", reg);
    if (reg == HUB_IDENT1) return 0x000e1124;
    if (reg == CORE_IDENT0) return fault.other_core ? 0x07443356 : 0x04443356;
    if (reg == CORE_IDENT1) return 0x81001422;
    return R(reg);
}
static void mmio_write(uint32_t reg, uint32_t v)
{
    if (reg == PM_GRAFX || reg == ASB_MASTER || reg == ASB_SLAVE) {
        FK(v >> 24 == 0x5a, "no password at %x", reg);
        v &= 0xffffff;
        if (reg == PM_GRAFX) { pm = v; if (!(v & V3D_OUT_OF_RESET)) memset(reg_, 0, sizeof reg_); return; }
        uint32_t *a = reg == ASB_MASTER ? &asb_m : &asb_s;
        *a = (v & 1) || fault.stuck_bridge ? (v & 1) | 2 : 0;
        return;
    }
    FK(chip_on(), "write to %x while the core is off", reg);
    if (reg == INT_CLEAR) { R(INT_STATUS) &= ~v; return; }
    if (reg == HUB_INT_CLEAR) { R(HUB_INT_STATUS) &= ~v; return; }
    if (reg == MMU) v &= ~(1u << 2 | 1u << 7);
    if (reg == MMU_CACHE) v &= 1;
    R(reg) = v;
    if (reg == MORE_SIZE && v) {
        FK(R(MORE_AT) >= R(BIN_TILES) + R(BIN_TILES_SIZE), "more memory where the first was");
        gpu_mem(R(MORE_AT), v, true);
        more_given++;
        R(INT_STATUS) |= --more_left ? WANTS_MORE : BINNED;
    }
    if (reg == BIN_END) {
        fk_bin(R(BIN_START), v);
        if (fault.hungry) more_left = 3, R(INT_STATUS) |= WANTS_MORE;
        else if (!fault.no_bin) R(INT_STATUS) |= BINNED;
        if (fault.stray) R(HUB_INT_STATUS) |= 1 << 4;
    }
    if (reg == RENDER_END) {
        fk_render(R(RENDER_START), v);
        if (!fault.no_render) R(INT_STATUS) |= RENDERED;
    }
}
