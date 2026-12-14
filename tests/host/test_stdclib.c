/*
 * StdCLib (src/ppc/stdclib.c) against the host's C library: formatting,
 * conversions, strings, sorting, files and time, through the same entry
 * the PowerPC calls take (registers and a parameter area in big-endian
 * memory). Original code.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ppc/stdclib.h"

#define MEM (8u << 20)
static uint8_t *mem;
static uint32_t brk_at = 0x10000;
static struct stdc S;
static int failures, checks;

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; if (failures < 40) { printf("FAIL: " __VA_ARGS__); printf("\n"); } } } while (0)

static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint64_t rnd64(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }
static uint32_t rnd(void) { return (uint32_t)rnd64(); }
static uint32_t pick(uint32_t n) { return rnd() % n; }

static uint32_t rd32(uint32_t a) { return (uint32_t)mem[a] << 24 | (uint32_t)mem[a + 1] << 16 | (uint32_t)mem[a + 2] << 8 | mem[a + 3]; }
static void wr32(uint32_t a, uint32_t v) { mem[a] = (uint8_t)(v >> 24); mem[a + 1] = (uint8_t)(v >> 16); mem[a + 2] = (uint8_t)(v >> 8); mem[a + 3] = (uint8_t)v; }

/* ---- the host: memory, files in memory, a console ---- */
static uint32_t os_alloc(void *c, uint32_t n)
{
    (void)c;
    uint32_t a = (brk_at + 7) & ~7u;
    if (a + n + 8 > MEM)
        return 0;
    brk_at = a + n;
    return a;
}
static void os_dispose(void *c, uint32_t a) { (void)c; (void)a; }

struct hfile { char name[64]; uint8_t *data; uint32_t len; bool exists; };
static struct hfile files[16];
static int open_refs[64];       /* ref -> file index, -1 closed */

static struct hfile *find(const char *name)
{
    for (int i = 0; i < 16; i++)
        if (files[i].exists && !strcmp(files[i].name, name))
            return &files[i];
    return NULL;
}

static int os_open(void *c, const char *name, int how, int32_t *ref)
{
    (void)c;
    struct hfile *f = find(name);
    if (!f) {
        if (!(how & STDC_OPEN_CREATE))
            return STDC_ENOENT;
        for (int i = 0; i < 16; i++)
            if (!files[i].exists) {
                f = &files[i];
                memset(f, 0, sizeof *f);
                snprintf(f->name, sizeof f->name, "%s", name);
                f->exists = true;
                break;
            }
    }
    if (how & STDC_OPEN_TRUNC)
        f->len = 0;
    for (int r = 1; r < 64; r++)
        if (open_refs[r] < 0) {
            open_refs[r] = (int)(f - files);
            *ref = r;
            return 0;
        }
    return STDC_EMFILE;
}

static int os_read(void *c, int32_t ref, uint32_t pos, uint32_t buf, uint32_t n, uint32_t *got)
{
    (void)c;
    struct hfile *f = &files[open_refs[ref]];
    *got = pos >= f->len ? 0 : (f->len - pos < n ? f->len - pos : n);
    memcpy(mem + buf, f->data + pos, *got);
    return 0;
}

static int os_write(void *c, int32_t ref, uint32_t pos, uint32_t buf, uint32_t n)
{
    (void)c;
    struct hfile *f = &files[open_refs[ref]];
    if (pos + n > f->len) {
        f->data = realloc(f->data, pos + n);
        if (pos > f->len)
            memset(f->data + f->len, 0, pos - f->len);
        f->len = pos + n;
    }
    memcpy(f->data + pos, mem + buf, n);
    return 0;
}

static int os_get_eof(void *c, int32_t ref, uint32_t *eof) { (void)c; *eof = files[open_refs[ref]].len; return 0; }
static int os_close(void *c, int32_t ref) { (void)c; open_refs[ref] = -1; return 0; }
static int os_remove(void *c, const char *name)
{
    (void)c;
    struct hfile *f = find(name);
    if (!f)
        return STDC_ENOENT;
    f->exists = false;
    return 0;
}
static int os_rename(void *c, const char *a, const char *b)
{
    (void)c;
    struct hfile *f = find(a);
    if (!f)
        return STDC_ENOENT;
    if (find(b))
        return STDC_EEXIST;
    snprintf(f->name, sizeof f->name, "%s", b);
    return 0;
}

static char console[4096];
static void os_console(void *c, int fd, const char *line)
{
    (void)c;
    size_t n = strlen(console);
    snprintf(console + n, sizeof console - n, "%d:%s|", fd, line);
}

/* "PowerPC routines": the comparator at 0x100 compares big-endian ints;
 * 0x200 is an atexit routine */
static int exit_called, atexit_ran;
static uint32_t os_call(void *c, uint32_t tv, const uint32_t *args, int n)
{
    (void)c;
    (void)n;
    if (tv == 0x100) {
        int32_t a = (int32_t)rd32(args[0]), b = (int32_t)rd32(args[1]);
        return (uint32_t)(a < b ? -1 : a > b);
    }
    if (tv == 0x200)
        atexit_ran++;
    return 0;
}
static uint32_t os_seconds(void *c) { (void)c; return 3786825600u; }     /* 2024-01-01 00:00 */
static uint32_t os_ticks(void *c) { (void)c; return 1234; }
static void os_exit(void *c) { (void)c; exit_called++; }

/* ---- calling ---- */
static int fn_of(const char *name)
{
    for (int i = 0; i < stdc_count; i++)
        if (!strcmp(stdc_names[i], name))
            return i;
    printf("FAIL: no function %s\n", name);
    exit(1);
}

#define SP 0x8000                   /* the caller's stack pointer: the parameter area at SP + 24 */
static uint64_t fpr[32];

static uint32_t call(const char *name, int n, const uint32_t *slots)
{
    uint32_t gpr[32] = { 0 };
    gpr[1] = SP;
    for (int i = 0; i < n; i++) {
        if (i < 8)
            gpr[3 + i] = slots[i];
        wr32(SP + 24 + 4 * (uint32_t)i, slots[i]);
    }
    return stdc_run(&S, fn_of(name), gpr, fpr);
}
#define CALL(name, ...) call(name, (int)(sizeof (uint32_t[]){ __VA_ARGS__ } / 4), (uint32_t[]){ __VA_ARGS__ })

static uint32_t gstr(const char *t)
{
    uint32_t a = os_alloc(NULL, (uint32_t)strlen(t) + 1);
    memcpy(mem + a, t, strlen(t) + 1);
    return a;
}

static uint64_t dbits(double d) { uint64_t b; memcpy(&b, &d, 8); return b; }
static double bitsd(uint64_t b) { double d; memcpy(&d, &b, 8); return d; }

static uint32_t scratch, outbuf;

/* ---- printf ---- */
static void one_int_format(void)
{
    static const char *convs = "diuxXo";
    static const char *flagset = "-+ #0";
    char fmt[40];
    int n = 0;
    fmt[n++] = '%';
    for (int i = 0; i < 5; i++)
        if (pick(4) == 0)
            fmt[n++] = flagset[i];
    int width = pick(3) ? -1 : (int)pick(25), prec = pick(3) ? -1 : (int)pick(15);
    if (width >= 0)
        n += sprintf(fmt + n, "%d", width);
    if (prec >= 0)
        n += sprintf(fmt + n, ".%d", prec);
    int len = (int)pick(5);                     /* 0 none, 1 hh, 2 h, 3 l, 4 ll */
    static const char *lens[] = { "", "hh", "h", "l", "ll" };
    n += sprintf(fmt + n, "%s%c", lens[len], convs[pick(6)]);
    char want[400];
    uint64_t v = pick(3) == 0 ? rnd64() : pick(2) ? rnd() : pick(200);
    uint32_t got;
    if (len == 4) {
        snprintf(want, sizeof want, fmt, (long long)v);
        got = CALL("sprintf", outbuf, gstr(fmt), (uint32_t)(v >> 32), (uint32_t)v);
    } else {
        char hfmt[40];                          /* long is 32 bits on the PowerPC, 64 here */
        int k = 0;
        for (int i = 0; fmt[i]; i++)
            if (!(len == 3 && fmt[i] == 'l'))
                hfmt[k++] = fmt[i];
        hfmt[k] = 0;
        snprintf(want, sizeof want, hfmt, (int)(uint32_t)v);
        got = CALL("sprintf", outbuf, gstr(fmt), (uint32_t)v);
    }
    CHECK(!strcmp((char *)mem + outbuf, want) && got == strlen(want), "sprintf(\"%s\", %llx): \"%s\", want \"%s\"",
          fmt, (unsigned long long)v, (char *)mem + outbuf, want);
}

static uint64_t random_double(void)
{
    switch (pick(10)) {
    case 0: return rnd64();                                             /* anything at all */
    case 1: return dbits((double)(int)pick(2000) - 1000);               /* integers */
    case 2: return dbits(((double)pick(64) + 0.5) * (pick(2) ? 1 : 0.25));   /* ties */
    case 3: return dbits(ldexp((double)(rnd64() >> 11), -(int)pick(1100))); /* tiny, denormal */
    case 4: return (uint64_t)pick(4) << 62 | (0x7FFull << 52) | (pick(2) ? 0 : rnd64() >> 13);   /* inf, nan */
    case 5: return dbits(pow(10, (double)pick(40) - 20));               /* powers of ten */
    case 6: return dbits(ldexp((double)(rnd64() >> 11), (int)pick(1000)));  /* huge */
    default: return (rnd64() & 0x800FFFFFFFFFFFFFull) | (uint64_t)(1023 + pick(60) - 30) << 52;
    }
}

static void one_double_format(void)
{
    static const char *convs = "eEfFgG";
    static const char *flagset = "-+ #0";
    char fmt[40];
    int n = 0;
    fmt[n++] = '%';
    for (int i = 0; i < 5; i++)
        if (pick(5) == 0)
            fmt[n++] = flagset[i];
    if (pick(3) == 0)
        n += sprintf(fmt + n, "%d", (int)pick(30));
    if (pick(3))
        n += sprintf(fmt + n, ".%d", pick(4) ? (int)pick(20) : (int)pick(400));
    char conv = convs[pick(6)];
    fmt[n++] = conv;
    fmt[n] = 0;
    uint64_t b = random_double();
    if ((b >> 52 & 0x7FF) == 0x7FF && (b & 0xFFFFFFFFFFFFFull))
        b &= ~(1ull << 63);                     /* glibc writes -nan; Ninefold does too, but skip it */
    if ((conv == 'f' || conv == 'F') && (b >> 52 & 0x7FF) > 1023 + 200)
        return;                                 /* fine, but long */
    static char want[2000];
    snprintf(want, sizeof want, fmt, bitsd(b));
    uint32_t got = CALL("sprintf", outbuf, gstr(fmt), (uint32_t)(b >> 32), (uint32_t)b);
    CHECK(!strcmp((char *)mem + outbuf, want) && got == strlen(want), "sprintf(\"%s\", %016llx): \"%s\", want \"%s\"",
          fmt, (unsigned long long)b, (char *)mem + outbuf, want);
}

static void test_printf(void)
{
    for (int i = 0; i < 20000; i++)
        one_int_format();
    for (int i = 0; i < 40000; i++) {
        uint32_t mark = brk_at;
        one_double_format();
        brk_at = mark;
    }
    /* strings, characters, %%, %n, *, a va_list */
    CALL("sprintf", outbuf, gstr("[%5s|%-5s|%.2s|%c|%%|%*d|%-*d|%n]"), gstr("ab"), gstr("cd"), gstr("xyz"), 'Q', 4, 7,
         3, 8, scratch);
    CHECK(!strcmp((char *)mem + outbuf, "[   ab|cd   |xy|Q|%|   7|8  |]") && rd32(scratch) == 29,
          "sprintf with strings: \"%s\", %%n %u", (char *)mem + outbuf, rd32(scratch));
    uint32_t va = os_alloc(NULL, 16);
    wr32(va, 42);
    wr32(va + 4, gstr("va"));
    CALL("vsprintf", outbuf, gstr("%d %s"), va);
    CHECK(!strcmp((char *)mem + outbuf, "42 va"), "vsprintf: \"%s\"", (char *)mem + outbuf);
    /* snprintf cuts short, and says how long it would have been */
    memset(mem + outbuf, 'Z', 16);
    uint32_t n = CALL("snprintf", outbuf, 6, gstr("%d-%d"), 12345, 678);
    CHECK(n == 9 && !strcmp((char *)mem + outbuf, "12345"), "snprintf: %u \"%s\"", n, (char *)mem + outbuf);
    /* more than eight arguments: the rest come from the parameter area */
    CALL("sprintf", outbuf, gstr("%d %d %d %d %d %d %d %d %d %d"), 1, 2, 3, 4, 5, 6, 7, 8, 9, 10);
    CHECK(!strcmp((char *)mem + outbuf, "1 2 3 4 5 6 7 8 9 10"), "sprintf with 12 arguments: \"%s\"", (char *)mem + outbuf);
    printf("  printf: 20000 integer and 40000 floating-point formats as the host's\n");
}

/* ---- strtod ---- */
static void one_strtod(const char *text)
{
    uint32_t a = gstr(text);
    errno = 0;
    char *end;
    double want = strtod(text, &end);
    CALL("strtod", a, scratch);
    uint64_t got = fpr[1];
    uint32_t used = rd32(scratch) - a;
    bool same = got == dbits(want) || (isnan(want) && (got >> 52 & 0x7FF) == 0x7FF && (got & 0xFFFFFFFFFFFFFull));
    CHECK(same && used == (uint32_t)(end - text), "strtod(\"%.80s\"): %016llx used %u, want %016llx used %d", text,
          (unsigned long long)got, used, (unsigned long long)dbits(want), (int)(end - text));
}

static void test_strtod(void)
{
    static const char *fixed[] = {
        "0", "-0", "1", "  +12.5e3xyz", ".5", "5.", ".", "e5", "1e", "1e+", "inf", "-Infinity", "nan", "NAN(abc)",
        "1e400", "-1e400", "1e-400", "2.4703282292062327e-324", "2.4703282292062328e-324",
        "4.9406564584124654e-324", "2.2250738585072011e-308", "2.2250738585072014e-308",
        "1.7976931348623157e308", "1.7976931348623158e308", "1.7976931348623159e308",
        "9007199254740993", "9007199254740992.5", "0.1", "0.3", "123456789012345678901234567890",
        "000000000000000000001.000000000000000000000", "3.14159265358979323846264338327950288",
    };
    for (unsigned i = 0; i < sizeof fixed / sizeof fixed[0]; i++)
        one_strtod(fixed[i]);
    static char t[2000];
    for (int i = 0; i < 20000; i++) {
        uint32_t mark = brk_at;
        switch (pick(4)) {
        case 0: {                               /* random digits and exponent */
            int n = 0, nd = 1 + (int)pick(pick(10) ? 25 : 900);
            if (pick(2)) t[n++] = '-';
            for (int k = 0; k < nd; k++) {
                if (k == (int)pick((uint32_t)nd + 1) && !strchr(t, '.'))
                    t[n++] = '.';
                t[n++] = (char)('0' + pick(10));
            }
            n += sprintf(t + n, "e%d", (int)pick(700) - 350);
            t[n] = 0;
            break;
        }
        case 1: {                               /* the exact halfway point between two doubles */
            double d = bitsd(random_double() & ~(1ull << 63));
            if (!isfinite(d) || d == DBL_MAX)
                d = 1.0;
            long double mid = ((long double)d + (long double)nextafter(d, INFINITY)) / 2;
            snprintf(t, sizeof t, "%.900Le", mid);
            break;
        }
        case 2: {                               /* a double's shortest-ish text, nudged */
            double d = bitsd(random_double());
            snprintf(t, sizeof t, "%.*g", 1 + (int)pick(20), d);
            break;
        }
        default: {                              /* near the denormals and overflow */
            snprintf(t, sizeof t, "%d.%de%d", (int)pick(10), (int)pick(100000), pick(2) ? -300 - (int)pick(30) : 300 + (int)pick(10));
        }
        }
        one_strtod(t);
        brk_at = mark;
    }
    printf("  strtod: 20000 random texts give the host's doubles\n");
}

/* ---- strtol / strtoul ---- */
static void test_strtol(void)
{
    static const char *chars = "0123456789abcdefxzXZ+- ";
    char t[40];
    for (int i = 0; i < 20000; i++) {
        int n = (int)pick(14);
        for (int k = 0; k < n; k++)
            t[k] = chars[pick(pick(2) ? 10 : 23)];
        t[n] = 0;
        int base = (int[]){ 0, 2, 8, 10, 16, 36 }[pick(6)];
        if (strstr(t, "0b") || strstr(t, "0B"))
            continue;                           /* C23's binary prefix: the host takes it, C89 didn't */
        uint32_t mark = brk_at, a = gstr(t);
        char *end;
        errno = 0;
        long long w = strtoll(t, &end, base);
        int32_t want = w > INT32_MAX ? INT32_MAX : w < INT32_MIN ? INT32_MIN : (int32_t)w;
        uint32_t got = CALL("strtol", a, scratch, (uint32_t)base);
        CHECK((int32_t)got == want && rd32(scratch) - a == (uint32_t)(end - t), "strtol(\"%s\", %d): %d, want %d", t,
              base, (int32_t)got, want);
        unsigned long long uw = strtoull(t, &end, base);
        bool neg = strchr(t, '-') && strchr(t, '-') < end;
        uint32_t uwant;
        if (errno == ERANGE)
            uwant = 0xFFFFFFFFu;
        else {
            unsigned long long mag = neg ? (unsigned long long)0 - uw : uw;
            uwant = mag > 0xFFFFFFFFull ? 0xFFFFFFFFu : neg ? (uint32_t)0 - (uint32_t)mag : (uint32_t)mag;
        }
        got = CALL("strtoul", a, scratch, (uint32_t)base);
        CHECK(got == uwant && rd32(scratch) - a == (uint32_t)(end - t), "strtoul(\"%s\", %d): %u, want %u", t, base,
              got, uwant);
        brk_at = mark;
    }
    CHECK(CALL("atoi", gstr("  -42abc")) == (uint32_t)-42, "atoi");
    printf("  strtol, strtoul: 20000 random texts as the host's (32-bit long)\n");
}

/* ---- sscanf ---- */
static void test_sscanf(void)
{
    uint32_t a = os_alloc(NULL, 64), b = os_alloc(NULL, 64), c = os_alloc(NULL, 64), d = os_alloc(NULL, 64);
    uint32_t n = CALL("sscanf", gstr("  12 0x1F hello 3.25 rest"), gstr("%d %x %s %lf%n"), a, b, c, d, scratch);
    CHECK(n == 4 && rd32(a) == 12 && rd32(b) == 31 && !strcmp((char *)mem + c, "hello") &&
          ((uint64_t)rd32(d) << 32 | rd32(d + 4)) == dbits(3.25) && rd32(scratch) == 20,
          "sscanf numbers: %u %u %u \"%s\" n=%u", n, rd32(a), rd32(b), (char *)mem + c, rd32(scratch));
    n = CALL("sscanf", gstr("abc,def;7"), gstr("%[a-z],%[^;];%*d"), a, b);
    CHECK(n == 2 && !strcmp((char *)mem + a, "abc") && !strcmp((char *)mem + b, "def"), "sscanf sets: %u", n);
    n = CALL("sscanf", gstr("-1.5e2"), gstr("%f"), a);
    CHECK(n == 1 && rd32(a) == 0xC3160000u, "sscanf %%f: %u %08x", n, rd32(a));
    n = CALL("sscanf", gstr(""), gstr("%d"), a);
    CHECK((int32_t)n == -1, "sscanf of nothing: %d", (int32_t)n);
    n = CALL("sscanf", gstr("12 x"), gstr("%d %d"), a, b);
    CHECK(n == 1, "sscanf stops at a mismatch: %u", n);
    n = CALL("sscanf", gstr("XY"), gstr("%c%c"), a, a + 1);
    CHECK(n == 2 && mem[a] == 'X' && mem[a + 1] == 'Y', "sscanf %%c");
    n = CALL("sscanf", gstr("123456"), gstr("%3d%2d"), a, b);
    CHECK(n == 2 && rd32(a) == 123 && rd32(b) == 45, "sscanf widths: %u %u", rd32(a), rd32(b));
    n = CALL("sscanf", gstr("-9876543210"), gstr("%lld"), a);
    CHECK(n == 1 && ((uint64_t)rd32(a) << 32 | rd32(a + 4)) == (uint64_t)-9876543210LL, "sscanf %%lld");
    printf("  sscanf: conversions, sets, widths, failures\n");
}

/* ---- strings, characters, memory ---- */
static void test_strings(void)
{
    char x[40], y[40];
    for (int i = 0; i < 5000; i++) {
        int nx = (int)pick(12), ny = (int)pick(12);
        for (int k = 0; k < nx; k++) x[k] = (char)('a' + pick(4));
        for (int k = 0; k < ny; k++) y[k] = (char)('a' + pick(4));
        x[nx] = y[ny] = 0;
        uint32_t mark = brk_at, a = gstr(x), b = gstr(y);
        int w = strcmp(x, y), g = (int32_t)CALL("strcmp", a, b);
        CHECK((w > 0) == (g > 0) && (w < 0) == (g < 0), "strcmp(%s, %s)", x, y);
        uint32_t k = pick(6);
        w = strncmp(x, y, k);
        g = (int32_t)CALL("strncmp", a, b, k);
        CHECK((w > 0) == (g > 0) && (w < 0) == (g < 0), "strncmp(%s, %s, %u)", x, y, k);
        char *ws = strstr(x, y);
        uint32_t gs = CALL("strstr", a, b);
        CHECK(gs == (ws ? a + (uint32_t)(ws - x) : 0), "strstr(%s, %s)", x, y);
        CHECK(CALL("strspn", a, b) == strspn(x, y) && CALL("strcspn", a, b) == strcspn(x, y), "strspn/strcspn(%s, %s)", x, y);
        ws = strrchr(x, 'b');
        CHECK(CALL("strrchr", a, 'b') == (ws ? a + (uint32_t)(ws - x) : 0), "strrchr(%s)", x);
        ws = strpbrk(x, y);
        CHECK(CALL("strpbrk", a, b) == (ws ? a + (uint32_t)(ws - x) : 0), "strpbrk(%s, %s)", x, y);
        brk_at = mark;
    }
    uint32_t t = gstr("  one, two,,three  ");
    uint32_t d = gstr(" ,");
    const char *want[] = { "one", "two", "three" };
    uint32_t p = CALL("strtok", t, d);
    for (int i = 0; i < 3; i++) {
        CHECK(p && !strcmp((char *)mem + p, want[i]), "strtok %d", i);
        p = CALL("strtok", 0, d);
    }
    CHECK(!p, "strtok ends");
    CALL("strcpy", outbuf, gstr("abc"));
    CALL("strcat", outbuf, gstr("def"));
    CALL("strncat", outbuf, gstr("ghijk"), 2);
    CHECK(!strcmp((char *)mem + outbuf, "abcdefgh") && CALL("strlen", outbuf) == 8, "strcpy/strcat/strncat");
    memset(mem + outbuf, 'Z', 10);
    CALL("strncpy", outbuf, gstr("ab"), 5);
    CHECK(!memcmp(mem + outbuf, "ab\0\0\0ZZ", 7), "strncpy pads with zeros");
    for (int c = -1; c < 256; c++) {
        static const char *names[] = { "isalnum", "isalpha", "iscntrl", "isdigit", "isgraph", "islower", "isprint",
                                       "ispunct", "isspace", "isupper", "isxdigit" };
        int (*fns[])(int) = { isalnum, isalpha, iscntrl, isdigit, isgraph, islower, isprint, ispunct, isspace, isupper, isxdigit };
        for (int f = 0; f < 11; f++) {
            bool w = c >= 0 && c < 128 && fns[f](c);
            CHECK((CALL(names[f], (uint32_t)c) != 0) == w, "%s(%d)", names[f], c);
        }
        if (c >= 0 && c < 128)
            CHECK(CALL("toupper", (uint32_t)c) == (uint32_t)toupper(c) && CALL("tolower", (uint32_t)c) == (uint32_t)tolower(c),
                  "toupper/tolower(%d)", c);
    }
    uint32_t m = CALL("malloc", 100), z = CALL("calloc", 10, 10);
    CHECK(m && z && !memcmp(mem + z, (char[100]){ 0 }, 100), "malloc, calloc");
    memset(mem + m, 7, 100);
    uint32_t m2 = CALL("realloc", m, 200);
    CHECK(m2 && mem[m2] == 7 && mem[m2 + 99] == 7, "realloc keeps the contents");
    CALL("free", m2);
    CALL("free", z);
    CALL("free", 0x12345);                      /* not malloc's: ignored */
    CHECK(!S.fault, "free of a stray pointer does nothing");
    CHECK(CALL("memcmp", gstr("abc"), gstr("abd"), 3) != 0 && CALL("memcmp", gstr("abc"), gstr("abd"), 2) == 0, "memcmp");
    CALL("div", scratch, (uint32_t)-7, 2);
    CHECK((int32_t)rd32(scratch) == -3 && (int32_t)rd32(scratch + 4) == -1, "div");
    CHECK(CALL("strlen", MEM + 5) == 0 && S.fault, "a pointer outside memory is caught");
    printf("  strings, characters and memory blocks as the host's\n");
}

/* ---- qsort, bsearch, rand ---- */
static void test_sort(void)
{
    uint32_t n = 1000, base = os_alloc(NULL, 4 * n);
    int32_t *host = malloc(4 * n);
    for (uint32_t i = 0; i < n; i++) {
        host[i] = (int32_t)(rnd() % 100000);
        wr32(base + 4 * i, (uint32_t)host[i]);
    }
    CALL("qsort", base, n, 4, 0x100);
    bool sorted = true;
    for (uint32_t i = 1; i < n; i++)
        sorted &= (int32_t)rd32(base + 4 * (i - 1)) <= (int32_t)rd32(base + 4 * i);
    CHECK(sorted, "qsort sorts 1000 numbers through a PowerPC comparator");
    uint32_t key = os_alloc(NULL, 4);
    wr32(key, rd32(base + 4 * 500));
    uint32_t f = CALL("bsearch", key, base, n, 4, 0x100);
    CHECK(f && rd32(f) == rd32(key), "bsearch finds one");
    wr32(key, 100001);
    CHECK(!CALL("bsearch", key, base, n, 4, 0x100), "bsearch finds none");
    free(host);
    CALL("srand", 1);
    uint32_t r1 = CALL("rand");
    CALL("srand", 1);
    CHECK(CALL("rand") == r1 && r1 <= 32767, "rand repeats after srand");
    printf("  qsort and bsearch call back into the program\n");
}

/* ---- files ---- */
static void test_files(void)
{
    uint32_t w = gstr("w"), r = gstr("r"), ap = gstr("a"), rp = gstr("r+");
    uint32_t fp = CALL("fopen", gstr("notes"), w);
    CHECK(fp, "fopen for writing");
    for (int i = 0; i < 300; i++)
        CALL("fprintf", fp, gstr("line %d: %s\r"), (uint32_t)i, gstr("some text"));
    CHECK(CALL("fclose", fp) == 0, "fclose");
    struct hfile *h = find("notes");
    CHECK(h && h->len > 4000 && !memcmp(h->data, "line 0: some text\rline 1", 24), "what fprintf wrote: %u bytes",
          h ? h->len : 0);
    fp = CALL("fopen", gstr("notes"), r);
    uint32_t line = os_alloc(NULL, 100);
    int lines = 0;
    while (CALL("fgets", line, 100, fp))
        lines++;
    CHECK(lines == 300 && CALL("feof", fp), "fgets reads 300 lines, then end of file (%d)", lines);
    CALL("rewind", fp);
    uint32_t num = os_alloc(NULL, 4);
    CHECK(CALL("fscanf", fp, gstr("line %d:"), num) == 1 && rd32(num) == 0, "fscanf");
    CHECK(CALL("fgetc", fp) == ' ', "fscanf leaves the next character");
    CALL("ungetc", 'Q', fp);
    CHECK(CALL("fgetc", fp) == 'Q', "ungetc");
    CALL("fseek", fp, (uint32_t)-5, 2);
    CHECK(CALL("ftell", fp) == h->len - 5, "fseek from the end, ftell");
    CALL("fclose", fp);
    fp = CALL("fopen", gstr("notes"), ap);
    CALL("fputs", gstr("THE END"), fp);
    CALL("fclose", fp);
    CHECK(!memcmp(h->data + h->len - 7, "THE END", 7), "fopen \"a\" appends");
    fp = CALL("fopen", gstr("notes"), rp);
    CALL("fseek", fp, 5, 0);
    CALL("fwrite", gstr("XYZ"), 1, 3, fp);
    CALL("fseek", fp, 0, 0);
    uint32_t got = os_alloc(NULL, 16);
    CHECK(CALL("fread", got, 1, 10, fp) == 10 && !memcmp(mem + got, "line XYZsom", 10), "r+: write then read");
    CALL("fclose", fp);
    CHECK(!CALL("fopen", gstr("missing"), r) && rd32(S.data + STDC_ERRNO) == STDC_ENOENT, "fopen of a missing file");
    CHECK(CALL("rename", gstr("notes"), gstr("notes2")) == 0 && find("notes2"), "rename");
    CHECK(CALL("remove", gstr("notes2")) == 0 && !find("notes2"), "remove");
    /* stdout, stderr: whole lines to the console */
    console[0] = 0;
    CALL("printf", gstr("hello %s\r"), gstr("world"));
    CALL("puts", gstr("second"));
    CALL("fputs", gstr("oops"), S.data + STDC_IOB + 2 * STDC_FILE_SIZE);
    CALL("perror", gstr("ninefold"));
    CHECK(!strcmp(console, "1:hello world|1:second|2:oops|2:ninefold: No such file or directory|"), "console: %s", console);
    /* atexit, exit */
    CALL("atexit", 0x200);
    CALL("exit", 0);
    CHECK(atexit_ran == 1 && exit_called == 1, "exit runs atexit's routines, then ends");
    printf("  files: write, read, append, update, seek, ungetc, rename, remove; console lines\n");
}

/* ---- time ---- */
static void test_time(void)
{
    const uint32_t mac_to_unix = 2082844800u;
    uint32_t tp = os_alloc(NULL, 4);
    for (int i = 0; i < 5000; i++) {
        uint32_t t = rnd();
        wr32(tp, t);
        uint32_t tm = CALL("localtime", tp);
        time_t ut = (time_t)t - (time_t)mac_to_unix;
        struct tm w;
        gmtime_r(&ut, &w);
        int32_t f[9];
        for (int k = 0; k < 9; k++)
            f[k] = (int32_t)rd32(tm + 4 * (uint32_t)k);
        CHECK(f[0] == w.tm_sec && f[1] == w.tm_min && f[2] == w.tm_hour && f[3] == w.tm_mday && f[4] == w.tm_mon &&
                  f[5] == w.tm_year && f[6] == w.tm_wday && f[7] == w.tm_yday,
              "localtime(%u): %d-%d-%d %d:%d:%d wday %d yday %d", t, f[5] + 1900, f[4] + 1, f[3], f[2], f[1], f[0], f[6], f[7]);
        CHECK(CALL("mktime", tm) == t, "mktime(localtime(%u))", t);
        char want[200];
        static const char *fmts[] = { "%a %A %b %B %d %e %H %I %j %m %M %p %S %U %w %W %y %Y %%", "%c", "%x %X" };
        const char *fm = fmts[pick(3)];
        strftime(want, sizeof want, fm, &w);
        uint32_t n = CALL("strftime", outbuf, 200, gstr(fm), tm);
        CHECK(n == strlen(want) && !strcmp((char *)mem + outbuf, want), "strftime(\"%s\"): \"%s\", want \"%s\"", fm,
              (char *)mem + outbuf, want);
        char *a = asctime(&w);
        a[strlen(a) - 1] = '\r';
        CHECK(!strcmp((char *)mem + CALL("asctime", tm), a), "asctime: %s", (char *)mem + CALL("asctime", tm));
    }
    /* mktime puts things right: 31 March + 1 day, 25:61 */
    uint32_t tm = os_alloc(NULL, 36);
    int32_t in[9] = { 0, 61, 25, 32, 2, 124, 0, 0, 0 };
    for (int k = 0; k < 9; k++)
        wr32(tm + 4 * (uint32_t)k, (uint32_t)in[k]);
    uint32_t t = CALL("mktime", tm);
    CHECK(rd32(tm + 12) == 2 && rd32(tm + 16) == 3 && rd32(tm + 8) == 2 && rd32(tm + 4) == 1,
          "mktime normalises (%u: %u/%u %u:%u)", t, rd32(tm + 16) + 1, rd32(tm + 12), rd32(tm + 8), rd32(tm + 4));
    CALL("difftime", 1000, 1600);
    CHECK(fpr[1] == dbits(-600.0), "difftime");
    CHECK(CALL("time", tp) == 3786825600u && rd32(tp) == 3786825600u, "time");
    printf("  time: localtime, mktime, strftime and asctime as the host's gmtime on 5000 dates\n");
}

static void test_single(void)
{
    for (int i = 0; i < 200000; i++) {
        uint64_t b = random_double();
        if ((b >> 52 & 0x7FF) == 0x7FF && (b & 0xFFFFFFFFFFFFFull))
            continue;
        float f = (float)bitsd(b);
        uint32_t w;
        memcpy(&w, &f, 4);
        CHECK(stdc_double_to_single(b) == w, "double %016llx to single: %08x, want %08x", (unsigned long long)b,
              stdc_double_to_single(b), w);
    }
    printf("  doubles to singles: 200000 as the host rounds them\n");
}

int main(void)
{
    mem = calloc(1, MEM);
    for (int i = 0; i < 64; i++)
        open_refs[i] = -1;
    struct stdc_os os = {
        .ctx = NULL, .mem = mem, .size = MEM, .alloc = os_alloc, .dispose = os_dispose, .open = os_open,
        .read = os_read, .write = os_write, .get_eof = os_get_eof, .close = os_close, .remove = os_remove,
        .rename = os_rename, .console = os_console, .call = os_call, .seconds = os_seconds, .ticks = os_ticks,
        .exit = os_exit,
    };
    stdc_init(&S, &os, os_alloc(NULL, STDC_DATA_SIZE));
    scratch = os_alloc(NULL, 64);
    outbuf = os_alloc(NULL, 4096);
    CHECK(stdc_data_symbol("errno") == STDC_ERRNO && stdc_data_symbol("_iob") == STDC_IOB && stdc_data_symbol("x") < 0,
          "data symbols");
    test_printf();
    test_strtod();
    test_strtol();
    test_sscanf();
    test_strings();
    test_sort();
    test_files();
    test_time();
    test_single();
    if (failures) {
        printf("stdclib: %d of %d checks FAILED\n", failures, checks);
        return 1;
    }
    printf("stdclib: all %d checks passed\n", checks);
    return 0;
}
