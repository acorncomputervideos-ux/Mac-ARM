/* Host unit test for src/toolbox/kchr.c and the layouts tools/kchr.py
 * puts in the ROM:
 *
 *   test_kchr ROM.rsrc
 *
 * Each layout is a well-formed 'KCHR'; KeyTranslate gives the right
 * characters for plain, Shift, Caps Lock and Option; dead keys combine,
 * pass a space through as the accent, and give the accent then the key
 * when the key has no combined form; the layout manager finds layouts by
 * name and remembers the choice in the settings. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "toolbox/kchr.h"
#include "toolbox/qdint.h"
#include "toolbox/resource.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }
int kprintf(const char *fmt, ...) { (void)fmt; return 0; }

static char saved_layout[64];
const char *settings_get(const char *key, const char *def)
{
    return !strcmp(key, "keyboard.layout") && saved_layout[0] ? saved_layout : def;
}
void settings_set(const char *key, const char *value)
{
    if (!strcmp(key, "keyboard.layout"))
        snprintf(saved_layout, sizeof saved_layout, "%s", value);
}

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

enum { CMD = 0x01, SHIFT = 0x02, CAPS = 0x04, OPT = 0x08, CTRL = 0x10 };

/* One key down through the current layout: the character, or -1 for a
 * pending dead key; *accent gets the accent that did not combine. */
static int key(uint8_t vk, int mods, int *accent)
{
    uint32_t r = kbd_translate(vk, (uint16_t)(mods << 8), false, 0xff);
    if (accent)
        *accent = (int)(r >> 16 & 0xff);
    if (!r)
        return -1;
    return (int)(r & 0xff);
}
static int k(uint8_t vk, int mods) { return key(vk, mods, NULL); }

/* Mac Roman codes used below */
enum { MR_UUML = 0x9f, MR_CAP_UUML = 0x86, MR_ECIRC = 0x90, MR_EACUTE = 0x8e, MR_POUND = 0xa3,
       MR_EURO = 0xdb, MR_SECT = 0xa4, MR_AGRAVE = 0x88, MR_CEDIL = 0x8d, MR_NTILDE = 0x96,
       MR_ACIRC = 0x89, MR_EUML = 0x91 };

/* Every 'KCHR' as Inside Macintosh: Text lays it out. */
static void check_format(const uint8_t *p, uint32_t n, const char *name)
{
    CHECK(n >= 260 && (p[0] << 8 | p[1]) == 2, "%s: version 2", name);
    int tables = p[258] << 8 | p[259];
    CHECK(tables >= 1 && tables <= 16, "%s: %d tables", name, tables);
    for (int m = 0; m < 256; m++)
        CHECK(p[2 + m] < tables, "%s: modifier %02x names table %d of %d", name, m, p[2 + m], tables);
    uint32_t off = 260 + (uint32_t)tables * 128;
    CHECK(off + 2 <= n, "%s: dead-key count", name);
    int dead = p[off] << 8 | p[off + 1];
    off += 2;
    for (int d = 0; d < dead && off + 4 <= n; d++) {
        CHECK(p[off] < tables && p[off + 1] < 128, "%s: dead key %d", name, d);
        int pairs = p[off + 2] << 8 | p[off + 3];
        CHECK(260 + p[off] * 128 + p[off + 1] < (int)n && p[260 + p[off] * 128 + p[off + 1]] == 0,
              "%s: dead key %d's table entry is 0", name, d);
        off += 4 + (uint32_t)pairs * 2 + 2;     /* the pairs, then the no-match pair */
    }
    CHECK(off == n, "%s: %u bytes used of %u", name, off, n);
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: test_kchr ROM.rsrc\n"); return 2; }
    uint32_t size = 8u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 128);
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 1; }
    fseek(fp, 0, SEEK_END);
    static struct res_io io;
    io = (struct res_io){ fread_at, NULL, fp, (uint32_t)ftell(fp), NULL };
    CHECK(OpenResFileWith(&io, argv[1]) > 0, "open %s", argv[1]);

    /* the layouts */
    char names[24][32];
    int16_t ids[24];
    int n = kbd_layouts(names, ids, 24);
    CHECK(n == 10, "%d layouts", n);
    for (int i = 0; i < n; i++) {
        Handle h = GetResource(FOUR_CC('K', 'C', 'H', 'R'), ids[i]);
        CHECK(h != 0, "KCHR %d", ids[i]);
        if (h)
            check_format(HandleBytes(h), (uint32_t)GetHandleSize(h), names[i]);
    }

    /* no layout yet: the fallback */
    CHECK(kbd_layout() == -1 && k(0x00, 0) == 0xff, "no layout: fallback");

    /* the setting: unset is U.S. */
    kbd_load_setting();
    CHECK(kbd_layout() == 0 && !strcmp(kbd_layout_name(), "U.S."), "default U.S.: %s", kbd_layout_name());
    CHECK(k(0x00, 0) == 'a' && k(0x00, SHIFT) == 'A' && k(0x00, CAPS) == 'A', "U.S. a A A");
    CHECK(k(0x13, SHIFT) == '@' && k(0x14, SHIFT) == '#' && k(0x32, 0) == '`', "U.S. @ # `");
    CHECK(k(0x12, CAPS) == '1', "U.S. caps 1");
    CHECK(k(0x10, 0) == 'y' && k(0x06, 0) == 'z', "U.S. y z");
    CHECK(k(0x00, CMD) == 'a', "U.S. cmd a = a");

    /* German: QWERTZ, AltGr symbols, umlauts, dead ^ and ´ */
    CHECK(kbd_choose("German") && !strcmp(saved_layout, "German"), "choose German");
    CHECK(k(0x10, 0) == 'z' && k(0x06, 0) == 'y' && k(0x06, SHIFT) == 'Y', "German z y Y");
    CHECK(k(0x21, 0) == MR_UUML && k(0x21, SHIFT) == MR_CAP_UUML && k(0x21, CAPS) == MR_CAP_UUML, "German ü Ü Ü");
    CHECK(k(0x0c, OPT) == '@' && k(0x0e, OPT) == MR_EURO, "German AltGr-q @, AltGr-e €");
    CHECK(k(0x13, SHIFT) == '"' && k(0x14, SHIFT) == MR_SECT, "German \" §");
    CHECK(k(0x1a, OPT) == '{' && k(0x1c, OPT) == '[', "German AltGr-7 { AltGr-8 [");
    CHECK(k(0x32, 0) == -1 && k(0x0e, 0) == MR_ECIRC, "German ^ e = ê");
    CHECK(k(0x32, 0) == -1 && k(0x31, 0) == '^', "German ^ space = ^");
    int acc;
    CHECK(k(0x32, 0) == -1 && key(0x07, 0, &acc) == 'x' && acc == '^', "German ^ x = ^x");
    CHECK(k(0x18, 0) == -1 && k(0x0e, 0) == MR_EACUTE, "German ´ e = é");
    CHECK(k(0x18, SHIFT) == -1 && k(0x00, 0) == MR_AGRAVE, "German ` a = à");
    /* the key going up does not use up the dead key */
    CHECK(k(0x32, 0) == -1, "German ^ again");
    kbd_translate(0x32, 0, true, 0);
    CHECK(k(0x00, SHIFT) == 0xe5 /* Â */, "German ^ (up) A = Â");

    /* French: AZERTY, digits shifted, dead ^ and ¨ */
    CHECK(kbd_choose("French"), "choose French");
    CHECK(k(0x0c, 0) == 'a' && k(0x00, 0) == 'q' && k(0x0d, 0) == 'z' && k(0x06, 0) == 'w', "French a q z w");
    CHECK(k(0x12, 0) == '&' && k(0x12, SHIFT) == '1' && k(0x13, 0) == MR_EACUTE, "French & 1 é");
    CHECK(k(0x21, 0) == -1 && k(0x0e, 0) == MR_ECIRC, "French ^ e = ê");
    CHECK(k(0x21, SHIFT) == -1 && k(0x0e, 0) == MR_EUML, "French ¨ e = ë");
    CHECK(k(0x1d, OPT) == '@', "French AltGr-0 @");

    /* British: £ and @ */
    CHECK(kbd_choose("British"), "choose British");
    CHECK(k(0x14, SHIFT) == MR_POUND && k(0x27, SHIFT) == '@' && k(0x13, SHIFT) == '"', "British £ @ \"");
    CHECK(k(0x15, OPT) == MR_EURO, "British AltGr-4 €");

    /* Spanish ñ and ç; the setting finds a layout by name */
    snprintf(saved_layout, sizeof saved_layout, "Spanish");
    kbd_load_setting();
    CHECK(!strcmp(kbd_layout_name(), "Spanish") && k(0x29, 0) == MR_NTILDE && k(0x2a, 0) == MR_CEDIL,
          "Spanish ñ ç");
    CHECK(k(0x21, SHIFT) == -1 && k(0x00, 0) == MR_ACIRC, "Spanish ^ a = â");

    /* an unknown name keeps the layout; a bad setting falls back to U.S. */
    CHECK(!kbd_choose("Klingon") && !strcmp(kbd_layout_name(), "Spanish"), "unknown name");
    snprintf(saved_layout, sizeof saved_layout, "Klingon");
    kbd_load_setting();
    CHECK(kbd_layout() == 0, "bad setting: U.S.");

    /* kchr_translate directly, with KeyTranslate's own state */
    Handle h = GetResource(FOUR_CC('K', 'C', 'H', 'R'), 3);
    uint32_t st = 0;
    const uint8_t *g = HandleBytes(h);
    uint32_t len = (uint32_t)GetHandleSize(h);
    CHECK(kchr_translate(g, len, 0x32, &st) == 0 && st != 0, "KeyTranslate dead ^");
    CHECK(kchr_translate(g, len, 0x0e, &st) == MR_ECIRC && st == 0, "KeyTranslate ê");
    CHECK(kchr_translate(g, len, 0x0200 | 0x06, &st) == 'Y', "KeyTranslate shift y");

    printf(fails ? "test_kchr: %d FAILED\n" : "test_kchr: all passed\n", fails);
    return fails != 0;
}
