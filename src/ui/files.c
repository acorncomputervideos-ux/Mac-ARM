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
#include "ui/zoom.h"
#include "ui/busy.h"
#include "ui/wm.h"
#include "ui/bigicon.h"
#include "ui/uidraw.h"
#include "gfx/image.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "vfs.h"
#include "sdhci.h"
#include "storage.h"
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
#include "toolbox/scrap.h"
#include "toolbox/sound.h"
#include "macroman.h"
#include "ui/iconpos.h"
#include "ui/drawers.h"
#include "mac68k/mac68k.h"

#define MAX_ENTS 256
#define ROW_H 18
#define CELL_W 96
#define ICON icon_side()
#define CELL_H (76 + (ICON - 32))            /* an icon and a name of up to two lines */

/* An item: a file or folder, or at "/" a volume (vol >= 0). */
struct ent {
    struct vfs_dirent d;
    int vol;
    int16_t icon;                   /* generic icon family */
    struct icon32 *own;             /* or its own icon (custom or from a bundle) */
    int16_t px, py;                 /* icon view: the icon's top-left, in the folder's coordinates */
    uint8_t placed;                 /* PLACE_AUTO, PLACE_DISK or PLACE_USER */
    bool on;                        /* selected (R1d: any number of items can be) */
};
enum { PLACE_AUTO, PLACE_DISK, PLACE_USER };

static struct ent *ents;
static int nents, top;
static bool truncated;
static char cwd[512];
static char msg[100];
static color_t msg_col;
static int list_err;
static TEHandle ren_te;                      /* a name being edited (below) */
#define UP_ITEM (-1)
#define SEL_NOTHING (-2)

static enum files_view view = FILES_ICONS;
/* The selection: every item whose `on` is set, and `sel`, the one clicked
 * last (an index, UP_ITEM, which is only ever selected alone, or
 * SEL_NOTHING). */
static int sel = SEL_NOTHING;
static int last_hit = SEL_NOTHING;
static uint32_t last_when;
static int cols = 1;                         /* icon view: columns at the last layout */
static int placed_cols = -1;                 /* the columns the automatic places were found for */
static int16_t up_px, up_py;                 /* "Enclosing Folder": the grid's first place */
#define STEP 10                              /* icon view: pixels per scroll step */
#define CELL_X ((CELL_W - ICON_SIZE) / 2)    /* the icon within its cell (a larger one starts further left) */

/* ---- helpers ------------------------------------------------------------- */
static bool is_on(int idx) { return idx >= 0 ? ents[idx].on : idx == UP_ITEM && sel == UP_ITEM; }

static int npicked(void)
{
    int n = 0;
    for (int i = 0; i < nents; i++)
        n += ents[i].on;
    return n;
}

static void select_only(int idx)
{
    for (int i = 0; i < nents; i++)
        ents[i].on = false;
    sel = idx;
    if (idx >= 0)
        ents[idx].on = true;
}

static char lc(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static int icmp(const char *a, const char *b)
{
    while (*a && lc(*a) == lc(*b))
        a++, b++;
    return (unsigned char)lc(*a) - (unsigned char)lc(*b);
}

/* The name the Finder shows: without such an extension. */
static const char *shown(const struct vfs_dirent *d);
const char *files_shown_name(const struct vfs_dirent *d) { return shown(d); }
static const char *shown(const struct vfs_dirent *d)
{
    static char ring[4][VFS_MAX_NAME];
    static int at;
    int k = vfs_wrap_ext_len(d);
    if (!k)
        return d->name;
    char *b = ring[at++ & 3];
    size_t n = strlen(d->name) - (size_t)k;
    memcpy(b, d->name, n);                      /* shorter than d->name, so it fits */
    b[n] = 0;
    return b;
}

static bool has_ext(const char *name, const char *ext)
{
    const char *dot = NULL;
    for (const char *s = name; *s; s++)
        if (*s == '.')
            dot = s;
    return dot && !icmp(dot + 1, ext);
}

enum kind { K_VOLUME, K_FOLDER, K_TEXT, K_PICTURE, K_KERNEL, K_IMAGE, K_APP, K_LIBRARY, K_OTHER };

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
    if (d->type == FOURCC('s', 'h', 'l', 'b'))            /* a PowerPC shared library (9f) */
        return K_LIBRARY;
    if (d->type == FOURCC('d', 'I', 'm', 'g') || d->type == FOURCC('r', 'o', 'h', 'd'))
        return K_IMAGE;
    static const char *const text[] = { "txt", "md", "cfg", "ini", "log", "text", "dts", "c", "h", "py" };
    for (unsigned i = 0; i < ARRAY_SIZE(text); i++)
        if (has_ext(d->name, text[i]))
            return K_TEXT;
    if (d->type == FOURCC('J', 'P', 'E', 'G') || has_ext(d->name, "bmp") || has_ext(d->name, "jpg") ||
        has_ext(d->name, "jpeg") || has_ext(d->name, "png") || has_ext(d->name, "gif") ||
        has_ext(d->name, "webp") || has_ext(d->name, "svg"))
        return K_PICTURE;
    if (has_ext(d->name, "elf") || (has_ext(d->name, "img") && !memcmp(d->name, "kernel", 6)))
        return K_KERNEL;
    static const char *const image[] = { "img", "dsk", "image", "hfs", "toast", "iso", "dmg", "dc42", "diskcopy42" };
    for (unsigned i = 0; i < ARRAY_SIZE(image); i++)
        if (has_ext(d->name, image[i]))
            return K_IMAGE;
    return K_OTHER;
}

static const char *const kind_names[] = { "Volume", "Folder", "Text document", "Picture", "Kernel image",
                                          "Disk image", "Application", "Shared library",
                                          "Document" };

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

static bool batching;                        /* an operation on several items: keep the first error */

/* What went wrong is told in an alert, which the desktop puts up as soon as
 * the operation is over (files_take_alert); the strip under the title says the rest. */
static char alert_msg[240];
static bool alert_mild;                     /* nothing failed: a note, not a stop sign */

static void set_msg(color_t c, const char *fmt, const char *a, const char *b)
{
    if (batching && msg_col == C_ERROR)
        return;
    msg_col = c;
    if (c == C_ERROR) {
        ksnprintf(alert_msg, sizeof alert_msg, fmt, a, b);
        kprintf("files: alert: %s\n", alert_msg);
        alert_mild = false;
        msg[0] = 0;
    } else {
        ksnprintf(msg, sizeof msg, fmt, a, b);
    }
}

bool files_take_alert(char *out, int cap, bool *mild)
{
    if (!alert_msg[0])
        return false;
    ksnprintf(out, (size_t)cap, "%s", alert_msg);
    *mild = alert_mild;
    alert_msg[0] = 0;
    return true;
}

#define E_PACKED (-9001)        /* only here: a Mac file inside another file */

/* An error as the end of "...can't be copied, because", and what to do. */
static const char *because(int err)
{
    switch (err) {
    case E_NOENT:    return "it could not be found.";
    case E_IO:       return "the disk could not be read or written. Copy anything important to another disk.";
    case E_RDONLY:   return "the disk is locked.";
    case E_NOSPC:    return "there is not enough room on the disk. Empty the Bin or remove items you don't need, then try again.";
    case E_EXIST:    return "there is already an item with that name.";
    case E_NOTEMPTY: return "the folder is not empty.";
    case E_INVAL:    return "the disk can't use that name.";
    case E_NOMEM:    return "there is not enough memory. Quit a program you aren't using, then try again.";
    case E_BADFS:    return "Ninefold can't read that kind of disk.";
    case E_TIMEOUT:  return "the disk did not answer.";
    case E_NOMEDIUM: return "there is no card.";
    case E_RANGE:    return "it is larger than this kind of disk can hold in one file (4 GB).";
    case E_XDEV:     return "it is on another disk.";
    case E_BUSY:     return "it is in use. Quit the program that has it open, then try again.";
    case E_NODEV:    return "the disk was removed.";
    case E_ISDIR:    return "it is a folder.";
    case E_NOTDIR:   return "one of the folders it is in could not be found.";
    case E_PACKED:   return "it is packed for sending. Unpack it first.";
    default:         return "of an unexpected error.";
    }
}

/* fail("\"%s\" can't be copied", name, err) */
static void fail(const char *fmt, const char *name, int err)
{
    char what[200];
    ksnprintf(what, sizeof what, fmt, name);
    set_msg(C_ERROR, "%s, because %s", what, because(err));
}

/* ---- icons -------------------------------------------------------------------- */
enum { IC_TEXT = 9000, IC_PICTURE, IC_DISK_IMAGE, IC_SD_CARD, IC_UP, IC_KERNEL, IC_USB = 9008, IC_LIBRARY };

static const int16_t generic_ids[] = {
    kGenericDocumentIconResource, kGenericFolderIconResource, kGenericApplicationIconResource,
    kGenericHardDiskIconResource, IC_TEXT, IC_PICTURE, IC_DISK_IMAGE, IC_SD_CARD, IC_UP, IC_KERNEL, IC_USB, IC_LIBRARY,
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
        switch (storage_disk_kind(e->vol)) {
        case DISK_USB:   return IC_USB;
        case DISK_IMAGE: return kGenericHardDiskIconResource;
        default:         return vfs_volume(e->vol) && vfs_volume(e->vol)->kind == VFS_FAT ? IC_SD_CARD
                                                                                         : kGenericHardDiskIconResource;
        }
    }
    case K_FOLDER:  return kGenericFolderIconResource;
    case K_TEXT:    return IC_TEXT;
    case K_PICTURE: return IC_PICTURE;
    case K_KERNEL:  return IC_KERNEL;
    case K_IMAGE:   return IC_DISK_IMAGE;
    case K_APP:     return kGenericApplicationIconResource;
    case K_LIBRARY: return IC_LIBRARY;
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
        ic->app = kind_of(e) == K_APP;
    } else {
        kfree(ic);
    }
}

/* ---- aliases (0.72; docs/DESKTOP.md) ----
 * An alias is a small file of Ninefold's own: Finder type 'NfAl', creator
 * 'NfFn', and in its data fork the line "Ninefold alias" and then the
 * full path of its original. (It is not the Alias Manager's 'alis'
 * record: Ninefold's aliases find their original by path only.) Its icon
 * is its original's, with an arrow in the corner. */
#define ALIAS_TYPE FOURCC('N', 'f', 'A', 'l')
#define ALIAS_CREATOR FOURCC('N', 'f', 'F', 'n')
static const char alias_magic[] = "Ninefold alias\n";

bool files_is_alias(const struct vfs_dirent *d) { return !d->dir && d->type == ALIAS_TYPE; }

bool files_alias_target(const char *path, char *out, int cap)
{
    void *buf;
    uint32_t len;
    if (vfs_read_file(path, &buf, &len, 1100))
        return false;
    const char *s = buf;
    size_t m = sizeof alias_magic - 1;
    bool ok = len > m && !memcmp(s, alias_magic, m) && s[m] == '/';
    if (ok) {
        int n = 0;
        for (const char *c = s + m; *c && *c != '\n' && n < cap - 1; c++)
            out[n++] = *c;
        out[n] = 0;
        struct vfs_dirent st;
        static const char was[] = "/Applications/Web Browser";  /* its name until 2.1 */
        int w = (int)sizeof was - 1;
        if (n >= w && !strcmp(out + n - w, was) && vfs_stat(out, &st))
            ksnprintf(out + n - w, (size_t)(cap - n + w), "/Applications/Ninefold Navigator");
    }
    kfree(buf);
    return ok;
}

/* The arrow in the bottom left corner that marks an alias's icon */
static void alias_badge(struct icon32 *ic)
{
    static const char *const art[] = {
        "###########",
        "#.........#",
        "#...#####.#",
        "#.....###.#",
        "#....#.##.#",
        "#...#...#.#",
        "#..#......#",
        "#.#.......#",
        "#.........#",
        "###########",
    };
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 11; x++)
            ic->px[(ICON_SIZE - 10 + y) * ICON_SIZE + x] = art[y][x] == '#' ? 0x202020 : 0xffffff;
    ic->alias = true;
    ic->has_sm = false;                         /* the small icon is this one halved, arrow and all */
}

static bool icon_for_path(const char *path, struct icon32 *out, int depth);

/* An alias's icon: its original's (else a document's), with the arrow */
static void alias_icon(const char *path, struct icon32 *out, int depth)
{
    char target[sizeof cwd + 260];
    const struct icon32 *g = generic_icon(kGenericDocumentIconResource);
    if (!(depth < 4 && files_alias_target(path, target, sizeof target) && icon_for_path(target, out, depth + 1))) {
        if (g)
            *out = *g;
        else
            memset(out, 0xff, sizeof *out), out->label = 0, out->has_sm = out->app = out->alias = false;
    }
    alias_badge(out);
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
    /* a shared library isn't opened by the application that made it */
    return e->vol < 0 && !e->d.dir && e->d.creator && kind_of(e) != K_APP && kind_of(e) != K_LIBRARY &&
           e->d.type != ALIAS_TYPE;
}

/* Which program opens a file that says nothing of who made it, by its name:
 * pictures in Lightbox, .zip archives in Unpacker (0.81); .box: Shoebox;
 * .csv: Ledger (0.94); .rtf: Foolscap (0.95); .pdf: Galley (0.96); .oom: Oompah, and
 * music: Jukebox (0.99); .nim: Nimby (0.991); .dfm:
 * Dunfermline Manager (0.992); .dkt: Death Keeps Time (0.993);
 * .nfapp: Installer (1.0); films: Fleapit (2.2). 0: none;
 * *type: the type its icon goes by. */
static uint32_t opener(const struct ent *e, uint32_t *type)
{
    static const struct { char ext[8]; uint32_t with, type; } by[] = {
        { "torrent", FOURCC('N', 'f', 'M', 'p'), FOURCC('N', 'f', 'T', 'R') },
        { "nfapp", FOURCC('N', 'f', 'I', 'n'), FOURCC('N', 'f', 'P', 'K') },
        { "zip", FOURCC('N', 'f', 'Z', 'p'), FOURCC('Z', 'I', 'P', ' ') }, { "rtf", FOURCC('N', 'f', 'F', 'c'), FOURCC('R', 'T', 'F', ' ') },
        { "pdf", FOURCC('N', 'f', 'G', 'y'), FOURCC('P', 'D', 'F', ' ') }, { "csv", FOURCC('N', 'f', 'L', 'g'), FOURCC('N', 'f', 'L', 'D') },
        { "box", FOURCC('N', 'f', 'S', 'b'), FOURCC('N', 'f', 'S', 'B') }, { "nim", FOURCC('N', 'f', 'N', 'i'), FOURCC('N', 'f', 'N', 'T') }, { "dfm", FOURCC('N', 'f', 'D', 'f'), FOURCC('N', 'f', 'D', 'S') },
        { "dkt", FOURCC('N', 'f', 'T', 'k'), FOURCC('N', 'f', 'T', 'S') },
        { "oom", FOURCC('N', 'f', 'O', 'm'), FOURCC('N', 'f', 'O', 'T') },
        { "mp3", FOURCC('N', 'f', 'J', 'b'), FOURCC('M', 'P', 'G', '3') }, { "wav", FOURCC('N', 'f', 'J', 'b'), FOURCC('M', 'P', 'G', '3') },
        { "mp4", FOURCC('N', 'f', 'F', 'p'), FOURCC('N', 'f', 'F', 'M') }, { "m4v", FOURCC('N', 'f', 'F', 'p'), FOURCC('N', 'f', 'F', 'M') },
        { "mov", FOURCC('N', 'f', 'F', 'p'), FOURCC('N', 'f', 'F', 'M') }, { "mkv", FOURCC('N', 'f', 'F', 'p'), FOURCC('N', 'f', 'F', 'M') },
    };
    *type = 0;
    if (e->d.dir || e->vol >= 0)
        return 0;
    if (kind_of(e) == K_PICTURE)
        return FOURCC('N', 'f', 'L', 'x');
    for (unsigned i = 0; i < ARRAY_SIZE(by); i++)
        if (has_ext(e->d.name, by[i].ext)) {
            *type = by[i].type;
            return by[i].with;
        }
    return 0;
}
static bool document_icon(const struct ent *e, int vol, struct icon32 *ic)
{
    uint32_t type, with = opener(e, &type);
    if (is_document(e) && dt_get_icon(e->d.creator, e->d.type, vol, ic))
        return true;
    return with && type && !files_is_alias(&e->d) && dt_get_icon(with, type, vol, ic);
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
        if (e->own || e->d.dir || e->vol >= 0)
            continue;
        if (!ic && !(ic = kmalloc(sizeof *ic)))
            break;
        if (document_icon(e, vol, ic)) {
            e->own = ic;
            ic = NULL;
            changed = true;
        }
    }
    kfree(ic);
    icons_gen = dt_generation();
    return changed;
}

/* A program's icon, from the desktop database. False: it doesn't know it. */
static bool appl_icon(const char *path, struct ent *e)
{
    const struct icon32 *ic;
    if (!dt_appl_icon(path, &e->d, &ic))
        return false;
    kfree(e->own);
    e->own = ic ? kmalloc(sizeof *ic) : NULL;
    if (e->own)
        *e->own = *ic;
    return true;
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
        if (e->vol < 0 && files_is_alias(&e->d)) {
            struct icon32 *ic = kmalloc(sizeof *ic);
            if (ic) {
                item_path(e, path, sizeof cwd + 260);
                alias_icon(path, ic, 0);
                kfree(e->own);
                e->own = ic;
            }
            continue;
        }
        if (e->vol >= 0 || e->d.dir || !e->d.rsrc_size)
            continue;
        bool custom = e->d.finder_flags & kHasCustomIcon, app = kind_of(e) == K_APP;
        if (!custom && !app)
            continue;
        item_path(e, path, sizeof cwd + 260);
        if (app && appl_icon(path, e))      /* the database learns it now, before its scan gets here */
            continue;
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

/* Finder labels (0.72; docs/DESKTOP.md): the colour index lives in the
 * Finder flags' colour bits 1-3, as on the Macintosh. */
#define LABEL_MASK 0x000E
static const uint32_t label_rgb[8] = { 0, 0xE03030, 0xF08020, 0xE8C820, 0x30A040, 0x3070E0, 0x9040C0, 0x8C8C8C };
static void label_icon(struct icon32 *ic, const struct ent *e, int lab)
{
    (e->d.dir && !e->own ? icon_colour : icon_tint)(ic, label_rgb[lab]);
}

/* The icon the Files window would show for the item at `path` (0.69: for
 * the desktop's own items): its custom or application icon, its
 * application's document icon, else the generic one. */
static bool icon_for_path(const char *path, struct icon32 *out, int depth)
{
    struct vfs_dirent d;
    if (vfs_stat(path, &d))
        return false;
    if (files_is_alias(&d)) {
        alias_icon(path, out, depth);
        return true;
    }
    return files_icon_for(path, &d, out);
}

bool files_icon_for(const char *path, const struct vfs_dirent *d, struct icon32 *out)
{
    if (files_is_alias(d)) {
        alias_icon(path, out, 0);
        return true;
    }
    struct ent e;
    memset(&e, 0, sizeof e);
    e.d = *d;
    e.vol = -1;
    e.icon = generic_for(&e);
    bool app = !d->dir && kind_of(&e) == K_APP, custom = !d->dir && (d->finder_flags & kHasCustomIcon);
    if (d->rsrc_size && (app || custom)) {
        int16_t saved = CurResFile(), ref = app && appl_icon(path, &e) ? -1 : OpenResFilePath(path);
        if (ref >= 0) {
            take_family(&e, custom ? kCustomIconResource : icon_bundle_id(FOURCC('A', 'P', 'P', 'L'), NULL));
            CloseResFile(ref);
        }
        UseResFile(saved);
    }
    if (!e.own && !d->dir) {
        struct vfs_volume *v;
        const char *rel;
        int vol = -1;
        if (!vfs_resolve(path, &v, &rel))
            for (int i = 0; i < vfs_volume_count(); i++)
                if (vfs_volume(i) == v)
                    vol = i;
        struct icon32 *ic = kmalloc(sizeof *ic);
        if (ic && document_icon(&e, vol, ic))
            e.own = ic;
        else
            kfree(ic);
    }
    const struct icon32 *src = e.own ? e.own : generic_icon(e.icon);
    if (src)
        *out = *src;
    if (src && d->finder_flags & LABEL_MASK)
        label_icon(out, &e, (d->finder_flags & LABEL_MASK) >> 1);
    kfree(e.own);
    return src != NULL;
}

bool files_desktop_changed(void)
{
    if (dt_generation() == icons_gen)
        return false;
    uint32_t type;
    /* An application may have gone: start again from the generic icons. */
    for (int i = 0; i < nents; i++)
        if (ents[i].own && (is_document(&ents[i]) || opener(&ents[i], &type)) && !(ents[i].d.finder_flags & kHasCustomIcon)) {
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
    const struct icon32 *ic = ents[idx].own ? ents[idx].own : generic_icon(ents[idx].icon);
    int lab = (ents[idx].d.finder_flags & LABEL_MASK) >> 1;
    if (!lab || !ic)
        return ic;
    static struct icon32 tinted;                /* the caller draws it straight away */
    tinted = *ic;
    label_icon(&tinted, &ents[idx], lab);
    return &tinted;
}

static void draw_icon(int x, int y, const struct icon32 *ic, bool selected)
{
    if (!ic)
        return;
    ui_blit_keyed(x, y, ICON, ICON, icon_face(ic, selected), ICON);
}

/* The list view's small icon: the family's own, else the large one at
 * half size. */
static void draw_small_icon(int x, int y, const struct icon32 *ic, bool selected)
{
    if (!ic)
        return;
    static uint32_t px[16 * 16];
    icon_little(ic, px, selected);
    ui_blit_keyed(x, y, 16, 16, px, 16);
}

/* ---- listing --------------------------------------------------------------- */
/* Is `dir` the Desktop Folder, "/NAME/Desktop Folder" (0.69)? */
static bool is_desktop_folder(const char *dir)
{
    size_t n = strlen(dir), k = sizeof DESKTOP_FOLDER - 1;
    if (n <= k + 2 || strcmp(dir + n - k, DESKTOP_FOLDER) || dir[n - k - 1] != '/' || dir[0] != '/')
        return false;
    for (const char *c = dir + 1; c < dir + n - k - 1; c++)
        if (*c == '/')
            return false;
    return true;
}

/* Is the window showing a volume's top level ("/NAME")? */
static bool at_volume_root(void)
{
    if (cwd[0] != '/' || !cwd[1])
        return false;
    for (const char *c = cwd + 1; *c; c++)
        if (*c == '/')
            return false;
    return true;
}

static int collect(void *ctx, const struct vfs_dirent *d)
{
    (void)ctx;
    /* Hide dot-files (including macOS "._" and ".Spotlight" clutter) and
     * hidden/invisible items, as the Finder would. */
    if (d->name[0] == '.' || d->hidden)
        return 0;
    if (!strcmp(d->name, DESKTOP_FOLDER) && at_volume_root())
        return 0;                               /* its items are on the desktop (0.69) */
    if (nents >= MAX_ENTS) {
        truncated = true;
        return 1;
    }
    memset(&ents[nents], 0, sizeof ents[nents]);
    ents[nents].d = *d;
    ents[nents++].vol = -1;
    return 0;
}

/* The order items are listed in (View > Sort, or a click on a list
 * column's title): by name (folders first), by date (newest first), by
 * size (biggest first, folders last), by kind (then name). */
static enum files_sort sort_by = SORT_NAME;

static uint32_t date_key(const struct ent *e) { return (uint32_t)e->d.year << 16 | e->d.month << 8 | e->d.day; }

static bool before(const struct ent *a, const struct ent *b)
{
    if (a->vol >= 0 || b->vol >= 0)
        return a->vol < b->vol;                 /* volumes in mount order */
    switch (sort_by) {
    case SORT_DATE:
        if (date_key(a) != date_key(b))
            return date_key(a) > date_key(b);
        break;
    case SORT_SIZE: {
        if (a->d.dir != b->d.dir)
            return b->d.dir;
        uint64_t sa = a->d.size + a->d.rsrc_size, sb = b->d.size + b->d.rsrc_size;
        if (!a->d.dir && sa != sb)
            return sa > sb;
        break;
    }
    case SORT_KIND: {
        int c = icmp(kind_names[kind_of(a)], kind_names[kind_of(b)]);
        if (c)
            return c < 0;
        break;
    }
    default:
        if (a->d.dir != b->d.dir)
            return a->d.dir;
        break;
    }
    return icmp(shown(&a->d), shown(&b->d)) < 0;
}

static void sort_ents(void)
{
    static struct ent tmp;
    for (int i = 1; i < nents; i++) {           /* insertion: stable */
        tmp = ents[i];
        int j = i - 1;
        while (j >= 0 && before(&tmp, &ents[j])) {
            ents[j + 1] = ents[j];
            j--;
        }
        ents[j + 1] = tmp;
    }
}

static void save_positions(void);
/* View > by Name and so on, in a window of icons: all of them in that order
 * and no gaps, those that had been put somewhere by hand as well (2.2.2). */
void files_arrange(enum files_sort by)
{
    files_set_sort(by);
    if (view != FILES_ICONS || at_top() || !cwd[0])
        return;
    char path[sizeof cwd + 260];
    for (int i = 0; i < nents; i++) {
        item_path(&ents[i], path, sizeof path);
        iconpos_drop(path);
        ents[i].placed = PLACE_AUTO;
    }
    placed_cols = -1;
    save_positions();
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
    char was[VFS_MAX_NAME] = "";
    if (sel >= 0)
        ksnprintf(was, sizeof was, "%s", ents[sel].d.name);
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
    sort_ents();                                /* back to the window's order */
    for (int i = 0; was[0] && i < nents; i++)
        if (!strcmp(ents[i].d.name, was))
            sel = i;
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

static void places_find(void);
static void reload(void)
{
    ren_drop();
    if (!ents)
        ents = kzalloc(sizeof(struct ent) * MAX_ENTS);
    for (int i = 0; ents && i < nents; i++) {
        kfree(ents[i].own);
        ents[i].own = NULL;
    }
    places_find();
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
    sort_ents();
    assign_icons();
    load_positions();
}

void files_open(const char *path)
{
    ksnprintf(cwd, sizeof cwd, "%s", path);
    msg[0] = 0;
    const char *v = settings_get("finder.view", "icons");
    view = !icmp(v, "list") ? FILES_LIST : FILES_ICONS;
    const char *so = settings_get("finder.sort", "name");
    sort_by = !icmp(so, "date") ? SORT_DATE : !icmp(so, "size") ? SORT_SIZE : !icmp(so, "kind") ? SORT_KIND : SORT_NAME;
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
enum files_sort files_get_sort(void) { return sort_by; }

void files_set_sort(enum files_sort by)
{
    static const char *const names[] = { "name", "date", "size", "kind" };
    if (by == sort_by)
        return;
    sort_by = by;
    char was[VFS_MAX_NAME] = "";
    if (sel >= 0)
        ksnprintf(was, sizeof was, "%s", ents[sel].d.name);
    sort_ents();
    placed_cols = -1;                           /* icons without a place: in the new order */
    sel = was[0] ? SEL_NOTHING : sel;
    for (int i = 0; was[0] && i < nents; i++)
        if (!strcmp(ents[i].d.name, was))
            sel = i;
    settings_set("finder.sort", names[by]);
    settings_save();
}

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
    rect_t info;
    int hdr_y, row_y, nrows, status_y;
    int col_name, col_size, col_kind, col_date;
    int lw;                         /* list width, left of the scroll bar */
    int cols;                       /* icon view */
    rect_t scroll;                  /* the scroll bar (a Control Manager control) */
};

#define INFO_H 20

/* ---- the places down the side (2.0), in the looks that have them ---- */
#define SIDE_W 138
#define PLACE_H 22
enum { PLACES = 20 };
static struct place { char path[80], name[40]; int16_t icon; bool head; } place[PLACES];
static int nplaces;

static void places_find(void)
{
    static const char *const often[] = { "Applications", "Documents", "Music", "Pictures", "Games", "Downloads" };
    struct vfs_volume *v = vfs_volume(0);
    struct vfs_dirent d;
    nplaces = 0;
    if (!v)
        return;
    for (unsigned i = 0; i < ARRAY_SIZE(often); i++) {
        struct place *p = &place[nplaces];
        ksnprintf(p->path, sizeof p->path, "/%s/%s", v->name, often[i]);
        if (vfs_stat(p->path, &d) || !d.dir)
            continue;
        ksnprintf(p->name, sizeof p->name, "%s", often[i]);
        p->icon = kGenericFolderIconResource, p->head = false;
        nplaces++;
    }
    place[nplaces++] = (struct place){ "", "Disks", 0, true };
    for (int i = 0; i < vfs_volume_count() && nplaces < PLACES - 1; i++) {
        struct ent e = { .vol = i };
        struct place *p = &place[nplaces++];
        ksnprintf(p->path, sizeof p->path, "/%s", vfs_volume(i)->name);
        ksnprintf(p->name, sizeof p->name, "%s", vfs_volume(i)->name);
        p->icon = generic_for(&e), p->head = false;
    }
}
static bool has_side(rect_t c) { return PORCELAIN && c.w >= 400; }
static rect_t place_rect(rect_t c, int i) { return R(c.x + 6, c.y + 8 + i * PLACE_H, SIDE_W - 12, PLACE_H - 1); }
static void fitted(char *b, size_t cap, const char *s, int w)
{
    ksnprintf(b, cap, "%s", s);
    for (size_t n = strlen(b); n > 4 && ui_text_width(b) > w; n--)
        memcpy(b + n - 4, "...", 4);
}
static void draw_places(rect_t c)
{
    ui_fill(R(c.x, c.y, SIDE_W - 1, c.h), C_PLAT);
    ui_fill(R(c.x + SIDE_W - 1, c.y, 1, c.h), 0xe0e1ec);
    for (int i = 0; i < nplaces; i++) {
        rect_t r = place_rect(c, i);
        char t[44];
        if (r.y + r.h > c.y + c.h)
            break;
        if (place[i].head) {
            ui_text(r.x + 6, r.y + 6, place[i].name, C_SHADOW);
            continue;
        }
        bool on = !strcmp(place[i].path, cwd);
        if (on)
            theme_box(r.x, r.y, r.x + r.w, r.y + r.h, 6, theme_flatshade(C_HILITE), C_HILITE, GLASS, false);
        draw_small_icon(r.x + 5, r.y + 3, generic_icon(place[i].icon), false);
        fitted(t, sizeof t, place[i].name, r.w - 32);
        ui_text(r.x + 27, r.y + 4, t, on ? 0xffffff : C_BLACK);
    }
}
static bool click_place(rect_t c, int x, int y)
{
    if (!has_side(c) || x >= c.x + SIDE_W)
        return false;
    for (int i = 0; i < nplaces; i++)
        if (!place[i].head && rect_contains(place_rect(c, i), x, y) && strcmp(place[i].path, cwd)) {
            ksnprintf(cwd, sizeof cwd, "%s", place[i].path);
            reload();
        }
    return true;
}

static void layout(rect_t r, struct layout *L)
{
    L->c = window_content(r);
    if (has_side(L->c))
        L->c.x += SIDE_W, L->c.w -= SIDE_W;
    L->info = R(L->c.x, L->c.y, L->c.w, INFO_H);        /* the strip under the title */
    L->c.y += INFO_H;
    L->c.h -= INFO_H;
    L->status_y = L->c.y + L->c.h;                      /* where the items end */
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
static void fmt_bytes(char *b, int n, uint64_t sz)
{
    if (sz < 1024)
        ksnprintf(b, (size_t)n, "%u bytes", (unsigned)sz);
    else if (sz < 1024 * 1024)
        ksnprintf(b, (size_t)n, "%u KB", (unsigned)((sz + 1023) / 1024));
    else if (sz < (1ull << 30))
        ksnprintf(b, (size_t)n, "%u.%u MB", (unsigned)(sz >> 20), (unsigned)(((sz & 0xFFFFF) * 10) >> 20));
    else
        ksnprintf(b, (size_t)n, "%u.%u GB", (unsigned)(sz >> 30), (unsigned)(((sz & 0x3FFFFFFF) * 10) >> 30));
}

static void fmt_size(char *b, int n, const struct ent *e)
{
    if (e->d.dir && e->vol < 0)
        ksnprintf(b, (size_t)n, "--");
    else
        fmt_bytes(b, n, e->d.size + e->d.rsrc_size);
}

/* "3 Mar 2026" */
static void fmt_date(char *b, int n, const struct vfs_dirent *d)
{
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int m = d->month >= 1 && d->month <= 12 ? (d->month - 1) * 3 : 0;
    ksnprintf(b, (size_t)n, "%d %c%c%c %d", d->day, mon[m], mon[m + 1], mon[m + 2], d->year);
}

static const char *up_label(void) { return in_folder() ? "Enclosing Folder" : "All Volumes"; }

/* ---- drawing ---------------------------------------------------------------- */
static void draw_list(const struct layout *L)
{
    char b[64];
    ui_fill(R(L->c.x, L->c.y, L->lw, 19), C_PLAT_LT);
    ui_hline(L->c.x, L->c.y + 19, L->lw, C_PLAT_DK);
    if (!at_top()) {                            /* the column it is sorted by, darker, as in Mac OS 8 and 9 */
        rect_t col[] = { R(L->c.x, L->c.y, L->col_size - 70 - L->c.x, 19),
                         R(L->col_date - 8, L->c.y, L->c.x + L->lw - L->col_date + 8, 19),
                         R(L->col_size - 70, L->c.y, 70 + 8, 19),
                         R(L->col_kind - 8, L->c.y, L->col_date - L->col_kind, 19) };
        ui_fill(col[sort_by], C_PLAT);
        ui_fill(R(col[sort_by].x, L->c.y + 19 - 2, col[sort_by].w, 2), C_PLAT_DK);
        for (int i = 1; i < 4; i++)
            ui_fill(R(col[i].x, L->c.y + 3, 1, 13), C_PLAT_DK);
    }
    ui_text(L->col_name, L->hdr_y, "Name", C_BLACK);
    ui_text(L->col_size - ui_text_width("Size"), L->hdr_y, "Size", C_BLACK);
    ui_text(L->col_kind, L->hdr_y, "Kind", C_BLACK);
    ui_text(L->col_date, L->hdr_y, "Date Modified", C_BLACK);
    int total = nitems();
    for (int i = 0; i < L->nrows && top + i < total; i++) {
        int idx = item_index(top + i);
        int y = L->row_y + i * ROW_H;
        bool on = is_on(idx);
        if (on)
            ui_fill(R(L->c.x, y, L->lw, ROW_H), C_HILITE);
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
        ui_text_clipped(L->col_name, y + 2, shown(&e->d), L->col_size - 80 - L->col_name, fg);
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
            fmt_date(b, sizeof b, &e->d);
            ui_text(L->col_date, y + 2, b, fg);
        }
    }
}

/* The selection rectangle being dragged (icon view), in window coordinates. */
static struct { bool on; int x0, y0, x1, y1; } marq;

/* Where an item's icon is drawn, and its name's box. */
static void icon_at(const struct layout *L, int idx, int *x, int *y)
{
    int px = idx == UP_ITEM ? up_px : ents[idx].px, py = idx == UP_ITEM ? up_py : ents[idx].py;
    px = MIN(px, MAX(CELL_X, L->lw - 8 - CELL_W + CELL_X));     /* no sideways scrolling: keep it in view */
    *x = L->c.x + 4 + px - (ICON - ICON_SIZE) / 2;
    *y = L->row_y + py - top * STEP;
}

static const char *name_of(int idx) { return idx == UP_ITEM ? up_label() : shown(&ents[idx].d); }

/* A name that is too wide for its cell goes on two lines, broken at a
 * space if there is one: where the second begins, or 0 for one line. */
int files_name_break(const char *name, char *first, int cap, int w)
{
    if (ui_text_width(name) <= w)
        return 0;
    int fit = 0, space = 0;
    for (int i = 0; name[i] && i < cap - 1; i++) {
        first[i] = name[i];
        if ((name[i + 1] & 0xC0) == 0x80)       /* inside a character */
            continue;
        first[i + 1] = 0;
        if (ui_text_width(first) > w)
            break;
        fit = i + 1;
        if (name[i + 1] == ' ')
            space = i + 1;
    }
    int at = space ? space : fit;
    if (!at)
        return 0;
    first[at] = 0;
    return name[at] == ' ' ? at + 1 : at;
}

static int name_break(const char *name, char *first, int cap) { return files_name_break(name, first, cap, CELL_W - 6); }

static rect_t label_box(int x, int y, const char *name)
{
    char a[96];
    int at = name_break(name, a, sizeof a), w = ui_text_width(name), h = ui_font_height() + 1;
    if (at) {
        int w2 = ui_text_width(name + at);
        w = MAX(ui_text_width(a), w2);
        h += ui_font_height();
    }
    w = MIN(w, CELL_W - 6);
    return R(x + ICON / 2 - w / 2 - 2, y + ICON + 2, w + 4, h);
}

/* One line of a name, in the middle of its box */
static void name_line(rect_t lb, int y, const char *s, color_t col)
{
    int w = MIN(ui_text_width(s), CELL_W - 6);
    ui_text_clipped(lb.x + (lb.w - w) / 2, y, s, CELL_W - 6, col);
}

static void draw_one_icon(const struct layout *L, int idx)
{
    int x, y;
    icon_at(L, idx, &x, &y);
    if (y + CELL_H < L->c.y || y >= L->status_y)
        return;
    bool on = is_on(idx);
    draw_icon(x, y, icon_of(idx), on);
    const char *name = name_of(idx);
    if (ren_te && idx == sel)
        return;                                 /* its name is being edited */
    rect_t lb = label_box(x, y, name);
    char a[96];
    int at = name_break(name, a, sizeof a);
    color_t col = on ? 0xffffff : idx == UP_ITEM ? C_SHADOW : C_BLACK;
    if (on)
        ui_chosen(lb);
    name_line(lb, lb.y + 1, at ? a : name, col);
    if (at)
        name_line(lb, lb.y + 1 + ui_font_height(), name + at, col);
}

static void draw_icons(const struct layout *L)
{
    if (!at_top())
        draw_one_icon(L, UP_ITEM);
    for (int pass = 0; pass < 2; pass++)        /* the selected ones on top */
        for (int i = 0; i < nents; i++)
            if (ents[i].on == (pass == 1))
                draw_one_icon(L, i);
    if (marq.on) {                              /* the selection rectangle, as it is dragged */
        int x0 = MIN(marq.x0, marq.x1), y0 = MIN(marq.y0, marq.y1);
        int x1 = MAX(marq.x0, marq.x1), y1 = MAX(marq.y0, marq.y1);
        y0 = MAX(y0, L->c.y);
        y1 = MIN(y1, L->status_y - 1);
        x1 = MIN(x1, L->c.x + L->lw - 1);
        for (int x = x0; x <= x1; x += 2) {
            ui_fill(R(x, y0, 1, 1), C_SHADOW);
            ui_fill(R(x, y1, 1, 1), C_SHADOW);
        }
        for (int y = y0; y <= y1; y += 2) {
            ui_fill(R(x0, y, 1, 1), C_SHADOW);
            ui_fill(R(x1, y, 1, 1), C_SHADOW);
        }
    }
}

/* In the middle, as in Mac OS 9; what is too long starts at the left */
static void info_strip(const struct layout *L, const char *s, uint32_t col)
{
    ui_fill(R(L->info.x, L->info.y, L->info.w, INFO_H - 1), C_PLAT_LT);
    ui_hline(L->info.x, L->info.y + INFO_H - 1, L->info.w, C_PLAT_DK);
    int w = MIN(ui_text_width(s), L->info.w - 16);
    ui_text_clipped(L->info.x + (L->info.w - w) / 2, L->info.y + 3, s, w, col);
}

void files_draw(rect_t r)
{
    struct layout L;
    draw_window_frame(r, files_title());
    layout(r, &L);
    if (has_side(window_content(r)))
        draw_places(window_content(r));
    if (view == FILES_LIST)
        draw_list(&L);
    else
        draw_icons(&L);
    ren_draw(&L);
    if (list_err) {
        char b[64];
        ksnprintf(b, sizeof b, "The items in this window can't be shown (%s).", vfs_strerror(list_err));
        ui_text(L.col_name, L.status_y - 24, b, C_ERROR);
    }

    /* The strip under the title: item count, free space, or the last message. */
    struct vfs_volume *v;
    const char *rel;
    char l[140];
    l[0] = 0;
    if (msg[0]) {
        info_strip(&L, msg, msg_col);
        return;
    }
    if (at_top()) {
        ksnprintf(l, sizeof l, "%d disk%s", nents, nents == 1 ? "" : "s");
    } else if (!vfs_resolve(cwd, &v, &rel)) {
        int64_t fb = vfs_free_bytes(v);
        char room[24], count[48];
        int on = 0;
        for (int i = 0; i < nents; i++)
            on += ents[i].on;
        fmt_bytes(room, sizeof room, fb > 0 ? (uint64_t)fb : 0);
        if (on)
            ksnprintf(count, sizeof count, "%d of %d%s selected", on, nents, truncated ? "+" : "");
        else
            ksnprintf(count, sizeof count, "%d%s item%s", nents, truncated ? "+" : "", nents == 1 ? "" : "s");
        ksnprintf(l, sizeof l, "%s, %s available%s", count, room, v->writable ? "" : ", locked");
    }
    info_strip(&L, l, C_SHADOW);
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
static void note_recent(const char *path);

static bool mentions_memory(const char *s)
{
    for (; *s; s++)
        if (s[0] == 'm' && s[1] == 'e' && s[2] == 'm' && s[3] == 'o' && s[4] == 'r' && s[5] == 'y')
            return true;
    return false;
}

static void launch_doc(const char *path, const char *doc, const char *shown)
{
    char why[120];
    set_msg(C_SHADOW, "Opening \"%s\"...%s", shown, "");
    if (proc_running(path))                     /* it only comes to the front */
        zoom_cancel();
    else
        zoom_from_pointer();
    if (proc_open(path, doc, why, sizeof why)) {
        zoom_cancel();
        char said[180];                         /* most often, "not enough memory" with many programs open */
        ksnprintf(said, sizeof said, "%s.%s", why,
                  mentions_memory(why) ? " Quit a program you aren't using, then try again." : "");
        set_msg(C_ERROR, "\"%s\" can't be opened, because %s", shown, said);
    } else {
        set_msg(C_SHADOW, "Opened \"%s\".%s", shown, "");
        note_recent(doc ? doc : path);
    }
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
    static const char *const how[] = { "", ", AppleDouble", ", MacBinary", ", AppleSingle", ", BinHex" };
    char b[100];
    ksnprintf(b, sizeof b, "%s %s/%s%s%s%s", d->type == FOURCC('A', 'P', 'P', 'L')   ? "Application"
              : d->type == FOURCC('s', 'h', 'l', 'b') ? "Shared library"
                                                      : "Mac file",
              t, c, how[d->wrap < sizeof how / sizeof how[0] ? d->wrap : 0], res[0] ? ": " : "", res);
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
static bool took_folder;                        /* files_open_path showed a folder */
bool files_took_folder(void)
{
    bool t = took_folder;
    took_folder = false;
    return t;
}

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
        took_folder = true;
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
    if (e->vol < 0 && files_is_alias(&e->d)) {      /* an alias: its original */
        static int hops;                                /* an alias of an alias of itself... */
        char target[sizeof cwd + 260];
        enum win_kind k = WIN_FILES;
        if (hops > 4) {
            set_msg(C_ERROR, "\"%s\" leads round in a circle of aliases.%s", e->d.name, "");
            return WIN_FILES;
        }
        hops++;
        bool ok = files_alias_target(path, target, sizeof target);
        int err = ok ? files_open_path(target, &k) : 0;
        hops--;
        if (!ok) {
            set_msg(C_ERROR, "\"%s\" is not an alias Ninefold can read.%s", e->d.name, "");
        } else if (err) {
            set_msg(C_ERROR, "The original of \"%s\" could not be found.%s", e->d.name, "");
            return WIN_FILES;
        }
        return k;
    }
    if (is_document(e) && dt_get_appl(e->d.creator, cur_vol(), app, sizeof app) && proc_is_application(app)) {
        launch_doc(app, path, e->d.name);           /* a document of an application here: it opens it */
        return WIN_FILES;
    }
    /* HTML files from elsewhere open in Navigator, when it is on the card */
    if (!e->d.dir && e->vol < 0 && (has_ext(e->d.name, "html") || has_ext(e->d.name, "htm")) &&
        dt_get_appl(FOURCC('N', 'f', 'W', 'b'), 0, app, sizeof app) && proc_is_application(app)) {
        launch_doc(app, path, e->d.name);
        return WIN_FILES;
    }
    /* and music (MP3 and WAV files, internet radio playlists) in Jukebox */
    if (!e->d.dir && e->vol < 0 &&
        (has_ext(e->d.name, "mp3") || has_ext(e->d.name, "wav") || has_ext(e->d.name, "pls") || has_ext(e->d.name, "m3u")) &&
        dt_get_appl(FOURCC('N', 'f', 'J', 'b'), 0, app, sizeof app) && proc_is_application(app)) {
        launch_doc(app, path, e->d.name);
        return WIN_FILES;
    }
    uint32_t type, with = opener(e, &type);
    if (with && dt_get_appl(with, 0, app, sizeof app) && proc_is_application(app)) {
        launch_doc(app, path, e->d.name);
        return WIN_FILES;
    }
    switch (kind_of(e)) {
    case K_IMAGE: {
        int v = vfs_mount_image(path);
        if (v < 0) {
            fail("\"%s\" can't be opened", shown(&e->d), v);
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
        if (!err) {
            zoom_from_pointer();
            return WIN_TEXT;
        }
        fail("\"%s\" can't be opened", shown(&e->d), err);
        return WIN_FILES;
    }
    case K_PICTURE: {
        int err = open_picture(path);
        if (!err) {
            zoom_from_pointer();
            return WIN_PICTURE;
        }
        if (err == E_INVAL)
            set_msg(C_ERROR, "\"%s\" can't be opened, because it is not a PNG, JPEG, GIF, WebP, SVG or BMP picture that Ninefold can read.%s", shown(&e->d), "");
        else
            fail("\"%s\" can't be opened", shown(&e->d), err);
        return WIN_FILES;
    }
    case K_APP:
        if (proc_is_application(path)) {
            launch(path, shown(&e->d));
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
    return !at_top() && sel >= 0 && last_hit == sel && is_on(sel) && hit_item(&L, x, y) == sel;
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

/* The selected items (not "Enclosing Folder"), in name order, copied
 * out so that they survive a reload: kfree the result. */
struct pick {
    char path[sizeof cwd + 260];
    char name[VFS_MAX_NAME];
    char shown[VFS_MAX_NAME];                   /* as the Finder shows it: "Aura" for "Aura.hqx" */
    int16_t px, py;
    uint8_t placed;
};

static struct pick *picks(int *n)
{
    *n = 0;
    int k = at_top() ? 0 : npicked();
    struct pick *p = k ? kmalloc(sizeof *p * (size_t)k) : NULL;
    if (!p)
        return NULL;
    for (int i = 0; i < nents; i++)
        if (ents[i].on) {
            struct pick *q = &p[(*n)++];
            item_path(&ents[i], q->path, sizeof q->path);
            ksnprintf(q->name, sizeof q->name, "%s", ents[i].d.name);
            ksnprintf(q->shown, sizeof q->shown, "%s", shown(&ents[i].d));
            q->px = ents[i].px;
            q->py = ents[i].py;
            q->placed = ents[i].placed;
        }
    return p;
}

/* After an operation on n items: if each said what it did and none
 * failed, one line for all of them. */
static void summary(int n, const char *what)
{
    if (n > 1 && msg_col != C_ERROR) {
        char b[24];
        ksnprintf(b, sizeof b, "%d items", n);
        set_msg(C_SHADOW, what, b, "");
    }
}

/* Select the items with these names again (after a reload). */
static void select_names(const struct pick *p, int n, bool copies_of)
{
    select_only(SEL_NOTHING);
    for (int k = 0; k < n; k++)
        for (int i = 0; i < nents; i++)
            if (copies_of ? prefix(ents[i].d.name, p[k].shown) && prefix(ents[i].d.name + strlen(p[k].shown), " copy")
                          : !strcmp(ents[i].d.name, p[k].name)) {
                ents[i].on = true;
                if (sel == SEL_NOTHING)
                    sel = i;
            }
}

/* ---- Edit > Undo (0.86; docs/DESKTOP.md) ----
 * What the last Finder command did, as a list of steps: an item went
 * from one path to another (a move, a new name, the Bin), was made (a
 * copy, an alias, a folder), or got another label. Undo takes the steps
 * back last first, and Redo does them again. Nothing is ever deleted:
 * undoing a copy puts the copy in the Bin. A command says what it is
 * called (undo_begin); the old list goes only when it does something. */
enum { U_MOVED, U_MADE, U_LABEL };
struct ustep {
    uint8_t kind;
    bool placed;                             /* it had a place of its own in its window: h, v */
    int16_t h, v;
    uint16_t was, now;                       /* U_LABEL: the Finder flags' label bits */
    char *from, *to;                         /* U_MADE: from is its place in the Bin once undone */
};
static struct {
    struct ustep *s;
    int n, cap;
    const char *name, *next;                 /* the command in the list; the one going on */
    bool fresh, undone;
} ulog;

static char *kdup(const char *t)
{
    size_t n = strlen(t) + 1;
    char *c = kmalloc(n);
    if (c)
        memcpy(c, t, n);
    return c;
}

static void undo_clear(void)
{
    for (int i = 0; i < ulog.n; i++) {
        kfree(ulog.s[i].from);
        kfree(ulog.s[i].to);
    }
    ulog.n = 0;
    ulog.undone = false;
}

static void undo_begin(const char *name)
{
    ulog.next = name;
    ulog.fresh = true;
}

static struct ustep *undo_step(int kind, const char *from, const char *to)
{
    if (ulog.fresh) {
        undo_clear();
        ulog.fresh = false;
        ulog.name = ulog.next;
    }
    if (ulog.n == ulog.cap) {
        int cap = ulog.cap ? ulog.cap * 2 : 16;
        struct ustep *t = kmalloc(sizeof *t * (size_t)cap);
        if (!t)
            return NULL;
        if (ulog.n)
            memcpy(t, ulog.s, sizeof *t * (size_t)ulog.n);
        kfree(ulog.s);
        ulog.s = t;
        ulog.cap = cap;
    }
    struct ustep *u = &ulog.s[ulog.n];
    memset(u, 0, sizeof *u);
    u->kind = (uint8_t)kind;
    u->from = from ? kdup(from) : NULL;
    u->to = kdup(to);
    if (!u->to || (from && !u->from)) {
        kfree(u->from);
        kfree(u->to);
        return NULL;
    }
    ulog.n++;
    return u;
}

/* To be called before the item's old place is forgotten. */
static void undo_moved(const char *from, const char *to)
{
    struct ustep *u = undo_step(U_MOVED, from, to);
    if (u)
        u->placed = iconpos_get(from, &u->h, &u->v);
}

static void undo_made(const char *path) { undo_step(U_MADE, NULL, path); }

/* "Undo Move", "Redo Move", or NULL: nothing to undo. */
const char *files_undo_name(void)
{
    static char t[40];
    if (!ulog.n)
        return NULL;
    ksnprintf(t, sizeof t, "%s %s", ulog.undone ? "Redo" : "Undo", ulog.name);
    return t;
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

/* Move the item at `from` into the folder `dir` on its volume. */
static void move_to(const char *from, const char *name, const char *dir)
{
    char to[sizeof cwd + 260];
    ksnprintf(to, sizeof to, "%s/%s", dir, name);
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
        fail("\"%s\" can't be moved", name, r);
        return;
    }
    undo_moved(from, to);
    iconpos_moved(from, to);
    iconpos_save();
    drawers_moved(from, to);
    if (is_desktop_folder(dir))
        set_msg(C_SHADOW, "Moved \"%s\" to the desktop.%s", name, "");
    else
        set_msg(C_SHADOW, "Moved \"%s\" to \"%s\".", name, dn);
}


/* ---- copying: progress, and a window with Stop ---------------------------------
 * The strip under the window's title shows a copy's progress as it goes. One that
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
        if (!ui_gel_meter(R(19, 33, bw + 2, 12), fill, GEL))
            ui_fill(R(20, 34, fill, 10), C_FILL);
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
        info_strip(L, l, C_SHADOW);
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

static int copy_it(const char *from, const char *dir, const char *as, char *made, size_t cap)
{
    busy_hold(true);
    int r = vfs_copy(from, dir, as, made, cap, copy_progress, NULL);
    busy_hold(false);
    return r;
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
static void drop_into(const struct layout *L, const char *from, const char *name, const char *dir, bool copy)
{
    char made[sizeof cwd + 300], here[sizeof cwd + 260];
    struct vfs_volume *sv, *dv;
    const char *r1, *r2;
    if (vfs_resolve(from, &sv, &r1) || vfs_resolve(dir, &dv, &r2)) {
        set_msg(C_ERROR, "The place where \"%s\" should go could not be found.%s", name, "");
        return;
    }
    size_t fl = strlen(from);
    if (!strcmp(dir, from) || (prefix(dir, from) && dir[fl] == '/')) {
        set_msg(C_ERROR, "\"%s\" can't be put inside itself.%s", name, "");
        return;
    }
    parent_of(from, here, sizeof here);
    if (sv == dv && !copy) {
        if (strcmp(here, dir))
            move_to(from, name, dir);           /* (already there: nothing to do) */
        return;
    }
    if (!dv->writable) {
        fail("\"%s\" can't be copied", name, E_RDONLY);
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
    int r = copy_it(from, dir, as, made, sizeof made);
    copy_end();
    if (r == E_EXIST && ask_replace(name, false)) {
        r = vfs_delete(made);
        iconpos_forget(made);
        if (!r) {
            copy_begin(L, name);
            r = copy_it(from, dir, as, made, sizeof made);
            copy_end();
        }
    }
    if (r == E_CANCELED) {
        set_msg(C_SHADOW, "Stopped copying \"%s\".%s", name, "");
        return;
    }
    if (r) {
        fail("\"%s\" can't be copied", name, r);
        return;
    }
    undo_made(made);
    if (is_desktop_folder(dir))
        set_msg(C_SHADOW, "Copied \"%s\" to the desktop.%s", name, "");
    else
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
        int w = MIN(ui_text_width(shown(&ents[idx].d)), L->col_size - 80 - L->col_name) + 30;
        SetRectRgn(r, (int16_t)(L->c.x + 6 + gdx), (int16_t)(y + gdy), (int16_t)(L->c.x + 6 + w + gdx),
                   (int16_t)(y + ROW_H + gdy));
    } else {
        int x, y;
        icon_at(L, idx, &x, &y);
        rect_t lb = label_box(x, y, name_of(idx));
        SetRectRgn(r, (int16_t)(x + gdx), (int16_t)(y + gdy), (int16_t)(x + ICON + gdx),
                   (int16_t)(y + ICON + gdy));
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
        set_msg(C_SHADOW, "The icons' places are kept until you restart.%s%s", "", "");
}

static void bin_one(const struct pick *pk);

/* ---- spring-loaded folders (0.72; docs/DESKTOP.md) ----
 * While the Finder drags its own items, the mouse resting on a folder in
 * the Files window for SPRING_TICKS opens that folder in the window, and
 * the drag goes on there. */
#define SPRING_TICKS 60
static struct spring_state {
    bool on, sprung;
    struct layout *L;
    rect_t r;
    int gdx, gdy, idx;
    uint32_t since;
} spring;
static void (*spring_shown)(void);

void files_set_spring_shown(void (*fn)(void)) { spring_shown = fn; }

static bool spring_hook(Point p, bool act)
{
    if (!spring.on)
        return false;
    char dir[sizeof cwd];
    if (act) {
        if (!folder_of(spring.idx, dir, sizeof dir))
            return false;
        memcpy(cwd, dir, sizeof cwd);
        reload();
        layout(spring.r, spring.L);
        spring.sprung = true;
        spring.idx = SEL_NOTHING;
        if (spring_shown)
            spring_shown();
        return true;
    }
    int x = p.h - spring.gdx, y = p.v - spring.gdy;
    int t = hit_item(spring.L, x, y);
    if (t == SEL_NOTHING || (t != UP_ITEM && is_on(t)) || !folder_of(t, dir, sizeof dir)) {
        spring.idx = SEL_NOTHING;
        return false;
    }
    if (t != spring.idx) {
        spring.idx = t;
        spring.since = TickCount();
        return false;
    }
    return TickCount() - spring.since >= SPRING_TICKS;
}

enum win_kind files_drag(rect_t r, int x, int y, int gdx, int gdy)
{
    struct layout L;
    layout(r, &L);
    int idx = sel;
    if (idx < 0 || idx >= nents || !ents[idx].on)
        return WIN_FILES;
    /* the outlines of everything selected (those in view) */
    RgnHandle o = NewRgn();
    for (int i = 0; i < nents; i++)
        if (ents[i].on) {
            RgnHandle one = outline_of(&L, i, gdx, gdy);
            UnionRgn(o, one, o);
            DisposeRgn(one);
        }
    /* A drag with the Drag Manager (0.62), so that programs' windows can
     * take the files; else, or if no program took them, the Finder's own
     * drop below. */
    Point start = { (int16_t)(y + gdy), (int16_t)(x + gdx) }, end = start;
    int32_t off = 0;
    int took = -1, nd;
    struct pick *dp = picks(&nd);               /* what is dragged: kept, the folder may change */
    char (*dpaths)[256] = dp && nd ? kmalloc(sizeof *dpaths * (size_t)nd) : NULL;
    spring = (struct spring_state){ .on = true, .L = &L, .r = r, .gdx = gdx, .gdy = gdy, .idx = SEL_NOTHING };
    wm_drag_spring = spring_hook;
    if (dpaths) {
        for (int i = 0; i < nd; i++)
            ksnprintf(dpaths[i], sizeof dpaths[i], "%s", dp[i].path);
        took = mac68k_finder_drag(dpaths, nd, o, start, &end);
        kfree(dpaths);
    }
    if (took < 0) {
        Rect anywhere = { -32000, -32000, 32000, 32000 };
        off = DragGrayRgn(o, start, &anywhere, &anywhere, 0);
    } else {
        off = (int32_t)((uint32_t)(uint16_t)(end.v - start.v) << 16 | (uint16_t)(end.h - start.h));
    }
    wm_drag_spring = NULL;
    spring.on = false;
    bool sprung = spring.sprung;
    DisposeRgn(o);
    last_hit = SEL_NOTHING;                     /* a drag is not the first half of a double-click */
    ren_at = 0;                                 /* nor a click to rename */
    if (took == 1) {                            /* a program took them */
        set_msg(C_SHADOW, "Handed over to the program.%s%s", "", "");
        kfree(dp);
        return WIN_FILES;
    }
    if (off == (int32_t)0x80008000 || (off == 0 && !sprung) || !dp) {
        kfree(dp);
        return WIN_FILES;
    }
    int dh = (int16_t)(off & 0xffff), dv = (int16_t)(off >> 16), ex = x + dh, ey = y + dv;
    bool copy = em_modifiers() & optionKey;
    char dir[sizeof cwd];
    int target = hit_item(&L, ex, ey);
    int where = desktop_drop_target(ex + gdx, ey + gdy, dir, sizeof dir);
    bool in_window = ex >= L.c.x && ex < L.c.x + L.lw && ey >= L.c.y && ey < L.status_y;
    if (where == DROP_BIN) {                    /* the items dragged (the window may show another folder) */
        msg_col = C_SHADOW;
        batching = true;
        undo_begin("Move to Bin");
        for (int i = 0; i < nd; i++)
            bin_one(&dp[i]);
        batching = false;
        reload();
        summary(nd, "Moved %s to the Bin.%s");
        kfree(dp);
        return WIN_FILES;
    }
    if (where == DROP_DRAWER) {                 /* the bottom of the screen: folders become drawers (0.86) */
        for (int i = 0; i < nd; i++) {
            const char *why = drawers_add(dp[i].path, ex + gdx);
            if (why)
                set_msg(C_ERROR, "\"%s\" can't be a drawer: %s", dp[i].shown, why);
            else
                set_msg(C_SHADOW, "\"%s\" is a drawer at the bottom of the screen now.%s", dp[i].shown, "");
        }
        kfree(dp);
        return WIN_FILES;
    }
    if (where == DROP_NONE && !(target != SEL_NOTHING && !is_on(target) && folder_of(target, dir, sizeof dir))) {
        if (sprung && in_window) {
            ksnprintf(dir, sizeof dir, "%s", cwd);      /* into the folder that sprang open */
        } else if (sprung) {
            kfree(dp);
            return WIN_FILES;
        } else if (copy && target == SEL_NOTHING && in_window) {
            ksnprintf(dir, sizeof dir, "%s", cwd);      /* Option-drag in its own window: copies */
        } else {
            /* dropped elsewhere in the window: their new places */
            if (view == FILES_ICONS && in_window && !copy) {
                char path[sizeof cwd + 260];
                for (int i = 0; i < nents; i++)
                    if (ents[i].on) {
                        struct ent *e = &ents[i];
                        e->px = (int16_t)MAX(0, e->px + dh);
                        e->py = (int16_t)MAX(0, e->py + dv);
                        e->placed = PLACE_USER;
                        item_path(e, path, sizeof path);
                        iconpos_set(path, e->px, e->py);
                    }
                save_positions();
            }
            kfree(dp);
            return WIN_FILES;
        }
    }
    /* onto a folder, a volume's desktop icon, or a copy here: each item */
    int n = nd;
    struct pick *p = dp;
    msg_col = C_SHADOW;
    batching = true;
    undo_begin(copy ? "Copy" : "Move");
    for (int i = 0; i < n; i++)
        drop_into(&L, p[i].path, p[i].name, dir, copy);
    batching = false;
    if (where == DROP_DESKTOP && is_desktop_folder(dir)) {
        /* on the desktop itself: each where it was dropped (0.69.1), the
         * first under the mouse, the others stepped down from it */
        char path[sizeof cwd + 300];
        for (int i = 0; i < n; i++) {
            ksnprintf(path, sizeof path, "%s/%s", dir, p[i].name);
            int h = MAX(0, MIN(ex + gdx - 32 + 16 * i, screen.w - 64));
            int v = MAX(MENU_H + 2, MIN(ey + gdy - 16 + 16 * i, screen.h - 56));
            iconpos_set(path, (int16_t)h, (int16_t)v);
        }
        save_positions();
    }
    reload();
    snd_ui(SND_UI_DROP);
    if (copy && !strcmp(dir, cwd))
        select_names(p, n, true);
    summary(n, copy || where == DROP_VOLUME ? "Copied %s.%s" : "Moved %s.%s");
    kfree(p);
    return WIN_FILES;
}

/* ---- drops from programs (the Drag Manager, 0.62) ---- */
bool files_folder_at(rect_t r, int x, int y, char *dir, int cap)
{
    struct layout L;
    layout(r, &L);
    if (x < L.c.x || x >= L.c.x + L.lw || y < L.c.y || y >= L.status_y)
        return false;
    int hit = hit_item(&L, x, y);
    if (hit != SEL_NOTHING && folder_of(hit, dir, cap))
        return true;
    if (hit >= 0 && hit < nents && kind_of(&ents[hit]) == K_VOLUME) {
        item_path(&ents[hit], dir, cap);
        return true;
    }
    if (at_top())
        return false;                           /* the list of volumes is no folder */
    ksnprintf(dir, (size_t)cap, "%s", cwd);
    return true;
}

/* Where a drop at (x, y) would go, to highlight it (0.67): the folder or
 * volume icon (row, in the list view) under it, else the folder's whole
 * list. False where files_folder_at says no. */
bool files_drop_box(rect_t r, int x, int y, rect_t *box)
{
    char dir[256];
    if (!files_folder_at(r, x, y, dir, sizeof dir))
        return false;
    struct layout L;
    layout(r, &L);
    int hit = hit_item(&L, x, y);
    bool place = hit != SEL_NOTHING && (folder_of(hit, dir, sizeof dir) ||
                                        (hit >= 0 && hit < nents && kind_of(&ents[hit]) == K_VOLUME));
    if (place && view == FILES_LIST) {
        int row = (y - L.row_y) / ROW_H;
        *box = R(L.c.x, L.row_y + row * ROW_H, L.lw, ROW_H);
    } else if (place) {
        int ix, iy;
        icon_at(&L, hit, &ix, &iy);
        *box = R(ix - 3, iy - 3, ICON + 6, ICON + 6);
    } else {
        *box = R(L.c.x, L.c.y, L.lw, L.status_y - L.c.y);
    }
    return true;
}

void files_take(rect_t r, const char *dir, char (*paths)[256], int n)
{
    struct layout L;
    layout(r, &L);
    undo_begin("Move");
    msg_col = C_SHADOW;
    batching = n > 1;
    for (int i = 0; i < n; i++) {
        const char *name = paths[i];
        for (const char *c = paths[i]; *c; c++)
            if (*c == '/' && c[1])
                name = c + 1;
        drop_into(&L, paths[i], name, dir, false);
    }
    batching = false;
    reload();
    summary(n, "Moved %s.%s");
}

void files_clipping(const char *dir, const uint8_t *text, uint32_t len, const char *name)
{
    char path[sizeof cwd + 300], base[VFS_MAX_NAME];
    ksnprintf(base, sizeof base, "%s", name && *name ? name : "Clipping");
    struct vfs_dirent st;
    int i = 1;
    for (; i < 1000; i++) {
        if (i == 1)
            ksnprintf(path, sizeof path, "%s/%s", dir, base);
        else
            ksnprintf(path, sizeof path, "%s/%s %d", dir, base, i);
        if (vfs_stat(path, &st) == E_NOENT)
            break;
    }
    int e = i < 1000 ? vfs_write_file(path, text, len) : E_EXIST;
    if (!e)
        e = vfs_set_finder_info(path, FOURCC('T', 'E', 'X', 'T'), FOURCC('?', '?', '?', '?'), 0);
    if (e)
        fail("The text can't be saved%s", "", e);
    else
        set_msg(C_SHADOW, "Saved the text as \"%s\".%s", path + strlen(dir) + 1, "");
    reload();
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

/* File > Open: every item selected; a folder (only one: the window shows
 * one folder) opens last, so the window ends up showing it. */
enum win_kind files_open_selection(void)
{
    if (sel == UP_ITEM || npicked() <= 1)
        return sel == SEL_NOTHING ? WIN_FILES : open_item(sel);
    int n;
    struct pick *p = picks(&n);
    if (!p)
        return WIN_FILES;
    enum win_kind k = WIN_FILES;
    int folder = -1;
    for (int i = 0; i < n; i++) {
        struct vfs_dirent st;
        if (!vfs_stat(p[i].path, &st) && st.dir && !has_ext(p[i].name, ".app")) {
            if (folder < 0)
                folder = i;
            continue;
        }
        enum win_kind got = WIN_FILES;
        files_open_path(p[i].path, &got);
        if (got != WIN_FILES)
            k = got;
    }
    if (folder >= 0) {
        enum win_kind got = WIN_FILES;
        files_open_path(p[folder].path, &got);
        k = got;
    }
    kfree(p);
    return k;
}

static void select_named(const char *name);

/* ---- keys ---- */
/* Scroll so that item idx can be seen. */
static void reveal(const struct layout *L, int idx)
{
    if (view == FILES_LIST) {
        int row = 0;
        for (int k = 0; k < nitems(); k++)
            if (item_index(k) == idx)
                row = k;
        if (row < top)
            top = row;
        else if (row >= top + L->nrows)
            top = row - L->nrows + 1;
    } else {
        int py = idx == UP_ITEM ? up_py : ents[idx].py;
        if (py / STEP < top)
            top = py / STEP;
        else if ((py + CELL_H) / STEP > top + L->nrows)
            top = (py + CELL_H) / STEP - L->nrows;
    }
    top = MAX(0, top);
}

void files_arrow(rect_t r, int dir)
{
    struct layout L;
    layout(r, &L);
    int first = at_top() ? 0 : UP_ITEM;
    if (sel == SEL_NOTHING) {                   /* nothing selected: the first item */
        if (nitems())
            select_only(item_index(0));
        reveal(&L, sel);
        return;
    }
    int best = SEL_NOTHING;
    if (view == FILES_LIST) {
        if (dir < 2)
            return;
        int row = 0;
        for (int k = 0; k < nitems(); k++)
            if (item_index(k) == sel)
                row = k;
        row += dir == 2 ? -1 : 1;
        if (row >= 0 && row < nitems())
            best = item_index(row);
    } else {
        /* the nearest icon that way, as the Finder moves between icons */
        int sx = sel == UP_ITEM ? up_px : ents[sel].px, sy = sel == UP_ITEM ? up_py : ents[sel].py;
        long bd = 0;
        for (int i = first; i < nents; i++) {
            if (i == sel || i == SEL_NOTHING)
                continue;
            int x = i == UP_ITEM ? up_px : ents[i].px, y = i == UP_ITEM ? up_py : ents[i].py;
            int dx = x - sx, dy = y - sy;
            int along = dir == 0 ? -dx : dir == 1 ? dx : dir == 2 ? -dy : dy;
            int across = dir < 2 ? dy : dx;
            if (along <= 0 || ABS(across) > along * 2 + CELL_H / 2)
                continue;
            long d = (long)along * along + 4L * across * across;
            if (best == SEL_NOTHING || d < bd) {
                best = i;
                bd = d;
            }
        }
    }
    if (best != SEL_NOTHING) {
        select_only(best);
        reveal(&L, best);
    }
    msg[0] = 0;
    last_hit = SEL_NOTHING;
    ren_at = 0;
}

static uint32_t typed_last;
static int typed_n;
/* A name is being typed: then a space is part of it ("Tin Cans"). */
bool files_typing(uint32_t when) { return typed_n && when - typed_last <= 60; }
void files_type(rect_t r, char c, uint32_t when)
{
    static char typed[32];
    if (when - typed_last > 60 || typed_n == (int)sizeof typed - 1)    /* a pause of a second starts again */
        typed_n = 0;
    typed_last = when;
    typed[typed_n++] = c;
    typed[typed_n] = 0;
    /* the first item whose name, by name, is at or after what was typed */
    int best = SEL_NOTHING;
    for (int i = 0; i < nents; i++) {
        if (icmp(shown(&ents[i].d), typed) < 0)
            continue;
        if (best == SEL_NOTHING || icmp(shown(&ents[i].d), shown(&ents[best].d)) < 0)
            best = i;
    }
    if (best == SEL_NOTHING)                    /* past the last: the last */
        for (int i = 0; i < nents; i++)
            if (best == SEL_NOTHING || icmp(shown(&ents[i].d), shown(&ents[best].d)) > 0)
                best = i;
    if (best == SEL_NOTHING)
        return;
    struct layout L;
    layout(r, &L);
    select_only(best);
    reveal(&L, best);
    msg[0] = 0;
    last_hit = SEL_NOTHING;
    ren_at = 0;
}

/* Command-Up: the folder this one is in, with this one selected. */
bool files_enclosing(void)
{
    if (at_top())
        return false;
    char was[VFS_MAX_NAME], up[sizeof cwd];
    const char *leaf = cwd;
    for (const char *c = cwd; *c; c++)
        if (*c == '/' && c[1])
            leaf = c + 1;
    ksnprintf(was, sizeof was, "%s", leaf);
    if (in_folder())
        parent_of(cwd, up, sizeof up);
    else
        ksnprintf(up, sizeof up, "/");
    ksnprintf(cwd, sizeof cwd, "%s", up[0] ? up : "/");
    msg[0] = 0;
    reload();
    select_named(was);
    return true;
}

/* Edit > Select All. */
void files_select_all(void)
{
    if (at_top() && !nents)
        return;
    for (int i = 0; i < nents; i++)
        ents[i].on = true;
    sel = nents ? 0 : SEL_NOTHING;
    last_hit = SEL_NOTHING;
    ren_at = 0;
}

/* ---- the selection rectangle (icon and list views) ---- */
bool files_marquee_begin(rect_t r, int x, int y)
{
    struct layout L;
    layout(r, &L);
    if (hit_item(&L, x, y) != SEL_NOTHING || x < L.c.x || x >= L.c.x + L.lw || y < L.row_y || y >= L.status_y)
        return false;
    marq.on = true;
    marq.x0 = marq.x1 = x;
    marq.y0 = marq.y1 = y;
    return true;
}

/* The rectangle now reaches (x, y): what it touches is selected, added
 * to what was (`base`: the selection when it started, if Shift is held). */
void files_marquee_to(rect_t r, int x, int y, bool extend)
{
    static bool base[MAX_ENTS];
    struct layout L;
    layout(r, &L);
    if (marq.x1 == marq.x0 && marq.y1 == marq.y0)      /* the first move: remember */
        for (int i = 0; i < nents; i++)
            base[i] = extend && ents[i].on;
    marq.x1 = x;
    marq.y1 = y;
    int x0 = MIN(marq.x0, x), x1 = MAX(marq.x0, x), y0 = MIN(marq.y0, y), y1 = MAX(marq.y0, y);
    if (sel == UP_ITEM)
        sel = SEL_NOTHING;
    int first = SEL_NOTHING;
    for (int i = 0; i < nents; i++) {
        bool touch;
        if (view == FILES_LIST) {
            int row = -1;
            for (int k = 0; k < nitems(); k++)
                if (item_index(k) == i)
                    row = k - top;
            int ry = L.row_y + row * ROW_H;
            touch = row >= 0 && ry < y1 && ry + ROW_H > y0;
        } else {
            int ix, iy;
            icon_at(&L, i, &ix, &iy);
            rect_t lb = label_box(ix, iy, shown(&ents[i].d));
            touch = (ix < x1 && ix + ICON > x0 && iy < y1 && iy + ICON > y0) ||
                    (lb.x < x1 && lb.x + lb.w > x0 && lb.y < y1 && lb.y + lb.h > y0);
        }
        ents[i].on = base[i] != touch;
        if (ents[i].on && first == SEL_NOTHING)
            first = i;
    }
    if (sel < 0 || !ents[sel].on)
        sel = first;
}

/* The mouse came up without a drag on an item of a larger selection:
 * that item alone is selected, as in the Finder. */
void files_click_up(void)
{
    if (sel >= 0 && npicked() > 1 && !(em_modifiers() & (shiftKey | cmdKey)))
        select_only(sel);
}

void files_marquee_end(void)
{
    marq.on = false;
    last_hit = SEL_NOTHING;
}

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
         * selected ones (on top), the others, "Enclosing Folder" */
        for (int k = 0; k <= 2 * nents; k++) {
            int idx = k == 2 * nents ? (at_top() ? SEL_NOTHING : UP_ITEM) : nents - 1 - k % nents;
            if (idx == SEL_NOTHING || (k < 2 * nents && ents[idx].on != (k < nents)))
                continue;
            int ix, iy;
            icon_at(L, idx, &ix, &iy);
            rect_t lb = label_box(ix, iy, name_of(idx));
            if ((x >= ix && x < ix + ICON && y >= iy && y < iy + ICON) ||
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
static int64_t bin_vols = -1;                /* the volumes it was counted for (generation) */

static void bin_of(const struct vfs_volume *v, char *out, int cap) { ksnprintf(out, (size_t)cap, "/%s/" BIN_DIR, v->name); }

static int count_visible(void *ctx, const struct vfs_dirent *d)
{
    if (d->name[0] != '.' && !d->hidden)
        (*(int *)ctx)++;
    return 0;
}

int files_bin_count(void)
{
    if (bin_items < 0 || bin_vols != vfs_generation()) {
        bin_items = 0;
        bin_vols = vfs_generation();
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

/* Volumes came or went: a window on one that is gone goes back to the
 * list of volumes. */
void files_volumes_changed(void)
{
    bin_items = -1;
    if (!cwd[0])
        return;
    struct vfs_volume *v;
    const char *rel;
    if (!at_top() && vfs_resolve(cwd, &v, &rel) < 0) {
        char gone[64];
        const char *s = cwd + 1;
        int n = 0;
        while (s[n] && s[n] != '/' && n < (int)sizeof gone - 1) {
            gone[n] = s[n];
            n++;
        }
        gone[n] = 0;
        ksnprintf(cwd, sizeof cwd, "/");
        reload();
        set_msg(C_SHADOW, "\"%s\" is no longer available.", gone, "");
        return;
    }
    reload();
}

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

/* The icon (or row) selected, in the window's coordinates: what opening it
 * from the keyboard grows out of. */
bool files_selected_box(rect_t r, rect_t *box)
{
    struct layout L;
    layout(r, &L);
    if (at_top() || sel < 0 || sel >= nents)
        return false;
    RgnHandle o = outline_of(&L, sel, 0, 0);
    Rect b;
    GetRegionBounds(o, &b);
    DisposeRgn(o);
    *box = (rect_t){ b.left, b.top, MIN(b.right - b.left, ICON), MIN(b.bottom - b.top, ICON) };
    return true;
}
bool files_has_selection(void) { return !at_top() && npicked() > 0; }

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

/* Run `one` on each selected item, then list the folder again. */
static void each_picked(void (*one)(const struct pick *), const char *summary_fmt, bool reselect)
{
    int n;
    struct pick *p = picks(&n);
    if (!p)
        return;
    msg_col = C_SHADOW;
    batching = true;
    for (int i = 0; i < n; i++)
        one(&p[i]);
    batching = false;
    reload();
    if (reselect)
        select_names(p, n, true);
    summary(n, summary_fmt);
    kfree(p);
}

static void bin_one(const struct pick *pk)
{
    char dir[64], to[sizeof cwd + 280];
    const char *from = pk->path, *name = pk->name;
    struct vfs_volume *v;
    const char *rel;
    if (vfs_resolve(from, &v, &rel))
        return;
    if (in_bin(from))
        return;                                 /* there already */
    if (v->kind != VFS_FAT || !v->writable) {
        fail("\"%s\" can't be moved to the Bin", name, E_RDONLY);
        return;
    }
    bin_of(v, dir, sizeof dir);
    int r = vfs_mkdir(dir);
    if (r && r != E_EXIST) {
        fail("\"%s\" can't be moved to the Bin", name, r);
        return;
    }
    struct vfs_dirent st;
    ksnprintf(to, sizeof to, "%s/%s", dir, name);
    for (int i = 2; !vfs_stat(to, &st) && i < 1000; i++)      /* the Bin keeps both */
        ksnprintf(to, sizeof to, "%s/%s %d", dir, name, i);
    r = vfs_rename(from, to);
    if (r) {
        fail("\"%s\" can't be moved to the Bin", name, r);
        return;
    }
    const char *bn = to + strlen(dir) + 1;
    origins_edit(dir, bn, NULL, 0, from);      /* for Put Away */
    undo_moved(from, to);
    iconpos_forget(from);
    save_positions();
    bin_items = -1;
    set_msg(C_SHADOW, "Moved \"%s\" to the Bin.%s", name, "");
}

/* Files a program dragged to the Bin (0.68): each goes in its volume's
 * Bin, as with the Finder's own drags. */
void files_bin_paths(char (*paths)[256], int n)
{
    static struct pick pk;
    undo_begin("Move to Bin");
    msg_col = C_SHADOW;
    batching = n > 1;
    for (int i = 0; i < n; i++) {
        memset(&pk, 0, sizeof pk);
        ksnprintf(pk.path, sizeof pk.path, "%s", paths[i]);
        const char *name = paths[i];
        for (const char *c = paths[i]; *c; c++)
            if (*c == '/' && c[1])
                name = c + 1;
        ksnprintf(pk.name, sizeof pk.name, "%s", name);
        ksnprintf(pk.shown, sizeof pk.shown, "%s", name);
        bin_one(&pk);
    }
    batching = false;
    reload();
    if (n > 1)
        summary(n, "Moved %s to the Bin.%s");
}

void files_move_to_bin(void)
{
    if (files_has_selection())
        undo_begin("Move to Bin"), each_picked(bin_one, "Moved %s to the Bin.%s", false);
}

/* File > Put Away: an item in a Bin goes back to the folder it came from
 * (its volume's top level if that folder has gone). */
static void put_away_one(const struct pick *pk)
{
    char bin[64], was[sizeof cwd + 260], dir[sizeof cwd + 260];
    const char *from = pk->path, *name = pk->name;
    struct vfs_volume *v;
    const char *rel;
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
        fail("\"%s\" can't be put away", name, r);
        return;
    }
    bin_items = -1;
    undo_moved(from, was);
    const char *dn = dir;
    for (const char *c = dir; *c; c++)
        if (*c == '/' && c[1])
            dn = c + 1;
    set_msg(C_SHADOW, "Put \"%s\" back in \"%s\".", was + strlen(dir) + 1, dn);
}

void files_put_away(void)
{
    if (files_has_selection() && in_bin(cwd))
        undo_begin("Put Away"), each_picked(put_away_one, "Put %s back.%s", false);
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
    for (int i = 0; i < ulog.n; i++)            /* what was in the Bin can't come back */
        if (in_bin(ulog.s[i].to) || (ulog.s[i].from && in_bin(ulog.s[i].from))) {
            undo_clear();
            break;
        }
    if (in_bin(cwd))
        reload();
    return first;
}

/* Something came into the shown folder other than through this window. */
bool files_changed_outside(void)
{
    if (!cwd[0] || files_renaming())
        return false;
    save_positions();
    reload();
    return true;
}

/* One step of an undo or redo: `src` goes to `*dst`; in the Bin under a
 * free name, which *dst becomes. */
static int undo_rename(const char *src, char **dst)
{
    char bin[64], to[sizeof cwd + 280];
    struct vfs_volume *v;
    const char *rel;
    struct vfs_dirent st;
    int r = vfs_resolve(src, &v, &rel);
    if (!r)
        r = vfs_stat(src, &st);
    if (r)
        return r;
    bin_of(v, bin, sizeof bin);
    bool to_bin = !*dst || in_bin(*dst);
    if (to_bin) {
        const char *name = src;
        for (const char *c = src; *c; c++)
            if (*c == '/')
                name = c + 1;
        r = vfs_mkdir(bin);
        if (r && r != E_EXIST)
            return r;
        ksnprintf(to, sizeof to, "%s/%s", bin, name);
        for (int i = 2; !vfs_stat(to, &st) && i < 1000; i++)
            ksnprintf(to, sizeof to, "%s/%s %d", bin, name, i);
    } else {
        ksnprintf(to, sizeof to, "%s", *dst);
        if (!vfs_stat(to, &st))
            return E_EXIST;
    }
    if ((r = vfs_rename(src, to)))
        return r;
    size_t bl = strlen(bin);
    if (prefix(src, bin) && src[bl] == '/')
        origins_edit(bin, src + bl + 1, NULL, 0, NULL);
    if (to_bin)
        origins_edit(bin, to + bl + 1, NULL, 0, src);
    iconpos_moved(src, to);
    drawers_moved(src, to);
    size_t sl = strlen(src);                    /* the window may show it, or something in it */
    if (!strcmp(cwd, src) || (prefix(cwd, src) && cwd[sl] == '/')) {
        char c[sizeof cwd];
        ksnprintf(c, sizeof c, "%s%s", to, cwd + sl);
        ksnprintf(cwd, sizeof cwd, "%s", c);
    }
    if (to_bin) {
        char *k = kdup(to);
        if (k) {
            kfree(*dst);
            *dst = k;
        }
    }
    return 0;
}

/* Edit > Undo, or Redo if the last command is undone. */
void files_undo(void)
{
    if (!ulog.n)
        return;
    bool undo = !ulog.undone;
    int err = 0, done = 0;
    const char *bad = "";
    for (int k = 0; k < ulog.n; k++) {
        struct ustep *u = &ulog.s[undo ? ulog.n - 1 - k : k];
        int r;
        if (u->kind == U_LABEL) {
            struct vfs_dirent st;
            r = vfs_stat(u->to, &st);
            if (!r)
                r = vfs_set_finder_info(u->to, st.type, st.creator,
                                        (uint16_t)((st.finder_flags & ~LABEL_MASK) | (undo ? u->was : u->now)));
        } else if (undo) {
            r = undo_rename(u->to, &u->from);
            if (!r && u->placed)
                iconpos_set(u->from, u->h, u->v);
        } else {
            r = u->from ? undo_rename(u->from, &u->to) : E_NOENT;
        }
        if (r && !err) {
            err = r;
            bad = u->to;
        }
        done += !r;
    }
    save_positions();
    bin_items = -1;
    reload();
    select_only(SEL_NOTHING);                   /* what came back is selected */
    for (int k = 0; k < ulog.n; k++) {
        const char *at = undo && ulog.s[k].kind == U_MOVED ? ulog.s[k].from : ulog.s[k].to;
        size_t cl = strlen(cwd);
        for (int i = 0; i < nents && at; i++)
            if (prefix(at, cwd) && at[cl] == '/' && !strcmp(at + cl + 1, ents[i].d.name)) {
                ents[i].on = true;
                if (sel == SEL_NOTHING)
                    sel = i;
            }
    }
    msg_col = C_SHADOW;
    if (err) {
        for (const char *c = bad; *c; c++)
            if (*c == '/' && c[1])
                bad = c + 1;
        fail(undo ? "\"%s\" can't be put back as it was" : "That can't be done again to \"%s\"", bad, err);
    } else {
        set_msg(C_SHADOW, undo ? "Undone: %s.%s" : "Done again: %s.%s", ulog.name, "");
    }
    if (done)
        ulog.undone = undo;
    kprintf("files: %s %s: %d of %d\n", undo ? "undo" : "redo", ulog.name, done, ulog.n);
}

/* ---- Duplicate --------------------------------------------------------------- */
static void select_named(const char *name)
{
    for (int i = 0; i < nents; i++)
        if (!strcmp(ents[i].d.name, name))
            select_only(i);
}

static void dup_one(const struct pick *pk)
{
    char name[VFS_MAX_NAME], path[sizeof cwd + 300], made[sizeof cwd + 300];
    struct vfs_dirent st;
    for (int i = 1; i < 1000; i++) {
        if (i == 1)
            ksnprintf(name, sizeof name, "%s copy", pk->shown);   /* "Aura copy", not "Aura.hqx copy" */
        else
            ksnprintf(name, sizeof name, "%s copy %d", pk->shown, i);
        ksnprintf(path, sizeof path, "%s/%s", cwd, name);
        if (vfs_stat(path, &st) == E_NOENT)
            break;
    }
    copy_begin(&copy_L, pk->shown);
    copy_progress(NULL, 0, 1);
    int err = copy_it(pk->path, cwd, name, made, sizeof made);
    copy_end();
    if (err == E_CANCELED) {
        set_msg(C_SHADOW, "Stopped duplicating \"%s\".%s", pk->shown, "");
        return;
    }
    if (err) {
        fail("\"%s\" can't be duplicated", pk->shown, err);
        return;
    }
    if (pk->placed == PLACE_AUTO && view == FILES_ICONS) {
        iconpos_set(pk->path, pk->px, pk->py);  /* the original keeps its place; */
        save_positions();                       /* the copy takes the next free one */
    }
    undo_made(made);
    set_msg(C_SHADOW, "Made \"%s\".%s", name, "");
}

void files_duplicate(rect_t r)
{
    if (!files_has_selection())
        return;
    layout(r, &copy_L);
    undo_begin("Duplicate");
    each_picked(dup_one, "Made copies of %s.%s", true);
}

/* ---- File > Make Alias (0.72) ---- */
/* Write an alias file at `at` that leads to `target`. */
int files_write_alias(const char *at, const char *target)
{
    char body[sizeof alias_magic + sizeof cwd + 300];
    int n = ksnprintf(body, sizeof body, "%s%s\n", alias_magic, target);
    if (n >= (int)sizeof body)
        return E_INVAL;
    int err = vfs_write_file(at, body, (uint32_t)n);
    return err ? err : vfs_set_finder_info(at, ALIAS_TYPE, ALIAS_CREATOR, 0);
}

static void alias_one(const struct pick *pk)
{
    char name[VFS_MAX_NAME], path[sizeof cwd + 300];
    struct vfs_dirent st;
    for (int i = 1; i < 1000; i++) {
        if (i == 1)
            ksnprintf(name, sizeof name, "%s alias", pk->shown);
        else
            ksnprintf(name, sizeof name, "%s alias %d", pk->shown, i);
        ksnprintf(path, sizeof path, "%s/%s", cwd, name);
        if (vfs_stat(path, &st) == E_NOENT)
            break;
    }
    int err = files_write_alias(path, pk->path);
    if (err) {
        fail("An alias of \"%s\" can't be made", pk->shown, err);
        return;
    }
    undo_made(path);
    set_msg(C_SHADOW, "Made \"%s\".%s", name, "");
}

void files_make_alias(void)
{
    if (!files_has_selection())
        return;
    int n;
    struct pick *p = picks(&n);
    if (!p)
        return;
    msg_col = C_SHADOW;
    batching = true;
    undo_begin("Make Alias");
    for (int i = 0; i < n; i++)
        alias_one(&p[i]);
    batching = false;
    reload();
    select_only(SEL_NOTHING);                   /* the new aliases are selected */
    for (int k = 0; k < n; k++)
        for (int i = 0; i < nents; i++)
            if (files_is_alias(&ents[i].d) && prefix(ents[i].d.name, p[k].shown) &&
                prefix(ents[i].d.name + strlen(p[k].shown), " alias")) {
                ents[i].on = true;
                if (sel == SEL_NOTHING)
                    sel = i;
            }
    summary(n, "Made aliases of %s.%s");
    kfree(p);
}

/* ---- File > Label (0.72) ---- */
/* The label of the selected items: 0-7, or -1 if they differ or none is selected. */
int files_selection_label(void)
{
    int lab = -1;
    for (int i = 0; i < nents; i++)
        if (ents[i].on) {
            int l = (ents[i].d.finder_flags & LABEL_MASK) >> 1;
            if (lab >= 0 && l != lab)
                return -1;
            lab = l;
        }
    return lab;
}

void files_set_label(int lab)
{
    int n;
    struct pick *p = picks(&n);
    if (!p)
        return;
    int done = 0, err = 0;
    undo_begin("Label");
    for (int i = 0; i < n; i++) {
        struct vfs_dirent st;
        int e = vfs_stat(p[i].path, &st);
        if (!e)
            e = vfs_set_finder_info(p[i].path, st.type, st.creator,
                                    (uint16_t)((st.finder_flags & ~LABEL_MASK) | (lab & 7) << 1));
        if (e == E_RDONLY && (st.wrap == VFS_MACBINARY || st.wrap == VFS_APPLESINGLE || st.wrap == VFS_BINHEX))
            e = E_PACKED;
        if (e)
            err = e;
        else {
            done++;
            struct ustep *u = undo_step(U_LABEL, NULL, p[i].path);
            if (u) {
                u->was = st.finder_flags & LABEL_MASK;
                u->now = (uint16_t)((lab & 7) << 1);
            }
        }
        for (int k = 0; k < nents && !e; k++)   /* show it without reading the folder again */
            if (ents[k].on && !strcmp(ents[k].d.name, p[i].name))
                ents[k].d.finder_flags = (uint16_t)((ents[k].d.finder_flags & ~LABEL_MASK) | (lab & 7) << 1);
    }
    if (err && !done)
        fail("\"%s\" can't be labelled", p[0].name, err);
    else if (err)
        fail("Some items can't be labelled%s", "", err);
    kfree(p);
}

/* ---- Edit > Cut, Copy and Paste of items (0.72; docs/DESKTOP.md) ----
 * Copy remembers the selected items (and puts their names on the
 * clipboard as text, for other programs); Paste copies them into the
 * folder the Files window shows - beside themselves, as "copy", if it is
 * their own folder. Cut does the same, but Paste then moves them (on
 * the same volume; from another volume they are copied, the originals
 * stay). */
#define CLIP_MAX 64
static char (*clip)[sizeof cwd + 260];
static int nclip;
static bool clip_cut;

bool files_can_paste(void) { return nclip > 0 && !at_top() && !in_bin(cwd); }

void files_copy_items(bool cut)
{
    int n;
    struct pick *p = picks(&n);
    if (!p)
        return;
    if (!clip)
        clip = kmalloc(sizeof *clip * CLIP_MAX);
    if (!clip) {
        kfree(p);
        return;
    }
    nclip = 0;
    char names[1024];
    int used = 0;
    for (int i = 0; i < n && nclip < CLIP_MAX; i++) {
        ksnprintf(clip[nclip++], sizeof clip[0], "%s", p[i].path);
        used += ksnprintf(names + used, sizeof names - (size_t)used, "%s%s", i ? "\r" : "", p[i].name);
        if (used >= (int)sizeof names)
            used = (int)sizeof names - 1;
    }
    clip_cut = cut;
    ZeroScrap();
    scrap_put_text(names, used);
    char b[24];
    ksnprintf(b, sizeof b, "%d items", nclip);
    if (nclip == 1)
        set_msg(C_SHADOW, cut ? "Cut \"%s\": Paste moves it.%s" : "Copied \"%s\": Paste puts a copy here.%s",
                p[0].name, "");
    else
        set_msg(C_SHADOW, cut ? "Cut %s: Paste moves them.%s" : "Copied %s: Paste puts copies here.%s", b, "");
    kfree(p);
}

void files_paste(rect_t r)
{
    if (!files_can_paste())
        return;
    struct layout L;
    layout(r, &L);
    msg_col = C_SHADOW;
    batching = true;
    char dir[sizeof cwd];
    ksnprintf(dir, sizeof dir, "%s", cwd);
    undo_begin(clip_cut ? "Move" : "Paste");
    for (int i = 0; i < nclip; i++) {
        const char *name = clip[i];
        for (const char *c = clip[i]; *c; c++)
            if (*c == '/')
                name = c + 1;
        struct vfs_dirent st;
        if (vfs_stat(clip[i], &st)) {
            set_msg(C_ERROR, "\"%s\" is no longer there.%s", name, "");
            continue;
        }
        drop_into(&L, clip[i], name, dir, !clip_cut);
    }
    batching = false;
    int count = nclip;
    if (clip_cut)
        nclip = 0;                          /* moved: nothing left to paste */
    reload();
    if (count > 1 && msg_col != C_ERROR)
        set_msg(C_SHADOW, clip_cut ? "Moved %s here.%s" : "Pasted %s here.%s", count == 2 ? "both items" : "the items",
                "");
}

/* ---- File > Find and Find Again (0.72) ----
 * As in the early Finders: Find shows the first item whose name holds the
 * text, opening its folder and selecting it; Find Again the next one,
 * going on from there through every volume (and round to the start). */
static char find_text[64];
static char find_last[sizeof cwd + 260];
enum { FIND_DEPTH = 14, FIND_MAX_VISITS = 30000, FIND_NAMES = 48 * 1024 };

struct find_state {
    const char *after;              /* the item found last: matches up to it are skipped */
    bool passed, done;
    int visits;
    bool (*each)(const char *path);     /* for all of them, or NULL: false when it has enough */
    char found[sizeof cwd + 260];
};

static bool name_holds(const char *name, const char *t)
{
    size_t n = strlen(t);
    for (const char *s = name; *s; s++) {
        size_t i = 0;
        while (i < n && s[i] && lc(s[i]) == lc(t[i]))
            i++;
        if (i == n)
            return true;
    }
    return false;
}

struct find_names { char *buf; uint32_t used; };

static int find_collect(void *ctx, const struct vfs_dirent *d)
{
    struct find_names *f = ctx;
    if (d->name[0] == '.' || d->hidden)
        return 0;
    size_t n = strlen(d->name);
    if (f->used + n + 2 > FIND_NAMES)
        return 1;
    f->buf[f->used++] = d->dir ? 'd' : 'f';
    memcpy(f->buf + f->used, d->name, n + 1);
    f->used += (uint32_t)n + 1;
    return 0;
}

static void find_in(const char *dir, int depth, struct find_state *st)
{
    struct find_names f = { kmalloc(FIND_NAMES), 0 };
    char *path = kmalloc(sizeof cwd + 260);
    if (f.buf && path && !vfs_list(dir, find_collect, &f)) {
        for (uint32_t at = 0; at < f.used && !st->done && st->visits < FIND_MAX_VISITS;) {
            bool is_dir = f.buf[at] == 'd';
            const char *name = f.buf + at + 1;
            at += 2 + (uint32_t)strlen(name);
            st->visits++;
            ksnprintf(path, sizeof cwd + 260, "%s/%s", dir, name);
            if (st->after[0] && !strcmp(path, st->after)) {
                st->passed = true;
            } else if (st->each) {
                if (name_holds(name, find_text) && !st->each(path))
                    st->done = true;
            } else if (name_holds(name, find_text) && (!st->after[0] || st->passed)) {
                ksnprintf(st->found, sizeof st->found, "%s", path);
                st->done = true;
                break;
            }
            if (is_dir && depth < FIND_DEPTH)
                find_in(path, depth + 1, st);
        }
    }
    kfree(path);
    kfree(f.buf);
}

static bool find_from(const char *after, char *found, int cap)
{
    static struct find_state st;
    memset(&st, 0, sizeof st);
    st.after = after;
    for (int i = 0; i < vfs_volume_count() && !st.done; i++) {
        char root[VFS_MAX_NAME + 2];
        ksnprintf(root, sizeof root, "/%s", vfs_volume(i)->name);
        find_in(root, 0, &st);
    }
    if (st.done)
        ksnprintf(found, (size_t)cap, "%s", st.found);
    return st.done;
}

/* All of them (1.8): the list of Found Items. */
void files_find_all(const char *text, bool (*each)(const char *path))
{
    static struct find_state st;
    memset(&st, 0, sizeof st);
    st.after = "";
    st.each = each;
    ksnprintf(find_text, sizeof find_text, "%s", text);
    find_last[0] = 0;
    for (int i = 0; i < vfs_volume_count() && !st.done; i++) {
        char root[VFS_MAX_NAME + 2];
        ksnprintf(root, sizeof root, "/%s", vfs_volume(i)->name);
        find_in(root, 0, &st);
    }
}

/* The icon and the kind of the item at `path`. */
bool files_about(const char *path, struct icon32 *icon, char *kind, size_t cap)
{
    struct ent e;
    memset(&e, 0, sizeof e);
    e.vol = -1;
    kind[0] = 0;
    if (vfs_stat(path, &e.d))
        return false;
    const char *name = path;
    for (const char *c = path; *c; c++)
        if (*c == '/')
            name = c + 1;
    ksnprintf(e.d.name, sizeof e.d.name, "%s", name);
    ksnprintf(kind, cap, "%s", files_is_alias(&e.d) ? "Alias" : kind_names[kind_of(&e)]);
    return icon_for_path(path, icon, 0);
}

/* The item at `path`, chosen in its folder; Find Again goes on from it. */
void files_show(rect_t r, const char *path)
{
    char dir[sizeof find_last];
    int n = (int)strlen(path);
    if (n >= (int)sizeof dir)
        return;
    memcpy(dir, path, (size_t)n + 1);
    memcpy(find_last, path, (size_t)n + 1);
    while (n > 0 && dir[n - 1] != '/')
        n--;
    dir[n > 1 ? n - 1 : 1] = 0;
    ksnprintf(cwd, sizeof cwd, "%s", dir);
    reload();
    select_named(path + n);
    struct layout L;
    layout(r, &L);
    if (sel >= 0)
        reveal(&L, sel);
}

const char *files_find_text(void) { return find_text; }

bool files_find(rect_t r, const char *text)
{
    if (text) {
        ksnprintf(find_text, sizeof find_text, "%s", text);
        find_last[0] = 0;
    }
    if (!find_text[0])
        return false;
    char found[sizeof find_last];
    bool ok = find_from(find_last, found, sizeof found);
    if (!ok && find_last[0])                    /* round to the start again */
        ok = find_from("", found, sizeof found);
    if (!ok) {
        set_msg(C_ERROR, "No items were found whose names contain \"%s\".%s", find_text, "");
        alert_mild = true;
        return false;
    }
    ksnprintf(find_last, sizeof find_last, "%s", found);
    int n = (int)strlen(found);
    while (n > 0 && found[n - 1] != '/')
        n--;
    char name[VFS_MAX_NAME];
    ksnprintf(name, sizeof name, "%s", found + n);
    found[n > 1 ? n - 1 : 1] = 0;               /* its folder */
    ksnprintf(cwd, sizeof cwd, "%s", found);
    reload();
    select_named(name);
    struct layout L;
    layout(r, &L);
    if (sel >= 0)
        reveal(&L, sel);
    set_msg(C_SHADOW, "Found \"%s\". Find Again (Command-G) looks for the next.%s", name, "");
    return true;
}

/* ---- renaming in place ----------------------------------------------------------
 * Return, or a slow second click on the selected item's name, puts its
 * name in a TextEdit box: Return or a click elsewhere renames, Escape
 * leaves it as it was. Only on writable volumes. */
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
        *x = ix + ICON / 2 - REN_W / 2;
        *y = iy + ICON + 2;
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
        return x >= L->col_name && x < L->col_name + ui_text_width(shown(&ents[idx].d)) + 4;
    int ix, iy;
    icon_at(L, idx, &ix, &iy);
    rect_t lb = label_box(ix, iy, shown(&ents[idx].d));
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
            int n = utf8_to_macroman(shown(&ents[ren_idx].d), mr, sizeof mr);
            Rect d = { (int16_t)y, (int16_t)x, (int16_t)(y + 400), (int16_t)(x + w) };
            ren_te = TENew(&d, &d);
            if (ren_te) {
                RgnHandle was = NewRgn();       /* nothing is drawn yet: it would erase the icons below */
                Rect none = { 0, 0, 0, 0 };
                GetClip(was);
                ClipRect(&none);
                if (view == FILES_ICONS)
                    TESetAlignment(teCenter, ren_te);
                TESetText(mr, n, ren_te);
                TESetSelect(0, 32767, ren_te);
                TEActivate(ren_te);
                SetClip(was);
                DisposeRgn(was);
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
    ui_frame(R(v.left - 3, v.top - 2, v.right - v.left + 6, v.bottom - v.top + 4), PORCELAIN ? C_HILITE : C_BLACK);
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
        fail("\"%s\" can't be renamed", old, r);
        return;
    }
    undo_begin("Rename");
    undo_moved(from, to);
    drawers_moved(from, to);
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
    if (!keep || idx < 0 || idx >= nents || !name[0] || !strcmp(name, shown(&ents[idx].d)))
        return;
    int k = vfs_wrap_ext_len(&ents[idx].d);         /* the card's name keeps its ".hqx" or ".bin" */
    if (k) {
        char full[VFS_MAX_NAME];
        ksnprintf(full, sizeof full, "%s%s", name, ents[idx].d.name + strlen(ents[idx].d.name) - k);
        ksnprintf(name, sizeof name, "%s", full);
    }
    rename_item(idx, name);
}

/* Return: start editing the selection's name, or finish. */
bool files_rename_begin(void)
{
    if (ren_te) {
        files_rename_end(true);
        return true;
    }
    if (!files_has_selection() || npicked() != 1 || sel < 0)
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
    if (click_place(window_content(r), x, y))
        return WIN_FILES;
    layout(r, &L);
    if (view == FILES_LIST && !at_top() && y >= L.c.y && y < L.c.y + 19 && x < L.c.x + L.lw) {
        /* a column's title: sort by it */
        files_set_sort(x < L.col_size - 70 ? SORT_NAME : x < L.col_kind - 8 ? SORT_SIZE
                       : x < L.col_date - 8 ? SORT_KIND : SORT_DATE);
        return WIN_FILES;
    }
    int hit = hit_item(&L, x, y);
    /* Shift (or Command) adds an item to the selection or takes it out */
    if ((em_modifiers() & (shiftKey | cmdKey)) && hit != SEL_NOTHING) {
        ren_at = 0;
        msg[0] = 0;
        if (hit == UP_ITEM || sel == UP_ITEM) {
            select_only(hit);
        } else {
            ents[hit].on = !ents[hit].on;
            if (ents[hit].on)
                sel = hit;
            else if (sel == hit)
                for (int i = 0; i < nents; i++)
                    if (ents[i].on) {
                        sel = i;
                        break;
                    }
            if (sel >= 0 && !ents[sel].on)
                sel = SEL_NOTHING;
        }
        last_hit = ents[hit].on ? hit : SEL_NOTHING;
        last_when = when;
        return WIN_FILES;
    }
    bool dbl = hit != SEL_NOTHING && hit == last_hit && when - last_when <= GetDblTime();
    /* a second, slower click on the selected item's name: rename it,
     * once it is clear that no double-click follows */
    ren_at = 0;
    if (!dbl && hit >= 0 && hit == sel && npicked() == 1 && on_name(&L, hit, x, y) && can_rename(hit)) {
        ren_at = when + GetDblTime();
        ren_idx = hit;
    }
    last_hit = dbl ? SEL_NOTHING : hit;
    last_when = when;
    msg[0] = 0;
    if (hit >= 0 && ents[hit].on)
        sel = hit;                              /* in the selection: keep it, it may be dragged */
    else if (!(hit == SEL_NOTHING && (em_modifiers() & (shiftKey | cmdKey))))
        select_only(hit);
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
        fail("The folder \"%s\" can't be made", name, r);
    else {
        undo_begin("New Folder");
        undo_made(path);
        set_msg(C_BLACK, "Created \"%s\".%s", name, "");
    }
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
static char vnote[100];        /* Peek: instead of the count of lines */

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
    vnote[0] = 0;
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
    ui_text(c.x + 8, c.y + c.h - 15, vnote[0] ? vnote : st, C_SHADOW);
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
    r = image_decode(data, len, &vpic, &vpw, &vph);
    kfree(data);
    if (r)
        return r;
    ksnprintf(vpath, sizeof vpath, "%s", path);
    return 0;
}

/* ---- Peek (0.94; docs/FILESYSTEM.md) ----
 * What the selected item holds, without opening a program: a picture, a
 * text, a folder's contents, or for anything else what is known about it.
 * WIN_NONE: nothing, or more than one thing, is selected. */
struct peek { char *t; int n, cap, items; };
static void peek_add(struct peek *p, const char *s)
{
    while (*s && p->n < p->cap - 1)
        p->t[p->n++] = *s++;
    p->t[p->n] = 0;
}
static int peek_item(void *ctx, const struct vfs_dirent *d)
{
    struct peek *p = ctx;
    if (d->name[0] == '.' || d->hidden)
        return 0;
    if (p->n > p->cap - 400) {
        peek_add(p, "  and more...\n");
        return 1;
    }
    struct ent e = { .d = *d, .vol = -1 };
    char b[32];
    peek_add(p, "  ");
    peek_add(p, shown(d));
    if (d->dir) {
        peek_add(p, "/");
    } else {
        fmt_size(b, sizeof b, &e);
        peek_add(p, "  (");
        peek_add(p, b);
        peek_add(p, ")");
    }
    peek_add(p, "\n");
    p->items++;
    return 0;
}
static bool looks_like_text(const uint8_t *s, uint32_t n)
{
    uint32_t odd = 0;
    n = MIN(n, 4096u);
    for (uint32_t i = 0; i < n; i++) {
        if (!s[i])
            return false;
        odd += s[i] < 32 && s[i] != '\n' && s[i] != '\r' && s[i] != '\t' && s[i] != 12;
    }
    return n && odd * 50 <= n;
}

enum win_kind files_peek(void)
{
    if (sel < 0 || sel >= nents || npicked() > 1)
        return WIN_NONE;
    struct ent e = ents[sel];
    char path[sizeof cwd], target[sizeof cwd + 260], b[80];
    item_path(&e, path, sizeof path);
    for (int hops = 0; e.vol < 0 && files_is_alias(&e.d) && hops < 5; hops++) {     /* what an alias stands for */
        char keep[sizeof e.d.name];
        struct vfs_dirent d;
        if (!files_alias_target(path, target, sizeof target) || strlen(target) >= sizeof path || vfs_stat(target, &d))
            break;
        ksnprintf(keep, sizeof keep, "%s", e.d.name);
        ksnprintf(path, sizeof path, "%s", target);
        e.d = d;
        if (!e.d.name[0])
            ksnprintf(e.d.name, sizeof e.d.name, "%s", keep);
    }
    enum kind k = kind_of(&e);
    if (k == K_PICTURE && !open_picture(path))
        return WIN_PICTURE;
    viewer_close();
    ksnprintf(vpath, sizeof vpath, "%s", path);
    vline = 0;
    enum { FIRST = 128 * 1024 };                        /* of a long text, the beginning */
    if (k != K_FOLDER && k != K_VOLUME && k != K_APP && e.d.size) {
        struct vfs_file *f = NULL;
        int err;
        uint32_t want = (uint32_t)MIN(e.d.size, (uint64_t)FIRST);
        uint8_t *data = kmalloc(want + 1);
        if (data && (f = vfs_open(path, VFS_DATA, &err)) != NULL) {
            int got = vfs_read(f, data, want);
            vfs_close(f);
            if (got > 0 && looks_like_text(data, (uint32_t)got)) {
                data[got] = 0;
                vtext = (char *)data;
                vlen = (uint32_t)got;
                if (e.d.size > FIRST) {
                    fmt_size(b, sizeof b, &e);
                    ksnprintf(vnote, sizeof vnote, "The first %u KB of %s", FIRST / 1024, b);
                }
                return WIN_TEXT;
            }
        }
        kfree(data);
    }
    struct peek p = { kmalloc(16384), 0, 16384, 0 };
    if (!p.t)
        return WIN_NONE;
    p.t[0] = 0;
    peek_add(&p, shown(&e.d));
    peek_add(&p, "\n\nKind:      ");
    peek_add(&p, kind_names[k]);
    if (k != K_FOLDER) {
        fmt_size(b, sizeof b, &e);
        peek_add(&p, "\nSize:      ");
        peek_add(&p, b);
    }
    if (e.d.year) {
        peek_add(&p, "\nModified:  ");
        fmt_date(b, sizeof b, &e.d);
        peek_add(&p, b);
    }
    if (k == K_OTHER && e.d.creator && dt_get_appl(e.d.creator, cur_vol(), target, sizeof target)) {
        const char *an = target;
        for (const char *c = target; *c; c++)
            if (*c == '/')
                an = c + 1;
        peek_add(&p, "\nOpens in:  ");
        peek_add(&p, an);
    }
    peek_add(&p, "\n");
    if (k == K_FOLDER || k == K_VOLUME) {
        peek_add(&p, "\nInside:\n");
        vfs_list(path, peek_item, &p);
        if (!p.items)
            peek_add(&p, "  nothing\n");
    }
    vtext = p.t;
    vlen = (uint32_t)p.n;
    ksnprintf(vnote, sizeof vnote, "Space: put this away.   Arrow keys: the next item.");
    return WIN_TEXT;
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

/* ---- Recent Items (0.72; docs/DESKTOP.md) ----
 * The folder "Recent Items" holds aliases of the last RECENT_MAX
 * programs and documents opened, newest first in its ".order" file, from
 * which the Indigo menu makes its own list (toolbox/indigomenu.c). */
#define RECENT_DIR "/boot/ninefold/Recent Items"
#define RECENT_ORDER RECENT_DIR "/.order"
#define RECENT_MAX 12
#define RECENT_AMI "/boot/ninefold/Indigo Menu Items/Recent Items"

void files_recent_setup(void)
{
    struct vfs_dirent st;
    if (!vfs_stat(RECENT_AMI, &st) && st.type == ALIAS_TYPE)
        vfs_unlink(RECENT_AMI);                 /* what the menu had until 1.9 */
    if (vfs_stat(RECENT_DIR, &st) == E_NOENT)
        vfs_mkdir(RECENT_DIR);
}

struct recent_old { char (*keep)[VFS_MAX_NAME]; char gone[24][VFS_MAX_NAME]; int n; };

static int recent_old(void *ctx, const struct vfs_dirent *e)
{
    struct recent_old *r = ctx;                 /* keep: RECENT_MAX names, then an empty one */
    if (e->dir || e->type != ALIAS_TYPE || r->n == 24)
        return 0;
    for (int i = 0; r->keep[i][0]; i++)
        if (!strcmp(r->keep[i], e->name))
            return 0;
    ksnprintf(r->gone[r->n++], VFS_MAX_NAME, "%s", e->name);
    return 0;
}

void files_recent_clear(void)
{
    static char none[1][VFS_MAX_NAME];
    static struct recent_old old;
    do {
        old.keep = none;
        old.n = 0;
        vfs_list(RECENT_DIR, recent_old, &old);
        for (int i = 0; i < old.n; i++) {
            char p[sizeof RECENT_DIR + VFS_MAX_NAME + 2];
            ksnprintf(p, sizeof p, RECENT_DIR "/%s", old.gone[i]);
            if (vfs_unlink(p)) {
                old.n = 0;                      /* a disk that won't */
                break;
            }
        }
    } while (old.n);
    vfs_unlink(RECENT_ORDER);
}

static void note_recent(const char *path)
{
    if (path[0] != '/' || prefix(path, RECENT_DIR "/"))
        return;
    static char list[RECENT_MAX + 1][sizeof cwd + 260];
    int n = 0;
    ksnprintf(list[n++], sizeof list[0], "%s", path);
    void *buf;
    uint32_t len;
    if (!vfs_read_file(RECENT_ORDER, &buf, &len, 16384)) {
        char *c = buf;
        while (*c && n < RECENT_MAX) {
            char *e = c;
            while (*e && *e != '\n')
                e++;
            size_t k = (size_t)(e - c);
            if (k && k < sizeof list[0]) {
                memcpy(list[n], c, k);
                list[n][k] = 0;
                if (strcmp(list[n], path))
                    n++;
            }
            c = *e ? e + 1 : e;
        }
        kfree(buf);
    }
    static char out[(RECENT_MAX + 1) * (sizeof cwd + 261)];
    int used = 0;
    static char names[RECENT_MAX + 1][VFS_MAX_NAME];
    memset(names, 0, sizeof names);
    for (int i = 0; i < n; i++) {
        used += ksnprintf(out + used, sizeof out - (size_t)used, "%s\n", list[i]);
        const char *base = list[i];
        for (const char *c = list[i]; *c; c++)
            if (*c == '/')
                base = c + 1;
        struct vfs_dirent st;                   /* "Aura.hqx" is "Aura" in the menu */
        if (!vfs_stat(list[i], &st))
            base = shown(&st);
        for (int k = 1;; k++) {                 /* two "Read Me"s: "Read Me" and "Read Me 2" */
            if (k == 1)
                ksnprintf(names[i], VFS_MAX_NAME, "%s", base);
            else
                ksnprintf(names[i], VFS_MAX_NAME, "%s %d", base, k);
            bool clash = !strcmp(names[i], ".order");
            for (int j = 0; j < i && !clash; j++)
                clash = !strcmp(names[j], names[i]);
            if (!clash)
                break;
        }
    }
    if (vfs_write_file(RECENT_ORDER, out, (uint32_t)used))
        return;                                 /* no folder (a read-only card): no list */
    static struct recent_old old;               /* deleted after the listing, not during it */
    old.keep = names;
    old.n = 0;
    vfs_list(RECENT_DIR, recent_old, &old);
    for (int i = 0; i < old.n; i++) {
        char p[sizeof RECENT_DIR + VFS_MAX_NAME + 2];
        ksnprintf(p, sizeof p, "%s/%s", RECENT_DIR, old.gone[i]);
        vfs_delete(p);
    }
    for (int i = 0; i < n; i++) {
        char at[sizeof RECENT_DIR + VFS_MAX_NAME + 2], was[sizeof cwd + 260];
        ksnprintf(at, sizeof at, "%s/%s", RECENT_DIR, names[i]);
        if (!files_alias_target(at, was, sizeof was) || strcmp(was, list[i]))
            files_write_alias(at, list[i]);
    }
    if (!strcmp(cwd, RECENT_DIR))
        reload();
}

/* Help balloons (0.72): what the item under (x, y) is, or false. */
bool files_help_at(rect_t r, int x, int y, char *out, int cap)
{
    struct layout L;
    layout(r, &L);
    if (x < L.c.x || x >= L.c.x + L.lw || y < L.c.y || y >= L.status_y)
        return false;
    int hit = hit_item(&L, x, y);
    if (hit == UP_ITEM) {
        ksnprintf(out, (size_t)cap, "This goes up to the enclosing folder. Double-click it, or press Command-Up Arrow.");
        return true;
    }
    if (hit < 0 || hit >= nents) {
        ksnprintf(out, (size_t)cap, at_top() ? "This window lists the volumes. Double-click one to open it."
                  : in_bin(cwd) ? "This is the Bin. Choose Empty Bin from the Special menu to delete what is in it for good."
                  : "This is a folder window. Drag items here to move them into this folder.");
        return true;
    }
    const struct ent *e = &ents[hit];
    const char *n = e->d.name;
    if (files_is_alias(&e->d)) {
        ksnprintf(out, (size_t)cap, "\"%s\" is an alias: it stands for another item. Double-click it to open the original.", n);
        return true;
    }
    switch (kind_of(e)) {
    case K_VOLUME:
        ksnprintf(out, (size_t)cap, "\"%s\" is a disk. Double-click it to see what is on it.", n);
        break;
    case K_FOLDER:
        ksnprintf(out, (size_t)cap, "\"%s\" is a folder. Double-click it to open it, or drag items onto it to move them in.", n);
        break;
    case K_APP:
        ksnprintf(out, (size_t)cap, "\"%s\" is an application program. Double-click it to start it.", n);
        break;
    case K_TEXT: case K_PICTURE:
        ksnprintf(out, (size_t)cap, "\"%s\" is a document. Double-click it to open it.", n);
        break;
    case K_IMAGE:
        ksnprintf(out, (size_t)cap, "\"%s\" is a disk image. Double-click it to mount it as a disk.", n);
        break;
    case K_LIBRARY:
        ksnprintf(out, (size_t)cap, "\"%s\" is a shared library that programs use.", n);
        break;
    default:
        ksnprintf(out, (size_t)cap, "\"%s\" is a file. Double-click it to open it with a program that knows it.", n);
        break;
    }
    return true;
}

/* ---- Get Info (0.96's window told about the card; 0.996: docs/DESKTOP.md) ----
 * What is known of one item: its icon and name, kind, size, place and
 * date; for a disk, how full it is. */
static struct {
    char path[sizeof cwd + 260];
    char title[80];
    struct icon32 ic;
    bool has_ic;
    struct ent e;
    uint32_t files, folders;                    /* in a folder */
    uint64_t bytes;
    bool more;                                  /* there were too many to count */
} inf;

/* The files in a folder and the folders below it, a folder at a time */
struct tally { char *q; int head, tail, cap; const char *at; uint64_t until; };

static int tally_item(void *ctx, const struct vfs_dirent *d)
{
    struct tally *t = ctx;
    if (d->name[0] == '.')
        return 0;
    if (timer_us() > t->until) {
        inf.more = true;
        return 1;
    }
    inf.bytes += d->dir ? 0 : d->size + d->rsrc_size;
    if (!d->dir) {
        inf.files++;
        return 0;
    }
    inf.folders++;
    int need = (int)(strlen(t->at) + strlen(d->name) + 2);
    if (t->tail + need > t->cap || need > (int)sizeof inf.path) {
        inf.more = true;
        return 0;
    }
    ksnprintf(t->q + t->tail, (size_t)need, "%s/%s", t->at, d->name);
    t->tail += need;
    return 0;
}

static void tally(const char *path)
{
    enum { CAP = 128 * 1024 };
    struct tally t = { kmalloc(CAP), 0, 0, CAP, NULL, timer_us() + 1500000 };
    if (!t.q)
        return;
    ksnprintf(t.q, CAP, "%s", path);
    t.tail = (int)strlen(path) + 1;
    while (t.head < t.tail && !(inf.more && timer_us() > t.until)) {
        t.at = t.q + t.head;
        t.head += (int)strlen(t.at) + 1;
        vfs_list(t.at, tally_item, &t);
    }
    kfree(t.q);
}

bool files_info_set(const char *path)
{
    memset(&inf, 0, sizeof inf);
    ksnprintf(inf.path, sizeof inf.path, "%s", path);
    struct ent *e = &inf.e;
    e->vol = -1;
    struct vfs_volume *v;
    const char *rel;
    if (vfs_resolve(path, &v, &rel) < 0)
        return false;
    if (!rel[0] || !strcmp(rel, "/")) {
        for (int i = 0; i < vfs_volume_count(); i++)
            if (vfs_volume(i) == v)
                e->vol = i;
        ksnprintf(e->d.name, sizeof e->d.name, "%s", v->name);
        const struct icon32 *g = generic_icon(generic_for(e));
        if (g)
            inf.ic = *g;
        inf.has_ic = g != NULL;
    } else {
        if (vfs_stat(path, &e->d))
            return false;
        const char *n = path;                   /* the name as it is on the disk */
        for (const char *c = path; *c; c++)
            if (*c == '/' && c[1])
                n = c + 1;
        ksnprintf(e->d.name, sizeof e->d.name, "%s", n);
        inf.has_ic = icon_for_path(path, &inf.ic, 0);
        document_icon(e, 0, &inf.ic);
        if (e->d.dir)
            tally(path);
    }
    ksnprintf(inf.title, sizeof inf.title, "%s Info", shown(&e->d));
    return true;
}

/* The item Get Info is about in the front Finder window: the one selected,
 * else the folder shown. */
bool files_info_selection(void)
{
    char path[sizeof inf.path];
    if (sel >= 0 && sel < nents && ents[sel].on)
        item_path(&ents[sel], path, sizeof path);
    else if (!at_top())
        ksnprintf(path, sizeof path, "%s", cwd);
    else
        return false;
    return files_info_set(path);
}

const char *files_info_title(void) { return inf.title[0] ? inf.title : NULL; }

/* 12903234: "12,903,234" */
static void commas(char *b, int n, uint64_t v)
{
    char d[24];
    ksnprintf(d, sizeof d, "%lu", v);
    int len = (int)strlen(d), o = 0;
    for (int i = 0; i < len && o < n - 2; i++) {
        if (i && (len - i) % 3 == 0)
            b[o++] = ',';
        b[o++] = d[i];
    }
    b[o] = 0;
}

static int info_row(rect_t c, int y, const char *label, const char *value)
{
    ui_text(c.x + 108 - ui_text_width(label), y, label, C_SHADOW);
    ui_text_clipped(c.x + 118, y, value, c.w - 134, C_BLACK);
    return y + ui_font_height() + 7;
}

/* The program that opens it, by name */
static bool info_opener(const struct ent *e, char *out, int cap)
{
    char app[sizeof cwd];
    uint32_t type, with = is_document(e) ? e->d.creator : opener(e, &type);
    if (e->d.dir || files_is_alias(&e->d) || kind_of(e) == K_APP || !with || !dt_get_appl(with, 0, app, sizeof app))
        return false;
    const char *n = app;
    for (const char *c = app; *c; c++)
        if (*c == '/')
            n = c + 1;
    ksnprintf(out, (size_t)cap, "%s", n);
    return true;
}

static void info_disk(rect_t c, int y)
{
    char l[100], s[24];
    struct vfs_volume *v = vfs_volume(inf.e.vol);
    if (!v || strcmp(v->name, inf.e.d.name)) {
        ui_text(c.x + 20, y, "This disk is no longer there.", C_BLACK);
        return;
    }
    int64_t fb = vfs_free_bytes(v);
    uint64_t all = vfs_total_bytes(v), room = fb > 0 ? (uint64_t)fb : 0, used = all > room ? all - room : 0;
    enum disk_kind dk = storage_disk_kind(inf.e.vol);
    y = info_row(c, y, "Kind:", dk == DISK_USB ? "USB disk" : dk == DISK_IMAGE ? "Disk image" : "SD card");
    fmt_bytes(s, sizeof s, all);
    y = info_row(c, y, "Capacity:", s);
    fmt_bytes(s, sizeof s, used);
    y = info_row(c, y, "Used:", s);
    fmt_bytes(s, sizeof s, room);
    y = info_row(c, y, "Available:", s);
    rect_t bar = R(c.x + 118, y + 2, c.w - 150, 14);
    int w = all ? (int)(used * (uint64_t)(bar.w - 2) / all) : 0;
    uint32_t tone = all && room * 20 < all ? 0xcc5544 : ROUNDED ? GEL : C_FILL;
    if (!ui_gel_meter(bar, w, tone)) {
        ui_frame(bar, C_BLACK);
        ui_fill(R(bar.x + 1, bar.y + 1, bar.w - 2, bar.h - 2), C_WHITE);
        ui_fill(R(bar.x + 1, bar.y + 1, w, bar.h - 2), tone);
    }
    y += 28;
    ui_rule(c.x + 16, y, c.w - 32);
    y += 10;
    y = info_row(c, y, "Format:", vfs_format_name(v));
    y = info_row(c, y, "Status:", v->writable ? "Items can be changed" : "Locked: items can't be changed");
    if (dk == DISK_IMAGE) {
        info_row(c, y, "Disk image:", v->image);
    } else if (dk != DISK_USB && sd_info.mfg_year) {
        ksnprintf(l, sizeof l, "%s, made in %u", sd_info.sdhc ? "High capacity" : "Standard capacity", sd_info.mfg_year);
        info_row(c, y, "Card:", l);
    }
}

void files_info_draw(rect_t r)
{
    static const char *const kinds[] = { "Disk", "Folder", "Text document", "Picture", "System software", "Disk image",
                                         "Application", "Shared library", "Document" };
    draw_panel_frame(r, "");
    rect_t c = window_content(r);
    struct ent *e = &inf.e;
    enum kind k = kind_of(e);
    char l[sizeof inf.path], s[32], app[VFS_MAX_NAME];
    if (inf.has_ic)
        ui_blit_keyed(c.x + 20 - (ICON - 32) * 3 / 4, c.y + 14 - (ICON - 32) / 2, ICON, ICON, icon_face(&inf.ic, false), ICON);
    ui_text_clipped(c.x + 64, c.y + 22, shown(&e->d), c.w - 80, C_BLACK);
    ui_rule(c.x + 16, c.y + 56, c.w - 32);
    int y = c.y + 68;
    if (e->vol >= 0) {
        info_disk(c, y);
        return;
    }
    bool by = info_opener(e, app, sizeof app);
    if (files_is_alias(&e->d))
        ksnprintf(l, sizeof l, "Alias");
    else if (by && k == K_OTHER)
        ksnprintf(l, sizeof l, "%s document", app);
    else
        ksnprintf(l, sizeof l, "%s", kinds[k]);
    y = info_row(c, y, "Kind:", l);
    char n[32];
    uint64_t b = e->d.dir ? inf.bytes : e->d.size + e->d.rsrc_size;
    fmt_bytes(s, sizeof s, b);
    commas(n, sizeof n, b);
    if (b < 1024)
        ksnprintf(l, sizeof l, "%s", s);
    else
        ksnprintf(l, sizeof l, "%s%s (%s bytes)", inf.more ? "More than " : "", s, n);
    y = info_row(c, y, "Size:", l);
    if (e->d.dir) {
        ksnprintf(l, sizeof l, "%s%u file%s, %u folder%s", inf.more ? "More than " : "", inf.files, inf.files == 1 ? "" : "s",
                  inf.folders, inf.folders == 1 ? "" : "s");
        y = info_row(c, y, "Contains:", l);
    }
    int o = 0, last = 0;                        /* "/A/B/item": "A: B" */
    for (int i = 0; inf.path[i]; i++)
        if (inf.path[i] == '/')
            last = i;
    for (int i = 1; i < last && o < (int)sizeof l - 3; i++) {
        if (inf.path[i] == '/') {
            l[o++] = ':';
            l[o++] = ' ';
        } else {
            l[o++] = inf.path[i];
        }
    }
    l[o] = 0;
    y = info_row(c, y, "Where:", l);
    if (e->d.year) {
        fmt_date(s, sizeof s, &e->d);
        y = info_row(c, y, "Modified:", s);
    }
    if (files_is_alias(&e->d) && files_alias_target(inf.path, l, sizeof l))
        y = info_row(c, y, "Original:", l);
    else if (by)
        y = info_row(c, y, "Opens with:", app);
}
