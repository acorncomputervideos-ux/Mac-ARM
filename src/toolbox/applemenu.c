/*
 * The Apple menu's items (original code; docs/DESKTOP.md).
 *
 * The programs in the card's ninefold/Apple Menu Items folder - Note Pad,
 * Calculator, Stickies and the other small ones - are listed at the end
 * of the Finder's Apple menu and of every native program's, after a
 * line. Choosing one asks the Finder to open it (only the Finder starts
 * programs), so it opens beside whatever is in front. 68k programs list
 * the folder through AppendResMenu(m, 'DRVR') (mac68k/deskmgr.inc), and
 * their OpenDeskAcc of a program there comes here too.
 */
#include "toolbox/applemenu.h"
#include "toolbox/menus.h"
#include "toolbox/memory.h"
#include "toolbox/process.h"
#include "vfs.h"
#include "kprintf.h"

#define AMI_FOLDER "/boot/ninefold/Apple Menu Items"
#define AMI_MAX 24

struct list { char names[AMI_MAX][VFS_MAX_NAME]; int n; };

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int name_cmp(const char *a, const char *b)
{
    for (; *a && lower((uint8_t)*a) == lower((uint8_t)*b); a++, b++)
        ;
    return lower((uint8_t)*a) - lower((uint8_t)*b);
}

static int entry(void *ctx, const struct vfs_dirent *e)
{
    struct list *l = ctx;
    if (e->dir || e->hidden || e->name[0] == '.' || l->n == AMI_MAX)
        return 0;
    /* programs, and aliases (of anything: the Finder opens what they lead to; src/ui/files.c) */
    if (e->type != FOUR_CC('A', 'P', 'P', 'L') && e->type != FOUR_CC('N', 'f', 'A', 'l'))
        return 0;
    int j = l->n++;                         /* in order of name, as the Finder lists them */
    while (j > 0 && name_cmp(l->names[j - 1], e->name) > 0) {
        memcpy(l->names[j], l->names[j - 1], VFS_MAX_NAME);
        j--;
    }
    ksnprintf(l->names[j], VFS_MAX_NAME, "%s", e->name);
    return 0;
}

static struct list *scan(void)
{
    static struct list l;
    l.n = 0;
    vfs_list(AMI_FOLDER, entry, &l);
    return &l;
}

int ami_count(void) { return scan()->n; }

bool ami_path(const char *name, char *path, int cap)
{
    struct list *l = scan();
    for (int i = 0; i < l->n; i++)
        if (!name_cmp(l->names[i], name)) {
            ksnprintf(path, (size_t)cap, "%s/%s", AMI_FOLDER, l->names[i]);
            return true;
        }
    return false;
}

/* The menus extended so far, and where their items start */
static struct { MenuHandle m; int16_t first; } ext[24];

static int16_t first_of(MenuHandle m)
{
    for (unsigned i = 0; i < sizeof ext / sizeof ext[0]; i++)
        if (ext[i].m == m)
            return ext[i].first;
    return 0;
}

/* The memory from lo to hi goes, with the menus in it. Another program's
 * may be at the same place next. */
void ami_forget(uint32_t lo, uint32_t hi)
{
    for (unsigned i = 0; i < sizeof ext / sizeof ext[0]; i++)
        if (ext[i].m >= lo && ext[i].m < hi)
            ext[i].m = 0, ext[i].first = 0;
}

static void text_of(MenuHandle m, int16_t item, char *out, int cap)
{
    uint8_t t[256];
    GetMenuItemText(m, item, t);
    int n = t[0] < cap - 1 ? t[0] : cap - 1;
    memcpy(out, t + 1, (size_t)n);
    out[n] = 0;
}

void ami_extend(MenuHandle m)
{
    if (!m)
        return;
    struct list *l = scan();
    int16_t f = first_of(m);
    if (f) {                                /* done already, if its last item is still ours */
        int k = CountMenuItems(m);
        char last[VFS_MAX_NAME];
        if (l->n && k >= f) {
            text_of(m, (int16_t)k, last, sizeof last);
            if (!strcmp(last, l->names[l->n - 1]))
                return;
        }
    }
    if (!l->n)
        return;
    int16_t at = (int16_t)(CountMenuItems(m) + 2);
    static const uint8_t line[] = { 2, '(', '-' };
    AppendMenu(m, line);
    for (int i = 0; i < l->n; i++) {        /* added whole: names may hold ; ( / and the others */
        int16_t k = (int16_t)(CountMenuItems(m) + 1);
        static const uint8_t x[] = { 1, 'x' };
        AppendMenu(m, x);
        uint8_t t[256];
        size_t n = strlen(l->names[i]);
        t[0] = (uint8_t)n;
        memcpy(t + 1, l->names[i], n);
        SetMenuItemText(m, k, t);
    }
    unsigned slot = 0;
    for (unsigned i = 0; i < sizeof ext / sizeof ext[0]; i++)
        if (ext[i].m == m || !ext[i].m) {
            slot = i;
            break;
        }
    ext[slot].m = m;
    ext[slot].first = at;
}

bool ami_choose(int32_t result)
{
    int16_t id = (int16_t)(result >> 16), item = (int16_t)result;
    if (!id || !item)
        return false;
    MenuHandle m = GetMenuHandle(id);
    int16_t f = first_of(m);
    if (!f || item < f)
        return false;
    char name[VFS_MAX_NAME], path[VFS_MAX_NAME + 40];
    text_of(m, item, name, sizeof name);
    if (!ami_path(name, path, sizeof path))
        return false;                       /* not one of ours: the program's own */
    HiliteMenu(0);
    proc_request_open(path);
    return true;
}
