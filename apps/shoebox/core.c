/*
 * Shoebox's inside: see core.h. Original code. Included by shoebox.c and by
 * tests/host/test_shoebox.c. Everything a file or a script gives is checked.
 */
#include "apps/shoebox/core.h"

#define SB_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SB_MAX(a, b) ((a) > (b) ? (a) : (b))

static int sb_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : (unsigned char)c; }
static bool sb_letter(int c) { c = sb_low(c); return (c >= 'a' && c <= 'z') || c == '_' || c >= 128; }
static bool sb_digit(int c) { return c >= '0' && c <= '9'; }
static bool sb_same(const char *a, int an, const char *b, int bn)
{
    if (an != bn)
        return false;
    for (int i = 0; i < an; i++)
        if (sb_low(a[i]) != sb_low(b[i]))
            return false;
    return true;
}
static int sb_in(const char *a, int an, const char *b, int bn)         /* where b is in a; -1 */
{
    for (int i = 0; i + bn <= an; i++)
        if (sb_same(a + i, bn, b, bn))
            return i;
    return -1;
}
static void sb_name(char *to, const char *s, int n)
{
    n = SB_MIN(n, SB_NAME - 1);
    memmove(to, s, (size_t)n);
    to[n] = 0;
}

/* ---- the box ---- */
bool sb_set(char **slot, const char *s, int n)
{
    if (n < 0)
        n = s ? (int)strlen(s) : 0;
    n = SB_MIN(n, SB_TEXT_MAX);
    char *p = NULL;
    if (n) {
        if (!(p = sb_get((size_t)n + 1)))
            return false;
        memcpy(p, s, (size_t)n);
        p[n] = 0;
    }
    if (*slot)
        sb_free(*slot);
    *slot = p;
    return true;
}

void sb_empty(struct sb_box *b)
{
    for (int i = 0; i < b->nthings; i++) {
        sb_set(&b->thing[i].text, NULL, 0);
        sb_set(&b->thing[i].script, NULL, 0);
    }
    for (int i = 0; i <= b->ncards; i++)
        sb_set(&b->card[i].script, NULL, 0);
    memset(b, 0, sizeof *b);
}
void sb_new(struct sb_box *b)
{
    sb_empty(b);
    b->ncards = b->at = 1;
    b->card[1].colour = 0xfffdf4;
}

int sb_add_card(struct sb_box *b, int after)
{
    if (b->ncards >= SB_CARDS)
        return 0;
    after = SB_MIN(SB_MAX(after, 0), b->ncards);
    for (int i = b->ncards; i > after; i--)
        b->card[i + 1] = b->card[i];
    for (int i = 0; i < b->nthings; i++)
        if (b->thing[i].card > after)
            b->thing[i].card++;
    struct sb_card *c = &b->card[after + 1];
    memset(c, 0, sizeof *c);
    c->colour = after ? b->card[after].colour : 0xfffdf4;
    b->ncards++;
    return after + 1;
}

void sb_cut_thing(struct sb_box *b, int i)
{
    if (i < 0 || i >= b->nthings)
        return;
    sb_set(&b->thing[i].text, NULL, 0);
    sb_set(&b->thing[i].script, NULL, 0);
    memmove(&b->thing[i], &b->thing[i + 1], (size_t)(b->nthings - i - 1) * sizeof b->thing[0]);
    memset(&b->thing[--b->nthings], 0, sizeof b->thing[0]);
}

void sb_cut_card(struct sb_box *b, int card)
{
    if (card < 1 || card > b->ncards || b->ncards == 1)
        return;
    for (int i = b->nthings - 1; i >= 0; i--)
        if (b->thing[i].card == card)
            sb_cut_thing(b, i);
        else if (b->thing[i].card > card)
            b->thing[i].card--;
    sb_set(&b->card[card].script, NULL, 0);
    memmove(&b->card[card], &b->card[card + 1], (size_t)(b->ncards - card) * sizeof b->card[0]);
    memset(&b->card[b->ncards--], 0, sizeof b->card[0]);
    if (b->at > card || b->at > b->ncards)
        b->at--;
}

int sb_add_thing(struct sb_box *b, int card, int kind, int x, int y)
{
    static const struct { short w, h; const char *text; } as[SB_KINDS] = {
        { 110, 28, "Button" }, { 200, 80, NULL }, { 220, 30, "Words" }, { 128, 128, "duck" }, { 120, 80, NULL }, { 1, 1, NULL },
    };
    if (b->nthings >= SB_THINGS || kind < 0 || kind >= SB_KINDS)
        return -1;
    struct sb_thing *t = &b->thing[b->nthings];
    memset(t, 0, sizeof *t);
    if (!sb_set(&t->text, as[kind].text, -1))
        return -1;
    t->card = card;
    t->kind = (uint8_t)kind;
    t->x = x;
    t->y = y;
    t->w = as[kind].w;
    t->h = as[kind].h;
    t->font = 3;
    t->size = kind == SB_SHAPE || kind == SB_DRAWING ? 3 : kind == SB_LABEL ? 18 : 12;
    t->style = kind == SB_BUTTON ? SB_ROUND : kind == SB_LABEL ? SB_CLEAR : 0;
    t->centred = kind == SB_BUTTON;
    t->ink = 0x202028;
    t->colour = kind == SB_BUTTON ? 0xe4e4ec : kind == SB_SHAPE ? 0xf6c445 : 0xffffff;
    return b->nthings++;
}

int sb_copy_thing(struct sb_box *b, int i, int card)
{
    if (i < 0 || i >= b->nthings || b->nthings >= SB_THINGS)
        return -1;
    struct sb_thing *t = &b->thing[b->nthings], *o = &b->thing[i];
    char *text = NULL, *script = NULL;
    if (!sb_set(&text, o->text, -1) || !sb_set(&script, o->script, -1)) {
        sb_set(&text, NULL, 0);
        return -1;
    }
    *t = *o;
    t->text = text;
    t->script = script;
    t->card = card;
    return b->nthings++;
}

bool sb_copy_card(struct sb_box *b, int card)
{
    if (card < 1 || card > b->ncards || !sb_add_card(b, card))
        return false;
    struct sb_card *c = &b->card[card + 1];
    c->colour = b->card[card].colour;
    sb_set(&c->script, b->card[card].script, -1);
    for (int i = 0, n = b->nthings; i < n; i++)
        if (b->thing[i].card == card)
            sb_copy_thing(b, i, card + 1);
    return true;
}

void sb_move_card(struct sb_box *b, int card, int to)
{
    if (card < 1 || card > b->ncards || to < 1 || to > b->ncards || to == card)
        return;
    int step = to > card ? 1 : -1;
    struct sb_card c = b->card[card];
    for (int i = card; i != to; i += step)
        b->card[i] = b->card[i + step];
    b->card[to] = c;
    for (int i = 0; i < b->nthings; i++) {
        int *k = &b->thing[i].card;
        if (*k == card)
            *k = to;
        else if (*k && (step > 0 ? *k > card && *k <= to : *k < card && *k >= to))
            *k -= step;
    }
    if (b->at == card)
        b->at = to;
    else if (step > 0 ? b->at > card && b->at <= to : b->at < card && b->at >= to)
        b->at -= step;
}

int sb_raise(struct sb_box *b, int i, bool front)
{
    if (i < 0 || i >= b->nthings)
        return -1;
    struct sb_thing t = b->thing[i];
    if (front) {
        memmove(&b->thing[i], &b->thing[i + 1], (size_t)(b->nthings - i - 1) * sizeof t);
        i = b->nthings - 1;
    } else {
        memmove(&b->thing[1], &b->thing[0], (size_t)i * sizeof t);
        i = 0;
    }
    b->thing[i] = t;
    return i;
}

int sb_hit(const struct sb_box *b, int card, int x, int y, bool hidden_too)
{
    for (int pass = 0; pass < 2; pass++)        /* the card's own things are in front */
        for (int i = b->nthings - 1; i >= 0; i--) {
            const struct sb_thing *t = &b->thing[i];
            if (t->card == (pass ? 0 : card) && (hidden_too || !t->hidden) && x >= t->x && y >= t->y && x < t->x + t->w && y < t->y + t->h)
                return i;
        }
    return -1;
}

int sb_find_thing(const struct sb_box *b, int card, const char *name, int n)
{
    if (n > 0)
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < b->nthings; i++)
                if (b->thing[i].card == (pass ? 0 : card) && sb_same(b->thing[i].name, (int)strlen(b->thing[i].name), name, SB_MIN(n, SB_NAME - 1)))
                    return i;
    return -1;
}

int sb_find_card(const struct sb_box *b, const char *name, int n)
{
    if (n <= 0)
        return 0;
    for (int i = 1; i <= b->ncards; i++)
        if (sb_same(b->card[i].name, (int)strlen(b->card[i].name), name, SB_MIN(n, SB_NAME - 1)))
            return i;
    int v = 0;
    for (int i = 0; i < n; i++) {
        if (!sb_digit(name[i]) || v > SB_CARDS)
            return 0;
        v = v * 10 + name[i] - '0';
    }
    return v <= b->ncards ? v : 0;
}

int sb_search(const struct sb_box *b, const char *words, int from)
{
    int n = (int)strlen(words);
    if (!n || b->ncards < 1)
        return 0;
    for (int k = 1; k <= b->ncards; k++) {
        int c = (from - 1 + k) % b->ncards + 1;
        if (sb_in(b->card[c].name, (int)strlen(b->card[c].name), words, n) >= 0)
            return c;
        for (int i = 0; i < b->nthings; i++) {
            const struct sb_thing *t = &b->thing[i];
            if (t->card == c && t->text && t->kind <= SB_LABEL && sb_in(t->text, (int)strlen(t->text), words, n) >= 0)
                return c;
        }
    }
    return 0;
}

static bool sb_int(const char *s, int *pos, int *v)
{
    int i = *pos, sign = 1, d = 0;
    while (s[i] == ' ')
        i++;
    if (s[i] == '-')
        sign = -1, i++;
    if (!sb_digit(s[i]))
        return false;
    for (; sb_digit(s[i]); i++)
        d = SB_MIN(d * 10 + s[i] - '0', 1000000);
    *v = d * sign;
    *pos = i;
    return true;
}
int sb_points(const char *s, int *pos, int *x, int *y) /* "x y x y;x y x y" */
{
    bool first = *pos == 0;
    while (s[*pos] == ' ' || s[*pos] == ';')
        first |= s[(*pos)++] == ';';
    return sb_int(s, pos, x) && sb_int(s, pos, y) ? 1 + first : 0;
}

/* ---- the file: lines of "key value" ---- */
struct sb_out { char *p; int cap, n; };
static void out_c(struct sb_out *o, char c)
{
    if (o->n < o->cap)
        o->p[o->n] = c;
    o->n++;
}
static void out_s(struct sb_out *o, const char *s)
{
    while (*s)
        out_c(o, *s++);
}
static void out_i(struct sb_out *o, int v)
{
    char d[12];
    int n = 0;
    unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
    out_c(o, ' ');
    if (v < 0)
        out_c(o, '-');
    do
        d[n++] = (char)('0' + u % 10);
    while (u /= 10);
    while (n)
        out_c(o, d[--n]);
}
static void out_hex(struct sb_out *o, const char *key, uint32_t c)
{
    out_s(o, key);
    for (int i = 20; i >= 0; i -= 4)
        out_c(o, "0123456789abcdef"[c >> i & 15]);
    out_c(o, '\n');
}
static void out_text(struct sb_out *o, const char *key, const char *s)
{
    if (!s || !*s)
        return;
    out_s(o, key);
    for (; *s; s++)
        if (*s == '\n' || *s == '\r')
            out_s(o, "\\n");
        else if (*s == '\\')
            out_s(o, "\\\\");
        else
            out_c(o, *s);
    out_c(o, '\n');
}
static const char *const sb_kind_name[SB_KINDS] = { "button", "field", "label", "picture", "shape", "drawing" };

int sb_save(const struct sb_box *b, char *out, int cap)
{
    struct sb_out o = { out, cap, 0 };
    out_s(&o, "Shoebox 1\n");
    for (int c = 0; c <= b->ncards; c++) {
        out_s(&o, c ? "\ncard\n" : "\nevery card\n");
        if (c) {
            out_text(&o, "name ", b->card[c].name);
            out_hex(&o, "colour ", b->card[c].colour);
        }
        out_text(&o, "script ", b->card[c].script);
        for (int i = 0; i < b->nthings; i++) {
            const struct sb_thing *t = &b->thing[i];
            if (t->card != c)
                continue;
            out_s(&o, sb_kind_name[t->kind]);
            out_i(&o, t->x);
            out_i(&o, t->y);
            out_i(&o, t->w);
            out_i(&o, t->h);
            out_s(&o, "\nlook");
            out_i(&o, t->style);
            out_i(&o, t->font);
            out_i(&o, t->size);
            out_i(&o, t->face);
            out_i(&o, t->centred);
            out_i(&o, t->hidden);
            out_c(&o, '\n');
            out_text(&o, "name ", t->name);
            out_hex(&o, "colour ", t->colour);
            out_hex(&o, "ink ", t->ink);
            out_text(&o, "text ", t->text);
            out_text(&o, "script ", t->script);
        }
    }
    return o.n;
}

static uint32_t in_hex(const char *s, int n)
{
    uint32_t v = 0;
    for (int i = 0; i < n && i < 6; i++) {
        int c = sb_low(s[i]);
        v = v << 4 | (uint32_t)(sb_digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0);
    }
    return v;
}
static bool in_text(char **slot, const char *s, int n)
{
    n = SB_MIN(n, 2 * SB_TEXT_MAX);
    char *p = n > 0 ? sb_get((size_t)n) : NULL;
    if (n > 0 && !p)
        return false;
    int k = 0;
    for (int i = 0; i < n; i++)
        if (s[i] == '\\' && i + 1 < n)
            p[k++] = s[++i] == 'n' ? '\n' : s[i];
        else if (s[i])
            p[k++] = s[i];
    bool good = sb_set(slot, p, k);
    if (p)
        sb_free(p);
    return good;
}
static int in_int(const char *s, int n, int *pos, int lo, int hi)
{
    char t[16];
    int k = 0, at = 0, v = 0;
    while (*pos < n && s[*pos] == ' ')
        ++*pos;
    while (*pos < n && s[*pos] != ' ' && k < 15)
        t[k++] = s[(*pos)++];
    t[k] = 0;
    sb_int(t, &at, &v);
    return SB_MIN(SB_MAX(v, lo), hi);
}

const char *sb_load(struct sb_box *to, const char *s, int n)
{
    if (n < 9 || memcmp(s, "Shoebox 1", 9))
        return "That isn't a Shoebox file, or it is from a newer Shoebox.";
    struct sb_box *b = sb_get(sizeof *b);
    if (!b)
        return "There isn't enough memory to open it.";
    memset(b, 0, sizeof *b);
    struct sb_thing *t = NULL;
    int card = -1;
    const char *bad = NULL;
    for (int i = 0; i < n && !bad;) {
        int e = i, k = i;
        while (e < n && s[e] != '\n' && s[e] != '\r')
            e++;
        while (k < e && s[k] != ' ')
            k++;
        const char *key = s + i, *v = s + SB_MIN(k + 1, e);
        int kn = k - i, vn = SB_MAX(e - k - 1, 0), p = 0;
        i = e + 1;
#define KEY(w) sb_same(key, kn, w, (int)sizeof w - 1)
        if (KEY("every")) {
            card = 0;
            t = NULL;
        } else if (KEY("card")) {
            if (!(card = sb_add_card(b, b->ncards)))
                bad = "There are more cards in it than Shoebox can hold.";
            t = NULL;
        } else if (card >= 0 && KEY("name")) {
            char *name = NULL;
            in_text(&name, v, vn);
            sb_name(t ? t->name : b->card[card].name, sb_str(name), (int)strlen(sb_str(name)));
            sb_set(&name, NULL, 0);
        } else if (card >= 0 && KEY("colour")) {
            *(t ? &t->colour : &b->card[card].colour) = in_hex(v, vn);
        } else if (card >= 0 && KEY("script")) {
            if (!in_text(t ? &t->script : &b->card[card].script, v, vn))
                bad = "There isn't enough memory to open it.";
        } else if (t && KEY("ink")) {
            t->ink = in_hex(v, vn);
        } else if (t && KEY("text")) {
            if (!in_text(&t->text, v, vn))
                bad = "There isn't enough memory to open it.";
        } else if (t && KEY("look")) {
            t->style = (uint8_t)in_int(v, vn, &p, 0, 9);
            t->font = (uint8_t)in_int(v, vn, &p, 0, 255);
            t->size = (uint8_t)in_int(v, vn, &p, 1, 96);
            t->face = (uint8_t)(in_int(v, vn, &p, 0, 127) & 3);
            t->centred = in_int(v, vn, &p, 0, 1);
            t->hidden = in_int(v, vn, &p, 0, 1);
        } else if (card >= 0) {
            for (int kind = 0; kind < SB_KINDS; kind++)
                if (sb_same(key, kn, sb_kind_name[kind], (int)strlen(sb_kind_name[kind]))) {
                    int at = sb_add_thing(b, card, kind, 0, 0);
                    if (at < 0) {
                        bad = "There is more in it than Shoebox can hold.";
                        break;
                    }
                    t = &b->thing[at];
                    sb_set(&t->text, NULL, 0);
                    t->x = in_int(v, vn, &p, -5000, 5000);
                    t->y = in_int(v, vn, &p, -5000, 5000);
                    t->w = in_int(v, vn, &p, 1, 2000);
                    t->h = in_int(v, vn, &p, 1, 2000);
                }
        }
#undef KEY
    }
    if (!bad && !b->ncards)
        bad = "There are no cards in it.";
    if (bad) {
        sb_empty(b);
        sb_free(b);
        return bad;
    }
    b->at = 1;
    sb_empty(to);
    *to = *b;                           /* its strings go with it */
    sb_free(b);
    return NULL;
}
