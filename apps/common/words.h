#pragma once
/*
 * Words drawn in a canvas, in lines, with what is chosen and the caret
 * (from Shoebox; 1.0; original code). After apps/common/canvas.h.
 */
#include "apps/common/edit.h"
static bool blink = true;               /* the caret shows */

/* ---- fonts: what each letter's width is ---- */
static struct { int font, size, face; int16_t w[256]; } wc[12];
static int16_t *cw = wc[0].w;
static int asc, lead;
static void use_font(int font, int size, int face)
{
    static int turn;
    int i = 0;
    cv_font(font, size, face);
    asc = size;
    lead = size * 5 / 4 + 2;
    while (i < (int)ARRAY_SIZE(wc) && (wc[i].font != font || wc[i].size != size || wc[i].face != face))
        i++;
    if (i == (int)ARRAY_SIZE(wc)) {
        i = turn++ % (int)ARRAY_SIZE(wc);
        wc[i].font = font;
        wc[i].size = size;
        wc[i].face = face;
        for (int c = 0; c < 256; c++) {
            char ch = (char)c;
            wc[i].w[c] = c < 32 ? 0 : TextWidth(&ch, 0, 1);
        }
    }
    cw = wc[i].w;
}
static int ww(const char *s, int n)
{
    int t = 0;
    while (n-- > 0)
        t += cw[(uint8_t)*s++];
    return t;
}

/* Words in lines, in the font in use; with e, what is chosen and the caret. */
static void draw_words(const char *s, int x, int y, int w, int h, bool mid, bool across, uint32_t ink, const struct ed_text *e, int skip_lines)
{
    int n = (int)strlen(s), from = 0, end, next = 0, lines = 1;
    RGBColor rgb = { (uint16_t)((ink >> 16 & 255) * 257), (uint16_t)((ink >> 8 & 255) * 257), (uint16_t)((ink & 255) * 257) };
    if (across) {                       /* in the middle, up and down */
        for (int f = 0; (f = ed_next(s, n, f, w, ww, &end)) >= 0;)
            lines++;
        y += MAX((h - lines * lead) / 2, 0);
    }
    int lo = e ? MIN(e->at, e->from) : 0, hi = e ? MAX(e->at, e->from) : 0, bottom = y + h;
    for (int line = 0; next >= 0; line++, from = next) {
        next = ed_next(s, n, from, w, ww, &end);
        if (line < skip_lines)
            continue;
        if (y + lead > bottom + 4 && line > skip_lines)
            break;
        int lx = mid ? x + (w - ww(s + from, end - from)) / 2 : x;
        if (hi > lo && lo <= end && hi > from) {
            int a = MAX(lo, from), b = MIN(hi, end);
            cv_rect(lx + ww(s + from, a - from), y, ww(s + a, b - a) + (hi > end && next >= 0 ? 6 : 0), lead, 0xa9c4f5);
        }
        SetPort(cv->gw);
        RGBForeColor(&rgb);
        MoveTo((int16_t)lx, (int16_t)(y + asc));
        DrawText(s + from, 0, (int16_t)(end - from));
        if (e && lo == hi && blink && e->at >= from && e->at <= end && (next < 0 || e->at < next))
            cv_rect(lx + ww(s + from, e->at - from), y + 1, 2, lead - 2, 0x2a50c8);
        y += lead;
    }
}
