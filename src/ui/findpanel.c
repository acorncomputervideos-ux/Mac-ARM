/*
 * What Find found (1.8): every item whose name holds the text, in a list,
 * those that begin with it first. A double-click opens one; Show opens the
 * folder it is in. Find Again still goes from one to the next in the Files
 * window. Original drawing and code.
 */
#include "ui/wm.h"
#include "ui/bigicon.h"
#include "ui/uidraw.h"
#include "toolbox/icons.h"
#include "heap.h"
#include "kprintf.h"

enum { ROW = 22, MOST = 400, BARW = 14 };
static struct found { char *path; const char *name; char where[96], kind[24]; uint32_t *px; bool starts, looked; } *f;
static int n, top, chosen, rows = 13;
static bool more;
static char what[64];

static rect_t list(rect_t c) { return R(c.x + 14, c.y + 34, c.w - 28, rows * ROW + 4); }
static rect_t bar(rect_t c) { rect_t l = list(c); return R(l.x + l.w - BARW - 1, l.y + 1, BARW, l.h - 2); }
static rect_t open_button(rect_t c) { return R(c.x + c.w - 94, c.y + c.h - 34, 80, 22); }
static rect_t show_button(rect_t c) { return R(c.x + c.w - 226, c.y + c.h - 34, 120, 22); }

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int before(const struct found *a, const struct found *b)
{
    if (a->starts != b->starts)
        return a->starts ? -1 : 1;
    const char *x = a->name, *y = b->name;
    while (*x && low((uint8_t)*x) == low((uint8_t)*y))
        x++, y++;
    return low((uint8_t)*x) - low((uint8_t)*y);
}

static bool got(const char *path)
{
    if (n == MOST) {
        more = true;
        return false;
    }
    size_t len = strlen(path) + 1;
    struct found one;
    memset(&one, 0, sizeof one);
    if (!(one.path = kmalloc(len)))
        return false;
    memcpy(one.path, path, len);
    char *s = one.path + len;
    while (s > one.path && s[-1] != '/')
        s--;
    one.name = s;
    one.starts = true;
    for (int i = 0; what[i]; i++)
        one.starts = one.starts && low((uint8_t)s[i]) == low((uint8_t)what[i]);
    int k = 0;                                  /* "/NINEBOOT/Applications" as "NINEBOOT > Applications" */
    for (const char *q = one.path + 1; q < s - 1 && k < (int)sizeof one.where - 4; q++)
        if (*q == '/')
            memcpy(one.where + k, " > ", 3), k += 3;
        else
            one.where[k++] = *q;
    one.where[k] = 0;
    int j = n++;
    for (; j && before(&one, &f[j - 1]) < 0; j--)
        f[j] = f[j - 1];
    f[j] = one;
    return true;
}

/* Look for it everywhere: how many there are. */
int findpanel_look(const char *text)
{
    if (!f && !(f = kzalloc(MOST * sizeof *f)))
        return 0;
    for (int i = 0; i < n; i++) {
        kfree(f[i].path);
        kfree(f[i].px);
    }
    memset(f, 0, MOST * sizeof *f);
    n = top = chosen = 0;
    more = false;
    ksnprintf(what, sizeof what, "%s", text);
    files_find_all(what, got);
    return n;
}

const char *findpanel_path(void) { return n ? f[chosen].path : NULL; }

static void in_view(void)
{
    top = MAX(0, MIN(MIN(chosen, n - rows), MAX(top, chosen - rows + 1)));
    top = MAX(top, chosen - rows + 1);
}

void findpanel_draw(rect_t r)
{
    draw_panel_frame(r, "Found Items");
    rect_t c = window_content(r), l = list(c), b = bar(c);
    char t[140];
    ksnprintf(t, sizeof t, "%s%d item%s with \"%s\" in %s name", more ? "The first " : "", n, n == 1 ? "" : "s", what, n == 1 ? "its" : "their");
    ui_text_clipped(l.x, c.y + 10, t, l.w, C_BLACK);
    ui_fill(l, C_WHITE);
    ui_frame(l, C_LINE);
    int w = l.w - (n > rows ? BARW + 2 : 2);
    for (int i = top; i < n && i < top + rows; i++) {
        struct found *e = &f[i];
        rect_t k = R(l.x + 2, l.y + 2 + (i - top) * ROW, w - 2, ROW);
        bool on = i == chosen;
        if (!e->looked) {                       /* its icon and what it is, as it comes into view */
            static struct icon32 ic;
            e->looked = true;
            if (files_about(e->path, &ic, e->kind, sizeof e->kind) && (e->px = kmalloc(16 * 16 * 4)))
                icon_little(&ic, e->px, false);
        }
        if (on)
            ui_fill(k, C_HILITE);
        else if (i & 1)
            ui_fill(k, 0xf4f5f8);
        if (e->px)
            ui_blit_keyed(k.x + 6, k.y + 3, 16, 16, e->px, 16);
        ui_text_clipped(k.x + 28, k.y + 4, e->name, 176, on ? C_WHITE : C_BLACK);
        ui_text_clipped(k.x + 212, k.y + 4, e->kind, 100, on ? C_WHITE : C_SHADOW);
        ui_text_clipped(k.x + 318, k.y + 4, e->where, k.w - 322, on ? C_WHITE : C_SHADOW);
    }
    if (n > rows) {
        int h = MAX(b.h * rows / n, 24), y = b.y + (b.h - h) * top / (n - rows);
        ui_fill(b, C_PLAT);
        ui_fill(R(b.x + 2, y + 2, b.w - 4, h - 4), C_HILITE);
    }
    ui_text_clipped(l.x, c.y + c.h - 31, "Find Again (Command-G) goes to the next.", 270, C_SHADOW);
    ui_button(show_button(c), "Show in Folder", false);
    ui_button(open_button(c), "Open", true);
}

/* 0: nothing, 1: draw it again, 2: open the one chosen, 3: show it in its folder */
int findpanel_click(rect_t r, int x, int y, bool twice)
{
    static int last = -1;
    rect_t c = window_content(r), l = list(c), b = bar(c);
    if (!n)
        return 0;
    if (rect_contains(open_button(c), x, y))
        return 2;
    if (rect_contains(show_button(c), x, y))
        return 3;
    if (n > rows && rect_contains(b, x, y)) {
        top = MAX(0, MIN((y - b.y) * n / b.h - rows / 2, n - rows));
        return 1;
    }
    int i = top + (y - l.y - 2) / ROW;
    if (!rect_contains(l, x, y) || y < l.y + 2 || i >= MIN(n, top + rows))
        return 0;
    chosen = i;
    twice = twice && last == i;
    last = i;
    return twice ? 2 : 1;
}

int findpanel_key(int ch)
{
    if (!n)
        return 0;
    if (ch == '\r' || ch == 3)
        return 2;
    if (ch == 0x1e || ch == 0x1f)
        chosen = MAX(0, MIN(n - 1, chosen + (ch == 0x1e ? -1 : 1)));
    else if (ch == 0x0b || ch == 0x0c)          /* Page Up, Page Down */
        chosen = MAX(0, MIN(n - 1, chosen + (ch == 0x0b ? -rows : rows)));
    else if (ch == 1 || ch == 4)                /* Home, End */
        chosen = ch == 1 ? 0 : n - 1;
    else
        return 0;
    in_view();
    return 1;
}

bool findpanel_wheel(int by)
{
    int was = top;
    top = MAX(0, MIN(top + by, n - rows));
    return top != was;
}
