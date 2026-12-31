#pragma once
/*
 * Earshot - the parts without a screen (original code; docs/EARSHOT.md):
 * what the two directories of podcasts answer, a show's address made
 * comparable, and speech played faster without its pitch going up.
 * tests/host/test_earshot.c runs all of it on a PC. Integers only.
 * Included after apps/browser/core.c and apps/paperround/feed.h.
 */

/* ---- a directory's answer (JSON) ---- */
struct pod_found { char title[100], author[80], text[400], url[600], art[600]; int fans; };
typedef void (*pod_take)(void *ctx, const struct pod_found *f);

/* The string whose opening quote is at s[i]: into out as UTF-8, and where it ends. */
static int pod_string(const char *s, int n, int i, char *out, int cap)
{
    int o = 0;
    uint32_t high = 0;
    for (i++; i < n && s[i] != '"'; i++) {
        uint32_t c = (uint8_t)s[i];
        if (c == '\\' && i + 1 < n) {
            c = (uint8_t)s[++i];
            if (c == 'u' && i + 4 < n) {
                c = 0;
                for (int k = 1; k <= 4; k++) {
                    char d = bw_lower(s[i + k]);
                    c = c << 4 | (uint32_t)(bw_digit(d) ? d - '0' : d >= 'a' && d <= 'f' ? d - 'a' + 10 : 0);
                }
                i += 4;
                if (c >= 0xd800 && c < 0xdc00) {
                    high = c;
                    continue;
                }
                if (c >= 0xdc00 && c < 0xe000)
                    c = high ? 0x10000 + ((high - 0xd800) << 10) + c - 0xdc00 : '?';
                high = 0;
                if (c && o + 5 < cap)
                    o += pr_utf8(out + o, c);
                continue;
            }
            c = c == 'n' || c == 'r' || c == 't' ? ' ' : c == 'b' || c == 'f' ? 0 : c;
        }
        if (c && o + 5 < cap)
            out[o++] = (char)c;
    }
    out[MIN(o, MAX(cap - 1, 0))] = 0;
    return MIN(i + 1, n);
}
/* Every show in it: an object `deep` braces down. How many, or -1: that isn't an answer. */
static int pod_search(const char *s, int n, int deep, pod_take take, void *ctx)
{
    static struct pod_found f;
    static char v[4096], small[600], big[600];
    char key[40] = "";
    int d = 0, got = 0, i = 0;
    while (i < n && (bw_space(s[i]) || (uint8_t)s[i] >= 0x80))
        i++;
    if (i >= n || (s[i] != '[' && s[i] != '{'))
        return -1;
    memset(&f, 0, sizeof f);
    small[0] = big[0] = 0;
    while (i < n) {
        char c = s[i];
        if (c == '{') {
            if (++d == deep)
                memset(&f, 0, sizeof f), small[0] = big[0] = 0;
            key[0] = 0;
            i++;
        } else if (c == '}') {
            if (d-- == deep) {
                bw_copy(f.art, sizeof f.art, big[0] ? big : small, -1);
                if (f.url[0] && f.title[0])
                    take(ctx, &f), got++;
            }
            key[0] = 0;
            i++;
        } else if (c == '"') {
            i = pod_string(s, n, i, v, sizeof v);
            int k = i;
            while (k < n && bw_space(s[k]))
                k++;
            if (k < n && s[k] == ':') {
                bw_copy(key, sizeof key, v, -1);
                i = k + 1;
                continue;
            }
            if (d == deep) {
                int m = (int)strlen(v);
                if (!strcmp(key, deep == 1 ? "url" : "xmlURL"))   /* (gpodder.net's word for it, and fyyd's) */
                    pr_address("http://localhost/", v, f.url, sizeof f.url);
                else if (!strcmp(key, "title"))
                    pr_plain(v, m, f.title, sizeof f.title);
                else if (!strcmp(key, "author"))
                    pr_plain(v, m, f.author, sizeof f.author);
                else if (!strcmp(key, "description"))
                    pr_plain(v, m, f.text, sizeof f.text);
                else if (!strcmp(key, "logo_url") || !strcmp(key, "imgURL"))
                    pr_address("http://localhost/", v, big, sizeof big);
                else if (!strcmp(key, "scaled_logo_url") || !strcmp(key, "smallImageURL"))
                    pr_address("http://localhost/", v, small, sizeof small);
            }
            key[0] = 0;
        } else {
            if (bw_digit(c) && d == deep && !strcmp(key, "subscribers")) {
                int k = 0;
                for (; i < n && bw_digit(s[i]); i++)
                    k = MIN(k, 10000000) * 10 + s[i] - '0';
                f.fans = k;
                key[0] = 0;
                continue;
            }
            if (c == ',')
                key[0] = 0;
            i++;
        }
    }
    return got;
}
/* Are these the same feed? The scheme, "www." and a last "/" say nothing. */
static const char *pod_bare(const char *u)
{
    if (bw_starts(u, strlen(u), "http"))
        for (const char *p = u; *p; p++)
            if (p[0] == '/' && p[1] == '/') {
                u = p + 2;
                break;
            }
    return bw_starts(u, strlen(u), "www.") ? u + 4 : u;
}
static bool pod_same(const char *a, const char *b)
{
    a = pod_bare(a), b = pod_bare(b);
    size_t n = strlen(a), m = strlen(b);
    n -= n && a[n - 1] == '/', m -= m && b[m - 1] == '/';
    for (size_t i = 0; i < n && n == m; i++)
        if (bw_lower(a[i]) != bw_lower(b[i]))
            return false;
    return n == m;
}
/* The words typed, as part of an address. */
static void pod_query(char *out, int cap, const char *roman)
{
    int o = 0;
    for (; *roman && o + 13 < cap; roman++) {
        uint8_t c = (uint8_t)*roman;
        char u[4];
        int k = c < 0x80 ? (u[0] = (char)c, 1) : pr_utf8(u, tk_roman[c - 0x80]);
        for (int i = 0; i < k; i++) {
            uint8_t b = (uint8_t)u[i];
            if (b == ' ')
                out[o++] = '+';
            else if (bw_alpha((char)b) || bw_digit((char)b) || b == '-')
                out[o++] = (char)b;
            else
                out[o++] = '%', out[o++] = "0123456789ABCDEF"[b >> 4], out[o++] = "0123456789ABCDEF"[b & 15];
        }
    }
    out[o] = 0;
}

/* ---- faster, at the same pitch ----
 * Pieces of 40 ms are laid one after another, each begun a little further
 * on in the sound than the last one ended, at the place (within 15 ms)
 * where the two run most alike, and faded into each other over 8 ms. */
enum { ST_MOST = 48000 * 8 / 1000 };
struct stretch { int rate, frac; bool going; int16_t tail[ST_MOST * 2]; };
static int st_ov(int rate) { return rate * 8 / 1000 & ~3; }
static int st_seek(int rate) { return rate * 15 / 1000; }
static int st_seq(int rate) { return rate * 40 / 1000; }
static int st_makes(int rate) { return st_seq(rate) - st_ov(rate); }                    /* frames made by one step */
static int st_wants(int rate, int percent) { return MAX(st_seek(rate) + st_seq(rate), st_makes(rate) * percent / 100 + 1); }
static void st_start(struct stretch *st, int rate) { st->rate = rate, st->frac = 0, st->going = false; }
static int64_t st_like(const struct stretch *st, const int16_t *in, int ov, int step)   /* how alike, for its loudness */
{
    int64_t same = 0, loud = 1;
    for (int i = 0; i < ov; i += step) {
        int a = (st->tail[i * 2] + st->tail[i * 2 + 1]) / 2, b = (in[i * 2] + in[i * 2 + 1]) / 2;
        same += a * b;
        loud += b * b;
    }
    /* same / sqrt(loud), squared, with its sign; kept within 64 bits */
    same >>= 8, loud >>= 12;
    return (same < 0 ? -1 : 1) * ((same >> 4) * (same >> 4) / (loud + 1));
}
/* `in` holds at least st_wants frames: st_makes frames in out; the answer is how many of `in` are done with. */
static int st_step(struct stretch *st, const int16_t *in, int percent, int16_t *out)
{
    int ov = st_ov(st->rate), seq = st_seq(st->rate), seek = st_seek(st->rate), best = 0;
    if (st->going) {
        int64_t most = INT64_MIN;
        for (int o = 0; o < seek; o += 4) {
            int64_t k = st_like(st, in + o * 2, ov, 4);
            if (k > most)
                most = k, best = o;
        }
        int about = best;
        most = INT64_MIN;
        for (int o = MAX(about - 3, 0); o <= MIN(about + 3, seek - 1); o++) {
            int64_t k = st_like(st, in + o * 2, ov, 1);
            if (k > most)
                most = k, best = o;
        }
    }
    const int16_t *p = in + best * 2;
    for (int i = 0; i < ov; i++)
        for (int c = 0; c < 2; c++)
            out[i * 2 + c] = st->going ? (int16_t)((st->tail[i * 2 + c] * (ov - i) + p[i * 2 + c] * i) / ov) : p[i * 2 + c];
    memcpy(out + ov * 2, p + ov * 2, (size_t)(seq - 2 * ov) * 4);
    memcpy(st->tail, p + (seq - ov) * 2, (size_t)ov * 4);
    st->going = true;
    int far = st_makes(st->rate) * percent + st->frac;
    st->frac = far % 100;
    return far / 100;
}
