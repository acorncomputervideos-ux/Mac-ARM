#pragma once
/*
 * The Sunday Run's lettering (original code). The road is painted small and
 * shown large, but letters are not: what is to be said is noted down while the
 * picture is made, and written on the large screen afterwards, at its own
 * size, two points to a dot. Eight dots to a letter, or sixteen.
 */
enum { P_FONT = 8, P_BIG = 16, LETTERS = 96, CELL = 20, CELL_H = 25, NOTES = 96, LOGOX = 2 };
static const uint8_t *let_data;
static struct note { int16_t x, y; uint8_t size; int8_t logo; uint32_t c, edge; char s[64]; } notes_[NOTES];
static int nnotes;

static uint8_t let_from[LETTERS], let_step[LETTERS];    /* in dots: where a letter begins, and how far to the next */
static void letters_open(const uint8_t *data)
{
    let_data = data;
    for (int i = 0; i < LETTERS; i++) {
        const uint8_t *m = data + 4 + i * 2 * CELL * CELL_H;
        int lo = 9, hi = -1;
        for (int k = 0; k < CELL * CELL_H; k++)
            if (m[k] > 200)
                lo = MIN(lo, k % CELL / 2), hi = MAX(hi, k % CELL / 2);
        bool digit = i >= '0' - 32 && i <= '9' - 32;    /* scores do not shuffle about */
        let_from[i] = (uint8_t)(hi < 0 || digit ? 0 : lo - 1), let_step[i] = (uint8_t)(hi < 0 ? 5 : digit ? 8 : hi - lo + 2);
    }
}
static int letter_of(char c) { int g = (uint8_t)c - 32; return g < 0 || g >= LETTERS ? 0 : g; }
static int words_wide(int font, const char *s)
{
    int w = 0;
    while (*s)
        w += let_step[letter_of(*s++)];
    return w * font / 8;
}
static void words(int font, int x, int y, const char *s, uint32_t c, uint32_t edge)
{
    if (nnotes >= NOTES)
        return;
    struct note *n = &notes_[nnotes++];
    int i = 0;
    for (; s[i] && i < 63; i++)
        n->s[i] = s[i];
    n->s[i] = 0, n->x = (int16_t)x, n->y = (int16_t)(y + (font == P_BIG ? 2 : 1)), n->size = (uint8_t)font, n->c = c, n->edge = edge, n->logo = 0;
}
static void words_mid(int font, int x, int y, const char *s, uint32_t c, uint32_t edge) { words(font, x - words_wide(font, s) / 2, y, s, c, edge); }
static void logo_at(int x, int y) { words(P_FONT, x, y - 1, "", 0, 0); if (nnotes) notes_[nnotes - 1].logo = 1; }
static void words_dim(uint32_t c, int much)     /* what was written before goes behind, as the picture does */
{
    for (int i = 0; i < nnotes; i++)
        notes_[i].c = mixed(notes_[i].c, c, much), notes_[i].edge = mixed(notes_[i].edge, c, much);
}

/* ---- on the large screen: w by h of it, a row every `row` ---- */
enum { MOST = 90, TALL = 112 };                             /* the largest a cell can be there */
static struct face { int d, high; uint8_t in[LETTERS][MOST * TALL], out[LETTERS][MOST * TALL]; } faces[2];
static void shrink(const uint8_t *from, uint8_t *to, int d, int high)
{
    for (int y = 0; y < high; y++)
        for (int x = 0; x < d; x++) {
            int x0 = x * CELL * 16 / d, x1 = (x + 1) * CELL * 16 / d, y0 = y * CELL_H * 16 / high, y1 = (y + 1) * CELL_H * 16 / high, sum = 0, all = 0;
            for (int v = y0 >> 4; v <= (y1 - 1) >> 4; v++)
                for (int u = x0 >> 4; u <= (x1 - 1) >> 4; u++) {
                    int a = (MIN(x1, (u + 1) * 16) - MAX(x0, u * 16)) * (MIN(y1, (v + 1) * 16) - MAX(y0, v * 16));
                    sum += a * from[v * CELL + u], all += a;
                }
            to[y * d + x] = (uint8_t)(sum / MAX(1, all));
        }
}
static const struct face *face_for(int font, int w)
{
    struct face *f = &faces[font == P_BIG];
    int d = MIN(MOST, font * 10 * w / 8 / SW);
    if (f->d != d) {
        f->d = d, f->high = d * 5 / 4;
        for (int i = 0; i < LETTERS; i++)
            shrink(let_data + 4 + i * 2 * CELL * CELL_H, f->in[i], d, f->high), shrink(let_data + 4 + (i * 2 + 1) * CELL * CELL_H, f->out[i], d, f->high);
    }
    return f;
}
#ifndef SCREEN_DOT
#define SCREEN_DOT(c) __builtin_bswap32(c)
#endif
static void put_mask(uint32_t *to, int row, int w, int h, const uint8_t *m, int d, int high, int x, int y, uint32_t top, uint32_t low)
{
    for (int r = MAX(0, -y); r < high && y + r < h; r++) {
        uint32_t c = r * 2 < high ? top : low;
        uint32_t *o = to + (y + r) * row + x;
        if (ABS(r * 2 - high) < high / 8)
            c = mixed(top, low, 128);
        for (int q = MAX(0, -x); q < d && x + q < w; q++) {
            int a = m[r * d + q];
            if (a > 250)
                o[q] = SCREEN_DOT(c);
            else if (a > 4)
                o[q] = SCREEN_DOT(mixed(SCREEN_DOT(o[q]), c, a + (a >> 7)));
        }
    }
}
static void write_notes(uint32_t *to, int row, int w, int h)
{
    for (int i = 0; i < nnotes; i++) {
        const struct note *n = &notes_[i];
        int x = n->x * w / SW, y = n->y * h / SH;
        if (n->logo) {
            int lw = let_data[0] << 8 | let_data[1], lh = let_data[2] << 8 | let_data[3], dw = lw * w / SW / LOGOX, dh = lh * h / SH / LOGOX;
            const uint8_t *p = let_data + 4 + LETTERS * 2 * CELL * CELL_H;
            for (int r = MAX(0, -y); r < dh && y + r < h; r++)
                for (int q = MAX(0, -x); q < dw && x + q < w; q++) {
                    int a = 0, s[3] = { 0 }, k = 0;     /* four looks, a half step apart */
                    for (int v = 0; v < 2; v++)
                        for (int u = 0; u < 2; u++, k++) {
                            const uint8_t *t = p + 4 * (MIN(lh - 1, (r * 2 + v) * lh / (dh * 2)) * lw + MIN(lw - 1, (q * 2 + u) * lw / (dw * 2)));
                            a += t[0];
                            for (int j = 0; j < 3; j++)
                                s[j] += t[1 + j] * t[0];
                        }
                    if (a < 8)
                        continue;
                    uint32_t c = (uint32_t)(s[0] / a) << 16 | (uint32_t)(s[1] / a) << 8 | (uint32_t)(s[2] / a), *o = &to[(y + r) * row + x + q];
                    *o = SCREEN_DOT(mixed(SCREEN_DOT(*o), c, MIN(256, a / 4 + (a >> 9))));
                }
            continue;
        }
        const struct face *f = face_for(n->size, w);
        int dot = n->size * w / SW, pad = f->d / 10, over = f->high / 10;
        bool flat = n->size == P_FONT;
        uint32_t top = flat ? n->c : mixed(n->c, 0xffffff, 130), low = flat ? n->c : mixed(n->c, 0x000000, 24);
        for (int pass = 0; pass < 2; pass++)
            for (int k = 0, at = 0; n->s[k]; k++) {
                int g = letter_of(n->s[k]), gx = x + (at - let_from[g]) * n->size * w / 8 / SW - pad;
                at += let_step[g];
                if (!g || gx >= w || gx + f->d <= 0)
                    continue;
                if (pass)
                    put_mask(to, row, w, h, f->in[g], f->d, f->high, gx, y - over, top, low);
                else
                    put_mask(to, row, w, h, f->out[g], f->d, f->high, gx, y - over, n->edge, n->edge), flat ? (void)0 : put_mask(to, row, w, h, f->out[g], f->d, f->high, gx, y - over + MAX(1, dot / 12), n->edge, n->edge);
            }
    }
}
