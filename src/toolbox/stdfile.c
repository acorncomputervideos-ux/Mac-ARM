/*
 * Standard File: the Open and Save dialogs. Original code (see
 * stdfile.h); the layout follows the System 7 dialogs that Inside
 * Macintosh: Files, chapter 3, pictures, drawn with Ninefold's own
 * Dialog Manager, controls and QuickDraw. The 'DLOG', 'DITL' and 'ALRT'
 * resources are Ninefold's, in its ROM (tools/mkrom.py), with the
 * resource IDs the Mac used for them.
 *
 * The list is a user item: rows of 16 pixels with a small mark for a
 * folder, a volume or a document, and a scroll bar beside it. The
 * pop-up above it names the folder shown; clicking it lists the folders
 * above, and choosing one goes there. "Desktop" lists the volumes.
 */
#include "toolbox/stdfile.h"
#include "toolbox/dialogs.h"
#include "toolbox/controls.h"
#include "toolbox/quickdraw.h"
#include "toolbox/eventmgr.h"
#include "toolbox/windows.h"
#include "toolbox/theme.h"
#include "toolbox/memory.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"

static char *str_last(const char *s, char c)
{
    const char *r = NULL;
    for (; *s; s++)
        if (*s == c)
            r = s;
    return (char *)r;
}
static char *str_first(const char *s, char c)
{
    for (; *s; s++)
        if (*s == c)
            return (char *)s;
    return NULL;
}

enum { DLOG_GET = -6042, DLOG_PUT = -6043, ALRT_REPLACE = -3996 };
enum { I_OK = 1, I_CANCEL = 2, I_POPUP = 3, I_LIST = 4, I_DESKTOP = 5, I_VOLUME = 6, I_PROMPT = 7, I_NAME = 8 };
enum { ROW = 16, SB = 16, MARK = 22 };
#define SMOOTH (ROUNDED)                /* looks with soft edges: small pictures in colour, the theme's own selection */

struct row {
    uint8_t name[32];
    bool dir, vol, dim;                 /* dim: a file in the Save dialog (not chosen there) */
    uint32_t type;
    uint16_t flags;
    char vfs[VFS_MAX_NAME];
};

static struct {
    DialogPtr d;
    const struct sf_request *rq;
    char dir[512];                      /* the folder shown; "" for the Desktop (the volumes) */
    struct row *r;
    int n, sel, top, rows;
    Rect list, popup;
    ControlHandle sb;
    uint32_t click_when;
    int click_row;
    uint8_t typed[32];
    uint32_t typed_when;
} sf;

static void path_of(int i, char *out, int cap)
{
    if (!sf.dir[0])
        ksnprintf(out, (size_t)cap, "/%s", sf.r[i].vfs);
    else
        ksnprintf(out, (size_t)cap, "%s/%s", sf.dir, sf.r[i].vfs);
}

static bool type_ok(uint32_t type)
{
    if (sf.rq->ntypes < 0)
        return !sf.rq->documents || type != FOUR_CC('A', 'P', 'P', 'L');
    for (int i = 0; i < sf.rq->ntypes; i++)
        if (sf.rq->types[i] == type)
            return true;
    return false;
}

/* ---- the rows ---- */
static void load(void)
{
    kfree(sf.r);
    sf.r = NULL;
    sf.n = 0;
    sf.sel = -1;
    sf.top = 0;
    if (!sf.dir[0]) {
        int nv = vfs_volume_count();
        sf.r = kmalloc(sizeof *sf.r * (size_t)(nv ? nv : 1));
        for (int i = 0; sf.r && i < nv; i++) {
            struct vfs_volume *v = vfs_volume(i);
            struct row *w = &sf.r[sf.n++];
            memset(w, 0, sizeof *w);
            fm_mac_name(v->name, w->name);
            w->dir = w->vol = true;
            ksnprintf(w->vfs, sizeof w->vfs, "%s", v->name);
        }
        return;
    }
    struct fm_item *it;
    int n = fm_list(sf.dir, &it);
    if (n < 0)
        return;
    sf.r = kmalloc(sizeof *sf.r * (size_t)(n ? n : 1));
    for (int i = 0; sf.r && i < n; i++) {
        const struct vfs_dirent *e = &it[i].d;
        struct row w;
        memset(&w, 0, sizeof w);
        memcpy(w.name, it[i].name, 32);
        w.dir = e->dir;
        w.type = e->type;
        w.flags = e->finder_flags;
        ksnprintf(w.vfs, sizeof w.vfs, "%s", e->name);
        if (!w.dir) {
            if (sf.rq->put) {
                w.dim = true;
            } else {
                if (!type_ok(w.type))
                    continue;
                if (sf.rq->hide) {
                    char p[512];
                    ksnprintf(p, sizeof p, "%s/%s", sf.dir, e->name);
                    if (sf.rq->hide(sf.rq->ctx, p))
                        continue;
                }
            }
        }
        sf.r[sf.n++] = w;
    }
    kfree(it);
}

/* ---- drawing ---- */
/* A small picture in colour, 14 wide from h in a row from v. */
static void tint_box(int l, int t, int w, int h, int r, uint32_t top, uint32_t foot, uint32_t line)
{
    theme_box(l, t, l + w, t + h, r, (struct shade){ top, foot }, line, 0, false);
}
static void folder_mark(int16_t h, int16_t v)
{
    if (SMOOTH) {
        tint_box(h, v + 2, 7, 6, 2, 0x9a8cf0, 0x9a8cf0, 0x8272e0);
        tint_box(h, v + 4, 14, 10, 2, 0xb8adff, 0x8272e8, 0x7666d8);
        return;
    }
    Rect r = { (int16_t)(v + 3), h, (int16_t)(v + 13), (int16_t)(h + 14) };
    FrameRect(&r);
    MoveTo(h, (int16_t)(v + 3));
    LineTo((int16_t)(h + 1), (int16_t)(v + 1));
    LineTo((int16_t)(h + 5), (int16_t)(v + 1));
    LineTo((int16_t)(h + 6), (int16_t)(v + 3));
}

static void volume_mark(int16_t h, int16_t v)
{
    if (SMOOTH) {
        tint_box(h, v + 4, 14, 9, 2, 0xf2f2fa, 0xb4b6cc, 0x8e90aa);
        tint_box(h + 9, v + 9, 3, 3, 1, 0x58d070, 0x40b858, 0x40b858);
        return;
    }
    Rect r = { (int16_t)(v + 4), h, (int16_t)(v + 12), (int16_t)(h + 14) };
    FrameRect(&r);
    MoveTo((int16_t)(h + 2), (int16_t)(v + 9));
    LineTo((int16_t)(h + 4), (int16_t)(v + 9));
}

static void doc_mark(int16_t h, int16_t v, bool program, bool dim)
{
    if (SMOOTH && program) {
        tint_box(h + 1, v + 2, 12, 12, 3, dim ? 0xd4d4de : 0x9c86ff, dim ? 0xc4c4d0 : 0x5a3fd8, dim ? 0xb8b8c6 : 0x5236c8);
        tint_box(h + 5, v + 6, 4, 4, 2, 0xffffff, 0xffffff, 0xffffff);
        return;
    }
    if (SMOOTH) {
        tint_box(h + 2, v + 1, 10, 14, 2, 0xffffff, 0xf0f0f8, dim ? 0xc8c8d4 : 0x9a9cb4);
        for (int i = 0; i < 3; i++)
            tint_box(h + 4, v + 5 + i * 3, 6, 1, 0, dim ? 0xdcdce4 : 0xb0a8e8, dim ? 0xdcdce4 : 0xb0a8e8, dim ? 0xdcdce4 : 0xb0a8e8);
        return;
    }
    h += 2;
    MoveTo(h, (int16_t)(v + 1));
    LineTo((int16_t)(h + 6), (int16_t)(v + 1));
    LineTo((int16_t)(h + 9), (int16_t)(v + 4));
    LineTo((int16_t)(h + 9), (int16_t)(v + 14));
    LineTo(h, (int16_t)(v + 14));
    LineTo(h, (int16_t)(v + 1));
    MoveTo((int16_t)(h + 6), (int16_t)(v + 1));
    LineTo((int16_t)(h + 6), (int16_t)(v + 4));
    LineTo((int16_t)(h + 9), (int16_t)(v + 4));
}

static Rect row_rect(int i)
{
    int16_t v = (int16_t)(sf.list.top + 1 + (i - sf.top) * ROW);
    return (Rect){ v, (int16_t)(sf.list.left + 1), (int16_t)(v + ROW), (int16_t)(sf.list.right - SB) };
}

static void draw_row(int i)
{
    if (i < sf.top || i >= sf.top + sf.rows)
        return;
    Rect r = row_rect(i);
    EraseRect(&r);
    if (i >= sf.n)
        return;
    const struct row *w = &sf.r[i];
    RGBColor black = { 0, 0, 0 }, grey = { 0x8000, 0x8000, 0x8000 };
    RGBForeColor(w->dim ? &grey : &black);
    int16_t h = (int16_t)(r.left + 4);
    bool chosen = i == sf.sel && SMOOTH;
    if (chosen) {                       /* the theme's own colour behind it, and white words */
        theme_box(r.left + 1, r.top, r.right - 1, r.bottom, PORCELAIN ? 4 : 0, theme_flatshade(C_FILL), C_FILL, 0, false);
        RGBForeColor(&(RGBColor){ 0xffff, 0xffff, 0xffff });
    }
    if (w->vol)
        volume_mark(h, r.top);
    else if (w->dir)
        folder_mark(h, r.top);
    else
        doc_mark(h, r.top, w->type == FOUR_CC('A', 'P', 'P', 'L'), w->dim);
    MoveTo((int16_t)(r.left + MARK), (int16_t)(r.top + 12));
    DrawString(w->name);
    RGBForeColor(&black);
    if (i == sf.sel && !chosen)
        InvertRect(&r);
}

static void draw_list(DialogPtr d, int16_t item)
{
    (void)d, (void)item;
    Rect f = sf.list;
    f.right = (int16_t)(f.right - SB + 1);
    if (SMOOTH) {
        uint32_t c = PORCELAIN ? 0xd4d5e4 : C_PLAT_DK;
        RGBForeColor(&(RGBColor){ (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) });
    }
    FrameRect(&f);
    RGBForeColor(&(RGBColor){ 0, 0, 0 });
    for (int i = sf.top; i < sf.top + sf.rows; i++)
        draw_row(i);
}

/* the folder's name: the last part of sf.dir, or "Desktop" */
static void dir_name(uint8_t out[32])
{
    static const uint8_t desk[] = "\x07" "Desktop";
    if (!sf.dir[0]) {
        memcpy(out, desk, sizeof desk);
        return;
    }
    const char *s = str_last(sf.dir, '/');
    fm_mac_name(s ? s + 1 : sf.dir, out);
}

static void draw_popup(DialogPtr d, int16_t item)
{
    (void)d, (void)item;
    Rect r = sf.popup;
    if (SMOOTH) {
        theme_box(r.left, r.top, r.right, r.bottom, 6, theme_flatshade(GEL_CLEAR), GEL_LINE, GLASS, true);
        theme_mark(MARK_DOWN, r.right - 22, (r.top + r.bottom) / 2 - 8, theme_mix(0x000000, C_PLAT, 50));
    } else {
        EraseRect(&r);
        FrameRect(&r);
        MoveTo((int16_t)(r.left + 1), r.bottom);
        LineTo(r.right, r.bottom);
        LineTo(r.right, (int16_t)(r.top + 1));
    }
    uint8_t nm[32];
    dir_name(nm);
    int16_t h = (int16_t)(r.left + 6);
    if (sf.dir[0] && !str_first(sf.dir + 1, '/'))
        volume_mark(h, (int16_t)(r.top + 2));
    else
        folder_mark(h, (int16_t)(r.top + 2));
    MoveTo((int16_t)(h + MARK - 2), (int16_t)(r.top + 14));
    DrawString(nm);
    int16_t ax = (int16_t)(r.right - 16), ay = (int16_t)(r.top + 8);   /* the pop-up's triangle */
    for (int k = 0; k < 4 && !SMOOTH; k++) {
        MoveTo((int16_t)(ax + k), (int16_t)(ay + k));
        LineTo((int16_t)(ax + 8 - k), (int16_t)(ay + k));
    }
}

static void set_scroll(void)
{
    int max = sf.n > sf.rows ? sf.n - sf.rows : 0;
    SetControlMaximum(sf.sb, (int16_t)max);
    SetControlValue(sf.sb, (int16_t)sf.top);
    HiliteControl(sf.sb, max ? 0 : 255);
}

static void redraw_list(void)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(sf.d);
    draw_list(sf.d, I_LIST);
    SetPort(save);
}

static void item_text(int16_t item, const uint8_t *s)
{
    int16_t type;
    Handle h;
    Rect box;
    GetDialogItem(sf.d, item, &type, &h, &box);
    SetDialogItemText(h, s);
}

static ControlHandle button(int16_t item)
{
    int16_t type;
    Handle h;
    Rect box;
    GetDialogItem(sf.d, item, &type, &h, &box);
    return h;
}

/* the Open button is for a chosen row; Save for a name */
static void update_ok(void)
{
    if (!sf.rq->put)
        HiliteControl(button(I_OK), sf.sel >= 0 ? 0 : 255);
}

static void show_dir(void)
{
    load();
    uint8_t v[32];
    if (!sf.dir[0]) {
        v[0] = 0;
    } else {
        char vn[64];
        const char *s = sf.dir + 1, *e = str_first(s, '/');
        int k = e ? (int)(e - s) : (int)strlen(s);
        if (k > 63)
            k = 63;
        memcpy(vn, s, (size_t)k);
        vn[k] = 0;
        fm_mac_name(vn, v);
    }
    item_text(I_VOLUME, v);
    if (!sf.rq->put && sf.n)
        sf.sel = 0;
    set_scroll();
    update_ok();
    GrafPtr save;
    GetPort(&save);
    SetPort(sf.d);
    draw_popup(sf.d, I_POPUP);
    SetPort(save);
    redraw_list();
}

static void go(const char *dir)
{
    ksnprintf(sf.dir, sizeof sf.dir, "%s", dir);
    show_dir();
}

static void select_row(int i)
{
    if (i >= sf.n)
        i = sf.n - 1;
    if (i < 0 || sf.r[i].dim)
        return;
    int old = sf.sel;
    sf.sel = i;
    if (i < sf.top)
        sf.top = i;
    else if (i >= sf.top + sf.rows)
        sf.top = i - sf.rows + 1;
    set_scroll();
    (void)old;
    redraw_list();
    update_ok();
}

static void scroll_to(int top)
{
    int max = sf.n > sf.rows ? sf.n - sf.rows : 0;
    if (top > max)
        top = max;
    if (top < 0)
        top = 0;
    if (top == sf.top)
        return;
    sf.top = top;
    SetControlValue(sf.sb, (int16_t)top);
    draw_list(sf.d, I_LIST);
}

static void scroll_action(ControlHandle c, int16_t part)
{
    (void)c;
    switch (part) {
    case inUpButton: scroll_to(sf.top - 1); break;
    case inDownButton: scroll_to(sf.top + 1); break;
    case inPageUp: scroll_to(sf.top - (sf.rows - 1)); break;
    case inPageDown: scroll_to(sf.top + (sf.rows - 1)); break;
    }
}

/* Open the chosen folder or volume (true), or say it is a file (false). */
static bool open_row(void)
{
    if (sf.sel < 0 || !sf.r[sf.sel].dir)
        return false;
    char p[512];
    path_of(sf.sel, p, sizeof p);
    go(p);
    return true;
}

/* The pop-up: the folders above this one, then the Desktop. */
static void popup(void)
{
    char chain[16][512];
    uint8_t names[16][32];
    int n = 0;
    char p[512];
    ksnprintf(p, sizeof p, "%s", sf.dir);
    while (p[0] && n < 15) {
        ksnprintf(chain[n], sizeof chain[n], "%s", p);
        const char *s = str_last(p, '/');
        fm_mac_name(s ? s + 1 : p, names[n]);
        n++;
        char *cut = str_last(p, '/');
        if (!cut || cut == p)
            break;
        *cut = 0;
    }
    chain[n][0] = 0;
    memcpy(names[n], "\x07" "Desktop", 8);
    n++;

    Point tl = { sf.popup.top, sf.popup.left };
    GrafPtr save;
    GetPort(&save);
    SetPort(sf.d);
    LocalToGlobal(&tl);
    Rect wr = { tl.v, tl.h, (int16_t)(tl.v + n * ROW + 2), (int16_t)(tl.h + (sf.popup.right - sf.popup.left)) };
    WindowPtr w = NewWindow(0, &wr, (const uint8_t *)"\0", true, plainDBox, kFirstWindowOfClass, false, 0);
    if (!w) {
        SetPort(save);
        return;
    }
    SetPort(w);
    int hit = -1, shown = -2;
    do {
        if (shown != hit || shown == -2) {
            Rect all = { 0, 0, (int16_t)(n * ROW + 2), (int16_t)(wr.right - wr.left) };
            EraseRect(&all);
            FrameRect(&all);
            for (int i = 0; i < n; i++) {
                int16_t v = (int16_t)(1 + i * ROW);
                if (i == hit && SMOOTH) {
                    theme_box(1, v, wr.right - wr.left - 1, v + ROW, PORCELAIN ? 4 : 0, theme_flatshade(C_FILL), C_FILL, 0, false);
                    RGBForeColor(&(RGBColor){ 0xffff, 0xffff, 0xffff });
                }
                if (i >= n - 2)
                    volume_mark(6, v);
                else
                    folder_mark(6, v);
                MoveTo(6 + MARK - 2, (int16_t)(v + 12));
                DrawString(names[i]);
                RGBForeColor(&(RGBColor){ 0, 0, 0 });
                if (i == hit && !SMOOTH) {
                    Rect r = { v, 1, (int16_t)(v + ROW), (int16_t)(wr.right - wr.left - 1) };
                    InvertRect(&r);
                }
            }
            shown = hit;
        }
        Point m;
        GetMouse(&m);
        hit = m.h >= 0 && m.h < wr.right - wr.left && m.v >= 1 && m.v < 1 + n * ROW ? (m.v - 1) / ROW : -1;
    } while (StillDown());
    DisposeWindow(w);
    SetPort(sf.d);
    if (hit > 0)
        go(chain[hit]);
    SetPort(save);
}

static bool name_ok(const uint8_t *nm, char *why, int cap)
{
    if (!nm[0]) {
        ksnprintf(why, (size_t)cap, "Please type a name.");
        return false;
    }
    for (int i = 1; i <= nm[0]; i++)
        if (nm[i] == ':') {
            ksnprintf(why, (size_t)cap, "A name can't contain a colon.");
            return false;
        }
    if (nm[0] > 31) {
        ksnprintf(why, (size_t)cap, "That name is too long: 31 characters at most.");
        return false;
    }
    return true;
}

static void note(const char *msg)
{
    uint8_t t[256];
    int n = (int)strlen(msg);
    kprintf("stdfile: %s\n", msg);
    if (n > 255)
        n = 255;
    t[0] = (uint8_t)n;
    memcpy(t + 1, msg, (size_t)n);
    ParamText(t, NULL, NULL, NULL);
    StopAlert(130, NULL);               /* the ROM's "^0" alert */
}

/* ---- events ---- */
static bool filter(DialogPtr d, EventRecord *e, int16_t *item)
{
    SetPort(d);
    if (e->what == mouseDown) {
        Point p = e->where;
        GlobalToLocal(&p);
        Rect sbr = sf.list;
        sbr.left = (int16_t)(sbr.right - SB);
        if (PtInRect(p, &sbr)) {
            ControlHandle c;
            int16_t part = FindControl(p, d, &c);
            if (part && c == sf.sb) {
                if (part == inThumb) {
                    TrackControl(c, p, NULL);
                    scroll_to(GetControlValue(c));
                } else {
                    TrackControl(c, p, scroll_action);
                }
            }
            *item = I_LIST;
            return true;
        }
        if (PtInRect(p, &sf.list)) {
            int i = sf.top + (p.v - sf.list.top - 1) / ROW;
            if (i >= 0 && i < sf.n && !sf.r[i].dim) {
                bool dbl = i == sf.click_row && e->when - sf.click_when <= GetDblTime();
                select_row(i);
                sf.click_row = i;
                sf.click_when = e->when;
                if (dbl) {
                    sf.click_row = -1;
                    *item = sf.r[i].dir ? I_LIST : I_OK;
                    if (sf.r[i].dir)
                        open_row();
                    return true;
                }
            }
            *item = I_LIST;
            return true;
        }
        if (PtInRect(p, &sf.popup)) {
            popup();
            *item = I_POPUP;
            return true;
        }
        return false;
    }
    if (e->what == keyDown || e->what == autoKey) {
        uint8_t ch = (uint8_t)(e->message & 0xff);
        if (ch == 0x1E || ch == 0x1F) {                 /* up, down arrows */
            if (e->modifiers & cmdKey) {
                if (ch == 0x1E && sf.dir[0]) {          /* Command-up: the folder above */
                    char p[512];
                    ksnprintf(p, sizeof p, "%s", sf.dir);
                    char *cut = str_last(p, '/');
                    if (cut && cut != p)
                        *cut = 0;
                    else
                        p[0] = 0;
                    go(p);
                } else if (ch == 0x1F) {
                    open_row();
                }
            } else {
                int i = sf.sel < 0 ? 0 : sf.sel + (ch == 0x1E ? -1 : 1);
                while (i >= 0 && i < sf.n && sf.r[i].dim)
                    i += ch == 0x1E ? -1 : 1;
                if (i >= 0 && i < sf.n)
                    select_row(i);
            }
            *item = I_LIST;
            return true;
        }
        if (!sf.rq->put && ch >= 0x20 && ch != 0x7F && !(e->modifiers & cmdKey)) {   /* type to select */
            if (e->when - sf.typed_when > 60 || sf.typed[0] >= 31)
                sf.typed[0] = 0;
            sf.typed[++sf.typed[0]] = ch;
            sf.typed_when = e->when;
            int best = -1;
            for (int i = 0; i < sf.n && best < 0; i++) {
                int k = sf.typed[0] < sf.r[i].name[0] ? sf.typed[0] : sf.r[i].name[0];
                int c = 0;
                for (int j = 1; j <= k && !c; j++) {
                    uint8_t a = sf.r[i].name[j], b = sf.typed[j];
                    if (a >= 'a' && a <= 'z')
                        a = (uint8_t)(a - 32);
                    if (b >= 'a' && b <= 'z')
                        b = (uint8_t)(b - 32);
                    c = a - b;
                }
                if (c > 0 || (c == 0 && sf.r[i].name[0] >= sf.typed[0]))
                    best = i;
            }
            select_row(best < 0 ? sf.n - 1 : best);
            *item = I_LIST;
            return true;
        }
    }
    return false;
}

static void start_dir(struct fm_proc *p)
{
    char path[512];
    if ((p->sf_vref && !fm_path(p, p->sf_vref, (int32_t)p->sf_dir, NULL, path, sizeof path)) ||
        !fm_path(p, 0, 0, NULL, path, sizeof path)) {
        ksnprintf(sf.dir, sizeof sf.dir, "%s", path);
        struct vfs_dirent d;
        const char *slash = sf.dir + 1;
        while (*slash && *slash != '/')
            slash++;
        if (!p->sf_vref && sf.rq->documents && *slash) {     /* the first time: Documents, on the same disk */
            ksnprintf(path, sizeof path, "%s", sf.dir);
            path[slash - sf.dir] = 0;
            size_t n = strlen(path);
            ksnprintf(path + n, sizeof path - n, "/Documents");
            if (!vfs_stat(path, &d) && d.dir)
                ksnprintf(sf.dir, sizeof sf.dir, "%s", path);
        }
        return;
    }
    sf.dir[0] = 0;
}

static void remember_dir(struct fm_proc *p)
{
    int16_t vref;
    int32_t par;
    uint8_t nm[64];
    if (!sf.dir[0] || fm_path_spec(sf.dir, &vref, &par, nm))
        return;
    int32_t id = fm_dir_id(sf.dir);
    if (id > 0)
        p->sf_vref = vref, p->sf_dir = (uint32_t)id;
}

void sf_run(struct fm_proc *p, const struct sf_request *rq, struct sf_reply *out)
{
    memset(out, 0, sizeof *out);
    memset(&sf, 0, sizeof sf);
    sf.rq = rq;
    sf.click_row = -1;
    GrafPtr save;
    GetPort(&save);
    sf.d = GetNewDialog(rq->put ? DLOG_PUT : DLOG_GET, 0, kFirstWindowOfClass);
    if (!sf.d) {
        kprintf("stdfile: no 'DLOG' %d in the ROM\n", rq->put ? DLOG_PUT : DLOG_GET);
        return;
    }
    SetPort(sf.d);
    int16_t type;
    Handle h;
    GetDialogItem(sf.d, I_LIST, &type, &h, &sf.list);
    GetDialogItem(sf.d, I_POPUP, &type, &h, &sf.popup);
    sf.rows = (sf.list.bottom - sf.list.top - 2) / ROW;
    Rect sbr = { sf.list.top, (int16_t)(sf.list.right - SB), sf.list.bottom, sf.list.right };
    sf.sb = NewControl(sf.d, &sbr, (const uint8_t *)"\0", true, 0, 0, 0, scrollBarProc, 0);
    dm_set_user_item(sf.d, I_LIST, draw_list);
    dm_set_user_item(sf.d, I_POPUP, draw_popup);
    SetDialogCancelItem(sf.d, I_CANCEL);
    if (rq->put) {
        static const uint8_t save_as[] = "\x08" "Save as:", untitled[] = "\x08" "untitled";
        item_text(I_PROMPT, rq->prompt && rq->prompt[0] ? rq->prompt : save_as);
        item_text(I_NAME, rq->name ? rq->name : untitled);
        SelectDialogItemText(sf.d, I_NAME, 0, 32767);
    }
    start_dir(p);
    show_dir();
    ShowWindow(sf.d);

    for (;;) {
        int16_t item;
        ModalDialog(filter, &item);
        if (item == I_CANCEL)
            break;
        if (item == I_DESKTOP) {
            go("");
            continue;
        }
        if (item != I_OK)
            continue;
        if (!rq->put) {
            if (sf.sel < 0 || open_row())
                continue;
            path_of(sf.sel, out->path, sizeof out->path);
            out->type = sf.r[sf.sel].type;
            out->flags = sf.r[sf.sel].flags;
            out->good = true;
            break;
        }
        /* Save: a folder chosen in the list opens; else the name typed */
        if (sf.sel >= 0 && sf.r[sf.sel].dir) {
            open_row();
            continue;
        }
        if (!sf.dir[0]) {
            note("Please choose a disk or folder to save in.");
            continue;
        }
        uint8_t nm[256];
        GetDialogItem(sf.d, I_NAME, &type, &h, &sbr);
        GetDialogItemText(h, nm);
        char why[80];
        if (!name_ok(nm, why, sizeof why)) {
            note(why);
            SelectDialogItemText(sf.d, I_NAME, 0, 32767);
            continue;
        }
        int16_t vref;
        int32_t par;
        uint8_t vn[64];
        if (fm_path_spec(sf.dir, &vref, &par, vn))
            continue;
        int32_t dir = fm_dir_id(sf.dir);
        OSErr e = fm_path(p, vref, dir, nm, out->path, sizeof out->path);
        if (e != noErr && e != fnfErr) {
            note("That name can't be used here.");
            continue;
        }
        if (e == noErr) {
            struct vfs_dirent de;
            if (!vfs_stat(out->path, &de) && de.dir) {
                note("A folder with that name is already here; please choose another name.");
                continue;
            }
            nm[nm[0] + 1] = 0;
            ParamText(nm, NULL, NULL, NULL);
            if (CautionAlert(ALRT_REPLACE, NULL) != 1) {
                SelectDialogItemText(sf.d, I_NAME, 0, 32767);
                continue;
            }
            out->replacing = true;
        }
        out->good = true;
        break;
    }
    remember_dir(p);
    DisposeDialog(sf.d);
    sf.d = 0;
    kfree(sf.r);
    sf.r = NULL;
    SetPort(save);
}
