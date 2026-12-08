/*
 * International Utilities and Script Manager - original implementation
 * (see intl.h).
 */
#include "toolbox/intl.h"
#include "toolbox/resource.h"
#include "toolbox/quickdraw.h"
#include "toolbox/utils.h"

/* ---- Ninefold's tables: the United States conventions ---- */
static void put_bytes(uint8_t *p, const char *s, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = (uint8_t)s[i];
}

static void build_itl0(uint8_t r[INTL0_SIZE])
{
    for (int i = 0; i < INTL0_SIZE; i++)
        r[i] = 0;
    r[i0DecimalPt] = '.';
    r[i0ThousSep] = ',';
    r[i0ListSep] = ';';
    r[i0CurrSym] = '$';
    r[i0CurrFmt] = 0x80 | 0x40 | 0x10;      /* leading zero, trailing zeros, symbol first */
    r[i0DateOrder] = 0;                     /* month, day, year */
    r[i0ShrtDateFmt] = 0;                   /* 12/8/26 */
    r[i0DateSep] = '/';
    r[i0TimeCycle] = 255;                   /* 12-hour: 12, 1 ... 11 */
    r[i0TimeFmt] = 0x80 | 0x40;             /* leading zeros for minutes and seconds */
    put_bytes(r + i0MornStr, " AM", 3);
    put_bytes(r + i0EveStr, " PM", 3);
    r[i0TimeSep] = ':';
    r[i0MetricSys] = 0;
    r[i0Vers + 1] = 1;                      /* country 0 (United States), version 1 */
}

static const char *const day_name[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday",
                                          "Friday", "Saturday" };
static const char *const month_name[12] = { "January", "February", "March", "April", "May", "June", "July",
                                            "August", "September", "October", "November", "December" };

static void put_str15(uint8_t *p, const char *s)
{
    int n = 0;
    while (s[n] && n < 15)
        n++;
    p[0] = (uint8_t)n;
    put_bytes(p + 1, s, n);
}

static void build_itl1(uint8_t r[INTL1_SIZE])
{
    for (int i = 0; i < INTL1_SIZE; i++)
        r[i] = 0;
    for (int i = 0; i < 7; i++)
        put_str15(r + i1Days + 16 * i, day_name[i]);
    for (int i = 0; i < 12; i++)
        put_str15(r + i1Months + 16 * i, month_name[i]);
    r[i1SuppressDay] = 0;                   /* show the day of the week */
    r[i1LngDateFmt] = 255;                  /* month before day */
    r[i1DayLeading0] = 0;
    r[i1AbbrLen] = 3;
    put_bytes(r + i1St0 + 4, ", ", 2);      /* st0 "", st1 ", ", st2 " ", st3 ", ", st4 "" */
    put_bytes(r + i1St0 + 8, " ", 1);
    put_bytes(r + i1St0 + 12, ", ", 2);
    r[i1Vers + 1] = 1;
}

static Handle own[2], set[2];

Handle GetIntlResource(int16_t id)
{
    if (id != 0 && id != 1)
        return 0;
    if (set[id])
        return set[id];
    Handle h = GetResource(id ? FOUR_CC('i', 't', 'l', '1') : FOUR_CC('i', 't', 'l', '0'), 0);
    if (h && GetHandleSize(h) >= (id ? INTL1_SIZE : INTL0_SIZE))
        return h;
    if (!own[id]) {
        uint8_t r[INTL1_SIZE];
        if (id)
            build_itl1(r);
        else
            build_itl0(r);
        THz z = GetZone();
        SetZone(SystemZone());
        own[id] = NewHandleFrom(r, id ? INTL1_SIZE : INTL0_SIZE);
        SetZone(z);
    }
    return own[id];
}

void SetIntlResource(int16_t refNum, int16_t id, Handle h)
{
    (void)refNum;
    if (id == 0 || id == 1)
        set[id] = h;
}

static bool table(Handle h, int size, uint8_t *out)
{
    if (!h || !deref(h) || GetHandleSize(h) < size)
        return false;
    const uint8_t *p = G(deref(h));
    for (int i = 0; i < size; i++)
        out[i] = p[i];
    return true;
}

bool IsMetric(void)
{
    uint8_t r[INTL0_SIZE];
    if (!table(GetIntlResource(0), INTL0_SIZE, r))
        build_itl0(r);
    return r[i0MetricSys] == 255;
}

/* ---- text ---- */
static void add(uint8_t *out, const uint8_t *s, int n)
{
    for (int i = 0; i < n && out[0] < 255; i++)
        out[++out[0]] = s[i];
}

static void add_num(uint8_t *out, int v, int digits)
{
    char b[12];
    int n = 0;
    do {
        b[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n < digits)
        b[n++] = '0';
    while (n)
        add(out, (const uint8_t *)&b[--n], 1);
}

/* a packed array of up to n characters, trailing nulls dropped */
static void add_packed(uint8_t *out, const uint8_t *p, int n)
{
    while (n && !p[n - 1])
        n--;
    add(out, p, n);
}

void IUDatePString(uint32_t secs, int16_t form, uint8_t *out, Handle itl)
{
    DateTimeRec d;
    SecondsToDate(secs, &d);
    out[0] = 0;
    if (form == shortDate) {
        uint8_t r[INTL0_SIZE];
        if (!table(itl ? itl : GetIntlResource(0), INTL0_SIZE, r))
            build_itl0(r);
        int fmt = r[i0ShrtDateFmt];
        int y = fmt & 0x80 ? d.year : d.year % 100;
        int yd = fmt & 0x80 ? 4 : 2, md = fmt & 0x40 ? 2 : 1, dd = fmt & 0x20 ? 2 : 1;
        static const char order[6][3] = { "mdy", "dmy", "ymd", "myd", "dym", "ydm" };
        const char *o = order[r[i0DateOrder] < 6 ? r[i0DateOrder] : 0];
        for (int i = 0; i < 3; i++) {
            if (i)
                add(out, &r[i0DateSep], 1);
            if (o[i] == 'm') add_num(out, d.month, md);
            else if (o[i] == 'd') add_num(out, d.day, dd);
            else add_num(out, y, yd);
        }
        return;
    }
    uint8_t r[INTL1_SIZE];
    if (!table(itl ? itl : GetIntlResource(1), INTL1_SIZE, r))
        build_itl1(r);
    int ab = form == abbrevDate ? r[i1AbbrLen] : 255;
    const uint8_t *st = r + i1St0;
    const uint8_t *day = r + i1Days + 16 * (d.dayOfWeek - 1), *mon = r + i1Months + 16 * (d.month - 1);
    add_packed(out, st, 4);
    if (!r[i1SuppressDay]) {
        add(out, day + 1, day[0] < ab ? day[0] : ab);
        add_packed(out, st + 4, 4);
    }
    if (r[i1LngDateFmt]) {                  /* month, day */
        add(out, mon + 1, mon[0] < ab ? mon[0] : ab);
        add_packed(out, st + 8, 4);
        add_num(out, d.day, r[i1DayLeading0] ? 2 : 1);
    } else {                                /* day, month */
        add_num(out, d.day, r[i1DayLeading0] ? 2 : 1);
        add_packed(out, st + 8, 4);
        add(out, mon + 1, mon[0] < ab ? mon[0] : ab);
    }
    add_packed(out, st + 12, 4);
    add_num(out, d.year, 4);
    add_packed(out, st + 16, 4);
}

void IUTimePString(uint32_t secs, bool wantSeconds, uint8_t *out, Handle itl)
{
    DateTimeRec d;
    SecondsToDate(secs, &d);
    uint8_t r[INTL0_SIZE];
    if (!table(itl ? itl : GetIntlResource(0), INTL0_SIZE, r))
        build_itl0(r);
    out[0] = 0;
    int cycle = r[i0TimeCycle], fmt = r[i0TimeFmt], h = d.hour;
    if (cycle == 255)
        h = h % 12 ? h % 12 : 12;
    else if (cycle == 1)
        h %= 12;
    add_num(out, h, fmt & 0x20 ? 2 : 1);
    add(out, &r[i0TimeSep], 1);
    add_num(out, d.minute, fmt & 0x40 ? 2 : 1);
    if (wantSeconds) {
        add(out, &r[i0TimeSep], 1);
        add_num(out, d.second, fmt & 0x80 ? 2 : 1);
    }
    if (cycle)
        add_packed(out, r + (d.hour < 12 ? i0MornStr : i0EveStr), 4);
    else
        add_packed(out, r + i0TimeSuff, 8);
}

/* ---- sorting: Mac Roman's letters ----
 * For each character: its letter(s) in capitals ("SS" for ß), and its
 * case (0 upper, 1 lower) and mark (0 none, 1 marked). Others: itself. */
struct key { char base[3]; uint8_t lower, mark; };

static struct key key_of(uint8_t c)
{
    struct key k = { { (char)c, 0, 0 }, 0, 0 };
    if (c >= 'a' && c <= 'z') {
        k.base[0] = (char)(c - 32);
        k.lower = 1;
        return k;
    }
    if (c < 0x80)
        return k;
    static const char *const hi[128] = {
        /* 80 */ "A", "A", "C", "E", "N", "O", "U", "a", "a", "a", "a", "a", "a", "c", "e", "e",
        /* 90 */ "e", "e", "i", "i", "i", "i", "n", "o", "o", "o", "o", "o", "u", "u", "u", "u",
        /* A0 */ 0, 0, 0, 0, 0, 0, 0, "ss", 0, 0, 0, 0, 0, 0, "AE", "O",
        /* B0 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "a", "o", 0, "ae", "o",
        /* C0 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, "A", "A", "O", "OE", "oe",
        /* D0 */ 0, 0, 0, 0, 0, 0, 0, 0, "y", "Y", 0, 0, 0, 0, "fi", "fl",
        /* E0 */ 0, 0, 0, 0, 0, "A", "E", "A", "E", "E", "I", "I", "I", "I", "O", "O",
        /* F0 */ 0, "O", "U", "U", "U", "i", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    const char *b = hi[c - 0x80];
    if (!b)
        return k;
    int n = 0;
    for (; b[n]; n++) {
        char ch = b[n];
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 32);
            k.lower = 1;
        }
        k.base[n] = ch;
    }
    /* marked: all but the plain ligatures (ß Æ æ Œ œ ﬁ ﬂ) and the ordinals */
    k.mark = !(n == 2 || c == 0xBB || c == 0xBC);
    if (c == 0xBB || c == 0xBC)
        k.lower = 1;
    return k;
}

/* The primary keys of a string, ligatures spelled out (at most 3 bytes each). */
static int primary(const uint8_t *s, int n, uint8_t *out)
{
    int k = 0;
    for (int i = 0; i < n; i++) {
        struct key c = key_of(s[i]);
        for (int j = 0; j < 3 && c.base[j]; j++)
            out[k++] = (uint8_t)c.base[j];
    }
    return k;
}

static int16_t cmp_bytes(const uint8_t *a, int la, const uint8_t *b, int lb)
{
    int n = la < lb ? la : lb;
    for (int i = 0; i < n; i++)
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    return la == lb ? 0 : la < lb ? -1 : 1;
}

int16_t IUMagString(const uint8_t *a, const uint8_t *b, int16_t la, int16_t lb)
{
    if (la < 0) la = 0;
    if (lb < 0) lb = 0;
    static uint8_t pa[3 * 32768], pb[3 * 32768];
    int16_t r = cmp_bytes(pa, primary(a, la, pa), pb, primary(b, lb, pb));
    if (r)
        return r;
    int n = la < lb ? la : lb;
    for (int i = 0; i < n; i++) {           /* case, then marks */
        struct key x = key_of(a[i]), y = key_of(b[i]);
        if (x.lower != y.lower)
            return x.lower < y.lower ? -1 : 1;
    }
    for (int i = 0; i < n; i++) {
        struct key x = key_of(a[i]), y = key_of(b[i]);
        if (x.mark != y.mark)
            return x.mark < y.mark ? -1 : 1;
    }
    return cmp_bytes(a, la, b, lb);
}

int16_t IUMagIDString(const uint8_t *a, const uint8_t *b, int16_t la, int16_t lb)
{
    if (la < 0) la = 0;
    if (lb < 0) lb = 0;
    static uint8_t xa[2 * 32768], xb[2 * 32768];
    int na = 0, nb = 0;
    for (int s = 0; s < 2; s++) {
        const uint8_t *in = s ? b : a;
        uint8_t *o = s ? xb : xa;
        int n = 0, len = s ? lb : la;
        for (int i = 0; i < len; i++) {
            struct key k = key_of(in[i]);
            if (k.base[1] && !k.mark) {     /* a ligature: its letters, in its case */
                for (int j = 0; j < 2; j++)
                    o[n++] = (uint8_t)(k.lower ? k.base[j] + 32 : k.base[j]);
                if (in[i] == 0xCE || in[i] == 0xAE)   /* Œ Æ: capitals */
                    o[n - 1] = (uint8_t)k.base[1], o[n - 2] = (uint8_t)k.base[0];
            } else {
                o[n++] = in[i];
            }
        }
        if (s) nb = n;
        else na = n;
    }
    return cmp_bytes(xa, na, xb, nb) ? 1 : 0;
}

/* ---- Script Manager ---- */
int16_t sm_char_type(const uint8_t *text, int16_t offset)
{
    uint8_t c = text[offset];
    enum { punct = 0, ascii = 1, euro = 7, upper = 0x4000 };
    enum { pNormal = 0, pNumber = 0x100, pSymbol = 0x200, pBlank = 0x300 };
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
        return (int16_t)(ascii | (c <= 'Z' ? upper : 0));
    if (c >= '0' && c <= '9')
        return pNumber | punct;
    if (c == ' ' || c == '\t' || c == 0xCA)
        return pBlank | punct;
    if (c >= 0x80) {
        struct key k = key_of(c);
        if (k.base[0] >= 'A' && k.base[0] <= 'Z')
            return (int16_t)(euro | (k.lower ? 0 : upper));
        return pSymbol | punct;
    }
    if (c < 0x20)
        return pBlank | punct;
    static const char sym[] = "#$%&*+<=>@\\^_`|~";
    for (const char *s = sym; *s; s++)
        if (c == (uint8_t)*s)
            return pSymbol | punct;
    return pNormal | punct;
}

int32_t sm_get_manager_variable(int16_t verb)
{
    switch (verb) {
    case 0: return 0x0710;      /* smVersion: the Script Manager of System 7.1 */
    case 2: return 0;           /* smMunged */
    case 4: return 1;           /* smEnabled: one script */
    case 6: return 0;           /* smBidirect: none */
    case 8: return 0;           /* smFontForce */
    case 10: return 0;          /* smIntlForce */
    case 12: return 0;          /* smForced */
    case 14: return 0;          /* smDefault */
    case 16: return 0;          /* smPrint */
    case 18: return smRoman;    /* smSysScript */
    case 20: return 0;          /* smLastScript */
    case 22: return smRoman;    /* smKeyScript */
    case 32: return 0;          /* smGenFlags */
    case 36: return 0;          /* smOverride */
    case 40: return 0;          /* smKeySwap */
    case 52: return 0;          /* smRegionCode: verUS */
    }
    return 0;                   /* as Inside Macintosh says for verbs it doesn't know */
}

int32_t sm_get_script_variable(int16_t script, int16_t verb)
{
    if (script != smRoman)
        return 0;
    switch (verb) {
    case 0: return 0x0710;      /* smScriptVersion */
    case 2: return 0;           /* smScriptMunged */
    case 4: return 1;           /* smScriptEnabled */
    case 6: return 0;           /* smScriptRight: left to right */
    case 8: return 0;           /* smScriptJust */
    case 10: return 0;          /* smScriptRedraw */
    case 12: return 0;          /* smScriptSysFond: the system font (0) */
    case 14: return 1;          /* smScriptAppFond: the application font (1) */
    case 16: return 0;          /* smScriptBundle */
    case 18: return 0;          /* smScriptNumber */
    case 20: return 0;          /* smScriptDate */
    case 22: return 0;          /* smScriptSort */
    case 34: return 0;          /* smScriptLang: English */
    }
    return 0;
}

int16_t sm_pixel_to_char(const uint8_t *text, int16_t len, int16_t pixels, bool *leading)
{
    int x = 0;
    for (int i = 0; i < len; i++) {
        int w = CharWidth(text[i]);
        if (pixels < x + w) {
            bool left = pixels < x + w / 2;
            if (leading)
                *leading = left;
            return (int16_t)(left ? i : i + 1);
        }
        x += w;
    }
    if (leading)
        *leading = false;
    return len;
}

int16_t sm_char_to_pixel(const uint8_t *text, int16_t len, int16_t offset)
{
    if (offset > len)
        offset = len;
    if (offset < 0)
        offset = 0;
    return TextWidth(text, 0, offset);
}

int16_t sm_trunc_text(int16_t width, uint8_t *text, int16_t *len, int16_t where)
{
    int n = *len;
    if (TextWidth(text, 0, (int16_t)n) <= width)
        return 0;
    const uint8_t ell = 0xC9;                   /* … in Mac Roman */
    int ew = CharWidth(ell);
    if (ew > width) {
        *len = 0;
        return -1;
    }
    if (where == 1) {                           /* keep both ends */
        int a = 0, b = 0;                       /* characters kept at the start and end */
        for (;;) {
            bool grew = false;
            if (a + b < n && TextWidth(text, 0, (int16_t)(a + 1)) + ew + TextWidth(text, (int16_t)(n - b), (int16_t)b) <= width) {
                a++;
                grew = true;
            }
            if (a + b < n && TextWidth(text, 0, (int16_t)a) + ew + TextWidth(text, (int16_t)(n - b - 1), (int16_t)(b + 1)) <= width) {
                b++;
                grew = true;
            }
            if (!grew)
                break;
        }
        for (int i = 0; i < b; i++)
            text[a + 1 + i] = text[n - b + i];
        text[a] = ell;
        *len = (int16_t)(a + 1 + b);
        return 1;
    }
    int k = n;
    while (k > 0 && TextWidth(text, 0, (int16_t)k) + ew > width)
        k--;
    text[k] = ell;
    *len = (int16_t)(k + 1);
    return 1;
}
