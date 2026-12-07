/*
 * The Finder's windows (a first version) and simple text and picture
 * viewers, on top of the VFS.
 *
 * A window shows a folder as icons or as a list (View menu). As in the
 * Finder, a click selects an item and a double-click (or File > Open)
 * opens it: a folder opens in place, a text file in the text viewer, a
 * BMP in the picture viewer, a disk image is mounted. "/" lists the
 * mounted volumes; the first item, "..", goes up.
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
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "vfs.h"
#include "toolbox/resource.h"
#include "toolbox/icons.h"
#include "toolbox/desktopdb.h"
#include "toolbox/eventmgr.h"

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
};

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

static void reload(void)
{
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
}

void files_open(const char *path)
{
    ksnprintf(cwd, sizeof cwd, "%s", path);
    msg[0] = 0;
    const char *v = settings_get("finder.view", "icons");
    view = !icmp(v, "list") ? FILES_LIST : FILES_ICONS;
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
        L->nrows = MAX(1, (L->status_y - L->row_y) / CELL_H);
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

static int total_rows(void) { return (nitems() + cols - 1) / cols; }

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

static void draw_icons(const struct layout *L)
{
    int total = nitems();
    for (int item = top * L->cols; item < total && item < (top + L->nrows) * L->cols; item++) {
        int idx = item_index(item), row = item / L->cols - top, col = item % L->cols;
        int x = L->c.x + 4 + col * CELL_W, y = L->row_y + row * CELL_H;
        bool on = idx == sel;
        draw_icon(x + (CELL_W - ICON_SIZE) / 2, y, icon_of(idx), on);
        const char *name = idx == UP_ITEM ? up_label() : ents[idx].d.name;
        /* the name, centred, clipped to the cell */
        int w = MIN(ui_text_width(name), CELL_W - 6), tx = x + (CELL_W - w) / 2, ty = y + ICON_SIZE + 3;
        if (on)
            ui_fill(R(tx - 2, ty - 1, w + 4, ui_font_height() + 1), C_BLACK);
        ui_text_clipped(tx, ty, name, CELL_W - 6, on ? 0xffffff : idx == UP_ITEM ? C_SHADOW : C_BLACK);
    }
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
    default:
        mac_file_info(e, path);
        return WIN_FILES;
    }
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
        int col = (x - L->c.x - 4) / CELL_W, row = (y - L->row_y) / CELL_H;
        if (x < L->c.x + 4 || col >= L->cols || row >= L->nrows)
            return SEL_NOTHING;
        /* the icon and its name, not the whole cell */
        int cx = x - (L->c.x + 4 + col * CELL_W), cy = y - (L->row_y + row * CELL_H);
        if (cy > ICON_SIZE + 3 + ui_font_height() || (cy < ICON_SIZE + 2 && (cx < (CELL_W - ICON_SIZE) / 2 ||
                                                                          cx >= (CELL_W + ICON_SIZE) / 2)))
            return SEL_NOTHING;
        item = (top + row) * L->cols + col;
    }
    return item < nitems() ? item_index(item) : SEL_NOTHING;
}

enum win_kind files_click(rect_t r, int x, int y, uint32_t when)
{
    struct layout L;
    layout(r, &L);
    int hit = hit_item(&L, x, y);
    bool dbl = hit != SEL_NOTHING && hit == last_hit && when - last_when <= GetDblTime();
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
