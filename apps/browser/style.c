/*
 * Ninefold Navigator - style sheets (original code; included by core.c).
 *
 * The part of CSS that this browser's layout can use: colours, fonts,
 * alignment, spacing, widths, what is hidden, and lists. Written from
 * the CSS 2.2 and Selectors specifications. A sheet is read once for each
 * layout into flat arrays: selectors, cut into their parts, and their
 * declarations as numbers. Names are kept as hashes. What isn't understood
 * (a selector, a property, a value) is left out alone, as the standard asks.
 *
 * Understood: elements, .classes, #ids, *, [attributes], descendants,
 * children (>) and the one before (+), :link, :root, :first-child,
 * :nth-child(), :not(), :is() and :where(); @media with widths and media
 * types; @import, @supports and @layer; variables; calc(), min(), max() and
 * clamp(); !important; position, corners, shadows, gradients, background
 * pictures, translate() and aspect-ratio.
 */
enum prop { C_COLOUR, C_BACK, C_SIZE, C_WEIGHT, C_ITALIC, C_FAMILY, C_LINE, C_ALIGN, C_VALIGN, C_SHOW, C_FLOAT, C_WIDTH, C_MAXW,
            C_HEIGHT, C_MT, C_MR, C_MB, C_ML, C_PT, C_PR, C_PB, C_PL, C_BULLET, C_WHITE, C_CASE,
            C_HIDE, C_AWAY, C_CLIP, C_FAINT, C_POS, C_OVER, C_CLEAR, C_DIR, C_WRAP, C_JUST, C_ITEMS, C_SELF, C_GROW, C_SHRINK, C_BASIS,
            C_COLGAP, C_ROWGAP, C_COLS, C_AREAS, C_COLUMN, C_ROW, C_AREA, C_MINW, C_LEAD, C_BOX,
            C_LINE_C, C_LINE_W = C_LINE_C + 4, C_LINE_S = C_LINE_W + 4, /* an edge's colour, width and whether it is drawn: top, right, bottom, left */
            C_ROUND = C_LINE_S + 4,                     /* corners: top left, top right, bottom right, bottom left */
            C_SHADOW = C_ROUND + 4, C_GRAD, C_PIC, C_REPEAT, C_PLACE, C_SCALE, C_INK, C_MINH, C_MAXH, C_TOP, C_RIGHT, C_BOTTOM, C_LEFT, C_Z, C_FIT,
            C_RATIO, C_MOVEX, C_MOVEY, C_SOLID, C_FILL, C_STROKE, C_N };
enum { POS_NONE, POS_LOOSE, POS_FIXED, POS_NEAR, POS_STICKY };  /* position */
enum { FIT_FILL, FIT_INSIDE, FIT_COVER, FIT_OWN, FIT_SIZE };    /* object-fit; background-size */
enum { SHOW_NONE = 1, SHOW_BLOCK, SHOW_INLINE, SHOW_ROW, SHOW_GRID, SHOW_TABLE, SHOW_CELL, SHOW_OTHER };
enum { DIR_ROW, DIR_COLUMN, DIR_BACK };         /* flex-direction */
enum { PUT_STRETCH, PUT_START, PUT_CENTER, PUT_END, PUT_BETWEEN, PUT_AROUND };
enum { WHITE_NORMAL, WHITE_PRE, WHITE_NOWRAP };
enum { CASE_NONE, CASE_UPPER, CASE_LOWER, CASE_CAPITAL };
#define NO_COLOUR (-1)
#define INK_COLOUR (-2)                 /* currentColor */
/* Colours: 0xRRGGBB, and above it how much shows through, of 127. */
#define CLEAR_OF(c) ((uint32_t)(c) >> 24)

/* Lengths: hundredths, and what of. */
enum { U_PX, U_EM, U_REM, U_PCT, U_AUTO, U_CALC };        /* U_CALC: a sum, in calcs */
#define LEN(v, unit) ((int32_t)((uint32_t)(v) << 3 | (uint32_t)(unit)))
#define LEN_UNIT(l) ((l) & 7)
#define LEN_VALUE(l) ((l) >> 3)

typedef unsigned __int128 props;
_Static_assert(C_N <= 128, "a bit for each property");
struct sty { props set; int32_t v[C_N]; };
#define HAS(s, p) ((bool)((s)->set >> (p) & 1))

/* An element, as selectors see it. */
struct who {
    uint32_t tag, id, cls[12];
    int ncls;
    int nth;                    /* which of its parent's elements, from 1 */
    const char *t;              /* its tag's text, for [attributes] */
    int n;
};

struct decl { uint8_t prop; bool important, off; int32_t v; };       /* off: no longer said */
enum { NEAR_IN, NEAR_CHILD, NEAR_NEXT };        /* inside the part before, right inside it, right after it */
struct part { uint32_t tag, id, cls[3]; uint16_t more; uint8_t near; };        /* more: in extras, 0: nothing */
enum { E_ATTR, E_NTH, E_ANY, E_NOT, E_NEVER };
struct extra { uint8_t kind, how; uint16_t next; int32_t a, b; };       /* attributes: name and value in notes; nth: an + b; any, not: b parts from a */
struct calc { int32_t px, pct, em, rem; bool plain; };  /* hundredths; plain: a number (in px) without a unit */
struct sel { uint32_t part, decl; uint16_t ndecl; uint8_t nparts; uint32_t weight; int next; };
struct var { uint32_t name; const char *s; int n; };

#define MAX_DECLS 60000
#define MAX_PARTS 40000
#define MAX_SELS 24000
#define MAX_VARS 2000
#define MAX_EXTRAS 12000
#define MAX_CALCS 4000
#define MAX_NOTES (384 << 10)
#define CSS_MAX (1536 << 10)            /* all of a page's sheets together */
static struct decl decls[MAX_DECLS + 64];       /* (the last ones are for style="") */
static struct part parts[MAX_PARTS];
static struct sel sels[MAX_SELS];
static struct var vars[MAX_VARS];
static struct extra extras[MAX_EXTRAS];
static struct calc calcs[MAX_CALCS];
static char notes[MAX_NOTES];           /* words kept as they are: grids, attributes */
static int nextras, ncalcs, nnotes;
static char css_text[CSS_MAX + 1];
static int ndecls, nparts, nsels, nvars, css_width, css_tall = 700;
static size_t css_n;
static int css_patience;                /* variables that a value may still have put in */
static int buckets[512];                /* selectors by the hash of their last part; -1: none */

static uint32_t hash_of(const char *s, int n, bool lower)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++)
        h = (h ^ (uint8_t)(lower ? bw_lower(s[i]) : s[i])) * 16777619u;
    return h ? h : 1;
}

/* ---- values ---- */
/* The next word of a value: s[*i..n), brackets kept whole. Its length. */
static int css_word(const char *s, int n, int *i)
{
    while (*i < n && bw_space(s[*i]))
        (*i)++;
    int from = *i, deep = 0;
    char q = 0;
    for (; *i < n; (*i)++) {
        char c = s[*i];
        if (q)
            q = c == q ? 0 : q;
        else if (c == '"' || c == '\'')
            q = c;
        else if (c == '(')
            deep++;
        else if (c == ')')
            deep--;
        else if (bw_space(c) && deep <= 0)
            break;
    }
    return *i - from;
}

static bool css_is(const char *s, int n, const char *w) { return (int)strlen(w) == n && bw_starts(s, (size_t)n, w); }

static bool css_has(const char *s, int n, const char *w)
{
    for (int i = 0; i < n; i++)
        if (bw_starts(s + i, (size_t)(n - i), w))
            return true;
    return false;
}

/* A number in hundredths; how many characters it took, 0: none. */
static int css_number(const char *s, int n, int *v)
{
    int i = 0, a = 0, digits = 0;
    bool neg = n && s[0] == '-';
    i += n && (s[0] == '-' || s[0] == '+');
    for (; i < n && bw_digit(s[i]); i++, digits++)
        a = a > 20000 ? a : a * 10 + s[i] - '0';
    a *= 100;
    if (i + 1 < n && s[i] == '.' && bw_digit(s[i + 1]))
        for (int k = 10, j = ++i; i < n && bw_digit(s[i]); i++, digits++)
            a += i - j < 2 ? (s[i] - '0') * k : 0, k /= 10;
    *v = neg ? -a : a;
    return digits ? i : 0;
}

static int css_note(const char *s, int n)      /* 0: "", or no room */
{
    if (n <= 0 || nnotes + n + 1 > MAX_NOTES)
        return 0;
    int at = nnotes;
    memcpy(notes + at, s, (size_t)n);
    notes[at + n] = 0;
    nnotes += n + 1;
    return at;
}

/* ---- sums ---- */
static int32_t calc_cut(int64_t v) { return (int32_t)(v > 20000000 ? 20000000 : v < -20000000 ? -20000000 : v); }

static struct calc calc_mix(struct calc a, struct calc b, int64_t ka, int64_t kb, int64_t of)
{
    return (struct calc){ calc_cut((a.px * ka + b.px * kb) / of), calc_cut((a.pct * ka + b.pct * kb) / of), calc_cut((a.em * ka + b.em * kb) / of),
                          calc_cut((a.rem * ka + b.rem * kb) / of), a.plain && b.plain };
}

/* About how long: to choose between two. */
static int64_t calc_guess(struct calc c) { return c.px + (int64_t)c.pct * css_width / 100 + (c.em + (int64_t)c.rem) * 16; }

static bool calc_sum(const char **s, const char *e, struct calc *out, int deep);

static bool calc_value(const char **s, const char *e, struct calc *out, int deep)
{
    while (*s < e && bw_space(**s))
        (*s)++;
    size_t left = (size_t)(e - *s);
    static const char *const names[] = { "(", "calc(", "min(", "max(", "clamp(" };
    for (int f = 0; f < 5; f++) {
        if (!bw_starts(*s, left, names[f]))
            continue;
        *s += strlen(names[f]);
        struct calc c[3];
        int n = 0;
        for (; n < 40; n++) {
            struct calc v;
            if (deep > 8 || !calc_sum(s, e, &v, deep + 1))
                return false;
            if (f < 4 && n)                     /* the least or the most so far */
                c[0] = (calc_guess(v) < calc_guess(c[0])) == (f == 2) ? v : c[0];
            else if (n < 3)
                c[n] = v;
            if (*s < e && **s == ',' && f > 1)
                (*s)++;
            else
                break;
        }
        if (*s >= e || **s != ')')
            return false;
        (*s)++;
        if (f == 4) {
            if (n != 2)
                return false;
            c[0] = calc_guess(c[1]) > calc_guess(c[2]) ? c[2] : calc_guess(c[1]) < calc_guess(c[0]) ? c[0] : c[1];
        }
        *out = c[0];
        return true;
    }
    int v, k = css_number(*s, (int)left, &v), u = k;
    if (!k)
        return false;
    while (u < (int)left && (bw_alpha((*s)[u]) || (*s)[u] == '%'))
        u++;
    const char *w = *s + k;
    int wn = u - k;
    *s += u;
    v = calc_cut(v);
    *out = (struct calc){ 0, 0, 0, 0, !wn };
    if (!wn || css_is(w, wn, "px"))
        out->px = v;
    else if (css_is(w, wn, "%"))
        out->pct = v;
    else if (css_is(w, wn, "em"))
        out->em = v;
    else if (css_is(w, wn, "rem"))
        out->rem = v;
    else if (css_is(w, wn, "ch") || css_is(w, wn, "ex"))
        out->em = v / 2;
    else if (css_is(w, wn, "pt"))
        out->px = v / 3 * 4;
    else if (css_is(w, wn, "vw") || css_is(w, wn, "dvw") || css_is(w, wn, "vmax"))
        out->px = calc_cut((int64_t)v * css_width / 100);
    else if (css_is(w, wn, "vh") || css_is(w, wn, "dvh") || css_is(w, wn, "svh") || css_is(w, wn, "vmin"))
        out->px = calc_cut((int64_t)v * css_tall / 100);
    else
        return false;
    return true;
}

static bool calc_sum(const char **s, const char *e, struct calc *out, int deep)
{
    struct calc total = { 0, 0, 0, 0, true }, v, w;
    for (int sign = 1, first = 1;; first = 0) {
        if (!calc_value(s, e, &v, deep))
            return false;
        for (;;) {
            while (*s < e && bw_space(**s))
                (*s)++;
            if (*s >= e || (**s != '*' && **s != '/'))
                break;
            bool by = *(*s)++ == '*';
            if (!calc_value(s, e, &w, deep) || (by ? !v.plain && !w.plain : !w.plain || !w.px))
                return false;
            if (!by)
                v = calc_mix(v, v, 100, 0, w.px);
            else if (w.plain)
                v = calc_mix(v, v, w.px, 0, 100);
            else
                v = calc_mix(w, w, v.px, 0, 100);
        }
        total = first ? v : calc_mix(total, v, 1, sign, 1);
        if (*s >= e || (**s != '+' && **s != '-'))
            break;
        sign = *(*s)++ == '+' ? 1 : -1;
    }
    *out = total;
    return true;
}

static bool css_length(const char *s, int n, int32_t *len)
{
    if (n > 4 && s[n - 1] == ')') {
        struct calc c;
        const char *at = s;
        if (!calc_sum(&at, s + n, &c, 0) || at != s + n || (c.plain && c.px))
            return false;
        int parts = !!c.px + !!c.pct + !!c.em + !!c.rem;
        if (parts < 2) {
            *len = c.pct ? LEN(c.pct, U_PCT) : c.em ? LEN(c.em, U_EM) : c.rem ? LEN(c.rem, U_REM) : LEN(c.px, U_PX);
            return true;
        }
        if (ncalcs >= MAX_CALCS)
            return false;
        calcs[++ncalcs - 1] = c;
        *len = LEN(ncalcs, U_CALC);
        return true;
    }
    int v, k = css_number(s, n, &v);
    if (css_is(s, n, "auto"))
        return *len = LEN(0, U_AUTO), true;
    if (!k)
        return false;
    s += k;
    n -= k;
    v = v > 2000000 ? 2000000 : v < -2000000 ? -2000000 : v;
    if ((!n && !v) || css_is(s, n, "px"))
        *len = LEN(v, U_PX);
    else if (css_is(s, n, "em"))
        *len = LEN(v, U_EM);
    else if (css_is(s, n, "rem"))
        *len = LEN(v, U_REM);
    else if (css_is(s, n, "ch") || css_is(s, n, "ex"))
        *len = LEN(v / 2, U_EM);
    else if (css_is(s, n, "pt"))
        *len = LEN(v * 4 / 3, U_PX);
    else if (css_is(s, n, "%"))
        *len = LEN(v, U_PCT);
    else if (css_is(s, n, "vw") || css_is(s, n, "dvw"))
        *len = LEN((int64_t)v * css_width / 100, U_PX);
    else if (css_is(s, n, "vh") || css_is(s, n, "dvh") || css_is(s, n, "svh"))
        *len = LEN((int64_t)v * css_tall / 100, U_PX);
    else
        return false;
    return true;
}

/* In pixels: em is the size of the text, whole what per cent are of. */
static int css_px(int32_t len, int em, int whole)
{
    int64_t v = LEN_VALUE(len);
    switch (LEN_UNIT(len)) {
    case U_PX: return (int)(v / 100);
    case U_EM: return (int)(v * em / 100);
    case U_REM: return (int)(v * 16 / 100);
    case U_PCT: return (int)(v * whole / 10000);
    case U_CALC: {
        const struct calc *c = &calcs[v - 1];
        return (int)((c->px + (int64_t)c->pct * whole / 100 + (int64_t)c->em * em + (int64_t)c->rem * 16) / 100);
    }
    }
    return 0;
}

static void css_add(enum prop p, int32_t v)
{
    if (ndecls < MAX_DECLS + 64)
        decls[ndecls++] = (struct decl){ (uint8_t)p, false, false, v };
}

/* A colour with how much shows through it: currentColor and "transparent" too. */
static bool css_colour(const char *s, int n, int32_t *v)
{
    char w[80];
    uint32_t c;
    int solid;
    if (css_is(s, n, "currentcolor"))
        return *v = INK_COLOUR, true;
    bw_copy(w, sizeof w, s, n);
    if (n < 3 || n > 78 || !(w[0] == '#' || bw_alpha(w[0])) || !colour_read(w, &c, &solid))
        return false;
    *v = solid <= 0 ? NO_COLOUR : (int32_t)(c & 0xffffff) | (127 - solid * 127 / 255) << 24;
    return true;
}

static void css_family(const char *s, int n)
{
    /* the generic name at the end says what kind the others are */
    if (css_has(s, n, "monospace") || css_has(s, n, "courier"))
        css_add(C_FAMILY, 1 + BW_MONO);
    else if (css_has(s, n, "sans") || css_has(s, n, "arial") || css_has(s, n, "helvetica") || css_has(s, n, "verdana") || css_has(s, n, "system-ui"))
        css_add(C_FAMILY, 1 + BW_SANS);
    else if (css_has(s, n, "serif") || css_has(s, n, "times") || css_has(s, n, "georgia"))
        css_add(C_FAMILY, 1 + BW_SERIF);
}

static bool css_size(const char *s, int n)
{
    static const struct { const char *name; int32_t len; } names[] = {
        { "xx-small", LEN(900, U_PX) }, { "x-small", LEN(1000, U_PX) }, { "small", LEN(1300, U_PX) }, { "medium", LEN(1600, U_PX) },
        { "large", LEN(1800, U_PX) }, { "x-large", LEN(2400, U_PX) }, { "xx-large", LEN(3200, U_PX) }, { "smaller", LEN(83, U_EM) },
        { "larger", LEN(120, U_EM) },
    };
    int32_t len;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++)
        if (css_is(s, n, names[i].name))
            return css_add(C_SIZE, names[i].len), true;
    if (!css_length(s, n, &len) || LEN_VALUE(len) <= 0)
        return false;
    css_add(C_SIZE, len);
    return true;
}

static bool css_weight(const char *s, int n)
{
    int v, k = css_number(s, n, &v);
    if (css_is(s, n, "bold") || css_is(s, n, "bolder") || (k == n && k == 3))
        return css_add(C_WEIGHT, k ? v >= 60000 : 1), true;
    if (css_is(s, n, "normal") || css_is(s, n, "lighter"))
        return css_add(C_WEIGHT, 0), true;
    return false;
}

static bool css_lined(const char *w, int k, int32_t *on)
{
    static const char *const kinds[] = { "none", "hidden", "solid", "dotted", "dashed", "double", "groove", "ridge", "inset", "outset" };
    for (int i = 0; i < 10; i++)
        if (css_is(w, k, kinds[i]))
            return *on = i > 1, true;
    return false;
}

static bool css_thick(const char *w, int k, int32_t *len)
{
    if (css_is(w, k, "thin") || css_is(w, k, "medium") || css_is(w, k, "thick"))
        return *len = LEN(css_is(w, k, "thin") ? 100 : css_is(w, k, "medium") ? 300 : 500, U_PX), true;
    return css_length(w, k, len) && LEN_UNIT(*len) != U_AUTO && LEN_VALUE(*len) >= 0;
}

/* Edges, "1px solid #ccc", for the sides in the set `sides` (1: top, 2: right...). */
static void css_edge(const char *s, int n, int sides)
{
    int32_t colour = INK_COLOUR, thick = LEN(300, U_PX), on = 0;
    for (int i = 0, k; (k = css_word(s, n, &i)) > 0;) {
        const char *w = s + i - k;
        if (!css_lined(w, k, &on) && !css_thick(w, k, &thick))
            css_colour(w, k, &colour);
    }
    for (int i = 0; i < 4; i++)
        if (sides >> i & 1) {
            css_add(C_LINE_C + i, colour);
            css_add(C_LINE_W + i, thick);
            css_add(C_LINE_S + i, on);
        }
}

/* "border-color: a b c d" and the like: one to four of them, for the sides they are for. */
static void css_edges(const char *s, int n, enum prop first, int sides)
{
    int32_t v[4] = { 0 };
    int k = 0;
    for (int i = 0, w; k < 4 && (w = css_word(s, n, &i)) > 0; k++) {
        const char *t = s + i - w;
        if (!(first == C_LINE_C ? css_colour(t, w, &v[k]) : first == C_LINE_W ? css_thick(t, w, &v[k]) : first == C_LINE_S ? css_lined(t, w, &v[k]) : css_length(t, w, &v[k])))
            return;
    }
    if (!k)
        return;
    int32_t four[4] = { v[0], v[k > 1 ? 1 : 0], v[k > 2 ? 2 : 0], v[k > 3 ? 3 : k > 1 ? 1 : 0] };
    for (int i = 0; i < 4; i++)
        if (sides >> i & 1)
            css_add(first + i, four[i]);
}

/* What is in the brackets of the first `name(` in s, and where that begins. */
static bool css_call(const char *s, int n, const char *name, int *at, int *from, int *to)
{
    int k = (int)strlen(name);
    for (int i = 0; i + k < n; i++) {
        if (!bw_starts(s + i, (size_t)(n - i), name))
            continue;
        int deep = 0, e = i + k;
        char q = 0;
        for (; e < n; e++) {
            if (q)
                q = s[e] == q ? 0 : q;
            else if (s[e] == '"' || s[e] == '\'')
                q = s[e];
            else if (s[e] == '(')
                deep++;
            else if (s[e] == ')' && !deep--)
                break;
        }
        *at = i, *from = i + k, *to = e;
        return true;
    }
    return false;
}

/* The pictures of a background: url() and gradients. */
static void css_pictures(const char *s, int n)
{
    int at, a, e, pic = -1;
    int32_t note = 0;
    if (css_call(s, n, "url(", &at, &a, &e)) {
        pic = at;
        while (a < e && (bw_space(s[a]) || s[a] == '"' || s[a] == '\''))
            a++;
        while (e > a && (bw_space(s[e - 1]) || s[e - 1] == '"' || s[e - 1] == '\''))
            e--;
        note = e > a && s[a] != '#' ? css_note(s + a, e - a) : 0;
    }
    css_add(C_PIC, note);
    note = 0;
    if (css_call(s, n, "gradient(", &at, &a, &e)) {
        int b = at;
        while (b > 0 && (bw_alpha(s[b - 1]) || s[b - 1] == '-'))
            b--;
        note = css_note(s + b, e - b);          /* "linear-gradient(..."; a '^' before it: it is over the picture */
        if (note && pic > at && nnotes + 1 < MAX_NOTES) {
            memmove(notes + note + 1, notes + note, (size_t)(nnotes - note));
            notes[note] = '^';
            nnotes++;
        }
    }
    css_add(C_GRAD, note);
}

static bool css_place_word(const char *w, int k)
{
    int32_t len;
    return css_is(w, k, "left") || css_is(w, k, "right") || css_is(w, k, "top") || css_is(w, k, "bottom") || css_is(w, k, "center") || (css_length(w, k, &len) && LEN_UNIT(len) != U_AUTO);
}

static int32_t css_repeat(const char *s, int n)        /* 1: across, 2: down */
{
    return css_has(s, n, "no-repeat") ? 0 : css_has(s, n, "repeat-x") ? 1 : css_has(s, n, "repeat-y") ? 2 : 3;
}

/* One declaration, variables put in already. */
static void css_decl(const char *p, int pn, const char *s, int n)
{
#define P(name) css_is(p, pn, name)
#define V(word) css_is(s, n, word)
    int32_t len;
    static const char *const sides[] = { "top", "right", "bottom", "left" };
    if (V("inherit") || V("unset") || V("initial") || V("revert") || V("revert-layer")) {
        /* as if nothing had been said: what passes on passes on, the rest is as it begins */
        static const struct { const char *name; uint8_t first, n; } says[] = {
            { "font-size", C_SIZE, 1 }, { "font-weight", C_WEIGHT, 1 }, { "font-style", C_ITALIC, 1 }, { "font-family", C_FAMILY, 1 }, { "line-height", C_LEAD, 1 },
            { "text-align", C_ALIGN, 1 }, { "white-space", C_WHITE, 1 }, { "text-transform", C_CASE, 1 }, { "text-decoration", C_LINE, 1 }, { "text-decoration-line", C_LINE, 1 },
            { "background-color", C_BACK, 1 }, { "border-radius", C_ROUND, 4 }, { "box-shadow", C_SHADOW, 1 }, { "position", C_POS, 1 }, { "width", C_WIDTH, 1 },
            { "height", C_HEIGHT, 1 }, { "max-width", C_MAXW, 1 }, { "min-width", C_MINW, 1 }, { "max-height", C_MAXH, 1 }, { "min-height", C_MINH, 1 }, { "fill", C_FILL, 1 },
            { "border", C_LINE_S, 4 }, { "float", C_FLOAT, 1 }, { "opacity", C_SOLID, 1 }, { "overflow", C_OVER, 1 }, { "flex-grow", C_GROW, 1 }, { "flex-basis", C_BASIS, 1 },
        };
        if (P("color"))
            css_add(C_COLOUR, V("initial") ? 0 : INK_COLOUR);
        for (unsigned i = 0; i < sizeof says / sizeof says[0]; i++)
            for (int k = 0; P(says[i].name) && k < says[i].n; k++)
                css_add((enum prop)(says[i].first + k), 0), decls[ndecls - 1].off = true;
        return;
    }
    int32_t v32;
    if (P("color") || P("-webkit-text-fill-color")) {
        if (css_colour(s, n, &v32) && v32 != NO_COLOUR)
            css_add(C_COLOUR, v32);
    } else if (P("background-color")) {
        if (css_colour(s, n, &v32))
            css_add(C_BACK, v32);
    } else if (P("background-image")) {
        css_pictures(s, n);
    } else if (P("background")) {
        int place = -1, place_end = 0, over = -1, over_end = 0;
        bool first = true;
        css_add(C_BACK, NO_COLOUR);
        css_pictures(s, n);
        for (int i = 0, k; (k = css_word(s, n, &i)) > 0;) {
            const char *w = s + i - k;
            bool comma = w[k - 1] == ',';
            k -= comma;
            if (css_has(w, k, "url(") || css_has(w, k, "gradient(")) {
                ;
            } else if (css_has(w, k, "repeat")) {
                if (first)
                    css_add(C_REPEAT, css_repeat(w, k));
            } else if (first && (w[0] == '/' || css_has(w, k, "/") || over == -2)) {        /* "center / cover", with or without the spaces */
                int cut = 0;
                while (cut < k && w[cut] != '/')
                    cut++;
                if (cut < k && cut && css_place_word(w, cut))
                    place = place < 0 ? (int)(w - s) : place, place_end = (int)(w - s) + cut;
                cut = cut == k ? 0 : cut + 1;
                over = cut < k ? (int)(w - s) + cut : -2;
                over_end = (int)(w - s) + k;
            } else if (first && over >= 0 && (css_is(w, k, "auto") || css_length(w, k, &len))) {
                over_end = (int)(w - s) + k;
            } else if (first && over < 0 && css_place_word(w, k)) {
                place = place < 0 ? (int)(w - s) : place, place_end = (int)(w - s) + k;
            } else if (css_colour(w, k, &v32)) {
                css_add(C_BACK, v32);
            }
            first = first && !comma;
        }
        css_add(C_PLACE, place >= 0 ? css_note(s + place, place_end - place) : 0);
        css_add(C_SCALE, over >= 0 ? css_note(s + over, over_end - over) : 0);
    } else if (P("background-repeat")) {
        css_add(C_REPEAT, css_repeat(s, n));
    } else if (P("background-position")) {
        css_add(C_PLACE, css_note(s, n));
    } else if (P("background-size")) {
        css_add(C_SCALE, css_note(s, n));
    } else if (P("background-clip") || P("-webkit-background-clip")) {
        css_add(C_INK, V("text"));
    } else if (P("box-shadow")) {
        css_add(C_SHADOW, V("none") ? 0 : css_note(s, n));
    } else if (P("object-fit")) {
        css_add(C_FIT, V("contain") || V("scale-down") ? FIT_INSIDE : V("cover") ? FIT_COVER : V("none") ? FIT_OWN : FIT_FILL);
    } else if (P("aspect-ratio")) {             /* the width, in thousandths of the height */
        int a = 0, b = 100, i = 0;
        if (bw_starts(s, (size_t)n, "auto"))
            i = 4;
        while (i < n && bw_space(s[i]))
            i++;
        int k = css_number(s + i, n - i, &a);
        for (i += k; i < n && (bw_space(s[i]) || s[i] == '/'); i++)
            ;
        css_number(s + i, n - i, &b);
        css_add(C_RATIO, k && a > 0 && b > 0 ? (int32_t)MIN((int64_t)a * 1000 / b, 100000) : 0);
    } else if (P("transform") || P("translate") || P("-webkit-transform")) {
        int at, a, e, i;
        int32_t x = 0, y = 0;
        if (P("translate") ? (a = 0, e = n, true) : css_call(s, n, "translate(", &at, &a, &e) || css_call(s, n, "translate3d(", &at, &a, &e)) {
            for (i = a; i < e && s[i] != ',' && !(P("translate") && bw_space(s[i])); i++)
                ;
            css_length(s + a, i - a, &x);
            for (i++; i < e && bw_space(s[i]); i++)
                ;
            for (a = i; i < e && s[i] != ','; i++)
                ;
            css_length(s + a, i - a, &y);
        }
        if (css_call(s, n, "translatex(", &at, &a, &e))
            css_length(s + a, e - a, &x);
        if (css_call(s, n, "translatey(", &at, &a, &e))
            css_length(s + a, e - a, &y);
        css_add(C_MOVEX, LEN_UNIT(x) == U_AUTO ? 0 : x);
        css_add(C_MOVEY, LEN_UNIT(y) == U_AUTO ? 0 : y);
        css_add(C_CLIP, css_has(s, n, "scale(0)") || css_has(s, n, "scaley(0)") || css_has(s, n, "scalex(0)") || css_has(s, n, "scale(0,"));
    } else if (P("z-index")) {
        int v;
        css_add(C_Z, css_number(s, n, &v) ? v / 100 : 0);
    } else if (P("stroke")) {
        if (V("none") || css_colour(s, n, &v32))
            css_add(C_STROKE, V("none") ? NO_COLOUR : v32);
    } else if (P("fill")) {
        if (V("none"))
            css_add(C_FILL, NO_COLOUR);
        else if (css_colour(s, n, &v32))
            css_add(C_FILL, v32);
    } else if (P("font-size")) {
        css_size(s, n);
    } else if (P("font-weight")) {
        css_weight(s, n);
    } else if (P("font-style")) {
        css_add(C_ITALIC, V("italic") || V("oblique"));
    } else if (P("font-family")) {
        css_family(s, n);
    } else if (P("font")) {
        bool sized = false;
        for (int i = 0, k; !sized && (k = css_word(s, n, &i)) > 0;) {
            const char *w = s + i - k;
            if (css_is(w, k, "italic") || css_is(w, k, "oblique")) {
                css_add(C_ITALIC, 1);
            } else if (!css_weight(w, k)) {
                int a = 0;
                while (a < k && w[a] != '/')
                    a++;
                sized = css_size(w, a);
                if (sized)
                    css_family(s + i, n - i);
            }
        }
    } else if (P("text-decoration") || P("text-decoration-line")) {
        css_add(C_LINE, css_has(s, n, "underline"));
    } else if (P("text-align")) {
        css_add(C_ALIGN, V("center") || V("-webkit-center") ? 1 : V("right") || V("end") ? 2 : 0);
    } else if (P("vertical-align")) {
        css_add(C_VALIGN, V("top") || V("baseline") || V("text-top") ? 1 : V("bottom") ? 2 : 0);
    } else if (P("display")) {
        css_add(C_SHOW, V("none") ? SHOW_NONE : V("block") || V("list-item") || V("flow-root") ? SHOW_BLOCK :
                        bw_starts(s, (size_t)n, "inline") ? SHOW_INLINE : V("flex") ? SHOW_ROW : V("grid") ? SHOW_GRID :
                        V("table") || V("table-row") ? SHOW_TABLE : V("table-cell") ? SHOW_CELL : SHOW_OTHER);
    } else if (P("flex-direction") || P("flex-flow") || P("flex-wrap")) {
        if (!P("flex-wrap"))
            css_add(C_DIR, css_has(s, n, "column") ? DIR_COLUMN : css_has(s, n, "row-reverse") ? DIR_BACK : DIR_ROW);
        if (!P("flex-direction"))
            css_add(C_WRAP, css_has(s, n, "wrap") && !css_has(s, n, "nowrap"));
    } else if (P("justify-content") || P("align-items") || P("align-self") || P("place-items") || P("place-content")) {
        int32_t put = css_has(s, n, "center") ? PUT_CENTER : css_has(s, n, "end") || V("right") ? PUT_END : css_has(s, n, "between") ? PUT_BETWEEN :
                      css_has(s, n, "around") || css_has(s, n, "evenly") ? PUT_AROUND : css_has(s, n, "stretch") || V("normal") || V("auto") ? PUT_STRETCH : PUT_START;
        css_add(P("justify-content") || P("place-content") ? C_JUST : P("align-self") ? C_SELF : C_ITEMS, put);
    } else if (P("flex")) {
        int32_t grow = 100, shrink = 100, basis = LEN(0, U_PX);
        int numbers = 0, v;
        if (V("none") || V("auto")) {
            grow = shrink = V("auto") ? 100 : 0;
            basis = LEN(0, U_AUTO);
        } else {
            for (int i = 0, k; (k = css_word(s, n, &i)) > 0;) {
                const char *w = s + i - k;
                if (numbers < 2 && css_number(w, k, &v) == k)
                    *(numbers++ ? &shrink : &grow) = v;
                else if (css_length(w, k, &len))
                    basis = len;
            }
        }
        css_add(C_GROW, grow);
        css_add(C_SHRINK, shrink);
        css_add(C_BASIS, basis);
    } else if (P("flex-grow") || P("flex-shrink")) {
        int v;
        if (css_number(s, n, &v) == n && v >= 0)
            css_add(P("flex-grow") ? C_GROW : C_SHRINK, v);
    } else if (P("flex-basis") || P("min-width") || P("min-inline-size")) {
        if (css_length(s, n, &len))
            css_add(P("flex-basis") ? C_BASIS : C_MINW, len);
    } else if (P("gap") || P("grid-gap")) {
        int i = 0, k = css_word(s, n, &i);
        if (css_length(s + i - k, k, &len)) {
            css_add(C_ROWGAP, len);
            k = css_word(s, n, &i);
            if (k)
                css_length(s + i - k, k, &len);
            css_add(C_COLGAP, len);
        }
    } else if (P("column-gap") || P("grid-column-gap") || P("row-gap") || P("grid-row-gap")) {
        if (css_length(s, n, &len))
            css_add(css_has(p, pn, "row") ? C_ROWGAP : C_COLGAP, len);
    } else if (P("grid-template-columns")) {
        css_add(C_COLS, V("none") ? 0 : css_note(s, n));
    } else if (P("grid-template-areas")) {
        css_add(C_AREAS, V("none") ? 0 : css_note(s, n));
    } else if (P("grid-template") || P("grid")) {
        for (int i = 0; i < n; i++)
            if (s[i] == '/')
                css_add(C_COLS, css_note(s + i + 1, n - i - 1));
        if (css_has(s, n, "'") || css_has(s, n, "\""))
            css_add(C_AREAS, css_note(s, n));
    } else if (P("grid-column") || P("grid-row") || P("grid-area") || P("grid-column-start") || P("grid-row-start")) {
        css_add(css_has(p, pn, "column") ? C_COLUMN : css_has(p, pn, "row") ? C_ROW : C_AREA, css_note(s, n));
    } else if (P("line-height")) {              /* in hundredths of the text's size, or a length: marked by its unit */
        int v;
        if (css_number(s, n, &v) == n)
            css_add(C_LEAD, LEN(v, U_EM));
        else if (css_length(s, n, &len))
            css_add(C_LEAD, LEN_UNIT(len) == U_PCT ? LEN(LEN_VALUE(len) / 100, U_EM) : len);
        else if (V("normal"))
            css_add(C_LEAD, LEN(0, U_EM));
    } else if (P("box-sizing")) {
        css_add(C_BOX, V("border-box"));
    } else if (P("position")) {
        css_add(C_POS, V("absolute") ? POS_LOOSE : V("fixed") ? POS_FIXED : V("relative") ? POS_NEAR : css_has(s, n, "sticky") ? POS_STICKY : POS_NONE);
    } else if (P("overflow") || P("overflow-y") || P("overflow-x")) {
        css_add(C_OVER, !css_has(s, n, "visible"));
    } else if (P("opacity")) {
        int v;
        int k = css_number(s, n, &v);
        if (k) {
            v = k < n && s[k] == '%' ? v / 100 : v;
            css_add(C_FAINT, v < 5);
            css_add(C_SOLID, v < 0 ? 0 : v > 100 ? 100 : v);
        }
    } else if (P("float")) {
        css_add(C_FLOAT, V("left") || V("inline-start") ? 1 : V("right") || V("inline-end") ? 2 : 0);
    } else if (P("clear")) {
        css_add(C_CLEAR, V("both") ? 3 : V("left") ? 1 : V("right") ? 2 : 0);
    } else if (P("visibility")) {
        css_add(C_HIDE, V("hidden") || V("collapse"));
    } else if (P("clip") || P("clip-path")) {           /* words for screen readers only */
        css_add(C_CLIP, bw_starts(s, (size_t)n, "rect(0") || bw_starts(s, (size_t)n, "rect(1px") || V("inset(50%)") || V("inset(100%)"));
    } else if (P("left") || P("top") || P("right") || P("bottom")) {    /* ... and put out of sight */
        if (css_length(s, n, &len)) {
            if (!P("bottom"))
                css_add(C_AWAY, LEN_UNIT(len) != U_AUTO && css_px(len, 16, 0) <= -900);
            css_add(P("left") ? C_LEFT : P("top") ? C_TOP : P("right") ? C_RIGHT : C_BOTTOM, len);
        }
    } else if (P("inset")) {
        css_edges(s, n, C_TOP, 15);
    } else if (P("width") || P("max-width") || P("height") || P("inline-size") || P("max-inline-size") || P("min-height") || P("max-height") || P("block-size") || P("min-block-size")) {
        enum prop w = P("width") || P("inline-size") ? C_WIDTH : P("height") || P("block-size") ? C_HEIGHT : P("min-height") || P("min-block-size") ? C_MINH : P("max-height") ? C_MAXH : C_MAXW;
        if (css_length(s, n, &len) && LEN_VALUE(len) >= 0)
            css_add(w, len);
        else if (V("none"))
            css_add(w, LEN(0, U_AUTO));
    } else if (P("margin") || P("padding")) {
        enum prop at = P("margin") ? C_MT : C_PT;
        int32_t four[4];
        int k = 0;
        for (int i = 0, w; k < 4 && (w = css_word(s, n, &i)) > 0; k++)
            if (!css_length(s + i - w, w, &four[k]))
                return;
        if (!k)
            return;
        css_add(at, four[0]);
        css_add(at + 1, four[k > 1 ? 1 : 0]);
        css_add(at + 2, four[k > 2 ? 2 : 0]);
        css_add(at + 3, four[k > 3 ? 3 : k > 1 ? 1 : 0]);
    } else if (P("margin-inline") || P("padding-inline") || P("margin-block") || P("padding-block")) {
        int i = 0, k = css_word(s, n, &i);
        enum prop at = (bw_lower(p[0]) == 'm' ? C_MT : C_PT) + (css_has(p, pn, "inline") ? 3 : 0), to = css_has(p, pn, "inline") ? at - 2 : at + 2;
        if (css_length(s + i - k, k, &len)) {
            css_add(at, len);
            k = css_word(s, n, &i);
            if (k)
                css_length(s + i - k, k, &len);
            css_add(to, len);
        }
    } else if (bw_starts(p, (size_t)pn, "margin-") || bw_starts(p, (size_t)pn, "padding-")) {
        int skip = bw_lower(p[0]) == 'm' ? 7 : 8;
        static const char *const flow[] = { "block-start", "inline-end", "block-end", "inline-start" };
        for (int i = 0; i < 4; i++)
            if ((css_is(p + skip, pn - skip, sides[i]) || css_is(p + skip, pn - skip, flow[i])) && css_length(s, n, &len))
                css_add((skip == 7 ? C_MT : C_PT) + i, len);
    } else if (P("border")) {
        css_edge(s, n, 15);
    } else if (P("border-radius")) {            /* ("a / b": ellipses, as if round) */
        int cut = 0;
        while (cut < n && s[cut] != '/')
            cut++;
        while (cut && bw_space(s[cut - 1]))
            cut--;
        css_edges(s, cut, C_ROUND, 15);
    } else if (bw_starts(p, (size_t)pn, "border-")) {
        static const char *const corners[] = { "top-left-radius", "top-right-radius", "bottom-right-radius", "bottom-left-radius" };
        const char *w = p + 7;
        int k = pn - 7, which = 15;
        for (int i = 0; i < 4; i++) {
            if (css_is(w, k, corners[i])) {
                int j = 0, one = css_word(s, n, &j);
                css_edges(s + j - one, one, C_ROUND, 1 << i);
                return;
            }
            int sn = (int)strlen(sides[i]);
            if (bw_starts(w, (size_t)k, sides[i]) && (k == sn || w[sn] == '-')) {
                which = 1 << i;
                w += sn, k -= sn;
                if (!k) {
                    css_edge(s, n, which);
                    return;
                }
                w++, k--;
                break;
            }
        }
        enum prop first = css_is(w, k, "color") ? C_LINE_C : css_is(w, k, "width") ? C_LINE_W : css_is(w, k, "style") ? C_LINE_S : C_N;
        if (first != C_N)
            css_edges(s, n, first, which);
    } else if (P("list-style") || P("list-style-type")) {
        css_add(C_BULLET, !css_has(s, n, "none"));
    } else if (P("white-space")) {
        css_add(C_WHITE, V("pre") ? WHITE_PRE : V("nowrap") ? WHITE_NOWRAP : WHITE_NORMAL);
    } else if (P("text-transform")) {
        css_add(C_CASE, V("uppercase") ? CASE_UPPER : V("lowercase") ? CASE_LOWER : V("capitalize") ? CASE_CAPITAL : CASE_NONE);
    }
#undef P
#undef V
}

/* var(--x, else) put in: what s[0..n) says, in out. false: it can't be known. */
static bool css_vars(const char *s, int n, char *out, int cap, int deep)
{
    int o = 0;
    if (!deep)
        css_patience = 100;
    for (int i = 0; i < n;) {
        if (!bw_starts(s + i, (size_t)(n - i), "var(")) {
            if (o >= cap - 1)
                return false;
            out[o++] = s[i++];
            continue;
        }
        int a = i += 4, par = 1, comma = -1;
        for (; i < n && par; i++) {
            par += s[i] == '(' ? 1 : s[i] == ')' ? -1 : 0;
            if (s[i] == ',' && par == 1 && comma < 0)
                comma = i;
        }
        int end = par ? i : i - 1, e = comma >= 0 ? comma : end;
        while (a < e && bw_space(s[a]))
            a++;
        while (e > a && bw_space(s[e - 1]))
            e--;
        uint32_t h = hash_of(s + a, e - a, false);
        const struct var *v = NULL;
        for (int k = nvars - 1; k >= 0 && !v; k--)
            if (vars[k].name == h)
                v = &vars[k];
        if (deep > 6 || !css_patience-- || (!v && comma < 0))
            return false;
        const char *w = v ? v->s : s + comma + 1;
        if (!css_vars(w, v ? v->n : end - comma - 1, out + o, cap - o, deep + 1))
            return false;
        o += (int)strlen(out + o);
    }
    out[o] = 0;
    return true;
}

/* Declarations, s[0..n): "color: red; margin: 0 !important". */
static void css_decls(const char *s, size_t n, bool only_vars)
{
    for (size_t i = 0; i < n;) {
        size_t a = i, colon = 0;
        int deep = 0;
        bool nested = false;
        char q = 0;
        for (; i < n; i++) {
            char c = s[i];
            if (q) {
                q = c == q ? 0 : q;
                continue;
            }
            if (c == '"' || c == '\'')
                q = c;
            else if (c == '(')
                deep++;
            else if (c == ')')
                deep--;
            else if (c == '{')
                nested = true, deep++;
            else if (c == '}' && --deep <= 0)
                break;
            else if (c == ':' && !colon)
                colon = i;
            else if (c == ';' && deep <= 0)
                break;
        }
        size_t e = i++;
        while (a < e && bw_space(s[a]))
            a++;
        if (nested || colon <= a || e - a > 4000)
            continue;
        size_t pe = colon, v = colon + 1;
        while (pe > a && bw_space(s[pe - 1]))
            pe--;
        while (v < e && bw_space(s[v]))
            v++;
        while (e > v && bw_space(s[e - 1]))
            e--;
        bool var = pe - a > 2 && s[a] == '-' && s[a + 1] == '-', important = false;
        for (size_t k = v; k < e; k++)
            if (s[k] == '!') {
                important = bw_starts(s + k + 1, e - k - 1, "important");
                e = k;
                while (e > v && bw_space(s[e - 1]))
                    e--;
            }
        if (only_vars) {
            if (var && nvars < MAX_VARS)
                vars[nvars++] = (struct var){ hash_of(s + a, (int)(pe - a), false), s + v, (int)(e - v) };
            continue;
        }
        char t[4000];
        int from = ndecls;
        if (var || e == v || !css_vars(s + v, (int)(e - v), t, sizeof t, 0))
            continue;
        int t0 = 0, tn = (int)strlen(t);
        while (t0 < tn && bw_space(t[t0]))
            t0++;
        while (tn > t0 && bw_space(t[tn - 1]))
            tn--;
        css_decl(s + a, (int)(pe - a), t + t0, tn - t0);
        for (; from < ndecls; from++)
            decls[from].important = important;
    }
}

/* ---- selectors ---- */
static int css_ident(const char *s, int n, int i, char *out, int cap, int *len)
{
    int o = 0;
    for (; i < n; i++) {
        char c = s[i];
        if (c == '\\' && i + 1 < n)
            c = s[++i];
        else if (!bw_alpha(c) && !bw_digit(c) && c != '-' && c != '_' && (uint8_t)c < 0x80)
            break;
        if (o < cap)
            out[o++] = c;
    }
    *len = o;
    return i;
}

static uint16_t css_extra(struct part *q, int kind, int how, int32_t a, int32_t b)
{
    if (nextras >= MAX_EXTRAS - 1)
        return 0;
    extras[++nextras] = (struct extra){ (uint8_t)kind, (uint8_t)how, q->more, a, b };
    return q->more = (uint16_t)nextras;
}

/* What :nth-child() counts: "odd", "3", "2n+1". */
static bool css_nth(const char *s, int n, int *a, int *b)
{
    int v, k, i = 0;
    while (n && bw_space(s[n - 1]))
        n--;
    while (n && bw_space(s[0]))
        s++, n--;
    if (css_is(s, n, "odd") || css_is(s, n, "even"))
        return *a = 2, *b = css_is(s, n, "odd"), true;
    k = css_number(s, n, &v);
    *a = 0;
    *b = 0;
    if (k == n && n)
        return *b = v / 100, true;
    i = k ? k : n && (s[0] == '-' || s[0] == '+');
    if (i >= n || bw_lower(s[i]) != 'n')
        return false;
    *a = k ? v / 100 : s[0] == '-' ? -1 : 1;
    for (i++; i < n && bw_space(s[i]); i++)
        ;
    if (i == n)
        return true;
    bool neg = s[i] == '-';
    if (s[i] != '-' && s[i] != '+')
        return false;
    for (i++; i < n && bw_space(s[i]); i++)
        ;
    k = css_number(s + i, n - i, &v);
    *b = neg ? -v / 100 : v / 100;
    return k && i + k == n;
}

static bool css_compound(const char *s, int n, int *at, struct part *q, uint32_t *weight, int deep);

/* The selectors in brackets, each only one part long, put in parts. */
static bool css_list(const char *s, int n, int32_t *first, int32_t *count, uint32_t *weight, int deep)
{
    struct part p[12];
    int np = 0, i = 0;
    if (deep > 2)
        return false;
    for (;;) {
        while (i < n && bw_space(s[i]))
            i++;
        if (np == 12)
            return false;
        memset(&p[np], 0, sizeof p[np]);
        int was = i;
        if (!css_compound(s, n, &i, &p[np], weight, deep + 1) || i == was)
            return false;
        np++;
        while (i < n && bw_space(s[i]))
            i++;
        if (i == n)
            break;
        if (s[i++] != ',')
            return false;
    }
    if (nparts + np > MAX_PARTS)
        return false;
    memcpy(&parts[nparts], p, sizeof p[0] * (size_t)np);
    *first = nparts;
    *count = np;
    nparts += np;
    return true;
}

/* One part, "a.b#c[d]:not(.e)", from s[*at]. false: something in it isn't
 * understood, or can't be on a page that keeps still. */
static bool css_compound(const char *s, int n, int *at, struct part *q, uint32_t *weight, int deep)
{
    char w[128];
    int k, i = *at;
    while (i < n) {
        char c = s[i];
        if (bw_space(c) || c == '>' || c == '+' || c == '~' || c == ',' || c == ')')
            break;
        if (c == '*') {
            i++;
        } else if (c == '.' || c == '#') {
            i = css_ident(s, n, i + 1, w, sizeof w, &k);
            if (!k)
                return false;
            uint32_t h = hash_of(w, k, false);
            if (c == '#') {
                q->id = h;
                *weight += 0x10000;
            } else {
                int j = 0;
                while (j < 3 && q->cls[j])
                    j++;
                if (j == 3)
                    return false;
                q->cls[j] = h;
                *weight += 0x100;
            }
        } else if (c == '[') {
            int name, nn, vs = 0, vn = 0, how = 0;
            i++;
            while (i < n && bw_space(s[i]))
                i++;
            name = i;
            while (i < n && !bw_space(s[i]) && s[i] != '=' && s[i] != ']' &&
                   !(i + 1 < n && s[i + 1] == '=' && (s[i] == '~' || s[i] == '^' || s[i] == '$' || s[i] == '*' || s[i] == '|')))
                i++;
            nn = i - name;
            while (i < n && bw_space(s[i]))
                i++;
            if (i < n && s[i] != ']') {
                how = s[i++];
                if (how != '=' && (i >= n || s[i++] != '='))
                    return false;
                while (i < n && bw_space(s[i]))
                    i++;
                char quote = i < n && (s[i] == '"' || s[i] == '\'') ? s[i++] : 0;
                vs = i;
                while (i < n && (quote ? s[i] != quote : !bw_space(s[i]) && s[i] != ']'))
                    i++;
                vn = i - vs;
                while (i < n && s[i] != ']')
                    i++;
            }
            if (i++ >= n || !nn)
                return false;
            int a = css_note(s + name, nn);
            if (!a || !css_extra(q, E_ATTR, how, a, css_note(s + vs, vn)))
                return false;
            *weight += 0x100;
        } else if (c == ':') {
            i = css_ident(s, n, i + 1, w, sizeof w, &k);
            int from = i, end = i;
            if (i < n && s[i] == '(') {
                int open = 0;
                for (from = ++i; i < n && !(s[i] == ')' && !open); i++)
                    open += s[i] == '(' ? 1 : s[i] == ')' ? -1 : 0;
                if (i >= n)
                    return false;
                end = i++;
            }
            int32_t a = 0, b = 0;
            uint32_t more = 0;
            if (css_is(w, k, "root")) {
                q->tag = hash_of("html", 4, true);
            } else if (css_is(w, k, "link") || css_is(w, k, "any-link") || css_is(w, k, "enabled")) {
                ;
            } else if (css_is(w, k, "first-child")) {
                if (!css_extra(q, E_NTH, 0, 0, 1))
                    return false;
            } else if (css_is(w, k, "nth-child")) {
                int step, first;
                if (!css_nth(s + from, end - from, &step, &first) || !css_extra(q, E_NTH, 0, step, first))
                    return false;
            } else if (css_is(w, k, "not") || css_is(w, k, "is") || css_is(w, k, "where") || css_is(w, k, "matches")) {
                if (!css_list(s + from, end - from, &a, &b, &more, deep) || !css_extra(q, css_is(w, k, "not") ? E_NOT : E_ANY, 0, a, b))
                    return false;
                *weight += css_is(w, k, "where") ? 0 : more;
                continue;
            } else if (deep && (css_is(w, k, "hover") || css_is(w, k, "focus") || css_is(w, k, "active") || css_is(w, k, "focus-within") ||
                                css_is(w, k, "focus-visible") || css_is(w, k, "target") || css_is(w, k, "visited") || css_is(w, k, "last-child") ||
                                css_is(w, k, "disabled"))) {
                if (!css_extra(q, E_NEVER, 0, 0, 0))    /* (what matters is what isn't) */
                    return false;
            } else {
                return false;
            }
            *weight += 0x100;
        } else {
            int was = i;
            i = css_ident(s, n, i, w, sizeof w, &k);
            if (i == was || q->tag)
                return false;
            q->tag = hash_of(w, k, true);
            ++*weight;
        }
    }
    *at = i;
    return true;
}

static void css_selector(const char *s, int n, uint32_t decl, int nd)
{
    struct part p[8];
    int np = 0, was_extras = nextras, was_parts = nparts;
    uint32_t weight = 0;
    uint8_t near = NEAR_IN;
    for (int i = 0; i < n;) {
        char c = s[i];
        if (bw_space(c)) {
            i++;
            continue;
        }
        if (c == '>' || c == '+') {
            if (!np || near)
                goto no;
            near = c == '>' ? NEAR_CHILD : NEAR_NEXT;
            i++;
            continue;
        }
        if (np == 8)
            goto no;
        memset(&p[np], 0, sizeof p[np]);
        p[np].near = near;
        near = NEAR_IN;
        int was = i;
        if (!css_compound(s, n, &i, &p[np++], &weight, 0) || i == was)
            goto no;
    }
    if (!np || near || nsels >= MAX_SELS || nparts + np > MAX_PARTS)
        goto no;
    const struct part *last = &p[np - 1];
    uint32_t key = last->id ? last->id : last->cls[0] ? last->cls[0] : last->tag;
    memcpy(&parts[nparts], p, sizeof p[0] * (size_t)np);
    sels[nsels] = (struct sel){ (uint32_t)nparts, decl, (uint16_t)nd, (uint8_t)np, weight, buckets[key % 512] };
    buckets[key % 512] = nsels++;
    nparts += np;
    return;
no:
    nextras = was_extras;
    nparts = was_parts;
}

/* ---- sheets ---- */
/* Is this window what "@media ..." asks for? */
static bool css_media(const char *s, int n)
{
    int i = 0;
    while (i < n && bw_space(s[i]))
        i++;
    if (i == n)
        return true;
    for (int from = i; from < n;) {             /* any of them, by commas */
        int e = from;
        while (e < n && s[e] != ',')
            e++;
        bool ok = !css_has(s + from, e - from, "print") && !css_has(s + from, e - from, "speech") && !css_has(s + from, e - from, "not ");
        for (int k = from; k < e && ok; k++) {
            if (s[k] != '(')
                continue;
            int a = ++k, c;
            while (k < e && s[k] != ')')
                k++;
            for (c = a; c < k && s[c] != ':' && s[c] != '<' && s[c] != '>'; c++)
                ;
            bool less = c < k && s[c] == '<', more = c < k && s[c] == '>';      /* (width >= 40em) */
            int v = c + 1 + (c + 1 < k && s[c + 1] == '='), pe = c;
            int32_t len = 0;
            while (v < k && bw_space(s[v]))
                v++;
            int ve = k;
            while (ve > v && bw_space(s[ve - 1]))
                ve--;
            while (pe > a && bw_space(s[pe - 1]))
                pe--;
            while (a < pe && bw_space(s[a]))
                a++;
            bool width = css_is(s + a, pe - a, "width"), sized = v <= ve && css_length(s + v, ve - v, &len);
            if (sized && (css_is(s + a, pe - a, "min-width") || (width && more)))
                ok = css_width >= css_px(len, 16, 0);
            else if (sized && (css_is(s + a, pe - a, "max-width") || (width && less)))
                ok = css_width <= css_px(len, 16, 0);
            else                                /* (dark, touch, still pictures...: no) */
                ok = (css_is(s + a, pe - a, "prefers-color-scheme") && v < ve && css_is(s + v, ve - v, "light")) ||
                     (css_is(s + a, pe - a, "prefers-reduced-motion") && !(v < ve && css_is(s + v, ve - v, "no-preference")));
        }
        if (ok)
            return true;
        from = e + 1;
    }
    return false;
}

/* Where the block whose '{' is at i ends (its '}'), or n. */
static size_t css_block(const char *s, size_t n, size_t i)
{
    int deep = 0;
    char q = 0;
    for (; i < n; i++) {
        if (q)
            q = s[i] == q || s[i] == '\n' ? 0 : q;
        else if (s[i] == '"' || s[i] == '\'')
            q = s[i];
        else if (s[i] == '{')
            deep++;
        else if (s[i] == '}' && !--deep)
            return i;
    }
    return n;
}

/* Does a rule for these selectors set variables for the whole page? */
static bool css_whole_page(const char *s, int n)
{
    static const char *const names[] = { ":root", "html", "body", "*", ":host" };
    for (int i = 0, a = 0; i <= n; i++) {
        if (i < n && s[i] != ',')
            continue;
        int e = i;
        while (a < e && bw_space(s[a]))
            a++;
        while (e > a && bw_space(s[e - 1]))
            e--;
        for (unsigned k = 0; k < sizeof names / sizeof names[0]; k++)
            if (css_is(s + a, e - a, names[k]))
                return true;
        a = i + 1;
    }
    return false;
}

static void css_sheet(const char *s, size_t n, bool only_vars, int nest)
{
    for (size_t i = 0; i < n;) {
        if (bw_space(s[i]) || s[i] == '}' || s[i] == ';') {
            i++;
            continue;
        }
        size_t a = i;
        char q = 0;
        for (; i < n && (q || (s[i] != '{' && !(s[i] == ';' && s[a] == '@'))); i++)
            q = q ? (s[i] == q ? 0 : q) : s[i] == '"' || s[i] == '\'' ? s[i] : 0;
        if (i >= n)
            return;
        if (s[i] == ';') {                      /* @import, @charset */
            i++;
            continue;
        }
        size_t e = css_block(s, n, i), in = i + 1;
        i = e + 1;
        size_t head = in - 1 - a;
        if (s[a] == '@') {
            bool yes = (bw_starts(s + a, head, "@media") && css_media(s + a + 6, (int)(head - 6))) || bw_starts(s + a, head, "@layer") ||
                       (bw_starts(s + a, head, "@supports") && !css_has(s + a, (int)head, "not"));
            if (yes && nest < 6)
                css_sheet(s + in, e - in, only_vars, nest + 1);
            continue;
        }
        if (only_vars) {
            if (css_whole_page(s + a, (int)head))
                css_decls(s + in, e - in, true);
            continue;
        }
        int from = ndecls;
        css_decls(s + in, e - in, false);
        if (ndecls > MAX_DECLS)
            ndecls = from;                      /* no room: this rule is left out */
        if (ndecls == from || ndecls - from > 65535)
            continue;
        int deep = 0;
        for (size_t k = a, b = a; k <= a + head; k++) {
            if (k < a + head && (s[k] == '(' || s[k] == '['))
                deep++;
            else if (k < a + head && (s[k] == ')' || s[k] == ']'))
                deep--;
            else if (k == a + head || (s[k] == ',' && !deep)) {
                css_selector(s + b, (int)(k - b), (uint32_t)from, ndecls - from);
                b = k + 1;
            }
        }
    }
}

static void css_begin(int width)
{
    ndecls = nparts = nsels = nvars = 0;
    css_n = 0;
    nextras = ncalcs = 0;
    nnotes = 1;
    notes[0] = 0;
    css_width = width;
    for (int i = 0; i < 512; i++)
        buckets[i] = -1;
}

/* An address in the sheet at `from` (as the page gives it), as the page would write it. */
static void css_address(const char *from, const char *s, int n, char *out, int cap)
{
    int keep = 0, host = 0, colon = 0;
    while (colon < n && (bw_alpha(s[colon]) || bw_digit(s[colon])))
        colon++;
    for (int i = 0; from[i] && from[i] != '?' && from[i] != '#'; i++) {
        if (from[i] == '/' && from[i + 1] == '/' && !host) {
            for (i += 2; from[i] && from[i] != '/' && from[i] != '?'; i++)
                ;
            host = i--;
            keep = host;
        } else if (from[i] == '/') {
            keep = i + 1;
        }
    }
    if (!n || s[0] == '#' || (colon < n && colon && s[colon] == ':') || (n > 1 && s[0] == '/' && s[1] == '/'))
        keep = 0;
    else if (s[0] == '/')
        keep = host;
    keep = keep > cap - 2 ? 0 : keep;
    memcpy(out, from, (size_t)keep);
    if (keep && keep == host && s[0] != '/' && n)
        out[keep++] = '/';
    bw_copy(out + keep, (size_t)(cap - keep), s, n);
}

/* Another sheet of the page: its text, without the comments; from: where it is, "": the page itself. */
static void css_take(const char *s, size_t n, const char *from)
{
    char q = 0;
    for (size_t i = 0; i < n && css_n < CSS_MAX - 1;) {
        if (!q && from[0] && (s[i] == 'u' || s[i] == 'U') && bw_starts(s + i, n - i, "url(") && css_n + BW_URL_MAX + 8 < CSS_MAX) {
            size_t a = i + 4, e;
            while (a < n && bw_space(s[a]))
                a++;
            char quote = a < n && (s[a] == '"' || s[a] == '\'') ? s[a++] : 0;
            for (e = a; e < n && e - a < 20000 && (quote ? s[e] != quote : s[e] != ')' && !bw_space(s[e])); e++)
                ;
            if (e < n && e - a < BW_URL_MAX && !bw_starts(s + a, n - a, "data:")) {
                memcpy(css_text + css_n, "url(\"", 5);
                css_n += 5;
                css_address(from, s + a, (int)(e - a), css_text + css_n, BW_URL_MAX);
                css_n += strlen(css_text + css_n);
                css_text[css_n++] = '"';
                i = e + !!quote;
                continue;
            }
        }
        if (!q && s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
            for (i += 2; i < n && !(s[i] == '*' && i + 1 < n && s[i + 1] == '/'); i++)
                ;
            i += 2;
            css_text[css_n++] = ' ';
            continue;
        }
        if (!q && (bw_starts(s + i, n - i, "<!--") || bw_starts(s + i, n - i, "-->"))) {
            i += s[i] == '<' ? 4 : 3;
            continue;
        }
        q = q ? (s[i] == q || s[i] == '\n' ? 0 : q) : s[i] == '"' || s[i] == '\'' ? s[i] : 0;
        css_text[css_n++] = s[i++];
    }
    css_text[css_n++] = '\n';
}

static void css_end(void)
{
    css_sheet(css_text, css_n, true, 0);
    css_sheet(css_text, css_n, false, 0);
}

/* ---- what an element looks like ---- */
static bool attr(const char *t, int n, const char *name, char *out, int cap);

static bool css_attr(const struct extra *x, const struct who *w)
{
    char v[600];
    const char *want = notes + x->b;
    int n = (int)strlen(want), len;
    if (!w->n || !attr(w->t, w->n, notes + x->a, v, sizeof v))
        return false;
    len = (int)strlen(v);
    switch (x->how) {
    case 0: return true;
    case '=': return css_is(v, len, want);
    case '^': return n && len >= n && !memcmp(v, want, (size_t)n);
    case '$': return n && len >= n && !memcmp(v + len - n, want, (size_t)n);
    case '|': return len >= n && !memcmp(v, want, (size_t)n) && (len == n || v[n] == '-');
    case '*': return n && css_has(v, len, want);
    case '~':
        for (int i = 0, k; (k = css_word(v, len, &i)) > 0;)
            if (css_is(v + i - k, k, want))
                return true;
    }
    return false;
}

static bool css_fits(const struct part *p, const struct who *w)
{
    if ((p->tag && p->tag != w->tag) || (p->id && p->id != w->id))
        return false;
    for (int i = 0; i < 3 && p->cls[i]; i++) {
        int k = 0;
        while (k < w->ncls && w->cls[k] != p->cls[i])
            k++;
        if (k == w->ncls)
            return false;
    }
    for (int e = p->more; e; e = extras[e].next) {
        const struct extra *x = &extras[e];
        bool any = false;
        if (x->kind == E_NEVER || (x->kind == E_ATTR && !css_attr(x, w)))
            return false;
        if (x->kind == E_NTH) {
            int d = w->nth - x->b;
            if (!w->nth || (x->a ? d % x->a || d / x->a < 0 : d))
                return false;
        }
        for (int k = 0; (x->kind == E_ANY || x->kind == E_NOT) && k < x->b && !any; k++)
            any = css_fits(&parts[x->a + k], w);
        if ((x->kind == E_ANY && !any) || (x->kind == E_NOT && any))
            return false;
    }
    return true;
}

static const struct who *css_above(int k);      /* the k-th element this one is inside (core.c) */
static const struct who *css_before(int k);     /* the element before the one at depth k, in the same parent; NULL: none */

/* Do parts i, i - 1... fit round the element at depth `at`, which part i + 1 fits? */
static bool css_climb(const struct part *p, int i, int at, int *patience)
{
    if (i < 0)
        return true;
    if (p[i + 1].near == NEAR_NEXT) {
        const struct who *w = css_before(at);
        /* (what is before that one isn't kept: only the parts further out can follow) */
        return w && css_fits(&p[i], w) && (i == 0 || p[i].near != NEAR_NEXT) && css_climb(p, i - 1, at, patience);
    }
    for (int k = at - 1; k >= 0 && --*patience > 0; k--) {
        if (css_fits(&p[i], css_above(k)) && css_climb(p, i - 1, k, patience))
            return true;
        if (p[i + 1].near == NEAR_CHILD)
            return false;
    }
    return false;
}

static void css_apply(struct sty *s, props *firm, uint32_t from, int n)
{
    for (int i = 0; i < n; i++) {
        const struct decl *d = &decls[from + (uint32_t)i];
        if ((*firm >> d->prop & 1) && !d->important)
            continue;
        s->set |= (props)1 << d->prop;
        s->v[d->prop] = d->v;
        if (d->off)
            s->set &= ~((props)1 << d->prop);
        if (d->important)
            *firm |= (props)1 << d->prop;
    }
}

/* The element `w`, inside `depth` others; inl: its style="", or "". */
static void css_style(const struct who *w, int depth, const char *inl, struct sty *s)
{
    props firm = 0;
    int found[200], n = 0;
    s->set = 0;
    for (int b = -2; nsels && b <= w->ncls; b++) {
        uint32_t key = b == -2 ? w->id : b == -1 ? w->tag : b < w->ncls ? w->cls[b] : 0;
        if (!key && b != w->ncls)
            continue;
        for (int k = buckets[key % 512]; k >= 0 && n < 200; k = sels[k].next) {
            const struct part *p = &parts[sels[k].part], *last = &p[sels[k].nparts - 1];
            int patience = 3000;
            uint32_t own = last->id ? last->id : last->cls[0] ? last->cls[0] : last->tag;
            if (own == key && css_fits(last, w) && css_climb(p, sels[k].nparts - 2, depth, &patience)) {
                int j = n++;                    /* in order: the weightier later, then the later */
                while (j > 0 && (sels[found[j - 1]].weight > sels[k].weight || (sels[found[j - 1]].weight == sels[k].weight && found[j - 1] > k)))
                    found[j] = found[j - 1], j--;
                found[j] = k;
            }
        }
    }
    for (int i = 0; i < n; i++)
        css_apply(s, &firm, sels[found[i]].decl, sels[found[i]].ndecl);
    if (inl[0]) {
        int was = ndecls;
        css_decls(inl, strlen(inl), false);
        css_apply(s, &firm, (uint32_t)was, ndecls - was);
        ndecls = was;
    }
}
