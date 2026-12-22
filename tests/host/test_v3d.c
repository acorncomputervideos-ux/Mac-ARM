/* Host test for the 3D driver (src/drivers/v3d.c), its lists
 * (src/gfx/v3dlist.c) and the calls for programs (src/toolbox/nf3d.c)
 * against the pretend chip in fake_v3d.h, with ASan and UBSan. */
#include "fake_v3d.h"
#include "../../src/toolbox/nf3d.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void start_again(void)
{
    ready = false, failures = 0, fk_said[0] = 0;
    memset(&fault, 0, sizeof fault);
}
static void expect_no(const char *why)
{
    CHECK(!v3d_start() && !v3d_ready() && strstr(v3d_status, why), "wanted \"%s\", got \"%s\"", why, v3d_status);
    start_again();
}
static uint32_t bits(double v) { float f = (float)v; uint32_t u; memcpy(&u, &f, 4); return u; }

int main(void)
{
    /* numbers */
    uint64_t r = 1;
    for (int i = 0; i < 300000; i++) {
        r = r * 6364136223846793005u + 1442695040888963407u;
        int64_t a = (int64_t)(r >> 33) >> (r % 31), b = (int64_t)((r * 77777777777u) >> 33) >> (r / 31 % 31);
        if (r >> 32 & 1) a = -a;
        if (!b) b = 1;
        CHECK(v3d_float(a, b) == bits((double)a / (double)b), "%ld / %ld: %08x %08x", (long)a, (long)b, v3d_float(a, b), bits((double)a / (double)b));
        if (fails > 5) return 1;
    }
    CHECK(v3d_float(-2ll * 300 * (1 << 22), (1 << 22) - 300) == bits(-2.0 * 300 * (1 << 22) / ((1 << 22) - 300)), "near and far");
    CHECK(v3d_float((1ll << 62) + 1, 3) == bits(((double)(1ll << 62)) / 3), "a big one");
    CHECK(v3d_float(0, 5) == 0, "nothing");

    /* the wrong machine, and things that go wrong */
    board.soc = SOC_BCM2837;
    v3d_clock_on();
    expect_no("no driver");
    board.soc = SOC_BCM2711;
    v3d_clock_on();
    CHECK(strstr(fk_said, "500 MHz") || strstr(fk_said, "clock"), "%s", fk_said);
    fault.stuck_bridge = true; expect_no("did not open");
    fault.other_core = true; expect_no("not a core");
    fault.no_bin = true; expect_no("not finished");
    fault.no_render = true; expect_no("not finished");
    fault.stray = true; expect_no("not finished");
    fault.colours = true; expect_no("came out wrong");
    fault.no_depth = true; expect_no("came out wrong");
    static uint32_t buf[1920 * 1088];
    NF3DScene none = { 10, 10, 5, 300, 1000, NULL, NULL, 0, 0 };
    CHECK(!NF3DAvailable() && !NF3DDraw(&none, buf, 10), "drew without a chip");

    /* and right */
    CHECK(v3d_start() && !strcmp(NF3DStatus(), "by the 3D chip"), "%s\n%s", v3d_status, fk_said);
    CHECK(NF3DAvailable(), "not ready");

    /* a picture over a background: every size, with what is under it showing */
    static const int sizes[][2] = { { 800, 520 }, { 1, 1 }, { 33, 31 }, { 1920, 1080 }, { 1920, 1088 }, { 1024, 768 }, { 17, 1000 }, { 641, 479 } };
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        int w = sizes[i][0], h = sizes[i][1];
        for (int k = 0; k < w * h; k++) buf[k] = __builtin_bswap32(0x204060);
        /* left half solid, right half a third covered with white; 1000 away, 1 to a pixel */
        int32_t x = w, y = h;
        NF3DVertex v[] = { { -x, y, 1000, 10, 200, 30, 255 }, { 0, y, 1000, 10, 200, 30, 255 }, { 0, -y, 1000, 10, 200, 30, 255 },
                           { -x, y, 1000, 10, 200, 30, 255 }, { 0, -y, 1000, 10, 200, 30, 255 }, { -x, -y, 1000, 10, 200, 30, 255 },
                           { -x, y, 1200, 85, 85, 85, 85 }, { x * 3, y, 1200, 85, 85, 85, 85 }, { -x, -y * 3, 1200, 85, 85, 85, 85 } };
        NF3DBatch b[] = { { 0, 6, 1 }, { 6, 3, 0 } };
        NF3DScene s = { (int16_t)w, (int16_t)h, 1000, 300, 1 << 22, v, b, 9, 2 };
        CHECK(NF3DDraw(&s, buf, w), "%d x %d: %s", w, h, fk_said);
        if (w >= 33) {
            uint32_t a = __builtin_bswap32(buf[h / 2 * w + w / 2 - 6]), c = __builtin_bswap32(buf[h / 2 * w + w / 2 + 6]);
            CHECK(a == 0x0ac81e, "%d x %d: left %06x", w, h, a);
            int cr = (int)(c >> 16), cg = c >> 8 & 255, cb = c & 255;
            CHECK(abs(cr - 106) <= 2 && abs(cg - 127) <= 2 && abs(cb - 149) <= 2, "%d x %d: right %06x", w, h, c);
        }
        if (w == 17) CHECK(buf[17 * 500] == __builtin_bswap32(0x0ac81e), "narrow");
    }

    /* mixing never wraps round */
    static const uint8_t few[] = { 0, 1, 2, 63, 64, 127, 128, 129, 200, 254, 255 };
    for (size_t i = 0; i < sizeof few; i++)
        for (size_t j = 0; j < sizeof few; j++) {
            uint8_t a = few[i], u = few[j];
            NF3DVertex v[] = { { -9000, 9000, 1000, a, a, a, a }, { 9000, 9000, 1000, a, a, a, a }, { 0, -9000, 1000, a, a, a, a } };
            NF3DBatch b = { 0, 3, 0 };
            NF3DScene s = { 8, 8, 1000, 300, 1 << 22, v, &b, 3, 1 };
            for (int k = 0; k < 64; k++) buf[k] = __builtin_bswap32(u * 0x010101u);
            CHECK(NF3DDraw(&s, buf, 8), "mix");
            uint32_t c = __builtin_bswap32(buf[36]);
            int want = a + u * (255 - a) / 255;
            CHECK((c & 255) == c >> 16 && (c & 255) == (c >> 8 & 255) && abs((int)(c & 255) - want) <= 2, "white %d on %d: %06x, wanted %d", a, u, c, want);
        }

    /* when the binner asks for more */
    NF3DVertex v[] = { { -900, 900, 1000, 1, 2, 3, 255 }, { 900, 900, 1000, 1, 2, 3, 255 }, { 0, -900, 1000, 1, 2, 3, 255 } };
    NF3DBatch b = { 0, 3, 1 };
    NF3DScene s = { 64, 64, 1000, 300, 1 << 22, v, &b, 3, 1 };
    fault.hungry = true;
    more_given = 0;
    CHECK(NF3DDraw(&s, buf, 64) && more_given == 3, "asked for more: %d", more_given);
    fault.hungry = false;

    /* mistakes in a scene are refused, and are not the chip's fault */
    NF3DScene bad;
#define REFUSED(change) do { bad = s; change; CHECK(!NF3DDraw(&bad, buf, 64) && NF3DAvailable(), #change); } while (0)
    REFUSED(bad.width = 0); REFUSED(bad.width = 65); REFUSED(bad.height = 1089); REFUSED(bad.focal = 0); REFUSED(bad.near = 0); REFUSED(bad.far = 300);
    REFUSED(bad.vertexCount = -1); REFUSED(bad.vertexCount = 120001); REFUSED(bad.vertexCount = 2); REFUSED(bad.batchCount = 257); REFUSED(bad.batchCount = -1);
    NF3DBatch wild[] = { { 0xffffffff, 3, 1 }, { 0, 0xffffffff, 1 }, { 3, 3, 1 } };
    for (int i = 0; i < 3; i++) REFUSED(bad.batches = &wild[i]);
    CHECK(NF3DDraw(&s, buf, 64), "still drawing");
    bad = s; bad.batchCount = 0; bad.vertexCount = 0; bad.vertices = v;
    CHECK(NF3DDraw(&bad, buf, 64), "an empty scene");

    /* the most a scene may hold, changing kind every time */
    static NF3DVertex many[120000];
    static NF3DBatch each[256];
    for (int i = 0; i < 120000; i++) many[i] = v[i % 3];
    for (uint32_t i = 0; i < 256; i++) each[i] = (NF3DBatch){ i * 3, 3, i & 1 };
    each[255].count = 120000 - 255 * 3;
    NF3DScene full = { 32, 32, 1000, 300, 1 << 22, many, each, 120000, 256 };
    CHECK(NF3DDraw(&full, buf, 64) && fk_ndraws == 256, "a full scene (%d)", fk_ndraws);

    /* a chip that stops is started again; one that keeps stopping is given up */
    fault.no_render = true;
    CHECK(!NF3DDraw(&s, buf, 64) && NF3DAvailable(), "once");
    fault.no_render = false;
    CHECK(NF3DDraw(&s, buf, 64), "right again");
    fault.no_bin = true;
    for (int i = 0; i < 3; i++) NF3DDraw(&s, buf, 64);
    CHECK(!NF3DAvailable() && strstr(NF3DStatus(), "stopped"), "%s", NF3DStatus());
    fault.no_bin = false;
    CHECK(!NF3DDraw(&s, buf, 64), "drew after giving up");

    fails += fk_errors;
    printf("test_v3d: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
