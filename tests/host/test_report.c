/* Host test for src/kernel/report.c: the page about a program that quit
 * badly, and keeping only the newest twenty. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clock.h"
#include "package.h"
#include "report.h"
#include "vfs.h"
#include "toolbox/utils.h"
#define CHECK(c) do { if (!(c)) { printf("report: line %d: %s\n", __LINE__, #c); exit(1); } } while (0)

static char names[64][VFS_MAX_NAME], page[9000], printed[3000];
static int files, hour;
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
void kprintf(const char *f, ...) { (void)f; }
int ksnprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
size_t klog_copy(char *o, size_t cap) { size_t n = MIN(strlen(printed), cap); memcpy(o, printed, n); return n; }
uint32_t clock_now(void) { return 0; }
void SecondsToDate(uint32_t s, DateTimeRec *d) { (void)s; *d = (DateTimeRec){ 2027, 1, 2, (int16_t)hour, 5, 9, 7 }; }
const char *vfs_strerror(int e) { (void)e; return "?"; }
int vfs_mkdir(const char *p) { CHECK(!strcmp(p, REPORTS)); return 0; }
int vfs_list(const char *p, int (*cb)(void *, const struct vfs_dirent *), void *ctx)
{
    (void)p;
    static struct vfs_dirent e;
    for (int i = 0; i < files; i++) {
        strcpy(e.name, names[i]);
        cb(ctx, &e);
    }
    return 0;
}
int vfs_unlink(const char *p)
{
    for (int i = 0; i < files; i++)
        if (!strcmp(names[i], p + strlen(REPORTS) + 1)) {
            memmove(names[i], names[i + 1], (size_t)(--files - i) * sizeof names[0]);
            return 0;
        }
    CHECK(!"there");
    return -1;
}
int vfs_write_file(const char *p, const void *b, uint32_t n)
{
    CHECK(n < sizeof page);
    memcpy(page, b, n);
    page[n] = 0;
    strcpy(names[files++], p + strlen(REPORTS) + 1);
    return 0;
}
int package_installed(int i, struct package_info *in)
{
    if (i > 1)
        return -1;
    strcpy(in->opens, i ? "Applications/Snap" : "/Applications/Other");
    strcpy(in->version, i ? "1.4" : "9");
    return 0;
}

static uint64_t stack[64];
static uint64_t read_(uintptr_t a) { CHECK(a >= 1000 && a + 8 <= 1000 + sizeof stack && !(a & 7)); return stack[(a - 1000) / 8]; }
static uint64_t at(int i) { return 1000 + (uint64_t)i * 8; }

int main(void)
{
    struct report r = { .name = "Snap", .path = "/NINEBOOT/Applications/Snap", .why = "it used memory it doesn't own", .kind = 'n', .ran_s = 1,
                        .size = 0x900, .pc = 0x123, .inside = true, .code = 0x96000045, .far = 0x10 };
    /* three calls, one of them in Ninefold, then a chain that goes wrong in every way */
    stack[4] = at(10), stack[5] = 0x50100;
    stack[10] = at(20), stack[11] = 0x777777;
    stack[20] = 0, stack[21] = 0x50200;
    report_walk(&r, at(4), 0x50080, 1000, 1000 + sizeof stack, 0x50000, read_);
    CHECK(r.nfrom == 3 && r.from[0] == 0x80 && r.from[1] == 0x100 && r.from[2] == 0x200);
    struct report q = r;
    stack[20] = at(4);                      /* round and round */
    report_walk(&q, at(4), 0, 1000, 1000 + sizeof stack, 0x50000, read_);
    CHECK(q.nfrom == 2);
    srand(3);
    for (int k = 0; k < 200000; k++) {
        for (int i = 0; i < 64; i++)
            stack[i] = rand() % 2 ? at(rand() % 70) + (rand() % 9 == 0) : 0x50000 + (uint64_t)(rand() % 0x1000);
        report_walk(&q, (uint64_t)rand() % 2000, 0x50000 + (uint64_t)(rand() % 0x1000), 1000, 1000 + sizeof stack, 0x50000, read_);
        CHECK(q.nfrom <= 16);
    }
    strcpy(printed, "process: \"Snap\" loaded\nwifi: joined Secret Network\nprocess: \"Snap\" crashed\r\n");
    char path[256];
    CHECK(!report_save(&r, path, sizeof path) && !strcmp(path, REPORTS "/Snap, 2027-01-02 000509.txt"));
    CHECK(strstr(page, "Program:   Snap 1.4\n") && strstr(page, "Open for:  1 second\n") && strstr(page, "because it used memory it doesn't own.\n"));
    CHECK(strstr(page, "at        123\n") && strstr(page, "from      80\n          100\n          200\n") && strstr(page, "crashed\n"));
    CHECK(!strstr(page, "Secret") && !strchr(page, '\r'));
    r.stuck = true, r.kind = '6';
    for (int i = 0; i < 400; i++)
        strcat(printed, i % 2 ? "68k: a\n" : "x\n");
    strcpy(r.name, "A/B: caf\x8e");
    strcpy(names[files++], "My own notes.txt");
    strcpy(names[files++], "Snap, 2027-01-02 00050x.txt");
    for (hour = 1; hour < 24; hour++) {
        CHECK(!report_save(&r, path, sizeof path));
        CHECK(strstr(page, "stopped answering") && !strstr(page, "fault"));
    }
    CHECK(!strcmp(path, REPORTS "/A-B- caf-, 2027-01-02 230509.txt"));
    CHECK(files == 22 && !strcmp(names[0], "My own notes.txt") && !strcmp(names[2], "A-B- caf-, 2027-01-02 040509.txt"));
    /* never past the end of the page, however small */
    char small[600];
    for (int cap = 1; cap <= 600; cap++) {
        int n = report_text(&r, "", "now", printed, strlen(printed), small, cap);
        CHECK(n < cap && !small[n]);
    }
    puts("report: what went wrong is told, and nothing else");
    return 0;
}
