#include "settings.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"

#define MAX_LINES 200
#define LINE_LEN 128

static char lines[MAX_LINES][LINE_LEN];
static int nlines;

static const char *skip_ws(const char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    return s;
}

/* If line i is "key = value", return a pointer to value and set *klen. */
static const char *parse(int i, int *klen)
{
    const char *s = skip_ws(lines[i]);
    if (*s == '#' || !*s)
        return NULL;
    const char *eq = s;
    while (*eq && *eq != '=')
        eq++;
    if (!*eq)
        return NULL;
    const char *ke = eq;
    while (ke > s && (ke[-1] == ' ' || ke[-1] == '\t'))
        ke--;
    *klen = (int)(ke - s);
    return skip_ws(eq + 1);
}

static int find(const char *key)
{
    int kl = (int)strlen(key);
    for (int i = 0; i < nlines; i++) {
        int n;
        const char *s = skip_ws(lines[i]);
        if (parse(i, &n) && n == kl && !memcmp(s, key, (size_t)kl))
            return i;
    }
    return -1;
}

int settings_load(void)
{
    char *buf;
    uint32_t len;
    nlines = 0;
    int r = vfs_read_file(SETTINGS_PATH, (void **)&buf, &len, 65536);
    if (r) {
        kprintf("settings: %s: %s, using defaults\n", SETTINGS_PATH, vfs_strerror(r));
        return r;
    }
    for (const char *p = buf; *p && nlines < MAX_LINES;) {
        int k = 0;
        while (*p && *p != '\n') {
            if (*p != '\r' && k < LINE_LEN - 1)
                lines[nlines][k++] = *p;
            p++;
        }
        lines[nlines][k] = 0;
        /* trailing whitespace */
        while (k > 0 && (lines[nlines][k - 1] == ' ' || lines[nlines][k - 1] == '\t'))
            lines[nlines][--k] = 0;
        nlines++;
        if (*p == '\n')
            p++;
    }
    kfree(buf);
    kprintf("settings: loaded %d line(s) from %s\n", nlines, SETTINGS_PATH);
    return 0;
}

const char *settings_get(const char *key, const char *def)
{
    int i = find(key), n;
    return i < 0 ? def : parse(i, &n);
}

uint32_t settings_get_hex(const char *key, uint32_t def)
{
    const char *s = settings_get(key, NULL);
    if (!s || !*s)
        return def;
    if (*s == '#')
        s++;
    uint32_t v = 0;
    int n = 0;
    for (; *s; s++, n++) {
        char c = *s;
        if (c >= '0' && c <= '9') v = v * 16 + (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') v = v * 16 + (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v = v * 16 + (uint32_t)(c - 'A' + 10);
        else break;
    }
    return n ? v : def;
}

void settings_set(const char *key, const char *value)
{
    int i = find(key);
    if (i < 0) {
        if (nlines >= MAX_LINES)
            return;
        i = nlines++;
    }
    ksnprintf(lines[i], LINE_LEN, "%s = %s", key, value);
}

void settings_only(const char *const *starts, int n)
{
    int to = 0;
    for (int i = 0; i < nlines; i++) {
        const char *s = skip_ws(lines[i]);
        bool stays = false;
        for (int k = 0; k < n; k++)
            stays |= !memcmp(s, starts[k], strlen(starts[k]));
        if (stays && to != i)
            memcpy(lines[to], lines[i], LINE_LEN);
        to += stays;
    }
    nlines = to;
}

static bool held;
void settings_hold(void) { held = true; }

int settings_save(void)
{
    if (held)
        return 0;
    char *buf = kmalloc(MAX_LINES * LINE_LEN);
    if (!buf)
        return E_NOMEM;
    uint32_t n = 0;
    for (int i = 0; i < nlines; i++)
        n += (uint32_t)ksnprintf(buf + n, MAX_LINES * LINE_LEN - n, "%s\n", lines[i]);
    struct vfs_dirent d;
    if (vfs_stat("/boot/ninefold", &d) == E_NOENT)
        vfs_mkdir("/boot/ninefold");
    int r = vfs_write_file(SETTINGS_PATH, buf, n);
    kfree(buf);
    kprintf("settings: save to %s: %s\n", SETTINGS_PATH, r ? vfs_strerror(r) : "ok");
    return r;
}
