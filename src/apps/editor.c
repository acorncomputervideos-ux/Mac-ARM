/*
 * Text Editor (original): edits plain text files with TextEdit.
 *
 * Double-clicking a text file in the Finder opens it here (up to 32,000
 * characters; bigger files open in the read-only viewer). New documents
 * are saved in the Documents folder of the boot volume. Lines end in
 * Return inside TextEdit, as on Mac OS; files keep the line endings they
 * had (LF for new files), and the text is Mac Roman.
 */
#include "apps/app.h"
#include "toolbox/textedit.h"
#include "toolbox/fonts.h"
#include "toolbox/memory.h"
#include "toolbox/dialogs.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"

#define MAXTEXT 32000
#define SBAR 16
#define MARGIN 6

enum { M_NEW = 1, M_SAVE = 2, M_SAVE_AS = 3, M_REVERT = 4, M_MONO = 6 };
enum eol { EOL_LF, EOL_CRLF, EOL_CR };

static TEHandle te;
static ControlHandle sbar;
static WindowPtr win;
static char path[512];                     /* "" for an untitled document */
static bool dirty, mono = true;
static enum eol eol = EOL_LF;
static int top_line;                       /* the first line in view */

static uint32_t terec(void) { return rd32(te); }
static int te16(int off) { return (int16_t)rd16(terec() + (uint32_t)off); }
static int line_h(void) { return te16(teLineHeight); }
static int nlines(void) { return te16(teNLines); }

static void wr_rect(uint32_t a, const Rect *r)
{
    wr16(a, (uint16_t)r->top);
    wr16(a + 2, (uint16_t)r->left);
    wr16(a + 4, (uint16_t)r->bottom);
    wr16(a + 6, (uint16_t)r->right);
}

static Rect view_rect(void)
{
    Rect r;
    app_port_rect(win, &r);
    return app_rect(r.left + MARGIN, r.top + 4, r.right - SBAR - 2, r.bottom - 4);
}

static int lines_in_view(void)
{
    Rect v = view_rect();
    return MAX(1, (v.bottom - v.top) / line_h());
}

static void update_title(void)
{
    char t[300];
    ksnprintf(t, sizeof t, "%s%s", path[0] ? app_leaf(path) : "untitled", dirty ? " \xa5" : "");   /* bullet: unsaved */
    app_set_title(win, t);
}

static void set_dirty(bool d)
{
    if (d != dirty) {
        dirty = d;
        update_title();
    }
}

static void sync_scrollbar(void)
{
    Rect r;
    app_port_rect(win, &r);
    MoveControl(sbar, (int16_t)(r.right - SBAR + 1), (int16_t)(r.top - 1));
    SizeControl(sbar, SBAR, (int16_t)(r.bottom - r.top - SBAR + 2));
    int max = MAX(0, nlines() - lines_in_view() + 1);
    if (GetControlMaximum(sbar) != max)
        SetControlMaximum(sbar, (int16_t)MIN(max, 32767));
    if (GetControlValue(sbar) != top_line)
        SetControlValue(sbar, (int16_t)top_line);
    bool front = win == FrontWindow();
    HiliteControl(sbar, front && max > 0 ? 0 : kControlInactivePart);
}

/* Scroll so that `line` is the first line in view. */
static void scroll_to(int line)
{
    int max = MAX(0, nlines() - lines_in_view() + 1);
    line = MAX(0, MIN(line, max));
    if (line == top_line)
        return;
    TEScroll(0, (int16_t)((top_line - line) * line_h()), te);
    top_line = line;
    SetControlValue(sbar, (int16_t)top_line);
}

/* Keep the caret (the end of the selection) in view. */
static void show_caret(void)
{
    Point p = TEGetPoint((int16_t)te16(teSelEnd), te);
    Rect d;
    d.top = (int16_t)te16(teDestRect);
    int line = (p.v - d.top - 1) / line_h();
    if (line < top_line)
        scroll_to(line);
    else if (line >= top_line + lines_in_view())
        scroll_to(line - lines_in_view() + 1);
}

/* Lay the text out again for the window's size, keeping the scroll. */
static void layout(void)
{
    Rect v = view_rect();
    Rect d = v;
    d.bottom = 32000;
    OffsetRect(&d, 0, (int16_t)(-top_line * line_h()));
    wr_rect(terec() + teDestRect, &d);
    wr_rect(terec() + teViewRect, &v);
    TECalText(te);
    top_line = MIN(top_line, MAX(0, nlines() - 1));
    sync_scrollbar();
}

static void make_te(void)
{
    TextFont(mono ? kFontMono : kFontSans);
    TextSize(mono ? 10 : 12);
    Rect v = view_rect();
    Rect d = v;
    d.bottom = 32000;
    TEHandle old = te;
    te = TENew(&d, &v);
    TextFont(0);
    TextSize(0);
    if (old) {
        Handle h = TEGetText(old);
        HLock(h);
        int ss = (int16_t)rd16(rd32(old) + teSelStart), se = (int16_t)rd16(rd32(old) + teSelEnd);
        TESetText(G(rd32(h)), (int16_t)rd16(rd32(old) + teLength), te);
        HUnlock(h);
        TEDispose(old);
        TESetSelect(ss, se, te);
    }
    top_line = 0;
    if (win == FrontWindow())
        TEActivate(te);
}

/* ---- Files ------------------------------------------------------------ */
static void set_text(const char *s, int n)
{
    TESetText(s, n, te);
    TESetSelect(0, 0, te);
    top_line = 0;
    layout();
    app_inval(win);
}

/* From the file's line endings to Return, and back. */
static int to_te(const uint8_t *in, int n, char *out)
{
    int k = 0, crlf = 0, lf = 0, cr = 0;
    for (int i = 0; i < n; i++) {
        if (in[i] == '\r' && i + 1 < n && in[i + 1] == '\n') {
            crlf++;
            i++;
            out[k++] = '\r';
        } else if (in[i] == '\n') {
            lf++;
            out[k++] = '\r';
        } else {
            if (in[i] == '\r')
                cr++;
            out[k++] = (char)in[i];
        }
    }
    eol = crlf > lf && crlf >= cr ? EOL_CRLF : cr > lf ? EOL_CR : EOL_LF;
    return k;
}

static bool write_to(const char *p)
{
    Handle h = TEGetText(te);
    int n = te16(teLength);
    char *buf = kmalloc((size_t)n * 2 + 1);
    if (!buf) {
        app_alert("There is not enough memory to save the document.");
        return false;
    }
    HLock(h);
    const uint8_t *s = G(rd32(h));
    int k = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] == '\r' && eol != EOL_CR) {
            if (eol == EOL_CRLF)
                buf[k++] = '\r';
            buf[k++] = '\n';
        } else {
            buf[k++] = (char)s[i];
        }
    }
    HUnlock(h);
    int err = vfs_write_file(p, buf, (uint32_t)k);
    kfree(buf);
    if (err) {
        char m[200];
        ksnprintf(m, sizeof m, "The document could not be saved: %s.", vfs_strerror(err));
        app_alert(m);
        return false;
    }
    kprintf("editor: saved %s (%d bytes)\n", p, k);
    return true;
}

static bool save_as(void)
{
    char dir[200], name[80], p[300];
    if (!app_documents_folder(dir, sizeof dir)) {
        app_alert("There is no disk that Ninefold may write to. Add the file ninefold/allow-writes to the SD card.");
        return false;
    }
    if (!app_ask_name("Save the document in Documents as:", path[0] ? app_leaf(path) : "untitled.txt", name, sizeof name))
        return false;
    ksnprintf(p, sizeof p, "%s/%s", dir, name);
    if (!write_to(p))
        return false;
    ksnprintf(path, sizeof path, "%s", p);
    dirty = true;
    set_dirty(false);
    return true;
}

static bool save(void)
{
    if (!path[0])
        return save_as();
    struct vfs_volume *v;
    const char *rel;
    if (vfs_resolve(path, &v, &rel) < 0 || !v->writable)
        return save_as();                   /* a read-only disk: save a copy */
    if (!write_to(path))
        return false;
    set_dirty(false);
    return true;
}

/* Ask about unsaved changes: false if the user cancelled. */
static bool may_discard(void)
{
    if (!dirty)
        return true;
    switch (app_ask_save(path[0] ? app_leaf(path) : "untitled")) {
    case 1:  return save();
    case 2:  return true;
    default: return false;
    }
}

static bool load(const char *p)
{
    void *data;
    uint32_t n;
    int err = vfs_read_file(p, &data, &n, MAXTEXT + 1);
    if (err || n > MAXTEXT) {
        if (!err)
            kfree(data);
        return false;
    }
    char *t = kmalloc(n + 1);
    if (!t) {
        kfree(data);
        return false;
    }
    int k = to_te(data, (int)n, t);
    kfree(data);
    set_text(t, k);
    kfree(t);
    ksnprintf(path, sizeof path, "%s", p);
    dirty = true;
    set_dirty(false);
    return true;
}

bool editor_open_file(const char *p)
{
    struct vfs_dirent de;
    if (vfs_stat(p, &de) || de.size > MAXTEXT)
        return false;
    if (win && wm_is_visible(win) && strcmp(p, path) == 0) {
        app_open(&app_editor);              /* already open: bring it forward */
        return true;
    }
    app_open(&app_editor);
    if (!win)
        return false;
    GrafPtr save_port;
    GetPort(&save_port);
    SetPort(win);
    bool ok = may_discard() && load(p);
    SetPort(save_port);
    return ok || dirty;                     /* cancelled: keep the editor as it was */
}

/* ---- Hooks ------------------------------------------------------------ */
static void ed_open(WindowPtr w)
{
    win = w;
    make_te();
    Rect b = { 0, 0, 100, SBAR };
    sbar = NewControl(w, &b, (const uint8_t *)"", true, 0, 0, 0, scrollBarProc, 0);
    layout();
    update_title();
}

static void ed_draw(WindowPtr w)
{
    Rect r;
    GetPortRect(&r);
    EraseRect(&r);
    TEUpdate(&r, te);
}

static void scroll_action(ControlHandle c, int16_t part)
{
    int page = MAX(1, lines_in_view() - 1);
    switch (part) {
    case inUpButton:   scroll_to(top_line - 1); break;
    case inDownButton: scroll_to(top_line + 1); break;
    case inPageUp:     scroll_to(top_line - page); break;
    case inPageDown:   scroll_to(top_line + page); break;
    case inThumb:      scroll_to(GetControlValue(c)); break;
    }
}

static void ed_click(WindowPtr w, Point p, const EventRecord *e)
{
    ControlHandle c;
    if (FindControl(p, w, &c)) {
        TrackControl(c, p, scroll_action);
        return;
    }
    Rect v = view_rect();
    v.left = (int16_t)(v.left - MARGIN);
    if (PtInRect(p, &v))
        TEClick(p, (e->modifiers & shiftKey) != 0, te);
}

static bool ed_key(WindowPtr w, const EventRecord *e)
{
    uint8_t c = (uint8_t)(e->message & charCodeMask);
    int code = (int)((e->message & keyCodeMask) >> 8);
    if (code == 0x74 || c == 0x0b) { scroll_to(top_line - lines_in_view() + 1); return true; }  /* page up */
    if (code == 0x79 || c == 0x0c) { scroll_to(top_line + lines_in_view() - 1); return true; }  /* page down */
    if (code == 0x73 || c == 0x01) { scroll_to(0); return true; }                               /* home */
    if (code == 0x77 || c == 0x04) { scroll_to(nlines()); return true; }                        /* end */
    if (c == 0x1b)
        return true;
    bool edits = !(c >= 0x1c && c <= 0x1f);
    int len = te16(teLength), sel = te16(teSelEnd) - te16(teSelStart);
    if (edits && c != 0x08 && c != 0x7f && len - sel >= MAXTEXT) {
        SysBeep(1);
        return true;
    }
    if (c == 0x03)
        c = '\r';                            /* Enter */
    TEKey(c, te);
    if (edits)
        set_dirty(true);
    show_caret();
    sync_scrollbar();
    return true;
}

static void ed_activate(WindowPtr w, bool active)
{
    if (active)
        TEActivate(te);
    else
        TEDeactivate(te);
    sync_scrollbar();
}

static void ed_idle(WindowPtr w)
{
    if (w == FrontWindow())
        TEIdle(te);
}

static void ed_resized(WindowPtr w)
{
    layout();
}

static bool ed_close(WindowPtr w)
{
    if (!may_discard())
        return false;
    path[0] = 0;
    set_text("", 0);
    dirty = true;
    set_dirty(false);
    return true;
}

static void ed_command(WindowPtr w, int item)
{
    switch (item) {
    case M_NEW:
        if (may_discard()) {
            path[0] = 0;
            eol = EOL_LF;
            set_text("", 0);
            dirty = true;
            set_dirty(false);
        }
        break;
    case M_SAVE:    save(); break;
    case M_SAVE_AS: save_as(); break;
    case M_REVERT:
        if (path[0] && dirty) {
            char p[sizeof path];
            ksnprintf(p, sizeof p, "%s", path);
            if (!load(p))
                app_alert("The saved document could not be read.");
        }
        break;
    case M_MONO:
        mono = !mono;
        make_te();
        layout();
        app_inval(w);
        break;
    }
}

static void ed_adjust(WindowPtr w, MenuHandle m)
{
    if (path[0] && dirty)
        EnableItem(m, M_REVERT);
    else
        DisableItem(m, M_REVERT);
    CheckItem(m, M_MONO, mono);
}

static bool ed_can_edit(WindowPtr w, int cmd)
{
    bool sel = te16(teSelEnd) > te16(teSelStart);
    switch (cmd) {
    case EDIT_CUT: case EDIT_COPY: case EDIT_CLEAR: return sel;
    case EDIT_PASTE:      return true;
    case EDIT_SELECT_ALL: return te16(teLength) > 0;
    default:              return false;
    }
}

static void ed_edit(WindowPtr w, int cmd)
{
    switch (cmd) {
    case EDIT_CUT:        TECut(te); set_dirty(true); break;
    case EDIT_COPY:       TECopy(te); break;
    case EDIT_PASTE:
        if (TEScrapHandle() && te16(teLength) + (int)GetHandleSize(TEScrapHandle()) > MAXTEXT) {
            app_alert("The document can't be longer than 32,000 characters.");
            return;
        }
        TEPaste(te);
        set_dirty(true);
        break;
    case EDIT_CLEAR:      TEDelete(te); set_dirty(true); break;
    case EDIT_SELECT_ALL: TESetSelect(0, 32767, te); break;
    }
    show_caret();
    sync_scrollbar();
}

const struct app app_editor = {
    .name = "Text Editor", .width = 560, .height = 420, .min_w = 200, .min_h = 120,
    .left = 40, .top = 60,
    .flags = APP_GROW | APP_FAST_IDLE | APP_SCROLLBARS,
    .menu_title = "Text",
    .menu_items = "New Document;Save/S;Save As\xc9;Revert to Saved;(-;Fixed-Width Font",
    .open = ed_open, .draw = ed_draw, .click = ed_click, .key = ed_key, .activate = ed_activate,
    .idle = ed_idle, .resized = ed_resized, .close = ed_close, .command = ed_command,
    .adjust = ed_adjust, .edit = ed_edit, .can_edit = ed_can_edit,
};
