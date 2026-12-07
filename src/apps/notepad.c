/*
 * Note Pad (original): eight pages of quick notes that save themselves.
 *
 * The pages are kept in /<boot volume>/ninefold/notepad.txt, separated by
 * form feeds, and written when a page is turned, when the window closes,
 * and a few seconds after typing stops. Click the arrows at the bottom
 * (or press Command-[ and Command-]) to turn pages.
 */
#include "apps/app.h"
#include "toolbox/textedit.h"
#include "toolbox/fonts.h"
#include "toolbox/memory.h"
#include "toolbox/dialogs.h"
#include "vfs.h"
#include "heap.h"
#include "timer.h"
#include "kprintf.h"

#define PAGES 8
#define PAGE_MAX 4000
#define BAR 22
#define PAPER 0xfff6b8

enum { M_NEXT = 1, M_PREV = 2, M_CLEAR = 4 };

static TEHandle te;
static WindowPtr win;
static char *pages[PAGES];                /* the other pages' text (kernel heap) */
static int page_len[PAGES];
static int cur;
static bool dirty, loaded;
static uint64_t typed_at;

static int te16(int off) { return (int16_t)rd16(rd32(te) + (uint32_t)off); }

static bool note_path(char *out, int cap)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v)
        return false;
    ksnprintf(out, (size_t)cap, "/%s/ninefold/notepad.txt", v->name);
    return true;
}

/* The page in TextEdit, back into pages[cur]. */
static void stash(void)
{
    int n = te16(teLength);
    char *t = kmalloc((size_t)n + 1);
    if (!t)
        return;
    Handle h = TEGetText(te);
    memcpy(t, G(rd32(h)), (size_t)n);
    kfree(pages[cur]);
    pages[cur] = t;
    page_len[cur] = n;
}

static void show_page(int p)
{
    cur = (p + PAGES) % PAGES;
    TESetText(pages[cur] ? pages[cur] : "", page_len[cur], te);
    TESetSelect(page_len[cur], page_len[cur], te);
    app_inval(win);
}

static void load(void)
{
    loaded = true;
    char p[96];
    void *data;
    uint32_t n;
    if (!note_path(p, sizeof p) || vfs_read_file(p, &data, &n, PAGES * (PAGE_MAX + 2)))
        return;
    const char *s = data;
    int pg = 0, start = 0;
    for (uint32_t i = 0; i <= n && pg < PAGES; i++) {
        if (i == n || s[i] == '\f') {
            int len = MIN((int)i - start, PAGE_MAX);
            char *t = kmalloc((size_t)len + 1);
            if (t) {
                for (int k = 0; k < len; k++)
                    t[k] = s[start + k] == '\n' ? '\r' : s[start + k];
                pages[pg] = t;
                page_len[pg] = len;
            }
            pg++;
            start = (int)i + 1;
        }
    }
    kfree(data);
}

static void save(void)
{
    if (!dirty)
        return;
    stash();
    char p[96];
    if (!note_path(p, sizeof p))
        return;
    int total = PAGES;
    for (int i = 0; i < PAGES; i++)
        total += page_len[i];
    char *buf = kmalloc((size_t)total);
    if (!buf)
        return;
    int k = 0;
    for (int i = 0; i < PAGES; i++) {
        for (int j = 0; j < page_len[i]; j++)
            buf[k++] = pages[i][j] == '\r' ? '\n' : pages[i][j];
        if (i < PAGES - 1)
            buf[k++] = '\f';
    }
    int err = vfs_write_file(p, buf, (uint32_t)k);
    kfree(buf);
    if (err)
        kprintf("notepad: could not save %s: %s\n", p, vfs_strerror(err));
    dirty = false;
}

static void turn(int by)
{
    if (dirty)
        save();
    else
        stash();
    show_page(cur + by);
}

static Rect text_rect(void)
{
    Rect r;
    GetPortRect(&r);
    return app_rect(r.left + 8, r.top + 8, r.right - 8, r.bottom - BAR - 4);
}

static void np_open(WindowPtr w)
{
    win = w;
    if (!loaded)
        load();
    app_rgb_back(PAPER);
    TextFont(kFontSans);
    TextSize(12);
    Rect v = text_rect(), d = v;
    d.bottom = 32000;
    te = TENew(&d, &v);
    TextFont(0);
    TextSize(0);
    show_page(0);
}

static Rect arrow_rect(int which)       /* 0: back, 1: forward */
{
    Rect r;
    GetPortRect(&r);
    return which ? app_rect(r.right - 30, r.bottom - BAR, r.right - 4, r.bottom)
                 : app_rect(r.left + 4, r.bottom - BAR, r.left + 30, r.bottom);
}

static void draw_bar(void)
{
    Rect r;
    GetPortRect(&r);
    Rect bar = app_rect(r.left, r.bottom - BAR, r.right, r.bottom);
    app_rgb(0xf0e090);
    PaintRect(&bar);
    app_rgb(0xc8b860);
    MoveTo(bar.left, bar.top);
    LineTo(bar.right, bar.top);
    app_rgb(0x000000);
    for (int i = 0; i < 2; i++) {         /* little triangles */
        Rect a = arrow_rect(i);
        int cx = (a.left + a.right) / 2, cy = (a.top + a.bottom) / 2;
        PolyHandle p = OpenPoly();
        MoveTo((int16_t)(cx + (i ? -4 : 4)), (int16_t)(cy - 5));
        LineTo((int16_t)(cx + (i ? 4 : -4)), (int16_t)cy);
        LineTo((int16_t)(cx + (i ? -4 : 4)), (int16_t)(cy + 5));
        ClosePoly();
        PaintPoly(p);
        KillPoly(p);
    }
    char s[32];
    ksnprintf(s, sizeof s, "Page %d of %d", cur + 1, PAGES);
    TextFont(kFontSans);
    TextSize(10);
    app_text_centered(&bar, bar.bottom - 7, s);
}

static void np_draw(WindowPtr w)
{
    Rect r;
    GetPortRect(&r);
    app_rgb_back(PAPER);
    EraseRect(&r);
    TEUpdate(&r, te);
    draw_bar();
}

static void np_click(WindowPtr w, Point p, const EventRecord *e)
{
    for (int i = 0; i < 2; i++) {
        Rect a = arrow_rect(i);
        if (PtInRect(p, &a)) {
            turn(i ? 1 : -1);
            return;
        }
    }
    Rect t = text_rect();
    InsetRect(&t, -8, -8);
    if (PtInRect(p, &t))
        TEClick(p, (e->modifiers & shiftKey) != 0, te);
}

static bool np_key(WindowPtr w, const EventRecord *e)
{
    uint8_t c = (uint8_t)(e->message & charCodeMask);
    bool edits = !(c >= 0x1c && c <= 0x1f);
    if (edits && c != 0x08 && c != 0x7f && te16(teLength) >= PAGE_MAX) {
        SysBeep(1);
        return true;
    }
    if (c == 0x03)
        c = '\r';
    TEKey(c, te);
    if (edits) {
        dirty = true;
        typed_at = timer_us();
    }
    return true;
}

static void np_activate(WindowPtr w, bool active)
{
    if (active)
        TEActivate(te);
    else
        TEDeactivate(te);
}

static void np_idle(WindowPtr w)
{
    if (w == FrontWindow())
        TEIdle(te);
    if (dirty && timer_us() - typed_at > 5000000)   /* 5 s after typing stops */
        save();
}

static void np_resized(WindowPtr w)
{
    Rect v = text_rect(), d = v;
    d.bottom = 32000;
    uint32_t b = rd32(te);
    const Rect *rs[2] = { &d, &v };
    for (int i = 0; i < 2; i++) {
        wr16(b + (uint32_t)i * 8, (uint16_t)rs[i]->top);
        wr16(b + (uint32_t)i * 8 + 2, (uint16_t)rs[i]->left);
        wr16(b + (uint32_t)i * 8 + 4, (uint16_t)rs[i]->bottom);
        wr16(b + (uint32_t)i * 8 + 6, (uint16_t)rs[i]->right);
    }
    TECalText(te);
}

static bool np_close(WindowPtr w)
{
    save();
    return true;
}

static void np_command(WindowPtr w, int item)
{
    if (item == M_NEXT)
        turn(1);
    else if (item == M_PREV)
        turn(-1);
    else if (item == M_CLEAR) {
        TESetSelect(0, 32767, te);
        TEDelete(te);
        dirty = true;
        typed_at = timer_us();
    }
}

static bool np_can_edit(WindowPtr w, int cmd)
{
    bool sel = te16(teSelEnd) > te16(teSelStart);
    return cmd == EDIT_PASTE || cmd == EDIT_SELECT_ALL ||
           ((cmd == EDIT_CUT || cmd == EDIT_COPY || cmd == EDIT_CLEAR) && sel);
}

static void np_edit(WindowPtr w, int cmd)
{
    switch (cmd) {
    case EDIT_CUT:   TECut(te); break;
    case EDIT_COPY:  TECopy(te); return;
    case EDIT_PASTE:
        if (TEScrapHandle() && te16(teLength) + (int)GetHandleSize(TEScrapHandle()) > PAGE_MAX) {
            SysBeep(1);
            return;
        }
        TEPaste(te);
        break;
    case EDIT_CLEAR: TEDelete(te); break;
    case EDIT_SELECT_ALL: TESetSelect(0, 32767, te); return;
    }
    dirty = true;
    typed_at = timer_us();
}

const struct app app_notepad = {
    .name = "Note Pad", .width = 280, .height = 260, .min_w = 160, .min_h = 120,
    .left = 360, .top = 470,
    .flags = APP_GROW | APP_FAST_IDLE,
    .menu_title = "Note",
    .menu_items = "Next Page/];Previous Page/[;(-;Clear Page",
    .open = np_open, .draw = np_draw, .click = np_click, .key = np_key, .activate = np_activate,
    .idle = np_idle, .resized = np_resized, .close = np_close, .command = np_command,
    .edit = np_edit, .can_edit = np_can_edit,
};
