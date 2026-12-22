#pragma once
/*
 * Letterbox: what a message is made of (0.89; original code;
 * docs/LETTERBOX.md). Headers and dates (RFC 5322), words in other
 * alphabets (RFC 2047), and parts (RFC 2045, 2046, 2183, 3676), read and
 * written. No network and no window here: tests/host/test_mail.c runs it
 * on a PC, against Python's mail library and against nonsense.
 *
 * Everything read is somebody else's: no length or number in it is
 * believed without a look. Text inside Ninefold is Mac Roman, lines end
 * in \n; \1 and \2 stand round a link, the n-th \1 being the n-th link.
 */
#include "apps/common/letters.h"

enum { ML_FILES = 40, ML_LINKS = 1200, ML_LINKTEXT = 160000, ML_DEEP = 8, ML_KIDS = 60 };
enum { ML_7BIT, ML_BASE64, ML_QP };

static int ml_lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool ml_same(const char *a, const char *b, int n)       /* n letters, big or small alike */
{
    for (int i = 0; i < n; i++)
        if (ml_lower(a[i]) != ml_lower(b[i]))
            return false;
    return true;
}
static bool ml_is(const char *a, const char *b) { int n = (int)strlen(b); return (int)strlen(a) == n && ml_same(a, b, n); }
static bool ml_begins(const char *a, const char *b)
{
    while (*b)
        if (ml_lower(*a++) != ml_lower(*b++))
            return false;
    return true;
}
static void ml_copy(char *o, int cap, const char *s, int n)    /* n letters at most */
{
    int len = 0;
    while (len < n && s[len])
        len++;
    n = len;
    n = MAX(MIN(n, cap - 1), 0);
    memcpy(o, s, (size_t)n);
    o[n] = 0;
}

/* ---- alphabets ---- */
enum { CS_UTF8, CS_WEST, CS_WEST9, CS_MAC, CS_OTHER };
static int ml_charset(const char *s)
{
    if (!*s || ml_is(s, "utf-8") || ml_is(s, "utf8") || ml_is(s, "us-ascii") || ml_is(s, "ascii"))
        return CS_UTF8;
    if (ml_is(s, "iso-8859-1") || ml_is(s, "windows-1252") || ml_is(s, "latin1") || ml_is(s, "cp1252"))
        return CS_WEST;
    return ml_is(s, "iso-8859-15") ? CS_WEST9 : ml_is(s, "macintosh") || ml_is(s, "x-mac-roman") ? CS_MAC : CS_OTHER;
}
static const uint16_t ml_1252[32] = {
    0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x8d, 0x17d, 0x8f,
    0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178,
};
/* One letter of UTF-8 at s[*i]; what isn't UTF-8 is taken as Western. */
static uint32_t ml_utf8(const uint8_t *s, int n, int *i)
{
    int c = s[*i], more = c >= 0xf0 && c < 0xf5 ? 3 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xc2 && c < 0xe0 ? 1 : 0;
    ++*i;
    if (c < 0x80)
        return (uint32_t)c;
    uint32_t v = (uint32_t)c & (0x3fu >> more);
    bool ok = more && *i + more <= n;
    for (int k = 0; ok && k < more; k++) {
        ok = (s[*i + k] & 0xc0) == 0x80;
        v = v << 6 | (s[*i + k] & 63);
    }
    if (ok)
        return *i += more, v;
    return c < 0xa0 ? ml_1252[c - 0x80] : (uint32_t)c;
}
/* n bytes of an alphabet as Mac Roman; never more letters than `cap`. */
static int ml_roman(char *o, int cap, const uint8_t *s, int n, int cs)
{
    int k = 0;
    for (int i = 0; i < n && k + 4 <= cap;) {
        uint32_t c = s[i];
        if (cs == CS_UTF8)
            c = ml_utf8(s, n, &i);
        else if (cs == CS_MAC)
            i++, c = c < 128 ? c : tk_roman[c - 128];
        else if (cs == CS_OTHER)
            i++, c = c < 128 ? c : 0xfffd;
        else
            i++, c = c == 0xa4 && cs == CS_WEST9 ? 0x20ac : c >= 0x80 && c < 0xa0 ? ml_1252[c - 0x80] : c;
        if (c == 0xad || c == 0xfeff || c == 0x34f)
            continue;                   /* places to break a word, and marks not meant to be seen */
        if (c == '\t')
            o[k++] = '\t';
        else
            k += tk_put_roman(o + k, c == 0xa0 ? ' ' : c);
    }
    return k;
}
static int ml_to_utf8(char *o, int cap, const char *s, int n)
{
    int k = 0;
    for (int i = 0; i < n && k + 4 <= cap; i++) {
        uint8_t c = (uint8_t)s[i];
        k += tk_put_utf8(o + k, c < 128 ? c : tk_roman[c - 128]);
    }
    return k;
}

/* ---- base64 and quoted-printable ---- */
static int ml_b64(int c)
{
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
}
static int ml_hex(int c) { c = ml_lower(c); return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static int ml_unbase64(uint8_t *o, int cap, const char *s, int n)       /* o may be s */
{
    uint32_t v = 0;
    int bits = 0, k = 0;
    for (int i = 0; i < n && s[i] != '='; i++) {
        int c = ml_b64(s[i]);
        if (c < 0)
            continue;
        v = v << 6 | (uint32_t)c;
        if ((bits += 6) >= 8) {
            bits -= 8;
            if (k == cap)
                break;
            o[k++] = (uint8_t)(v >> bits);
        }
    }
    return k;
}
static int ml_unqp(uint8_t *o, int cap, const char *s, int n, bool word)        /* word: in a header, '_' is a blank */
{
    int k = 0;
    for (int i = 0; i < n && k < cap; i++) {
        if (s[i] == '=' && i + 2 < n && ml_hex(s[i + 1]) >= 0 && ml_hex(s[i + 2]) >= 0) {
            o[k++] = (uint8_t)(ml_hex(s[i + 1]) << 4 | ml_hex(s[i + 2]));
            i += 2;
        } else if (s[i] == '=' && !word) {              /* the line goes on */
            int j = i + 1;
            while (j < n && (s[j] == ' ' || s[j] == '\t' || s[j] == '\r'))
                j++;
            if (j < n && s[j] == '\n')
                i = j;
            else if (j < n)
                o[k++] = '=';
            else
                i = n;
        } else {
            o[k++] = word && s[i] == '_' ? ' ' : (uint8_t)s[i];
        }
    }
    return k;
}
static int ml_base64(char *o, int cap, const uint8_t *s, int n, bool lines)     /* -1: no room */
{
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int k = 0;
    for (int i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)s[i] << 16 | (i + 1 < n ? (uint32_t)s[i + 1] << 8 : 0) | (i + 2 < n ? s[i + 2] : 0);
        if (k + 7 > cap)
            return -1;
        o[k++] = set[v >> 18];
        o[k++] = set[v >> 12 & 63];
        o[k++] = i + 1 < n ? set[v >> 6 & 63] : '=';
        o[k++] = i + 2 < n ? set[v & 63] : '=';
        if (lines && (i / 3 % 19 == 18 || i + 3 >= n))
            o[k++] = '\r', o[k++] = '\n';
    }
    o[k] = 0;
    return k;
}

/* ---- headers ---- */
/* Where the headers of s end: the first letter after the empty line, or n. */
static int ml_head_end(const char *s, int n)
{
    for (int i = 0; i < n; i++)
        if ((i == 0 || s[i - 1] == '\n') && (s[i] == '\n' || (s[i] == '\r' && i + 1 < n && s[i + 1] == '\n')))
            return i + (s[i] == '\r' ? 2 : 1);
    return n;
}
/* The first header of that name, on one line, as it was sent. */
static bool ml_header(const char *s, int n, const char *name, char *o, int cap)
{
    int len = (int)strlen(name);
    o[0] = 0;
    for (int i = 0; i < n;) {
        int e = i;
        while (e < n && s[e] != '\n')
            e++;
        int c = i + len;
        if (c < e && ml_same(s + i, name, len)) {
            while (c < e && (s[c] == ' ' || s[c] == '\t'))
                c++;
            if (c < e && s[c] == ':') {
                int k = 0;
                for (c++; c < n; c++) {
                    if (s[c] == '\r' || s[c] == '\n') {
                        if (s[c] == '\n' && (c + 1 >= n || (s[c + 1] != ' ' && s[c + 1] != '\t')))
                            break;
                        continue;
                    }
                    if ((k || (uint8_t)s[c] > 32) && k < cap - 1)
                        o[k++] = s[c] == '\t' ? ' ' : s[c];
                }
                while (k && o[k - 1] == ' ')
                    k--;
                o[k] = 0;
                return true;
            }
        }
        i = e + 1;
    }
    return false;
}
/* =?utf-8?Q?caf=C3=A9?= and plain letters, as Mac Roman. The bytes of
 * words side by side are joined first: some programs cut letters in two. */
static void ml_words(const char *s, char *o, int cap)
{
    uint8_t raw[1024];
    int k = 0, nraw = 0, cs = CS_UTF8, n = (int)strlen(s);
    bool last = false;
    for (int i = 0; i < n;) {
        int a, b, c;                    /* =? a charset ? b Q ? c text ?= */
        bool word = false;
        if (s[i] == '=' && i + 1 < n && s[i + 1] == '?') {
            for (a = i + 2; a < n && s[a] != '?' && s[a] != ' '; a++) {}
            b = a + 1;
            c = b + 2;
            if (c < n && s[a] == '?' && s[b + 1] == '?' && (ml_lower(s[b]) == 'q' || ml_lower(s[b]) == 'b')) {
                int e = c;
                while (e + 1 < n && !(s[e] == '?' && s[e + 1] == '='))
                    e++;
                if (e + 1 < n) {
                    char set[32];
                    int star = i + 2;
                    while (star < a && s[star] != '*')
                        star++;         /* a language may follow */
                    ml_copy(set, sizeof set, s + i + 2, star - i - 2);
                    int now = ml_charset(set);
                    if (nraw && (now != cs || nraw > 700)) {
                        k += ml_roman(o + k, cap - 1 - k, raw, nraw, cs);
                        nraw = 0;
                    }
                    cs = now;
                    nraw += ml_lower(s[b]) == 'b' ? ml_unbase64(raw + nraw, (int)sizeof raw - nraw, s + c, e - c)
                                                  : ml_unqp(raw + nraw, (int)sizeof raw - nraw, s + c, e - c, true);
                    i = e + 2;
                    word = last = true;
                }
            }
        }
        if (word)
            continue;
        if (last) {                     /* blanks between two such words don't count */
            int j = i;
            while (j < n && s[j] == ' ')
                j++;
            if (j > i && j + 1 < n && s[j] == '=' && s[j + 1] == '?') {
                i = j;
                last = false;
                continue;
            }
            k += ml_roman(o + k, cap - 1 - k, raw, nraw, cs);
            nraw = 0;
            last = false;
        }
        if (nraw) {
            k += ml_roman(o + k, cap - 1 - k, raw, nraw, cs);
            nraw = 0;
        }
        int j = i + 1;
        while (j < n && s[j] != '=')
            j++;
        k += ml_roman(o + k, cap - 1 - k, (const uint8_t *)s + i, j - i, CS_UTF8);
        i = j;
    }
    k += ml_roman(o + k, cap - 1 - k, raw, nraw, cs);
    o[k] = 0;
    for (int i = 0; i < k; i++)
        if ((uint8_t)o[i] < 32)
            o[i] = ' ';                 /* a line break hidden in a word is no line break here */
}
/* The value of `name=` in "text/plain; charset=utf-8; name*=utf-8''caf%C3%A9",
 * RFC 2231's cut-up ones (name*0=, name*1=) too. As it was sent, but %XX undone. */
static bool ml_param(const char *s, const char *name, char *o, int cap, bool *utf8)
{
    int len = (int)strlen(name), k = 0;
    bool found = false, quoted = false;
    o[0] = 0;
    *utf8 = false;
    for (int i = 0; s[i]; i++) {
        if (s[i] == '"')
            quoted = !quoted;
        else if (s[i] == '\\' && quoted && s[i + 1])
            i++;
        if (s[i] != ';' || quoted)
            continue;
        int j = i + 1;
        while (s[j] == ' ')
            j++;
        if (!ml_begins(s + j, name))
            continue;
        j += len;
        bool more = false, star = false;
        if (s[j] == '*' && s[j + 1] >= '0' && s[j + 1] <= '9') {
            more = true;
            for (j++; s[j] >= '0' && s[j] <= '9'; j++) {}
        }
        if (s[j] == '*')
            star = true, j++;
        while (s[j] == ' ')
            j++;
        if (s[j++] != '=')
            continue;
        while (s[j] == ' ')
            j++;
        if (!more || !found)
            k = 0;
        bool q = s[j] == '"';
        int ticks = star && !found ? 0 : 2;             /* utf-8'en'... before the first piece */
        if (star && !found)
            *utf8 = ml_begins(s + j, "utf-8'");
        for (j += q; s[j] && (q ? s[j] != '"' : s[j] != ';' && s[j] != ' '); j++) {
            int c = (uint8_t)s[j];
            if (ticks < 2) {
                ticks += c == '\'';
                continue;
            }
            if (q && c == '\\' && s[j + 1])
                c = (uint8_t)s[++j];
            else if (star && c == '%' && ml_hex(s[j + 1]) >= 0 && ml_hex(s[j + 2]) >= 0)
                c = ml_hex(s[j + 1]) << 4 | ml_hex(s[j + 2]), j += 2;
            if (k < cap - 1)
                o[k++] = (char)c;
        }
        found = true;
        o[k] = 0;
        if (!more)
            return true;
        i = j - 1;
        quoted = q && s[j] == '"' ? true : false;       /* the loop meets the closing mark next */
    }
    return found;
}

/* ---- people ---- */
/* The next of "Ann <ann@example.org>, bob@example.org (Bob)", as it is
 * written; false: no more. addr is "" if there is no address in it. */
static bool ml_person_raw(const char *s, int *at, char *name, int nname, char *addr, int naddr)
{
    int i = *at, k = 0, a = -1, ae = -1;
    char t[400], c = 0;
    while (s[i] == ' ' || s[i] == ',' || s[i] == ';' || s[i] == '\n')
        i++;
    if (!s[i])
        return false;
    bool quoted = false;
    int deep = 0;
    name[0] = addr[0] = 0;
    for (; s[i] && (quoted || deep || a >= 0 || (s[i] != ',' && s[i] != ';' && s[i] != '\n')); i++) {
        c = s[i];
        if (quoted && c == '\\' && s[i + 1])
            c = s[++i];
        else if (c == '"' && !deep) {
            quoted = !quoted;
            continue;
        } else if (!quoted && c == '(') {
            deep++;
            if (!k)
                continue;
        } else if (!quoted && c == ')' && deep) {
            deep--;
            continue;
        } else if (!quoted && !deep && c == '<' && a < 0) {
            a = i + 1;
            while (s[i + 1] && s[i + 1] != '>')
                i++;
            ae = i + 1;
            i += s[i + 1] == '>';
            break;
        } else if (!quoted && c == ':' && !deep && !k) {
            continue;
        }
        if (k < (int)sizeof t - 1)
            t[k++] = c;
    }
    if (s[i] == '>')
        i++;
    while (a >= 0 && s[i] && s[i] != ',' && s[i] != ';' && s[i] != '\n')
        i++;
    *at = i;
    while (k && t[k - 1] == ' ')
        k--;
    t[k] = 0;
    if (a >= 0) {
        while (a < ae && s[a] == ' ')
            a++;
        while (ae > a && s[ae - 1] == ' ')
            ae--;
        ml_copy(addr, naddr, s + a, ae - a);
        ml_copy(name, nname, t, k);
    } else {                            /* bob@example.org (Bob) */
        int sp = 0;
        while (t[sp] && t[sp] != ' ' && t[sp] != '(')
            sp++;
        ml_copy(addr, naddr, t, sp);
        while (t[sp] == ' ' || t[sp] == '(')
            sp++;
        ml_copy(name, nname, t + sp, k);
    }
    return true;
}
static bool ml_person(const char *s, int *at, char *name, int nname, char *addr, int naddr)    /* the same, as it came from outside */
{
    char t[400];
    if (!ml_person_raw(s, at, t, sizeof t, addr, naddr))
        return false;
    ml_words(t, name, nname);
    return true;
}
/* Something the servers will take for an address, with nothing in it that
 * could end a line or a command. */
static bool ml_address_ok(const char *a)
{
    int at = -1, dot = -1, n = (int)strlen(a);
    for (int i = 0; i < n; i++) {
        uint8_t c = (uint8_t)a[i];
        if (c <= 32 || c > 126 || c == '<' || c == '>' || c == '"' || c == ',' || c == ';' || c == ':' || c == '\\' || c == '(' || c == ')')
            return false;
        if (c == '@') {
            if (at >= 0)
                return false;
            at = i;
        }
        if (c == '.')
            dot = i;
    }
    return at > 0 && dot > at + 1 && dot < n - 1 && n < 200;
}
/* Every one in the list is right? What is wrong is put in `which`. */
static int ml_people_ok(const char *s, char *which, int cap)   /* how many; -1: one is wrong */
{
    char name[100], addr[210];
    int at = 0, n = 0;
    which[0] = 0;
    while (ml_person_raw(s, &at, name, sizeof name, addr, sizeof addr)) {
        if (!ml_address_ok(addr)) {
            ml_copy(which, cap, addr[0] ? addr : name, 200);
            return -1;
        }
        n++;
    }
    return n;
}

/* ---- dates: seconds since 1970 in UTC ---- */
static const char ml_months[] = "JanFebMarAprMayJunJulAugSepOctNovDec", ml_days[] = "ThuFriSatSunMonTueWed";
static int64_t ml_day_number(int y, int m, int d)      /* days since 1970; m from 1 */
{
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return (int64_t)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
static void ml_civil(int64_t t, int out[6])            /* year, month, day, hour, minute, second */
{
    int64_t days = t >= 0 ? t / 86400 : -((86399 - t) / 86400), z = days + 719468;
    int s = (int)(t - days * 86400), era = (int)(z / 146097), doe = (int)(z - (int64_t)era * 146097);
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    out[2] = doy - (153 * mp + 2) / 5 + 1;
    out[1] = mp < 10 ? mp + 3 : mp - 9;
    out[0] = yoe + era * 400 + (out[1] <= 2);
    out[3] = s / 3600;
    out[4] = s / 60 % 60;
    out[5] = s % 60;
}
static int64_t ml_date(const char *s)                  /* "Tue, 3 Feb 2026 14:05:09 +0100"; 0: no date */
{
    int i = 0, num[5] = { 0 }, month = 0;
    for (; s[i] && !(s[i] >= '0' && s[i] <= '9'); i++) {}
    for (int k = 0; k < 5; k++) {       /* day, (month), year, hour, minute, second */
        int digits = 0;
        while (s[i] >= '0' && s[i] <= '9' && digits < 6)
            num[k] = num[k] * 10 + s[i++] - '0', digits++;
        if (!digits)
            return 0;
        if (k == 1 && digits <= 3)
            num[1] += digits == 2 && num[1] < 50 ? 2000 : 1900;
        if (k == 4 || (k == 3 && s[i] != ':'))
            break;                      /* the seconds may be left out */
        for (int guard = 0; s[i] && !(s[i] >= '0' && s[i] <= '9') && guard < 24; i++, guard++)
            for (int m = 0; k == 0 && !month && m < 12; m++)
                if (ml_begins(s + i, (char[4]){ ml_months[m * 3], ml_months[m * 3 + 1], ml_months[m * 3 + 2], 0 }))
                    month = m + 1;
    }
    if (!month || num[0] < 1 || num[0] > 31 || num[1] < 1970 || num[1] > 9999 || num[2] > 23 || num[3] > 59 || num[4] > 60)
        return 0;
    int zone = 0;
    while (s[i] == ' ')
        i++;
    if ((s[i] == '+' || s[i] == '-') && strlen(s + i) >= 5) {
        const char *z = s + i + 1;
        bool ok = true;
        for (int k = 0; k < 4; k++)
            ok = ok && z[k] >= '0' && z[k] <= '9';
        if (ok)
            zone = (((z[0] - '0') * 10 + z[1] - '0') * 60 + (z[2] - '0') * 10 + z[3] - '0') * (s[i] == '-' ? -1 : 1);
    } else {
        static const struct { char n[4]; int h; } old[] = { { "EST", -5 }, { "EDT", -4 }, { "CST", -6 }, { "CDT", -5 }, { "MST", -7 }, { "MDT", -6 }, { "PST", -8 }, { "PDT", -7 } };
        for (int k = 0; k < 8; k++)
            if (ml_begins(s + i, old[k].n))
                zone = old[k].h * 60;
    }
    return ml_day_number(num[1], month, num[0]) * 86400 + num[2] * 3600 + num[3] * 60 + num[4] - zone * 60;
}
static void ml_put_date(char *o, int cap, int64_t t, bool sure)        /* +0000, or -0000: "I don't know my zone" */
{
    int c[6];
    ml_civil(t, c);
    int wd = (int)((t / 86400) % 7);
    ksnprintf(o, (size_t)cap, "%c%c%c, %d %c%c%c %d %02d:%02d:%02d %s", ml_days[wd * 3], ml_days[wd * 3 + 1], ml_days[wd * 3 + 2], c[2],
              ml_months[c[1] * 3 - 3], ml_months[c[1] * 3 - 2], ml_months[c[1] * 3 - 1], c[0], c[3], c[4], c[5], sure ? "+0000" : "-0000");
}

/* ---- a message, for reading ---- */
struct ml_file { int at, n, enc, size; char name[64], type[48]; };     /* a part to keep: where it is, how packed, about how big */
struct ml_view {
    char *text;
    int n, cap;
    bool full;                          /* there was more than fits */
    struct ml_file file[ML_FILES];
    int files;
    int link[ML_LINKS], links, nlink;   /* where each is in linktext */
    char linktext[ML_LINKTEXT];
};
static void ml_put(struct ml_view *v, char c)
{
    if (v->n + 1 < v->cap)
        v->text[v->n++] = c;
    else
        v->full = true;
}
static bool ml_open_link(struct ml_view *v, const char *s, int n)
{
    if (v->links == ML_LINKS || v->nlink + n + 1 > ML_LINKTEXT || n > 4000)
        return false;
    v->link[v->links++] = v->nlink;
    for (int i = 0; i < n; i++)
        if ((uint8_t)s[i] > 32 && (uint8_t)s[i] < 127)
            v->linktext[v->nlink++] = s[i];
    v->linktext[v->nlink++] = 0;
    ml_put(v, '\1');
    return true;
}
/* Plain letters, addresses of web pages made into links. */
static void ml_plain(struct ml_view *v, const char *s, int n)
{
    int blank = 0;
    for (int i = 0; i < n; i++) {
        char c = s[i];
        if (c == '\r' || (uint8_t)c == 127 || ((uint8_t)c < 32 && c != '\n' && c != '\t'))
            continue;
        blank = c == '\n' ? blank + 1 : c == ' ' ? blank : 0;
        if (blank > 3)
            continue;
        if (c == '\t') {
            for (int k = 0; k < 4; k++)
                ml_put(v, ' ');
            continue;
        }
        if (ml_lower(c) == 'h' && n - i > 10 && (ml_same(s + i, "http://", 7) || ml_same(s + i, "https://", 8)) &&
            (i == 0 || !((s[i - 1] >= 'a' && s[i - 1] <= 'z') || (s[i - 1] >= 'A' && s[i - 1] <= 'Z')))) {
            int e = i;
            while (e < n && (uint8_t)s[e] > 32 && (uint8_t)s[e] < 127 && s[e] != '<' && s[e] != '>' && s[e] != '"')
                e++;
            while (e > i + 8 && (s[e - 1] == '.' || s[e - 1] == ',' || s[e - 1] == ')' || s[e - 1] == ';' || s[e - 1] == '\'' || s[e - 1] == ']' || s[e - 1] == '!' || s[e - 1] == '?'))
                e--;
            if (ml_open_link(v, s + i, e - i)) {
                while (i < e)
                    ml_put(v, s[i++]);
                ml_put(v, '\2');
                i--;
                continue;
            }
        }
        ml_put(v, c);
    }
}
/* format=flowed (RFC 3676): lines that end in a blank go on in the next. */
static int ml_unflow(char *s, int n, bool delsp)
{
    int k = 0;
    for (int i = 0; i < n;) {
        int e = i;
        while (e < n && s[e] != '\n')
            e++;
        int a = i, end = e > i && s[e - 1] == '\r' ? e - 1 : e;
        if (a < end && s[a] == ' ')
            a++;                        /* a blank put in front to be safe */
        bool sig = end - a == 3 && s[a] == '-' && s[a + 1] == '-' && s[a + 2] == ' ', soft = end > a && s[end - 1] == ' ' && !sig && s[a] != '>';
        int m = end - a - (soft && delsp);
        memmove(s + k, s + a, (size_t)m);
        k += m;
        if (!soft && e < n)
            s[k++] = '\n';
        i = e + 1;
    }
    return k;
}

/* ---- web pages, as words ---- */
static const struct { char name[8]; uint16_t c; } ml_names[] = {
    { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", ' ' }, { "ndash", 0x2013 }, { "mdash", 0x2014 },
    { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "sbquo", 0x201a }, { "ldquo", 0x201c }, { "rdquo", 0x201d }, { "bdquo", 0x201e }, { "hellip", 0x2026 }, { "bull", 0x2022 },
    { "middot", 0xb7 }, { "copy", 0xa9 }, { "reg", 0xae }, { "trade", 0x2122 }, { "euro", 0x20ac }, { "pound", 0xa3 }, { "yen", 0xa5 }, { "cent", 0xa2 }, { "sect", 0xa7 },
    { "deg", 0xb0 }, { "plusmn", 0xb1 }, { "times", 0xd7 }, { "divide", 0xf7 }, { "laquo", 0xab }, { "raquo", 0xbb }, { "iexcl", 0xa1 }, { "iquest", 0xbf },
    { "zwnj", 0x200c }, { "zwj", 0x200d }, { "shy", 0xad }, { "ensp", ' ' }, { "emsp", ' ' }, { "thinsp", ' ' }, { "rarr", 0x2192 }, { "larr", 0x2190 }, { "hearts", 0x2665 },
    { "szlig", 0xdf }, { "aelig", 0xe6 }, { "AElig", 0xc6 }, { "oslash", 0xf8 }, { "Oslash", 0xd8 }, { "aring", 0xe5 }, { "Aring", 0xc5 }, { "ccedil", 0xe7 }, { "Ccedil", 0xc7 },
    { "agrave", 0xe0 }, { "aacute", 0xe1 }, { "acirc", 0xe2 }, { "atilde", 0xe3 }, { "auml", 0xe4 }, { "egrave", 0xe8 }, { "eacute", 0xe9 }, { "ecirc", 0xea }, { "euml", 0xeb },
    { "igrave", 0xec }, { "iacute", 0xed }, { "icirc", 0xee }, { "iuml", 0xef }, { "ntilde", 0xf1 }, { "ograve", 0xf2 }, { "oacute", 0xf3 }, { "ocirc", 0xf4 }, { "otilde", 0xf5 },
    { "ouml", 0xf6 }, { "ugrave", 0xf9 }, { "uacute", 0xfa }, { "ucirc", 0xfb }, { "uuml", 0xfc }, { "yuml", 0xff }, { "Agrave", 0xc0 }, { "Aacute", 0xc1 }, { "Acirc", 0xc2 },
    { "Atilde", 0xc3 }, { "Auml", 0xc4 }, { "Egrave", 0xc8 }, { "Eacute", 0xc9 }, { "Ecirc", 0xca }, { "Euml", 0xcb }, { "Ouml", 0xd6 }, { "Uuml", 0xdc }, { "Ntilde", 0xd1 },
};
static uint32_t ml_entity(const char *s, int n, int *i)        /* s[*i] is '&'; moves past it */
{
    int j = *i + 1, k = 0;
    if (j < n && s[j] == '#') {
        uint32_t v = 0;
        bool hex = ++j < n && ml_lower(s[j]) == 'x';
        int from = j += hex;
        while (j < n && j - from < 8 && (hex ? ml_hex(s[j]) >= 0 : s[j] >= '0' && s[j] <= '9'))
            v = v * (hex ? 16 : 10) + (uint32_t)ml_hex(s[j++]);
        if (j > from) {
            *i = j + (j < n && s[j] == ';');
            return v >= 0x80 && v < 0xa0 ? ml_1252[v - 0x80] : v > 0x10ffff || v < 9 ? 0xfffd : v;
        }
    } else {
        char name[9];
        while (j < n && k < 8 && ((s[j] >= 'a' && s[j] <= 'z') || (s[j] >= 'A' && s[j] <= 'Z')))
            name[k++] = s[j++];
        name[k] = 0;
        for (int m = 0; j < n && s[j] == ';' && m < (int)(sizeof ml_names / sizeof *ml_names); m++)
            if (!strcmp(name, ml_names[m].name))
                return *i = j + 1, ml_names[m].c;
    }
    ++*i;
    return '&';
}
/* Mac Roman HTML as text: paragraphs, lists and links; the rest is left out. */
static void ml_html(struct ml_view *v, const char *s, int n)
{
    static const char *const breaks[] = { "br", "p", "div", "tr", "li", "table", "ul", "ol", "h1", "h2", "h3", "h4", "h5", "h6", "blockquote", "hr", "pre", "section", "article", "header", "footer", "center" };
    static const char *const hidden[] = { "style", "script", "head", "title", "noscript", "template" };
    int start = v->n, lines = 2;        /* lines: how many line ends we have just had */
    bool blank = false, link = false;
    for (int i = 0; i < n;) {
        if (s[i] == '<' && i + 1 < n && (s[i + 1] == '/' || s[i + 1] == '!' || (ml_lower(s[i + 1]) >= 'a' && ml_lower(s[i + 1]) <= 'z'))) {
            if (n - i > 4 && s[i + 1] == '!' && s[i + 2] == '-' && s[i + 3] == '-') {
                i += 4;
                while (i < n && !(s[i] == '>' && s[i - 1] == '-' && s[i - 2] == '-'))
                    i++;
                i++;
                continue;
            }
            int j = i + 1, k = 0, attr;
            char tag[12];
            bool end = s[j] == '/';
            j += end;
            while (j < n && k < 11 && ((ml_lower(s[j]) >= 'a' && ml_lower(s[j]) <= 'z') || (s[j] >= '0' && s[j] <= '9')))
                tag[k++] = (char)ml_lower(s[j++]);
            tag[k] = 0;
            attr = j;
            char q = 0;
            while (j < n && (q || s[j] != '>')) {
                if (q ? s[j] == q : (s[j] == '"' || s[j] == '\''))
                    q = q ? 0 : s[j];
                j++;
            }
            if (j == n) {               /* a mark never closed: only this one tag is lost */
                for (j = attr; j < n && s[j] != '>'; j++) {}
            }
            i = j + 1;
            for (int m = 0; !end && m < (int)(sizeof hidden / sizeof *hidden); m++)
                if (!strcmp(tag, hidden[m])) {
                    int len = (int)strlen(tag);
                    while (i < n && !(s[i] == '<' && i + 2 + len <= n && s[i + 1] == '/' && ml_same(s + i + 2, tag, len)))
                        i++;
                }
            if (!strcmp(tag, "a")) {
                if (link)
                    ml_put(v, '\2'), link = false;
                for (int a = attr; !end && a + 6 < j; a++)
                    if ((uint8_t)s[a] <= 32 && ml_same(s + a + 1, "href", 4)) {
                        a += 5;
                        while (a < j && (s[a] == ' ' || s[a] == '='))
                            a++;
                        char qq = s[a] == '"' || s[a] == '\'' ? s[a] : 0;
                        char url[4001];
                        int u = 0;
                        for (a += qq != 0; a < j && (qq ? s[a] != qq : (uint8_t)s[a] > 32) && u < 4000;) {
                            uint32_t c = (uint8_t)s[a];
                            if (c == '&')
                                c = ml_entity(s, j, &a);
                            else
                                a++;
                            if (c > 32 && c < 127)
                                url[u++] = (char)c;
                        }
                        url[u] = 0;
                        if (ml_begins(url, "http://") || ml_begins(url, "https://") || ml_begins(url, "mailto:")) {
                            if (blank && !lines)
                                ml_put(v, ' ');
                            blank = false;
                            link = ml_open_link(v, url, u);
                        }
                        break;
                    }
                continue;
            }
            if (!strcmp(tag, "td") || !strcmp(tag, "th"))
                blank = true;
            for (int m = 0; m < (int)(sizeof breaks / sizeof *breaks); m++) {
                if (strcmp(tag, breaks[m]))
                    continue;
                bool para = m == 1 || (m >= 6 && m <= 15);      /* p, lists, headings, quotes, rules */
                int want = para ? 2 : !strcmp(tag, "br") ? MIN(lines + 1, 2) : 1;
                if (v->n == start)
                    want = 0;
                while (lines < want)
                    ml_put(v, '\n'), lines++;
                blank = false;
                if (!end && !strcmp(tag, "li"))
                    ml_put(v, (char)0xa5), ml_put(v, ' ');
                break;
            }
            continue;
        }
        if ((uint8_t)s[i] <= 32) {
            blank = true;
            i++;
            continue;
        }
        char o[4];
        int k = 1;
        if (s[i] == '&') {
            k = tk_put_roman(o, ml_entity(s, n, &i));
            if (k == 1 && o[0] == ' ') {
                blank = true;
                continue;
            }
        } else {
            o[0] = s[i++];
        }
        if (!k)
            continue;
        if (blank && !lines)
            ml_put(v, ' ');
        blank = false;
        lines = 0;
        for (int m = 0; m < k; m++)
            ml_put(v, o[m]);
    }
    if (link)
        ml_put(v, '\2');
}

/* ---- the parts ---- */
/* Unpacks n bytes at s over themselves; how many there are then. */
static int ml_unpack(char *s, int n, int enc)
{
    return enc == ML_BASE64 ? ml_unbase64((uint8_t *)s, n, s, n) : enc == ML_QP ? ml_unqp((uint8_t *)s, n, s, n, false) : n;
}
static int ml_encoding(const char *s, int n)
{
    char t[40];
    ml_header(s, n, "Content-Transfer-Encoding", t, sizeof t);
    return ml_begins(t, "base64") ? ML_BASE64 : ml_begins(t, "quoted-printable") ? ML_QP : ML_7BIT;
}
static void ml_type(const char *s, int n, char *type, int cap, char *all, int nall)
{
    ml_header(s, n, "Content-Type", all, nall);
    int k = 0;
    for (; all[k] && all[k] != ';' && all[k] != ' ' && k < cap - 1; k++)
        type[k] = (char)ml_lower(all[k]);
    type[k] = 0;
    if (!k)
        ml_copy(type, cap, "text/plain", 10);
}
static void ml_file_name(const char *head, int n, const char *type, char *o, int cap)
{
    char all[1000], v[300];
    bool utf8;
    ml_header(head, n, "Content-Disposition", all, sizeof all);
    if (!ml_param(all, "filename", v, sizeof v, &utf8)) {
        ml_header(head, n, "Content-Type", all, sizeof all);
        ml_param(all, "name", v, sizeof v, &utf8);
    }
    ml_words(v, o, cap);
    int k = 0;
    for (int i = 0; o[i]; i++)          /* a name, not a path */
        o[k++] = o[i] == '/' || o[i] == ':' || o[i] == '\\' ? '-' : o[i];
    while (k && (o[k - 1] == ' ' || o[k - 1] == '.'))
        k--;
    o[k] = 0;
    if (o[0] == '.')
        o[0] = '_';
    if (!k)
        ml_copy(o, cap, ml_begins(type, "message/") ? "Message" : ml_begins(type, "image/") ? "Picture" : "Attachment", 20);
}
/* The parts of a multipart between its boundaries: from[] and to[], how many. */
static int ml_split(const char *s, int at, int end, const char *mark, int *from, int *to, int max)
{
    int n = 0, len = (int)strlen(mark);
    bool open = false;
    for (int i = at; i < end;) {
        int e = i;
        while (e < end && s[e] != '\n')
            e++;
        if (e - i >= len + 2 && s[i] == '-' && s[i + 1] == '-' && !memcmp(s + i + 2, mark, (size_t)len)) {
            int j = i + 2 + len;
            bool last = j + 1 < e && s[j] == '-' && s[j + 1] == '-';
            int k = last ? j + 2 : j;
            while (k < e && (s[k] == ' ' || s[k] == '\t' || s[k] == '\r'))
                k++;
            if (k == e) {
                if (open) {
                    int stop = i;       /* the line end before the mark is the mark's */
                    if (stop > from[n] && s[stop - 1] == '\n')
                        stop--;
                    if (stop > from[n] && s[stop - 1] == '\r')
                        stop--;
                    to[n++] = stop;
                }
                open = false;
                if (last || n == max)
                    return n;
                from[n] = MIN(e + 1, end);
                open = true;
            }
        }
        i = e + 1;
    }
    if (open)                           /* cut short: show what there is */
        to[n++] = end;
    return n;
}
/* One part and those in it. The text parts are unpacked where they lie. */
static void ml_part(struct ml_view *v, char *s, int at, int end, int deep)
{
    char all[1000], type[48], t[200];
    bool u;
    int body = at + ml_head_end(s + at, end - at), nh = body - at;
    ml_type(s + at, nh, type, sizeof type, all, sizeof all);
    if (ml_begins(type, "multipart/") && deep < ML_DEEP && ml_param(all, "boundary", t, sizeof t, &u) && t[0]) {
        int from[ML_KIDS], to[ML_KIDS], n = ml_split(s, body, end, t, from, to, ML_KIDS);
        int best = -1, score = -1;
        for (int i = 0; i < n && ml_is(type, "multipart/alternative"); i++) {   /* the same thing said several ways */
            char kt[48], ka[1000];
            int kh = ml_head_end(s + from[i], to[i] - from[i]), sc;
            ml_type(s + from[i], kh, kt, sizeof kt, ka, sizeof ka);
            bool words = false;
            for (int k = from[i] + kh; k < to[i] && !words; k++)
                words = (uint8_t)s[k] > 32;
            sc = !words ? 0 : ml_is(kt, "text/plain") ? 4 : ml_is(kt, "text/html") ? 3 : ml_begins(kt, "multipart/") ? 2 : 1;
            if (sc > score)
                score = sc, best = i;
        }
        for (int i = 0; i < n; i++)
            if (best < 0 || i == best)
                ml_part(v, s, from[i], to[i], deep + 1);
        return;
    }
    char disp[200];
    ml_header(s + at, nh, "Content-Disposition", disp, sizeof disp);
    int enc = ml_encoding(s + at, nh);
    bool text = ml_is(type, "text/plain") || ml_is(type, "text/html");
    if (text && !ml_begins(disp, "attachment")) {
        ml_param(all, "charset", t, sizeof t, &u);
        int cs = ml_charset(t), n = ml_unpack(s + body, end - body, enc);
        bool html = ml_is(type, "text/html");
        if (!html && ml_param(all, "format", t, sizeof t, &u) && ml_is(t, "flowed")) {
            ml_param(all, "delsp", t, sizeof t, &u);
            n = ml_unflow(s + body, n, ml_is(t, "yes"));
        }
        static char piece[4096];
        if (v->n && !v->full)
            ml_put(v, '\n'), ml_put(v, '\n');
        int from = v->n;
        if (html) {                     /* a tag must not be cut, so this one is made whole first */
            int k = 0;
            for (int i = 0; i < n;) {
                int m = MIN(n - i, 1000);
                while (cs == CS_UTF8 && i + m < n && m > 990 && ((uint8_t)s[body + i + m] & 0xc0) == 0x80)
                    m--;
                int r = ml_roman(piece, sizeof piece, (uint8_t *)s + body + i, m, cs);
                r = MIN(r, i + m - k);  /* never past what has been read */
                memcpy(s + body + k, piece, (size_t)r);
                k += r;
                i += m;
            }
            ml_html(v, s + body, k);
        } else {
            for (int i = 0; i < n;) {   /* a line at a time, so that no link is cut */
                int m = 0;
                while (i + m < n && m < 1000 && s[body + i + m] != '\n')
                    m++;
                if (i + m < n && s[body + i + m] == '\n')
                    m++;
                while (cs == CS_UTF8 && i + m < n && m > 990 && ((uint8_t)s[body + i + m] & 0xc0) == 0x80)
                    m--;
                ml_plain(v, piece, ml_roman(piece, sizeof piece, (uint8_t *)s + body + i, m, cs));
                i += m;
            }
        }
        while (v->n > from && (v->text[v->n - 1] == '\n' || v->text[v->n - 1] == ' '))
            v->n--;
        return;
    }
    if (v->files < ML_FILES) {
        struct ml_file *f = &v->file[v->files++];
        f->at = body;
        f->n = end - body;
        f->enc = enc;
        f->size = enc == ML_BASE64 ? (int)((int64_t)f->n * 73 / 100) : f->n;    /* near enough: lines of 76 and their ends */
        ml_copy(f->type, sizeof f->type, type, (int)strlen(type));
        ml_file_name(s + at, nh, type, f->name, sizeof f->name);
    }
}
static void ml_read(struct ml_view *v, char *text, int cap, char *msg, int n)
{
    v->text = text;
    v->cap = cap;
    v->n = v->files = v->links = v->nlink = 0;
    v->full = false;
    ml_part(v, msg, 0, n, 0);
    v->text[v->n] = 0;
}

/* ---- a message, for sending ---- */
struct ml_send { const char *name, *data; int n; };     /* a file to go with it */
struct ml_letter {
    const char *name, *from, *to, *cc, *subject, *body, *reply, *refs;  /* Mac Roman; reply, refs: ids as they came */
    const char *date, *id;
    const struct ml_send *file;
    int files;
};
struct ml_out { char *p; int n, cap; bool full; };
static void ml_out(struct ml_out *o, const char *s, int n)
{
    if (o->full || o->n + n >= o->cap) {
        o->full = true;
        return;
    }
    memcpy(o->p + o->n, s, (size_t)n);
    o->n += n;
}
static void ml_say(struct ml_out *o, const char *s) { ml_out(o, s, (int)strlen(s)); }
/* Words in a header. Other letters go as =?utf-8?B?...?=, 40 bytes of them to a word. */
static void ml_out_words(struct ml_out *o, const char *s, bool quote)
{
    bool odd = false;
    int n = (int)strlen(s);
    for (int i = 0; i < n; i++)
        odd = odd || (uint8_t)s[i] > 126 || (uint8_t)s[i] < 32 || (s[i] == '=' && s[i + 1] == '?');
    if (!odd && (!quote || !n)) {       /* lines are folded at blanks, near 70 letters */
        int col = 20;
        for (int i = 0; i < n; i++) {
            if (s[i] == ' ' && col > 66 && i + 1 < n && s[i + 1] != ' ')
                ml_say(o, "\r\n"), col = 0;
            ml_out(o, s + i, 1);
            col++;
        }
        return;
    }
    if (!odd) {
        ml_say(o, "\"");
        for (int i = 0; i < n; i++) {
            if (s[i] == '"' || s[i] == '\\')
                ml_say(o, "\\");
            ml_out(o, s + i, 1);
        }
        ml_say(o, "\"");
        return;
    }
    for (int i = 0; i < n;) {
        char u[48], b[80];
        int k = 0;
        while (i < n && k <= 40) {
            uint8_t c = (uint8_t)s[i++];
            k += tk_put_utf8(u + k, c < 32 ? ' ' : c < 128 ? c : tk_roman[c - 128]);
        }
        ml_base64(b, sizeof b, (uint8_t *)u, k, false);
        ml_say(o, "=?utf-8?B?");
        ml_say(o, b);
        ml_say(o, i < n ? "?=\r\n " : "?=");
    }
}
static void ml_out_people(struct ml_out *o, const char *field, const char *s)
{
    char name[100], addr[210];
    int at = 0;
    bool first = true;
    while (ml_person_raw(s, &at, name, sizeof name, addr, sizeof addr)) {
        if (!ml_address_ok(addr))
            continue;
        ml_say(o, first ? field : ",\r\n ");
        first = false;
        if (name[0]) {
            ml_out_words(o, name, true);
            ml_say(o, " <");
            ml_say(o, addr);
            ml_say(o, ">");
        } else {
            ml_say(o, addr);
        }
    }
    if (!first)
        ml_say(o, "\r\n");
}
/* Quoted-printable, lines under 76, and never a full stop or "From " at the
 * start of one: nothing on the way has to change it. */
static void ml_out_qp(struct ml_out *o, const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    int col = 0;
    for (int i = 0; s[i]; i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == '\n') {
            ml_say(o, "\r\n");
            col = 0;
            continue;
        }
        char u[4];
        int k = c == '\t' || c >= 32 ? tk_put_utf8(u, c < 128 ? c : tk_roman[c - 128]) : 0;
        if (col + k * 3 > 73) {
            ml_say(o, "=\r\n");
            col = 0;
        }
        for (int m = 0; m < k; m++) {
            uint8_t b = (uint8_t)u[m];
            bool end = !s[i + 1] || s[i + 1] == '\n';
            if (b > 126 || b == '=' || b < 32 || (b == ' ' && end) || (!col && (b == '.' || b == 'F'))) {
                ml_out(o, (char[3]){ '=', hex[b >> 4], hex[b & 15] }, 3);
                col += 3;
            } else {
                ml_out(o, (char *)&b, 1);
                col++;
            }
        }
    }
    if (col)
        ml_say(o, "\r\n");
}
static bool ml_id_ok(const char *s)     /* <...> ids and blanks, nothing else */
{
    if (s[0] != '<')
        return false;
    for (int i = 0; s[i]; i++)
        if ((uint8_t)s[i] < 32 || (uint8_t)s[i] > 126)
            return false;
    return true;
}
static int ml_write(char *p, int cap, const struct ml_letter *l)       /* its length; -1: too big */
{
    struct ml_out o = { p, 0, cap, false };
    char mark[64] = "";
    ml_say(&o, "Date: ");
    ml_say(&o, l->date);
    ml_say(&o, "\r\nFrom: ");
    if (l->name[0]) {
        ml_out_words(&o, l->name, true);
        ml_say(&o, " <");
        ml_say(&o, l->from);
        ml_say(&o, ">\r\n");
    } else {
        ml_say(&o, l->from);
        ml_say(&o, "\r\n");
    }
    ml_out_people(&o, "To: ", l->to);
    ml_out_people(&o, "Cc: ", l->cc);
    ml_say(&o, "Subject: ");
    ml_out_words(&o, l->subject, false);
    ml_say(&o, "\r\nMessage-ID: ");
    ml_say(&o, l->id);
    ml_say(&o, "\r\n");
    if (ml_id_ok(l->reply)) {
        ml_say(&o, "In-Reply-To: ");
        ml_say(&o, l->reply);
        ml_say(&o, "\r\nReferences: ");
        if (ml_id_ok(l->refs)) {        /* one to a line */
            for (const char *r = l->refs; *r; r++)
                if (*r != ' ')
                    ml_out(&o, r, 1);
                else if (r[1] && r[1] != ' ')
                    ml_say(&o, "\r\n ");
            ml_say(&o, "\r\n ");
        }
        ml_say(&o, l->reply);
        ml_say(&o, "\r\n");
    }
    ml_say(&o, "MIME-Version: 1.0\r\nX-Mailer: Letterbox (Ninefold)\r\n");
    if (l->files) {
        uint32_t h = 2166136261u;       /* a mark made of the id, which is ours alone */
        for (const char *c = l->id; *c; c++)
            h = (h ^ (uint8_t)*c) * 16777619u;
        ksnprintf(mark, sizeof mark, "=_letterbox_%08x%08x", h, h * 2654435761u);      /* "=_" can't be in base64 or QP */
        ml_say(&o, "Content-Type: multipart/mixed; boundary=\"");
        ml_say(&o, mark);
        ml_say(&o, "\"\r\n\r\n--");
        ml_say(&o, mark);
        ml_say(&o, "\r\n");
    }
    ml_say(&o, "Content-Type: text/plain; charset=utf-8\r\nContent-Transfer-Encoding: quoted-printable\r\n\r\n");
    ml_out_qp(&o, l->body);
    for (int i = 0; i < l->files; i++) {
        ml_say(&o, "\r\n--");
        ml_say(&o, mark);
        ml_say(&o, "\r\nContent-Type: application/octet-stream\r\nContent-Transfer-Encoding: base64\r\nContent-Disposition: attachment;\r\n filename");
        const char *nm = l->file[i].name;
        bool odd = false;
        for (const char *c = nm; *c; c++)
            odd = odd || (uint8_t)*c > 126 || (uint8_t)*c < 32 || *c == '"' || *c == '\\' || *c == '%';
        if (odd) {
            char u[300], h[4];
            int k = ml_to_utf8(u, sizeof u, nm, (int)strlen(nm));
            ml_say(&o, "*=utf-8''");
            for (int m = 0; m < k; m++) {
                uint8_t b = (uint8_t)u[m];
                bool safe = (b >= '0' && b <= '9') || (ml_lower(b) >= 'a' && ml_lower(b) <= 'z') || b == '.' || b == '-' || b == '_';
                ksnprintf(h, sizeof h, safe ? "%c" : "%%%02X", b);
                ml_say(&o, h);
            }
        } else {
            ml_say(&o, "=\"");
            ml_say(&o, nm);
            ml_say(&o, "\"");
        }
        ml_say(&o, "\r\n\r\n");
        int k = o.full ? -1 : ml_base64(o.p + o.n, o.cap - o.n, (const uint8_t *)l->file[i].data, l->file[i].n, true);
        if (k < 0)
            return -1;
        o.n += k;
    }
    if (l->files) {
        ml_say(&o, "\r\n--");
        ml_say(&o, mark);
        ml_say(&o, "--\r\n");
    }
    return o.full ? -1 : o.n;
}
