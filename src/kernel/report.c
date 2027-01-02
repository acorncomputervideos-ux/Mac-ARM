/* Reports of programs that went wrong: see report.h. Original code. */
#include "report.h"
#include "clock.h"
#include "heap.h"
#include "kprintf.h"
#include "package.h"
#include "vfs.h"
#include "version.h"
#include "toolbox/utils.h"

enum { KEEP = 20, LINES = 12 };

void report_walk(struct report *r, uint64_t fp, uint64_t lr, uintptr_t lo, uintptr_t hi, uintptr_t base, uint64_t (*read)(uintptr_t))
{
    r->nfrom = 0;
    for (;;) {
        if (lr >= base && lr < base + r->size && r->nfrom < (int)ARRAY_SIZE(r->from) &&
            (!r->nfrom || r->from[r->nfrom - 1] != (uint32_t)(lr - base)))
            r->from[r->nfrom++] = (uint32_t)(lr - base);
        if (fp < lo || fp > hi - 16 || fp & 7 || r->nfrom == (int)ARRAY_SIZE(r->from))
            return;
        uint64_t up = read((uintptr_t)fp);
        lr = read((uintptr_t)fp + 8);
        fp = up > fp ? up : 0;                  /* they only ever go up the stack */
    }
}

static bool starts(const char *s, size_t n, const char *with)
{
    size_t k = strlen(with);
    return n >= k && !memcmp(s, with, k);
}

int report_text(const struct report *r, const char *version, const char *when, const char *log, size_t nlog, char *out, int cap)
{
    int n = 0;
#define ADD(...) do { int k_ = n < cap ? ksnprintf(out + n, (size_t)(cap - n), __VA_ARGS__) : 0; n = k_ < 0 ? n : n + k_ > cap - 1 ? cap - 1 : n + k_; } while (0)
    ADD("What went wrong\n===============\n\n");
    ADD("Program:   %s%s%s\n", r->name, version[0] ? " " : "", version);
    ADD("When:      %s\n", when);
    if (r->ran_s < 120)
        ADD("Open for:  %u second%s\n", r->ran_s, r->ran_s == 1 ? "" : "s");
    else
        ADD("Open for:  %u minutes\n", r->ran_s / 60);
    ADD("Ninefold:  %s\n\n", NINEFOLD_VERSION);
    if (r->stuck)
        ADD("%s stopped answering, and you stopped it with Force Quit.\n", r->name);
    else
        ADD("%s quit because %s.\n", r->name, r->why);
    ADD("Anything in it that was not saved is gone. The rest of Ninefold, and\nwhat is on the card, is all right.\n\n"
        "If it happens again, this page helps to find out why: send it to\nwhoever looks after the program, with a word on what you were doing.\n\n\n");
    ADD("For whoever wrote it\n--------------------\n\n");
    ADD("file      %s\n", r->path);
    ADD("kind      %s\n", r->kind == '6' ? "68k" : r->kind == 'p' ? "PowerPC" : "native");
    if (r->kind == 'n') {
        ADD("size      %x\n", r->size);
        if (r->inside)
            ADD("at        %x\n", (unsigned)r->pc);
        else
            ADD("at        %lx (not in the program)\n", (unsigned long)r->pc);
        if (!r->stuck)
            ADD("fault     %08x, address %lx\n", r->code, (unsigned long)r->far);
        for (int i = 0; i < r->nfrom; i++)
            ADD("%s%x\n", i ? "          " : "from      ", r->from[i]);
    } else {
        ADD("at        %08x\n", (unsigned)r->pc);
    }
    /* the last it, or other programs, had to say */
    const char *line[LINES];
    size_t len[LINES];
    int got = 0;
    for (size_t i = 0; i < nlog;) {
        size_t k = i;
        while (k < nlog && log[k] != '\n')
            k++;
        if (starts(log + i, k - i, "process: ") || starts(log + i, k - i, "68k: ")) {
            line[got % LINES] = log + i, len[got % LINES] = MIN(k - i, (size_t)160);
            got++;
        }
        i = k + 1;
    }
    if (got)
        ADD("\n");
    for (int i = MAX(0, got - LINES); i < got; i++) {
        for (size_t c = 0; c < len[i % LINES] && n < cap - 2; c++)
            if (line[i % LINES][c] != '\r')
                out[n++] = line[i % LINES][c];
        if (n < cap - 1)
            out[n++] = '\n';
        out[n] = 0;
    }
#undef ADD
    return n;
}

/* ---- on the card ---- */
const char *report_when(const char *name)
{
    static const char like[] = ", 0000-00-00 000000.txt";
    size_t n = strlen(name), k = sizeof like - 1;
    if (n <= k)
        return NULL;
    const char *w = name + n - k;
    for (size_t i = 0; i < k; i++)
        if (like[i] == '0' ? w[i] < '0' || w[i] > '9' : w[i] != like[i])
            return NULL;
    return w + 2;
}

struct oldest { char name[VFS_MAX_NAME]; int n; };
static int look(void *ctx, const struct vfs_dirent *e)
{
    struct oldest *o = ctx;
    const char *w = report_when(e->name);
    if (e->dir || !w)
        return 0;
    if (!o->n++ || strcmp(w, report_when(o->name)) < 0)
        ksnprintf(o->name, sizeof o->name, "%s", e->name);
    return 0;
}

static void throw_old(void)
{
    struct oldest *o = kmalloc(sizeof *o);
    char p[VFS_MAX_NAME + 32];
    for (int i = 0; o && i < 8; i++) {
        memset(o, 0, sizeof *o);
        if (vfs_list(REPORTS, look, o) || o->n <= KEEP)
            break;
        ksnprintf(p, sizeof p, "%s/%s", REPORTS, o->name);
        if (vfs_unlink(p))
            break;
    }
    kfree(o);
}

int report_save(const struct report *r, char *path, int cap)
{
    enum { ROOM = 8192, LOG = 65536 };
    char *t = kmalloc(ROOM), *log = kmalloc(LOG), when[40], name[40];
    int e = E_NOMEM;
    if (t && log) {
        DateTimeRec d;
        SecondsToDate(clock_now(), &d);
        ksnprintf(when, sizeof when, "%04d-%02d-%02d, %02d:%02d", d.year, d.month, d.day, d.hour, d.minute);
        int k = 0;
        for (const char *s = r->name; *s && k < (int)sizeof name - 1; s++)
            name[k++] = *s == '/' || *s == ':' || *s == '\\' || *s == '?' || *s == '*' || *s == '"' || *s == '<' || *s == '>' || *s == '|' || (uint8_t)*s < 32 || (uint8_t)*s > 126 ? '-' : *s;
        name[k] = 0;
        ksnprintf(path, (size_t)cap, "%s/%s, %04d-%02d-%02d %02d%02d%02d.txt", REPORTS, name, d.year, d.month, d.day, d.hour, d.minute, d.second);
        char version[16] = "";
        struct package_info *in = kmalloc(sizeof *in);
        for (int i = 0; in && !version[0] && !package_installed(i, in); i++) {
            const char *o = in->opens[0] == '/' ? in->opens + 1 : in->opens, *at = r->path + 1;
            while (*at && *at != '/')           /* after the disk's name */
                at++;
            if (o[0] && *at && !strcmp(at + 1, o))
                ksnprintf(version, sizeof version, "%s", in->version);
        }
        kfree(in);
        int n = report_text(r, version, when, log, klog_copy(log, LOG), t, ROOM);
        vfs_mkdir(REPORTS);
        e = vfs_write_file(path, t, (uint32_t)n);
        if (!e)
            throw_old();
        kprintf("report: %s%s\n", e ? "not written: " : "", e ? vfs_strerror(e) : path);
    }
    kfree(t);
    kfree(log);
    return e;
}
