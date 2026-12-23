#pragma once
/*
 * Text being typed, and where its lines break: for the programs that draw
 * their own words (from Shoebox; 1.0; original code). No Toolbox calls.
 */
#define ED_MIN(a, b) ((a) < (b) ? (a) : (b))
#define ED_MAX(a, b) ((a) > (b) ? (a) : (b))
typedef int (*ed_width)(const char *s, int n);
struct ed_text { char *s; int cap, n, at, from, goal; };       /* chosen: from `from` to `at` */
static inline bool ed_letter(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c & 0x80); }
static inline bool ed_digit(int c) { return c >= '0' && c <= '9'; }

/* The text in buf, the caret at its end. */
static void ed_begin(struct ed_text *e, char *buf, int cap)
{
    e->s = buf;
    e->cap = cap;
    e->n = e->at = e->from = (int)strlen(buf);
    e->goal = -1;
}
static void ed_cut(struct ed_text *e, int a, int b)
{
    memmove(e->s + a, e->s + b, (size_t)(e->n - b + 1));
    e->n -= b - a;
    e->at = e->from = a;
    e->goal = -1;
}
/* In place of what is chosen. */
static bool ed_type(struct ed_text *e, const char *s, int n)
{
    int a = ED_MIN(e->at, e->from), b = ED_MAX(e->at, e->from);
    if (n < 0 || e->n - (b - a) + n >= e->cap)
        return false;
    ed_cut(e, a, b);
    memmove(e->s + a + n, e->s + a, (size_t)(e->n - a + 1));
    for (int i = 0; i < n; i++)
        e->s[a + i] = s[i] == '\r' ? '\n' : s[i] ? s[i] : ' ';
    e->n += n;
    e->at = e->from = a + n;
    return true;
}
static void ed_rub(struct ed_text *e, bool forward)
{
    if (e->at != e->from)
        ed_cut(e, ED_MIN(e->at, e->from), ED_MAX(e->at, e->from));
    else if (forward && e->at < e->n)
        ed_cut(e, e->at, e->at + 1);
    else if (!forward && e->at)
        ed_cut(e, e->at - 1, e->at);
}
/* more: keep choosing. */
static void ed_move(struct ed_text *e, int to, bool more)
{
    e->at = ED_MIN(ED_MAX(to, 0), e->n);
    if (!more)
        e->from = e->at;
    e->goal = -1;
}
/* Choose the word there. */
static void ed_word(struct ed_text *e, int at)
{
    int a = ED_MIN(ED_MAX(at, 0), e->n), b = a;
    while (a && (ed_letter(e->s[a - 1]) || ed_digit(e->s[a - 1])))
        a--;
    while (b < e->n && (ed_letter(e->s[b]) || ed_digit(e->s[b])))
        b++;
    e->from = a;
    e->at = b;
    e->goal = -1;
}
/* A line: from `from` to *end; where the next one starts, -1: that was the last. */
static int ed_next(const char *s, int n, int from, int width, ed_width w, int *end)
{
    int x = 0, space = -1;
    for (int i = from; i < n; i++) {
        if (s[i] == '\n') {
            *end = i;
            return i + 1;
        }
        x += w(s + i, 1);
        if (s[i] == ' ')
            space = i + 1;              /* a space may hang over the edge */
        else if (x > width && i > from) {
            *end = space > from ? space : i;
            return *end;
        }
    }
    *end = n;
    return -1;
}
static void ed_place(const struct ed_text *e, int at, int width, ed_width w, int *line, int *x)
{
    int from = 0, end, next;
    for (*line = 0; (next = ed_next(e->s, e->n, from, width, w, &end)) >= 0 && at >= next; ++*line)
        from = next;
    *x = 0;
    for (int i = from; i < at && i < end; i++)
        *x += w(e->s + i, 1);
}
static int ed_point(const struct ed_text *e, int line, int x, int width, ed_width w)
{
    int from = 0, end, next;
    if (line < 0)
        return 0;
    while ((next = ed_next(e->s, e->n, from, width, w, &end)) >= 0 && line--)
        from = next;
    if (next < 0 && line > 0)
        return e->n;
    if (next == end)
        end--;                          /* a wrapped line: the place after it is on the next */
    int i = from;
    for (int at = 0; i < end; i++) {
        int c = w(e->s + i, 1);
        if (at + c / 2 >= x)
            break;
        at += c;
    }
    return i;
}
static void ed_updown(struct ed_text *e, int by, bool more, int width, ed_width w)
{
    int line, x;
    ed_place(e, e->at, width, w, &line, &x);
    if (e->goal < 0)
        e->goal = x;
    int goal = e->goal;
    ed_move(e, line + by < 0 ? 0 : ed_point(e, line + by, goal, width, w), more);
    e->goal = goal;
}
