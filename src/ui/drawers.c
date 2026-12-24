/* Drawers: see drawers.h. Original code. */
#include "ui/drawers.h"
#include "ui/wm.h"
#include "ui/uidraw.h"
#include "ui/ctlstrip.h"
#include "toolbox/icons.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "toolbox/theme.h"
#include "vfs.h"

#define FILE_PATH "/boot/ninefold/drawers.txt"
#define CELL_W 88
#define CELL_H 64
#define HEAD_H 22
#define LEFT MAX(ctlstrip_room(), 8)    /* right of the Control Strip */

static struct drawer {
    char path[256];
    char name[64];
    int x;                              /* where its tab was put: the middle */
    rect_t tab;                         /* where it is */
    bool here;                          /* the folder is there */
} dr[DRAWERS_MAX];
static int ndr;

struct item {
    char name[VFS_MAX_NAME], shown[VFS_MAX_NAME];
    bool dir, has_ic;
    struct icon32 ic;
};
static struct item *items;
static int nitems, more, showing = -1, picked = -1, cols, rows;

static const char *leaf(const char *p)
{
    const char *n = p;
    for (; *p; p++)
        if (*p == '/' && p[1])
            n = p + 1;
    return n;
}

/* Tabs where they were put, moved along where they would overlap. */
static void arrange(void)
{
    int order[DRAWERS_MAX], n = 0;
    for (int i = 0; i < ndr; i++) {
        dr[i].tab = R(0, 0, 0, 0);
        if (!dr[i].here)
            continue;
        int j = n++;
        for (; j > 0 && dr[order[j - 1]].x > dr[i].x; j--)
            order[j] = order[j - 1];
        order[j] = i;
    }
    int room = screen.w - LEFT - 8, most = n ? MIN(150, room / n - 4) : 150, x = LEFT;
    for (int k = 0; k < n; k++) {
        struct drawer *d = &dr[order[k]];
        int w = MIN(gfx_text_width(d->name) + 34, most);
        d->tab = R(MAX(x, d->x - w / 2), screen.h - DRAWER_TAB_H, w, DRAWER_TAB_H);
        x = d->tab.x + w + 4;
    }
    int right = screen.w - 8;
    for (int k = n - 1; k >= 0; k--) {
        rect_t *t = &dr[order[k]].tab;
        t->x = MIN(t->x, right - t->w);
        right = t->x - 4;
    }
}

static void save(void)
{
    char *b = kmalloc(DRAWERS_MAX * 270);
    if (!b)
        return;
    int n = 0;
    for (int i = 0; i < ndr; i++)
        n += ksnprintf(b + n, (size_t)(DRAWERS_MAX * 270 - n), "%d %s\n", dr[i].x, dr[i].path);
    int r = vfs_write_file(FILE_PATH, b, (uint32_t)n);
    if (r)
        kprintf("drawers: can't save: %s\n", vfs_strerror(r));
    kfree(b);
}

static void set_path(struct drawer *d, const char *path)
{
    ksnprintf(d->path, sizeof d->path, "%s", path);
    ksnprintf(d->name, sizeof d->name, "%s", leaf(d->path));
}

static bool look(struct drawer *d)
{
    struct vfs_dirent st;
    return !vfs_stat(d->path, &st) && st.dir;
}

void drawers_load(void)
{
    void *buf;
    uint32_t len;
    ndr = 0;
    if (vfs_read_file(FILE_PATH, &buf, &len, 8192))
        return;
    const char *s = buf;
    for (uint32_t i = 0; i < len && ndr < DRAWERS_MAX;) {
        int x = 0;
        while (i < len && s[i] >= '0' && s[i] <= '9' && x < 100000)
            x = x * 10 + s[i++] - '0';
        char p[256];
        int n = 0;
        if (i < len && s[i] == ' ')
            i++;
        for (; i < len && s[i] != '\n'; i++)
            if (n < 255 && s[i] != '\r')
                p[n++] = s[i];
        p[n] = 0;
        i++;
        if (p[0] != '/')
            continue;
        dr[ndr].x = MIN(x, screen.w);
        set_path(&dr[ndr], p);
        dr[ndr].here = look(&dr[ndr]);
        ndr++;
    }
    kfree(buf);
    arrange();
}

const char *drawers_add(const char *path, int x)
{
    struct vfs_dirent st;
    if (strlen(path) >= sizeof dr[0].path)
        return "it is too deep in other folders.";
    if (vfs_stat(path, &st) || !st.dir)
        return "only folders can.";
    int i = 0;
    while (i < ndr && strcmp(dr[i].path, path))
        i++;
    if (i == ndr) {
        if (ndr == DRAWERS_MAX)                 /* the place of one whose folder has gone */
            for (i = 0; i < ndr && dr[i].here; i++) { }
        if (i == DRAWERS_MAX)
            return "there are eight already.";
        if (i == ndr)
            ndr++;
        set_path(&dr[i], path);
    }
    dr[i].x = x;
    dr[i].here = true;
    arrange();
    save();
    kprintf("drawers: %s at %d\n", path, x);
    return NULL;
}

void drawers_remove(int i)
{
    if (i < 0 || i >= ndr)
        return;
    for (; i + 1 < ndr; i++)
        dr[i] = dr[i + 1];
    ndr--;
    arrange();
    save();
}

void drawers_moved(const char *from, const char *to)
{
    size_t n = strlen(from);
    bool any = false;
    for (const char *c = to; *c; c++)
        if (!memcmp(c, "/.Bin/", MIN(strlen(c), 6)) && strlen(c) >= 6)
            return;                             /* not into the Bin: the tab goes until it is back */
    for (int i = 0; i < ndr; i++)
        if (strlen(dr[i].path) >= n && !memcmp(dr[i].path, from, n) && (!dr[i].path[n] || dr[i].path[n] == '/')) {
            char p[600];
            if (ksnprintf(p, sizeof p, "%s%s", to, dr[i].path + n) >= (int)sizeof dr[i].path)
                continue;
            set_path(&dr[i], p);
            any = true;
        }
    if (any) {
        arrange();
        save();
    }
}

bool drawers_rescan(void)
{
    static char shown[DRAWERS_MAX][64];
    static rect_t at[DRAWERS_MAX];
    bool change = false;
    for (int i = 0; i < ndr; i++)
        dr[i].here = look(&dr[i]);
    arrange();
    for (int i = 0; i < DRAWERS_MAX; i++) {
        rect_t t = drawers_tab(i);
        const char *nm = i < ndr ? dr[i].name : "";
        if (t.x != at[i].x || t.w != at[i].w || strcmp(nm, shown[i]))
            change = true;
        at[i] = t;
        ksnprintf(shown[i], sizeof shown[i], "%s", nm);
    }
    return change;
}

rect_t drawers_tab(int i) { return i >= 0 && i < ndr && dr[i].here ? dr[i].tab : R(0, 0, 0, 0); }

int drawers_hit(int x, int y)
{
    for (int i = 0; i < ndr; i++)
        if (dr[i].here && rect_contains(dr[i].tab, x, y))
            return i;
    return -1;
}

bool drawers_edge(int x, int y)
{
    return y >= screen.h - 14 && !(ctlstrip_shown() && rect_contains(ctlstrip_rect(), x, y));
}

const char *drawers_path(int i) { return i >= 0 && i < ndr ? dr[i].path : ""; }

/* A name that fits: "Documents with..." */
static void fit(char *out, int cap, const char *s, int w)
{
    ksnprintf(out, (size_t)cap, "%s", s);
    for (size_t n = strlen(out); n > 4 && gfx_text_width(out) > w; n--)
        memcpy(out + n - 4, "...", 4);
}

void drawers_draw(void)
{
    for (int i = 0; i < ndr; i++) {
        if (!dr[i].here)
            continue;
        rect_t t = dr[i].tab;
        if (ROUNDED) {                          /* a paler, rounder one, a soft shadow round it */
            rect_t o = R(t.x, t.y, t.w, t.h + 12);
            desk_box(R(o.x - 2, o.y - 1, o.w + 4, o.h), 10, theme_flatshade(0x000000), 36);
            desk_box(R(o.x - 1, o.y, o.w + 2, o.h), 9, theme_flatshade(0x000000), 36);
            desk_box(o, 8, theme_flatshade(DRESS ? DRESS->line : GEL_LINE), 256);
            desk_box(R(o.x + 1, o.y + 1, o.w - 2, o.h - 1), 7, (struct shade){ 0xffffff, theme_mix(C_PLAT, 0x000000, 26) }, 256);
        }
        for (int y = 0; y < t.h && !ROUNDED; y++) {         /* rounded shoulders */
            int in = y == 0 ? 4 : y == 1 ? 2 : y < 4 ? 1 : 0;
            gfx_hline(t.x + in, t.y + y, t.w - 2 * in, y == 0 ? C_BLACK : C_PLAT);
            gfx_hline(t.x + in, t.y + y, y == 1 ? 2 : 1, C_BLACK);
            gfx_hline(t.x + t.w - in - (y == 1 ? 2 : 1), t.y + y, y == 1 ? 2 : 1, C_BLACK);
            if (y > 1)
                gfx_pixel(t.x + in + 1, t.y + y, C_WHITE), gfx_pixel(t.x + t.w - in - 2, t.y + y, C_PLAT_DK);
        }
        if (!ROUNDED)
            gfx_hline(t.x + 4, t.y + 1, t.w - 8, C_WHITE);
        for (int k = 0; k < 4; k++)             /* a small folder */
            gfx_hline(t.x + 9 + (k == 0), t.y + 5 + k, k == 0 ? 3 : k == 1 ? 5 : 11, k ? 0xa8a8f0 : C_BLACK);
        gfx_fill(R(t.x + 9, t.y + 7, 11, 7), 0xa8a8f0);
        gfx_frame(R(t.x + 8, t.y + 6, 13, 9), 0x404080);
        char nm[64];
        fit(nm, sizeof nm, dr[i].name, t.w - 32);
        gfx_text(t.x + 25, t.y + 3, nm, C_BLACK);
    }
}

/* ---- the open drawer ---- */
static int collect(void *ctx, const struct vfs_dirent *d)
{
    (void)ctx;
    if (d->name[0] == '.' || d->hidden)
        return 0;
    int max = (screen.w - 40) / CELL_W * ((screen.h - MENU_H - HEAD_H - 60) / CELL_H);
    if (nitems >= max) {
        more++;
        return 0;
    }
    struct item *it = &items[nitems++];
    ksnprintf(it->name, sizeof it->name, "%s", d->name);
    ksnprintf(it->shown, sizeof it->shown, "%s", files_shown_name(d));
    it->dir = d->dir;
    char p[600];
    ksnprintf(p, sizeof p, "%s/%s", dr[showing].path, d->name);
    it->has_ic = files_icon_for(p, d, &it->ic);
    return 0;
}

static int cmp(const char *a, const char *b)
{
    for (;; a++, b++) {
        int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y || !x)
            return x - y;
    }
}

bool drawer_open(int i)
{
    drawer_closed();
    if (i < 0 || i >= ndr)
        return false;
    int max = (screen.w - 40) / CELL_W * ((screen.h - MENU_H - HEAD_H - 60) / CELL_H);
    items = kmalloc(sizeof *items * (size_t)max);
    if (!items)
        return false;
    showing = i;
    if (vfs_list(dr[i].path, collect, NULL)) {
        drawer_closed();
        return false;
    }
    int *at = kmalloc(sizeof *at * (size_t)(nitems + 1));   /* by name */
    struct item *t = kmalloc(sizeof *t * (size_t)(nitems + 1));
    if (at && t) {
        for (int k = 0; k < nitems; k++) {
            int j = k;
            for (; j > 0 && cmp(items[at[j - 1]].shown, items[k].shown) > 0; j--)
                at[j] = at[j - 1];
            at[j] = k;
        }
        for (int k = 0; k < nitems; k++)
            t[k] = items[at[k]];
        kfree(items);
        items = t;
    } else {
        kfree(t);
    }
    kfree(at);
    cols = 5;
    int most = (screen.w - 40) / CELL_W;
    while (cols < most && (nitems + cols - 1) / cols > 3)
        cols++;
    rows = MAX(1, (nitems + cols - 1) / cols);
    return true;
}

void drawer_closed(void)
{
    kfree(items);
    items = NULL;
    nitems = more = 0;
    showing = picked = -1;
}

int drawer_showing(void) { return showing; }

rect_t drawer_rect(void)
{
    rect_t t = drawers_tab(showing);
    int w = cols * CELL_W + 16, h = HEAD_H + rows * CELL_H + 12 + (more ? 18 : 0);
    return R(MAX(6, MIN(t.x + t.w / 2 - w / 2, screen.w - w - 6)), screen.h - h, w, h);
}

rect_t drawer_item_rect(rect_t c, int k)
{
    return R(c.x + 8 + k % cols * CELL_W, c.y + HEAD_H + 8 + k / cols * CELL_H, CELL_W, CELL_H);
}

void drawer_draw(rect_t c)
{
    ui_fill(c, C_WHITE);
    rect_t head = R(c.x, c.y, c.w, HEAD_H - 1);
    ui_fill(head, C_PLAT);
    ui_bevel(head, C_WHITE, C_PLAT_DK);
    ui_hline(c.x, c.y + HEAD_H - 1, c.w, C_BLACK);
    if (showing < 0)
        return;
    int tw = ui_text_width(dr[showing].name), mid = c.x + c.w / 2;
    ui_text(mid - tw / 2, c.y + 4, dr[showing].name, C_BLACK);
    for (int s = -1; s <= 1; s += 2)            /* arrows: it goes down again */
        for (int k = 0; k < 4; k++)
            ui_hline(mid + s * (tw / 2 + 14) - 3 + k, c.y + 9 + k, 7 - 2 * k, C_SHADOW);
    if (!nitems)
        ui_text(c.x + 16, c.y + HEAD_H + 20, "Nothing here yet: drop things on the tab.", C_DISABLED);
    for (int k = 0; k < nitems; k++) {
        rect_t r = drawer_item_rect(c, k);
        int cx = r.x + r.w / 2;
        if (items[k].has_ic) {
            static struct icon32 ic;
            ic = items[k].ic;
            if (k == picked)
                icon_darken(&ic);
            ui_blit_keyed(cx - ICON_SIZE / 2, r.y, ICON_SIZE, ICON_SIZE, ic.px, ICON_SIZE);
        }
        char nm[64];
        fit(nm, sizeof nm, items[k].shown, CELL_W - 6);
        int w = ui_text_width(nm);
        if (k == picked)
            ui_chosen(R(cx - w / 2 - 2, r.y + 36, w + 4, ui_font_height() + 2));
        ui_text(cx - w / 2, r.y + 37, nm, k == picked ? C_WHITE : C_BLACK);
    }
    if (more) {
        char b[60];
        ksnprintf(b, sizeof b, "and %d more: drag the tab up to see them all.", more);
        ui_text(c.x + 16, c.y + c.h - 18, b, C_SHADOW);
    }
}

bool drawer_on_tab(rect_t c, int x, int y) { return rect_contains(R(c.x, c.y, c.w, HEAD_H), x, y); }

int drawer_item_at(rect_t c, int x, int y)
{
    for (int k = 0; k < nitems; k++) {
        rect_t r = drawer_item_rect(c, k);
        if (rect_contains(R(r.x + 10, r.y, r.w - 20, 52), x, y))
            return k;
    }
    return -1;
}

bool drawer_item_path(int k, char *out, int cap)
{
    if (k < 0 || k >= nitems || showing < 0)
        return false;
    return ksnprintf(out, (size_t)cap, "%s/%s", dr[showing].path, items[k].name) < cap;
}

bool drawer_item_folder(int k) { return k >= 0 && k < nitems && items[k].dir; }

void drawer_select(int k) { picked = k; }
