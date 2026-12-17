/* Host test for src/toolbox/icons.c: icon families in three depths, the
 * colour tables, 'BNDL'/'FREF' lookup, damaged bundles, and the ROM's
 * generic icons, against pixels decoded independently in Python
 * (tests/host/mk_icon_tests.py). Original code. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/icons.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define T(s) FOUR_CC(s[0], s[1], s[2], s[3])

static const char *dir;

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}
static void fclose_cb(void *ctx) { fclose(ctx); }

static int16_t open_file(const char *d, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", d, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    struct res_io io = { fread_at, fclose_cb, f, (uint32_t)ftell(f), NULL };
    int16_t r = OpenResFileWith(&io, name);
    if (r < 0) fclose(f);
    return r;
}

/* Compare with an .expect file; returns the number of differing pixels. */
static int compare(const struct icon32 *ic, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.expect", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return -1; }
    int diff = 0;
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++) {
        uint8_t b[4];
        if (fread(b, 1, 4, f) != 4) { diff = -1; break; }
        uint32_t want = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
        diff += ic->px[i] != want;
    }
    fclose(f);
    return diff;
}

/* The same for a family's small image (16x16). */
static int compare_small(const struct icon32 *ic, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.expect", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return -1; }
    int diff = 0;
    for (int i = 0; i < 16 * 16; i++) {
        uint8_t b[4];
        if (fread(b, 1, 4, f) != 4) { diff = -1; break; }
        uint32_t want = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
        diff += ic->sm[i] != want;
    }
    fclose(f);
    return ic->has_sm ? diff : -1;
}

static int opaque(const struct icon32 *ic)
{
    int n = 0;
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++)
        n += ic->px[i] != ICON_CLEAR;
    return n;
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: test_icons DIR ROM.rsrc\n"); return 2; }
    dir = argv[1];
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 64);

    /* colour tables: published entries */
    CHECK(icon_clut8(0) == 0xffffff && icon_clut8(35) == 0xff0000 && icon_clut8(185) == 0x00ff00 &&
          icon_clut8(210) == 0x0000ff && icon_clut8(214) == 0x000033 && icon_clut8(215) == 0xee0000 &&
          icon_clut8(225) == 0x00ee00 && icon_clut8(235) == 0x0000ee && icon_clut8(245) == 0xeeeeee &&
          icon_clut8(254) == 0x111111 && icon_clut8(255) == 0x000000, "8-bit table");
    CHECK(icon_clut4(0) == 0xffffff && icon_clut4(3) == 0xdd0806 && icon_clut4(15) == 0, "4-bit table");
    int distinct = 0;
    for (int i = 0; i < 256; i++)
        for (int j = 0; j < i; j++)
            distinct += icon_clut8((uint8_t)i) == icon_clut8((uint8_t)j);
    CHECK(distinct == 0, "256 different colours (%d repeats)", distinct);

    /* the ROM's generic icons */
    int16_t rom = open_file(".", argv[2]);
    CHECK(rom > 0, "ROM opens");
    static const int16_t generic[] = { -4000, -3999, -3996, -3995, 9000, 9001, 9002, 9003, 9004, 9005 };
    struct icon32 ic;
    for (unsigned i = 0; i < sizeof generic / sizeof generic[0]; i++) {
        char name[32];
        snprintf(name, sizeof name, "generic%d", generic[i]);
        CHECK(icon_get_family(generic[i], false, &ic) && compare(&ic, name) == 0 && opaque(&ic) > 200,
              "generic icon %d", generic[i]);
    }

    /* an application's resource fork */
    int16_t app = open_file(dir, "app.rsrc");
    CHECK(app > 0 && CurResFile() == app, "app opens");
    CHECK(icon_get_family(128, true, &ic) && compare(&ic, "128") == 0, "family 128 (icl8)");
    CHECK(icon_get_family(129, true, &ic) && compare(&ic, "129") == 0, "family 129 (icl4)");
    CHECK(icon_get_family(130, true, &ic) && compare(&ic, "130") == 0, "family 130 (ICN#)");
    CHECK(icon_get_family(kCustomIconResource, true, &ic) && compare(&ic, "custom") == 0, "custom icon");
    CHECK(icon_get_family(131, true, &ic) && compare(&ic, "131") == 0, "family 131 (il32 + l8mk)");
    int soft = 0;
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++)
        soft += (ic.px[i] >> 24) != 0 && ic.px[i] != ICON_CLEAR;
    CHECK(soft > 20, "32-bit icon has soft edges and a shadow (%d partly clear pixels)", soft);
    {
        uint32_t half[16 * 16];
        icon_half(&ic, half, false);
        int op = 0, cl = 0;
        for (int i = 0; i < 256; i++)
            op += half[i] >> 24 == 0, cl += half[i] == ICON_CLEAR;
        CHECK(op > 60 && cl > 0 && half[0] == ICON_CLEAR, "half size: %d opaque, %d clear", op, cl);
        CHECK(icon_over(0x00123456, 0xffffff) == 0x123456 && icon_over(ICON_CLEAR, 0xabcdef) == 0xabcdef &&
              icon_over(0x80000000, 0xffffff) == 0x808080, "icon_over");
    }
    /* small images (0.75) */
    {
        static const int16_t ids[] = { 128, 129, 130, 131 };
        static const char *const what[] = { "ics8", "ics4", "ics#", "is32 + s8mk" };
        for (int k = 0; k < 4; k++) {
            char name[32];
            snprintf(name, sizeof name, "small%d", ids[k]);
            CHECK(icon_get_family(ids[k], true, &ic) && compare_small(&ic, name) == 0, "small image %d (%s)", ids[k],
                  what[k]);
        }
        uint32_t half[16 * 16];
        icon_half(&ic, half, false);
        CHECK(!memcmp(half, ic.sm, sizeof half), "half size is the family's own small image");
        icon_half(&ic, half, true);
        int darker = 1;
        for (int i = 0; i < 256; i++)
            darker &= ic.sm[i] == ICON_CLEAR ? half[i] == ICON_CLEAR
                                             : half[i] == ((ic.sm[i] & 0xff000000u) | ((ic.sm[i] >> 1) & 0x7f7f7f));
        CHECK(darker, "half size, selected: the small image darkened");
        struct icon32 d2 = ic;
        icon_darken(&d2);
        CHECK(d2.has_sm && !memcmp(d2.sm, half, sizeof half), "darken takes the small image too");
        struct icon32 t2 = ic;
        icon_tint(&t2, 0xE03030);
        int tinted = 0;
        for (int i = 0; i < 256; i++)
            tinted += t2.sm[i] != ic.sm[i];
        CHECK(t2.has_sm && tinted > 20, "a label tints the small image (%d pixels)", tinted);
        CHECK(!icon_get_family(132, true, &ic), "a small image alone is not a family");
        CHECK(icon_get_family(-4000, false, &ic) && !ic.has_sm, "no small image: has_sm is clear");
        uint8_t m16[256] = { 0 }, short_ics[63] = { 0 };
        uint32_t px16[256];
        CHECK(!icon_decode_small(short_ics, 63, NULL, 0, NULL, 0, px16), "ics#: too short");
        CHECK(!icon_decode32_small(NULL, 0, m16, 256, px16) && !icon_decode32_small(m16, 3, m16, 255, px16),
              "is32: nothing, or a short mask");
        static const uint8_t bad[3] = { 0x85, 1, 0x00 };
        CHECK(!icon_decode32_small(bad, 3, m16, 256, px16), "is32: data runs out");
    }
    CHECK(!icon_decode32(NULL, 0, NULL, 0, &ic), "il32: nothing");
    {
        static uint8_t m[1024], bad[3] = { 0x85, 1, 0x00 };
        CHECK(!icon_decode32(bad, 3, m, 1024, &ic), "il32: data runs out");
    }
    CHECK(!icon_get_family(-4000, true, &ic), "one deep: the ROM's icons are not in the app");
    CHECK(icon_get_family(-4000, false, &ic), "along the chain they are");
    uint32_t sig;
    CHECK(icon_bundle_id(T("APPL"), &sig) == 128 && sig == T("TEST"), "bundle: APPL");
    CHECK(icon_bundle_id(T("TDOC"), NULL) == 129, "bundle: TDOC");
    CHECK(icon_bundle_id(T("TOLD"), NULL) == 130, "bundle: TOLD");
    CHECK(icon_bundle_id(T("TEXT"), &sig) == 0 && sig == T("TEST"), "bundle: a type it doesn't own");
    uint32_t types[4];
    int16_t ids[4];
    CHECK(icon_bundle_map(&sig, types, ids, 4) == 3 && sig == T("TEST") && types[0] == T("APPL") && ids[0] == 128 &&
          types[1] == T("TDOC") && ids[1] == 129 && types[2] == T("TOLD") && ids[2] == 130, "bundle map");
    CHECK(icon_bundle_map(NULL, types, ids, 1) == 1 && types[0] == T("APPL"), "bundle map: room for one");
    struct icon32 dark = ic;
    icon_darken(&dark);
    int changed = 0, clear_kept = 1;
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++) {
        changed += dark.px[i] != ic.px[i];
        clear_kept &= (ic.px[i] == ICON_CLEAR) == (dark.px[i] == ICON_CLEAR) && (ic.px[i] >> 24) == (dark.px[i] >> 24);
    }
    CHECK(changed > 100 && clear_kept, "darken");
    CloseResFile(app);

    int16_t nb = open_file(dir, "nobndl.rsrc");
    CHECK(nb > 0 && icon_bundle_id(T("APPL"), &sig) == 0 && sig == 0, "no bundle");
    CloseResFile(nb);
    int16_t bad = open_file(dir, "badbndl.rsrc");
    CHECK(bad > 0 && icon_bundle_id(T("APPL"), NULL) == 0, "truncated bundle");
    CloseResFile(bad);

    /* decode: no mask, no icon */
    uint8_t junk[1024] = { 0 };
    CHECK(!icon_decode(NULL, 0, junk, 512, junk, 1024, &ic) && !icon_decode(junk, 255, NULL, 0, NULL, 0, &ic),
          "ICN# required");
    CHECK(icon_decode(junk, 256, junk, 100, junk, 100, &ic) && opaque(&ic) == 0, "short icl4/icl8 ignored");

    /* damaged bundles: no crash, no read outside a resource (ASan) */
    int found = 0;
    for (int i = 0; i < 300; i++) {
        char name[32];
        snprintf(name, sizeof name, "fuzz%03d.rsrc", i);
        int16_t f = open_file(dir, name);
        if (f < 0) continue;
        found += icon_bundle_id(T("APPL"), NULL) != 0;
        found += icon_bundle_id(T("TDOC"), NULL) != 0;
        CloseResFile(f);
    }
    printf("icons: 300 damaged bundles looked up, %d lookups still found an icon\n", found);

    if (fails) { printf("icons: %d check(s) FAILED\n", fails); return 1; }
    printf("icons: all checks passed\n");
    return 0;
}
