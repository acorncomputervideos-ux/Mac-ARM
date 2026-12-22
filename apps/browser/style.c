/*
 * Web Browser - style sheets (original code; included by core.c).
 *
 * The part of CSS that this browser's layout can use: colours, fonts,
 * alignment, spacing, widths, what is hidden, and lists. Written from
 * the CSS 2.2 and Selectors specifications. A sheet is read once for each
 * layout into flat arrays: selectors, cut into their parts, and their
 * declarations as numbers. Names are kept as hashes. What isn't understood
 * (a selector, a property, a value) is left out alone, as the standard asks.
 *
 * Understood: elements, .classes, #ids, *, descendants and children (>),
 * :link and :root; @media with widths and media types; @supports and
 * @layer; variables set for the whole page; !important.
 */
enum prop { C_COLOUR, C_BACK, C_SIZE, C_WEIGHT, C_ITALIC, C_FAMILY, C_LINE, C_ALIGN, C_VALIGN, C_SHOW, C_FLOAT, C_WIDTH, C_MAXW,
            C_HEIGHT, C_MT, C_MR, C_MB, C_ML, C_PT, C_PR, C_PB, C_PL, C_EDGE, C_EDGE_T, C_EDGE_B, C_BULLET, C_WHITE, C_CASE,
            C_HIDE, C_N };
enum { SHOW_NONE = 1, SHOW_BLOCK, SHOW_INLINE, SHOW_ROW, SHOW_OTHER };
enum { WHITE_NORMAL, WHITE_PRE, WHITE_NOWRAP };
enum { CASE_NONE, CASE_UPPER, CASE_LOWER, CASE_CAPITAL };
#define NO_COLOUR (-1)

/* Lengths: hundredths, and what of. */
enum { U_PX, U_EM, U_REM, U_PCT, U_AUTO };
#define LEN(v, unit) ((int32_t)((uint32_t)(v) << 3 | (uint32_t)(unit)))
#define LEN_UNIT(l) ((l) & 7)
#define LEN_VALUE(l) ((l) >> 3)

struct sty { uint32_t set; int32_t v[C_N]; };
#define HAS(s, p) ((s)->set >> (p) & 1)

/* An element, as selectors see it. */
struct who { uint32_t tag, id, cls[12]; int ncls; };

struct decl { uint8_t prop; bool important; int32_t v; };
struct part { uint32_t tag, id, cls[3]; bool child; };  /* child: right inside the part before */
struct sel { uint32_t part, decl; uint16_t ndecl; uint8_t nparts; uint32_t weight; int next; };
struct var { uint32_t name; const char *s; int n; };

#define MAX_DECLS 60000
#define MAX_PARTS 40000
#define MAX_SELS 24000
#define MAX_VARS 1000
#define CSS_MAX (1536 << 10)            /* all of a page's sheets together */
static struct decl decls[MAX_DECLS + 64];       /* (the last ones are for style="") */
static struct part parts[MAX_PARTS];
static struct sel sels[MAX_SELS];
static struct var vars[MAX_VARS];
static char css_text[CSS_MAX + 1];
static int ndecls, nparts, nsels, nvars, css_width;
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

static bool css_length(const char *s, int n, int32_t *len)
{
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
    else if (css_is(s, n, "%") || css_is(s, n, "vw"))
        *len = LEN(v, U_PCT);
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
    }
    return 0;
}

static void css_add(enum prop p, int32_t v)
{
    if (ndecls < MAX_DECLS + 64)
        decls[ndecls++] = (struct decl){ (uint8_t)p, false, v };
}

static bool colour_word(const char *s, int n, uint32_t *c)
{
    char w[80];
    bw_copy(w, sizeof w, s, n);
    return bw_colour(w, c);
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

/* An edge: "1px solid #ccc". Its colour, or NO_COLOUR for none. */
static int32_t css_edge(const char *s, int n)
{
    bool line = false, none = false;
    uint32_t c = 0x909090, got;
    int32_t len;
    for (int i = 0, k; (k = css_word(s, n, &i)) > 0;) {
        const char *w = s + i - k;
        if (css_is(w, k, "none") || css_is(w, k, "hidden") || css_is(w, k, "transparent") || (css_length(w, k, &len) && LEN_VALUE(len) <= 0))
            none = true;
        else if (css_is(w, k, "solid") || css_is(w, k, "dotted") || css_is(w, k, "dashed") || css_is(w, k, "double") || css_is(w, k, "groove") ||
                 css_is(w, k, "ridge") || css_is(w, k, "inset") || css_is(w, k, "outset"))
            line = true;
        else if (colour_word(w, k, &got))
            c = got;
        else if (bw_starts(w, (size_t)k, "rgba"))       /* hardly there */
            none = true;
    }
    return line && !none ? (int32_t)c : NO_COLOUR;
}

/* One declaration, variables put in already. */
static void css_decl(const char *p, int pn, const char *s, int n)
{
#define P(name) css_is(p, pn, name)
#define V(word) css_is(s, n, word)
    uint32_t c;
    int32_t len;
    static const char *const sides[] = { "top", "right", "bottom", "left" };
    if (V("inherit") || V("unset") || V("initial") || V("revert"))
        return;
    if (P("color")) {
        if (colour_word(s, n, &c))
            css_add(C_COLOUR, (int32_t)c);
    } else if (P("background-color") || P("background")) {
        for (int i = 0, k; (k = css_word(s, n, &i)) > 0;) {
            const char *w = s + i - k;
            if (css_is(w, k, "none") || css_is(w, k, "transparent")) {
                css_add(C_BACK, NO_COLOUR);
            } else if (css_has(w, k, "gradient(")) {    /* its first colour will do */
                int a = 0;
                while (a < k && w[a] != '(')
                    a++;
                for (a++; a < k; a++) {
                    if ((w[a] == '#' || bw_alpha(w[a])) && colour_word(w + a, k - a, &c)) {
                        css_add(C_BACK, (int32_t)c);
                        break;
                    }
                    for (int deep = 0; a < k && (w[a] != ',' || deep > 0); a++)
                        deep += w[a] == '(' ? 1 : w[a] == ')' ? -1 : 0;
                    while (a + 1 < k && bw_space(w[a + 1]))
                        a++;
                }
            } else if (colour_word(w, k, &c)) {
                css_add(C_BACK, (int32_t)c);
            }
        }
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
        css_add(C_SHOW, V("none") ? SHOW_NONE : V("block") || V("list-item") ? SHOW_BLOCK : bw_starts(s, (size_t)n, "inline") ? SHOW_INLINE
                                                                                         : V("flex") ? SHOW_ROW : SHOW_OTHER);
    } else if (P("flex-direction") || P("flex-flow")) {
        if (css_has(s, n, "column"))
            css_add(C_SHOW, SHOW_OTHER);
    } else if (P("float")) {
        css_add(C_FLOAT, V("left") || V("right"));
    } else if (P("visibility")) {
        css_add(C_HIDE, V("hidden") || V("collapse"));
    } else if (P("clip")) {                             /* words for screen readers only */
        css_add(C_HIDE, bw_starts(s, (size_t)n, "rect(0") || bw_starts(s, (size_t)n, "rect(1px"));
    } else if (P("left") || P("top")) {                 /* ... and put out of sight */
        if (css_length(s, n, &len))
            css_add(C_HIDE, LEN_UNIT(len) != U_AUTO && css_px(len, 16, 1000) <= -900);
    } else if (P("width") || P("max-width") || P("height")) {
        enum prop w = P("width") ? C_WIDTH : P("height") ? C_HEIGHT : C_MAXW;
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
    } else if (bw_starts(p, (size_t)pn, "margin-") || bw_starts(p, (size_t)pn, "padding-")) {
        int skip = bw_lower(p[0]) == 'm' ? 7 : 8;
        for (int i = 0; i < 4; i++)
            if (css_is(p + skip, pn - skip, sides[i]) && css_length(s, n, &len))
                css_add((skip == 7 ? C_MT : C_PT) + i, len);
    } else if (P("border")) {
        int32_t e = css_edge(s, n);
        css_add(C_EDGE, e);
        css_add(C_EDGE_T, NO_COLOUR);
        css_add(C_EDGE_B, NO_COLOUR);
    } else if (P("border-top") || P("border-bottom")) {
        css_add(P("border-top") ? C_EDGE_T : C_EDGE_B, css_edge(s, n));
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
        char t[400];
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

static void css_selector(const char *s, int n, uint32_t decl, int nd)
{
    struct part p[8];
    int np = 0;
    uint32_t weight = 0;
    bool child = false, open = false;
    char w[128];
    int k;
    for (int i = 0; i < n;) {
        char c = s[i];
        if (bw_space(c)) {
            open = false;
            i++;
            continue;
        }
        if (c == '>') {
            if (!np || child)
                return;
            open = false;
            child = true;
            i++;
            continue;
        }
        if (!open) {
            if (np == 8)
                return;
            memset(&p[np], 0, sizeof p[np]);
            p[np++].child = child;
            open = true;
            child = false;
        }
        struct part *q = &p[np - 1];
        if (c == '*') {
            i++;
        } else if (c == '.' || c == '#') {
            i = css_ident(s, n, i + 1, w, sizeof w, &k);
            if (!k)
                return;
            uint32_t h = hash_of(w, k, false);
            if (c == '#') {
                q->id = h;
                weight += 0x10000;
            } else {
                int j = 0;
                while (j < 3 && q->cls[j])
                    j++;
                if (j == 3)
                    return;
                q->cls[j] = h;
                weight += 0x100;
            }
        } else if (c == ':') {
            i = css_ident(s, n, i + 1, w, sizeof w, &k);
            if (css_is(w, k, "root"))
                q->tag = hash_of("html", 4, true);
            else if (!css_is(w, k, "link"))
                return;                         /* hover, before, not(): not for a page that keeps still */
            weight += 0x100;
        } else {
            int was = i;
            i = css_ident(s, n, i, w, sizeof w, &k);
            if (i == was || q->tag)
                return;
            q->tag = hash_of(w, k, true);
            weight++;
        }
    }
    if (!np || child || nsels >= MAX_SELS || nparts + np > MAX_PARTS)
        return;
    const struct part *last = &p[np - 1];
    uint32_t key = last->id ? last->id : last->cls[0] ? last->cls[0] : last->tag;
    memcpy(&parts[nparts], p, sizeof p[0] * (size_t)np);
    sels[nsels] = (struct sel){ (uint32_t)nparts, decl, (uint16_t)nd, (uint8_t)np, weight, buckets[key % 512] };
    buckets[key % 512] = nsels++;
    nparts += np;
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
            for (c = a; c < k && s[c] != ':'; c++)
                ;
            int v = c + 1, pe = c;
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
            if (c < k && css_length(s + v, ve - v, &len) && css_is(s + a, pe - a, "min-width"))
                ok = css_width >= css_px(len, 16, 0);
            else if (c < k && css_is(s + a, pe - a, "max-width"))
                ok = css_width <= css_px(len, 16, 0);
            else                                /* (dark, touch, still pictures...: no) */
                ok = css_is(s + a, pe - a, "prefers-color-scheme") && css_is(s + v, ve - v, "light");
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
    css_width = width;
    for (int i = 0; i < 512; i++)
        buckets[i] = -1;
}

/* Another sheet of the page: its text, without the comments. */
static void css_take(const char *s, size_t n)
{
    char q = 0;
    for (size_t i = 0; i < n && css_n < CSS_MAX - 1;) {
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
    return true;
}

static const struct who *css_above(int k);      /* the k-th element this one is inside (core.c) */

static bool css_climb(const struct part *p, int i, int at, int *patience)
{
    if (i < 0)
        return true;
    for (int k = at - 1; k >= 0 && --*patience > 0; k--) {
        if (css_fits(&p[i], css_above(k)) && css_climb(p, i - 1, k, patience))
            return true;
        if (p[i + 1].child)
            return false;
    }
    return false;
}

static void css_apply(struct sty *s, uint32_t *firm, uint32_t from, int n)
{
    for (int i = 0; i < n; i++) {
        const struct decl *d = &decls[from + (uint32_t)i];
        if ((*firm >> d->prop & 1) && !d->important)
            continue;
        s->set |= 1u << d->prop;
        s->v[d->prop] = d->v;
        if (d->important)
            *firm |= 1u << d->prop;
    }
}

/* The element `w`, inside `depth` others; inl: its style="", or "". */
static void css_style(const struct who *w, int depth, const char *inl, struct sty *s)
{
    uint32_t firm = 0;
    int found[160], n = 0;
    s->set = 0;
    for (int b = -2; nsels && b <= w->ncls; b++) {
        uint32_t key = b == -2 ? w->id : b == -1 ? w->tag : b < w->ncls ? w->cls[b] : 0;
        if (!key && b != w->ncls)
            continue;
        for (int k = buckets[key % 512]; k >= 0 && n < 160; k = sels[k].next) {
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
