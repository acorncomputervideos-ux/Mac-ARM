/* Host unit test for src/kernel/partition.c against images built by
 * tools/mksdimg.py (MBR, GPT and Apple Partition Map). */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "partition.h"

int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

static int file_read(void *ctx, uint64_t lba, uint32_t count, void *buf)
{
    FILE *f = ctx;
    if (fseek(f, (long)(lba * 512), SEEK_SET)) return -1;
    return fread(buf, 512, count, f) == count ? 0 : -1;
}

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", path, __LINE__, #c); fails++; } } while (0)

static void scan(const char *path, struct part_table *t)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); fails++; return; }
    fseek(f, 0, SEEK_END);
    uint64_t blocks = (uint64_t)ftell(f) / 512;
    partition_scan(file_read, f, blocks, t);
    fclose(f);
    printf("%s: %s, %d partition(s)\n", path, part_scheme_name(t->scheme), t->n);
    for (int i = 0; i < t->n; i++)
        printf("  %d: %-20s %-14s %8llu blocks  label='%s' name='%s'\n", i + 1, t->p[i].type,
               fs_kind_name(t->p[i].fs), (unsigned long long)t->p[i].count, t->p[i].label, t->p[i].name);
}

int main(int argc, char **argv)
{
    struct part_table t;
    const char *path;

    path = argv[1]; scan(path, &t);
    CHECK(t.scheme == SCHEME_MBR && t.n == 3);
    CHECK(t.p[0].fs == FS_FAT32 && !strcmp(t.p[0].label, "NINEBOOT") && t.p[0].first == 2048);
    CHECK(t.p[1].fs == FS_SCRATCH);
    CHECK(t.p[2].fs == FS_HFS && !strcmp(t.p[2].label, "Macintosh HD"));

    path = argv[2]; scan(path, &t);
    CHECK(t.scheme == SCHEME_GPT && t.n == 2);
    CHECK(t.p[0].fs == FS_FAT32 && !strcmp(t.p[0].label, "NINEBOOT"));
    CHECK(!strcmp(t.p[0].name, "Ninefold boot"));
    CHECK(t.p[1].fs == FS_HFSPLUS && !strcmp(t.p[1].type, "Apple HFS+"));

    path = argv[3]; scan(path, &t);
    CHECK(t.scheme == SCHEME_APM && t.n == 3);
    CHECK(t.p[0].fs == FS_APPLE_META && !strcmp(t.p[0].type, "Apple_partition_map"));
    CHECK(t.p[1].fs == FS_HFS && !strcmp(t.p[1].type, "Apple_HFS") && !strcmp(t.p[1].label, "Macintosh HD"));
    CHECK(t.p[2].fs == FS_APPLE_META && !strcmp(t.p[2].type, "Apple_Free"));

    (void)argc;
    printf(fails ? "partition: %d failure(s)\n" : "partition: all tests passed\n", fails);
    return fails != 0;
}
