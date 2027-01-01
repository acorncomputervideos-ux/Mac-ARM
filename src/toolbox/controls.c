/*
 * Control Manager - original implementation (see controls.h).
 */
#include "toolbox/controls.h"
#include "toolbox/eventmgr.h"
#include "toolbox/fonts.h"
#include "toolbox/menus.h"
#include "toolbox/qdint.h"
#include "toolbox/resource.h"
#include "kprintf.h"

/* Platinum */
#include "toolbox/theme.h"
#define C_SHADOW   0x555555

#define SB_W 16                 /* scroll bar arrow box and thumb size */

enum ck { CK_BUTTON, CK_CHECK, CK_RADIO, CK_SCROLL, CK_PROGRESS, CK_SEPARATOR, CK_GROUP, CK_POPUP, CK_NONE };

/* ---- record access ---- */
static uint32_t cb(ControlHandle c) { return deref(c); }
static int16_t f16(ControlHandle c, int off) { return (int16_t)rd16(cb(c) + (uint32_t)off); }
static void s16(ControlHandle c, int off, int v) { wr16(cb(c) + (uint32_t)off, (uint16_t)v); }
static int proc_of(ControlHandle c) { return (int)(int32_t)rd32(cb(c) + contrlDefProc); }
static WindowPtr owner_of(ControlHandle c) { return rd32(cb(c) + contrlOwner); }
static bool visible(ControlHandle c) { return rd8(cb(c) + contrlVis) != 0; }
static int hil(ControlHandle c) { return rd8(cb(c) + contrlHilite); }
void GetControlBounds(ControlHandle c, Rect *r) { rd_rect(cb(c) + contrlRect, r); }

static enum ck kind(ControlHandle c)
{
    int p = proc_of(c);
    if (p >= 0 && p < 16)
        return (p & 7) == 1 ? CK_CHECK : (p & 7) == 2 ? CK_RADIO : CK_BUTTON;
    if ((p >= 16 && p < 32) || (p >= 384 && p < 400))
        return CK_SCROLL;
    if (p >= 80 && p < 96)
        return CK_PROGRESS;
    if (p >= 144 && p < 160)
        return CK_SEPARATOR;
    if (p >= 160 && p < 176)
        return CK_GROUP;
    if (p >= popupMenuProc && p < popupMenuProc + 16)
        return CK_POPUP;
    if (p == 368) return CK_BUTTON;
    if (p == 369) return CK_CHECK;
    if (p == 370) return CK_RADIO;
    return CK_NONE;
}

/* ---- 68k control definitions ----
 * A control whose definition ID (procID >> 4) is none of the built-in
 * ones uses the 'CDEF' of that ID, if there is one and a caller (the 68k
 * dispatcher) is set. contrlDefProc keeps the procID; the definition is
 * kept here, with the application it belongs to. */
#define MAXCUSTOM 64
static struct { ControlHandle c; Handle def; void *owner; } custom[MAXCUSTOM];
static struct wm_defs defs;
void cm_set_defs(const struct wm_defs *d) { defs = *d; }

static int custom_slot(ControlHandle c)
{
    for (int i = 0; i < MAXCUSTOM; i++)
        if (c && custom[i].c == c)
            return i;
    return -1;
}
static bool is_custom(ControlHandle c) { return custom_slot(c) >= 0; }

static int32_t cdef(ControlHandle c, int16_t msg, int32_t param)
{
    int i = custom_slot(c);
    if (i < 0 || !defs.call)
        return 0;
    return defs.call(custom[i].owner, custom[i].def, (int16_t)(proc_of(c) & 15), c, msg, param);
}

static void attach_def(ControlHandle c)
{
    int id = (uint16_t)proc_of(c) >> 4;
    if (kind(c) != CK_NONE || !defs.call)
        return;
    Handle h = GetResource(FOUR_CC('C', 'D', 'E', 'F'), (int16_t)id);
    if (!h || !deref(h))
        return;
    for (int i = 0; i < MAXCUSTOM; i++)
        if (!custom[i].c) {
            HLock(h);
            custom[i].c = c;
            custom[i].def = h;
            custom[i].owner = defs.owner ? defs.owner() : NULL;
            return;
        }
}

static void detach_def(ControlHandle c)
{
    int i = custom_slot(c);
    if (i >= 0)
        custom[i].c = 0;
}

static int32_t pt_param(Point p) { return (int32_t)((uint32_t)(uint16_t)p.v << 16 | (uint16_t)p.h); }

static bool use_wfont(ControlHandle c)
{
    int p = proc_of(c);
    if (p >= popupMenuProc && p < popupMenuProc + 16)
        return (p & popupUseWFont) != 0;
    return p >= 0 && p < 16 && (p & useWFont);
}

/* Ninefold keeps a small flags word in contrlData for push buttons. */
#define CF_DEFAULT 1
static int flags(ControlHandle c) { Handle d = rd32(cb(c) + contrlData); return d ? rd16(deref(d)) : 0; }

/* A pop-up menu control's contrlData is a handle to its private data:
 * the menu's handle (4) and ID (2), as Inside Macintosh: Macintosh
 * Toolbox Essentials describes it, then Ninefold's own: the title width
 * (2) and the title's justification and style (2), from the CNTL's
 * maximum and initial value, which become the item count and choice. */
enum { PP_MENU = 0, PP_ID = 4, PP_TW = 6, PP_JUST = 8, PP_SIZE = 10 };
static uint32_t pp(ControlHandle c) { Handle d = rd32(cb(c) + contrlData); return d ? deref(d) : 0; }
static MenuHandle popup_menu(ControlHandle c) { uint32_t d = pp(c); return d ? rd32(d + PP_MENU) : 0; }

/* native action procedures, by control */
#define MAXACT 64
static struct { ControlHandle c; ControlActionProcPtr fn; } acts[MAXACT];

/* ---- drawing helpers ---- */
static void color(uint32_t rgb)
{
    RGBColor k = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBForeColor(&k);
}

static void fill(int l, int t, int r, int b, uint32_t rgb)
{
    Rect x = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    color(rgb);
    PaintRect(&x);
}

static void frame(const Rect *r, uint32_t rgb) { color(rgb); FrameRect(r); }

static void bevel(int l, int t, int r, int b, uint32_t light, uint32_t dark)
{
    if (theme_flat())
        return;
    fill(l, t, r - 1, t + 1, light);
    fill(l, t, l + 1, b - 1, light);
    fill(l + 1, b - 1, r, b, dark);
    fill(r - 1, t + 1, r, b, dark);
}


/* Drawing happens in the owner's port with the control font; the port's
 * colours, pen and text settings are put back afterwards. */
struct saved { GrafPtr port; RGBColor fg, bk; int16_t font, face, size; };

static void begin(ControlHandle c, struct saved *s)
{
    GetPort(&s->port);
    WindowPtr w = owner_of(c);
    SetPort(w);
    GetForeColor(&s->fg);
    GetBackColor(&s->bk);
    s->font = (int16_t)rd16(w + gpTxFont);
    s->face = rd8(w + gpTxFace);
    s->size = (int16_t)rd16(w + gpTxSize);
    PenNormal();
    if (!use_wfont(c)) {
        TextFont(systemFont);
        TextSize(12);
        TextFace(normal);
    }
}

static void end(const struct saved *s)
{
    RGBForeColor(&s->fg);
    RGBBackColor(&s->bk);
    TextFont(s->font);
    TextFace(s->face);
    TextSize(s->size);
    PenNormal();
    SetPort(s->port);
}

static void title_at(ControlHandle c, int h, int v, uint32_t rgb)
{
    color(rgb);
    MoveTo((int16_t)h, (int16_t)v);
    DrawString(G(cb(c) + contrlTitle));
}

/* Baseline that centres one line of text vertically in [top, bottom). */
static int baseline(int top, int bottom)
{
    FontInfo fi;
    GetFontInfo(&fi);
    return top + (bottom - top - fi.ascent - fi.descent) / 2 + fi.ascent;
}

/* ---- the Platinum control definition ---- */
static void draw_button(ControlHandle c, const Rect *r)
{
    bool active = hil(c) != kControlInactivePart, pressed = hil(c) == inButton;
    int tw = StringWidth(G(cb(c) + contrlTitle)), tx = (r->left + r->right - tw) / 2;
    if (ROUNDED) {                          /* the default button is the coloured one */
        bool def = (flags(c) & CF_DEFAULT) && active;
        theme_box(r->left, r->top, r->right, r->bottom, 12, theme_flatshade(pressed ? C_PRESSED : def ? GEL : active ? GEL_CLEAR : C_PLAT_LT), active ? def || pressed ? GEL_DEEP : GEL_LINE : GEL_FAINT, GLASS, active);
        title_at(c, tx, baseline(r->top, r->bottom), pressed ? 0xffffff : def ? GEL_WORDS : active ? 0x000000 : C_DISABLED);
        return;
    }
    if (LOOK == LOOK_SLAB) {
        if (flags(c) & CF_DEFAULT)
            fill(r->left - 3, r->top - 3, r->right + 3, r->bottom + 3, active ? 0x16171b : C_PLAT_DK);
        fill(r->left, r->top, r->right, r->bottom, pressed ? 0xe4e6ea : C_PLAT);
        frame(r, 0x16171b);
        for (int i = 1; i <= (pressed ? 1 : 2); i++)
            bevel(r->left + i, r->top + i, r->right - i, r->bottom - i, pressed ? C_PLAT_DK : i == 1 ? 0xffffff : 0xd6d9de, pressed ? 0xffffff : i == 1 ? 0x44474e : C_PLAT_DK);
        title_at(c, tx, baseline(r->top, r->bottom), active ? 0x000000 : 0x7a7e86);
        return;
    }
    if (LOOK == LOOK_PLATINUM) {            /* smooth corners, a light and a dark edge inside (1.3) */
        struct shade s = pressed ? (struct shade){ theme_mix(C_PRESSED, 0x000000, 50), C_PRESSED } : (struct shade){ C_PLAT_LT, C_PLAT };
        if (flags(c) & CF_DEFAULT)
            theme_box(r->left - 3, r->top - 3, r->right + 3, r->bottom + 3, 6, (struct shade){ C_PLAT, theme_mix(C_PLAT, C_PLAT_DK, 200) }, active ? 0x000000 : C_DISABLED, 200, false);
        theme_box(r->left, r->top, r->right, r->bottom, 4, s, active ? 0x000000 : C_DISABLED, pressed ? 0 : 256, false);
        if (!pressed) {
            fill(r->left + 1, r->top + 3, r->left + 2, r->bottom - 3, 0xffffff);
            fill(r->left + 3, r->bottom - 2, r->right - 3, r->bottom - 1, C_PLAT_DK);
            fill(r->right - 2, r->top + 3, r->right - 1, r->bottom - 3, C_PLAT_DK);
        }
        title_at(c, tx, baseline(r->top, r->bottom), pressed ? 0xffffff : active ? 0x000000 : C_DISABLED);
        return;
    }
    if (flags(c) & CF_DEFAULT) {
        Rect o = *r;
        InsetRect(&o, -4, -4);
        color(active ? 0x000000 : C_DISABLED);
        PenSize(3, 3);
        FrameRoundRect(&o, 16, 16);
        PenNormal();
    }
    color(pressed ? C_PRESSED : C_PLAT);
    PaintRoundRect(r, 8, 8);
    if (!pressed && !theme_flat()) {
        fill(r->left + 2, r->top + 1, r->right - 2, r->top + 2, 0xffffff);
        fill(r->left + 1, r->top + 2, r->left + 2, r->bottom - 2, 0xffffff);
        fill(r->left + 2, r->bottom - 2, r->right - 2, r->bottom - 1, C_PLAT_DK);
        fill(r->right - 2, r->top + 2, r->right - 1, r->bottom - 2, C_PLAT_DK);
    }
    color(active ? 0x000000 : C_DISABLED);
    FrameRoundRect(r, 8, 8);
    title_at(c, tx, baseline(r->top, r->bottom),
             pressed ? 0xffffff : active ? 0x000000 : C_DISABLED);
}

static void draw_check_or_radio(ControlHandle c, const Rect *r, bool radio)
{
    bool active = hil(c) != kControlInactivePart, pressed = hil(c) == inCheckBox;
    int v = f16(c, contrlValue);
    int t = r->top + (r->bottom - r->top - 12) / 2;
    Rect b = { (int16_t)t, r->left, (int16_t)(t + 12), (int16_t)(r->left + 12) };
    uint32_t ink = active ? 0x000000 : C_DISABLED;
    if (ROUNDED) {
        bool on = v && active;
        theme_box(b.left - 1, b.top - 1, b.right + 1, b.bottom + 1, radio ? 7 : 3, theme_flatshade(pressed ? C_PRESSED : on ? GEL : GEL_CLEAR), active ? v ? GEL_DEEP : GEL_LINE : GEL_FAINT, GLASS, false);
        if (v == 1)
            theme_mark(radio ? MARK_DOT : MARK_CHECK, b.left - 2, b.top - 2, !active ? C_DISABLED : pressed ? 0xffffff : GEL_INK);
    } else if (!radio && (LOOK == LOOK_SEVEN || LOOK == LOOK_MONO)) {      /* a cross */
        fill(b.left, b.top, b.right, b.bottom, 0xffffff);
        frame(&b, ink);
        if (pressed)
            frame(&(Rect){ (int16_t)(b.top + 1), (int16_t)(b.left + 1), (int16_t)(b.bottom - 1), (int16_t)(b.right - 1) }, ink);
        color(ink);
        if (v == 1) {
            MoveTo(b.left, b.top);
            LineTo((int16_t)(b.right - 1), (int16_t)(b.bottom - 1));
            MoveTo((int16_t)(b.right - 1), b.top);
            LineTo(b.left, (int16_t)(b.bottom - 1));
        }
    } else if (radio) {
        color(pressed ? C_TRACK : 0xffffff);
        PaintOval(&b);
        color(ink);
        FrameOval(&b);
        if (v == 1) {
            Rect d = b;
            InsetRect(&d, 3, 3);
            PaintOval(&d);
        }
    } else {
        fill(b.left, b.top, b.right, b.bottom, pressed ? C_TRACK : 0xffffff);
        if (!pressed)
            bevel(b.left + 1, b.top + 1, b.right - 1, b.bottom - 1, C_PLAT, 0xffffff);
        frame(&b, ink);
        color(ink);
        if (v == 1) {                       /* a check mark */
            PenSize(2, 2);
            MoveTo((int16_t)(b.left + 2), (int16_t)(b.top + 5));
            LineTo((int16_t)(b.left + 4), (int16_t)(b.top + 8));
            LineTo((int16_t)(b.left + 9), (int16_t)(b.top + 2));
            PenNormal();
        }
    }
    if (v == 2)                             /* mixed */
        fill(b.left + 3, b.top + 5, b.right - 3, b.top + 7, ink);
    title_at(c, r->left + 18, baseline(r->top, r->bottom), ink);
}

/* Scroll bar geometry, along its axis. */
struct sb { bool vert; int a0, a1;            /* the bar along the axis */
            int track0, track1;               /* between the arrows */
            int thumb0, len;                  /* thumb start, or -1; how long it is */
};

static void sb_geom(ControlHandle c, struct sb *g)
{
    Rect r;
    GetControlBounds(c, &r);
    g->vert = r.bottom - r.top >= r.right - r.left;
    g->a0 = g->vert ? r.top : r.left;
    g->a1 = g->vert ? r.bottom : r.right;
    g->track0 = g->a0 + SB_W - 1;
    g->track1 = g->a1 - SB_W + 1;
    int min = f16(c, contrlMin), max = f16(c, contrlMax), v = f16(c, contrlValue);
    g->len = SB_W;
    if (ROUNDED)                            /* a long one; it cannot say how much is shown, no program tells */
        g->len = MIN(MAX((g->track1 - g->track0) / 4, SB_W), 80);
    int room = g->track1 - g->track0 - g->len;
    if (max <= min || room < 0 || hil(c) == kControlInactivePart)
        g->thumb0 = -1;
    else
        g->thumb0 = g->track0 + (int)((int32_t)(v - min) * room / (max - min));
}

/* A rectangle across the bar from along-axis a to b. */
static Rect across(ControlHandle c, const struct sb *g, int a, int b)
{
    Rect r;
    GetControlBounds(c, &r);
    if (g->vert)
        return (Rect){ (int16_t)a, r.left, (int16_t)b, r.right };
    return (Rect){ r.top, (int16_t)a, r.bottom, (int16_t)b };
}

static void sb_arrow(ControlHandle c, const struct sb *g, bool up, bool pressed, bool live)
{
    Rect b = up ? across(c, g, g->a0, g->a0 + SB_W) : across(c, g, g->a1 - SB_W, g->a1);
    if (ROUNDED) {
        const struct dress *d = DRESS;
        uint32_t edge = theme_mix(C_PLAT_DK, C_PLAT, 100);
        if (PORCELAIN) {                        /* no button of its own: a mark at the end of the groove */
            fill(b.left + 1, b.top + 1, b.right - 1, b.bottom - 1, pressed ? C_TRACK : C_PLAT_LT);
            theme_mark(g->vert ? up ? MARK_UP : MARK_DOWN : up ? MARK_LEFT : MARK_RIGHT, (b.left + b.right - 15) / 2, (b.top + b.bottom - 15) / 2,
                       live ? pressed ? C_HILITE : 0x6a6c86 : 0xb4b6c6);
            return;
        }
        struct shade s = !pressed ? (struct shade){ 0xffffff, C_PLAT } : d ? d->chosen : (struct shade){ theme_mix(C_HILITE, 0xffffff, 70), C_HILITE };
        for (int i = 1; i < SB_W - 1; i++) {
            uint32_t k = theme_shade(s, i, SB_W);
            if (g->vert)
                fill(b.left + i, b.top + 1, b.left + i + 1, b.bottom - 1, k);
            else
                fill(b.left + 1, b.top + i, b.right - 1, b.top + i + 1, k);
        }
        if (g->vert)
            fill(b.left + 1, up ? b.bottom - 1 : b.top, b.right - 1, up ? b.bottom : b.top + 1, edge);
        else
            fill(up ? b.right - 1 : b.left, b.top + 1, up ? b.right : b.left + 1, b.bottom - 1, edge);
        theme_mark(g->vert ? up ? MARK_UP : MARK_DOWN : up ? MARK_LEFT : MARK_RIGHT, (b.left + b.right - 15) / 2, (b.top + b.bottom - 15) / 2,
                   pressed ? 0xffffff : live ? theme_mix(0x000000, C_PLAT, 70) : C_DISABLED);
        return;
    }
    fill(b.left, b.top, b.right, b.bottom, pressed ? C_PRESSED : C_PLAT);
    if (!pressed)
        bevel(b.left + 1, b.top + 1, b.right - 1, b.bottom - 1, 0xffffff, C_PLAT_DK);
    frame(&b, 0x000000);
    uint32_t ink = pressed ? 0xffffff : live ? 0x000000 : C_DISABLED;
    int cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2;
    for (int i = 0; i < 4; i++) {           /* a triangle, 7 px wide */
        int len = 2 * i + 1;
        if (g->vert) {
            int y = up ? cy - 2 + i : cy + 1 - i;
            fill(cx - i - 1, y, cx - i - 1 + len, y + 1, ink);
        } else {
            int x = up ? cx - 2 + i : cx + 1 - i;
            fill(x, cy - i - 1, x + 1, cy - i - 1 + len, ink);
        }
    }
}

static void draw_scroll(ControlHandle c, const Rect *r)
{
    struct sb g;
    sb_geom(c, &g);
    bool live = g.thumb0 >= 0;
    int h = hil(c);
    bool soft = ROUNDED;
    frame(r, PORCELAIN ? 0xe0e1ec : soft ? theme_mix(C_PLAT_DK, C_PLAT, 60) : 0x000000);
    Rect t = across(c, &g, g.track0, g.track1);
    InsetRect(&t, g.vert ? 1 : 0, g.vert ? 0 : 1);
    fill(t.left, t.top, t.right, t.bottom, PORCELAIN ? C_PLAT_LT : live ? C_TRACK : C_PLAT);
    for (int i = 0; live && soft && !PORCELAIN && i < SB_W - 2; i++) {      /* a shallow groove */
        uint32_t k = theme_mix(theme_mix(C_TRACK, 0x000000, i ? 8 : 24), C_PLAT_LT, i * 220 / SB_W);
        if (g.vert)
            fill(t.left + i, t.top, t.left + i + 1, t.bottom, k);
        else
            fill(t.left, t.top + i, t.right, t.top + i + 1, k);
    }
    if (live && LOOK == LOOK_MONO) {        /* black dots: grey, for a screen that has none */
        color(0x000000);
        PenPat(&qdLtGray);
        PaintRect(&t);
        PenNormal();
    }
    if (live) {                             /* inner shadow along the top/left */
        if (theme_flat())
            ;
        else if (g.vert)
            fill(t.left, t.top, t.left + 1, t.bottom, C_PLAT_DK);
        else
            fill(t.left, t.top, t.right, t.top + 1, C_PLAT_DK);
        if (h == inPageUp || h == inPageDown) {
            Rect p = h == inPageUp ? across(c, &g, g.track0 + 1, g.thumb0) : across(c, &g, g.thumb0 + g.len, g.track1 - 1);
            InsetRect(&p, g.vert ? 1 : 0, g.vert ? 0 : 1);
            fill(p.left, p.top, p.right, p.bottom, PORCELAIN ? C_TRACK : C_PLAT_DK);
        }
        Rect th = across(c, &g, g.thumb0, g.thumb0 + g.len);
        if (PORCELAIN) {                    /* a slim rod */
            InsetRect(&th, g.vert ? 4 : 1, g.vert ? 1 : 4);
            uint32_t k = h == inThumb ? C_HILITE : 0xa6a8c0;
            theme_box(th.left, th.top, th.right, th.bottom, 4, theme_flatshade(k), k, 0, false);
        } else if (soft)
            theme_box(th.left + 1, th.top, th.right - 1, th.bottom, 7, theme_flatshade(h == inThumb ? C_PRESSED : GEL), GEL_DEEP, g.vert ? GLASS_ACROSS : GLASS, false);
        if (soft) {
            sb_arrow(c, &g, true, h == inUpButton, live);
            sb_arrow(c, &g, false, h == inDownButton, live);
            return;
        }
        uint32_t tint = LOOK == LOOK_PLATINUM ? theme_mix(C_PLAT_LT, C_HILITE, h == inThumb ? 150 : 100) : h == inThumb ? C_PLAT_DK : C_PLAT;
        fill(th.left, th.top, th.right, th.bottom, tint);           /* the theme's own colour, so that it is found at a glance */
        if (LOOK == LOOK_PLATINUM)
            bevel(th.left + 1, th.top + 1, th.right - 1, th.bottom - 1, theme_mix(tint, 0xffffff, 170), theme_mix(tint, 0x000000, 70));
        else
            bevel(th.left + 1, th.top + 1, th.right - 1, th.bottom - 1, 0xffffff, C_PLAT_DK);
        frame(&th, 0x000000);
        int cx = (th.left + th.right) / 2, cy = (th.top + th.bottom) / 2;
        for (int i = -1; i <= 1 && !theme_flat(); i++) {     /* grip */
            if (g.vert) {
                fill(cx - 3, cy + 2 * i, cx + 3, cy + 2 * i + 1, LOOK == LOOK_PLATINUM ? theme_mix(tint, 0x000000, 130) : C_SHADOW);
            } else {
                fill(cx + 2 * i, cy - 3, cx + 2 * i + 1, cy + 3, LOOK == LOOK_PLATINUM ? theme_mix(tint, 0x000000, 130) : C_SHADOW);
            }
        }
    }
    sb_arrow(c, &g, true, h == inUpButton, live);
    sb_arrow(c, &g, false, h == inDownButton, live);
}

static void draw_progress(ControlHandle c, const Rect *r)
{
    int min = f16(c, contrlMin), max = f16(c, contrlMax), v = f16(c, contrlValue);
    bool active = hil(c) != kControlInactivePart;
    if (ROUNDED) {
        int w = max > min ? (int)((int32_t)(v - min) * (r->right - r->left) / (max - min)) : 0;
        uint32_t f = active ? GEL : C_PLAT_DK;
        theme_box(r->left, r->top, r->right, r->bottom, 7, (struct shade){ theme_mix(C_TRACK, 0xffffff, 60), theme_mix(C_TRACK, 0xffffff, 190) }, C_PLAT_DK, 0, false);
        if (w > 6)
            theme_box(r->left, r->top, r->left + w, r->bottom, 7, theme_flatshade(f), theme_mix(f, 0x000000, 100), GLASS, false);
        return;
    }
    frame(r, C_SHADOW);
    fill(r->left + 1, r->top + 1, r->right - 1, r->bottom - 1, C_PLAT_LT);
    if (max > min) {
        int w = (int)((int32_t)(v - min) * (r->right - r->left - 2) / (max - min));
        if (w > 0)
            fill(r->left + 1, r->top + 1, r->left + 1 + w, r->bottom - 1, active ? C_FILL : C_PLAT_DK);
        for (int y = 0, h = r->bottom - r->top - 2; w > 0 && active && LOOK == LOOK_PLATINUM && y < h; y++)       /* a rod, lit from above */
            fill(r->left + 1, r->top + 1 + y, r->left + 1 + w, r->top + 2 + y, y * 3 < h ? theme_mix(C_FILL, 0xffffff, 40 + y * 240 / h) : theme_mix(theme_mix(C_FILL, 0xffffff, 120), C_HILITE, (y * 3 - h) * 128 / h));
    }
}

static void draw_separator(const Rect *r)
{
    if (r->bottom - r->top > r->right - r->left) {
        int x = (r->left + r->right) / 2;
        fill(x, r->top, x + 1, r->bottom, C_PLAT_DK);
        fill(x + 1, r->top, x + 2, r->bottom, 0xffffff);
    } else {
        int y = (r->top + r->bottom) / 2;
        fill(r->left, y, r->right, y + 1, C_PLAT_DK);
        fill(r->left, y + 1, r->right, y + 2, 0xffffff);
    }
}

static void draw_group(ControlHandle c, const Rect *r)
{
    FontInfo fi;
    GetFontInfo(&fi);
    int top = r->top + (fi.ascent + fi.descent) / 2;
    Rect o = { (int16_t)top, r->left, (int16_t)(r->bottom - 1), (int16_t)(r->right - 1) };
    frame(&o, C_PLAT_DK);
    Rect i = { (int16_t)(top + 1), (int16_t)(r->left + 1), r->bottom, r->right };
    frame(&i, 0xffffff);
    const uint8_t *t = G(cb(c) + contrlTitle);
    if (t[0]) {
        int tw = StringWidth(t);
        Rect e = { r->top, (int16_t)(r->left + 6), (int16_t)(r->top + fi.ascent + fi.descent), (int16_t)(r->left + 14 + tw) };
        EraseRect(&e);
        title_at(c, r->left + 10, r->top + fi.ascent, hil(c) == kControlInactivePart ? C_DISABLED : 0x000000);
    }
}

/* The box a pop-up menu shows its choice in: right of the title; as wide
 * as the menu unless the control is of fixed width. */
#define POP_ARROW 18                        /* the arrow's part at the right */
static void popup_box(ControlHandle c, Rect *box)
{
    GetControlBounds(c, box);
    uint32_t d = pp(c);
    if (!d)
        return;
    box->left = (int16_t)(box->left + (int16_t)rd16(d + PP_TW));
    MenuHandle m = popup_menu(c);
    if (!(proc_of(c) & popupFixedWidth) && m && deref(m)) {
        CalcMenuSize(m);
        int w = (int16_t)rd16(deref(m) + kMenuWidth) + POP_ARROW + 4;
        if (box->left + w < box->right)
            box->right = (int16_t)(box->left + w);
    }
    if (box->right < box->left)
        box->right = box->left;
}

static void draw_popup(ControlHandle c, const Rect *r)
{
    uint32_t d = pp(c);
    if (!d)
        return;
    bool active = hil(c) != kControlInactivePart, pressed = hil(c) == kPopupMenuPart;
    uint32_t ink = active ? 0x000000 : C_DISABLED;
    int tw = (int16_t)rd16(d + PP_TW), just = rd16(d + PP_JUST);
    Rect box;
    popup_box(c, &box);
    int base = baseline(box.top, box.bottom);

    /* the title, in its own style, justified in the title width */
    const uint8_t *t = G(cb(c) + contrlTitle);
    if (t[0] && tw > 0) {
        if (!(just & popupTitleNoStyle))
            TextFace((int16_t)(just >> 8 & 0x7f));
        int w = StringWidth(t), room = tw - 4;
        int8_t j = (int8_t)(just & 0xff);
        int x = j == (int8_t)popupTitleRightJust ? r->left + room - w
              : j == popupTitleCenterJust ? r->left + (room - w) / 2 : r->left;
        Rect clip = { r->top, r->left, r->bottom, (int16_t)(r->left + tw) };
        RgnHandle save = NewRgn();
        GetClip(save);
        ClipRect(&clip);
        title_at(c, x < r->left ? r->left : x, base, ink);
        SetClip(save);
        DisposeRgn(save);
        TextFace(normal);
    }

    /* the box: a Platinum button with the choice and an arrow */
    if (box.right - box.left < POP_ARROW + 4)
        return;
    bool soft = ROUNDED;
    if (soft) {
        theme_box(box.left, box.top, box.right, box.bottom, 6, theme_flatshade(pressed ? C_PRESSED : GEL_CLEAR), active ? GEL_LINE : GEL_FAINT, GLASS, active);
    } else {
        fill(box.left, box.top, box.right, box.bottom, pressed ? C_PRESSED : C_PLAT);
        if (!pressed)
            bevel(box.left + 1, box.top + 1, box.right - 1, box.bottom - 1, 0xffffff, C_PLAT_DK);
        frame(&box, ink);
    }
    int ax = box.right - POP_ARROW;
    if (LOOK != LOOK_SEVEN && LOOK != LOOK_MONO)
        fill(ax, box.top + 3, ax + 1, box.bottom - 3, pressed ? C_PLAT : soft ? theme_mix(C_PLAT_DK, C_PLAT, 100) : C_PLAT_DK);
    if (!theme_flat())
        fill(ax + 1, box.top + 3, ax + 2, box.bottom - 3, pressed ? C_PRESSED : 0xffffff);
    uint32_t text = pressed ? 0xffffff : ink;
    int cx = ax + (POP_ARROW + 1) / 2, cy = (box.top + box.bottom) / 2 - 1;
    if (soft)
        theme_mark(MARK_DOWN, cx - 7, (box.top + box.bottom) / 2 - 8, pressed ? 0xffffff : active ? theme_mix(0x000000, C_PLAT, 50) : C_DISABLED);
    for (int i = 0; i < 4 && !soft; i++)     /* a triangle pointing down */
        fill(cx - 3 + i, cy + i, cx + 4 - i, cy + i + 1, text);

    uint8_t item[256] = { 0 };
    MenuHandle m = popup_menu(c);
    int v = f16(c, contrlValue);
    if (m && deref(m) && v >= 1 && v <= CountMenuItems(m))
        GetMenuItemText(m, (int16_t)v, item);
    int room = ax - box.left - 10;
    if (StringWidth(item) > room) {         /* shorten it, with an ellipsis */
        while (item[0] && StringWidth(item) + CharWidth(0xC9) > room)
            item[0]--;
        item[++item[0]] = 0xC9;
    }
    color(text);
    MoveTo((int16_t)(box.left + 8), (int16_t)base);
    DrawString(item);
}

/* What a control covers on screen (the default ring is outside its rect). */
static void extent(ControlHandle c, Rect *r)
{
    GetControlBounds(c, r);
    if (kind(c) == CK_BUTTON && (flags(c) & CF_DEFAULT))
        InsetRect(r, -4, -4);
}

static void draw(ControlHandle c)
{
    Rect r, e;
    GetControlBounds(c, &r);
    extent(c, &e);
    if (is_custom(c)) {                 /* the definition draws all of it */
        cdef(c, drawCntl, 0);
        return;
    }
    enum ck k = kind(c);
    if (k != CK_SCROLL && k != CK_GROUP)
        EraseRect(&e);
    switch (k) {
    case CK_BUTTON:    draw_button(c, &r); break;
    case CK_CHECK:     draw_check_or_radio(c, &r, false); break;
    case CK_RADIO:     draw_check_or_radio(c, &r, true); break;
    case CK_SCROLL:    draw_scroll(c, &r); break;
    case CK_PROGRESS:  draw_progress(c, &r); break;
    case CK_SEPARATOR: draw_separator(&r); break;
    case CK_GROUP:     draw_group(c, &r); break;
    case CK_POPUP:     draw_popup(c, &r); break;
    case CK_NONE:      break;
    }
}

void Draw1Control(ControlHandle c)
{
    if (!c || !visible(c))
        return;
    struct saved s;
    begin(c, &s);
    draw(c);
    end(&s);
}

static ControlHandle first(WindowPtr w) { return rd32(w + wControlList); }
static ControlHandle next(ControlHandle c) { return rd32(cb(c) + contrlNextControl); }

void DrawControls(WindowPtr w)
{
    /* oldest first, so newer controls end up on top */
    ControlHandle list[256];
    int n = 0;
    for (ControlHandle c = first(w); c && n < 256; c = next(c))
        list[n++] = c;
    while (n--)
        Draw1Control(list[n]);
}

void UpdateControls(WindowPtr w, RgnHandle rgn)
{
    ControlHandle list[256];
    int n = 0;
    for (ControlHandle c = first(w); c && n < 256; c = next(c))
        list[n++] = c;
    while (n--) {
        Rect e;
        extent(list[n], &e);
        if (RectInRgn(&e, rgn))
            Draw1Control(list[n]);
    }
}

/* Erase what a visible control covers, and have it redrawn by the
 * owner's update event (what was under it may need redrawing too). */
static void erase(ControlHandle c)
{
    if (!visible(c))
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(owner_of(c));
    Rect e;
    extent(c, &e);
    EraseRect(&e);
    InvalRect(&e);
    SetPort(save);
}

/* ---- creating and disposing ---- */
/* A pop-up menu control is created with the title's justification and
 * style as its value, the menu's ID as its minimum and the title width as
 * its maximum. Its menu is the one of that ID in the menu list, or the
 * 'MENU' resource, put in the list's hierarchical portion; controls with
 * the same menu share it, so it stays when a control goes. Then the
 * value is the item chosen, from 1 to the number of items. */
static void popup_init(ControlHandle c, int16_t just, int16_t id, int16_t tw, int16_t procID, int32_t refCon)
{
    MenuHandle m = GetMenuHandle(id);
    if (!m) {
        m = GetMenu(id);
        if (m)
            InsertMenu(m, hierMenu);
    }
    if (m && (procID & popupUseAddResMenu))
        AppendResMenu(m, (ResType)refCon);
    Handle d = NewHandleClear(PP_SIZE);
    if (d) {
        wr32(deref(d) + PP_MENU, m);
        wr16(deref(d) + PP_ID, (uint16_t)id);
        wr16(deref(d) + PP_TW, (uint16_t)(tw < 0 ? 0 : tw));
        wr16(deref(d) + PP_JUST, (uint16_t)just);
    }
    uint32_t b = cb(c);
    wr32(b + contrlData, d);
    int n = m ? CountMenuItems(m) : 0;
    wr16(b + contrlMin, 1);
    wr16(b + contrlMax, (uint16_t)(n < 1 ? 1 : n));
    wr16(b + contrlValue, 1);
}

ControlHandle NewControl(WindowPtr owner, const Rect *bounds, const uint8_t *title, bool vis,
                         int16_t value, int16_t min, int16_t max, int16_t procID, int32_t refCon)
{
    ControlHandle c = NewHandleClear(kControlRecordSize);
    if (!c)
        return 0;
    uint32_t b = cb(c);
    wr32(b + contrlNextControl, rd32(owner + wControlList));
    wr32(owner + wControlList, c);
    wr32(b + contrlOwner, owner);
    wr_rect(b + contrlRect, bounds);
    wr8(b + contrlVis, vis ? 255 : 0);
    wr16(b + contrlMin, (uint16_t)min);
    wr16(b + contrlMax, (uint16_t)(max < min ? min : max));
    wr16(b + contrlValue, (uint16_t)(value < min ? min : value > max ? (max < min ? min : max) : value));
    wr32(b + contrlDefProc, (uint32_t)(int32_t)procID);
    wr32(b + contrlRfCon, (uint32_t)refCon);
    uint8_t n = title ? title[0] : 0;
    wr8(b + contrlTitle, n);
    if (n)
        memcpy(G(b + contrlTitle + 1), title + 1, n);
    if (kind(c) == CK_BUTTON) {
        Handle d = NewHandleClear(2);
        wr32(cb(c) + contrlData, d);
    }
    if (kind(c) == CK_POPUP)
        popup_init(c, value, min, max, procID, refCon);
    attach_def(c);
    cdef(c, initCntl, 0);
    if (vis)
        Draw1Control(c);
    return c;
}

ControlHandle GetNewControl(int16_t id, WindowPtr owner)
{
    Size len;
    const uint8_t *r = res_bytes(FOUR_CC('C', 'N', 'T', 'L'), id, &len);
    /* boundsRect (8), value, visible, max, min, procID (2 each), refCon (4), title */
    if (!r || len < 23 || len < 23 + r[22])
        return 0;
    Rect b = { (int16_t)be16(r), (int16_t)be16(r + 2), (int16_t)be16(r + 4), (int16_t)be16(r + 6) };
    uint8_t title[256];
    memcpy(title, r + 22, 1u + r[22]);
    return NewControl(owner, &b, title, be16(r + 10) != 0, (int16_t)be16(r + 8), (int16_t)be16(r + 14),
                      (int16_t)be16(r + 12), (int16_t)be16(r + 16), (int32_t)be32(r + 18));
}

void DisposeControl(ControlHandle c)
{
    if (!c)
        return;
    erase(c);
    WindowPtr w = owner_of(c);
    if (first(w) == c) {
        wr32(w + wControlList, next(c));
    } else {
        for (ControlHandle x = first(w); x; x = next(x))
            if (next(x) == c) {
                wr32(cb(x) + contrlNextControl, next(c));
                break;
            }
    }
    for (int i = 0; i < MAXACT; i++)
        if (acts[i].c == c)
            acts[i].c = 0;
    if (is_custom(c)) {                 /* the definition disposes of contrlData itself */
        cdef(c, dispCntl, 0);
        detach_def(c);
        wr32(cb(c) + contrlData, 0);
    }
    Handle d = rd32(cb(c) + contrlData);
    if (d)
        DisposeHandle(d);
    DisposeHandle(c);
}

void KillControls(WindowPtr w)
{
    while (first(w))
        DisposeControl(first(w));
}

/* ---- state ---- */
void ShowControl(ControlHandle c)
{
    if (visible(c))
        return;
    wr8(cb(c) + contrlVis, 255);
    Draw1Control(c);
}

void HideControl(ControlHandle c)
{
    if (!visible(c))
        return;
    erase(c);
    wr8(cb(c) + contrlVis, 0);
}

void HiliteControl(ControlHandle c, int16_t state)
{
    if (hil(c) == (state & 0xff))
        return;
    wr8(cb(c) + contrlHilite, (uint8_t)state);
    Draw1Control(c);
}

static int16_t clamp(ControlHandle c, int v)
{
    int min = f16(c, contrlMin), max = f16(c, contrlMax);
    return (int16_t)(v < min ? min : v > max ? max : v);
}

void SetControlValue(ControlHandle c, int16_t v)
{
    v = clamp(c, v);
    if (v == f16(c, contrlValue))
        return;
    s16(c, contrlValue, v);
    Draw1Control(c);
}

void SetControlMinimum(ControlHandle c, int16_t v)
{
    s16(c, contrlMin, v);
    if (f16(c, contrlMax) < v)
        s16(c, contrlMax, v);
    s16(c, contrlValue, clamp(c, f16(c, contrlValue)));
    Draw1Control(c);
}

void SetControlMaximum(ControlHandle c, int16_t v)
{
    if (v < f16(c, contrlMin))
        v = f16(c, contrlMin);
    s16(c, contrlMax, v);
    s16(c, contrlValue, clamp(c, f16(c, contrlValue)));
    Draw1Control(c);
}

int16_t GetControlValue(ControlHandle c) { return f16(c, contrlValue); }
int16_t GetControlMinimum(ControlHandle c) { return f16(c, contrlMin); }
int16_t GetControlMaximum(ControlHandle c) { return f16(c, contrlMax); }
int16_t GetControlVariant(ControlHandle c) { return (int16_t)(proc_of(c) & 15); }
int16_t GetControlHilite(ControlHandle c) { return (int16_t)hil(c); }
bool IsControlVisible(ControlHandle c) { return visible(c); }
bool IsControlActive(ControlHandle c) { return hil(c) != kControlInactivePart; }
void SetControlReference(ControlHandle c, int32_t r) { wr32(cb(c) + contrlRfCon, (uint32_t)r); }
int32_t GetControlReference(ControlHandle c) { return (int32_t)rd32(cb(c) + contrlRfCon); }

void SetControlTitle(ControlHandle c, const uint8_t *t)
{
    memcpy(G(cb(c) + contrlTitle), t, 1u + t[0]);
    Draw1Control(c);
}

void GetControlTitle(ControlHandle c, uint8_t *t) { memcpy(t, G(cb(c) + contrlTitle), 1u + rd8(cb(c) + contrlTitle)); }

void SetControlAction(ControlHandle c, ControlActionProcPtr fn)
{
    int slot = -1;
    for (int i = 0; i < MAXACT; i++) {
        if (acts[i].c == c) { slot = i; break; }
        if (!acts[i].c && slot < 0)
            slot = i;
    }
    if (slot < 0)
        return;
    acts[slot].c = fn ? c : 0;
    acts[slot].fn = fn;
}

ControlActionProcPtr GetControlAction(ControlHandle c)
{
    for (int i = 0; i < MAXACT; i++)
        if (acts[i].c == c)
            return acts[i].fn;
    return NULL;
}

OSErr SetControlData(ControlHandle c, int16_t part, ResType tag, Size size, const void *data)
{
    (void)part;
    Handle d = rd32(cb(c) + contrlData);
    if (tag != kControlPushButtonDefaultTag || kind(c) != CK_BUTTON || !d || size < 1)
        return -30584;                      /* errDataNotSupported */
    bool on = *(const uint8_t *)data != 0;
    if (on == ((flags(c) & CF_DEFAULT) != 0))
        return noErr;
    if (!on)
        erase(c);                           /* the ring goes away */
    wr16(deref(d), (uint16_t)(on ? flags(c) | CF_DEFAULT : flags(c) & ~CF_DEFAULT));
    Draw1Control(c);
    return noErr;
}

OSErr GetControlData(ControlHandle c, int16_t part, ResType tag, Size size, void *data, Size *actual)
{
    (void)part;
    if (tag != kControlPushButtonDefaultTag || kind(c) != CK_BUTTON || size < 1)
        return -30584;
    *(uint8_t *)data = (flags(c) & CF_DEFAULT) != 0;
    if (actual)
        *actual = 1;
    return noErr;
}

void MoveControl(ControlHandle c, int16_t h, int16_t v)
{
    erase(c);
    Rect r;
    GetControlBounds(c, &r);
    OffsetRect(&r, (int16_t)(h - r.left), (int16_t)(v - r.top));
    wr_rect(cb(c) + contrlRect, &r);
    Draw1Control(c);
}

void SizeControl(ControlHandle c, int16_t w, int16_t h)
{
    erase(c);
    Rect r;
    GetControlBounds(c, &r);
    r.right = (int16_t)(r.left + w);
    r.bottom = (int16_t)(r.top + h);
    wr_rect(cb(c) + contrlRect, &r);
    Draw1Control(c);
}

/* ---- hit testing and tracking ---- */
int16_t TestControl(ControlHandle c, Point p)
{
    if (!visible(c) || hil(c) == kControlInactivePart)
        return 0;
    if (is_custom(c))
        return (int16_t)(cdef(c, testCntl, pt_param(p)) & 0xff);
    Rect r;
    GetControlBounds(c, &r);
    if (!PtInRect(p, &r))
        return 0;
    switch (kind(c)) {
    case CK_BUTTON: return inButton;
    case CK_CHECK:
    case CK_RADIO:  return inCheckBox;
    case CK_POPUP:  return kPopupMenuPart;
    case CK_SCROLL: {
        struct sb g;
        sb_geom(c, &g);
        if (g.thumb0 < 0)
            return 0;
        int a = g.vert ? p.v : p.h;
        if (a < g.a0 + SB_W) return inUpButton;
        if (a >= g.a1 - SB_W) return inDownButton;
        if (a < g.thumb0) return inPageUp;
        if (a >= g.thumb0 + g.len) return inPageDown;
        return inThumb;
    }
    default:
        return 0;
    }
}

int16_t FindControl(Point p, WindowPtr w, ControlHandle *out)
{
    *out = 0;
    if (!wm_is_visible(w))
        return 0;
    for (ControlHandle c = first(w); c; c = next(c)) {
        int16_t part = TestControl(c, p);
        if (part) {
            *out = c;
            return part;
        }
    }
    return 0;
}

static Point mouse_local(ControlHandle c, const EventRecord *e, bool up)
{
    Point p = up ? e->where : em_mouse();
    GrafPtr save;
    GetPort(&save);
    SetPort(owner_of(c));
    GlobalToLocal(&p);
    SetPort(save);
    return p;
}

/* Drag the thumb; the value follows the pointer (live scrolling). */
static void track_thumb(ControlHandle c, Point start, ControlActionProcPtr action)
{
    struct sb g;
    sb_geom(c, &g);
    int grab = (g.vert ? start.v : start.h) - g.thumb0;
    int min = f16(c, contrlMin), max = f16(c, contrlMax);
    int room = g.track1 - g.track0 - g.len;
    HiliteControl(c, inThumb);
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = mouse_local(c, &e, up);
        int pos = (g.vert ? p.v : p.h) - grab - g.track0;
        pos = pos < 0 ? 0 : pos > room ? room : pos;
        int v = room > 0 ? min + (int)(((int32_t)pos * (max - min) + room / 2) / room) : min;
        if (v != f16(c, contrlValue)) {
            SetControlValue(c, (int16_t)v);
            if (action)
                action(c, inThumb);
        }
        if (up)
            break;
    }
    HiliteControl(c, 0);
}

/* A 68k definition's indicator: it drags it itself (dragCntl), or it
 * gives its region (calcCRgns) and limits (thumbCntl) and the Control
 * Manager drags a gray outline, then has it move there (posCntl). */
static int16_t track_custom_thumb(ControlHandle c, Point start, int16_t part)
{
    if (cdef(c, dragCntl, 0))
        return part;
    uint32_t info = NewPtrClear(18);        /* limitRect, slopRect, axis */
    RgnHandle rgn = NewRgn();
    if (!info || !rgn) {
        if (info) DisposePtr(info);
        if (rgn) DisposeRgn(rgn);
        return 0;
    }
    wr16(info, (uint16_t)start.v);          /* on entry, where the mouse went down */
    wr16(info + 2, (uint16_t)start.h);
    cdef(c, thumbCntl, (int32_t)info);
    cdef(c, calcCRgns, (int32_t)(rgn | 0x80000000u));
    Rect limit, slop;
    rd_rect(info, &limit);
    rd_rect(info + 8, &slop);
    int16_t axis = (int16_t)rd16(info + 16);
    DisposePtr(info);

    /* DragGrayRgn works in global coordinates */
    GrafPtr save;
    GetPort(&save);
    SetPort(owner_of(c));
    Point o = { 0, 0 };
    LocalToGlobal(&o);
    SetPort(save);
    OffsetRgn(rgn, o.h, o.v);
    OffsetRect(&limit, o.h, o.v);
    OffsetRect(&slop, o.h, o.v);
    Point g = { (int16_t)(start.v + o.v), (int16_t)(start.h + o.h) };
    HiliteControl(c, part);
    int32_t off = DragGrayRgn(rgn, g, &limit, &slop, axis);
    DisposeRgn(rgn);
    HiliteControl(c, 0);
    if (off == (int32_t)0x80008000 || !off)
        return 0;
    GetPort(&save);
    SetPort(owner_of(c));
    cdef(c, posCntl, off);
    SetPort(save);
    return part;
}

/* A pop-up menu control: the menu opens over the box with the current
 * item (checked) under the pointer, and the item chosen becomes the
 * value. */
static int16_t track_popup(ControlHandle c)
{
    MenuHandle m = popup_menu(c);
    if (!m || !deref(m) || !CountMenuItems(m))
        return 0;
    Rect box;
    popup_box(c, &box);
    GrafPtr save;
    GetPort(&save);
    SetPort(owner_of(c));
    Point tl = { (int16_t)(box.top + 1), (int16_t)(box.left + 1) };
    LocalToGlobal(&tl);
    SetPort(save);
    HiliteControl(c, kPopupMenuPart);
    int v = f16(c, contrlValue);
    CheckItem(m, (int16_t)v, true);
    int32_t r = PopUpMenuSelect(m, tl.v, tl.h, (int16_t)v);
    if (deref(m))
        CheckItem(m, (int16_t)v, false);
    HiliteControl(c, 0);
    int item = (int16_t)(r & 0xffff);
    if (!item)
        return 0;
    SetControlValue(c, (int16_t)item);
    return kPopupMenuPart;
}

int16_t TrackControl(ControlHandle c, Point start, ControlActionProcPtr action)
{
    int16_t part = TestControl(c, start);
    if (!part)
        return 0;
    if (action == kUseStoredAction)
        action = GetControlAction(c);
    if (is_custom(c) && part >= inThumb)
        return track_custom_thumb(c, start, part);
    if (kind(c) == CK_POPUP)
        return track_popup(c);
    if (part == inThumb) {
        track_thumb(c, start, action);
        return inThumb;
    }
    bool repeats = part >= inUpButton && part <= inPageDown;
    HiliteControl(c, part);
    bool in = true;
    if (repeats && action)
        action(c, part);
    uint32_t next_at = TickCount() + 18;   /* the first repeat waits a little */
    EventRecord e;
    for (;;) {
        bool up = WaitNextEvent(mUpMask, &e, 1, 0);
        Point p = mouse_local(c, &e, up);
        bool now = TestControl(c, p) == part;
        if (now != in) {
            in = now;
            HiliteControl(c, in ? part : 0);
        }
        if (up)
            break;
        if (in && repeats && action && TickCount() >= next_at) {
            action(c, part);
            next_at = TickCount() + 3;
        }
    }
    HiliteControl(c, 0);
    return in ? part : 0;
}
