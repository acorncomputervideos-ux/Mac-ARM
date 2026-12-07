/*
 * File browser (a precursor of the Finder's list view) and simple text and
 * picture viewers, on top of the VFS.
 *
 * One click opens: a folder opens in place, ".." goes up, a text file
 * opens in the text viewer and a BMP in the picture viewer.
 */
#include "ui/wm.h"
#include "gfx/bmp.h"
#include "heap.h"
#include "kprintf.h"
#include "vfs.h"

#define MAX_ENTS 256
#define ROW_H 17

struct ent {
    char name[FAT_MAX_NAME];
    uint8_t attr;
    uint32_t size;
    uint16_t wdate;
};

static struct ent *ents;
static int nents, top;
static bool truncated;
static char cwd[512];
static char msg[100];
static color_t msg_col;
static int list_err;

/* ---- small original icons (16x14) -------------------------------------- */
static const char *const folder_rows[] = {
    "K000000 F9aa4dd Lc4caf0 Dfdfdfd",
    "..KKKKK.........",
    ".KLLLLLK........",
    "KFFFFFFFKKKKKKK.",
    "KLLLLLLLLLLLLLLK",
    "KLFFFFFFFFFFFFFK",
    "KLFFFFFFFFFFFFFK",
    "KLFFFFFFFFFFFFFK",
    "KLFFFFFFFFFFFFFK",
    "KLFFFFFFFFFFFFFK",
    "KLFFFFFFFFFFFFFK",
    "KLFFFFFFFFFFFFFK",
    "KFFFFFFFFFFFFFFK",
    ".KKKKKKKKKKKKKK.",
    "................",
};
static const struct pixmap folder_pm = { 16, 14, folder_rows };

static const char *const doc_rows[] = {
    "K000000 Wffffff G999999",
    "..KKKKKKKK......",
    "..KWWWWWWKK.....",
    "..KWWWWWWKWK....",
    "..KWGGGGWKKKK...",
    "..KWWWWWWWWWK...",
    "..KWGGGGGGGWK...",
    "..KWWWWWWWWWK...",
    "..KWGGGGGGGWK...",
    "..KWWWWWWWWWK...",
    "..KWGGGGGGGWK...",
    "..KWWWWWWWWWK...",
    "..KWWWWWWWWWK...",
    "..KKKKKKKKKKK...",
    "................",
};
static const struct pixmap doc_pm = { 16, 14, doc_rows };

static const char *const pic_rows[] = {
    "K000000 Wffffff B5577cc Y e0c050 G33aa55",
    "..KKKKKKKK......",
    "..KWWWWWWKK.....",
    "..KWWWWWWKWK....",
    "..KWWWWWWKKKK...",
    "..KBBBBBBBBBK...",
    "..KBBBYYBBBBK...",
    "..KBBBYYBBBBK...",
    "..KBBBBBBBGBK...",
    "..KBBGBBBGGGK...",
    "..KBGGGBGGGGK...",
    "..KGGGGGGGGGK...",
    "..KWWWWWWWWWK...",
    "..KKKKKKKKKKK...",
    "................",
};
static const struct pixmap pic_pm = { 16, 14, pic_rows };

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

enum kind { K_FOLDER, K_TEXT, K_PICTURE, K_KERNEL, K_OTHER };

static enum kind kind_of(const struct ent *e)
{
    if (e->attr & FAT_ATTR_DIR)
        return K_FOLDER;
    static const char *const text[] = { "txt", "md", "cfg", "ini", "log", "text", "dts", "c", "h", "py" };
    for (unsigned i = 0; i < ARRAY_SIZE(text); i++)
        if (has_ext(e->name, text[i]))
            return K_TEXT;
    if (has_ext(e->name, "bmp"))
        return K_PICTURE;
    if (has_ext(e->name, "img") || has_ext(e->name, "elf"))
        return K_KERNEL;
    return K_OTHER;
}

static const char *const kind_names[] = { "Folder", "Text document", "BMP picture", "Kernel image", "Document" };

static bool at_volume_root(void)
{
    int slashes = 0;
    for (const char *s = cwd; *s; s++)
        slashes += *s == '/';
    return slashes <= 1;
}

const char *files_title(void)
{
    const char *t = cwd;
    for (const char *s = cwd; *s; s++)
        if (*s == '/' && s[1])
            t = s + 1;
    return *t ? t : "Files";
}

static void set_msg(color_t c, const char *fmt, const char *a, const char *b)
{
    ksnprintf(msg, sizeof msg, fmt, a, b);
    msg_col = c;
}

/* ---- listing --------------------------------------------------------------- */
static int collect(void *ctx, const struct fat_dirent *d)
{
    (void)ctx;
    /* Hide dot-files (including macOS "._" and ".Spotlight" clutter) and
     * hidden/system entries, as the Finder would. */
    if (d->name[0] == '.' || (d->attr & (FAT_ATTR_HIDDEN | FAT_ATTR_SYSTEM)))
        return 0;
    if (nents >= MAX_ENTS) {
        truncated = true;
        return 1;
    }
    struct ent *e = &ents[nents++];
    memcpy(e->name, d->name, sizeof e->name);
    e->attr = d->attr;
    e->size = d->size;
    e->wdate = d->wdate;
    return 0;
}

static bool before(const struct ent *a, const struct ent *b)
{
    bool fa = a->attr & FAT_ATTR_DIR, fb = b->attr & FAT_ATTR_DIR;
    if (fa != fb)
        return fa;
    return icmp(a->name, b->name) < 0;
}

static void reload(void)
{
    if (!ents)
        ents = kmalloc(sizeof(struct ent) * MAX_ENTS);
    nents = 0;
    top = 0;
    truncated = false;
    if (!ents) {
        list_err = E_NOMEM;
        return;
    }
    list_err = vfs_list(cwd, collect, NULL);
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
}

void files_open(const char *path)
{
    ksnprintf(cwd, sizeof cwd, "%s", path);
    msg[0] = 0;
    reload();
}

/* ---- drawing ---------------------------------------------------------------- */
struct layout {
    rect_t c;
    int hdr_y, row_y, nrows, status_y;
    int col_name, col_size, col_kind, col_date;
    rect_t up_btn, down_btn;
};

static void layout(rect_t r, struct layout *L)
{
    L->c = window_content(r);
    L->hdr_y = L->c.y + 3;
    L->row_y = L->c.y + 21;
    L->status_y = L->c.y + L->c.h - 19;
    L->nrows = (L->status_y - 2 - L->row_y) / ROW_H;
    L->col_name = L->c.x + 30;
    L->col_size = L->c.x + 380;     /* right edge */
    L->col_kind = L->c.x + 396;
    L->col_date = L->c.x + 510;
    L->down_btn = R(L->c.x + L->c.w - 24, L->status_y + 2, 20, 15);
    L->up_btn = R(L->c.x + L->c.w - 46, L->status_y + 2, 20, 15);
}

static int total_rows(void) { return nents + (at_volume_root() ? 0 : 1); }

static void fmt_size(char *b, int n, const struct ent *e)
{
    if (e->attr & FAT_ATTR_DIR)
        ksnprintf(b, (size_t)n, "--");
    else if (e->size < 1024)
        ksnprintf(b, (size_t)n, "%u bytes", e->size);
    else if (e->size < 1024 * 1024)
        ksnprintf(b, (size_t)n, "%u KB", (e->size + 1023) / 1024);
    else
        ksnprintf(b, (size_t)n, "%u.%u MB", e->size >> 20, ((e->size & 0xFFFFF) * 10) >> 20);
}

static void arrow(rect_t b, bool up, bool enabled)
{
    gfx_fill(b, C_PLAT);
    gfx_frame(b, C_SHADOW);
    gfx_bevel(R(b.x + 1, b.y + 1, b.w - 2, b.h - 2), C_WHITE, C_PLAT_DK);
    color_t c = enabled ? C_BLACK : C_DISABLED;
    for (int i = 0; i < 4; i++) {
        int y = up ? b.y + 5 + i : b.y + 9 - i;
        gfx_hline(b.x + b.w / 2 - i, y, 2 * i + 1, c);
    }
}

void files_draw(rect_t r)
{
    struct layout L;
    char b[64];
    draw_window_frame(r, files_title());
    layout(r, &L);

    gfx_fill(R(L.c.x, L.c.y, L.c.w, 19), C_PLAT_LT);
    gfx_hline(L.c.x, L.c.y + 19, L.c.w, C_PLAT_DK);
    gfx_text(L.col_name, L.hdr_y, "Name", C_BLACK);
    gfx_text(L.col_size - gfx_text_width("Size"), L.hdr_y, "Size", C_BLACK);
    gfx_text(L.col_kind, L.hdr_y, "Kind", C_BLACK);
    gfx_text(L.col_date, L.hdr_y, "Date Modified", C_BLACK);

    if (list_err) {
        ksnprintf(b, sizeof b, "Can't list %s: %s", files_title(), vfs_strerror(list_err));
        gfx_text(L.col_name, L.row_y + 4, b, C_ERROR);
    }
    bool up = !at_volume_root();
    int total = total_rows();
    for (int i = 0; i < L.nrows && top + i < total; i++) {
        int idx = top + i - (up ? 1 : 0);
        int y = L.row_y + i * ROW_H;
        if (i & 1)
            gfx_fill(R(L.c.x, y, L.c.w, ROW_H), 0xf3f3f7);
        if (idx < 0) {
            gfx_pixmap(L.c.x + 8, y + 1, &folder_pm);
            gfx_text(L.col_name, y + 2, "..  (enclosing folder)", C_SHADOW);
            continue;
        }
        struct ent *e = &ents[idx];
        enum kind k = kind_of(e);
        gfx_pixmap(L.c.x + 8, y + 1, k == K_FOLDER ? &folder_pm : k == K_PICTURE ? &pic_pm : &doc_pm);
        draw_text_clipped(L.col_name, y + 2, e->name, L.col_size - 80 - L.col_name, C_BLACK);
        fmt_size(b, sizeof b, e);
        gfx_text(L.col_size - gfx_text_width(b), y + 2, b, C_BLACK);
        gfx_text(L.col_kind, y + 2, kind_names[k], C_BLACK);
        if (e->wdate) {
            ksnprintf(b, sizeof b, "%04u-%02u-%02u", (e->wdate >> 9) + 1980, (e->wdate >> 5) & 15, e->wdate & 31);
            gfx_text(L.col_date, y + 2, b, C_BLACK);
        }
    }

    /* Status bar: item count, free space, writability, last message. */
    gfx_fill(R(L.c.x, L.status_y, L.c.w, L.c.y + L.c.h - L.status_y), C_PLAT_LT);
    gfx_hline(L.c.x, L.status_y, L.c.w, C_PLAT_DK);
    struct vfs_volume *v;
    const char *rel;
    if (msg[0]) {
        gfx_text(L.c.x + 8, L.status_y + 4, msg, msg_col);
    } else if (!vfs_resolve(cwd, &v, &rel)) {
        int64_t fb = fat_free_bytes(v->fat);
        char l[100];
        ksnprintf(l, sizeof l, "%d item%s%s, %lu MB available, %s", nents, nents == 1 ? "" : "s",
                  truncated ? "+" : "", fb > 0 ? (uint64_t)fb >> 20 : 0,
                  v->writable ? "writable" : "read-only");
        gfx_text(L.c.x + 8, L.status_y + 4, l, C_SHADOW);
    }
    arrow(L.up_btn, true, top > 0);
    arrow(L.down_btn, false, top + L.nrows < total);
}

/* ---- clicks ------------------------------------------------------------------ */
static int open_text(const char *path);
static int open_picture(const char *path);

enum win_kind files_click(rect_t r, int x, int y)
{
    struct layout L;
    layout(r, &L);
    int total = total_rows();
    msg[0] = 0;
    if (rect_contains(L.up_btn, x, y)) {
        top = MAX(0, top - (L.nrows - 1));
        return WIN_FILES;
    }
    if (rect_contains(L.down_btn, x, y)) {
        if (top + L.nrows < total)
            top += L.nrows - 1;
        return WIN_FILES;
    }
    if (y < L.row_y || y >= L.row_y + L.nrows * ROW_H || x < L.c.x || x >= L.c.x + L.c.w)
        return WIN_FILES;
    int row = top + (y - L.row_y) / ROW_H;
    if (row >= total)
        return WIN_FILES;
    int idx = row - (at_volume_root() ? 0 : 1);
    if (idx < 0) {                       /* ".." */
        int n = (int)strlen(cwd);
        while (n > 1 && cwd[n - 1] != '/')
            n--;
        cwd[n > 1 ? n - 1 : n] = 0;
        reload();
        return WIN_FILES;
    }
    struct ent *e = &ents[idx];
    char path[sizeof cwd];
    ksnprintf(path, sizeof path, "%s/%s", cwd, e->name);
    switch (kind_of(e)) {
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
        set_msg(C_ERROR, "Can't open \"%s\": %s", e->name, vfs_strerror(err));
        return WIN_FILES;
    }
    case K_PICTURE: {
        int err = open_picture(path);
        if (!err)
            return WIN_PICTURE;
        set_msg(C_ERROR, "Can't open \"%s\": %s", e->name,
                err == E_INVAL ? "not an uncompressed BMP" : vfs_strerror(err));
        return WIN_FILES;
    }
    default:
        set_msg(C_SHADOW, "\"%s\": no viewer for this kind of file yet.%s", e->name, "");
        return WIN_FILES;
    }
}

void files_new_folder(void)
{
    char path[sizeof cwd + 32];
    int r = E_EXIST;
    for (int n = 1; n < 100 && r == E_EXIST; n++) {
        if (n == 1)
            ksnprintf(path, sizeof path, "%s/untitled folder", cwd);
        else
            ksnprintf(path, sizeof path, "%s/untitled folder %d", cwd, n);
        r = vfs_mkdir(path);
    }
    reload();
    const char *leaf = path;
    for (const char *s = path; *s; s++)
        if (*s == '/')
            leaf = s + 1;
    if (r)
        set_msg(C_ERROR, "Couldn't create a folder: %s%s", vfs_strerror(r), "");
    else
        set_msg(C_BLACK, "Created \"%s\".%s", leaf, "");
    kprintf("files: new folder %s: %s\n", path, r ? vfs_strerror(r) : "ok");
}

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
    while (p < vlen && vtext[p] != '\n') {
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
    return p < vlen ? p + 1 : p;
}

static void text_geometry(rect_t r, rect_t *c, int *cols, int *rows)
{
    *c = window_content(r);
    enum gfx_face old = gfx_select_face(GFX_FACE_MONO);    /* 7 pixels wide, like the built-in font */
    *cols = (c->w - 24) / 7;
    *rows = (c->h - 30) / (gfx_font_height() + 2);
    gfx_select_face(old);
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
    enum gfx_face old = gfx_select_face(GFX_FACE_MONO);
    int ln = 0, lh = gfx_font_height() + 2;
    while (p < vlen && ln < vline + rows) {
        p = wrap_next(p, cols, &s, &e);
        if (ln >= vline) {
            int k = 0;
            for (uint32_t i = s; i < e && k < (int)sizeof line - 1; i++) {
                unsigned char ch = (unsigned char)vtext[i];
                if (ch == '\t' || ch == '\r') ch = ' ';
                if (ch >= 0x80) {
                    if ((ch & 0xC0) == 0x80)
                        continue;
                    ch = '?';            /* UTF-8 text: no conversion to Mac Roman yet */
                }
                line[k++] = (char)ch;
            }
            line[k] = 0;
            gfx_text(c.x + 12, c.y + 8 + (ln - vline) * lh, line, C_BLACK);
        }
        ln++;
    }
    gfx_select_face(old);
    int total = count_lines(cols), pages = (total + rows - 1) / rows;
    char st[100];
    ksnprintf(st, sizeof st, "%u bytes   page %d of %d   click the lower half for the next page",
              vlen, vline / rows + 1, pages ? pages : 1);
    gfx_fill(R(c.x, c.y + c.h - 18, c.w, 18), C_PLAT_LT);
    gfx_hline(c.x, c.y + c.h - 18, c.w, C_PLAT_DK);
    gfx_text(c.x + 8, c.y + c.h - 15, st, C_SHADOW);
}

enum win_kind viewer_click_text(rect_t r, int x, int y)
{
    rect_t c;
    int cols, rows;
    (void)x;
    text_geometry(r, &c, &cols, &rows);
    int total = count_lines(cols);
    if (y >= c.y + c.h / 2) {
        if (vline + rows < total)
            vline += rows;
    } else {
        vline = MAX(0, vline - rows);
    }
    return WIN_TEXT;
}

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
            gfx_blit(ox, oy + y, sw, 1, row, sw);
        }
        kfree(row);
    }
    gfx_frame(R(ox - 1, oy - 1, sw + 2, sh + 2), C_SHADOW);
    char l[100];
    ksnprintf(l, sizeof l, "%d x %d pixels%s", vpw, vph, sw != vpw ? " (reduced to fit)" : "");
    gfx_text(c.x + 10, c.y + c.h - 25, vmsg[0] ? vmsg : l, vmsg[0] ? C_BLACK : C_SHADOW);
    draw_button(use_button(c), "Use as Desktop Picture", false);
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
