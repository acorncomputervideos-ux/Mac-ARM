/* The shell's drawing kit on QuickDraw (see uidraw.h). Original code. */
#include "ui/uidraw.h"
#include "macroman.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "heap.h"
#include "toolbox/theme.h"

static enum ui_face face = UI_FACE_SYSTEM;

static void color(color_t c)
{
    RGBColor rgb = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                     (uint16_t)((c & 0xff) * 0x101) };
    RGBForeColor(&rgb);
}

static Rect qr(rect_t r) { return (Rect){ (int16_t)r.y, (int16_t)r.x, (int16_t)(r.y + r.h), (int16_t)(r.x + r.w) }; }

void ui_fill(rect_t r, color_t c)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    Rect q = qr(r);
    color(c);
    PaintRect(&q);
}

void ui_hline(int x, int y, int w, color_t c) { ui_fill(R(x, y, w, 1), c); }
void ui_vline(int x, int y, int h, color_t c) { ui_fill(R(x, y, 1, h), c); }

void ui_frame(rect_t r, color_t c)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    Rect q = qr(r);
    color(c);
    PenNormal();
    FrameRect(&q);
}

void ui_bevel(rect_t r, color_t light, color_t dark)
{
    if (theme_flat())
        return;
    ui_hline(r.x, r.y, r.w - 1, light);
    ui_vline(r.x, r.y, r.h - 1, light);
    ui_hline(r.x + 1, r.y + r.h - 1, r.w - 1, dark);
    ui_vline(r.x + r.w - 1, r.y + 1, r.h - 1, dark);
}

/* ---- text ---- */
static void use_face(void)
{
    if (face == UI_FACE_MONO) {
        TextFont(kFontMono);
        TextSize(10);
    } else {
        TextFont(systemFont);
        TextSize(12);
    }
    TextFace(normal);
    TextMode(srcOr);
}

enum ui_face ui_select_face(enum ui_face f)
{
    enum ui_face old = face;
    face = f;
    return old;
}

/* Shell strings are UTF-8; the fonts are Mac Roman. */
static int mac_text(const char *s, char *out, int cap) { return utf8_to_macroman(s, out, cap); }

static int draw_mac(int x, int y, const char *m, int n, color_t c)
{
    use_face();
    color(c);
    MoveTo((int16_t)x, (int16_t)(y + GFX_BASELINE));
    DrawText(m, 0, (int16_t)n);
    return TextWidth(m, 0, (int16_t)n);
}

int ui_text(int x, int y, const char *s, color_t c)
{
    char m[256];
    return draw_mac(x, y, m, mac_text(s, m, sizeof m), c);
}

int ui_text_font(int x, int y, const char *s, color_t c, int16_t family, uint8_t style)
{
    char m[256];
    int n = mac_text(s, m, sizeof m);
    TextFont(family);
    TextSize(12);
    TextFace(style);
    TextMode(srcOr);
    color(c);
    MoveTo((int16_t)x, (int16_t)(y + GFX_BASELINE));
    DrawText(m, 0, (int16_t)n);
    return TextWidth(m, 0, (int16_t)n);
}

int ui_text_width(const char *s)
{
    char m[256];
    int n = mac_text(s, m, sizeof m);
    use_face();
    return TextWidth(m, 0, (int16_t)n);
}

int ui_font_height(void)
{
    use_face();
    FontInfo fi;
    GetFontInfo(&fi);
    return fi.ascent + fi.descent ? fi.ascent + fi.descent : 13;
}

void ui_text_clipped(int x, int y, const char *s, int maxw, color_t c)
{
    char m[256];
    int n = mac_text(s, m, sizeof m);
    use_face();
    if (TextWidth(m, 0, (int16_t)n) <= maxw) {
        draw_mac(x, y, m, n, c);
        return;
    }
    m[n++] = (char)0xc9;                    /* Mac Roman ellipsis */
    int k = n - 1;
    while (k > 0) {                         /* shorten until name + ellipsis fit */
        m[k - 1] = (char)0xc9;
        k--;
        if (TextWidth(m, 0, (int16_t)(k + 1)) <= maxw)
            break;
    }
    draw_mac(x, y, m, k + 1, c);
}

/* ---- images ---- */
void ui_blit(int x, int y, int w, int h, const uint32_t *src, int stride)
{
    qd_blit_native(src, w, h, stride, (int16_t)x, (int16_t)y, false);
}

void ui_blit_keyed(int x, int y, int w, int h, const uint32_t *src, int stride)
{
    qd_blit_native(src, w, h, stride, (int16_t)x, (int16_t)y, true);
}

static int hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0;
}

void ui_pixmap(int x, int y, const struct pixmap *pm)
{
    char keys[16];
    color_t cols[16];
    int n = 0;
    for (const char *p = pm->rows[0]; *p && n < 16;) {
        keys[n] = p[0];
        color_t c = 0;
        for (int i = 1; i <= 6; i++)
            c = (c << 4) | (color_t)hexval(p[i]);
        cols[n++] = c;
        p += 7;
        while (*p == ' ')
            p++;
    }
    uint32_t *px = kmalloc((size_t)pm->w * (size_t)pm->h * 4);
    if (!px)
        return;
    for (int j = 0; j < pm->h; j++) {
        const char *row = pm->rows[j + 1];
        bool end = false;
        for (int i = 0; i < pm->w; i++) {
            uint32_t v = 0xff000000u;               /* transparent */
            if (!end && !row[i])
                end = true;
            for (int k = 0; !end && k < n; k++)
                if (row[i] == keys[k]) {
                    v = cols[k];
                    break;
                }
            px[j * pm->w + i] = v;
        }
    }
    qd_blit_native(px, pm->w, pm->h, pm->w, (int16_t)x, (int16_t)y, true);
    kfree(px);
}

/* A filled box whose corners are cut by `cut` steps: 3, 2, 1, 1... */
static void round_box(rect_t r, int cut, color_t c)
{
    static const uint8_t in[5][4] = { { 0 }, { 1 }, { 1, 0 }, { 2, 1, 0 }, { 4, 2, 1, 1 } };
    ui_fill(R(r.x, r.y + cut, r.w, r.h - 2 * cut), c);
    for (int i = 0; i < cut; i++) {
        int k = in[cut][i];
        ui_hline(r.x + k, r.y + i, r.w - 2 * k, c);
        ui_hline(r.x + k, r.y + r.h - 1 - i, r.w - 2 * k, c);
    }
}

static uint32_t button_ink;

void ui_button_off(rect_t r, const char *label)
{
    button_ink = 0x8c8c8c;
    ui_button(r, label, false);
    button_ink = 0x000000;
}

void ui_button(rect_t r, const char *label, bool def)
{
    int tx = r.x + (r.w - ui_text_width(label)) / 2, ty = r.y + (r.h - ui_font_height()) / 2;
    if (ROUNDED) {
        theme_box(r.x, r.y, r.x + r.w, r.y + r.h, 12, theme_flatshade(def ? GEL : GEL_CLEAR), def ? GEL_DEEP : GEL_LINE, GLASS, true);
        ui_text(tx, ty, label, def ? GEL_WORDS : button_ink);
        return;
    }
    if (LOOK == LOOK_PLATINUM) {                /* as the Control Manager's */
        if (def)
            theme_box(r.x - 3, r.y - 3, r.x + r.w + 3, r.y + r.h + 3, 6, (struct shade){ C_PLAT, theme_mix(C_PLAT, C_PLAT_DK, 200) }, 0x000000, 200, false);
        theme_box(r.x, r.y, r.x + r.w, r.y + r.h, 4, (struct shade){ C_PLAT_LT, C_PLAT }, 0x000000, 256, false);
        ui_vline(r.x + 1, r.y + 3, r.h - 6, 0xffffff);
        ui_hline(r.x + 3, r.y + r.h - 2, r.w - 6, C_PLAT_DK);
        ui_vline(r.x + r.w - 2, r.y + 3, r.h - 6, C_PLAT_DK);
        ui_text(tx, ty, label, button_ink);
        return;
    }
    if (LOOK == LOOK_SLAB) {
        if (def)
            ui_fill(R(r.x - 3, r.y - 3, r.w + 6, r.h + 6), 0x16171b);
        ui_fill(r, C_PLAT);
        ui_frame(r, 0x16171b);
        ui_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 0xffffff, 0x44474e);
        ui_bevel(R(r.x + 2, r.y + 2, r.w - 4, r.h - 4), 0xd6d9de, C_PLAT_DK);
    } else {                                    /* round corners, as the Control Manager's have */
        if (def) {                              /* the ring round the default button */
            round_box(R(r.x - 4, r.y - 4, r.w + 8, r.h + 8), 4, 0x000000);
            round_box(R(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 3, C_PLAT);
        }
        round_box(r, 3, 0x000000);
        round_box(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 2, C_PLAT);
    }
    ui_text(r.x + (r.w - ui_text_width(label)) / 2, r.y + (r.h - ui_font_height()) / 2, label, button_ink);
}

/* A groove across a panel. */
void ui_rule(int x, int y, int w)
{
    ui_hline(x, y, w, C_PLAT_DK);
    if (!theme_flat())
        ui_hline(x, y + 1, w, 0xffffff);
}

void ui_chosen(rect_t r)
{
    if (ROUNDED)
        theme_box(r.x - 1, r.y, r.x + r.w + 1, r.y + r.h, 6, theme_flatshade(C_HILITE), C_HILITE, 0, false);
    else
        ui_fill(r, 0x000000);
}

bool ui_gel_meter(rect_t r, int fill, color_t c)
{
    if (!ROUNDED)
        return false;
    theme_box(r.x, r.y, r.x + r.w, r.y + r.h, 7, (struct shade){ theme_mix(C_TRACK, 0xffffff, 60), theme_mix(C_TRACK, 0xffffff, 190) }, C_PLAT_DK, 0, false);
    if (fill > 0)
        theme_box(r.x, r.y, r.x + MIN(MAX(fill, 7), r.w), r.y + r.h, 7, theme_flatshade(c), theme_mix(c, 0x000000, 100), GLASS, false);
    return true;
}

/* A pop-up menu's box, as the Control Manager draws its own */
void ui_popup(rect_t r, const char *choice)
{
    enum { ARROW = 20 };
    if (ROUNDED) {
        theme_box(r.x, r.y, r.x + r.w, r.y + r.h, 6, theme_flatshade(GEL_CLEAR), GEL_LINE, GLASS, true);
    } else {
        ui_fill(r, C_PLAT);
        ui_frame(r, 0x000000);
        if (!theme_flat())
            ui_bevel(R(r.x + 1, r.y + 1, r.w - 2, r.h - 2), 0xffffff, C_PLAT_DK);
    }
    int ax = r.x + r.w - ARROW, cx = ax + ARROW / 2, cy = r.y + r.h / 2 - 2;
    ui_vline(ax, r.y + 3, r.h - 6, C_PLAT_DK);
    if (!theme_flat())
        ui_vline(ax + 1, r.y + 3, r.h - 6, 0xffffff);
    if (ROUNDED)
        theme_mark(MARK_DOWN, cx - 7, r.y + r.h / 2 - 8, theme_mix(0x000000, C_PLAT, 50));
    for (int i = 0; i < 4 && !ROUNDED; i++)
        ui_hline(cx - 3 + i, cy + i, 7 - 2 * i, 0x000000);
    ui_text_clipped(r.x + 10, r.y + (r.h - ui_font_height()) / 2, choice, r.w - ARROW - 16, 0x000000);
}

void ui_group(rect_t r, const char *title)
{
    int t = r.y + ui_font_height() / 2, h = r.h - ui_font_height() / 2, w = ui_text_width(title);
    if (!theme_flat())
        ui_frame(R(r.x + 1, t + 1, r.w - 1, h - 1), 0xffffff);
    ui_frame(R(r.x, t, r.w - 1, h - 1), C_PLAT_DK);
    ui_fill(R(r.x + 8, r.y, w + 8, ui_font_height()), C_PLAT);
    ui_text(r.x + 12, r.y, title, 0x000000);
}

void ui_well(rect_t r, bool on, bool focus)
{
    if (focus)
        ui_frame(R(r.x - 2, r.y - 2, r.w + 4, r.h + 4), C_HILITE);
    if (focus || !theme_flat())
        ui_bevel(R(r.x - 1, r.y - 1, r.w + 2, r.h + 2), focus ? C_HILITE : C_PLAT_DK, focus ? C_HILITE : 0xffffff);
    ui_fill(r, on ? 0xffffff : C_PLAT_LT);
    ui_frame(r, ROUNDED ? theme_mix(C_PLAT_DK, 0x000000, on ? 40 : 0) : on ? 0x000000 : C_PLAT_DK);
}

static uint32_t mix(uint32_t a, uint32_t b, int k)       /* k sixteenths of b */
{
    uint32_t o = 0;
    for (int sh = 0; sh < 24; sh += 8)
        o |= (((a >> sh & 0xff) * (uint32_t)(16 - k) + (b >> sh & 0xff) * (uint32_t)k + 8) / 16) << sh;
    return o;
}

/* Both are worked out at four times the size each way, so their edges are smooth. */
void ui_lamp(int x, int y, color_t c)
{
    uint32_t px[11 * 11], back = C_PLAT;
    for (int j = 0; j < 11; j++)
        for (int i = 0; i < 11; i++) {
            int in = 0, rim = 0, shine = 0;
            for (int k = 0; k < 16; k++) {
                int dx = i * 8 + (k & 3) * 2 + 1 - 44, dy = j * 8 + (k >> 2) * 2 + 1 - 44, d = dx * dx + dy * dy;
                in += d <= 42 * 42;
                rim += d <= 42 * 42 && d > 34 * 34;
                shine += (dx + 12) * (dx + 12) + (dy + 14) * (dy + 14) <= 12 * 12;
            }
            uint32_t v = mix(back, c, in);
            v = mix(v, mix(c, 0x000000, 8), rim);
            px[j * 11 + i] = mix(v, 0xffffff, theme_flat() ? 0 : shine * 3 / 4);
        }
    ui_blit(x, y, 11, 11, px, 11);
}

void ui_waves(int x, int y, int lit, color_t c)
{
    static const int16_t from[4] = { 0, 60, 108, 156 }, to[4] = { 26, 82, 130, 178 };      /* radii, eighths */
    uint32_t *px = kmalloc(32 * 32 * 4), back = C_PLAT, off = mix(C_PLAT, 0x000000, 4);
    if (!px)
        return;
    for (int j = 0; j < 32; j++)
        for (int i = 0; i < 32; i++) {
            int n[2] = { 0, 0 };
            for (int k = 0; k < 16; k++) {
                int dx = i * 8 + (k & 3) * 2 + 1 - 128, dy = j * 8 + (k >> 2) * 2 + 1 - 212, d = dx * dx + dy * dy;
                for (int a = 0; a < 4; a++)
                    if (d >= from[a] * from[a] && d <= to[a] * to[a] && (!a || (dy < 0 && ABS(dx) <= -dy)))
                        n[a < lit]++;
            }
            px[j * 32 + i] = mix(mix(back, off, n[0]), c, n[1]);
        }
    ui_blit(x, y, 32, 32, px, 32);
    kfree(px);
}
