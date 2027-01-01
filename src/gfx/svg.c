/*
 * SVG drawings: see svg.h. Original code, written from the specifications.
 *
 * In here: numbers; the tags and their attributes; colours and style; the
 * filling of shapes, a few lines to each pixel; strokes, which are made into
 * shapes; paths; gradients; and the walk over the drawing.
 */
#include "gfx/svg.h"
#include "heap.h"
#include "kprintf.h"

typedef struct { double a, b, c, d, e, f; } mat;        /* x' = a x + c y + e, y' = b x + d y + f */
typedef struct { double x, y; } pt;
struct str { const char *s; int n; };

/* ---- numbers ---- */
#define PI 3.14159265358979323846
static double root(double x) { return x > 0 ? __builtin_sqrt(x) : 0; }
static double size_of(double x) { return x < 0 ? -x : x; }
static double sine(double x)            /* (radians; good to some ten digits, more than any pixel needs) */
{
    double k = (double)(int64_t)(x / PI + (x < 0 ? -0.5 : 0.5));
    if (x > 1e6 || x < -1e6)
        return 0;
    x -= k * PI;
    double q = x * x, r = x * (1 + q * (-1.0 / 6 + q * (1.0 / 120 + q * (-1.0 / 5040 + q * (1.0 / 362880 + q * (-1.0 / 39916800))))));
    return (int64_t)k & 1 ? -r : r;
}
static double cosine(double x) { return sine(x + PI / 2); }
static double angle(double y, double x)
{
    double ax = size_of(x), ay = size_of(y), t, r = 0;
    if (ax + ay == 0)
        return 0;
    t = ay > ax ? ax / ay : ay / ax;
    if (t > 0.41421356237)
        t = (t - 1) / (t + 1), r = PI / 4;
    double q = t * t;
    r += t * (1 + q * (-1.0 / 3 + q * (1.0 / 5 + q * (-1.0 / 7 + q * (1.0 / 9 + q * (-1.0 / 11 + q * (1.0 / 13 + q * (-1.0 / 15))))))));
    r = ay > ax ? PI / 2 - r : r;
    r = x < 0 ? PI - r : r;
    return y < 0 ? -r : r;
}

static bool space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

static bool number(struct str *s, double *v)    /* and what parts them, before it */
{
    while (s->n && (space(*s->s) || *s->s == ','))
        s->s++, s->n--;
    const char *p = s->s, *e = p + s->n;
    bool neg = p < e && *p == '-', any = false;
    p += p < e && (*p == '-' || *p == '+');
    double r = 0, k = 1;
    for (; p < e && digit(*p); p++, any = true)
        r = r * 10 + (*p - '0');
    if (p < e && *p == '.')
        for (p++; p < e && digit(*p); p++, any = true)
            r += (*p - '0') * (k *= 0.1);
    if (!any)
        return false;
    if (p + 1 < e && (*p == 'e' || *p == 'E') && (digit(p[1]) || (p + 2 < e && (p[1] == '-' || p[1] == '+') && digit(p[2])))) {
        bool less = p[1] == '-';
        int x = 0;
        for (p += digit(p[1]) ? 1 : 2; p < e && digit(*p); p++)
            x = x > 99 ? x : x * 10 + (*p - '0');
        for (; x > 0; x--)
            r = less ? r / 10 : r * 10;
    }
    r = r > 1e9 ? 1e9 : r;
    *v = neg ? -r : r;
    s->n -= (int)(p - s->s);
    s->s = p;
    return true;
}

static mat times(mat m, mat n)          /* n first, then m */
{
    return (mat){ m.a * n.a + m.c * n.b, m.b * n.a + m.d * n.b, m.a * n.c + m.c * n.d, m.b * n.c + m.d * n.d,
                  m.a * n.e + m.c * n.f + m.e, m.b * n.e + m.d * n.f + m.f };
}
static pt go(const mat *m, double x, double y) { return (pt){ m->a * x + m->c * y + m->e, m->b * x + m->d * y + m->f }; }
static const mat same = { 1, 0, 0, 1, 0, 0 };

/* ---- the text of it ---- */
static bool is(struct str s, const char *w) { return s.n == (int)strlen(w) && !memcmp(s.s, w, (size_t)s.n); }
static struct str trim(struct str s)
{
    while (s.n && space(*s.s))
        s.s++, s.n--;
    while (s.n && space(s.s[s.n - 1]))
        s.n--;
    return s;
}
static uint32_t hash(struct str s)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < s.n; i++)
        h = (h ^ (uint8_t)s.s[i]) * 16777619u;
    return h;
}

/* The next attribute of a tag's text. */
static bool next_attr(struct str *t, struct str *name, struct str *value)
{
    while (t->n && (space(*t->s) || *t->s == '/'))
        t->s++, t->n--;
    name->s = t->s;
    while (t->n && *t->s != '=' && !space(*t->s))
        t->s++, t->n--;
    name->n = (int)(t->s - name->s);
    while (t->n && space(*t->s))
        t->s++, t->n--;
    *value = (struct str){ "", 0 };
    if (!t->n || *t->s != '=')
        return name->n > 0;
    for (t->s++, t->n--; t->n && space(*t->s); t->s++, t->n--)
        ;
    if (!t->n)
        return name->n > 0;
    char q = *t->s;
    bool quoted = q == '"' || q == '\'';
    if (quoted)
        t->s++, t->n--;
    value->s = t->s;
    while (t->n && (quoted ? *t->s != q : !space(*t->s)))
        t->s++, t->n--;
    value->n = (int)(t->s - value->s);
    if (quoted && t->n)
        t->s++, t->n--;
    return name->n > 0 || value->n > 0;
}
static bool attr(struct str t, const char *name, struct str *v)
{
    struct str n;
    while (next_attr(&t, &n, v))
        if (is(n, name)) {
            *v = trim(*v);
            return true;
        }
    return false;
}

struct tag { struct str name, at; bool end, alone; uint32_t next; };    /* next: just after it */

/* The next tag from p on; comments and the like are gone past. */
static bool next_tag(const char *d, uint32_t len, uint32_t p, struct tag *t)
{
    for (;;) {
        while (p < len && d[p] != '<')
            p++;
        if (p + 2 >= len)
            return false;
        if (d[p + 1] != '!' && d[p + 1] != '?')
            break;
        const char *stop = len - p > 4 && !memcmp(d + p, "<!--", 4) ? "-->" : len - p > 9 && !memcmp(d + p, "<![CDATA[", 9) ? "]]>" : ">";
        uint32_t k = (uint32_t)strlen(stop);
        int deep = 0;                           /* (<!DOCTYPE svg [ <!ENTITY ...> ]>) */
        for (p += 2; p + k <= len && (deep > 0 || memcmp(d + p, stop, k)); p++)
            deep += k > 1 ? 0 : d[p] == '[' ? 1 : d[p] == ']' ? -1 : 0;
        p += k;
    }
    p++;
    t->end = d[p] == '/';
    p += t->end;
    t->name.s = d + p;
    while (p < len && !space(d[p]) && d[p] != '>' && d[p] != '/')
        p++;
    t->name.n = (int)(d + p - t->name.s);
    for (int i = 0; i < t->name.n; i++)
        if (t->name.s[i] == ':') {              /* svg:path */
            t->name.s += i + 1;
            t->name.n -= i + 1;
            break;
        }
    t->at.s = d + p;
    char q = 0;
    for (; p < len && (q || d[p] != '>'); p++)
        q = q ? (d[p] == q ? 0 : q) : d[p] == '"' || d[p] == '\'' ? d[p] : 0;
    t->at.n = (int)(d + p - t->at.s);
    t->alone = t->at.n && t->at.s[t->at.n - 1] == '/';
    t->next = p < len ? p + 1 : len;
    return true;
}

/* ---- style ---- */
enum { P_NONE, P_COLOUR, P_URL };
struct paint { uint8_t kind; uint32_t rgb; uint32_t at; };      /* at: the gradient's tag */
struct look {
    mat m;
    struct paint fill, stroke;
    double fill_on, stroke_on, on;      /* how solid: fill, stroke, both */
    double width, miter;
    uint8_t cap, join;                  /* 0 butt, 1 round, 2 square; 0 miter, 1 round, 2 bevel */
    bool evenodd, clip_evenodd, hidden;
    uint32_t colour;                    /* currentColor */
    struct str dash;
    double dash_from;
    const uint8_t *clip;                /* w x h: how much of each pixel may be drawn on, NULL: all */
};
struct rule { char kind; uint32_t name; struct str what; };     /* '.', '#', or 0: a tag */
struct id { uint32_t name, at; };
struct edge { float x0, y0, x1, y1; int next; int8_t way; };    /* y0 < y1 */

struct svg {
    const char *d;
    uint32_t len;
    int w, h;
    uint32_t *px;                       /* 0xAARRGGBB, its colour not mixed with anything */
    struct rule *rules;
    struct id *ids;
    int nrules, nids, uses;
    /* the shape being made: lines, in pixels */
    pt *pts;
    int npts, most_pts;
    struct sub { int from, to; bool closed; } *subs;
    int nsubs;
    struct edge *edges;
    int nedges, most_edges;
    bool failed;
    int *first;                         /* edges beginning in each line of samples */
    uint16_t *cover;
    int *live;
    uint8_t *mask;                      /* making a clip: where it goes instead */
    long patience;                      /* work left that one drawing may ask for */
};
#define MAX_PTS 400000
#define MAX_SUBS 20000
#define MAX_RULES 400
#define MAX_IDS 4000

static int hex(char c) { return digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static const struct { const char *name; uint32_t rgb; } named[] = {
    {"black",0},{"white",0xffffff},{"red",0xff0000},{"green",0x8000},{"blue",0xff},{"yellow",0xffff00},{"orange",0xffa500},{"gray",0x808080},
    {"grey",0x808080},{"silver",0xc0c0c0},{"navy",0x80},{"teal",0x8080},{"maroon",0x800000},{"olive",0x808000},{"purple",0x800080},{"lime",0xff00},
    {"aqua",0xffff},{"cyan",0xffff},{"fuchsia",0xff00ff},{"magenta",0xff00ff},{"pink",0xffc0cb},{"gold",0xffd700},{"brown",0xa52a2a},
    {"tomato",0xff6347},{"crimson",0xdc143c},{"coral",0xff7f50},{"salmon",0xfa8072},{"darkred",0x8b0000},{"firebrick",0xb22222},{"indigo",0x4b0082},
    {"violet",0xee82ee},{"plum",0xdda0dd},{"orchid",0xda70d6},{"lavender",0xe6e6fa},{"skyblue",0x87ceeb},{"lightblue",0xadd8e6},{"steelblue",0x4682b4},
    {"royalblue",0x4169e1},{"dodgerblue",0x1e90ff},{"deepskyblue",0xbfff},{"cornflowerblue",0x6495ed},{"darkblue",0x8b},{"mediumblue",0xcd},
    {"midnightblue",0x191970},{"slateblue",0x6a5acd},{"slategray",0x708090},{"slategrey",0x708090},{"turquoise",0x40e0d0},{"forestgreen",0x228b22},
    {"darkgreen",0x6400},{"seagreen",0x2e8b57},{"limegreen",0x32cd32},{"lightgreen",0x90ee90},{"springgreen",0xff7f},{"khaki",0xf0e68c},
    {"beige",0xf5f5dc},{"ivory",0xfffff0},{"wheat",0xf5deb3},{"tan",0xd2b48c},{"chocolate",0xd2691e},{"sienna",0xa0522d},{"peru",0xcd853f},
    {"darkorange",0xff8c00},{"orangered",0xff4500},{"hotpink",0xff69b4},{"deeppink",0xff1493},{"darkgray",0xa9a9a9},{"darkgrey",0xa9a9a9},
    {"lightgray",0xd3d3d3},{"lightgrey",0xd3d3d3},{"dimgray",0x696969},{"dimgrey",0x696969},{"gainsboro",0xdcdcdc},{"whitesmoke",0xf5f5f5},
    {"snow",0xfffafa},{"linen",0xfaf0e6},{"darkslategray",0x2f4f4f},{"rebeccapurple",0x663399},{"lightyellow",0xffffe0},{"lightpink",0xffb6c1},
};

/* false: it isn't one. *on: how solid it says it is, times what was there. */
static bool colour(struct str v, uint32_t *rgb, double *on)
{
    v = trim(v);
    if (v.n && v.s[0] == '#') {
        uint32_t c = 0;
        int n = 0;
        for (; n < v.n - 1 && n < 8 && hex(v.s[n + 1]) >= 0; n++)
            c = c << 4 | (uint32_t)hex(v.s[n + 1]);
        if (n == 4 || n == 8) {
            *on *= n == 4 ? (c & 15) / 15.0 : (c & 255) / 255.0;
            c >>= n == 4 ? 4 : 8;
            n = n == 4 ? 3 : 6;
        }
        if (n != 3 && n != 6)
            return false;
        *rgb = n == 6 ? c : (c >> 8) * 0x110000 | (c >> 4 & 15) * 0x1100 | (c & 15) * 0x11;
        return true;
    }
    if (v.n > 5 && (!memcmp(v.s, "rgb", 3) || !memcmp(v.s, "hsl", 3))) {
        bool hsl = v.s[0] == 'h';
        double c[4] = { 0, 0, 0, 1 };
        struct str s = v;
        while (s.n && *s.s != '(')
            s.s++, s.n--;
        s.s++, s.n--;
        for (int i = 0; i < 4 && s.n > 0; i++) {
            while (s.n && (space(*s.s) || *s.s == '/' || *s.s == ','))
                s.s++, s.n--;
            if (!number(&s, &c[i])) {
                if (i < 3)
                    return false;
                break;
            }
            bool pc = s.n && *s.s == '%';
            if (pc)
                c[i] = i == 3 || hsl ? c[i] / 100 : c[i] * 2.55;
            while (s.n && (letter(*s.s) || *s.s == '%'))
                s.s++, s.n--;
        }
        if (hsl) {
            double l = c[2] > 1 ? 1 : c[2], sat = c[1] > 1 ? 1 : c[1], hi = l <= 0.5 ? l * (1 + sat) : l + sat - l * sat, lo = 2 * l - hi, hue = c[0];
            for (int i = 0; i < 3; i++) {
                double h = hue + 120 - 120 * i;
                h = size_of(h) > 1e6 ? 0 : h - 360 * (double)(int64_t)(h / 360);
                h += h < 0 ? 360 : 0;
                c[i] = 255 * (h < 60 ? lo + (hi - lo) * h / 60 : h < 180 ? hi : h < 240 ? lo + (hi - lo) * (240 - h) / 60 : lo);
            }
        }
        *rgb = 0;
        for (int i = 0; i < 3; i++)
            *rgb = *rgb << 8 | (uint32_t)(c[i] < 0 ? 0 : c[i] > 255 ? 255 : c[i] + 0.5);
        *on *= c[3] < 0 ? 0 : c[3] > 1 ? 1 : c[3];
        return true;
    }
    for (unsigned i = 0; i < sizeof named / sizeof named[0]; i++)
        if (is(v, named[i].name)) {
            *rgb = named[i].rgb;
            return true;
        }
    return false;
}

static uint32_t find_id(const struct svg *g, struct str name)   /* where its tag is, 0: nowhere */
{
    uint32_t h = hash(name);
    for (int i = 0; i < g->nids; i++)
        if (g->ids[i].name == h)
            return g->ids[i].at + 1;
    return 0;
}
static uint32_t url_of(const struct svg *g, struct str v)       /* url(#x), or #x */
{
    while (v.n && *v.s != '#')
        v.s++, v.n--;
    if (v.n < 2)
        return 0;
    v.s++, v.n--;
    int n = 0;
    while (n < v.n && v.s[n] != ')' && v.s[n] != '"' && v.s[n] != '\'')
        n++;
    v.n = n;
    return find_id(g, v);
}

static double length(struct str v, double whole, double none)
{
    double x;
    if (!number(&v, &x))
        return none;
    return v.n && *v.s == '%' ? x * whole / 100 : v.n > 1 && !memcmp(v.s, "pt", 2) ? x * 4 / 3 : v.n > 1 && !memcmp(v.s, "em", 2) ? x * 16 :
           v.n > 1 && !memcmp(v.s, "mm", 2) ? x * 96 / 25.4 : v.n > 1 && !memcmp(v.s, "cm", 2) ? x * 96 / 2.54 : v.n > 1 && !memcmp(v.s, "in", 2) ? x * 96 : x;
}
static double part(struct str v, double none)   /* an opacity */
{
    double x = length(v, 1, none);
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

static void paint_of(const struct svg *g, struct str v, struct look *k, struct paint *p, double *on)
{
    double a = 1;
    if (is(v, "none") || is(v, "transparent")) {
        p->kind = P_NONE;
    } else if (is(v, "currentColor") || is(v, "currentcolor") || is(v, "context-fill") || is(v, "context-stroke")) {
        p->kind = P_COLOUR, p->rgb = k->colour;
    } else if (v.n > 4 && !memcmp(v.s, "url(", 4)) {
        uint32_t at = url_of(g, v);
        p->kind = at ? P_URL : P_NONE;
        p->at = at;
        for (int i = 4; i < v.n && !at; i++)    /* what to do without it */
            if (v.s[i] == ')' && colour((struct str){ v.s + i + 1, v.n - i - 1 }, &p->rgb, &a))
                p->kind = P_COLOUR;
    } else if (colour(v, &p->rgb, &a)) {
        p->kind = P_COLOUR;
        if (a < 1)
            *on = a;
    }
}

/* One property; true: it was known. cs: clip-path's tag goes there. */
static void property(const struct svg *g, struct look *k, struct str n, struct str v, uint32_t *clip)
{
    double x;
    v = trim(v);
    for (int i = 0; i < v.n; i++)
        if (v.s[i] == '!')
            v.n = i, v = trim(v);
    if (!v.n || is(v, "inherit"))
        return;
    if (is(n, "fill"))
        paint_of(g, v, k, &k->fill, &k->fill_on);
    else if (is(n, "stroke"))
        paint_of(g, v, k, &k->stroke, &k->stroke_on);
    else if (is(n, "color"))
        colour(v, &k->colour, &(double){ 1 });
    else if (is(n, "fill-opacity"))
        k->fill_on = part(v, 1);
    else if (is(n, "stroke-opacity"))
        k->stroke_on = part(v, 1);
    else if (is(n, "opacity"))
        k->on *= part(v, 1);
    else if (is(n, "stroke-width"))
        k->width = (x = length(v, 100, 1)) < 0 ? 0 : x;
    else if (is(n, "stroke-miterlimit"))
        k->miter = length(v, 1, 4);
    else if (is(n, "stroke-linecap"))
        k->cap = is(v, "round") ? 1 : is(v, "square") ? 2 : 0;
    else if (is(n, "stroke-linejoin"))
        k->join = is(v, "round") ? 1 : is(v, "bevel") ? 2 : 0;
    else if (is(n, "stroke-dasharray"))
        k->dash = is(v, "none") ? (struct str){ 0 } : v;
    else if (is(n, "stroke-dashoffset"))
        k->dash_from = length(v, 100, 0);
    else if (is(n, "fill-rule"))
        k->evenodd = is(v, "evenodd");
    else if (is(n, "clip-rule"))
        k->clip_evenodd = is(v, "evenodd");
    else if (is(n, "clip-path"))
        *clip = is(v, "none") ? 0 : url_of(g, v);
    else if (is(n, "display") && is(v, "none"))
        k->on = 0;
    else if (is(n, "visibility"))
        k->hidden = !is(v, "visible");
}

static void declarations(const struct svg *g, struct look *k, struct str s, uint32_t *clip)
{
    while (s.n > 0) {
        struct str n = { s.s, 0 }, v;
        while (n.n < s.n && s.s[n.n] != ':' && s.s[n.n] != ';')
            n.n++;
        int i = n.n, deep = 0;
        bool good = i < s.n && s.s[i] == ':';
        v.s = s.s + i + (good ? 1 : 0);
        for (i += good; i < s.n && (s.s[i] != ';' || deep > 0); i++)
            deep += s.s[i] == '(' ? 1 : s.s[i] == ')' ? -1 : 0;
        v.n = (int)(s.s + i - v.s);
        if (good)
            property(g, k, trim(n), v, clip);
        s.s += i + 1;
        s.n -= i + 1;
    }
}

static mat transform(struct str s)
{
    mat m = same;
    while (s.n) {
        while (s.n && !letter(*s.s))
            s.s++, s.n--;
        struct str f = { s.s, 0 };
        while (s.n && letter(*s.s))
            s.s++, s.n--, f.n++;
        while (s.n && *s.s != '(')
            s.s++, s.n--;
        if (!s.n)
            break;
        s.s++, s.n--;
        double v[6] = { 0 };
        int n = 0;
        while (n < 6 && number(&s, &v[n])) {
            while (s.n && letter(*s.s))         /* deg, px */
                s.s++, s.n--;
            n++;
        }
        mat t = same;
        if (is(f, "matrix") && n == 6)
            t = (mat){ v[0], v[1], v[2], v[3], v[4], v[5] };
        else if (is(f, "translate"))
            t.e = v[0], t.f = v[1];
        else if (is(f, "scale"))
            t.a = v[0], t.d = n > 1 ? v[1] : v[0];
        else if (is(f, "rotate")) {
            double c = cosine(v[0] * PI / 180), q = sine(v[0] * PI / 180);
            t = (mat){ c, q, -q, c, v[1] - c * v[1] + q * v[2], v[2] - q * v[1] - c * v[2] };
        } else if (is(f, "skewX") || is(f, "skewY")) {
            double c = cosine(v[0] * PI / 180), q = sine(v[0] * PI / 180) / (size_of(c) < 1e-9 ? 1e-9 : c);
            *(f.s[4] == 'X' ? &t.c : &t.b) = q;
        }
        m = times(m, t);
        while (s.n && *s.s != ')')
            s.s++, s.n--;
    }
    return m;
}

/* ---- the shape: points and lines, in pixels ---- */
static double bound(double v) { return v > 30000 ? 30000 : v < -30000 ? -30000 : v == v ? v : 0; }

static void point(struct svg *g, pt p)
{
    if (g->npts == g->most_pts) {
        int more = g->most_pts ? g->most_pts * 2 : 2048;
        pt *t = more > MAX_PTS ? NULL : kmalloc((size_t)more * sizeof *t);
        if (!t) {
            g->failed = true;
            return;
        }
        if (g->npts)
            memcpy(t, g->pts, (size_t)g->npts * sizeof *t);
        kfree(g->pts);
        g->pts = t;
        g->most_pts = more;
    }
    g->pts[g->npts++] = (pt){ bound(p.x), bound(p.y) };
}
static void sub_begin(struct svg *g)
{
    if (g->nsubs && g->subs[g->nsubs - 1].from == g->npts)
        g->nsubs--;                     /* (nothing came of the last one) */
    if (g->nsubs < MAX_SUBS)
        g->subs[g->nsubs++] = (struct sub){ g->npts, g->npts, false };
}
static void sub_end(struct svg *g, bool closed)
{
    if (g->nsubs)
        g->subs[g->nsubs - 1].to = g->npts, g->subs[g->nsubs - 1].closed = closed;
}

static void curve(struct svg *g, pt a, pt b, pt c, pt d)        /* a has been put down */
{
    double far = size_of(a.x - 2 * b.x + c.x) + size_of(a.y - 2 * b.y + c.y) + size_of(b.x - 2 * c.x + d.x) + size_of(b.y - 2 * c.y + d.y);
    int n = (int)root(bound(far) * 6) + 1;
    n = n > 64 ? 64 : n;
    for (int i = 1; i <= n; i++) {
        double t = (double)i / n, u = 1 - t, q = u * u * u, r = 3 * u * u * t, s = 3 * u * t * t, v = t * t * t;
        point(g, (pt){ q * a.x + r * b.x + s * c.x + v * d.x, q * a.y + r * b.y + s * c.y + v * d.y });
    }
}

static void edge(struct svg *g, pt a, pt b)
{
    if (a.y == b.y)
        return;
    if (g->nedges == g->most_edges) {
        int more = g->most_edges ? g->most_edges * 2 : 4096;
        struct edge *t = more > MAX_PTS * 4 ? NULL : kmalloc((size_t)more * sizeof *t);
        if (!t) {
            g->failed = true;
            return;
        }
        if (g->nedges)
            memcpy(t, g->edges, (size_t)g->nedges * sizeof *t);
        kfree(g->edges);
        g->edges = t;
        g->most_edges = more;
    }
    bool up = a.y > b.y;
    pt p = up ? b : a, q = up ? a : b;
    g->edges[g->nedges++] = (struct edge){ (float)p.x, (float)p.y, (float)q.x, (float)q.y, -1, up ? -1 : 1 };
}
static void polygon(struct svg *g, const pt *p, int n)          /* always the same way round */
{
    double area = 0;
    for (int i = 0; i < n; i++) {
        pt a = p[i], b = p[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
    }
    for (int i = 0; i < n; i++)
        if (area >= 0)
            edge(g, p[i], p[(i + 1) % n]);
        else
            edge(g, p[(i + 1) % n], p[i]);
}

/* ---- filling ---- */
struct stop { double at; uint32_t rgb; double on; };
struct ink { bool grad, round; uint32_t rgb; double on; mat back; int spread, n; struct stop st[24]; };

static uint32_t over(uint32_t s, uint32_t a, uint32_t d)        /* colour s, a of 255 solid, on d */
{
    uint32_t b = d >> 24, out = 0;
    if (a >= 255 || !b)
        return a << 24 | (s & 0xffffff);
    uint32_t left = b * (255 - a) / 255, sum = a + left;
    for (int k = 0; k < 24; k += 8)
        out |= ((s >> k & 255) * a + (d >> k & 255) * left + sum / 2) / sum << k;
    return sum << 24 | out;
}

static uint32_t ink_at(const struct ink *q, double x, double y, double *on)
{
    pt p = go(&q->back, x, y);
    double t = q->round ? root(p.x * p.x + p.y * p.y) : p.x;
    if (q->spread && size_of(t) < 1e6) {
        double f = (double)(int64_t)t;
        f -= f > t;
        t = q->spread == 2 && (int64_t)f & 1 ? 1 - (t - f) : t - f;
    }
    int i = 0;
    while (i < q->n && q->st[i].at < t)
        i++;
    const struct stop *a = &q->st[i ? i - 1 : 0], *b = &q->st[i < q->n ? i : q->n - 1];
    double k = b->at > a->at ? (t - a->at) / (b->at - a->at) : 0;
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    uint32_t c = 0;
    for (int s = 0; s < 24; s += 8)
        c |= (uint32_t)((a->rgb >> s & 255) * (1 - k) + (b->rgb >> s & 255) * k + 0.5) << s;
    *on *= a->on * (1 - k) + b->on * k;
    return c;
}

/* Fills what the edges make, and forgets them. */
static void fill(struct svg *g, bool evenodd, const struct ink *ink, const uint8_t *clip)
{
    int per = g->h <= 256 ? 8 : 4, lines = g->h * per, top = lines, bottom = 0, n = g->nedges;
    g->nedges = 0;
    if (!n || g->failed || ink->on <= 0.002 || g->patience < 0)
        return;
    for (int i = 0; i < lines; i++)
        g->first[i] = -1;
    for (int i = 0; i < n; i++) {
        struct edge *e = &g->edges[i];
        int a = e->y0 <= 0 ? 0 : (int)(e->y0 * (float)per + 0.5f), b = (int)(e->y1 * (float)per + 0.5f);
        if (b <= a || a >= lines)
            continue;
        e->next = g->first[a];
        g->first[a] = i;
        top = a < top ? a : top;
        bottom = b > bottom ? b : bottom;
    }
    bottom = bottom > lines ? lines : bottom;
    int live = 0;
    struct cross { float x; int8_t way; } *cross = kmalloc((size_t)n * sizeof *cross);
    if (!cross)
        return;
    for (int y = top / per; y * per < bottom; y++) {
        int lo = g->w, hi = -1;
        memset(g->cover, 0, (size_t)(g->w + 1) * 2);
        for (int s = y * per; s < (y + 1) * per; s++) {
            for (int i = g->first[s]; i >= 0; i = g->edges[i].next)
                g->live[live++] = i;
            float at = ((float)s + 0.5f) / (float)per;
            int k = 0, m = 0;
            for (int i = 0; i < live; i++) {
                const struct edge *e = &g->edges[g->live[i]];
                if (e->y1 <= at)
                    continue;
                g->live[m++] = g->live[i];
                if (e->y0 > at)
                    continue;
                struct cross c = { e->x0 + (e->x1 - e->x0) * (at - e->y0) / (e->y1 - e->y0), e->way };
                int j = k++;
                for (; j > 0 && cross[j - 1].x > c.x; j--)
                    cross[j] = cross[j - 1];
                cross[j] = c;
            }
            live = m;
            g->patience -= k + 4;
            int wind = 0;
            for (int i = 0; i + 1 < k; i++) {
                wind += evenodd ? 1 : cross[i].way;
                if (evenodd ? !(wind & 1) : !wind)
                    continue;
                float xa = cross[i].x, xb = cross[i + 1].x;
                xa = xa < 0 ? 0 : xa;
                xb = xb > (float)g->w ? (float)g->w : xb;
                if (xb <= xa)
                    continue;
                int a = (int)(xa * 256), b = (int)(xb * 256), pa = a >> 8, pb = b >> 8;
                lo = pa < lo ? pa : lo;
                hi = pb > hi ? pb : hi;
                if (pa == pb) {
                    g->cover[pa] = (uint16_t)(g->cover[pa] + b - a);
                    continue;
                }
                g->cover[pa] = (uint16_t)(g->cover[pa] + 256 - (a & 255));
                for (int x = pa + 1; x < pb; x++)
                    g->cover[x] = (uint16_t)(g->cover[x] + 256);
                g->cover[pb] = (uint16_t)(g->cover[pb] + (b & 255));
            }
        }
        hi = hi >= g->w ? g->w - 1 : hi;
        for (int x = lo; x <= hi; x++) {
            double c = (double)g->cover[x] / (256 * per);
            if (c <= 0)
                continue;
            size_t i = (size_t)y * (size_t)g->w + (size_t)x;
            if (clip)
                c *= clip[i] / 255.0;
            if (g->mask) {
                int v = (int)(c * 255 + 0.5);
                g->mask[i] = v > g->mask[i] ? (uint8_t)v : g->mask[i];
                continue;
            }
            double on = ink->on;
            uint32_t rgb = ink->grad ? ink_at(ink, x + 0.5, y + 0.5, &on) : ink->rgb, a = (uint32_t)(c * on * 255 + 0.5);
            if (a)
                g->px[i] = over(rgb, a, g->px[i]);
        }
    }
    kfree(cross);
}

/* ---- strokes ---- */
static void disc(struct svg *g, pt c, double r)
{
    pt p[32];
    int n = r < 2 ? 12 : r < 10 ? 20 : 32;
    for (int i = 0; i < n; i++)
        p[i] = (pt){ c.x + r * cosine(2 * PI * i / n), c.y + r * sine(2 * PI * i / n) };
    polygon(g, p, n);
}
static void bar(struct svg *g, pt a, pt b, double r, double before, double after)
{
    double dx = b.x - a.x, dy = b.y - a.y, l = root(dx * dx + dy * dy);
    if (l < 1e-6)
        return;
    dx /= l, dy /= l;
    a = (pt){ a.x - dx * before, a.y - dy * before }, b = (pt){ b.x + dx * after, b.y + dy * after };
    pt p[4] = { { a.x - dy * r, a.y + dx * r }, { b.x - dy * r, b.y + dx * r }, { b.x + dy * r, b.y - dx * r }, { a.x + dy * r, a.y - dx * r } };
    polygon(g, p, 4);
}
static void corner(struct svg *g, pt a, pt b, pt c, double r, const struct look *k)
{
    double ux = b.x - a.x, uy = b.y - a.y, vx = c.x - b.x, vy = c.y - b.y, lu = root(ux * ux + uy * uy), lv = root(vx * vx + vy * vy);
    if (lu < 1e-6 || lv < 1e-6 || r < 0.2)
        return;
    ux /= lu, uy /= lu, vx /= lv, vy /= lv;
    double turn = ux * vy - uy * vx, along = ux * vx + uy * vy;
    if (along > 0.9999)
        return;
    if (k->join == 1) {
        disc(g, b, r);
        return;
    }
    double s = turn > 0 ? -1 : 1;               /* the outside of the bend */
    pt p[4] = { b, { b.x - uy * r * s, b.y + ux * r * s }, { 0, 0 }, { b.x - vy * r * s, b.y + vx * r * s } };
    double half = (1 + along) / 2;              /* (the cosine of half the bend, squared) */
    if (!k->join && half > 1e-6 && 1 / half <= k->miter * k->miter) {
        double mx = p[1].x + p[3].x - 2 * b.x, my = p[1].y + p[3].y - 2 * b.y, q = 1 / (2 * half);
        p[2] = (pt){ b.x + mx * q, b.y + my * q };
        polygon(g, p, 4);
    } else {
        p[2] = p[3];
        polygon(g, p, 3);
    }
}

static void stroke_line(struct svg *g, const pt *p, int n, bool closed, double r, const struct look *k)
{
    while (closed && n > 1 && size_of(p[0].x - p[n - 1].x) + size_of(p[0].y - p[n - 1].y) < 1e-6)
        n--;
    if (n < 1)
        return;
    double tip = k->cap == 2 && !closed ? r : 0, l = 0;
    for (int i = 0; i + 1 < n; i++)
        l += size_of(p[i + 1].x - p[i].x) + size_of(p[i + 1].y - p[i].y);
    if (l < 1e-6) {                             /* a dot */
        if (k->cap == 1)
            disc(g, p[0], r);
        else if (k->cap == 2)
            bar(g, (pt){ p[0].x - r, p[0].y }, (pt){ p[0].x + r, p[0].y }, r, 0, 0);
        return;
    }
    int segs = closed ? n : n - 1;
    for (int i = 0; i < segs; i++)
        bar(g, p[i], p[(i + 1) % n], r, i ? 0 : tip, i < segs - 1 ? 0 : tip);
    for (int i = closed ? 0 : 1; i < (closed ? n : n - 1); i++)
        corner(g, p[(i + n - 1) % n], p[i], p[(i + 1) % n], r, k);
    if (k->cap == 1 && !closed)
        disc(g, p[0], r), disc(g, p[n - 1], r);
}

static void stroke(struct svg *g, const struct look *k)
{
    double scale = root(size_of(k->m.a * k->m.d - k->m.b * k->m.c)), r = k->width * scale / 2, dash[16], all = 0;
    int nd = 0;
    struct str s = k->dash;
    while (nd < 16 && number(&s, &dash[nd])) {
        while (s.n && (letter(*s.s) || *s.s == '%'))
            s.s++, s.n--;
        dash[nd] = (dash[nd] < 0 ? 0 : dash[nd]) * scale;
        all += dash[nd++];
    }
    if (nd & 1)
        all *= 2;
    for (int i = 0; i < g->nsubs; i++) {
        const pt *p = g->pts + g->subs[i].from;
        int n = g->subs[i].to - g->subs[i].from;
        if (!nd || all < 0.5) {
            stroke_line(g, p, n, g->subs[i].closed, r, k);
            continue;
        }
        double at = k->dash_from * scale;
        at -= all * (double)(int64_t)(at / all);
        at += at < 0 ? all : 0;
        int d = 0;
        while (at >= dash[d % nd] && d < 64)
            at -= dash[d++ % nd];
        double left = dash[d % nd] - at;
        pt run[2];
        for (int j = 0; j < (g->subs[i].closed ? n : n - 1) && g->patience > 0; j++) {
            pt a = p[j], b = p[(j + 1) % n];
            double l = root((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y)), done = 0;
            while (done < l && g->patience-- > 0) {
                double go_on = left < l - done ? left : l - done;
                run[0] = (pt){ a.x + (b.x - a.x) * done / l, a.y + (b.y - a.y) * done / l };
                done += go_on;
                run[1] = (pt){ a.x + (b.x - a.x) * done / l, a.y + (b.y - a.y) * done / l };
                if (!(d & 1))
                    stroke_line(g, run, 2, false, r, k);
                left -= go_on;
                if (left <= 1e-9)
                    left = dash[++d % nd];
            }
        }
    }
}

/* ---- gradients ---- */
static uint32_t link_of(const struct svg *g, struct str at)
{
    struct str v;
    return attr(at, "href", &v) || attr(at, "xlink:href", &v) ? (v.n && *v.s == '#' ? url_of(g, v) : 0) : 0;
}

static void look_of(const struct svg *g, struct look *k, const struct tag *t, uint32_t *clip);

static bool gradient(struct svg *g, uint32_t at, const struct look *k, const double box[4], struct ink *q)
{
    struct tag t, c;
    struct str v;
    static const char *const names[] = { "x1", "y1", "x2", "y2", "cx", "cy", "r", "gradientUnits", "gradientTransform", "spreadMethod" };
    struct str got[10] = { { 0 } };
    q->n = 0;
    q->grad = true;
    for (int hops = 0; at && hops < 8; hops++) {        /* what it doesn't say, the one it is made after may */
        if (!next_tag(g->d, g->len, at - 1, &t))
            return false;
        if (!hops) {
            q->round = is(t.name, "radialGradient");
            if (!q->round && !is(t.name, "linearGradient"))
                return false;
        }
        for (int i = 0; i < 10; i++)
            if (!got[i].s && attr(t.at, names[i], &v))
                got[i] = v;
        uint32_t p = t.next;
        bool mine = !q->n && !t.alone;
        while (mine && next_tag(g->d, g->len, p, &c) && !(c.end && is(c.name, t.name.s[0] == 'r' ? "radialGradient" : "linearGradient"))) {
            p = c.next;
            if (c.end || !is(c.name, "stop") || q->n == 24)
                continue;
            struct look own = *k;
            uint32_t none = 0;
            struct stop s = { 0, 0, 1 };
            if (attr(c.at, "offset", &v))
                s.at = part(v, 0);
            if (q->n && s.at < q->st[q->n - 1].at)
                s.at = q->st[q->n - 1].at;
            look_of(g, &own, &c, &none);
            double o = 1;
            struct str style, sets[2] = { { 0 }, { 0 } };
            attr(c.at, "stop-color", &sets[0]);
            attr(c.at, "stop-opacity", &sets[1]);
            struct str all[MAX_RULES > 8 ? 9 : 1];
            int na = 0;
            if (attr(c.at, "class", &v))
                for (int i = 0; i < g->nrules && na < 8; i++)
                    if (g->rules[i].kind == '.' && g->rules[i].name == hash(v))
                        all[na++] = g->rules[i].what;
            if (attr(c.at, "style", &style))
                all[na++] = style;
            for (int i = 0; i < na; i++)
                for (int j = 0; j < 2; j++) {
                    const char *w = j ? "stop-opacity" : "stop-color";
                    int wn = (int)strlen(w);
                    for (int x = 0; x + wn < all[i].n; x++)
                        if (!memcmp(all[i].s + x, w, (size_t)wn)) {
                            struct str u = { all[i].s + x + wn, all[i].n - x - wn };
                            while (u.n && (space(*u.s) || *u.s == ':'))
                                u.s++, u.n--;
                            int e = 0;
                            while (e < u.n && u.s[e] != ';')
                                e++;
                            u.n = e;
                            sets[j] = trim(u);
                            break;
                        }
                }
            if (sets[0].n && is(sets[0], "currentColor"))
                s.rgb = own.colour;
            else if (sets[0].n)
                colour(sets[0], &s.rgb, &o);
            s.on = (sets[1].n ? part(sets[1], 1) : 1) * o;
            q->st[q->n++] = s;
        }
        at = link_of(g, t.at);
    }
    if (!q->n)
        return false;
    bool user = got[7].s && is(got[7], "userSpaceOnUse");
    double w = user ? g->w : 1, h = user ? g->h : 1, x[7];
    static const double usual[7] = { 0, 0, 1, 0, 0.5, 0.5, 0.5 };
    for (int i = 0; i < 7; i++)
        x[i] = got[i].s ? length(got[i], i & 1 ? h : w, 0) : usual[i] * (i & 1 ? h : w);
    mat m = k->m;
    if (!user)
        m = times(m, (mat){ box[2] - box[0], 0, 0, box[3] - box[1], box[0], box[1] });
    if (got[8].s)
        m = times(m, transform(got[8]));
    if (q->round) {
        if (x[6] <= 0)
            return false;
        m = times(m, (mat){ x[6], 0, 0, x[6], x[4], x[5] });
    } else {
        double dx = x[2] - x[0], dy = x[3] - x[1];
        if (dx * dx + dy * dy < 1e-18) {        /* all of it is the last colour */
            q->st[0] = q->st[q->n - 1];
            q->n = 1;
            dx = 1;
        }
        m = times(m, (mat){ dx, dy, -dy, dx, x[0], x[1] });
    }
    double det = m.a * m.d - m.b * m.c;
    if (size_of(det) < 1e-12)
        return false;
    q->back = (mat){ m.d / det, -m.b / det, -m.c / det, m.a / det, (m.c * m.f - m.d * m.e) / det, (m.b * m.e - m.a * m.f) / det };
    q->spread = !got[9].s ? 0 : is(got[9], "repeat") ? 1 : is(got[9], "reflect") ? 2 : 0;
    return true;
}

/* Draws the shape that has been put down, and forgets it. */
static void draw(struct svg *g, const struct look *k)
{
    if (g->npts && !g->failed && !k->hidden && k->on > 0 && g->patience > 0) {
        double box[4] = { 1e9, 1e9, -1e9, -1e9 }, det = k->m.a * k->m.d - k->m.b * k->m.c;
        if (k->fill.kind == P_URL || k->stroke.kind == P_URL)   /* how big it is, before it was turned and scaled */
            for (int i = 0; i < g->npts && size_of(det) > 1e-12; i++) {
                double x = g->pts[i].x - k->m.e, y = g->pts[i].y - k->m.f, u = (k->m.d * x - k->m.c * y) / det, v = (k->m.a * y - k->m.b * x) / det;
                box[0] = u < box[0] ? u : box[0], box[2] = u > box[2] ? u : box[2];
                box[1] = v < box[1] ? v : box[1], box[3] = v > box[3] ? v : box[3];
            }
        for (int pass = 0; pass < (g->mask ? 1 : 2); pass++) {
            const struct paint *p = pass ? &k->stroke : &k->fill;
            if (!g->mask && (p->kind == P_NONE || (pass && k->width <= 0)))
                continue;
            static struct ink ink;
            ink.grad = false;
            ink.rgb = p->rgb;
            ink.on = g->mask ? 1 : k->on * (pass ? k->stroke_on : k->fill_on);
            if (p->kind == P_URL && !g->mask && !gradient(g, p->at, k, box, &ink))
                continue;
            if (pass)
                stroke(g, k);
            else
                for (int i = 0; i < g->nsubs; i++)
                    for (int j = g->subs[i].from; j < g->subs[i].to; j++)
                        edge(g, g->pts[j], g->pts[j + 1 < g->subs[i].to ? j + 1 : g->subs[i].from]);
            fill(g, !pass && (g->mask ? k->clip_evenodd : k->evenodd), &ink, k->clip);
        }
    }
    g->npts = g->nsubs = 0;
}

/* ---- the kinds of shape ---- */
static void arc(struct svg *g, const mat *m, pt a, double rx, double ry, double turn, bool large, bool sweep, pt b)
{
    rx = size_of(rx), ry = size_of(ry);
    if (rx < 1e-9 || ry < 1e-9 || (a.x == b.x && a.y == b.y)) {
        point(g, go(m, b.x, b.y));
        return;
    }
    /* on a circle of radius 1 round the middle of the two */
    double c = cosine(turn * PI / 180), s = sine(turn * PI / 180), dx = (a.x - b.x) / 2, dy = (a.y - b.y) / 2;
    double u = (c * dx + s * dy) / rx, v = (c * dy - s * dx) / ry, l = u * u + v * v, k = 0;
    if (l > 1)
        rx *= root(l), ry *= root(l), u /= root(l), v /= root(l);
    else
        k = root((1 - l) / l) * (large != sweep ? 1 : -1);
    double cu = k * v, cv = -k * u, from = angle(v - cv, u - cu), by = angle(-v - cv, -u - cu) - from;
    by += sweep && by < 0 ? 2 * PI : !sweep && by > 0 ? -2 * PI : 0;
    double size = (rx + ry) * (root(m->a * m->a + m->b * m->b) + root(m->c * m->c + m->d * m->d)) / 2;
    int n = (int)(size_of(by) * root(bound(size))) + 2;
    n = n > 200 ? 200 : n;
    for (int i = 1; i <= n; i++) {
        double t = from + by * i / n, x = (cosine(t) + cu) * rx, y = (sine(t) + cv) * ry;
        point(g, i == n ? go(m, b.x, b.y) : go(m, (a.x + b.x) / 2 + c * x - s * y, (a.y + b.y) / 2 + s * x + c * y));
    }
}

static bool flag(struct str *s, bool *f)        /* an arc's: one digit, maybe with nothing after it */
{
    while (s->n && (space(*s->s) || *s->s == ','))
        s->s++, s->n--;
    if (!s->n || (*s->s != '0' && *s->s != '1'))
        return false;
    *f = *s->s == '1';
    s->s++, s->n--;
    return true;
}

static void path(struct svg *g, const mat *m, struct str s)
{
    pt p = { 0, 0 }, start = p, ctl = p;
    char c = 0, before = 0;
    bool open = false;
    while (!g->failed) {
        while (s.n && (space(*s.s) || *s.s == ','))
            s.s++, s.n--;
        if (!s.n)
            break;
        if (letter(*s.s))
            c = *s.s++, s.n--;
        else if (!c || c == 'z' || c == 'Z')
            break;
        bool rel = c >= 'a';
        char k = rel ? (char)(c - 32) : c;
        double v[7], ox = rel ? p.x : 0, oy = rel ? p.y : 0;
        if (k == 'Z') {
            if (open)
                sub_end(g, true);
            open = false;
            p = start;
            before = k;
            continue;
        }
        int want = k == 'H' || k == 'V' ? 1 : k == 'M' || k == 'L' || k == 'T' ? 2 : k == 'S' || k == 'Q' ? 4 : k == 'C' ? 6 : k == 'A' ? 5 : 0;
        bool large = false, sweep = false, good = want > 0;
        for (int i = 0; i < want && good; i++) {
            if (k == 'A' && i == 3)
                good = flag(&s, &large) && flag(&s, &sweep);
            good = good && number(&s, &v[i]);
        }
        if (!good)
            break;
        if (k == 'M') {
            if (open)
                sub_end(g, false);
            p = start = (pt){ ox + v[0], oy + v[1] };
            sub_begin(g);
            point(g, go(m, p.x, p.y));
            open = true;
            c = rel ? 'l' : 'L';                /* (more pairs are lines) */
            before = 'M';
            ctl = p;
            continue;
        }
        if (!open) {
            sub_begin(g);
            point(g, go(m, p.x, p.y));
            start = p;
            open = true;
        }
        pt a = p, q1, q2;
        switch (k) {
        case 'L': p = (pt){ ox + v[0], oy + v[1] }; point(g, go(m, p.x, p.y)); break;
        case 'H': p.x = ox + v[0]; point(g, go(m, p.x, p.y)); break;
        case 'V': p.y = oy + v[0]; point(g, go(m, p.x, p.y)); break;
        case 'C': case 'S':
            if (k == 'C')
                q1 = (pt){ ox + v[0], oy + v[1] }, q2 = (pt){ ox + v[2], oy + v[3] }, p = (pt){ ox + v[4], oy + v[5] };
            else
                q1 = before == 'C' || before == 'S' ? (pt){ 2 * a.x - ctl.x, 2 * a.y - ctl.y } : a, q2 = (pt){ ox + v[0], oy + v[1] }, p = (pt){ ox + v[2], oy + v[3] };
            ctl = q2;
            curve(g, go(m, a.x, a.y), go(m, q1.x, q1.y), go(m, q2.x, q2.y), go(m, p.x, p.y));
            break;
        case 'Q': case 'T':
            if (k == 'Q')
                q1 = (pt){ ox + v[0], oy + v[1] }, p = (pt){ ox + v[2], oy + v[3] };
            else
                q1 = before == 'Q' || before == 'T' ? (pt){ 2 * a.x - ctl.x, 2 * a.y - ctl.y } : a, p = (pt){ ox + v[0], oy + v[1] };
            ctl = q1;
            curve(g, go(m, a.x, a.y), go(m, (a.x + 2 * q1.x) / 3, (a.y + 2 * q1.y) / 3), go(m, (p.x + 2 * q1.x) / 3, (p.y + 2 * q1.y) / 3), go(m, p.x, p.y));
            break;
        case 'A':
            p = (pt){ ox + v[3], oy + v[4] };
            arc(g, m, a, v[0], v[1], v[2], large, sweep, p);
            break;
        }
        before = k;
    }
    if (open)
        sub_end(g, false);
}

static double num(struct str at, const char *name, double whole, double none)
{
    struct str v;
    return attr(at, name, &v) ? length(v, whole, none) : none;
}

static bool shape(struct svg *g, const struct look *k, const struct tag *t, double vw, double vh)
{
    struct str at = t->at, v;
    const mat *m = &k->m;
    if (is(t->name, "path")) {
        if (attr(at, "d", &v))
            path(g, m, v);
    } else if (is(t->name, "rect")) {
        double x = num(at, "x", vw, 0), y = num(at, "y", vh, 0), w = num(at, "width", vw, 0), h = num(at, "height", vh, 0);
        double rx = num(at, "rx", vw, -1), ry = num(at, "ry", vh, -1);
        rx = rx < 0 ? (ry < 0 ? 0 : ry) : rx, ry = ry < 0 ? rx : ry;
        if (w <= 0 || h <= 0)
            return true;
        rx = rx > w / 2 ? w / 2 : rx, ry = ry > h / 2 ? h / 2 : ry;
        sub_begin(g);
        point(g, go(m, x + rx, y));
        for (int i = 0; i < 4; i++) {           /* a side, then its corner */
            pt a = { i == 0 ? x + w - rx : i == 1 ? x + w : i == 2 ? x + rx : x, i == 0 ? y : i == 1 ? y + h - ry : i == 2 ? y + h : y + ry };
            pt b = { i == 0 ? x + w : i == 1 ? x + w - rx : i == 2 ? x : x + rx, i == 0 ? y + ry : i == 1 ? y + h : i == 2 ? y + h - ry : y };
            point(g, go(m, a.x, a.y));
            if (rx > 0 && ry > 0)
                arc(g, m, a, rx, ry, 0, false, true, b);
        }
        sub_end(g, true);
    } else if (is(t->name, "circle") || is(t->name, "ellipse")) {
        bool c = t->name.n == 6;
        double x = num(at, "cx", vw, 0), y = num(at, "cy", vh, 0), rx = num(at, c ? "r" : "rx", vw, 0), ry = c ? rx : num(at, "ry", vh, 0);
        if (rx <= 0 || ry <= 0)
            return true;
        sub_begin(g);
        pt a = { x + rx, y }, b = { x - rx, y };
        point(g, go(m, a.x, a.y));
        arc(g, m, a, rx, ry, 0, false, true, b);
        arc(g, m, b, rx, ry, 0, false, true, a);
        sub_end(g, true);
    } else if (is(t->name, "line")) {
        sub_begin(g);
        point(g, go(m, num(at, "x1", vw, 0), num(at, "y1", vh, 0)));
        point(g, go(m, num(at, "x2", vw, 0), num(at, "y2", vh, 0)));
        sub_end(g, false);
    } else if (is(t->name, "polyline") || is(t->name, "polygon")) {
        double x, y;
        if (attr(at, "points", &v)) {
            sub_begin(g);
            while (number(&v, &x) && number(&v, &y))
                point(g, go(m, x, y));
            sub_end(g, t->name.n == 7);
        }
    } else {
        return false;
    }
    return true;
}

/* ---- the walk ---- */
/* What a tag says of how it looks: its attributes, the sheet's rules, then style="". */
static void look_of(const struct svg *g, struct look *k, const struct tag *t, uint32_t *clip)
{
    struct str a = t->at, n, v, style = { 0 }, cls = { 0 }, id = { 0 };
    if (attr(t->at, "color", &v))               /* (the others may ask for it) */
        property(g, k, (struct str){ "color", 5 }, v, clip);
    while (next_attr(&a, &n, &v)) {
        if (is(n, "style"))
            style = v;
        else if (is(n, "class"))
            cls = v;
        else if (is(n, "id"))
            id = v;
        else if (is(n, "transform"))
            k->m = times(k->m, transform(v));
        else
            property(g, k, n, v, clip);
    }
    for (int kind = 0; kind < 3 && g->nrules; kind++)
        for (int i = 0; i < g->nrules; i++) {
            const struct rule *r = &g->rules[i];
            bool fits = false;
            if (r->kind != (kind == 0 ? 0 : kind == 1 ? '.' : '#'))
                continue;
            if (kind != 1) {
                fits = r->name == hash(kind ? id : t->name);
            } else {
                for (int j = 0, b = 0; j <= cls.n && !fits; j++)
                    if (j == cls.n || space(cls.s[j])) {
                        fits = j > b && hash((struct str){ cls.s + b, j - b }) == r->name;
                        b = j + 1;
                    }
            }
            if (fits)
                declarations(g, k, r->what, clip);
        }
    declarations(g, k, style, clip);
}

/* A viewBox in a place of its own: what it does to coordinates. */
static mat view(struct str at, double w, double h, double *vw, double *vh)
{
    struct str v;
    double b[4];
    *vw = w, *vh = h;
    if (!attr(at, "viewBox", &v) || !number(&v, &b[0]) || !number(&v, &b[1]) || !number(&v, &b[2]) || !number(&v, &b[3]) || b[2] <= 0 || b[3] <= 0)
        return same;
    *vw = b[2], *vh = b[3];
    double sx = w / b[2], sy = h / b[3], x = 0, y = 0;
    bool has = attr(at, "preserveAspectRatio", &v);
    if (!has || !is(v, "none")) {
        bool slice = false;
        for (int i = 0; has && i + 5 <= v.n; i++)
            slice |= !memcmp(v.s + i, "slice", 5);
        sx = sy = (sx < sy) != slice ? sx : sy;
        bool lo = has && v.n > 7 && !memcmp(v.s, "xMin", 4), hi = has && v.n > 7 && !memcmp(v.s, "xMax", 4);
        x = (w - b[2] * sx) * (lo ? 0 : hi ? 1 : 0.5);
        lo = has && v.n > 7 && !memcmp(v.s + 4, "YMin", 4), hi = has && v.n > 7 && !memcmp(v.s + 4, "YMax", 4);
        y = (h - b[3] * sy) * (lo ? 0 : hi ? 1 : 0.5);
    }
    return (mat){ sx, 0, 0, sy, x - b[0] * sx, y - b[1] * sy };
}

static uint32_t skip(const struct svg *g, const struct tag *t)  /* past the end of the element */
{
    uint32_t p = t->next;
    struct tag u;
    for (int deep = t->alone ? 0 : 1; deep > 0 && next_tag(g->d, g->len, p, &u); p = u.next)
        deep += u.end ? -1 : !u.alone;
    return p;
}

static uint32_t walk(struct svg *g, const struct tag *t, const struct look *from, double vw, double vh, int deep, bool used);

static uint8_t *make_clip(struct svg *g, uint32_t at, const struct look *k, int deep)
{
    struct tag t, u;
    struct str v;
    if (!next_tag(g->d, g->len, at - 1, &t) || !is(t.name, "clipPath") || t.alone || g->mask)
        return NULL;
    if (attr(t.at, "clipPathUnits", &v) && is(v, "objectBoundingBox"))
        return NULL;
    uint8_t *m = kzalloc((size_t)g->w * (size_t)g->h);
    if (!m)
        return NULL;
    struct look l = *k;
    l.hidden = false;
    l.on = 1;
    l.clip_evenodd = false;
    if (attr(t.at, "transform", &v))
        l.m = times(l.m, transform(v));
    g->mask = m;
    for (uint32_t p = t.next; next_tag(g->d, g->len, p, &u) && !u.end;)
        p = walk(g, &u, &l, g->w, g->h, deep + 1, false);
    g->mask = NULL;
    return m;
}

/* One element, t: draws it and what is in it; where what follows begins. */
static uint32_t walk(struct svg *g, const struct tag *t, const struct look *from, double vw, double vh, int deep, bool used)
{
    static const char *const unseen[] = { "defs", "symbol", "clipPath", "mask", "linearGradient", "radialGradient", "pattern", "marker", "filter",
                                          "style", "title", "desc", "metadata", "script", "text", "foreignObject", "image" };
    struct tag u;
    for (unsigned i = 0; i < sizeof unseen / sizeof unseen[0]; i++)
        if (is(t->name, unseen[i]) && !(used && i == 1))
            return skip(g, t);
    struct look k = *from;
    uint32_t clip = 0;
    if (deep > 40 || g->patience < 0)
        return skip(g, t);
    look_of(g, &k, t, &clip);
    if (k.on <= 0)
        return skip(g, t);
    uint8_t *mine = clip ? make_clip(g, clip, &k, deep) : NULL;
    if (mine) {
        for (size_t i = 0; k.clip && i < (size_t)g->w * (size_t)g->h; i++)
            mine[i] = (uint8_t)(mine[i] * k.clip[i] / 255);
        k.clip = mine;
    }
    uint32_t p = t->next;
    g->patience -= 50;
    if (shape(g, &k, t, vw, vh)) {
        draw(g, &k);
        p = skip(g, t);
    } else if (is(t->name, "use")) {
        uint32_t at = link_of(g, t->at);
        k.m = times(k.m, (mat){ 1, 0, 0, 1, num(t->at, "x", vw, 0), num(t->at, "y", vh, 0) });
        if (at && deep < 12 && g->uses++ < 5000 && next_tag(g->d, g->len, at - 1, &u) && !u.end) {
            struct look l = k;
            double w = num(t->at, "width", vw, num(u.at, "width", vw, vw)), h = num(t->at, "height", vh, num(u.at, "height", vh, vh));
            if (is(u.name, "symbol"))
                l.m = times(l.m, view(u.at, w, h, &vw, &vh));
            walk(g, &u, &l, vw, vh, deep + 1, true);
        }
        p = skip(g, t);
    } else {
        if (is(t->name, "svg") && deep) {
            double w = num(t->at, "width", vw, vw), h = num(t->at, "height", vh, vh);
            k.m = times(k.m, (mat){ 1, 0, 0, 1, num(t->at, "x", vw, 0), num(t->at, "y", vh, 0) });
            k.m = times(k.m, view(t->at, w, h, &vw, &vh));
        }
        if (!t->alone)
            for (;;) {
                if (!next_tag(g->d, g->len, p, &u)) {
                    p = g->len;
                    break;
                }
                if (u.end) {
                    p = u.next;
                    break;
                }
                p = walk(g, &u, &k, vw, vh, deep + 1, false);
            }
    }
    kfree(mine);
    return p;
}

/* ---- the file ---- */
static bool find_root(const uint8_t *d, uint32_t len, struct tag *t)
{
    uint32_t p = 0;
    while (p < len && (space((char)d[p]) || d[p] >= 0x80))
        p++;
    return p < len && d[p] == '<' && next_tag((const char *)d, len, p, t) && !t->end && is(t->name, "svg");
}
bool svg_is_svg(const uint8_t *d, uint32_t len)
{
    struct tag t;
    return find_root(d, len, &t);
}

void svg_size(const uint8_t *d, uint32_t len, int *w, int *h)
{
    struct tag t;
    struct str v;
    double vw = 0, vh = 0, x, y, b[4];
    *w = 300, *h = 150;
    if (!find_root(d, len, &t))
        return;
    if (attr(t.at, "viewBox", &v) && number(&v, &b[0]) && number(&v, &b[1]) && number(&v, &b[2]) && number(&v, &b[3]) && b[2] > 0 && b[3] > 0)
        vw = b[2], vh = b[3];
    bool hw = attr(t.at, "width", &v) && v.n && v.s[v.n - 1] != '%' && digit(v.s[0]);
    x = hw ? length(v, 100, 0) : 0;
    bool hh = attr(t.at, "height", &v) && v.n && v.s[v.n - 1] != '%' && digit(v.s[0]);
    y = hh ? length(v, 100, 0) : 0;
    if (x <= 0 && y <= 0)
        x = vw > 0 ? vw : 300, y = vw > 0 ? vh : 150;
    else if (x <= 0)
        x = vw > 0 ? y * vw / vh : 300;
    else if (y <= 0)
        y = vw > 0 ? x * vh / vw : 150;
    double most = x > y ? x : y, k = most > 4000 ? 4000 / most : 1;
    *w = (int)(x * k + 0.5), *h = (int)(y * k + 0.5);
    *w = *w < 1 ? 1 : *w, *h = *h < 1 ? 1 : *h;
}

/* The rules of its <style>s, and every id. */
static void read_rules(struct svg *g)
{
    struct tag t;
    struct str v;
    for (uint32_t p = 0; next_tag(g->d, g->len, p, &t); p = t.next) {
        if (t.end)
            continue;
        if (attr(t.at, "id", &v) && g->nids < MAX_IDS)
            g->ids[g->nids++] = (struct id){ hash(v), (uint32_t)(t.name.s - g->d) - 1 };
        if (!is(t.name, "style") || t.alone)
            continue;
        uint32_t i = t.next, e = i;
        while (e + 8 <= g->len && memcmp(g->d + e, "</style", 7))
            e++;
        while (i < e) {
            uint32_t a = i;
            while (i < e && g->d[i] != '{')
                i++;
            uint32_t o = i;
            while (i < e && g->d[i] != '}')
                i++;
            if (i >= e)
                break;
            struct str what = { g->d + o + 1, (int)(i - o - 1) };
            for (uint32_t b = o; b > a;) {      /* each selector, if it is a plain one: its last word */
                uint32_t c = b;
                while (c > a && g->d[c - 1] != ',')
                    c--;
                struct str s = trim((struct str){ g->d + c, (int)(b - c) });
                for (int j = s.n - 1; j >= 0; j--)
                    if (space(s.s[j]) || s.s[j] == '>') {
                        s.s += j + 1, s.n -= j + 1;
                        break;
                    }
                if (s.n && g->nrules < MAX_RULES) {
                    char kind = *s.s == '.' || *s.s == '#' ? *s.s : 0;
                    if (kind)
                        s.s++, s.n--;
                    g->rules[g->nrules++] = (struct rule){ kind, hash(s), what };
                }
                b = c > a ? c - 1 : a;
            }
            i++;
        }
        t.next = e;
    }
}

bool svg_draw(const uint8_t *d, uint32_t len, int w, int h, uint32_t *px)
{
    struct tag t;
    struct look k = { .m = same, .fill = { P_COLOUR, 0, 0 }, .fill_on = 1, .stroke_on = 1, .on = 1, .width = 1, .miter = 4 };
    struct svg *g = kzalloc(sizeof *g);
    size_t all = (size_t)w * (size_t)h;
    memset(px, 0, all * 4);
    bool ok = false;
    if (!g)
        return false;
    g->d = (const char *)d, g->len = len, g->w = w, g->h = h, g->px = px;
    g->rules = kmalloc(MAX_RULES * sizeof *g->rules);
    g->ids = kmalloc(MAX_IDS * sizeof *g->ids);
    g->subs = kmalloc(MAX_SUBS * sizeof *g->subs);
    g->first = kmalloc((size_t)h * 8 * sizeof *g->first);
    g->cover = kmalloc((size_t)(w + 1) * 2);
    g->live = kmalloc((size_t)MAX_PTS * 4 * sizeof *g->live);
    g->patience = 60000000;
    if (g->rules && g->ids && g->subs && g->first && g->cover && g->live) {
        ok = true;
        if (find_root(d, len, &t)) {
            double vw, vh;
            read_rules(g);
            struct str v;
            k.m = view(t.at, w, h, &vw, &vh);
            if (!attr(t.at, "viewBox", &v)) {   /* then the size it says it is, is its frame */
                int iw, ih;
                svg_size(d, len, &iw, &ih);
                vw = iw, vh = ih;
                k.m = (mat){ w / vw, 0, 0, h / vh, 0, 0 };
            }
            walk(g, &t, &k, vw, vh, 0, false);
        }
    }
    kfree(g->rules), kfree(g->ids), kfree(g->subs), kfree(g->first), kfree(g->cover), kfree(g->live), kfree(g->pts), kfree(g->edges);
    kfree(g);
    for (size_t i = 0; i < all; i++) {
        uint32_t c = px[i], a = c >> 24, out = 0;
        for (int s = 0; s < 24; s += 8)
            out |= (((c >> s & 255) * a + 255 * (255 - a) + 127) / 255) << s;
        px[i] = (255 - a) << 24 | out;
    }
    return ok;
}
