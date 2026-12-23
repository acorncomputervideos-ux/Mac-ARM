#pragma once
/*
 * Letterbox: a sheet of text, to read or to write on (0.89; original
 * code). Lines are broken at blanks to the sheet's width; \1 and \2 (round
 * a link, see mime.h) take no room. The text is somebody else's array.
 */
enum { SH_LINE = 16, SH_LINES = 40000 };
struct sheet {
    char *s;
    int n, cap, x, y, w, h, top, lines, from, to;      /* top: pixels scrolled; from, to: the selection, `to` where the caret is */
    bool edit;
    int line[SH_LINES + 1];
};
static uint8_t sh_wide[256];
static bool sh_spell = true;            /* a line under doubtful words, on a sheet that is written on */
static int sh_fresh = -1;               /* the word that ends here is still being typed */

static void sh_font(void) { cv_font(kFontSans, 12, 0); }
static void sh_lay(struct sheet *t)
{
    sh_font();
    if (!sh_wide['a'])
        for (int c = 32; c < 256; c++)
            sh_wide[c] = (uint8_t)CharWidth((uint8_t)c);
    int room = t->w - 28;
    t->lines = 0;
    for (int i = 0; t->lines < SH_LINES;) {
        t->line[t->lines++] = i;
        int k = i, wide = 0, stop = -1;
        while (k < t->n && t->s[k] != '\n') {
            wide += sh_wide[(uint8_t)t->s[k]];
            if (wide > room && k > i && t->s[k] != ' ')
                break;
            if (t->s[k] == ' ')
                stop = k;
            k++;
        }
        if (k >= t->n)
            break;
        i = t->s[k] == '\n' ? k + 1 : stop > i ? stop + 1 : k;
    }
    t->line[t->lines] = t->n + 1;
}
static int sh_line_of(const struct sheet *t, int at)
{
    int a = 0, b = t->lines - 1;
    while (a < b) {
        int m = (a + b + 1) / 2;
        if (t->line[m] <= at)
            a = m;
        else
            b = m - 1;
    }
    return a;
}
static int sh_across(const struct sheet *t, int line, int at)  /* pixels from the line's start */
{
    int x = 0;
    for (int i = t->line[line]; i < at; i++)
        x += t->s[i] == '\n' ? 0 : sh_wide[(uint8_t)t->s[i]];
    return x;
}
static int sh_at(const struct sheet *t, int x, int y)          /* the letter there */
{
    int line = MIN(MAX((y - t->y - 8 + t->top) / SH_LINE, 0), t->lines - 1), i = t->line[line], end = t->line[line + 1] - 1, wide = t->x + 12;
    if (y - t->y - 8 + t->top < 0)
        return 0;
    for (; i < end && t->s[i] != '\n'; i++) {
        int w = sh_wide[(uint8_t)t->s[i]];
        if (x < wide + (w + 1) / 2 && w)
            break;
        wide += w;
    }
    return MIN(i, t->n);
}
static int sh_link(const struct sheet *t, int x, int y)        /* the link there, or -1 */
{
    if (x < t->x + 12 || y < t->y || y >= t->y + t->h || (y - t->y - 8 + t->top) / SH_LINE >= t->lines)
        return -1;
    int at = sh_at(t, x, y), n = -1;
    bool in = false;
    for (int i = 0; i < MIN(at + 1, t->n); i++)
        if (t->s[i] == '\1')
            n++, in = true;
        else if (t->s[i] == '\2')
            in = i >= at && in;
    return in ? n : -1;
}
static void sh_scroll(struct sheet *t, int by) { t->top = MIN(MAX(t->top + by, 0), MAX(t->lines * SH_LINE + 16 - t->h, 0)); app_dirty = true; }
static void sh_see(struct sheet *t)     /* bring the caret into view */
{
    int y = sh_line_of(t, t->to) * SH_LINE;
    if (y < t->top)
        t->top = y;
    if (y + SH_LINE + 16 > t->top + t->h)
        t->top = y + SH_LINE + 16 - t->h;
    sh_scroll(t, 0);
}
/* The word at `at`, if its spelling is doubtful. */
static bool sh_part(char c) { return (c >= '0' && c <= '9') || ((c & 0xdf) >= 'A' && (c & 0xdf) <= 'Z') || c == '\'' || c == (char)0xd5 || ((uint8_t)c >= 0x80 && (uint8_t)c <= 0x9f) || c == (char)0xa7; }
static bool sh_doubt(const struct sheet *t, int at, int *a, int *b)
{
    int i = at, j = at;
    while (i > 0 && sh_part(t->s[i - 1]))
        i--;
    while (j < t->n && sh_part(t->s[j]))
        j++;
    *a = i, *b = j;
    char before = i ? t->s[i - 1] : ' ', after = j < t->n ? t->s[j] : ' ';
    if (j <= i || j - i > 200 || before == '@' || before == '/' || before == '.' || before == '_' || after == '@' || after == '/' || after == '_' ||
        ((after == '.' || after == ':') && j + 1 < t->n && sh_part(t->s[j + 1])))
        return false;
    return !NFSpellGood(t->s + i, (int16_t)(j - i));
}
/* The paper and what is on it. Lines at the edges may stick out: the
 * things round the sheet are drawn after it. */
static void sh_draw(struct sheet *t, bool front)
{
    cv_rect(t->x, t->y, t->w, t->h, 0xffffff);
    sh_font();
    int first = t->top / SH_LINE, a = MIN(t->from, t->to), b = MAX(t->from, t->to);
    bool link = false;
    for (int i = 0; i < t->line[MIN(first, t->lines)] && i < t->n; i++)
        if (t->s[i] == '\1' || t->s[i] == '\2')
            link = t->s[i] == '\1';
    for (int l = first; l < t->lines && l * SH_LINE - t->top < t->h; l++) {
        int y = t->y + 8 + l * SH_LINE - t->top, i = t->line[l], end = MIN(t->line[l + 1], t->n), x = t->x + 12;
        if (b > a && b > i && a < t->line[l + 1]) {
            int x0 = a > i ? sh_across(t, l, a) : 0, x1 = b < t->line[l + 1] ? sh_across(t, l, b) : t->w - 28;
            cv_rect(x + x0, y, x1 - x0, SH_LINE, front ? 0xc4d6fa : 0xdfe2ea);
        }
        while (end > i && t->s[end - 1] == '\n')
            end--;
        bool quote = i < end && t->s[i] == '>';
        for (int k = i, p, q; t->edit && sh_spell && !quote && k < end; k = MAX(q, k + 1)) {
            q = k + 1;
            if (sh_part(t->s[k]) && sh_doubt(t, k, &p, &q) && !(front && q == sh_fresh && t->to == q && t->from == q))
                sp_wave(x + sh_across(t, l, MAX(p, i)), x + sh_across(t, l, MIN(q, end)), y + 14, t->y, t->y + t->h);
        }
        while (i < end) {
            char s[260];
            int k = 0, wide = 0;
            while (i < end && k < 255 && t->s[i] != '\1' && t->s[i] != '\2')
                wide += sh_wide[(uint8_t)t->s[i]], s[k++] = t->s[i++];
            s[k] = 0;
            if (k) {
                cv_text(x, y + 12, s, link ? 0x2050c0 : quote ? 0x5a6a86 : 0x14141c);
                if (link)
                    cv_rect(x, y + 14, wide, 1, 0x8aa4e0);
            }
            x += wide;
            while (i < end && (t->s[i] == '\1' || t->s[i] == '\2'))
                link = t->s[i++] == '\1';
        }
    }
    if (t->edit && front && a == b) {
        int l = sh_line_of(t, t->to);
        cv_rect(t->x + 12 + sh_across(t, l, t->to), t->y + 9 + l * SH_LINE - t->top, 1, 14, 0x101018);
    }
    int whole = t->lines * SH_LINE + 16;
    if (whole > t->h) {
        int h = MAX((int)((int64_t)t->h * t->h / whole), 24);
        cv_rect(t->x + t->w - 13, t->y, 13, t->h, 0xeceef4);
        cv_box(t->x + t->w - 11, t->y + 2 + (int)((int64_t)(t->h - 4 - h) * t->top / (whole - t->h)), 9, h, 4, 0xb8bccc, 0x9a9eb2);
    }
}
static void sh_set(struct sheet *t, int n)     /* the text is new */
{
    t->n = n;
    t->top = t->from = t->to = 0;
    sh_lay(t);
}
static void sh_put(struct sheet *t, const char *s, int n)      /* in place of the selection */
{
    int a = MIN(t->from, t->to), b = MAX(t->from, t->to);
    n = MIN(n, t->cap - 1 - (t->n - (b - a)));
    if (n < 0)
        return;
    memmove(t->s + a + n, t->s + b, (size_t)(t->n - b));
    memcpy(t->s + a, s, (size_t)n);
    t->n += n - (b - a);
    t->s[t->n] = 0;
    t->from = t->to = a + n;
    sh_lay(t);
    sh_see(t);
}
static bool sh_word(char c) { return (uint8_t)c > 32 && c != ',' && c != '.' && c != '(' && c != ')' && c != ';' && c != '!' && c != '?'; }
static void sh_press(struct sheet *t, int x, int y, int clicks, bool shift)
{
    int at = sh_at(t, x, y);
    t->to = at;
    if (!shift)
        t->from = at;
    if (clicks == 2) {
        while (t->from > 0 && sh_word(t->s[t->from - 1]))
            t->from--;
        while (t->to < t->n && sh_word(t->s[t->to]))
            t->to++;
    }
    app_dirty = true;
}
static void sh_drag(struct sheet *t, int x, int y)
{
    int was = t->to;
    t->to = sh_at(t, x, y);
    if (y < t->y || y > t->y + t->h)
        sh_scroll(t, y < t->y ? -SH_LINE : SH_LINE);
    if (t->to != was)
        app_dirty = true;
}
static bool sh_key(struct sheet *t, int ch, bool shift)        /* for a sheet that is written on */
{
    int l = sh_line_of(t, t->to), a = MIN(t->from, t->to), b = MAX(t->from, t->to);
    if (ch == 8) {
        if (a == b && !a)
            return true;
        if (a == b)
            t->from = a - 1, t->to = a;
        sh_put(t, "", 0);
    } else if (ch == 28 || ch == 29) {
        t->to = shift || a == b ? MIN(MAX(t->to + (ch == 28 ? -1 : 1), 0), t->n) : ch == 28 ? a : b;
    } else if (ch == 30 || ch == 31) {
        int x = sh_across(t, l, t->to), m = l + (ch == 30 ? -1 : 1);
        t->to = m < 0 ? 0 : m >= t->lines ? t->n : sh_at(t, t->x + 12 + x, t->y + 8 + m * SH_LINE - t->top + 4);
    } else if (ch == 1) {
        t->to = t->line[l];
    } else if (ch == 4) {
        t->to = MIN(t->line[l + 1] - 1, t->n);
    } else if (ch == 13 || ch == 3 || ch == 9 || (ch >= 32 && ch != 127)) {
        char c = ch == 13 || ch == 3 ? '\n' : (char)ch;
        if (ch == 9)
            sh_put(t, "    ", 4);
        else
            sh_put(t, &c, 1), sh_fresh = t->to;
    } else {
        return false;
    }
    if (!shift || ch < 28 || ch > 31)
        t->from = t->to;
    sh_see(t);
    return true;
}
static int sh_copy(const struct sheet *t, char *o, int cap)    /* what is selected, without the marks of links */
{
    int k = 0;
    for (int i = MIN(t->from, t->to); i < MAX(t->from, t->to) && k < cap; i++)
        if (t->s[i] != '\1' && t->s[i] != '\2')
            o[k++] = t->s[i];
    return k;
}
