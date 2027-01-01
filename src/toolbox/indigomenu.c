/*
 * The Indigo menu (original code; docs/DESKTOP.md): the one under the
 * logo at the left of the menu bar.
 *
 * It is the same in the Finder and in every native program: what the
 * program put there (its About), and under that, added here, three
 * menus of the system's - Settings; Desk Accessories, the programs in the
 * card's ninefold/Indigo Menu Items folder; Recent Items - and the few
 * things that are for the whole computer. A choice among these never
 * reaches the program: it asks the Finder (only the Finder starts
 * programs), so it opens beside whatever is in front. 68k programs list
 * the folder through AppendResMenu(m, 'DRVR') (mac68k/deskmgr.inc), and
 * their OpenDeskAcc of a program there comes here too.
 *
 * Until 1.9 it was one long list, and the folder had another name:
 * ami_setup moves what is in that one.
 */
#include "toolbox/indigomenu.h"
#include "toolbox/menus.h"
#include "toolbox/memory.h"
#include "toolbox/process.h"
#include "vfs.h"
#include "kprintf.h"
#include "heap.h"

#define AMI_FOLDER "/boot/ninefold/Indigo Menu Items"
#define AMI_WAS    "/boot/ninefold/Apple Menu Items"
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
    if (e->dir || e->hidden || e->name[0] == '.' || l->n == AMI_MAX || !strcmp(e->name, "Recent Items"))   /* (a menu of its own) */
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


/* ---- the menus beside its items ---- */
enum { SIDE_SETTINGS = 241, SIDE_ITEMS, SIDE_RECENT };
static const struct { const char *name; int panel; } settings[] = {
    { "Appearance", kPanelAppearance }, { "Desktop", kPanelDesktop }, { "Screen Saver", kPanelSaver }, { "-", 0 },
    { "Bluetooth", kPanelBluetooth }, { "Controllers", kPanelControllers }, { "Keyboard", kPanelKeyboard }, { "Sound", kPanelSound }, { "-", 0 },
    { "Network", kPanelNetwork }, { "Sharing", kPanelSharing }, { "Wi-Fi", kPanelWiFi }, { "-", 0 },
    { "Date & Time", kPanelDateTime }, { "Login", kPanelLogin },
};
static MenuHandle side[3];
enum { RECENT = 12 };
static char recent[RECENT][256];
static int nrecent;

/* An item added whole: a name may hold ; ( / and the others. */
static int16_t add(MenuHandle m, const char *name, int opens)
{
    static const uint8_t x[] = { 1, 'x' };
    AppendMenu(m, x);
    int16_t k = CountMenuItems(m);
    uint8_t t[256];
    size_t n = MIN(strlen(name), 60);           /* (no wider than half the screen) */
    t[0] = (uint8_t)n;
    memcpy(t + 1, name, n);
    if (n < strlen(name))
        t[n] = 0xc9;
    SetMenuItemText(m, k, t);
    if (opens) {
        SetItemCmd(m, k, hMenuCmd);
        SetItemMark(m, k, (int16_t)opens);
    }
    return k;
}

static const char *base_of(const char *path)
{
    const char *b = path;
    for (; *path; path++)
        if (*path == '/')
            b = path + 1;
    return b;
}

static void read_recent(void)                   /* newest first (src/ui/files.c) */
{
    void *buf;
    uint32_t len;
    nrecent = 0;
    if (vfs_read_file("/boot/ninefold/Recent Items/.order", &buf, &len, 16384))
        return;
    const char *c = buf, *end = c + len;
    while (c < end && *c && nrecent < RECENT) {
        size_t k = 0;
        while (c + k < end && c[k] && c[k] != '\n')
            k++;
        if (k && k < sizeof recent[0]) {
            struct vfs_dirent st;
            memcpy(recent[nrecent], c, k);
            recent[nrecent][k] = 0;
            if (!vfs_stat(recent[nrecent], &st))        /* (gone since, or its disk is) */
                nrecent++;
        }
        c += k + 1;
    }
    kfree(buf);
}

static MenuHandle submenu(int16_t id, bool fresh)
{
    if (id < SIDE_SETTINGS || id > SIDE_RECENT)
        return 0;
    int s = id - SIDE_SETTINGS;
    if (side[s] && !fresh)
        return side[s];
    THz z = GetZone();
    SetZone(SystemZone());                      /* every program's */
    if (side[s])
        DisposeMenu(side[s]);
    MenuHandle m = side[s] = NewMenu(id, (const uint8_t *)"\001x");
    if (m && id == SIDE_SETTINGS) {
        for (unsigned i = 0; i < ARRAY_SIZE(settings); i++)
            add(m, settings[i].name, 0);
    } else if (m && id == SIDE_ITEMS) {
        struct list *l = scan();
        for (int i = 0; i < l->n; i++)
            add(m, l->names[i], 0);
        if (!l->n)
            DisableItem(m, add(m, "None", 0));
    } else if (m) {
        read_recent();
        for (int i = 0; i < nrecent; i++)
            add(m, base_of(recent[i]), 0);
        if (nrecent)
            add(m, "-", 0), add(m, "Clear This List", 0);
        else
            DisableItem(m, add(m, "Nothing yet", 0));
    }
    SetZone(z);
    return m;
}

/* ---- the menu itself ---- */
enum { K_FIND, K_LINE, K_SETTINGS, K_ITEMS, K_RECENT, K_LINE2, K_LAUNCHER, K_CHOOSER, K_UPDATE, K_LINE3, K_FORCE, K_COUNT };
static const struct { const char *name; int opens, panel; } ours[K_COUNT] = {
    [K_FIND] = { "Find Anything\xc9", 0, kPanelAnything },
    [K_LINE] = { "-", 0, 0 },
    [K_SETTINGS] = { "Settings", SIDE_SETTINGS, 0 }, [K_ITEMS] = { "Desk Accessories", SIDE_ITEMS, 0 }, [K_RECENT] = { "Recent Items", SIDE_RECENT, 0 },
    [K_LINE2] = { "-", 0, 0 },
    [K_LAUNCHER] = { "Launcher", 0, kPanelLauncher }, [K_CHOOSER] = { "Chooser", 0, kPanelChooser }, [K_UPDATE] = { "Software Update", 0, kPanelUpdate },
    [K_LINE3] = { "-", 0, 0 },
    [K_FORCE] = { "Force Quit\xc9", 0, kPanelForceQuit },
};

/* The menus extended so far, and where our items start */
static struct { MenuHandle m; int16_t first; } ext[24];

static int16_t first_of(MenuHandle m)
{
    for (unsigned i = 0; i < ARRAY_SIZE(ext); i++)
        if (ext[i].m == m)
            return ext[i].first;
    return 0;
}

/* The memory from lo to hi goes, with the menus in it. Another program's
 * may be at the same place next. */
void ami_forget(uint32_t lo, uint32_t hi)
{
    for (unsigned i = 0; i < ARRAY_SIZE(ext); i++)
        if (ext[i].m >= lo && ext[i].m < hi)
            ext[i].m = 0, ext[i].first = 0;
}

static bool is_ours(MenuHandle m, int first, int k)     /* item first + k is still what we put there */
{
    uint8_t t[256];
    GetMenuItemText(m, (int16_t)(first + k), t);
    size_t n = strlen(ours[k].name);
    return t[0] == n && !memcmp(t + 1, ours[k].name, n);
}

void ami_extend(MenuHandle m)
{
    if (!m)
        return;
    int16_t f = first_of(m);
    if (f && CountMenuItems(m) >= f + K_COUNT - 1 && is_ours(m, f, K_FORCE))
        return;                                 /* done already */
    f = (int16_t)(CountMenuItems(m) + 1);
    for (int k = 0; k < K_COUNT; k++)
        add(m, ours[k].name, ours[k].opens);
    SetItemCmd(m, CountMenuItems(m), kForceQuitCmd);
    SetItemCmd(m, f, kFindAnythingCmd);
    unsigned slot = 0;
    for (unsigned i = 0; i < ARRAY_SIZE(ext); i++)
        if (ext[i].m == m || !ext[i].m) {
            slot = i;
            break;
        }
    ext[slot].m = m;
    ext[slot].first = f;
}

static void ask_panel(int panel)
{
    char t[8];
    ksnprintf(t, sizeof t, AMI_PANEL "%d", panel);
    proc_request_open(t);
}

bool ami_choose(int32_t result)
{
    int16_t id = (int16_t)(result >> 16), item = (int16_t)result;
    if (!id || !item)
        return false;
    if (id >= SIDE_SETTINGS && id <= SIDE_RECENT && side[id - SIDE_SETTINGS] && !GetMenuHandle(id)) {
        MenuHandle m = side[id - SIDE_SETTINGS];
        HiliteMenu(0);
        if (id == SIDE_SETTINGS && item <= (int)ARRAY_SIZE(settings)) {
            ask_panel(settings[item - 1].panel);
        } else if (id == SIDE_RECENT) {
            if (item <= nrecent)
                proc_request_open(recent[item - 1]);
            else
                ask_panel(kPanelForgetRecent);
        } else if (id == SIDE_ITEMS) {
            char name[VFS_MAX_NAME], path[VFS_MAX_NAME + 40];
            uint8_t t[256];
            GetMenuItemText(m, item, t);
            memcpy(name, t + 1, t[0]);
            name[t[0]] = 0;
            if (ami_path(name, path, sizeof path))
                proc_request_open(path);
        }
        return true;
    }
    MenuHandle m = GetMenuHandle(id);
    int k = m && first_of(m) ? item - first_of(m) : -1;
    if (k < 0 || k >= K_COUNT || !ours[k].panel || !is_ours(m, first_of(m), k))
        return false;                           /* the program's own */
    HiliteMenu(0);
    ask_panel(ours[k].panel);
    return true;
}

/* ---- at the start ---- */
struct move { char name[AMI_MAX][VFS_MAX_NAME]; int n; };
static int to_move(void *ctx, const struct vfs_dirent *e)
{
    struct move *v = ctx;
    if (v->n < AMI_MAX && strcmp(e->name, ".") && strcmp(e->name, "..") && !(e->name[0] == '.' && e->name[1] == '_'))
        ksnprintf(v->name[v->n++], VFS_MAX_NAME, "%s", e->name);
    return 0;
}

/* The folder had another name until 1.9, and updates still bring their
 * items there, for the Ninefolds before that: they move over, the newer in
 * the older's place. */
void ami_setup(void)
{
    mm_hooks.submenu = submenu;
    struct vfs_dirent st;
    if (vfs_stat(AMI_WAS, &st))
        return;
    if (vfs_stat(AMI_FOLDER, &st) == E_NOENT) {
        vfs_rename(AMI_WAS, AMI_FOLDER);
        return;
    }
    struct move *v = kmalloc(sizeof *v);
    if (!v)
        return;
    v->n = 0;
    vfs_list(AMI_WAS, to_move, v);
    int moved = 0;
    for (int i = 0; i < v->n; i++) {
        char from[VFS_MAX_NAME + 40], to[VFS_MAX_NAME + 40];
        ksnprintf(from, sizeof from, "%s/%s", AMI_WAS, v->name[i]);
        ksnprintf(to, sizeof to, "%s/%s", AMI_FOLDER, v->name[i]);
        if (!vfs_stat(to, &st))
            vfs_delete(to);
        moved += !vfs_rename(from, to);
    }
    if (moved == v->n && v->n < AMI_MAX)        /* nothing is left in it */
        vfs_delete(AMI_WAS);
    kfree(v);
}
