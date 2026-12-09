/*
 * The Finder's windows (a first version) and simple text and picture
 * viewers, on top of the VFS.
 *
 * A window shows a folder as icons or as a list (View menu). As in the
 * Finder, a click selects an item and a double-click (or File > Open)
 * opens it: a folder opens in place, a text file in the text viewer, a
 * BMP in the picture viewer, a disk image is mounted. "/" lists the
 * mounted volumes; the first item goes up ("Enclosing Folder").
 *
 * Icons sit where they were put: a position the user gave (iconpos.h),
 * else the one in the file's Finder info, else the next free place on
 * the grid. Dragging an icon moves it in the window, or onto a folder
 * (or "Enclosing Folder") moves the file there; View > Clean Up puts the
 * icons on the grid.
 *
 * Icons come, as in the Finder, from (in order) the file's own custom icon
 * (kHasCustomIcon, family -16455 in its resource fork), the application's
 * bundle ('BNDL', 'FREF') for applications, the bundle of the document's
 * creator application wherever the desktop database found it, and
 * otherwise the built-in generic icons. See src/toolbox/icons.h and
 * src/toolbox/desktopdb.h.
 */
#include "ui/wm.h"
#include "ui/uidraw.h"
#include "gfx/bmp.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "vfs.h"
#include "timer.h"
#include "toolbox/process.h"
#include "toolbox/resource.h"
#include "toolbox/icons.h"
#include "toolbox/desktopdb.h"
#include "toolbox/eventmgr.h"
#include "toolbox/quickdraw.h"
#include "toolbox/windows.h"
#include "toolbox/controls.h"
#include "toolbox/dialogs.h"
#include "toolbox/textedit.h"
#include "toolbox/memory.h"
#include "macroman.h"
#include "ui/iconpos.h"

#define MAX_ENTS 256
#define ROW_H 18
#define CELL_W 96
#define CELL_H 70

/* An item: a file or folder, or at "/" a volume (vol >= 0). */
struct ent {
    struct vfs_dirent d;
    int vol;
    int16_t icon;                   /* generic icon family */
    struct icon32 *own;             /* or its own icon (custom or from a bundle) */
    int16_t px, py;                 /* icon view: the icon's top-left, in the folder's coordinates */
    uint8_t placed;                 /* PLACE_AUTO, PLACE_DISK or PLACE_USER */
};
enum { PLACE_AUTO, PLACE_DISK, PLACE_USER };

static struct ent *ents;
static int nents, top;
static bool truncated;
static char cwd[512];
static char msg[100];
static color_t msg_col;
static int list_err;
#define UP_ITEM (-1)
#define SEL_NOTHING (-2)

static enum files_view view = FILES_ICONS;
static int sel = SEL_NOTHING;                /* the selected item: an index, UP_ITEM or SEL_NOTHING */
static int last_hit = SEL_NOTHING;
static uint32_t last_when;
static int cols = 1;                         /* icon view: columns at the last layout */
static int placed_cols = -1;                 /* the columns the automatic places were found for */
static int16_t up_px, up_py;                 /* "Enclosing Folder": the grid's first place */
#define STEP 10                              /* icon view: pixels per scroll step */
#define CELL_X ((CELL_W - ICON_SIZE) / 2)    /* the icon within its cell */

/* ---- helpers ------------------------------------------------------------- */
static char lc(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static int icmp(const char *a, const char *b)
{
    while (*a && lc(*a) == lc(*b))
        a++, b++;
    return (unsigned char)lc(*a) - (unsigned char)lc(*b);
}

static bool has_ext(const char *name, const char *ext)
{
    const char *dot = NULL;
    for (const char *s = name; *s; s++)
        if (*s == '.')
            dot = s;
    return dot && !icmp(dot + 1, ext);
}

enum kind { K_VOLUME, K_FOLDER, K_TEXT, K_PICTURE, K_KERNEL, K_IMAGE, K_APP, K_OTHER };

#define FOURCC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (d))

static enum kind kind_of(const struct ent *e)
{
    const struct vfs_dirent *d = &e->d;
    if (e->vol >= 0)
        return K_VOLUME;
    if (d->dir)
        return K_FOLDER;
    /* Mac files say what they are (Finder type); others by extension */
    if (d->type == FOURCC('T', 'E', 'X', 'T') || d->type == FOURCC('t', 't', 'r', 'o'))
        return K_TEXT;
    if (d->type == FOURCC('A', 'P', 'P', 'L'))
        return K_APP;
    if (d->type == FOURCC('d', 'I', 'm', 'g') || d->type == FOURCC('r', 'o', 'h', 'd'))
        return K_IMAGE;
    static const char *const text[] = { "txt", "md", "cfg", "ini", "log", "text", "dts", "c", "h", "py" };
    for (unsigned i = 0; i < ARRAY_SIZE(text); i++)
        if (has_ext(d->name, text[i]))
            return K_TEXT;
    if (has_ext(d->name, "bmp"))
        return K_PICTURE;
    if (has_ext(d->name, "elf") || (has_ext(d->name, "img") && !memcmp(d->name, "kernel", 6)))
        return K_KERNEL;
    static const char *const image[] = { "img", "dsk", "image", "hfs", "toast", "iso", "dmg", "dc42", "diskcopy42" };
    for (unsigned i = 0; i < ARRAY_SIZE(image); i++)
        if (has_ext(d->name, image[i]))
            return K_IMAGE;
    return K_OTHER;
}

static const char *const kind_names[] = { "Volume", "Folder", "Text document", "BMP picture", "Kernel image",
                                          "Disk image", "Application", "Document" };

static bool at_top(void) { return !cwd[1]; }      /* "/": the list of volumes */

static bool in_folder(void)                         /* below a volume's root */
{
    for (const char *s = cwd + 1; *s; s++)
        if (*s == '/')
            return true;
    return false;
}

const char *files_title(void)
{
    const char *t = cwd;
    for (const char *s = cwd; *s; s++)
        if (*s == '/' && s[1])
            t = s + 1;
    if (!strcmp(t, ".Bin"))
        return "Bin";
    return *t && *t != '/' ? t : "Volumes";
}

static void set_msg(color_t c, const char *fmt, const char *a, const char *b)
{
    ksnprintf(msg, sizeof msg, fmt, a, b);
    msg_col = c;
}

/* ---- icons -------------------------------------------------------------------- */
enum { IC_TEXT = 9000, IC_PICTURE, IC_DISK_IMAGE, IC_SD_CARD, IC_UP, IC_KERNEL };

static const int16_t generic_ids[] = {
    kGenericDocumentIconResource, kGenericFolderIconResource, kGenericApplicationIconResource,
    kGenericHardDiskIconResource, IC_TEXT, IC_PICTURE, IC_DISK_IMAGE, IC_SD_CARD, IC_UP, IC_KERNEL,
};
static struct icon32 *generic[ARRAY_SIZE(generic_ids)];

/* A built-in icon, decoded once from the ROM (or the System file). */
static const struct icon32 *generic_icon(int16_t id)
{
    for (unsigned i = 0; i < ARRAY_SIZE(generic_ids); i++) {
        if (generic_ids[i] != id)
            continue;
        if (!generic[i]) {
            struct icon32 *ic = kmalloc(sizeof *ic);
            if (ic && icon_get_family(id, false, ic))
                generic[i] = ic;
            else
                kfree(ic);
        }
        return generic[i];
    }
    return NULL;
}

static int16_t generic_for(const struct ent *e)
{
    switch (kind_of(e)) {
    case K_VOLUME: {
        struct vfs_volume *v = vfs_volume(e->vol);
        return v && v->kind == VFS_FAT ? IC_SD_CARD : kGenericHardDiskIconResource;
    }
    case K_FOLDER:  return kGenericFolderIconResource;
    case K_TEXT:    return IC_TEXT;
    case K_PICTURE: return IC_PICTURE;
    case K_KERNEL:  return IC_KERNEL;
    case K_IMAGE:   return IC_DISK_IMAGE;
    case K_APP:     return kGenericApplicationIconResource;
    default:        return kGenericDocumentIconResource;
    }
}

static void item_path(const struct ent *e, char *out, int cap)
{
    ksnprintf(out, (size_t)cap, "%s/%s", at_top() ? "" : cwd, e->d.name);
}

/* Load icon family `id` from the open resource file into e->own. */
static void take_family(struct ent *e, int16_t id)
{
    struct icon32 *ic = kmalloc(sizeof *ic);
    if (ic && id && icon_get_family(id, true, ic)) {
        kfree(e->own);
        e->own = ic;
    } else {
        kfree(ic);
    }
}

/* The volume shown, as a vfs index (-1 at "/"). */
static int cur_vol(void)
{
    struct vfs_volume *v;
    const char *rel;
    if (at_top() || vfs_resolve(cwd, &v, &rel) < 0)
        return -1;
    for (int i = 0; i < vfs_volume_count(); i++)
        if (vfs_volume(i) == v)
            return i;
    return -1;
}

static bool is_document(const struct ent *e)
{
    return e->vol < 0 && !e->d.dir && e->d.creator && kind_of(e) != K_APP;
}

/* Documents without an icon yet: from the desktop database. Returns true
 * if any changed. */
static uint32_t icons_gen;

static bool document_icons(void)
{
    bool changed = false;
    int vol = cur_vol();
    struct icon32 *ic = NULL;
    for (int i = 0; i < nents; i++) {
        struct ent *e = &ents[i];
        if (e->own || !is_document(e))
            continue;
        if (!ic && !(ic = kmalloc(sizeof *ic)))
            break;
        if (dt_get_icon(e->d.creator, e->d.type, vol, ic)) {
            e->own = ic;
            ic = NULL;
            changed = true;
        }
    }
    kfree(ic);
    icons_gen = dt_generation();
    return changed;
}

static void assign_icons(void)
{
    char *path = kmalloc(sizeof cwd + 260);
    if (!path)
        return;
    int16_t saved = CurResFile();
    for (int i = 0; i < nents; i++) {
        struct ent *e = &ents[i];
        e->icon = generic_for(e);
        if (e->vol >= 0 || e->d.dir || !e->d.rsrc_size)
            continue;
        bool custom = e->d.finder_flags & kHasCustomIcon, app = kind_of(e) == K_APP;
        if (!custom && !app)
            continue;
        item_path(e, path, sizeof cwd + 260);
        if (app)
            dt_add_appl(path, &e->d);       /* the database learns it now, before its scan gets here */
        int16_t ref = OpenResFilePath(path);
        if (ref < 0)
            continue;
        int16_t id = custom ? kCustomIconResource : 0;
        if (app && !custom)
            id = icon_bundle_id(FOURCC('A', 'P', 'P', 'L'), NULL);
        take_family(e, id);
        CloseResFile(ref);
    }
    UseResFile(saved);
    kfree(path);
    document_icons();
}

bool files_desktop_changed(void)
{
    if (dt_generation() == icons_gen)
        return false;
    /* An application may have gone: start again from the generic icons. */
    for (int i = 0; i < nents; i++)
        if (ents[i].own && is_document(&ents[i]) && !(ents[i].d.finder_flags & kHasCustomIcon)) {
            kfree(ents[i].own);
            ents[i].own = NULL;
        }
    document_icons();
    return true;
}

static const struct icon32 *icon_of(int idx)
{
    if (idx == UP_ITEM)
        return generic_icon(IC_UP);
    return ents[idx].own ? ents[idx].own : generic_icon(ents[idx].icon);
}

static void draw_icon(int x, int y, const struct icon32 *ic, bool selected)
{
    if (!ic)
        return;
    if (!selected) {
        ui_blit_keyed(x, y, ICON_SIZE, ICON_SIZE, ic->px, ICON_SIZE);
        return;
    }
    static struct icon32 dark;
    dark = *ic;
    icon_darken(&dark);
    ui_blit_keyed(x, y, ICON_SIZE, ICON_SIZE, dark.px, ICON_SIZE);
}

/* The list view's small icon: the large one at half size (an opaque
 * pixel wherever any of its four was, averaging those). */
static void draw_small_icon(int x, int y, const struct icon32 *ic, bool selected)
{
    if (!ic)
        return;
    static uint32_t px[16 * 16];
    for (int sy = 0; sy < 16; sy++)
        for (int sx = 0; sx < 16; sx++) {
            uint32_t r = 0, g = 0, b = 0, n = 0;
            for (int k = 0; k < 4; k++) {
                uint32_t c = ic->px[(sy * 2 + (k >> 1)) * ICON_SIZE + sx * 2 + (k & 1)];
                if (c == ICON_CLEAR)
                    continue;
                r += c >> 16 & 0xff;
                g += c >> 8 & 0xff;
                b += c & 0xff;
                n++;
            }
            if (!n) {
                px[sy * 16 + sx] = ICON_CLEAR;
                continue;
            }
            r /= n, g /= n, b /= n;
            if (selected)
                r >>= 1, g >>= 1, b >>= 1;
            px[sy * 16 + sx] = r << 16 | g << 8 | b;
        }
    ui_blit_keyed(x, y, 16, 16, px, 16);
}

/* ---- listing --------------------------------------------------------------- */
static int collect(void *ctx, const struct vfs_dirent *d)
{
    (void)ctx;
    /* Hide dot-files (including macOS "._" and ".Spotlight" clutter) and
     * hidden/invisible items, as the Finder would. */
    if (d->name[0] == '.' || d->hidden)
        return 0;
    if (nents >= MAX_ENTS) {
        truncated = true;
        return 1;
    }
    memset(&ents[nents], 0, sizeof ents[nents]);
    ents[nents].d = *d;
    ents[nents++].vol = -1;
    return 0;
}

static bool before(const struct ent *a, const struct ent *b)
{
    if (a->vol >= 0 || b->vol >= 0)
        return a->vol < b->vol;                 /* volumes in mount order */
    if (a->d.dir != b->d.dir)
        return a->d.dir;
    return icmp(a->d.name, b->d.name) < 0;
}

/* Where each icon goes: the user's place, else the Finder info's (if it
 * is a sensible one), else found later by place_icons. */
static void load_positions(void)
{
    char path[sizeof cwd + 260];
    placed_cols = -1;
    for (int i = 0; i < nents; i++) {
        struct ent *e = &ents[i];
        e->placed = PLACE_AUTO;
        if (at_top())
            continue;
        item_path(e, path, sizeof path);
        if (iconpos_get(path, &e->px, &e->py)) {
            e->placed = PLACE_USER;
        } else if (e->d.loc_h > 0 && e->d.loc_v > 0 && e->d.loc_h < 4000 && e->d.loc_v < 4000) {
            e->px = e->d.loc_h;
            e->py = e->d.loc_v;
            e->placed = PLACE_DISK;
        }
        if (e->placed != PLACE_AUTO) {
            e->px = (int16_t)MAX(0, e->px);
            e->py = (int16_t)MAX(0, e->py);
        }
    }
}

/* Does an icon's cell at (px, py) overlap the cell at (qx, qy)? */
static bool cells_meet(int px, int py, int qx, int qy)
{
    return px < qx + CELL_W - 8 && qx < px + CELL_W - 8 && py < qy + CELL_H - 8 && qy < py + CELL_H - 8;
}

/* Is the place free of the first `upto` items (and "Enclosing Folder")? */
static bool place_free(int x, int y, int upto)
{
    if (!at_top() && cells_meet(x, y, up_px, up_py))
        return false;
    for (int i = 0; i < upto; i++)
        if (cells_meet(x, y, ents[i].px, ents[i].py))
            return false;
    return true;
}

/* Icons without a place get the first free one on a grid `ncols` wide,
 * in name order, as the Finder places new items. */
static void place_icons(int ncols)
{
    if (ncols == placed_cols)
        return;
    placed_cols = ncols;
    up_px = CELL_X;
    up_py = 0;
    /* those with places first, so the others avoid them; each group
     * keeps name order (insertion: stable) */
    struct ent tmp;
    int k = 0;
    for (int i = 0; i < nents; i++)
        if (ents[i].placed != PLACE_AUTO) {
            tmp = ents[i];
            for (int j = i; j > k; j--)
                ents[j] = ents[j - 1];
            ents[k++] = tmp;
        }
    for (int i = k; i < nents; i++) {
        for (int cell = 0;; cell++) {
            int x = (cell % ncols) * CELL_W + CELL_X, y = (cell / ncols) * CELL_H;
            if (place_free(x, y, i)) {
                ents[i].px = (int16_t)x;
                ents[i].py = (int16_t)y;
                break;
            }
        }
    }
    /* back to name order: folders first */
    for (int i = 1; i < nents; i++) {
        tmp = ents[i];
        int j = i - 1;
        while (j >= 0 && before(&tmp, &ents[j])) {
            ents[j + 1] = ents[j];
            j--;
        }
        ents[j + 1] = tmp;
    }
}

static void ren_drop(void);
struct layout;
static void ren_draw(const struct layout *L);
static uint32_t ren_at;                      /* when a slow second click starts editing; 0: none */
static int ren_idx = SEL_NOTHING;            /* the item being (or about to be) renamed */

/* Does `s` start with `p`? */
static bool prefix(const char *s, const char *p)
{
    while (*p)
        if (*s++ != *p++)
            return false;
    return true;
}

static void reload(void)
{
    ren_drop();
    if (!ents)
        ents = kzalloc(sizeof(struct ent) * MAX_ENTS);
    for (int i = 0; ents && i < nents; i++) {
        kfree(ents[i].own);
        ents[i].own = NULL;
    }
    nents = 0;
    top = 0;
    sel = last_hit = SEL_NOTHING;
    truncated = false;
    if (!ents) {
        list_err = E_NOMEM;
        return;
    }
    list_err = 0;
    if (at_top()) {
        for (int i = 0; i < vfs_volume_count() && nents < MAX_ENTS; i++) {
            struct vfs_volume *v = vfs_volume(i);
            struct ent *e = &ents[nents++];
            memset(e, 0, sizeof *e);
            ksnprintf(e->d.name, sizeof e->d.name, "%s", v->name);
            e->d.dir = true;
            e->d.size = vfs_total_bytes(v);
            e->vol = i;
        }
    } else {
        list_err = vfs_list(cwd, collect, NULL);
    }
    /* insertion sort: folders first, then by name */
    static struct ent tmp;
    for (int i = 1; i < nents; i++) {
        tmp = ents[i];
        int j = i - 1;
        while (j >= 0 && before(&tmp, &ents[j])) {
            ents[j + 1] = ents[j];
            j--;
        }
        ents[j + 1] = tmp;
    }
    assign_icons();
    load_positions();
}

void files_open(const char *path)
{
    ksnprintf(cwd, sizeof cwd, "%s", path);
    msg[0] = 0;
    const char *v = settings_get("finder.view", "icons");
    view = !icmp(v, "list") ? FILES_LIST : FILES_ICONS;
    reload();
}

/* After an application has run: it may have created, changed or deleted
 * files here. (An edit of a name in progress is dropped by reload.) */
void files_reread(void)
{
    if (cwd[0])
        reload();
}

enum files_view files_get_view(void) { return view; }

void files_set_view(enum files_view v)
{
    if (v == view)
        return;
    view = v;
    top = 0;
    settings_set("finder.view", v == FILES_LIST ? "list" : "icons");
    settings_save();
}

/* ---- layout ------------------------------------------------------------------ */
struct layout {
    rect_t c;
    int hdr_y, row_y, nrows, status_y;
    int col_name, col_size, col_kind, col_date;
    int lw;                         /* list width, left of the scroll bar */
    int cols;                       /* icon view */
    rect_t scroll;                  /* the scroll bar (a Control Manager control) */
};

static void layout(rect_t r, struct layout *L)
{
    L->c = window_content(r);
    L->status_y = L->c.y + L->c.h - 19;
    L->lw = L->c.w - 15;
    L->scroll = R(L->c.x + L->c.w - 15, L->c.y - 1, 16, L->status_y - L->c.y + 2);
    if (view == FILES_LIST) {
        L->hdr_y = L->c.y + 3;
        L->row_y = L->c.y + 21;
        L->nrows = (L->status_y - 2 - L->row_y) / ROW_H;
        L->cols = 1;
    } else {
        L->hdr_y = L->c.y;
        L->row_y = L->c.y + 6;
        L->cols = MAX(1, (L->lw - 8) / CELL_W);
        L->nrows = MAX(1, (L->status_y - L->row_y) / STEP);      /* in scroll steps */
        place_icons(L->cols);
    }
    L->col_name = L->c.x + 30;
    L->col_size = L->c.x + 380;     /* right edge */
    L->col_kind = L->c.x + 396;
    L->col_date = L->c.x + 510;
    cols = L->cols;
}

static int nitems(void) { return nents + (at_top() ? 0 : 1); }

/* Item number (0 = first shown, "..", if any) to entry index. */
static int item_index(int item) { return item - (at_top() ? 0 : 1); }

/* List: rows. Icons: scroll steps down to the lowest icon. */
static int total_rows(void)
{
    if (view == FILES_LIST)
        return nitems();
    int bottom = at_top() ? 0 : up_py + CELL_H;
    for (int i = 0; i < nents; i++)
        bottom = MAX(bottom, ents[i].py + CELL_H);
    return (bottom + STEP - 1) / STEP;
}

/* Sizes count both forks, as the Finder does. */
static void fmt_size(char *b, int n, const struct ent *e)
{
    uint64_t sz = e->d.size + e->d.rsrc_size;
    if (e->d.dir && e->vol < 0)
        ksnprintf(b, (size_t)n, "--");
    else if (sz < 1024)
        ksnprintf(b, (size_t)n, "%u bytes", (unsigned)sz);
    else if (sz < 1024 * 1024)
        ksnprintf(b, (size_t)n, "%u KB", (unsigned)((sz + 1023) / 1024));
    else if (sz < (1ull << 30))
        ksnprintf(b, (size_t)n, "%u.%u MB", (unsigned)(sz >> 20), (unsigned)(((sz & 0xFFFFF) * 10) >> 20));
    else
        ksnprintf(b, (size_t)n, "%u.%u GB", (unsigned)(sz >> 30), (unsigned)(((sz & 0x3FFFFFFF) * 10) >> 30));
}

static const char *up_label(void) { return in_folder() ? "Enclosing Folder" : "All Volumes"; }

/* ---- drawing ---------------------------------------------------------------- */
static void draw_list(const struct layout *L)
{
    char b[64];
    ui_fill(R(L->c.x, L->c.y, L->lw, 19), C_PLAT_LT);
    ui_hline(L->c.x, L->c.y + 19, L->lw, C_PLAT_DK);
    ui_text(L->col_name, L->hdr_y, "Name", C_BLACK);
    ui_text(L->col_size - ui_text_width("Size"), L->hdr_y, "Size", C_BLACK);
    ui_text(L->col_kind, L->hdr_y, "Kind", C_BLACK);
    ui_text(L->col_date, L->hdr_y, "Date Modified", C_BLACK);
    int total = nitems();
    for (int i = 0; i < L->nrows && top + i < total; i++) {
        int idx = item_index(top + i);
        int y = L->row_y + i * ROW_H;
        bool on = idx == sel;
        if (on)
            ui_fill(R(L->c.x, y, L->lw, ROW_H), 0x3355cc);
        else if (i & 1)
            ui_fill(R(L->c.x, y, L->lw, ROW_H), 0xf3f3f7);
        color_t fg = on ? 0xffffff : C_BLACK;
        draw_small_icon(L->c.x + 8, y + 1, icon_of(idx), on);
        if (idx == UP_ITEM) {
            ui_text(L->col_name, y + 2, up_label(), on ? fg : C_SHADOW);
            continue;
        }
        struct ent *e = &ents[idx];
        enum kind k = kind_of(e);
        ui_text_clipped(L->col_name, y + 2, e->d.name, L->col_size - 80 - L->col_name, fg);
        fmt_size(b, sizeof b, e);
        ui_text(L->col_size - ui_text_width(b), y + 2, b, fg);
        if (k == K_VOLUME) {
            struct vfs_volume *v = vfs_volume(e->vol);
            ksnprintf(b, sizeof b, "%s volume%s", vfs_format_name(v), v->image[0] ? " (image)" : "");
            ui_text(L->col_kind, y + 2, b, fg);
        } else {
            ui_text(L->col_kind, y + 2, kind_names[k], fg);
        }
        if (e->d.year) {
            ksnprintf(b, sizeof b, "%04u-%02u-%02u", e->d.year, e->d.month, e->d.day);
            ui_text(L->col_date, y + 2, b, fg);
        }
    }
}

/* Where an item's icon is drawn, and its name's box. */
static void icon_at(const struct layout *L, int idx, int *x, int *y)
{
    int px = idx == UP_ITEM ? up_px : ents[idx].px, py = idx == UP_ITEM ? up_py : ents[idx].py;
    px = MIN(px, MAX(CELL_X, L->lw - 8 - CELL_W + CELL_X));     /* no sideways scrolling: keep it in view */
    *x = L->c.x + 4 + px;
    *y = L->row_y + py - top * STEP;
}

static const char *name_of(int idx) { return idx == UP_ITEM ? up_label() : ents[idx].d.name; }

static rect_t label_box(int x, int y, const char *name)
{
    int w = MIN(ui_text_width(name), CELL_W - 6);
    return R(x + ICON_SIZE / 2 - w / 2 - 2, y + ICON_SIZE + 2, w + 4, ui_font_height() + 1);
}

static void draw_one_icon(const struct layout *L, int idx)
{
    int x, y;
    icon_at(L, idx, &x, &y);
    if (y + CELL_H < L->c.y || y >= L->status_y)
        return;
    bool on = idx == sel;
    draw_icon(x, y, icon_of(idx), on);
    const char *name = name_of(idx);
    rect_t lb = label_box(x, y, name);
    if (on)
        ui_fill(lb, C_BLACK);
    ui_text_clipped(lb.x + 2, lb.y + 1, name, CELL_W - 6, on ? 0xffffff : idx == UP_ITEM ? C_SHADOW : C_BLACK);
}

static void draw_icons(const struct layout *L)
{
    if (!at_top())
        draw_one_icon(L, UP_ITEM);
    for (int i = 0; i < nents; i++)
        if (i != sel)
            draw_one_icon(L, i);
    if (sel >= 0)
        draw_one_icon(L, sel);                  /* on top */
}

void files_draw(rect_t r)
{
    struct layout L;
    draw_window_frame(r, files_title());
    layout(r, &L);
    if (view == FILES_LIST)
        draw_list(&L);
    else
        draw_icons(&L);
    ren_draw(&L);
    if (list_err) {
        char b[64];
        ksnprintf(b, sizeof b, "Can't list %s: %s", files_title(), vfs_strerror(list_err));
        ui_text(L.col_name, L.status_y - 24, b, C_ERROR);
    }

    /* Status bar: item count, free space, writability, last message. */
    ui_fill(R(L.c.x, L.status_y, L.c.w, L.c.y + L.c.h - L.status_y), C_PLAT_LT);
    ui_hline(L.c.x, L.status_y, L.c.w, C_PLAT_DK);
    struct vfs_volume *v;
    const char *rel;
    if (msg[0]) {
        ui_text(L.c.x + 8, L.status_y + 4, msg, msg_col);
    } else if (at_top()) {
        char l[100];
        ksnprintf(l, sizeof l, "%d volume%s", nents, nents == 1 ? "" : "s");
        ui_text(L.c.x + 8, L.status_y + 4, l, C_SHADOW);
    } else if (!vfs_resolve(cwd, &v, &rel)) {
        int64_t fb = vfs_free_bytes(v);
        char l[100];
        ksnprintf(l, sizeof l, "%d item%s%s, %lu MB available, %s, %s", nents, nents == 1 ? "" : "s",
                  truncated ? "+" : "", fb > 0 ? (uint64_t)fb >> 20 : 0, vfs_format_name(v),
                  v->writable ? "writable" : "read-only");
        ui_text(L.c.x + 8, L.status_y + 4, l, C_SHADOW);
    }
}

/* ---- opening ------------------------------------------------------------------ */
static int open_text(const char *path);
static int open_picture(const char *path);

static void fourcc(char *b, uint32_t t)
{
    for (int i = 0; i < 4; i++) {
        char c = (char)(t >> (24 - 8 * i));
        b[i] = c >= 0x20 && c < 0x7f ? c : '?';
    }
    b[4] = 0;
}

/* Run an application (docs/NATIVE.md, docs/MAC68K.md), with a document
 * to open (doc, or NULL). */
static void launch_doc(const char *path, const char *doc, const char *shown)
{
    char why[120];
    set_msg(C_SHADOW, "Opening \"%s\"...%s", shown, "");
    if (proc_open(path, doc, why, sizeof why))
        set_msg(C_ERROR, "Can't open \"%s\": %s.", shown, why);
    else
        set_msg(C_SHADOW, "Opened \"%s\".%s", shown, "");
}
static void launch(const char *path, const char *shown) { launch_doc(path, NULL, shown); }

/* What a file without a viewer is: its Finder type and creator, how its
 * Mac parts are stored, and what its resource fork holds. */
static void mac_file_info(const struct ent *e, const char *path)
{
    const struct vfs_dirent *d = &e->d;
    if (!d->type && !d->rsrc_size) {
        set_msg(C_SHADOW, "\"%s\": no viewer for this kind of file yet.%s", d->name, "");
        return;
    }
    char t[5], c[5], res[48] = "";
    fourcc(t, d->type);
    fourcc(c, d->creator);
    char app[sizeof cwd];
    if (is_document(e) && dt_get_appl(d->creator, cur_vol(), app, sizeof app) && proc_is_application(app)) {
        launch_doc(app, path, d->name);             /* its application */
        return;
    }
    if (is_document(e) && dt_get_appl(d->creator, cur_vol(), app, sizeof app)) {
        const char *an = app;                       /* its name: the last part of the path */
        for (const char *p = app; *p; p++)
            if (*p == '/')
                an = p + 1;
        set_msg(C_SHADOW, "A document of \"%s\" (%s). Ninefold can't run Mac applications yet.", an, t);
        return;
    }
    if (d->rsrc_size) {
        int16_t saved = CurResFile(), ref = OpenResFilePath(path);
        if (ref >= 0) {
            int types = Count1Types(), n = 0;
            for (int i = 1; i <= types; i++) {
                ResType rt;
                Get1IndType(&rt, (int16_t)i);
                n += Count1Resources(rt);
            }
            CloseResFile(ref);
            ksnprintf(res, sizeof res, "%d resource%s of %d type%s", n, n == 1 ? "" : "s", types,
                      types == 1 ? "" : "s");
        } else {
            ksnprintf(res, sizeof res, "%u-byte resource fork", (unsigned)d->rsrc_size);
        }
        UseResFile(saved);
    }
    static const char *const how[] = { "", ", AppleDouble", ", MacBinary" };
    char b[100];
    ksnprintf(b, sizeof b, "%s %s/%s%s%s%s", d->type == FOURCC('A', 'P', 'P', 'L') ? "Application" : "Mac file",
              t, c, how[d->wrap < 3 ? d->wrap : 0], res[0] ? ": " : "", res);
    set_msg(C_SHADOW, "%s%s", b, "");
}

static enum win_kind open_ent(const struct ent *e, const char *path);

static enum win_kind open_item(int idx)
{
    msg[0] = 0;
    if (idx == UP_ITEM) {
        int n = (int)strlen(cwd);
        while (n > 1 && cwd[n - 1] != '/')
            n--;
        cwd[n > 1 ? n - 1 : n] = 0;
        reload();
        return WIN_FILES;
    }
    if (idx < 0 || idx >= nents)
        return WIN_FILES;
    struct ent *e = &ents[idx];
    char path[sizeof cwd];
    item_path(e, path, sizeof path);
    return open_ent(e, path);
}

/* Open an item at `path` as a double-click does: a folder in the Files
 * window, an application, a document in its application, a text file or
 * picture in its viewer. 0, or E_NOENT if there is no such item. For the
 * Finder's Open Documents Apple event (8k). */
int files_open_path(const char *path, enum win_kind *kind)
{
    struct ent e;
    memset(&e, 0, sizeof e);
    e.vol = -1;
    *kind = WIN_FILES;
    int err = vfs_stat(path, &e.d);
    if (err)
        return err;
    if (e.d.dir) {
        if (strlen(path) >= sizeof cwd)
            return E_INVAL;
        ksnprintf(cwd, sizeof cwd, "%s", path);
        reload();
        return 0;
    }
    const char *name = path;
    for (const char *c = path; *c; c++)
        if (*c == '/')
            name = c + 1;
    ksnprintf(e.d.name, sizeof e.d.name, "%s", name);
    *kind = open_ent(&e, path);
    return 0;
}

static enum win_kind open_ent(const struct ent *e, const char *path)
{
    char app[sizeof cwd];
    if (is_document(e) && dt_get_appl(e->d.creator, cur_vol(), app, sizeof app) && proc_is_application(app)) {
        launch_doc(app, path, e->d.name);           /* a document of an application here: it opens it */
        return WIN_FILES;
    }
    switch (kind_of(e)) {
    case K_IMAGE: {
        int v = vfs_mount_image(path);
        if (v < 0) {
            set_msg(C_ERROR, "Can't open \"%s\": %s", e->d.name, vfs_strerror(v));
            return WIN_FILES;
        }
        ksnprintf(cwd, sizeof cwd, "/%s", vfs_volume(v)->name);
        reload();
        return WIN_FILES;
    }
    case K_VOLUME:
    case K_FOLDER:
        if (strlen(path) < sizeof cwd - 1) {
            memcpy(cwd, path, sizeof cwd);
            reload();
        }
        return WIN_FILES;
    case K_TEXT: {
        int err = open_text(path);
        if (!err)
            return WIN_TEXT;
        set_msg(C_ERROR, "Can't open \"%s\": %s", e->d.name, vfs_strerror(err));
        return WIN_FILES;
    }
    case K_PICTURE: {
        int err = open_picture(path);
        if (!err)
            return WIN_PICTURE;
        set_msg(C_ERROR, "Can't open \"%s\": %s", e->d.name,
                err == E_INVAL ? "not an uncompressed BMP" : vfs_strerror(err));
        return WIN_FILES;
    }
    case K_APP:
        if (proc_is_application(path)) {
            launch(path, e->d.name);
            return WIN_FILES;
        }
        mac_file_info(e, path);
        return WIN_FILES;
    default:
        mac_file_info(e, path);
        return WIN_FILES;
    }
}

/* ---- dragging -------------------------------------------------------------- */
static int hit_item(const struct layout *L, int x, int y);

bool files_can_drag(rect_t r, int x, int y)
{
    struct layout L;
    layout(r, &L);
    return !at_top() && sel >= 0 && last_hit == sel && hit_item(&L, x, y) == sel;
}

/* The folder an item stands for as a place to move things into, or false. */
static bool folder_of(int idx, char *out, int cap)
{
    if (idx == UP_ITEM) {
        if (!in_folder())
            return false;                       /* "All Volumes" */
        int n = (int)strlen(cwd);
        while (n > 1 && cwd[n - 1] != '/')
            n--;
        n = MIN(n - 1, cap - 1);                /* without the last "/" */
        memcpy(out, cwd, (size_t)n);
        out[n] = 0;
        return true;
    }
    if (idx < 0 || idx >= nents || kind_of(&ents[idx]) != K_FOLDER)
        return false;
    item_path(&ents[idx], out, cap);
    return true;
}

/* "An item named X already exists here. Replace it?" True for Replace. */
static bool ask_replace(const char *name, bool moving)
{
    char mr[256];
    Str255 a, b;
    utf8_to_macroman(name, mr, sizeof mr);
    c2pstr_copy(a, mr);
    c2pstr_copy(b, moving ? "moving" : "copying");
    ParamText(a, b, NULL, NULL);
    GrafPtr save;
    GetPort(&save);
    int item = CautionAlert(ALRT_REPLACE, NULL);
    SetPort(save);
    return item == 1;
}

/* Move item `idx` into the folder `dir` on its volume. */
static void move_to(int idx, const char *dir)
{
    char from[sizeof cwd + 260], to[sizeof cwd + 260];
    struct ent *e = &ents[idx];
    item_path(e, from, sizeof from);
    ksnprintf(to, sizeof to, "%s/%s", dir, e->d.name);
    char name[64];
    ksnprintf(name, sizeof name, "%s", e->d.name);
    const char *dn = dir;
    for (const char *c = dir; *c; c++)
        if (*c == '/')
            dn = c + 1;
    int r = vfs_rename(from, to);
    if (r == E_EXIST) {
        size_t tl = strlen(to);
        if (prefix(from, to) && from[tl] == '/') {
            set_msg(C_ERROR, "\"%s\" can't replace the folder it is in.%s", name, "");
            return;
        }
        if (!ask_replace(name, true))
            return;
        r = vfs_delete(to);
        iconpos_forget(to);
        if (!r)
            r = vfs_rename(from, to);
    }
    if (r) {
        set_msg(C_ERROR, "Can't move \"%s\": %s", name, vfs_strerror(r));
        return;
    }
    iconpos_moved(from, to);
    iconpos_save();
    reload();
    set_msg(C_SHADOW, "Moved \"%s\" to \"%s\".", name, dn);
}


/* ---- copying: progress, and a window with Stop ---------------------------------
 * The window's status line shows a copy's progress as it goes. One that
 * takes more than half a second also gets a "Copy" window, as the Finder
 * had: the name, a bar, how much of how much, and Stop (or Escape, or
 * Command-period), which ends it with nothing of the copy left. */
#define COPY_WINDOW_US 500000
static struct layout copy_L;                 /* the window, to show progress in */
static const char *copy_name;
static int copy_pct;
static struct {
    uint64_t start;
    WindowPtr w;
    ControlHandle stop;
    bool stopped;
    int drawn;                               /* the bar's width drawn, -1: nothing yet */
} cw;

static void size_text(char *out, int cap, uint64_t n)
{
    if (n < 1024)
        ksnprintf(out, (size_t)cap, "%u bytes", (unsigned)n);
    else if (n < 1024 * 1024)
        ksnprintf(out, (size_t)cap, "%u KB", (unsigned)((n + 1023) / 1024));
    else
        ksnprintf(out, (size_t)cap, "%u.%u MB", (unsigned)(n >> 20), (unsigned)((n & 0xfffff) * 10 >> 20));
}

static void copy_begin(const struct layout *L, const char *name)
{
    copy_L = *L;
    copy_name = name;
    copy_pct = -1;
    cw.start = timer_us();
    cw.stopped = false;
}

static void copy_window_draw(uint64_t done, uint64_t total, bool all)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(cw.w);
    const int bw = 320;
    int fill = total ? (int)((uint64_t)bw * done / total) : bw;
    if (all) {
        char l[300];
        ui_fill(R(0, 0, 360, 92), C_PLAT);
        ksnprintf(l, sizeof l, "Copying \"%s\"", copy_name);
        ui_text_clipped(20, 12, l, bw, C_BLACK);
        ui_bevel(R(19, 33, bw + 2, 12), C_SHADOW, C_WHITE);
        ui_fill(R(20, 34, bw, 10), C_WHITE);
        cw.drawn = 0;
        Draw1Control(cw.stop);
    }
    if (fill != cw.drawn || all) {
        ui_fill(R(20, 34, fill, 10), 0x3355cc);
        char a[24], b[24], l[80];
        size_text(a, sizeof a, done);
        size_text(b, sizeof b, total);
        ksnprintf(l, sizeof l, "%s of %s", a, b);
        ui_fill(R(20, 52, 220, 16), C_PLAT);
        ui_text(20, 52, l, C_SHADOW);
        cw.drawn = fill;
    }
    SetPort(save);
}

static void copy_window_open(void)
{
    Rect b = { 0, 0, 92, 360 };
    OffsetRect(&b, (int16_t)((screen.w - 360) / 2), (int16_t)(screen.h / 3));
    cw.w = NewCWindow(0, &b, (const uint8_t *)"\x04" "Copy", true, movableDBoxProc, kFirstWindowOfClass,
                      false, 0);
    if (!cw.w)
        return;
    Rect sb = { 56, 270, 76, 340 };
    cw.stop = NewControl(cw.w, &sb, (const uint8_t *)"\x04" "Stop", true, 0, 0, 1, pushButProc, 0);
    cw.drawn = -1;
}

static void copy_end(void)
{
    if (cw.w) {
        DisposeWindow(cw.w);                   /* its control too */
        cw.w = 0;
        cw.stop = 0;
    }
}

/* Stop, Escape or Command-period; the window moves by its title bar. */
static void copy_window_events(uint64_t done, uint64_t total)
{
    EventRecord e;
    while (GetNextEvent(mDownMask | keyDownMask, &e)) {
        if (e.what == keyDown) {
            uint8_t c = e.message & charCodeMask;
            if (c == 0x1b || (c == '.' && (e.modifiers & cmdKey)))
                cw.stopped = true;
            continue;
        }
        WindowPtr w;
        int part = FindWindow(e.where, &w);
        if (w != cw.w)
            continue;                          /* the copy comes first */
        if (part == inDrag) {
            Rect lim = { 24, 4, (int16_t)(screen.h - 4), (int16_t)(screen.w - 4) };
            DragWindow(w, e.where, &lim);
            copy_window_draw(done, total, true);
        } else if (part == inContent) {
            GrafPtr save;
            GetPort(&save);
            SetPort(w);
            Point p = e.where;
            GlobalToLocal(&p);
            ControlHandle c;
            if (FindControl(p, w, &c) && c == cw.stop && TrackControl(c, p, NULL))
                cw.stopped = true;
            SetPort(save);
        }
    }
}

static bool copy_progress(void *ctx, uint64_t done, uint64_t total)
{
    (void)ctx;
    int pct = total ? (int)(done * 100 / total) : 100;
    if (pct != copy_pct) {
        copy_pct = pct;
        char l[100];
        ksnprintf(l, sizeof l, "Copying \"%s\": %d%%", copy_name, pct);
        const struct layout *L = &copy_L;
        ui_fill(R(L->c.x, L->status_y + 1, L->c.w, L->c.y + L->c.h - L->status_y - 1), C_PLAT_LT);
        ui_text(L->c.x + 8, L->status_y + 4, l, C_SHADOW);
    }
    if (!cw.w && done < total && timer_us() - cw.start > COPY_WINDOW_US) {
        copy_window_open();
        if (cw.w)
            copy_window_draw(done, total, true);
    } else if (cw.w) {
        copy_window_draw(done, total, false);
    }
    if (cw.w)
        copy_window_events(done, total);
    gfx_present();                              /* now, not when the copy is over */
    return !cw.stopped;
}

/* The parent folder of a path ("/V/a/b" -> "/V/a"). */
static void parent_of(const char *path, char *out, int cap)
{
    int n = (int)strlen(path);
    while (n > 1 && path[n - 1] != '/')
        n--;
    n = MIN(n - 1, cap - 1);
    memcpy(out, path, (size_t)MAX(n, 0));
    out[MAX(n, 0)] = 0;
}

/* Item `idx` dropped on the folder `dir` (any volume's): moved there on
 * its own volume, copied there from another one, or copied with Option
 * held, as the Finder does. */
static void drop_into(const struct layout *L, int idx, const char *dir, bool copy)
{
    struct ent *e = &ents[idx];
    char from[sizeof cwd + 260], made[sizeof cwd + 300], here[sizeof cwd + 260];
    struct vfs_volume *sv, *dv;
    const char *r1, *r2;
    item_path(e, from, sizeof from);
    char name[64];
    ksnprintf(name, sizeof name, "%s", e->d.name);
    if (vfs_resolve(from, &sv, &r1) || vfs_resolve(dir, &dv, &r2)) {
        set_msg(C_ERROR, "Can't find where \"%s\" should go.%s", name, "");
        return;
    }
    size_t fl = strlen(from);
    if (!strcmp(dir, from) || (prefix(dir, from) && dir[fl] == '/')) {
        set_msg(C_ERROR, "\"%s\" can't go inside itself.%s", name, "");
        return;
    }
    parent_of(from, here, sizeof here);
    if (sv == dv && !copy) {
        if (strcmp(here, dir))
            move_to(idx, dir);                  /* (already there: nothing to do) */
        return;
    }
    if (!dv->writable) {
        set_msg(C_ERROR, "Can't copy \"%s\": %s", name, vfs_strerror(E_RDONLY));
        return;
    }
    const char *dn = dir;
    for (const char *c = dir; *c; c++)
        if (*c == '/' && c[1])
            dn = c + 1;
    bool same_place = !strcmp(here, dir);       /* Option-drag within its folder: a copy beside it */
    char cname[VFS_MAX_NAME];
    const char *as = NULL;
    if (same_place) {
        struct vfs_dirent st;
        char path[sizeof cwd + 300];
        for (int i = 1; i < 1000; i++) {
            if (i == 1)
                ksnprintf(cname, sizeof cname, "%s copy", name);
            else
                ksnprintf(cname, sizeof cname, "%s copy %d", name, i);
            ksnprintf(path, sizeof path, "%s/%s", dir, cname);
            if (vfs_stat(path, &st) == E_NOENT)
                break;
        }
        as = cname;
    }
    copy_begin(L, name);
    copy_progress(NULL, 0, 1);
    int r = vfs_copy(from, dir, as, made, sizeof made, copy_progress, NULL);
    copy_end();
    if (r == E_EXIST && ask_replace(name, false)) {
        r = vfs_delete(made);
        iconpos_forget(made);
        if (!r) {
            copy_begin(L, name);
            r = vfs_copy(from, dir, as, made, sizeof made, copy_progress, NULL);
            copy_end();
        }
    }
    if (r == E_CANCELED) {
        set_msg(C_SHADOW, "Stopped copying \"%s\".%s", name, "");
        return;
    }
    if (r) {
        set_msg(C_ERROR, "Can't copy \"%s\": %s", name, vfs_strerror(r));
        return;
    }
    if (!strcmp(dir, cwd) || same_place)
        reload();
    set_msg(C_SHADOW, "Copied \"%s\" to \"%s\".", name, dn);
}

/* An item's outline, in global coordinates, for DragGrayRgn. */
static RgnHandle outline_of(const struct layout *L, int idx, int gdx, int gdy)
{
    RgnHandle r = NewRgn(), t = NewRgn();
    if (view == FILES_LIST) {
        int row = 0;
        for (int i = 0; i < nitems(); i++)
            if (item_index(i) == idx)
                row = i - top;
        int y = L->row_y + row * ROW_H;
        int w = MIN(ui_text_width(ents[idx].d.name), L->col_size - 80 - L->col_name) + 30;
        SetRectRgn(r, (int16_t)(L->c.x + 6 + gdx), (int16_t)(y + gdy), (int16_t)(L->c.x + 6 + w + gdx),
                   (int16_t)(y + ROW_H + gdy));
    } else {
        int x, y;
        icon_at(L, idx, &x, &y);
        rect_t lb = label_box(x, y, name_of(idx));
        SetRectRgn(r, (int16_t)(x + gdx), (int16_t)(y + gdy), (int16_t)(x + ICON_SIZE + gdx),
                   (int16_t)(y + ICON_SIZE + gdy));
        SetRectRgn(t, (int16_t)(lb.x + gdx), (int16_t)(lb.y + gdy), (int16_t)(lb.x + lb.w + gdx),
                   (int16_t)(lb.y + lb.h + gdy));
        UnionRgn(r, t, r);
    }
    DisposeRgn(t);
    return r;
}

static void save_positions(void)
{
    int r = iconpos_save();
    if (r)
        set_msg(C_ERROR, "Icon positions are kept until restart: %s", vfs_strerror(r), "");
}

enum win_kind files_drag(rect_t r, int x, int y, int gdx, int gdy)
{
    struct layout L;
    layout(r, &L);
    int idx = sel;
    if (idx < 0 || idx >= nents)
        return WIN_FILES;
    RgnHandle o = outline_of(&L, idx, gdx, gdy);
    Rect anywhere = { -32000, -32000, 32000, 32000 };
    int32_t off = DragGrayRgn(o, (Point){ (int16_t)(y + gdy), (int16_t)(x + gdx) }, &anywhere, &anywhere, 0);
    DisposeRgn(o);
    last_hit = SEL_NOTHING;                     /* a drag is not the first half of a double-click */
    ren_at = 0;                                 /* nor a click to rename */
    if (off == (int32_t)0x80008000 || off == 0)
        return WIN_FILES;
    int dh = (int16_t)(off & 0xffff), dv = (int16_t)(off >> 16), ex = x + dh, ey = y + dv;
    bool copy = em_modifiers() & optionKey;
    char dir[sizeof cwd];
    /* dropped on the desktop's icons */
    switch (desktop_drop_target(ex + gdx, ey + gdy, dir, sizeof dir)) {
    case DROP_VOLUME:
        drop_into(&L, idx, dir, copy);
        return WIN_FILES;
    case DROP_BIN:
        files_move_to_bin();
        return WIN_FILES;
    default:
        break;
    }
    /* dropped on a folder: move it there */
    int target = hit_item(&L, ex, ey);
    if (target != SEL_NOTHING && target != idx && folder_of(target, dir, sizeof dir)) {
        drop_into(&L, idx, dir, copy);
        return WIN_FILES;
    }
    if (copy && target == SEL_NOTHING && ex >= L.c.x && ex < L.c.x + L.lw && ey >= L.c.y && ey < L.status_y) {
        drop_into(&L, idx, cwd, true);          /* Option-drag in its own window: a copy */
        return WIN_FILES;
    }
    /* dropped elsewhere in the window: its new place */
    if (view == FILES_ICONS && ex >= L.c.x && ex < L.c.x + L.lw && ey >= L.c.y && ey < L.status_y) {
        struct ent *e = &ents[idx];
        char path[sizeof cwd + 260];
        e->px = (int16_t)MAX(0, e->px + dh);
        e->py = (int16_t)MAX(0, e->py + dv);
        e->placed = PLACE_USER;
        item_path(e, path, sizeof path);
        iconpos_set(path, e->px, e->py);
        save_positions();
    }
    return WIN_FILES;
}

/* View > Clean Up: each icon to the nearest free place on the grid,
 * top-left ones first. */
void files_clean_up(rect_t r)
{
    struct layout L;
    if (view != FILES_ICONS || at_top())
        return;
    layout(r, &L);
    int ncols = L.cols, nrows = nents / ncols + 3, ncells = ncols * nrows;
    bool *used = kzalloc((size_t)ncells);
    int *order = kmalloc(sizeof(int) * (size_t)(nents + 1));
    if (!used || !order) {
        kfree(used);
        kfree(order);
        return;
    }
    used[0] = true;                             /* "Enclosing Folder" */
    for (int i = 0; i < nents; i++)
        order[i] = i;
    for (int i = 1; i < nents; i++) {           /* by row, then column */
        int k = order[i], j = i - 1;
        while (j >= 0 && (ents[order[j]].py > ents[k].py ||
                          (ents[order[j]].py == ents[k].py && ents[order[j]].px > ents[k].px))) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = k;
    }
    char path[sizeof cwd + 260];
    for (int i = 0; i < nents; i++) {
        struct ent *e = &ents[order[i]];
        int best = -1, bd = 0;
        for (int c = 0; c < ncells; c++) {
            if (used[c])
                continue;
            int dx = (c % ncols) * CELL_W + CELL_X - e->px, dy = (c / ncols) * CELL_H - e->py;
            int d = dx * dx + dy * dy;
            if (best < 0 || d < bd) {
                best = c;
                bd = d;
            }
        }
        if (best < 0)
            break;
        used[best] = true;
        e->px = (int16_t)((best % ncols) * CELL_W + CELL_X);
        e->py = (int16_t)((best / ncols) * CELL_H);
        e->placed = PLACE_USER;
        item_path(e, path, sizeof path);
        iconpos_set(path, e->px, e->py);
    }
    kfree(used);
    kfree(order);
    save_positions();
}

enum win_kind files_open_selection(void) { return sel == SEL_NOTHING ? WIN_FILES : open_item(sel); }

/* The item under (x, y), or SEL_NOTHING. */
static int hit_item(const struct layout *L, int x, int y)
{
    if (x < L->c.x || x >= L->c.x + L->lw || y < L->row_y || y >= L->status_y)
        return SEL_NOTHING;
    int item;
    if (view == FILES_LIST) {
        int row = (y - L->row_y) / ROW_H;
        if (row >= L->nrows)
            return SEL_NOTHING;
        item = top + row;
    } else {
        /* the icon or its name, in the reverse of drawing order: the
         * selected one (on top), the others, "Enclosing Folder" */
        for (int k = -1; k <= nents; k++) {
            int idx = k == -1 ? sel : k == nents ? (at_top() ? SEL_NOTHING : UP_ITEM) : nents - 1 - k;
            if (idx == SEL_NOTHING || (k >= 0 && k < nents && idx == sel))
                continue;
            int ix, iy;
            icon_at(L, idx, &ix, &iy);
            rect_t lb = label_box(ix, iy, name_of(idx));
            if ((x >= ix && x < ix + ICON_SIZE && y >= iy && y < iy + ICON_SIZE) ||
                (x >= lb.x && x < lb.x + lb.w && y >= lb.y && y < lb.y + lb.h))
                return idx;
        }
        return SEL_NOTHING;
    }
    return item < nitems() ? item_index(item) : SEL_NOTHING;
}

/* ---- the Bin --------------------------------------------------------------------
 * Each writable FAT volume has its Bin: a folder ".Bin" at its top level
 * (hidden, as names starting with "." are). The desktop's Bin shows the
 * boot card's; Empty Bin empties them all. */
#define BIN_DIR ".Bin"
static int bin_items = -1;                   /* -1: count again */
static int bin_vols = -1;                    /* the volumes it was counted for */

static void bin_of(const struct vfs_volume *v, char *out, int cap) { ksnprintf(out, (size_t)cap, "/%s/" BIN_DIR, v->name); }

static int count_visible(void *ctx, const struct vfs_dirent *d)
{
    if (d->name[0] != '.' && !d->hidden)
        (*(int *)ctx)++;
    return 0;
}

int files_bin_count(void)
{
    if (bin_items < 0 || bin_vols != vfs_volume_count()) {
        bin_items = 0;
        bin_vols = vfs_volume_count();
        for (int i = 0; i < vfs_volume_count(); i++) {
            struct vfs_volume *v = vfs_volume(i);
            char p[64];
            int n = 0;
            if (v->kind != VFS_FAT)
                continue;
            bin_of(v, p, sizeof p);
            if (!vfs_list(p, count_visible, &n))
                bin_items += n;
        }
    }
    return bin_items;
}

void files_bin_changed(void) { bin_items = -1; }

/* Is `path` in a Bin (or the Bin itself)? */
static bool in_bin(const char *path)
{
    const char *s = path + (*path == '/');
    while (*s && *s != '/')
        s++;                                    /* past the volume's name */
    return prefix(s, "/" BIN_DIR) && (!s[5] || s[5] == '/');
}

bool files_showing_bin(void) { return in_bin(cwd); }

void files_open_bin(void)
{
    struct vfs_volume *v;
    const char *rel;
    char p[64];
    if (vfs_resolve("/boot", &v, &rel))
        return;
    bin_of(v, p, sizeof p);
    vfs_mkdir(p);                               /* the first time */
    files_open(p);
}

bool files_has_selection(void) { return !at_top() && sel >= 0 && sel < nents; }

/* Where things in a Bin came from: "/V/.Bin/.origins", a line for each,
 * "name in the Bin<TAB>the path it had". */
#define ORIGINS "/.origins"

/* Take the line for `binned` out of the list (into `was`, if not NULL),
 * and add `add` instead (if not NULL). */
static bool origins_edit(const char *bin, const char *binned, char *was, int cap, const char *add)
{
    char path[80];
    ksnprintf(path, sizeof path, "%s" ORIGINS, bin);
    void *buf = NULL;
    uint32_t len = 0;
    if (vfs_read_file(path, &buf, &len, 64 * 1024))
        len = 0;
    size_t bl = strlen(binned), cap_out = len + (add ? strlen(add) + bl + 4 : 0) + 1;
    char *out = kmalloc(cap_out), *s = buf;
    if (!out) {
        kfree(buf);
        return false;
    }
    bool found = false;
    size_t n = 0;
    for (uint32_t i = 0; i < len;) {
        uint32_t j = i;
        while (j < len && s[j] != '\n')
            j++;
        bool it = j - i > bl && !memcmp(s + i, binned, bl) && s[i + bl] == '\t';
        if (it && !found) {
            found = true;
            if (was) {
                int wl = MIN((int)(j - i - bl - 1), cap - 1);
                memcpy(was, s + i + bl + 1, (size_t)wl);
                was[wl] = 0;
            }
        } else if (j > i) {
            memcpy(out + n, s + i, j - i);
            n += j - i;
            out[n++] = '\n';
        }
        i = j + 1;
    }
    if (add)
        n += (size_t)ksnprintf(out + n, cap_out - n, "%s\t%s\n", binned, add);
    if (found || add)
        vfs_write_file(path, out, (uint32_t)n);
    kfree(out);
    kfree(buf);
    return found;
}

void files_move_to_bin(void)
{
    if (!files_has_selection())
        return;
    struct ent *e = &ents[sel];
    char from[sizeof cwd + 260], dir[64], to[sizeof cwd + 280], name[64];
    struct vfs_volume *v;
    const char *rel;
    item_path(e, from, sizeof from);
    ksnprintf(name, sizeof name, "%s", e->d.name);
    if (vfs_resolve(from, &v, &rel))
        return;
    if (in_bin(from))
        return;                                 /* there already */
    if (v->kind != VFS_FAT || !v->writable) {
        set_msg(C_ERROR, "\"%s\" can't go in the Bin: %s", name, vfs_strerror(E_RDONLY));
        return;
    }
    bin_of(v, dir, sizeof dir);
    int r = vfs_mkdir(dir);
    if (r && r != E_EXIST) {
        set_msg(C_ERROR, "There is no Bin on this volume: %s%s", vfs_strerror(r), "");
        return;
    }
    struct vfs_dirent st;
    ksnprintf(to, sizeof to, "%s/%s", dir, name);
    for (int i = 2; !vfs_stat(to, &st) && i < 1000; i++)      /* the Bin keeps both */
        ksnprintf(to, sizeof to, "%s/%s %d", dir, name, i);
    r = vfs_rename(from, to);
    if (r) {
        set_msg(C_ERROR, "Can't move \"%s\" to the Bin: %s", name, vfs_strerror(r));
        return;
    }
    const char *bn = to + strlen(dir) + 1;
    origins_edit(dir, bn, NULL, 0, from);      /* for Put Away */
    iconpos_forget(from);
    save_positions();
    bin_items = -1;
    reload();
    set_msg(C_SHADOW, "Moved \"%s\" to the Bin.%s", name, "");
}

/* File > Put Away: an item in a Bin goes back to the folder it came from
 * (its volume's top level if that folder has gone). */
void files_put_away(void)
{
    if (!files_has_selection() || !in_bin(cwd))
        return;
    struct ent *e = &ents[sel];
    char from[sizeof cwd + 260], bin[64], was[sizeof cwd + 260], dir[sizeof cwd + 260], name[64];
    struct vfs_volume *v;
    const char *rel;
    item_path(e, from, sizeof from);
    ksnprintf(name, sizeof name, "%s", e->d.name);
    if (vfs_resolve(from, &v, &rel))
        return;
    bin_of(v, bin, sizeof bin);
    parent_of(from, dir, sizeof dir);
    if (strcmp(dir, bin))
        return;                                 /* inside a folder in the Bin: drag it out */
    struct vfs_dirent st;
    bool known = origins_edit(bin, name, was, sizeof was, NULL);
    if (known)
        parent_of(was, dir, sizeof dir);
    if (!known || vfs_stat(dir, &st) || !st.dir) {
        ksnprintf(dir, sizeof dir, "/%s", v->name);
        ksnprintf(was, sizeof was, "%s/%s", dir, name);
    }
    int r = vfs_rename(from, was);
    if (r == E_EXIST) {
        const char *wn = was + strlen(dir) + 1;
        if (!ask_replace(wn, true)) {
            origins_edit(bin, name, NULL, 0, was);  /* keep it for next time */
            return;
        }
        r = vfs_delete(was);
        iconpos_forget(was);
        if (!r)
            r = vfs_rename(from, was);
    }
    if (r) {
        if (known)
            origins_edit(bin, name, NULL, 0, was);
        set_msg(C_ERROR, "Can't put away \"%s\": %s", name, vfs_strerror(r));
        return;
    }
    bin_items = -1;
    reload();
    const char *dn = dir;
    for (const char *c = dir; *c; c++)
        if (*c == '/' && c[1])
            dn = c + 1;
    set_msg(C_SHADOW, "Put \"%s\" back in \"%s\".", was + strlen(dir) + 1, dn);
}

struct names { char (*n)[VFS_MAX_NAME]; int count, cap; };

static int add_name(void *ctx, const struct vfs_dirent *d)
{
    struct names *k = ctx;
    if (k->count == k->cap) {
        int nc = k->cap ? k->cap * 2 : 32;
        char (*t)[VFS_MAX_NAME] = kmalloc(sizeof *t * (size_t)nc);
        if (!t)
            return 1;
        if (k->count)
            memcpy(t, k->n, sizeof *t * (size_t)k->count);
        kfree(k->n);
        k->n = t;
        k->cap = nc;
    }
    ksnprintf(k->n[k->count++], VFS_MAX_NAME, "%s", d->name);
    return 0;
}

int files_empty_bin(void)
{
    int first = 0;
    for (int i = 0; i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        char dir[64], p[64 + VFS_MAX_NAME];
        if (v->kind != VFS_FAT || !v->writable)
            continue;
        bin_of(v, dir, sizeof dir);
        struct names k = { 0 };
        if (vfs_list(dir, add_name, &k))
            continue;
        for (int j = 0; j < k.count; j++) {
            ksnprintf(p, sizeof p, "%s/%s", dir, k.n[j]);
            int r = vfs_delete(p);
            if (r && !first)
                first = r;
            iconpos_forget(p);
        }
        kfree(k.n);
    }
    save_positions();
    bin_items = -1;
    if (in_bin(cwd))
        reload();
    return first;
}

/* ---- Duplicate --------------------------------------------------------------- */
static void select_named(const char *name)
{
    for (int i = 0; i < nents; i++)
        if (!strcmp(ents[i].d.name, name))
            sel = i;
}

void files_duplicate(rect_t r)
{
    if (!files_has_selection())
        return;
    struct layout L;
    layout(r, &L);
    struct ent *e = &ents[sel];
    char from[sizeof cwd + 260], name[VFS_MAX_NAME], path[sizeof cwd + 300], made[sizeof cwd + 300];
    struct vfs_dirent st;
    item_path(e, from, sizeof from);
    for (int i = 1; i < 1000; i++) {
        if (i == 1)
            ksnprintf(name, sizeof name, "%s copy", e->d.name);
        else
            ksnprintf(name, sizeof name, "%s copy %d", e->d.name, i);
        ksnprintf(path, sizeof path, "%s/%s", cwd, name);
        if (vfs_stat(path, &st) == E_NOENT)
            break;
    }
    char shown[64];
    ksnprintf(shown, sizeof shown, "%s", e->d.name);
    int16_t px = e->px, py = e->py;
    copy_begin(&L, shown);
    copy_progress(NULL, 0, 1);
    int err = vfs_copy(from, cwd, name, made, sizeof made, copy_progress, NULL);
    copy_end();
    if (err == E_CANCELED) {
        set_msg(C_SHADOW, "Stopped duplicating \"%s\".%s", shown, "");
        return;
    }
    if (err) {
        set_msg(C_ERROR, "Can't duplicate \"%s\": %s", shown, vfs_strerror(err));
        return;
    }
    if (e->placed == PLACE_AUTO && view == FILES_ICONS) {
        iconpos_set(from, px, py);              /* the original keeps its place; */
        save_positions();                       /* the copy takes the next free one */
    }
    reload();
    select_named(name);
    set_msg(C_SHADOW, "Made \"%s\".%s", name, "");
}

/* ---- renaming in place ----------------------------------------------------------
 * Return, or a slow second click on the selected item's name, puts its
 * name in a TextEdit box: Return or a click elsewhere renames, Escape
 * leaves it as it was. Only on writable volumes. */
static TEHandle ren_te;
static bool ren_start;                       /* start editing at the next drawing */
#define REN_W (CELL_W + 20)

static bool can_rename(int idx)
{
    struct vfs_volume *v;
    const char *rel;
    return !at_top() && idx >= 0 && idx < nents && !vfs_resolve(cwd, &v, &rel) && v->kind == VFS_FAT &&
           v->writable;
}

/* The editing box's top-left and width for item idx (local), or false
 * if it is not in view. */
static bool ren_place(const struct layout *L, int idx, int *x, int *y, int *w)
{
    if (view == FILES_ICONS) {
        int ix, iy;
        icon_at(L, idx, &ix, &iy);
        *w = REN_W;
        *x = ix + ICON_SIZE / 2 - REN_W / 2;
        *y = iy + ICON_SIZE + 2;
    } else {
        int row = -1;
        for (int i = 0; i < L->nrows && top + i < nitems(); i++)
            if (item_index(top + i) == idx)
                row = i;
        if (row < 0)
            return false;
        *x = L->col_name - 2;
        *y = L->row_y + row * ROW_H + 1;
        *w = MAX(80, L->col_size - 80 - L->col_name);
    }
    return *y >= L->c.y && *y < L->status_y;
}

static bool on_name(const struct layout *L, int idx, int x, int y)
{
    if (view == FILES_LIST)
        return x >= L->col_name && x < L->col_name + ui_text_width(ents[idx].d.name) + 4;
    int ix, iy;
    icon_at(L, idx, &ix, &iy);
    rect_t lb = label_box(ix, iy, ents[idx].d.name);
    return x >= lb.x && x < lb.x + lb.w && y >= lb.y && y < lb.y + lb.h;
}

static Rect ren_view(void)
{
    Rect d;
    uint32_t b = deref(ren_te);
    d.top = (int16_t)rd16(b + teDestRect);
    d.left = (int16_t)rd16(b + teDestRect + 2);
    d.right = (int16_t)rd16(b + teDestRect + 6);
    int lines = MAX(1, (int16_t)rd16(b + teNLines));
    d.bottom = (int16_t)(d.top + lines * (int16_t)rd16(b + teLineHeight));
    if (lines == 1) {                           /* one line: the box fits the name */
        int n = (int16_t)rd16(b + teLength);
        int tw = n > 0 ? TextWidth(G(deref(TEGetText(ren_te))), 0, (int16_t)n) : 0;
        int bw = MIN(d.right - d.left, MAX(24, tw + 10));     /* room for the caret */
        if (view == FILES_ICONS)
            d.left = (int16_t)((d.left + d.right - bw) / 2);
        d.right = (int16_t)(d.left + bw);
    }
    return d;
}

/* TextEdit erases whole lines of its destination, which is wider than
 * the box: while it draws, keep it inside the box. */
static void ren_clip(bool on)
{
    static RgnHandle saved;
    if (on) {
        Rect v = ren_view();
        Rect c = { (int16_t)(v.top - 1), (int16_t)(v.left - 2), (int16_t)(v.bottom + 1), (int16_t)(v.right + 2) };
        saved = NewRgn();
        GetClip(saved);
        ClipRect(&c);
    } else if (saved) {
        SetClip(saved);
        DisposeRgn(saved);
        saved = 0;
    }
}

/* Drawn last, over the icons: a white box with the name being edited. */
static void ren_draw(const struct layout *L)
{
    if (ren_start && !ren_te && ren_idx >= 0 && ren_idx < nents) {
        int x, y, w;
        ren_start = false;
        if (ren_place(L, ren_idx, &x, &y, &w)) {
            char mr[256];
            int n = utf8_to_macroman(ents[ren_idx].d.name, mr, sizeof mr);
            Rect d = { (int16_t)y, (int16_t)x, (int16_t)(y + 400), (int16_t)(x + w) };
            ren_te = TENew(&d, &d);
            if (ren_te) {
                if (view == FILES_ICONS)
                    TESetAlignment(teCenter, ren_te);
                TESetText(mr, n, ren_te);
                TESetSelect(0, 32767, ren_te);
                TEActivate(ren_te);
            }
        }
    }
    if (!ren_te)
        return;
    Rect v = ren_view();
    ui_fill(R(v.left - 2, v.top - 1, v.right - v.left + 4, v.bottom - v.top + 2), 0xffffff);
    ren_clip(true);
    TEUpdate(&v, ren_te);
    ren_clip(false);
    ui_frame(R(v.left - 3, v.top - 2, v.right - v.left + 6, v.bottom - v.top + 4), C_BLACK);
}

bool files_renaming(void) { return ren_te != 0; }

/* Forget an edit (the window's contents changed under it). */
static void ren_drop(void)
{
    if (ren_te)
        TEDispose(ren_te);
    ren_te = 0;
    ren_idx = SEL_NOTHING;
    ren_at = 0;
    ren_start = false;
}

static void rename_item(int idx, const char *nn)
{
    struct ent *e = &ents[idx];
    char from[sizeof cwd + 260], to[sizeof cwd + 260], old[VFS_MAX_NAME];
    item_path(e, from, sizeof from);
    ksnprintf(to, sizeof to, "%s/%s", cwd, nn);
    ksnprintf(old, sizeof old, "%s", e->d.name);
    int16_t px = e->px, py = e->py;
    for (const char *c = nn; *c; c++)
        if (*c == '/' || *c == ':') {
            set_msg(C_ERROR, "A name can't contain \"/\" or \":\".%s%s", "", "");
            return;
        }
    int r = vfs_rename(from, to);
    if (r == E_EXIST) {
        set_msg(C_ERROR, "The name \"%s\" is already taken. Please choose another.%s", nn, "");
        return;
    }
    if (r) {
        set_msg(C_ERROR, "Can't rename \"%s\": %s", old, vfs_strerror(r));
        return;
    }
    iconpos_moved(from, to);
    if (view == FILES_ICONS)
        iconpos_set(to, px, py);                /* it stays where it is */
    save_positions();
    reload();
    select_named(nn);
}

/* Finish the edit: rename if `keep` and the name changed. */
void files_rename_end(bool keep)
{
    if (!ren_te) {
        ren_at = 0;
        ren_start = false;
        return;
    }
    char mr[256], name[VFS_MAX_NAME];
    Handle h = TEGetText(ren_te);
    int n = h ? (int)GetHandleSize(h) : 0;
    n = MIN(n, (int)sizeof mr - 1);
    if (n)
        memcpy(mr, G(deref(h)), (size_t)n);
    mr[n] = 0;
    int idx = ren_idx;
    ren_drop();
    macroman_to_utf8((const uint8_t *)mr, n, name, sizeof name);
    if (!keep || idx < 0 || idx >= nents || !name[0] || !strcmp(name, ents[idx].d.name))
        return;
    rename_item(idx, name);
}

/* Return: start editing the selection's name, or finish. */
bool files_rename_begin(void)
{
    if (ren_te) {
        files_rename_end(true);
        return true;
    }
    if (!files_has_selection())
        return false;
    if (!can_rename(sel)) {
        set_msg(C_SHADOW, "\"%s\" can't be renamed: %s", ents[sel].d.name, vfs_strerror(E_RDONLY));
        return true;
    }
    ren_idx = sel;
    ren_start = true;
    return true;
}

/* A key while editing (the window's port is set). True: redraw. */
bool files_rename_key(uint8_t c)
{
    if (!ren_te)
        return false;
    if (c == '\r' || c == 0x03) {
        files_rename_end(true);
        return true;
    }
    if (c == 0x1b) {
        files_rename_end(false);
        return true;
    }
    int len = (int)GetHandleSize(TEGetText(ren_te));
    if (c >= 0x20 && c != 0x7f && len >= 250)
        return false;
    ren_clip(true);
    TEKey(c, ren_te);
    ren_clip(false);
    return true;                                /* the box may have grown or shrunk */
}

/* A click while editing: in the box it goes to TextEdit (true); anywhere
 * else the edit is finished first (false: handle the click as usual). */
bool files_rename_click(int x, int y, bool shift)
{
    if (!ren_te)
        return false;
    Rect v = ren_view();
    if (x >= v.left && x < v.right && y >= v.top && y < v.bottom) {
        ren_clip(true);
        TEClick((Point){ (int16_t)y, (int16_t)x }, shift, ren_te);
        ren_clip(false);
        return true;
    }
    files_rename_end(true);
    return false;
}

/* Between events (the window's port is set). True: redraw. */
bool files_rename_idle(uint32_t now)
{
    if (ren_te) {
        ren_clip(true);
        TEIdle(ren_te);
        ren_clip(false);
        return false;
    }
    if (ren_at && (int32_t)(now - ren_at) >= 0) {
        ren_at = 0;
        if (ren_idx == sel && can_rename(ren_idx)) {
            ren_start = true;
            return true;
        }
    }
    return false;
}

enum win_kind files_click(rect_t r, int x, int y, uint32_t when)
{
    struct layout L;
    layout(r, &L);
    int hit = hit_item(&L, x, y);
    bool dbl = hit != SEL_NOTHING && hit == last_hit && when - last_when <= GetDblTime();
    /* a second, slower click on the selected item's name: rename it,
     * once it is clear that no double-click follows */
    ren_at = 0;
    if (!dbl && hit >= 0 && hit == sel && on_name(&L, hit, x, y) && can_rename(hit)) {
        ren_at = when + GetDblTime();
        ren_idx = hit;
    }
    last_hit = dbl ? SEL_NOTHING : hit;
    last_when = when;
    msg[0] = 0;
    sel = hit;
    if (dbl)
        return open_item(hit);
    return WIN_FILES;
}

int files_new_folder(const char *name)
{
    char path[sizeof cwd + 260];
    ksnprintf(path, sizeof path, "%s/%s", cwd, name);
    int r = vfs_mkdir(path);
    reload();
    if (r)
        set_msg(C_ERROR, "Couldn't create \"%s\": %s", name, vfs_strerror(r));
    else
        set_msg(C_BLACK, "Created \"%s\".%s", name, "");
    kprintf("files: new folder %s: %s\n", path, r ? vfs_strerror(r) : "ok");
    return r;
}

/* ---- scrolling ---- */
rect_t files_scroll_rect(rect_t r)
{
    struct layout L;
    layout(r, &L);
    return L.scroll;
}

void files_scroll_info(rect_t r, int *t, int *max_top, int *page)
{
    struct layout L;
    layout(r, &L);
    *t = top;
    *max_top = MAX(0, total_rows() - L.nrows);
    *page = MAX(1, L.nrows - 1);
}

void files_set_top(int t) { top = MAX(0, MIN(t, total_rows() - 1)); }

/* ---- viewers --------------------------------------------------------------------- */
static char vpath[512];
static char *vtext;
static uint32_t vlen;
static int vline;              /* first line shown */
static uint32_t *vpic;
static int vpw, vph;
static char vmsg[100];

const char *viewer_title(void)
{
    const char *t = vpath;
    for (const char *s = vpath; *s; s++)
        if (*s == '/')
            t = s + 1;
    return t;
}

void viewer_close(void)
{
    kfree(vtext);
    kfree(vpic);
    vtext = NULL;
    vpic = NULL;
    vmsg[0] = 0;
}

static int open_text(const char *path)
{
    viewer_close();
    int r = vfs_read_file(path, (void **)&vtext, &vlen, 256 * 1024);
    if (r)
        return r;
    ksnprintf(vpath, sizeof vpath, "%s", path);
    vline = 0;
    return 0;
}

/* Iterate over wrapped lines: returns the offset of the next line start,
 * and the [s, e) span of this one. */
static uint32_t wrap_next(uint32_t p, int cols, uint32_t *s, uint32_t *e)
{
    *s = p;
    int col = 0;
    uint32_t last_space = 0;
    while (p < vlen && vtext[p] != '\n' && vtext[p] != '\r') {
        if (vtext[p] == ' ')
            last_space = p;
        if ((vtext[p] & 0xC0) != 0x80)  /* count UTF-8 sequences once */
            col++;
        if (col > cols) {
            if (last_space > *s) {
                *e = last_space;
                return last_space + 1;
            }
            *e = p;
            return p;
        }
        p++;
    }
    *e = p;
    if (p < vlen && vtext[p] == '\r' && p + 1 < vlen && vtext[p + 1] == '\n')
        p++;                              /* CR LF: one line end (CR alone: Mac text) */
    return p < vlen ? p + 1 : p;
}

static void text_geometry(rect_t r, rect_t *c, int *cols, int *rows)
{
    *c = window_content(r);
    enum ui_face old = ui_select_face(UI_FACE_MONO);    /* 7 pixels wide, like the built-in font */
    *cols = (c->w - 24 - 15) / 7;           /* 15: the scroll bar */
    *rows = (c->h - 30) / (ui_font_height() + 2);
    ui_select_face(old);
}

static int count_lines(int cols)
{
    int n = 0;
    uint32_t p = 0, s, e;
    while (p < vlen) {
        p = wrap_next(p, cols, &s, &e);
        n++;
    }
    return n;
}

void viewer_draw_text(rect_t r)
{
    rect_t c;
    int cols, rows;
    const char *t = vpath;
    for (const char *s = vpath; *s; s++)
        if (*s == '/')
            t = s + 1;
    draw_window_frame(r, t);
    if (!vtext)
        return;
    text_geometry(r, &c, &cols, &rows);
    char line[160];
    uint32_t p = 0, s, e;
    enum ui_face old = ui_select_face(UI_FACE_MONO);
    int ln = 0, lh = ui_font_height() + 2;
    while (p < vlen && ln < vline + rows) {
        p = wrap_next(p, cols, &s, &e);
        if (ln >= vline) {
            int k = 0;
            for (uint32_t i = s; i < e && k < (int)sizeof line - 4; i++) {
                unsigned char ch = (unsigned char)vtext[i];
                if (ch == '\t' || ch == '\r') ch = ' ';
                line[k++] = (char)ch;    /* UTF-8: ui_text converts it to the font's Mac Roman */
            }
            line[k] = 0;
            ui_text(c.x + 12, c.y + 8 + (ln - vline) * lh, line, C_BLACK);
        }
        ln++;
    }
    ui_select_face(old);
    int total = count_lines(cols);
    char st[100];
    ksnprintf(st, sizeof st, "%u bytes   lines %d-%d of %d", vlen, total ? vline + 1 : 0,
              MIN(vline + rows, total), total);
    ui_fill(R(c.x, c.y + c.h - 18, c.w, 18), C_PLAT_LT);
    ui_hline(c.x, c.y + c.h - 18, c.w, C_PLAT_DK);
    ui_text(c.x + 8, c.y + c.h - 15, st, C_SHADOW);
}

rect_t viewer_scroll_rect(rect_t r)
{
    rect_t c = window_content(r);
    return R(c.x + c.w - 15, c.y - 1, 16, c.h - 18 + 2);
}

void viewer_scroll_info(rect_t r, int *t, int *max_top, int *page)
{
    rect_t c;
    int cols, rows;
    text_geometry(r, &c, &cols, &rows);
    *t = vline;
    *max_top = vtext ? MAX(0, count_lines(cols) - rows) : 0;
    *page = MAX(1, rows - 1);
}

void viewer_set_line(int line) { vline = MAX(0, line); }

static int open_picture(const char *path)
{
    viewer_close();
    uint8_t *data;
    uint32_t len;
    int r = vfs_read_file(path, (void **)&data, &len, 32 * 1024 * 1024);
    if (r)
        return r;
    r = bmp_decode(data, len, &vpic, &vpw, &vph);
    kfree(data);
    if (r)
        return r;
    ksnprintf(vpath, sizeof vpath, "%s", path);
    return 0;
}

static rect_t use_button(rect_t c) { return R(c.x + c.w - 190, c.y + c.h - 30, 180, 22); }

void viewer_draw_picture(rect_t r)
{
    const char *t = vpath;
    for (const char *s = vpath; *s; s++)
        if (*s == '/')
            t = s + 1;
    draw_window_frame(r, t);
    rect_t c = window_content(r);
    if (!vpic)
        return;
    int aw = c.w - 20, ah = c.h - 50;
    /* Fit inside the area, never enlarge; nearest-neighbour scaling. */
    int sw = vpw, sh = vph;
    if (sw > aw) { sh = sh * aw / sw; sw = aw; }
    if (sh > ah) { sw = sw * ah / sh; sh = ah; }
    sw = MAX(sw, 1);
    sh = MAX(sh, 1);
    int ox = c.x + (c.w - sw) / 2, oy = c.y + 10 + (ah - sh) / 2;
    uint32_t *row = kmalloc((size_t)sw * 4);
    if (row) {
        for (int y = 0; y < sh; y++) {
            const uint32_t *src = vpic + (size_t)(y * vph / sh) * (size_t)vpw;
            for (int x = 0; x < sw; x++)
                row[x] = src[x * vpw / sw];
            ui_blit(ox, oy + y, sw, 1, row, sw);
        }
        kfree(row);
    }
    ui_frame(R(ox - 1, oy - 1, sw + 2, sh + 2), C_SHADOW);
    char l[100];
    ksnprintf(l, sizeof l, "%d x %d pixels%s", vpw, vph, sw != vpw ? " (reduced to fit)" : "");
    ui_text(c.x + 10, c.y + c.h - 25, vmsg[0] ? vmsg : l, vmsg[0] ? C_BLACK : C_SHADOW);
    ui_button(use_button(c), "Use as Desktop Picture", false);
}

enum win_kind viewer_click_picture(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    if (vpic && rect_contains(use_button(c), x, y)) {
        const char *m;
        appearance_set_picture(vpath, &m);
        ksnprintf(vmsg, sizeof vmsg, "%s", m);
        return WIN_DESKSET;             /* the desktop may have changed */
    }
    return WIN_PICTURE;
}
