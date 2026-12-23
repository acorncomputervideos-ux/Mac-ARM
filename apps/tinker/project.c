/*
 * What a Tinker app is made of: its window, the things in it, its pictures
 * and its code; the text file it is kept in; and what the language can ask
 * of a thing. Original code; no Toolbox calls (see lang.h).
 */
enum { K_BUTTON = 1, K_WORDS, K_FIELD, K_TEXT, K_TICK, K_POPUP, K_LIST, K_SLIDER, K_BAR, K_PICTURE, K_BOX, K_OVAL, KINDS };
static const char *const kind_names[KINDS] = { "", "button", "words", "field", "textbox", "tick", "popup", "list", "slider", "bar", "picture", "box", "oval" };
enum { P_THINGS = 2400, P_PICS = 60, P_SIDE = 64, P_COLOURS = 47, P_MAXW = 1000, P_MAXH = 640 };
#define PT 1000000ll                    /* a point, in the places' millionths */

struct thing {
    uint8_t kind;                       /* 0: none */
    uint8_t size, page;                 /* page 0: on every page */
    bool bold, centred, hidden, off, serif;
    int64_t x, y;                       /* millionths */
    int32_t w, h;
    uint32_t colour, ink;
    char name[TL_NAME];
    struct tl_val text, value, lo, hi;  /* text: a popup's or list's items, a line each; a picture's name */
    struct tl_val own;                  /* what the program calls things itself: a list, or nothing */
    int of;                             /* a copy, made while running: of which */
    int top;                            /* a list's or text's first line */
    int32_t caret;
    int64_t gx, gy, gvx, gvy;           /* gliding to, and how far each step */
    int gsteps;
};
struct pic { char name[TL_NAME]; int w, h; uint8_t *px; };      /* px: 0 clear, else a colour's number */
struct project {
    char title[64];
    int w, h, pages;
    uint32_t back;
    struct thing *t;                    /* 1 on */
    int n;                              /* the highest used */
    int *order, norder;                 /* back to front */
    struct pic pic[P_PICS];
    int npic;
    char *code;
    int code_n;
};
static struct project P;

static const uint32_t p_palette[P_COLOURS + 1] = { 0,
    0x000000, 0x33333b, 0x5c5c68, 0x8c8c98, 0xb8b8c2, 0xdcdce4, 0xffffff, 0x5a1a1a, 0x9c2020, 0xd83030, 0xf07060, 0xf8b0a0,
    0x7a3c10, 0xb8601c, 0xf08020, 0xf8a850, 0xfcd8a8, 0x806010, 0xc8a010, 0xf8d020, 0xfcf080, 0xfffcd0, 0x1c4c1c, 0x2c8030,
    0x50b848, 0x90dc70, 0xccf4b0, 0x0c4848, 0x108080, 0x30bcb8, 0x90ece0, 0x102860, 0x2048b0, 0x3c80e8, 0x78b4f8, 0xc0e0fc,
    0x30145c, 0x5c2ca0, 0x8c58d8, 0xb898f0, 0xe4d4fc, 0x6c1450, 0xb82880, 0xf060a8, 0xf8b0d4, 0x4c3020, 0x8c6448 };
static const char p_code[] = ".0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKL";

static int64_t clampi(int64_t v, int64_t lo, int64_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static const struct { const char *name; uint32_t c; } p_colours[] = {
    { "red", 0xd83030 }, { "orange", 0xf08020 }, { "yellow", 0xf8d020 }, { "green", 0x2c9038 }, { "blue", 0x2048b0 }, { "purple", 0x7038b8 },
    { "pink", 0xf080b4 }, { "brown", 0x8c5c30 }, { "black", 0 }, { "white", 0xffffff }, { "grey", 0x8c8c98 }, { "gray", 0x8c8c98 }, { "cyan", 0x30bcd8 },
    { "navy", 0x102860 }, { "gold", 0xd8a818 }, { "cream", 0xfff6dc }, { "sky", 0xa8d4f8 }, { "lime", 0x90dc40 }, { "maroon", 0x7a1c28 }, { "silver", 0xc8c8d0 },
    { "teal", 0x108080 }, { "clear", 0xff000000 },
};
bool tl_colour(const char *s, int n, uint32_t *c)
{
    for (unsigned i = 0; i < sizeof p_colours / sizeof *p_colours; i++)
        if (tl_is(s, n, p_colours[i].name)) {
            *c = p_colours[i].c;
            return true;
        }
    if (n < 1 || s[0] != '#' || (n != 7 && n != 4))
        return false;
    uint32_t v = 0;
    for (int i = 1; i < n; i++) {
        int h = tl_low((uint8_t)s[i]);
        h = tl_digit(h) ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : -1;
        if (h < 0)
            return false;
        v = n == 4 ? v << 8 | (uint32_t)(h * 17) : v << 4 | (uint32_t)h;
    }
    *c = v;
    return true;
}

/* ---- things ---- */
static const char *p_str(val v) { return v.t == T_TEXT ? v.s->s : ""; }
static void p_set(val *slot, val v) { val was = *slot; *slot = v; tl_drop(&was); }
static void p_text(struct thing *t, const char *s) { p_set(&t->text, tl_str(s)); }
static void p_forget_thing(struct thing *t)
{
    tl_drop(&t->text);
    tl_drop(&t->value);
    tl_drop(&t->own);
    t->kind = 0;
}
static int p_slot(void)
{
    for (int i = 1; i < P_THINGS; i++)
        if (!P.t[i].kind) {
            if (i > P.n)
                P.n = i;
            memset(&P.t[i], 0, sizeof P.t[i]);
            P.order[P.norder++] = i;
            return i;
        }
    return 0;
}
static void p_cut_thing(int id)
{
    int k = 0;
    for (int i = 0; i < P.norder; i++)
        if (P.order[i] != id)
            P.order[k++] = P.order[i];
    P.norder = k;
    p_forget_thing(&P.t[id]);
    while (P.n && !P.t[P.n].kind)
        P.n--;
}
static bool p_name_ok(const char *s, int id)   /* can a thing be called that? */
{
    int n = (int)strlen(s);
    if (!n || n > TL_NAME - 1 || !tl_letter((uint8_t)s[0]) || tl_reserved(s, n) || tl_is_app(s, n))
        return false;
    for (int i = 0; i < n; i++)
        if (!tl_letter((uint8_t)s[i]) && !tl_digit(s[i]))
            return false;
    int other = tl_thing_named(s, n);
    return !other || other == id;
}
static int p_new_thing(int kind, int x, int y)
{
    static const struct { int w, h; const char *text; } was[KINDS] = { { 0, 0, "" }, { 100, 28, "Button" }, { 140, 24, "Words" }, { 160, 26, "" },
        { 220, 120, "" }, { 140, 22, "Tick me" }, { 150, 26, "One\nTwo\nThree" }, { 160, 120, "One\nTwo\nThree" }, { 160, 24, "" }, { 160, 16, "" },
        { 64, 64, "" }, { 80, 60, "" }, { 60, 60, "" } };
    int id = p_slot();
    if (!id)
        return 0;
    struct thing *t = &P.t[id];
    t->x = x * PT;
    t->y = y * PT;
    t->w = was[kind].w;
    t->h = was[kind].h;
    t->size = 12;
    t->colour = kind == K_BOX ? 0x3c80e8 : kind == K_OVAL ? 0xf08020 : kind == K_BAR || kind == K_SLIDER ? 0x3c80e8 : kind == K_BUTTON ? 0xe4e4ea : 0xffffff;
    t->text = tl_str(kind == K_PICTURE && P.npic ? P.pic[P.npic - 1].name : was[kind].text);
    t->value = tl_num(kind == K_POPUP ? 1 : kind == K_SLIDER || kind == K_BAR ? 50 : 0);
    if (kind == K_TICK)
        t->value = tl_bool(false);
    t->lo = tl_num(0);
    t->hi = tl_num(100);
    t->centred = kind == K_BUTTON;
    for (int k = 1;; k++) {
        ksnprintf(t->name, sizeof t->name, "%s%d", kind_names[kind], k);
        if (p_name_ok(t->name, id))
            break;
    }
    t->kind = (uint8_t)kind;
    return id;
}
static int p_copy_thing(int id)         /* like it in every way; the name is still to do */
{
    int k = p_slot();
    if (!k)
        return 0;
    struct thing *t = &P.t[k];
    *t = P.t[id];
    tl_keep(t->text);
    tl_keep(t->value);
    t->own = tl_copy(t->own, 1);
    t->gsteps = 0;
    return k;
}
int tl_thing_named(const char *s, int n)
{
    for (int i = 1; i <= P.n; i++)
        if (P.t[i].kind && !P.t[i].of && tl_is(s, n, P.t[i].name))
            return i;
    return 0;
}
bool tl_thing_there(int id) { return id > 0 && id <= P.n && P.t[id].kind; }
int tl_thing_of(int id) { return tl_thing_there(id) && P.t[id].of ? P.t[id].of : id; }
val tl_thing_all(int id)
{
    val l = tl_newlist();
    int of = tl_thing_of(id);
    for (int i = 0; i < P.norder; i++)
        if (P.order[i] == of || P.t[P.order[i]].of == of)
            tl_push(l, tl_thing(P.order[i]));
    return l;
}
static int p_lines(const char *s)
{
    int n = *s != 0;
    for (; *s; s++)
        n += *s == '\n' && s[1];
    return n;
}
static const char *p_line(const char *s, int k, int *n)        /* the k'th, 1 on; NULL: none */
{
    while (--k > 0) {
        while (*s && *s != '\n')
            s++;
        if (!*s)
            return NULL;
        s++;
    }
    for (*n = 0; s[*n] && s[*n] != '\n';)
        ++*n;
    return k < 0 || !*s ? NULL : s;
}
static void p_front(int id)
{
    int k = 0;
    for (int i = 0; i < P.norder; i++)
        if (P.order[i] != id)
            P.order[k++] = P.order[i];
    P.order[k] = id;
}

static void p_changed(int id);          /* the includer's: show it */

enum { O_NONE, O_X, O_Y, O_WIDTH, O_HEIGHT, O_RIGHT, O_BOTTOM, O_TEXT, O_VALUE, O_COLOUR, O_INK, O_SIZE, O_BOLD, O_VISIBLE, O_ENABLED, O_MIN, O_MAX,
    O_ITEMS, O_CHOSEN, O_NAME, O_KIND, O_PAGE, O_PICTURE, O_MOVING, O_CENTRED };
static const struct { const char *name; uint8_t p; const char *what; } p_props[] = {
    { "x", O_X, "how far from the left" }, { "y", O_Y, "how far from the top" }, { "width", O_WIDTH, "" }, { "height", O_HEIGHT, "" },
    { "right", O_RIGHT, "where its right side is" }, { "bottom", O_BOTTOM, "where its lower side is" }, { "text", O_TEXT, "its words" },
    { "value", O_VALUE, "a tick box: true or false; a slider or bar: a number; a pop-up or list: which" },
    { "colour", O_COLOUR, "red, \"#ff8000\", rgb(...)" }, { "color", O_COLOUR, NULL }, { "ink", O_INK, "the words' colour" }, { "size", O_SIZE, "the letters' size" },
    { "bold", O_BOLD, "true or false" }, { "centred", O_CENTRED, "true or false" }, { "visible", O_VISIBLE, "true or false" }, { "enabled", O_ENABLED, "true or false" },
    { "min", O_MIN, "a slider's or bar's least" }, { "max", O_MAX, "and most" }, { "items", O_ITEMS, "a pop-up's or list's lines, as a list" },
    { "chosen", O_CHOSEN, "the words of the line chosen in it" }, { "name", O_NAME, "" }, { "kind", O_KIND, "\"button\", \"words\"..." }, { "page", O_PAGE, "the page it is on; 0: all" },
    { "picture", O_PICTURE, "a picture's name" }, { "moving", O_MOVING, "true while it glides" },
};
static int p_prop(const char *s, int n)
{
    for (unsigned i = 0; i < sizeof p_props / sizeof *p_props; i++)
        if (tl_is(s, n, p_props[i].name))
            return p_props[i].p;
    return O_NONE;
}
static val p_colval(uint32_t c)
{
    char b[8];
    if (c == 0xff000000)
        return tl_str("clear");
    ksnprintf(b, sizeof b, "#%06x", c);
    return tl_textn(b, 7);
}
void tl_thing_get(int id, const char *prop, int n, val *out)
{
    struct thing *t = &P.t[id];
    int o = p_prop(prop, n), k;
    const char *s;
    switch (o) {
    case O_X: *out = tl_frac(t->x, 6); break;
    case O_Y: *out = tl_frac(t->y, 6); break;
    case O_WIDTH: *out = tl_num(t->w); break;
    case O_HEIGHT: *out = tl_num(t->h); break;
    case O_RIGHT: *out = tl_frac(t->x + t->w * PT, 6); break;
    case O_BOTTOM: *out = tl_frac(t->y + t->h * PT, 6); break;
    case O_TEXT:
        if (t->kind == K_POPUP || t->kind == K_LIST) {
    case O_CHOSEN:
            s = p_line(p_str(t->text), (int)tl_int(t->value), &k);
            *out = s && t->value.m > 0 ? tl_textn(s, k) : tl_textn("", 0);
            break;
        }
        /* fall through */
    case O_PICTURE: *out = tl_keep(t->text); break;
    case O_VALUE: *out = tl_keep(t->value); break;
    case O_COLOUR: *out = p_colval(t->colour); break;
    case O_INK: *out = p_colval(t->ink); break;
    case O_SIZE: *out = tl_num(t->size); break;
    case O_BOLD: *out = tl_bool(t->bold); break;
    case O_CENTRED: *out = tl_bool(t->centred); break;
    case O_VISIBLE: *out = tl_bool(!t->hidden); break;
    case O_ENABLED: *out = tl_bool(!t->off); break;
    case O_MIN: *out = t->lo; break;
    case O_MAX: *out = t->hi; break;
    case O_ITEMS:
        *out = tl_newlist();
        for (int i = 1; (s = p_line(p_str(t->text), i, &k)); i++)
            tl_push(*out, tl_textn(s, k));
        break;
    case O_NAME: *out = tl_str(t->name); break;
    case O_KIND: *out = tl_str(kind_names[t->kind]); break;
    case O_PAGE: *out = tl_num(t->page); break;
    case O_MOVING: *out = tl_bool(t->gsteps > 0); break;
    default: {
        const val *v = tl_look(t->own, prop, n);
        if (v) {
            *out = tl_keep(*v);
        } else {
            const val *w = t->of ? tl_look(P.t[t->of].own, prop, n) : NULL;
            if (w)
                *out = tl_keep(*w);
            else
                tl_wrong("%s has no %s. (To give it one: %s.%s = 0)", t->name, tl_w(prop, n), t->name, tl_w(prop, n));
        }
    }
    }
}
static uint32_t p_needcolour(val v)
{
    uint32_t c = 0;
    if (v.t != T_TEXT || !tl_colour(v.s->s, v.s->n, &c))
        tl_wrong("I don't know the colour %s. Try red, blue, \"#ff8000\" or rgb(255, 128, 0).", tl_short(v));
    return c;
}
static int64_t p_place(val v)
{
    val n = tl_needs(v);
    return clampi(tl_scaled(n, 6), -100000 * PT, 100000 * PT);
}
static val p_within(const struct thing *t, val n)    /* a slider's value, between its ends */
{
    return tl_cmp(n, t->lo) < 0 ? t->lo : tl_cmp(n, t->hi) > 0 ? t->hi : n;
}
void tl_thing_set(int id, const char *prop, int n, val v)
{
    struct thing *t = &P.t[id];
    int o = p_prop(prop, n);
    switch (o) {
    case O_X: t->x = p_place(v); t->gsteps = 0; break;
    case O_Y: t->y = p_place(v); t->gsteps = 0; break;
    case O_RIGHT: t->x = p_place(v) - t->w * PT; break;
    case O_BOTTOM: t->y = p_place(v) - t->h * PT; break;
    case O_WIDTH: t->w = (int32_t)clampi(tl_int(tl_needs(v)), 0, 4000); break;
    case O_HEIGHT: t->h = (int32_t)clampi(tl_int(tl_needs(v)), 0, 4000); break;
    case O_TEXT:
        if (t->kind == K_POPUP || t->kind == K_LIST) {
    case O_CHOSEN:;
            val s = tl_astext(v);
            int k;
            const char *l;
            t->value = tl_num(0);
            for (int i = 1; s.t && (l = p_line(p_str(t->text), i, &k)); i++)
                if (tl_same(l, k, s.s->s, s.s->n)) {
                    t->value = tl_num(i);
                    break;
                }
            tl_drop(&s);
            break;
        }
        /* fall through */
    case O_PICTURE: {
        val s = tl_astext(v);
        if (s.t && s.s->n > 60000)
            s.s->s[s.s->n = 60000] = 0;
        for (int i = 0; s.t && i < s.s->n; i++)
            if (s.s->s[i] == '\r' || !s.s->s[i]) {      /* one kind of line's end */
                val c = tl_textn(s.s->s, s.s->n);
                for (int k = 0; c.t && k < c.s->n; k++)
                    if (c.s->s[k] == '\r' || !c.s->s[k])
                        c.s->s[k] = '\n';
                tl_drop(&s);
                s = c;
                break;
            }
        p_set(&t->text, s);
        t->caret = t->text.t == T_TEXT ? t->text.s->n : 0;
        break;
    }
    case O_VALUE:
        if (t->kind == K_TICK)
            t->value = tl_bool(tl_true(v));
        else if (t->kind == K_SLIDER || t->kind == K_BAR)
            t->value = p_within(t, tl_needs(v));
        else if (t->kind == K_POPUP || t->kind == K_LIST)
            t->value = tl_num(clampi(tl_int(tl_needs(v)), 0, p_lines(p_str(t->text))));
        else
            p_set(&t->value, tl_keep(v));
        break;
    case O_COLOUR: t->colour = p_needcolour(v); break;
    case O_INK: t->ink = p_needcolour(v); break;
    case O_SIZE: t->size = (uint8_t)clampi(tl_int(tl_needs(v)), 6, 127); break;
    case O_BOLD: t->bold = tl_true(v); break;
    case O_CENTRED: t->centred = tl_true(v); break;
    case O_VISIBLE: t->hidden = !tl_true(v); break;
    case O_ENABLED: t->off = !tl_true(v); break;
    case O_MIN: t->lo = tl_needs(v); break;
    case O_MAX: t->hi = tl_needs(v); break;
    case O_ITEMS: {
        val nl = tl_textn("\n", 1), a[2] = { v, nl }, s = { .t = T_NOTHING };
        if (v.t == T_LIST)
            tl_pure(tl_word_at("join", 4), a, 2, &s);
        else
            s = tl_astext(v);
        p_set(&t->text, s);
        t->value = tl_num(clampi(tl_int(t->value), 0, p_lines(p_str(t->text))));
        t->top = 0;
        tl_drop(&nl);
        break;
    }
    case O_PAGE: t->page = (uint8_t)clampi(tl_int(tl_needs(v)), 0, 99); break;
    case O_NAME: case O_KIND: case O_MOVING:
        tl_wrong("A thing's %s can't be changed while the app runs.", tl_w(prop, n));
        break;
    default:
        if (!t->own.t)
            t->own = tl_newlist();
        tl_put(t->own, prop, n, tl_keep(v));
        return;                         /* nothing to show */
    }
    p_changed(id);
}
/* The same, without a complaint, for the designer. */
static bool p_overlap(int a, int b)
{
    const struct thing *s = &P.t[a], *t = &P.t[b];
    if (!s->kind || !t->kind || s->hidden || t->hidden || a == b)
        return false;
    int64_t sw = s->w * PT, sh = s->h * PT, tw = t->w * PT, th = t->h * PT;
    if (s->x >= t->x + tw || t->x >= s->x + sw || s->y >= t->y + th || t->y >= s->y + sh)
        return false;
    if (s->kind != K_OVAL && t->kind != K_OVAL)
        return true;
    if (s->kind == K_OVAL && t->kind == K_OVAL) {      /* near enough: as circles */
        int64_t dx = ((s->x * 2 + sw) - (t->x * 2 + tw)) / 2000, dy = ((s->y * 2 + sh) - (t->y * 2 + th)) / 2000, r = (sw + sh + tw + th) / 4000;
        return dx * dx + dy * dy < r * r * 1;
    }
    const struct thing *o = s->kind == K_OVAL ? s : t, *b_ = o == s ? t : s;       /* a circle and a box: the box's nearest point */
    int64_t cx = o->x + o->w * PT / 2, cy = o->y + o->h * PT / 2, r = (o->w + o->h) * PT / 4;
    int64_t nx = clampi(cx, b_->x, b_->x + b_->w * PT), ny = clampi(cy, b_->y, b_->y + b_->h * PT);
    int64_t dx = (cx - nx) / 1000, dy = (cy - ny) / 1000;
    return dx * dx + dy * dy < r / 1000 * (r / 1000);
}
static int p_hits(int a, int of)        /* the first of `of` and its copies that a overlaps; `of` a copy: just it */
{
    if (P.t[of].of)
        return p_overlap(a, of) ? of : 0;
    for (int i = P.norder - 1; i >= 0; i--)
        if ((P.order[i] == of || P.t[P.order[i]].of == of) && p_overlap(a, P.order[i]))
            return P.order[i];
    return 0;
}

static int p_needthing(val v)
{
    if (v.t != T_THING)
        tl_wrong("I need one of your things here, but this is %s.", tl_short(v));
    else if (!tl_thing_there((int)v.m))
        tl_wrong("This thing has been deleted.");
    return L.how ? 0 : (int)v.m;
}
/* The words about things; false: it is not one of them. */
static bool p_do(const char *name, val *a, int n, val *out)
{
#define IS(k) (!strcmp(name, (k)))
    if (!(IS("move") || IS("glide") || IS("touching") || IS("touched") || IS("distance") || IS("make") || IS("delete") || IS("copies") || IS("in_front")))
        return false;
    (void)n;
    int id = p_needthing(a[0]);
    if (!id)
        return true;
    struct thing *t = &P.t[id];
    if (IS("move")) {
        t->x = clampi(t->x + p_place(a[1]), -100000 * PT, 100000 * PT);
        t->y = clampi(t->y + p_place(a[2]), -100000 * PT, 100000 * PT);
        t->gsteps = 0;
        p_changed(id);
    } else if (IS("glide")) {
        int64_t x = p_place(a[1]), y = p_place(a[2]), s = clampi(tl_scaled(tl_needs(a[3]), 3), 0, 3600000) * 30 / 1000;
        t->gx = x;
        t->gy = y;
        t->gsteps = (int)(s < 1 ? 1 : s);
        t->gvx = (x - t->x) / t->gsteps;
        t->gvy = (y - t->y) / t->gsteps;
    } else if (IS("touching") || IS("touched")) {
        int b = p_needthing(a[1]), hit = b ? p_hits(id, b) : 0;
        *out = IS("touching") ? tl_bool(hit) : hit ? tl_thing(hit) : *out;
    } else if (IS("distance")) {
        int b = p_needthing(a[1]);
        if (b) {
            struct thing *o = &P.t[b];
            val dx = tl_frac((t->x * 2 + t->w * PT - o->x * 2 - o->w * PT) / 2, 6), dy = tl_frac((t->y * 2 + t->h * PT - o->y * 2 - o->h * PT) / 2, 6);
            *out = tl_round(tl_root(tl_add(tl_mul(dx, dx), tl_mul(dy, dy), false)), 6);
        }
    } else if (IS("make")) {
        int k = p_copy_thing(id);
        if (!k) {
            tl_wrong("There are too many things: %d is the most. Delete copies that are no longer needed.", P_THINGS - 1);
        } else {
            P.t[k].of = tl_thing_of(id);
            P.t[k].hidden = false;      /* (the first one may be a hidden pattern) */
            *out = tl_thing(k);
            p_changed(k);
        }
    } else if (IS("delete")) {
        if (!t->of) {
            tl_wrong("Only copies can be deleted. To hide this: %s.visible = false", t->name);
        } else {
            p_changed(id);
            p_cut_thing(id);
        }
    } else if (IS("copies")) {
        *out = tl_newlist();
        int of = tl_thing_of(id);
        for (int i = 0; i < P.norder; i++)
            if (P.t[P.order[i]].of == of)
                tl_push(*out, tl_thing(P.order[i]));
    } else {
        p_front(id);
        p_changed(id);
    }
#undef IS
    return true;
}
/* One step of a glide, thirty to the second; true: something moved. */
static bool p_glide(void)
{
    bool any = false;
    for (int i = 1; i <= P.n; i++) {
        struct thing *t = &P.t[i];
        if (!t->kind || !t->gsteps)
            continue;
        t->x = --t->gsteps ? t->x + t->gvx : t->gx;
        t->y = t->gsteps ? t->y + t->gvy : t->gy;
        any = true;
    }
    return any;
}

/* ---- pictures ---- */
static int p_pic(const char *s, int n)  /* 0 on; -1 */
{
    for (int i = 0; i < P.npic; i++)
        if (tl_is(s, n, P.pic[i].name))
            return i;
    return -1;
}
static int p_new_pic(const char *name, int w, int h)
{
    if (P.npic >= P_PICS)
        return -1;
    struct pic *p = &P.pic[P.npic];
    if (!(p->px = tl_get((size_t)(w * h))))
        return -1;
    memset(p->px, 0, (size_t)(w * h));
    p->w = w;
    p->h = h;
    ksnprintf(p->name, sizeof p->name, "%s", name);
    return P.npic++;
}
static void p_cut_pic(int i)
{
    tl_free(P.pic[i].px);
    for (P.npic--; i < P.npic; i++)
        P.pic[i] = P.pic[i + 1];
}

/* ---- the whole of it ---- */
static void p_empty(void)
{
    for (int i = 1; i <= P.n; i++)
        if (P.t[i].kind)
            p_forget_thing(&P.t[i]);
    while (P.npic)
        p_cut_pic(P.npic - 1);
    P.n = P.norder = 0;
    P.pages = 1;
    if (P.code)
        tl_free(P.code);
    P.code = NULL;
    P.code_n = 0;
}
static bool p_start(void)
{
    P.t = tl_get(P_THINGS * sizeof *P.t);
    P.order = tl_get(P_THINGS * sizeof *P.order);
    if (!P.t || !P.order)
        return false;
    memset(P.t, 0, P_THINGS * sizeof *P.t);
    p_empty();
    return true;
}
static bool p_code_set(const char *s, int n)
{
    char *c = tl_get((size_t)n + 1);
    if (!c)
        return false;
    memcpy(c, s, (size_t)n);
    c[n] = 0;
    if (P.code)
        tl_free(P.code);
    P.code = c;
    P.code_n = n;
    return true;
}
static void p_putf(struct tl_out *o, const char *fmt, ...)
{
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    tl_puts(o, b, (int)strlen(b));
}
static void p_putval(struct tl_out *o, const char *what, val v)
{
    p_putf(o, "  %s ", what);
    tl_write(o, v, 0, true);
    tl_putc(o, '\n');
}
/* Its length; out may be NULL, to ask. At most cap bytes are written, and no 0 after them. */
static int p_save(char *out, int cap)
{
    struct tl_out f = { out, out ? cap + 1 : 0, 0 }, *o = &f;     /* (tl_putc keeps a place for a 0) */
    val title = tl_str(P.title);
    p_putf(o, "Tinker 1\n");
    p_putval(o, "title", title);
    tl_drop(&title);
    p_putf(o, "  window %d %d\n  background #%06x\n  pages %d\n", P.w, P.h, P.back, P.pages);
    for (int k = 0; k < P.norder; k++) {
        struct thing *t = &P.t[P.order[k]];
        if (t->of)
            continue;
        p_putf(o, "%s %s\n  at %d %d\n  size %d %d\n", kind_names[t->kind], t->name, (int)(t->x / PT), (int)(t->y / PT), t->w, t->h);
        if (t->colour == 0xff000000)
            p_putf(o, "  colour clear\n");
        else
            p_putf(o, "  colour #%06x\n", t->colour);
        p_putf(o, "  ink #%06x\n  letters %d%s%s%s\n", t->ink & 0xffffff, t->size, t->bold ? " bold" : "", t->centred ? " centred" : "", t->serif ? " serif" : "");
        if (t->page || t->hidden || t->off)
            p_putf(o, "  page %d%s%s\n", t->page, t->hidden ? " hidden" : "", t->off ? " off" : "");
        p_putval(o, "text", t->text);
        p_putval(o, "value", t->value);
        if (t->kind == K_SLIDER || t->kind == K_BAR) {
            p_putval(o, "min", t->lo);
            p_putval(o, "max", t->hi);
        }
    }
    for (int i = 0; i < P.npic; i++) {
        struct pic *p = &P.pic[i];
        p_putf(o, "image %s %d %d\n", p->name, p->w, p->h);
        for (int y = 0; y < p->h; y++) {
            tl_puts(o, "  ", 2);
            for (int x = 0; x < p->w; x++)
                tl_putc(o, p_code[p->px[y * p->w + x]]);
            tl_putc(o, '\n');
        }
    }
    p_putf(o, "code\n");
    tl_puts(o, P.code ? P.code : "", P.code_n);
    return f.n;
}
static int p_word(const char **s, char *w)     /* the next word on the line; its length */
{
    int n = 0;
    while (**s == ' ')
        ++*s;
    while (**s && **s != ' ' && **s != '\n' && **s != '\r') {
        if (n < 79)
            w[n++] = **s;
        ++*s;
    }
    w[n] = 0;
    return n;
}
static int p_int(const char **s)
{
    char w[80];
    val v;
    return p_word(s, w) && tl_parsenum(w, (int)strlen(w), &v) ? (int)clampi(tl_int(v), -100000, 100000) : 0;
}
static val p_jval(const char *s)        /* the line's rest */
{
    int n = 0;
    val v;
    while (s[n] && s[n] != '\n' && s[n] != '\r')
        n++;
    return tl_fromjson(s, n, &v) ? v : (val){ .t = T_NOTHING };
}
/* From a file's bytes (with a 0 after them). NULL, or what is wrong. */
static const char *p_load(const char *s)
{
    if (memcmp(s, "Tinker 1", 8))
        return "This isn't a Tinker project.";
    p_empty();
    P.w = 480;
    P.h = 320;
    P.back = 0xffffff;
    P.title[0] = 0;
    struct thing *t = NULL;
    int pic = -1, row = 0;
    char w[80];
    while (*s) {
        while (*s && *s != '\n' && *s != '\r')
            s++;
        while (*s == '\n' || *s == '\r')
            s++;
        bool in = *s == ' ';
        const char *line = s;
        if (!p_word(&s, w))
            continue;
        if (!in) {
            pic = -1;
            t = NULL;
            if (!strcmp(w, "code")) {
                while (*s && *s != '\n' && *s != '\r')
                    s++;
                if (*s == '\r')
                    s++;
                if (*s == '\n')
                    s++;
                return p_code_set(s, (int)strlen(s)) ? NULL : "There isn't enough memory.";
            }
            if (!strcmp(w, "image")) {
                char name[80];
                p_word(&s, name);
                name[TL_NAME - 1] = 0;
                int iw = p_int(&s), ih = p_int(&s);
                if (iw < 1 || iw > P_SIDE || ih < 1 || ih > P_SIDE || (pic = p_new_pic(name, iw, ih)) < 0)
                    return "A picture in this project is damaged.";
                row = 0;
                continue;
            }
            for (int k = 1; k < KINDS; k++)
                if (!strcmp(w, kind_names[k])) {
                    int id = p_new_thing(k, 0, 0);
                    if (!id)
                        return "There are too many things in this project.";
                    t = &P.t[id];
                    p_word(&s, w);
                    w[TL_NAME - 1] = 0;
                    if (p_name_ok(w, id))
                        ksnprintf(t->name, sizeof t->name, "%s", w);
                    break;
                }
            continue;
        }
        if (pic >= 0) {
            struct pic *p = &P.pic[pic];
            const char *c = line + 2;
            for (int x = 0; row < p->h && x < p->w && *c && *c != '\n' && *c != '\r'; x++, c++)
                for (int k = 0; k <= P_COLOURS; k++)
                    if (p_code[k] == *c)
                        p->px[row * p->w + x] = (uint8_t)k;
            row++;
            continue;
        }
        uint32_t c;
        if (!t) {
            if (!strcmp(w, "title")) {
                val v = p_jval(s);
                ksnprintf(P.title, sizeof P.title, "%s", p_str(v));
                tl_drop(&v);
            } else if (!strcmp(w, "window")) {
                P.w = (int)clampi(p_int(&s), 80, P_MAXW);
                P.h = (int)clampi(p_int(&s), 60, P_MAXH);
            } else if (!strcmp(w, "background")) {
                if (p_word(&s, w) && tl_colour(w, (int)strlen(w), &c))
                    P.back = c & 0xffffff;
            } else if (!strcmp(w, "pages")) {
                P.pages = (int)clampi(p_int(&s), 1, 99);
            }
            continue;
        }
        if (!strcmp(w, "at")) {
            t->x = p_int(&s) * PT;
            t->y = p_int(&s) * PT;
        } else if (!strcmp(w, "size")) {
            t->w = (int)clampi(p_int(&s), 1, 4000);
            t->h = (int)clampi(p_int(&s), 1, 4000);
        } else if (!strcmp(w, "colour") || !strcmp(w, "ink")) {
            uint32_t *to = w[0] == 'c' ? &t->colour : &t->ink;
            if (p_word(&s, w) && tl_colour(w, (int)strlen(w), &c))
                *to = c;
        } else if (!strcmp(w, "letters")) {
            t->size = (uint8_t)clampi(p_int(&s), 6, 127);
            t->centred = false;
            while (p_word(&s, w)) {
                t->bold |= !strcmp(w, "bold");
                t->centred |= !strcmp(w, "centred");
                t->serif |= !strcmp(w, "serif");
            }
        } else if (!strcmp(w, "page")) {
            t->page = (uint8_t)clampi(p_int(&s), 0, 99);
            while (p_word(&s, w)) {
                t->hidden |= !strcmp(w, "hidden");
                t->off |= !strcmp(w, "off");
            }
        } else if (!strcmp(w, "text")) {
            val v = p_jval(s);
            if (v.t == T_TEXT)
                p_set(&t->text, v);
            else
                tl_drop(&v);
        } else if (!strcmp(w, "value") || !strcmp(w, "min") || !strcmp(w, "max")) {
            val v = p_jval(s);
            if (w[0] == 'v' && (v.t == T_NUM || v.t == T_BOOL || v.t == T_TEXT))
                p_set(&t->value, v);
            else if (v.t == T_NUM)
                *(w[1] == 'i' ? &t->lo : &t->hi) = v;
            else
                tl_drop(&v);
        }
    }
    return p_code_set("", 0) ? NULL : "There isn't enough memory.";
}
