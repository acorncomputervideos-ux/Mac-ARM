/*
 * TextEdit - original implementation (see textedit.h).
 *
 * Line i holds the characters [lineStarts[i], lineStarts[i+1]). A text
 * that ends in a Return has one more, empty, line, so the caret can be
 * shown on it. A line's Return belongs to it but is not drawn.
 */
#include "toolbox/textedit.h"
#include "toolbox/eventmgr.h"
#include "toolbox/qdint.h"
#include "toolbox/scrap.h"
#include "kprintf.h"

#include "toolbox/theme.h"
#define HILITE_BG (ui_theme.text_hilite)
#define MAXLEN    32000

/* ---- record access ---- */
static uint32_t tb(TEHandle te) { return deref(te); }
static int g16(TEHandle te, int off) { return (int16_t)rd16(tb(te) + (uint32_t)off); }
static void p16(TEHandle te, int off, int v) { wr16(tb(te) + (uint32_t)off, (uint16_t)v); }
static Handle htext(TEHandle te) { return rd32(tb(te) + teHText); }
static int tlen(TEHandle te) { return g16(te, teLength); }
static const uint8_t *txt(TEHandle te) { return G(deref(htext(te))); }   /* until memory moves */
static int nlines(TEHandle te) { return g16(te, teNLines); }
static int lstart(TEHandle te, int i) { return (int16_t)rd16(tb(te) + teLineStarts + 2u * (uint32_t)i); }
static void rect_of(TEHandle te, int off, Rect *r) { rd_rect(tb(te) + (uint32_t)off, r); }

/* The edit record's port, with its text settings; put back afterwards. */
struct tsave { GrafPtr port; int16_t font, size, mode; uint8_t face; };

static void te_begin(TEHandle te, struct tsave *s)
{
    GetPort(&s->port);
    GrafPtr p = rd32(tb(te) + teInPort);
    SetPort(p);
    s->font = (int16_t)rd16(p + gpTxFont);
    s->size = (int16_t)rd16(p + gpTxSize);
    s->mode = (int16_t)rd16(p + gpTxMode);
    s->face = rd8(p + gpTxFace);
    TextFont((int16_t)g16(te, teTxFont));
    TextSize((int16_t)g16(te, teTxSize));
    TextFace(rd8(tb(te) + teTxFace));
    TextMode(srcOr);
}

static void te_end(const struct tsave *s)
{
    TextFont(s->font);
    TextSize(s->size);
    TextMode(s->mode);
    TextFace(s->face);
    SetPort(s->port);
}

static void color(uint32_t rgb)
{
    RGBColor k = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBForeColor(&k);
}

/* width of text[from, to) in the current port */
static int width(TEHandle te, int from, int to)
{
    return to > from ? TextWidth(txt(te), (int16_t)from, (int16_t)(to - from)) : 0;
}

/* end of line i without its Return */
static int line_end(TEHandle te, int i)
{
    int e = lstart(te, i + 1);
    if (e > lstart(te, i) && txt(te)[e - 1] == '\r')
        e--;
    return e;
}

/* ---- line layout ---- */
static void set_lines(TEHandle te, const int16_t *starts, int n)
{
    SetHandleSize(te, teLineStarts + 2 * (n + 1));
    if (MemError())
        return;
    for (int i = 0; i <= n; i++)
        wr16(tb(te) + teLineStarts + 2u * (uint32_t)i, (uint16_t)starts[i]);
    p16(te, teNLines, n);
}

/* Must be called inside te_begin (widths need the font). */
static void calc(TEHandle te)
{
    int len = tlen(te);
    Rect d;
    rect_of(te, teDestRect, &d);
    int maxw = d.right - d.left;
    bool wrap = g16(te, teCrOnly) >= 0;
    int cap = 64, n = 0;
    int16_t *ls = qd_alloc(sizeof *ls * (size_t)cap);
    if (!ls)
        return;
    int start = 0;
    while (start < len) {
        if (n + 2 >= cap) {
            int16_t *bigger = qd_alloc(sizeof *ls * (size_t)cap * 2);
            if (!bigger)
                break;
            memcpy(bigger, ls, sizeof *ls * (size_t)cap);
            qd_free(ls);
            ls = bigger;
            cap *= 2;
        }
        ls[n++] = (int16_t)start;
        const uint8_t *t = txt(te);
        int i = start, w = 0, brk = -1;
        while (i < len && t[i] != '\r') {
            int cw = CharWidth(t[i]);
            if (wrap && w + cw > maxw && i > start) {
                if (t[i] == ' ') {          /* spaces at a break stay on the line */
                    while (i < len && t[i] == ' ')
                        i++;
                    brk = i;
                }
                break;
            }
            w += cw;
            i++;
            if (t[i - 1] == ' ')
                brk = i;
        }
        if (i < len && t[i] == '\r') {
            start = i + 1;
        } else if (i < len) {
            start = brk > start ? brk : i;
        } else {
            start = len;
        }
    }
    if (len == 0 || txt(te)[len - 1] == '\r')
        ls[n++] = (int16_t)len;              /* the empty last line */
    ls[n] = (int16_t)len;
    set_lines(te, ls, n);
    qd_free(ls);
}

void TECalText(TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    calc(te);
    te_end(&s);
}

static int line_of(TEHandle te, int off)
{
    int n = nlines(te);
    for (int i = 0; i < n; i++)
        if (off < lstart(te, i + 1) || i == n - 1)
            return i;
    return 0;
}

/* left edge of line i (justification) */
static int line_x(TEHandle te, int i)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    int just = g16(te, teJust);
    if (just == teFlushDefault || just == teFlushLeft)
        return d.left;
    int w = width(te, lstart(te, i), line_end(te, i)), room = d.right - d.left - w;
    return d.left + (just == teCenter ? room / 2 : room);
}

static Point point_of(TEHandle te, int off)
{
    int i = line_of(te, off);
    if (off > line_end(te, i))
        off = line_end(te, i);
    Rect d;
    rect_of(te, teDestRect, &d);
    return (Point){ (int16_t)(d.top + i * g16(te, teLineHeight)), (int16_t)(line_x(te, i) + width(te, lstart(te, i), off)) };
}

static int offset_of(TEHandle te, Point p)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    int i = (p.v - d.top) / g16(te, teLineHeight);
    if (p.v < d.top)
        i = 0;
    if (i >= nlines(te))
        i = nlines(te) - 1;
    if (i < 0)
        return 0;
    int x = line_x(te, i), e = line_end(te, i);
    const uint8_t *t = txt(te);
    for (int k = lstart(te, i); k < e; k++) {
        int cw = CharWidth(t[k]);
        if (p.h < x + cw / 2)
            return k;
        x += cw;
    }
    return e;
}

/* ---- drawing ---- */
/* Draw lines [first, last] (and, if `rest`, erase the view below the
 * text). Inside te_begin. */
static void draw_lines(TEHandle te, int first, int last, bool rest)
{
    Rect d, v;
    rect_of(te, teDestRect, &d);
    rect_of(te, teViewRect, &v);
    RgnHandle saved = NewRgn(), clip = NewRgn(), vr = NewRgn();
    GetClip(saved);
    RectRgn(vr, &v);
    SectRgn(saved, vr, clip);
    SetClip(clip);
    int lh = g16(te, teLineHeight), asc = g16(te, teFontAscent);
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    bool active = g16(te, teActive) != 0;
    RGBColor fg;
    GetForeColor(&fg);
    for (int i = first; i <= last && i < nlines(te); i++) {
        int top = d.top + i * lh;
        if (top >= v.bottom || top + lh <= v.top)
            continue;
        Rect lr = { (int16_t)top, v.left, (int16_t)(top + lh), v.right };
        EraseRect(&lr);
        int a = lstart(te, i), e = line_end(te, i), x = line_x(te, i);
        bool last_line = i == nlines(te) - 1;
        if (active && ss != se && (ss < lstart(te, i + 1) || last_line) && se > a) {
            int h0 = ss < a ? d.left : x + width(te, a, ss);
            int h1 = se > e ? d.right : x + width(te, a, se);
            Rect hr = { (int16_t)top, (int16_t)h0, (int16_t)(top + lh), (int16_t)h1 };
            color(HILITE_BG);
            PaintRect(&hr);
        }
        RGBForeColor(&fg);
        if (e > a) {
            MoveTo((int16_t)x, (int16_t)(top + asc));
            DrawText(txt(te), (int16_t)a, (int16_t)(e - a));
        }
        if (active && ss == se && g16(te, teCaretState) && line_of(te, ss) == i) {
            Point cp = point_of(te, ss);
            Rect cr = { (int16_t)top, cp.h, (int16_t)(top + lh), (int16_t)(cp.h + 1) };
            PaintRect(&cr);
        }
    }
    if (rest) {
        int bottom = d.top + nlines(te) * lh;
        if (bottom < v.bottom) {
            Rect br = { (int16_t)(bottom > v.top ? bottom : v.top), v.left, v.bottom, v.right };
            EraseRect(&br);
        }
    }
    SetClip(saved);
    DisposeRgn(saved);
    DisposeRgn(clip);
    DisposeRgn(vr);
}

static void redraw(TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    draw_lines(te, 0, nlines(te) - 1, true);
    te_end(&s);
}

void TEUpdate(const Rect *u, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    Rect d;
    rect_of(te, teDestRect, &d);
    int lh = g16(te, teLineHeight);
    int first = (u->top - d.top) / lh, last = (u->bottom - d.top) / lh;
    if (first < 0)
        first = 0;
    draw_lines(te, first, last, true);
    te_end(&s);
}

/* ---- creating ---- */
TEHandle TENew(const Rect *dest, const Rect *view)
{
    TEHandle te = NewHandleClear(teLineStarts + 4);
    if (!te)
        return 0;
    Handle h = NewHandle(0);
    GrafPtr port;
    GetPort(&port);
    FontInfo fi;
    GetFontInfo(&fi);
    uint32_t b = tb(te);
    wr_rect(b + teDestRect, dest);
    wr_rect(b + teViewRect, view);
    wr16(b + teLineHeight, (uint16_t)(fi.ascent + fi.descent + fi.leading));
    wr16(b + teFontAscent, (uint16_t)fi.ascent);
    wr32(b + teHText, h);
    wr16(b + teTxFont, rd16(port + gpTxFont));
    wr8(b + teTxFace, rd8(port + gpTxFace));
    wr16(b + teTxMode, rd16(port + gpTxMode));
    wr16(b + teTxSize, rd16(port + gpTxSize));
    wr32(b + teInPort, port);
    wr16(b + teCaretState, 0xff);
    TECalText(te);
    return te;
}

void TEDispose(TEHandle te)
{
    if (!te)
        return;
    DisposeHandle(htext(te));
    DisposeHandle(te);
}

Handle TEGetText(TEHandle te) { return htext(te); }

void TESetText(const void *text, int32_t length, TEHandle te)
{
    if (length > MAXLEN)
        length = MAXLEN;
    SetHandleSize(htext(te), length);
    if (MemError())
        return;
    memcpy(G(deref(htext(te))), text, (size_t)length);
    p16(te, teLength, (int)length);
    p16(te, teSelStart, (int)length);
    p16(te, teSelEnd, (int)length);
    TECalText(te);
}

/* ---- selection and activation ---- */
static void caret_on(TEHandle te)
{
    p16(te, teCaretState, 0xff);
    wr32(tb(te) + teCaretTime, TickCount());
}

void TESetSelect(int32_t start, int32_t end, TEHandle te)
{
    int len = tlen(te);
    start = start < 0 ? 0 : start > len ? len : start;
    end = end < 0 ? 0 : end > len ? len : end;
    if (start > end) {
        int32_t t = start;
        start = end;
        end = t;
    }
    p16(te, teSelStart, (int)start);
    p16(te, teSelEnd, (int)end);
    caret_on(te);
    if (g16(te, teActive))
        redraw(te);
}

void TEActivate(TEHandle te)
{
    if (g16(te, teActive))
        return;
    p16(te, teActive, 1);
    caret_on(te);
    redraw(te);
}

void TEDeactivate(TEHandle te)
{
    if (!g16(te, teActive))
        return;
    p16(te, teActive, 0);
    redraw(te);
}

void TEIdle(TEHandle te)
{
    if (!g16(te, teActive) || g16(te, teSelStart) != g16(te, teSelEnd))
        return;
    uint32_t now = TickCount();
    if (now - rd32(tb(te) + teCaretTime) < GetCaretTime())
        return;
    wr32(tb(te) + teCaretTime, now);
    p16(te, teCaretState, g16(te, teCaretState) ? 0 : 0xff);
    struct tsave s;
    te_begin(te, &s);
    int i = line_of(te, g16(te, teSelStart));
    draw_lines(te, i, i, false);
    te_end(&s);
}

/* ---- editing ---- */
/* Replace the selection with n native bytes; the caret ends after them. */
static void replace(TEHandle te, const uint8_t *src, int n)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), len = tlen(te);
    if (len - (se - ss) + n > MAXLEN)
        n = MAXLEN - (len - (se - ss));
    if (n < 0)
        n = 0;
    int nl = len - (se - ss) + n;
    Handle h = htext(te);
    if (nl > len) {
        SetHandleSize(h, nl);
        if (MemError())
            return;
    }
    uint8_t *t = G(deref(h));
    memmove(t + ss + n, t + se, (size_t)(len - se));
    if (n)
        memcpy(t + ss, src, (size_t)n);
    if (nl < len)
        SetHandleSize(h, nl);
    p16(te, teLength, nl);
    p16(te, teSelStart, ss + n);
    p16(te, teSelEnd, ss + n);
    caret_on(te);
    TECalText(te);
    redraw(te);
}

void TEInsert(const void *text, int32_t length, TEHandle te)
{
    /* Inserts before the selection, which keeps its place after the text. */
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    p16(te, teSelEnd, ss);
    uint8_t *copy = qd_alloc((size_t)(length > 0 ? length : 1));
    if (!copy)
        return;
    memcpy(copy, text, (size_t)length);
    replace(te, copy, (int)length);
    qd_free(copy);
    int n = g16(te, teSelStart) - ss;
    TESetSelect(ss + n, se + n, te);
}

void TEDelete(TEHandle te)
{
    if (g16(te, teSelStart) != g16(te, teSelEnd))
        replace(te, NULL, 0);
}

static void move_caret(TEHandle te, int off)
{
    TESetSelect(off, off, te);
}

void TEKey(uint8_t key, TEHandle te)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd), len = tlen(te);
    switch (key) {
    case 0x08:                              /* backspace */
        if (ss == se && ss > 0)
            p16(te, teSelStart, ss - 1);
        TEDelete(te);
        return;
    case 0x7f:                              /* forward delete */
        if (ss == se && se < len)
            p16(te, teSelEnd, se + 1);
        TEDelete(te);
        return;
    case 0x1c:                              /* left */
        move_caret(te, ss != se ? ss : ss - 1);
        return;
    case 0x1d:                              /* right */
        move_caret(te, ss != se ? se : se + 1);
        return;
    case 0x1e:                              /* up */
    case 0x1f: {                            /* down */
        struct tsave s;
        te_begin(te, &s);
        Point p = point_of(te, key == 0x1e ? ss : se);
        int lh = g16(te, teLineHeight);
        p.v = (int16_t)(p.v + (key == 0x1e ? -lh : lh) + lh / 2);
        int i = line_of(te, key == 0x1e ? ss : se);
        int off = key == 0x1e && i == 0 ? 0 : key == 0x1f && i == nlines(te) - 1 ? len : offset_of(te, p);
        te_end(&s);
        move_caret(te, off);
        return;
    }
    default:
        replace(te, &key, 1);
    }
}

/* ---- the TextEdit scrap and the desk scrap ----
 * TextEdit's own scrap is the handle and length in low memory
 * (TEScrpHandle, TEScrpLength), so programs that reach it there see it.
 * Copying text also puts it on the desk scrap (the Clipboard), so other
 * applications can paste it; TEFromScrap and TEToScrap move text between
 * the two, as in Inside Macintosh. */
#define LM_TEScrpLength 0xAB0u
#define LM_TEScrpHandle 0xAB4u

static Handle te_scrap(void)
{
    Handle h = rd32(LM_TEScrpHandle);
    if (!h) {
        THz z = GetZone();
        SetZone(SystemZone());
        h = NewHandle(0);
        SetZone(z);
        wr32(LM_TEScrpHandle, h);
        wr16(LM_TEScrpLength, 0);
    }
    return h;
}

void TECopy(TEHandle te)
{
    int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
    if (ss == se)
        return;
    Handle h = te_scrap();
    if (!h)
        return;
    SetHandleSize(h, se - ss);
    if (MemError())
        return;
    memcpy(G(deref(h)), txt(te) + ss, (size_t)(se - ss));
    wr16(LM_TEScrpLength, (uint16_t)(se - ss));
    scrap_put_text(G(deref(h)), se - ss);
}

void TECut(TEHandle te)
{
    TECopy(te);
    TEDelete(te);
}

void TEPaste(TEHandle te)
{
    Handle h = rd32(LM_TEScrpHandle);
    if (!h || !deref(h))
        return;
    int n = (int16_t)rd16(LM_TEScrpLength);
    int size = (int)GetHandleSize(h);
    if (n < 0 || n > size)
        n = size;
    uint8_t *copy = qd_alloc((size_t)(n > 0 ? n : 1));
    if (!copy)
        return;
    memcpy(copy, G(deref(h)), (size_t)n);
    replace(te, copy, n);
    qd_free(copy);
}

Handle TEScrapHandle(void) { return te_scrap(); }

OSErr TEFromScrap(void)
{
    Handle h = te_scrap();
    if (!h)
        return memFullErr;
    int32_t n = GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), NULL);
    if (n < 0)
        return (OSErr)n;
    if (n > MAXLEN) {
        n = MAXLEN;
        SetHandleSize(h, n);
    }
    wr16(LM_TEScrpLength, (uint16_t)n);
    return noErr;
}

OSErr TEToScrap(void)
{
    Handle h = te_scrap();
    if (!h)
        return memFullErr;
    int32_t e = ZeroScrap();
    if (e)
        return (OSErr)e;
    int n = (int16_t)rd16(LM_TEScrpLength);
    if (n < 0 || n > GetHandleSize(h))
        n = (int)GetHandleSize(h);
    HLock(h);
    e = PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), deref(h));
    HUnlock(h);
    return (OSErr)e;
}

/* ---- the mouse ---- */
static bool word_char(uint8_t c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80 || c == '_' || c == '\''; }

static void word_at(TEHandle te, int off, int *a, int *b)
{
    const uint8_t *t = txt(te);
    int len = tlen(te);
    *a = *b = off;
    if (off < len && word_char(t[off])) {
        while (*a > 0 && word_char(t[*a - 1]))
            (*a)--;
        while (*b < len && word_char(t[*b]))
            (*b)++;
    } else if (off > 0 && word_char(t[off - 1])) {
        while (*a > 0 && word_char(t[*a - 1]))
            (*a)--;
    } else if (off < len) {
        *b = off + 1;
    }
}

void TEClick(Point pt, bool extend, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    int off = offset_of(te, pt);
    te_end(&s);
    uint32_t now = TickCount();
    bool dbl = now - rd32(tb(te) + teClickTime) <= GetDblTime() && g16(te, teClickLoc) == off;
    wr32(tb(te) + teClickTime, now);
    p16(te, teClickLoc, off);
    int anchor0, anchor1;                   /* the part that stays selected */
    if (dbl) {
        word_at(te, off, &anchor0, &anchor1);
    } else if (extend) {
        int ss = g16(te, teSelStart), se = g16(te, teSelEnd);
        anchor0 = anchor1 = off < (ss + se) / 2 ? se : ss;
    } else {
        anchor0 = anchor1 = off;
    }
    int a = anchor0 < off ? anchor0 : off, b = anchor1 > off ? anchor1 : off;
    TESetSelect(a, b, te);
    EventRecord e;
    while (Button()) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = up ? e.where : em_mouse();
        te_begin(te, &s);
        GlobalToLocal(&p);
        int o = offset_of(te, p);
        te_end(&s);
        int na, nb;
        if (dbl) {
            int w0, w1;
            word_at(te, o, &w0, &w1);
            na = w0 < anchor0 ? w0 : anchor0;
            nb = w1 > anchor1 ? w1 : anchor1;
        } else {
            na = o < anchor0 ? o : anchor0;
            nb = o > anchor1 ? o : anchor1;
        }
        if (na != g16(te, teSelStart) || nb != g16(te, teSelEnd))
            TESetSelect(na, nb, te);
        if (up)
            break;
    }
}

/* ---- the rest ---- */
void TEScroll(int16_t dh, int16_t dv, TEHandle te)
{
    Rect d;
    rect_of(te, teDestRect, &d);
    OffsetRect(&d, dh, dv);
    wr_rect(tb(te) + teDestRect, &d);
    redraw(te);
}

void TESetAlignment(int16_t just, TEHandle te)
{
    p16(te, teJust, just);
}

int16_t TEGetOffset(Point pt, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    int o = offset_of(te, pt);
    te_end(&s);
    return (int16_t)o;
}

Point TEGetPoint(int16_t offset, TEHandle te)
{
    struct tsave s;
    te_begin(te, &s);
    Point p = point_of(te, offset);
    p.v = (int16_t)(p.v + g16(te, teFontAscent));     /* the baseline, as on the Mac */
    te_end(&s);
    return p;
}

void TETextBox(const void *text, int32_t length, const Rect *box, int16_t just)
{
    TEHandle te = TENew(box, box);
    if (!te)
        return;
    TESetAlignment(just, te);
    TESetText(text, length, te);
    TEUpdate(box, te);
    TEDispose(te);
}
