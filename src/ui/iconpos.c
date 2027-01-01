/* Icon positions (see iconpos.h). Original code. */
#include "ui/iconpos.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"

struct pos { char *path; int16_t h, v; };
static struct pos *tab;
static int n, cap;
static bool loaded, dirty;

static char *dup_str(const char *s, size_t len)
{
    char *d = kmalloc(len + 1);
    if (d) {
        memcpy(d, s, len);
        d[len] = 0;
    }
    return d;
}

static void drop(int i)
{
    kfree(tab[i].path);
    tab[i] = tab[--n];
}

static bool add(const char *path, size_t len, int16_t h, int16_t v)
{
    if (n == cap) {
        int nc = cap ? cap * 2 : 64;
        if (nc > ICONPOS_MAX)
            nc = ICONPOS_MAX;
        if (n == nc)
            drop(0);                     /* full: the oldest goes */
        else {
            struct pos *t = kmalloc(sizeof *t * (size_t)nc);
            if (!t)
                return false;
            if (n)
                memcpy(t, tab, sizeof *t * (size_t)n);
            kfree(tab);
            tab = t;
            cap = nc;
        }
    }
    char *p = dup_str(path, len);
    if (!p)
        return false;
    tab[n++] = (struct pos){ p, h, v };
    return true;
}

static int parse_int(const char **s)
{
    int sign = 1, x = 0;
    if (**s == '-') {
        sign = -1;
        (*s)++;
    }
    while (**s >= '0' && **s <= '9')
        x = x * 10 + (*(*s)++ - '0');
    return sign * x;
}

/* Read the file, once there is a volume to read it from. */
static void load(void)
{
    if (loaded || !vfs_volume_count())
        return;
    loaded = true;
    char *buf;
    uint32_t len;
    if (vfs_read_file(ICONPOS_FILE, (void **)&buf, &len, 1u << 20))
        return;
    const char *s = buf, *end = buf + len;
    while (s < end) {
        const char *eol = s;
        while (eol < end && *eol != '\n')
            eol++;
        if (*s != '#') {
            const char *p = s;
            int h = parse_int(&p);
            if (*p == ' ') {
                p++;
                int v = parse_int(&p);
                if (*p == ' ' && p + 1 < eol && p[1] == '/' && h >= -32768 && h < 32768 && v >= -32768 && v < 32768)
                    add(p + 1, (size_t)(eol - p - 1), (int16_t)h, (int16_t)v);
            }
        }
        s = eol + 1;
    }
    kfree(buf);
}

static int find(const char *path)
{
    for (int i = 0; i < n; i++)
        if (!strcmp(tab[i].path, path))
            return i;
    return -1;
}

bool iconpos_get(const char *path, int16_t *h, int16_t *v)
{
    load();
    int i = find(path);
    if (i < 0)
        return false;
    *h = tab[i].h;
    *v = tab[i].v;
    return true;
}

void iconpos_set(const char *path, int16_t h, int16_t v)
{
    load();
    for (const char *c = path; *c; c++)
        if (*c == '\n')
            return;                              /* would break the file's lines */
    if (path[0] != '/')
        return;
    int i = find(path);
    if (i >= 0) {
        if (tab[i].h == h && tab[i].v == v)
            return;
        tab[i].h = h;
        tab[i].v = v;
    } else if (!add(path, strlen(path), h, v)) {
        return;
    }
    dirty = true;
}

/* Is `p` the path `dir` or inside it? */
static bool within(const char *p, const char *dir, size_t dl)
{
    for (size_t i = 0; i < dl; i++)
        if (p[i] != dir[i])                      /* stops at p's end too */
            return false;
    return p[dl] == 0 || p[dl] == '/';
}

void iconpos_forget(const char *path)
{
    load();
    size_t dl = strlen(path);
    for (int i = 0; i < n;)
        if (within(tab[i].path, path, dl)) {
            drop(i);
            dirty = true;
        } else {
            i++;
        }
}

void iconpos_drop(const char *path)
{
    load();
    int i = find(path);
    if (i >= 0) {
        drop(i);
        dirty = true;
    }
}

void iconpos_moved(const char *from, const char *to)
{
    load();
    size_t fl = strlen(from), tl = strlen(to);
    for (int i = 0; i < n;) {
        char *p = tab[i].path;
        if (!within(p, from, fl)) {
            i++;
            continue;
        }
        dirty = true;
        if (!p[fl]) {                            /* the item itself: placed afresh */
            drop(i);
            continue;
        }
        size_t rest = strlen(p + fl);
        char *np = kmalloc(tl + rest + 1);
        if (!np) {
            drop(i);
            continue;
        }
        memcpy(np, to, tl);
        memcpy(np + tl, p + fl, rest + 1);
        kfree(p);
        tab[i].path = np;
        i++;
    }
}

int iconpos_save(void)
{
    if (!dirty)
        return 0;
    size_t size = 64;
    for (int i = 0; i < n; i++)
        size += strlen(tab[i].path) + 16;
    char *b = kmalloc(size);
    if (!b)
        return E_NOMEM;
    size_t k = (size_t)ksnprintf(b, size, "# Ninefold icon positions: h v path\n");
    for (int i = 0; i < n; i++)
        k += (size_t)ksnprintf(b + k, size - k, "%d %d %s\n", tab[i].h, tab[i].v, tab[i].path);
    int r = vfs_write_file(ICONPOS_FILE, b, (uint32_t)k);
    kfree(b);
    if (!r)
        dirty = false;
    return r;
}

void iconpos_reset(void)
{
    while (n)
        drop(n - 1);
    kfree(tab);
    tab = NULL;
    cap = 0;
    loaded = dirty = false;
}

int iconpos_count(void)
{
    load();
    return n;
}
