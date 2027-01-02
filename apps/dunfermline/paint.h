#pragma once
/*
 * What Dunfermline Manager draws with (0.992; original code;
 * docs/DUNFERMLINE.md). Places are given in units of two dots, 476 by 308 of
 * them; the picture itself is 952 by 616, drawn as the last games for DOS
 * were: hard edges, solid colours, bevels, letters of whole dots with a
 * shadow (art.py packs them from third_party/fonts), and pictures dithered
 * into a few colours. What is drawn in NAVY or NAVY2 only darkens the
 * page's picture. Then shirts
 * in any club's colours, buttons, and what is under the pointer.
 */
enum { SW_ = 476, SH_ = 308, PW = 2 * SW_, PH = 2 * SH_ };
enum { CLEAR, INK, NAVY, NAVY2, SLATE, GREY1, GREY2, GREY3, GREY4, WHITE, PAPER, PAPER2, GRASS0, GRASS1, GRASS2, GRASS3, GOLD, GOLD2, RED, RED2, GREEN, GREEN2, BLUE, SKY, ORANGE, BROWN, BROWN2, SKIN1, SKIN2,
       SKIN3, CONC, CONC2, STEEL, DUSK0, DUSK1, DUSK2, DUSK3, DUSK4, LAMP, SEA, KIT };        /* KIT: thirteen colours in three shades */
static const uint32_t pal_[KIT + 39] = {
    0x000000, 0x05070c, 0x0a1228, 0x14213f, 0x3c5078, 0x5c6880, 0x8c98ac, 0xb4bece, 0xdce2ec, 0xffffff, 0xf2ead4, 0xd8caa8, 0x14401e, 0x1f6430, 0x26713a, 0x4a9a58, 0xffe63c, 0xc89010, 0xff5a50, 0xa01c20,
    0x5cf070, 0x188038, 0x3c78f0, 0x78dcff, 0xffa040, 0x74502e, 0x4a321e, 0xf0c49c, 0xd29c6c, 0x6a4028, 0x9c968a, 0x6a665e, 0x3a4658, 0x0a1024, 0x18244c, 0x3a3a70, 0x7c5078, 0xd08860, 0xfff4c0, 0x2c4888,
    0x8c1a1e, 0xd42a2c, 0xf06058, 0x1a3c94, 0x2c5cd0, 0x5c8cf0, 0x5c94bc, 0x8cc4e8, 0xb8e0f8, 0x10183a, 0x1e2a5c, 0x3c4a88, 0xb4b8c4, 0xf0f2f6, 0xffffff, 0x0a0a10, 0x22242e, 0x484c5c, 0xc4a018, 0xf4d830, 0xfcf088,
    0xb07014, 0xe89c24, 0xf8c464, 0x0e5c2c, 0x1e8c44, 0x4cb86c, 0x561026, 0x86203c, 0xb04864, 0xb85010, 0xec7424, 0xfca460, 0x401c60, 0x64348c, 0x9464bc, 0x38140c, 0x5c2818, 0x845040 };
static uint32_t scr[PH][PW], back[PH][PW];      /* the picture, and the backdrop alone */
static const uint8_t *letters;
static int cx0, cy0, cx1 = PW, cy1 = PH;        /* where may be drawn, in dots */

static void clip(int x, int y, int w, int h) { cx0 = MAX(2 * x, 0), cy0 = MAX(2 * y, 0), cx1 = MIN(2 * (x + w), (int)PW), cy1 = MIN(2 * (y + h), (int)PH); }
static void unclip(void) { clip(0, 0, SW_, SH_); }
static uint32_t mix(uint32_t a, uint32_t b, unsigned t)         /* t of 256 of b */
{
    uint32_t rb = ((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8 & 0xff00ff, g = ((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8 & 0xff00;
    return rb | g;
}
static bool solid;                      /* over a dialog: no picture shows through */
static unsigned glass(int c) { return solid ? 0 : c == NAVY ? 150 : c == NAVY2 ? 178 : 0; }
static void fill(int x, int y, int w, int h, int c)     /* in dots */
{
    int x0 = MAX(x, cx0), x1 = MIN(x + w, cx1);
    uint32_t v = pal_[c];
    unsigned t = glass(c);
    for (int j = MAX(y, cy0); j < MIN(y + h, cy1); j++)
        for (int i = x0; i < x1; i++)
            scr[j][i] = t ? mix(back[j][i], v, t) : v;
}
static void box(int x, int y, int w, int h, int c) { fill(2 * x, 2 * y, 2 * w, 2 * h, c); }
static void dot(int x, int y, int c) { fill(2 * x, 2 * y, 2, 2, c); }
static void fade(int x, int y, int w, int h, uint32_t a, uint32_t b)    /* from a at the top to b; in dots */
{
    for (int j = MAX(y, cy0); j < MIN(y + h, cy1); j++) {
        uint32_t v = mix(a, b, (unsigned)((j - y) * 256 / MAX(h, 1)));
        for (int i = MAX(x, cx0); i < MIN(x + w, cx1); i++)
            scr[j][i] = v;
    }
}
static void shade(int x, int y, int w, int h, int a, int b) { fade(2 * x, 2 * y, 2 * w, 2 * h, pal_[a], pal_[b]); }
static void frame_(int x, int y, int w, int h, int c)   /* one dot thick */
{
    fill(2 * x + 1, 2 * y + 1, 2 * w - 2, 1, c), fill(2 * x + 1, 2 * (y + h) - 2, 2 * w - 2, 1, c), fill(2 * x + 1, 2 * y + 1, 1, 2 * h - 2, c), fill(2 * (x + w) - 2, 2 * y + 1, 1, 2 * h - 2, c);
}
static void line_(int x0, int y0, int x1, int y1, int c)
{
    x0 *= 2, y0 *= 2, x1 *= 2, y1 *= 2;
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0), e = dx + dy;
    for (;;) {
        fill(x0, y0, 2, 2, c);
        if (x0 == x1 && y0 == y1)
            return;
        int f = 2 * e;
        if (f >= dy)
            e += dy, x0 += x0 < x1 ? 1 : -1;
        if (f <= dx)
            e += dx, y0 += y0 < y1 ? 1 : -1;
    }
}
static void disc(int x, int y, int r, uint32_t v)       /* in dots */
{
    for (int j = MAX(y - r, cy0); j <= MIN(y + r, cy1 - 1); j++)
        for (int i = MAX(x - r, cx0); i <= MIN(x + r, cx1 - 1); i++)
            if ((i - x) * (i - x) + (j - y) * (j - y) <= r * r + r / 2)
                scr[j][i] = v;
}
static void plate(int x, int y, int w, int h, uint32_t v, bool in)      /* solid, with its edges lit from the top left; in dots */
{
    uint32_t hi = mix(v, 0xffffff, 110), lo = mix(v, 0, 140);
    fade(x, y, w, h, v, v);
    for (int k = 0; k < 2; k++) {
        fade(x, y + k, w - k, 1, in ? lo : hi, in ? lo : hi), fade(x + k, y, 1, h - k, in ? lo : hi, in ? lo : hi);
        fade(x + k, y + h - 1 - k, w - k, 1, in ? hi : lo, in ? hi : lo), fade(x + w - 1 - k, y + k, 1, h - k, in ? hi : lo, in ? hi : lo);
    }
}

/* ---- letters: four sizes, 14, 24, 36 and 18 dots; each letter's place, size and step, then its dots, sixteen depths, of which only the half is drawn ---- */
static int le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | p[3] << 24; }
static const uint8_t *letter(int f, int ch) { return letters + le32(letters + 4 + 4 * f) + 8 * ((ch < 32 || ch > 126 ? '?' : ch) - 32); }
static int broad(const char *s, int f)          /* in dots */
{
    int w = 0;
    for (; *s; s++)
        w += letter(f, *s)[6];
    return w;
}
static int width(const char *s) { return (broad(s, 0) + 1) / 2; }
static int glyphs(int x, int base, const char *s, uint32_t v, int f, int twice)        /* in dots, from the line they stand on; gives the end */
{
    for (; *s; s++) {
        const uint8_t *g = letter(f, *s), *d = letters + le32(letters + 4 + 4 * f) + 768 + (g[0] | g[1] << 8);
        int w = g[2], h = g[3], row = (w + 1) / 2, k = 1 + twice, x0 = x + (int8_t)g[4] * k, y0 = base - (int8_t)g[5] * k;
#define AT(i, j) ((i) < 0 || (j) < 0 || (i) >= w || (j) >= h ? 0 : d[(j) * row + (i) / 2] >> ((i) & 1 ? 0 : 4) & 15)
        for (int j = MAX(cy0 - y0, 0); j < h * k && y0 + j < cy1; j++)
            for (int i = MAX(cx0 - x0, 0); i < w * k && x0 + i < cx1; i++) {
                int a;
                if (!twice) {
                    a = AT(i, j) >= 7;
                } else {                /* between four dots */
                    int u = (i - (~i & 1)) >> 1, q = (j - (~j & 1)) >> 1, p = i & 1 ? 1 : 3, r = j & 1 ? 1 : 3;
                    a = (AT(u, q) * (4 - p) + AT(u + 1, q) * p) * (4 - r) + (AT(u, q + 1) * (4 - p) + AT(u + 1, q + 1) * p) * r;
                    a = a >= 116;
                }
                if (a)
                    scr[y0 + j][x0 + i] = v;
            }
#undef AT
        x += g[6] * k;
    }
    return x;
}
static int text(int x, int y, const char *s, int c) { return (glyphs(2 * x, 2 * y + 13, s, pal_[c], 0, 0) + 1) / 2; }      /* y: just above; gives where it ends */
static int text_in(int x, int y, int w, const char *s, int c)   /* as much of it as goes in w */
{
    char t[2] = { 0, 0 };
    int at = 2 * x;
    for (int end = 2 * (x + w); *s && at + letter(0, *s)[6] <= end; s++)
        t[0] = *s, at = glyphs(at, 2 * y + 13, t, pal_[c], 0, 0);
    return (at + 1) / 2;
}
static void centre(int x, int y, const char *s, int c) { glyphs(2 * x - broad(s, 0) / 2, 2 * y + 13, s, pal_[c], 0, 0); }
static void right(int x, int y, const char *s, int c) { glyphs(2 * x - broad(s, 0), 2 * y + 13, s, pal_[c], 0, 0); }
static void shadowed(int x, int y, const char *s, int c) { glyphs(2 * x + 1, 2 * y + 14, s, pal_[INK], 0, 0), text(x, y, s, c); }
/* in rows eleven high, eighteen dots and a shadow; y: the row's top */
enum { RH = 11 };
static int put(int x, int y, const char *s, int c) { glyphs(2 * x + 1, 2 * y + 18, s, 0x05070c, 3, 0); return (glyphs(2 * x, 2 * y + 17, s, pal_[c], 3, 0) + 1) / 2; }
static void put_right(int x, int y, const char *s, int c) { put(x - (broad(s, 3) + 1) / 2, y, s, c); }
static void put_mid(int x, int y, const char *s, int c) { put(x - broad(s, 3) / 4, y, s, c); }
static void put_in(int x, int y, int w, const char *s, int c)  /* as much of it as goes in w; in the smaller letters if that is all of it */
{
    if (broad(s, 3) > 2 * w && broad(s, 0) <= 2 * w) {
        shadowed(x, y + 2, s, c);
        return;
    }
    char t[64];
    int n = 0;
    for (; s[n] && n < 63; n++) {
        t[n] = s[n], t[n + 1] = 0;
        if (broad(t, 3) > 2 * w)
            break;
    }
    t[n] = 0, put(x, y, t, c);
}
static int wide(const char *s, int k) { return ((k < 3 ? broad(s, 1) : broad(s, 2) * (k < 4 ? 1 : 2)) + 1) / 2; }      /* how much big() takes */
static void big(int x, int y, const char *s, int c, int k)      /* 2, 3 or more: larger letters, 7k high with the space round them */
{
    int f = k < 3 ? 1 : 2, cap = k < 3 ? 17 : k < 4 ? 25 : 50, base = 2 * y + 7 * k + cap / 2;
    glyphs(2 * x + 2, base + 2, s, pal_[INK], f, k > 3), glyphs(2 * x, base, s, pal_[c], f, k > 3);
}
static int wrapped_in(int x, int y, int w, const char *s, uint32_t v, int f, int step)   /* in letters of size f; gives the y below it */
{
    char line[160];
    while (*s) {
        int n = 0, last = 0;
        if (*s == '\n') {
            s++, y += 5;
            continue;
        }
        while (s[n] && s[n] != '\n' && n < 158) {
            line[n] = s[n], line[n + 1] = 0;
            if (broad(line, f) > 2 * w)
                break;
            n++;
            if (s[n] == ' ' || !s[n] || s[n] == '\n')
                last = n;
        }
        if (!last)
            last = MAX(n, 1);
        memcpy(line, s, (size_t)last), line[last] = 0;
        glyphs(2 * x, 2 * y + 13 + (f == 1 ? 7 : f == 3 ? 3 : 0), line, v, f, 0), y += step;
        s += last;
        while (*s == ' ')
            s++;
        if (*s == '\n')
            s++;
    }
    return y;
}
static int wrapped(int x, int y, int w, const char *s, int c) { return wrapped_in(x, y, w, s, pal_[c], 0, 10); }
static const char *num(int64_t v)       /* 1,234,567; four at a time may be in use */
{
    static char t4[4][32];
    static int at;
    char b[32], *t = t4[at++ & 3];
    int n = 0, k = 0;
    bool neg = v < 0;
    if (neg)
        v = -v;
    do {
        if (n % 4 == 3)
            b[n++] = ',';
        b[n++] = (char)('0' + v % 10), v /= 10;
    } while (v);
    if (neg)
        t[k++] = '-';
    while (n)
        t[k++] = b[--n];
    t[k] = 0;
    return t;
}
static const char *cash(int64_t v)      /* in pounds (~ in these letters), short: ~1.25M, ~450K */
{
    static char t4[4][32];
    static int at;
    char *t = t4[at++ & 3];
    int64_t a = v < 0 ? -v : v;
    const char *s = v < 0 ? "-" : "";
    if (a >= 1000000) {
        int h = (int)(a % 1000000 / 10000);
        if (h % 10)
            ksnprintf(t, 32, "%s~%d.%02dM", s, (int)(a / 1000000), h);
        else if (h)
            ksnprintf(t, 32, "%s~%d.%dM", s, (int)(a / 1000000), h / 10);
        else
            ksnprintf(t, 32, "%s~%dM", s, (int)(a / 1000000));
    } else if (a >= 10000) {
        ksnprintf(t, 32, "%s~%dK", s, (int)(a / 1000));
    } else {
        ksnprintf(t, 32, "%s~%s", s, num(a));
    }
    return t;
}

/* ---- buttons and what can be clicked ---- */
static struct { int16_t id, x, y, w, h; int32_t arg; } hot[260];
static int nhot, down_id, down_arg, over_id, over_arg;   /* the one held, and the one under the pointer */
static void button_at(int id, int arg, int x, int y, int w, int h)
{
    if (nhot < 260)
        hot[nhot].id = (int16_t)id, hot[nhot].arg = arg, hot[nhot].x = (int16_t)x, hot[nhot].y = (int16_t)y, hot[nhot].w = (int16_t)w, hot[nhot++].h = (int16_t)h;
}
static int hit(int x, int y, int *arg)
{
    for (int i = nhot - 1; i >= 0; i--)
        if (x >= hot[i].x && y >= hot[i].y && x < hot[i].x + hot[i].w && y < hot[i].y + hot[i].h)
            return *arg = hot[i].arg, hot[i].id;
    return *arg = 0;
}
static void slab(int x, int y, int w, int h, int c, bool in)    /* a button's body, or with in a place let into the page */
{
    fill(2 * x, 2 * y, 2 * w, 2 * h, INK), plate(2 * x + 1, 2 * y + 1, 2 * w - 2, 2 * h - 2, in ? mix(pal_[c], 0, 90) : pal_[c], in);
}
enum { PLAIN, GO, STOP, LIT, FAINT };
static void push2(int id, int arg, int x, int y, int w, int h, const char *s, const char *under, int look)      /* grey and bevelled; with a second line under the first */
{
    static const uint32_t body[5] = { 0x85858e, 0x4f7f5a, 0x955052, 0x474750, 0x5d5d66 }, ink[5] = { 0xffffff, 0xffffff, 0xffffff, 0xffe63c, 0x93939c };
    bool in = (down_id == id && down_arg == arg && look != FAINT) || look == LIT, over = over_id == id && over_arg == arg && look != FAINT;
    uint32_t v = over && look != LIT ? mix(body[look], 0xffffff, 44) : body[look];
    fill(2 * x, 2 * y, 2 * w, 2 * h, INK), plate(2 * x + 1, 2 * y + 1, 2 * w - 2, 2 * h - 2, v, in);
    int f = h >= 20 && !under ? 1 : 0, at = 2 * x + w - broad(s, f) / 2 + in, base = under ? 2 * y + 15 + in : f ? 2 * y + h + 8 + in : 2 * (y + (h - 7) / 2) + 13 + in;
    clip(x + 1, y, w - 2, h);
    glyphs(at + 1, base + 1, s, 0x101014, f, 0), glyphs(at, base, s, ink[look], f, 0);
    if (under) {
        at = 2 * x + w - broad(under, 0) / 2 + in, base += 14;
        glyphs(at + 1, base + 1, under, 0x101014, 0, 0), glyphs(at, base, under, look == LIT ? 0xe8d890 : look == FAINT ? 0x84848c : 0xdce6ff, 0, 0);
    }
    unclip();
    if (look != FAINT)
        button_at(id, arg, x, y, w, h);
}
static void push(int id, int arg, int x, int y, int w, int h, const char *s, int look) { push2(id, arg, x, y, w, h, s, 0, look); }
static void meter(int x, int y, int w, int v, int most, int c)
{
    int in = (2 * w - 4) * lim(v, 0, most) / MAX(most, 1);
    uint32_t u = pal_[c];
    plate(2 * x, 2 * y - 1, 2 * w, 11, 0x0c1028, true);
    fade(2 * x + 2, 2 * y + 1, in, 7, mix(u, 0xffffff, 70), mix(u, 0, 90));
}
static int good_colour(int v) { return v >= 80 ? GOLD : v >= 60 ? GREEN : v >= 40 ? SKY : v >= 25 ? GREY3 : GREY2; }

/* ---- shirts ---- */
static int kit(int c, int shade_) { return KIT + 3 * c + shade_; }      /* c: of "RBLNWKYAGMOPD"; shade: 0 dark, 1, 2 light */
struct kit { uint8_t pattern, c1, c2, shorts, socks; };      /* socks: 0 like the shirt, else a colour + 1 */
static struct kit kit_of(int c) { return c < CLUBS ? (struct kit){ club_[c].pattern, club_[c].c1, club_[c].c2, club_[c].c3, club_[c].socks } : (struct kit){ 0, 4, 5, 5, 0 }; }
static int near_(int a, int b)          /* 0 to 9: how alike two shirt colours are */
{
    static const char like[13][14] = { "9100000200560", "0934020000100", "0390300000000", "0409060000042", "0030920300000", "0206290000043", "0000309700300", "0000005900600", "0000000090000", "5000000009124",
                                       "6000003601900", "0104040002091", "0002030004019" };
    return like[a][b] - '0';
}
static struct kit change_of(int c, struct kit other)    /* what the visitors wear, if it is too like the home side's */
{
    struct kit k = kit_of(c);
    if (near_(k.c1, other.c1) < 5 && !(k.pattern == other.pattern && k.pattern && near_(k.c1, other.c2) > 4))
        return k;
    const uint8_t *h = c < CLUBS ? club_[c].change : 0;         /* what they had that year, if it will do */
    if (h && h[0] && near_(h[2], other.c1) < 5 && (other.pattern == 0 || other.pattern == 3 || near_(h[2], other.c2) < 6))
        return (struct kit){ h[1], h[2], h[3], h[4], h[5] };
    static const uint8_t try[6] = { 6, 4, 1, 0, 8, 5 };
    for (int i = 0; i < 6; i++) {
        int c1 = i ? try[i] : k.c2;
        if (near_(c1, other.c1) < 4 && (other.pattern == 0 || other.pattern == 3 || near_(c1, other.c2) < 5))
            return (struct kit){ 0, (uint8_t)c1, k.c1, (uint8_t)(c1 == 5 ? 4 : c1), 0 };
    }
    return k;
}
static int cloth(struct kit k, int x, int y, int w, bool sleeve)        /* the colour at x, y of the front, w wide */
{
    switch (k.pattern) {
    case 1: return x * 5 / w & 1 ? k.c2 : k.c1;                 /* stripes */
    case 2: return y / MAX(w / 5, 1) & 1 ? k.c2 : k.c1;         /* hoops */
    case 3: return sleeve ? k.c2 : k.c1;
    case 4: return x * 2 < w ? k.c1 : k.c2;
    case 5: return y * 10 / w >= 4 && y * 10 / w < 7 ? k.c2 : k.c1;
    default: return k.c1;
    }
}
static void smooth(const uint8_t *d, int w, int h, int x, int y)        /* each dot becomes four, and the corners are rounded */
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int c = d[j * w + i], u = j ? d[(j - 1) * w + i] : 0, b = j < h - 1 ? d[(j + 1) * w + i] : 0, l = i ? d[j * w + i - 1] : 0, r = i < w - 1 ? d[j * w + i + 1] : 0;
            int q[4] = { l == u && l != b && u != r ? u : c, u == r && u != l && r != b ? r : c, b == l && b != r && l != u ? l : c, r == b && r != u && b != l ? r : c };
            for (int k = 0; k < 4; k++)
                if (q[k])
                    fill(x + 2 * i + (k & 1), y + 2 * j + (k >> 1), 1, 1, q[k]);
        }
}
static int over_kit(int c) { return c == 4 || c == 6 || c == 2 || c == 7 ? INK : WHITE; }       /* what can be read on it */
static void club_bar(int x, int y, int w, int h, struct kit k)          /* a bar in a club's colours; in dots */
{
    fill(x, y, w, h, INK), plate(x + 1, y + 1, w - 2, h - 2, pal_[kit(k.c1, 1)], false);
    fill(x + 3, y + h - 8, w - 6, 4, kit(k.c2, 1));
}
static void shirt(int x, int y, struct kit k)   /* 17 by 16 */
{
    static const char *const cut[16] = { ".....ooo.ooo.....", "...oo###o###oo...", ".oossb######bsso.", "osssob######bosso", "osssob######bosso", ".ossob######boso.", "..ooob######booo.", "....ob######bo...",
                                         "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....ob######bo...", "....oooooooooo..." };
    uint8_t d[16 * 17];
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 17; i++) {
            int c = cut[j][i];
            bool sl = c == 's';
            d[j * 17 + i] = (uint8_t)(c == '.' ? CLEAR : c == 'o' ? INK : kit(cloth(k, i - 5, j - 1, 8, sl), sl ? (i < 8 ? 1 : 0) : i < 7 ? 2 : i > 10 ? 0 : 1));
        }
    smooth(d, 17, 16, 2 * x, 2 * y);
}
static void little_shirt(int x, int y, struct kit k)    /* 9 by 8 */
{
    static const char *const cut[8] = { ".oo...oo.", "os##o##so", "os#####so", ".o#####o.", "..#####..", "..#####..", "..#####..", "..ooooo.." };
    uint8_t d[8 * 9];
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 9; i++)
            d[j * 9 + i] = (uint8_t)(cut[j][i] == '.' ? CLEAR : cut[j][i] == 'o' ? INK : kit(cloth(k, i - 2, j, 5, cut[j][i] == 's'), i > 5 ? 0 : 1));
    smooth(d, 9, 8, 2 * x, 2 * y);
}
