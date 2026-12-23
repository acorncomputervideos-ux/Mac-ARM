#pragma once
/*
 * Bencoding, the notation of .torrent files, trackers and the DHT (BEP 3):
 * i42e, 4:text, l...e, d...e. Values are looked at where they lie, and
 * nothing is believed: every step stays within [p, e). Original code.
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

struct be { const uint8_t *p, *e; };    /* one value: from p up to e; p NULL: none */

static bool be_text(struct be v, const uint8_t **s, int *n)
{
    const uint8_t *p = v.p;
    int64_t k = 0;
    if (!p || p >= v.e || *p < '0' || *p > '9')
        return false;
    for (; p < v.e && *p >= '0' && *p <= '9'; p++)
        if ((k = k * 10 + *p - '0') > 0x7fffffff)
            return false;
    if (p >= v.e || *p != ':' || k > v.e - p - 1)
        return false;
    *s = p + 1;
    *n = (int)k;
    return true;
}
static bool be_int(struct be v, int64_t *out)
{
    const uint8_t *p = v.p;
    bool neg = false;
    int64_t k = 0;
    if (!p || p >= v.e || *p++ != 'i')
        return false;
    if (p < v.e && *p == '-')
        neg = true, p++;
    const uint8_t *from = p;
    for (; p < v.e && *p >= '0' && *p <= '9'; p++) {
        if (k > (INT64_MAX - 9) / 10)
            return false;
        k = k * 10 + *p - '0';
    }
    if (p == from || p >= v.e || *p != 'e')
        return false;
    *out = neg ? -k : k;
    return true;
}
/* Where the value that starts at p ends; NULL if it isn't one. */
static const uint8_t *be_end(const uint8_t *p, const uint8_t *e, int deep)
{
    const uint8_t *s;
    int n;
    int64_t k;
    if (!p || p >= e || deep > 24)
        return NULL;
    if (*p == 'i') {
        if (!be_int((struct be){ p, e }, &k))
            return NULL;
        while (*p != 'e')
            p++;
        return p + 1;
    }
    if (*p == 'l' || *p == 'd') {
        bool dict = *p++ == 'd', key = true;
        while (p < e && *p != 'e') {
            if (dict && key && !(*p >= '0' && *p <= '9'))
                return NULL;
            p = be_end(p, e, deep + 1);
            if (!p)
                return NULL;
            key = !key;
        }
        return p < e && (!dict || key) ? p + 1 : NULL;
    }
    return be_text((struct be){ p, e }, &s, &n) ? s + n : NULL;
}
static struct be be_whole(const uint8_t *p, int n)      /* the value at the start of a message */
{
    const uint8_t *e = n > 0 ? be_end(p, p + n, 0) : NULL;
    return (struct be){ e ? p : NULL, e };
}
/* Going through a list or dictionary: v is the value before (or p NULL to begin). */
static bool be_next(struct be in, struct be *v)
{
    const uint8_t *p = v->p ? v->e : in.p + 1;
    if (!in.p || p >= in.e || *p == 'e')
        return false;
    const uint8_t *e = be_end(p, in.e, 0);
    *v = (struct be){ e ? p : NULL, e };
    return e != NULL;
}
static bool be_is(struct be v, char kind) { return v.p && *v.p == (uint8_t)kind; }
static struct be be_get(struct be dict, const char *key)
{
    struct be k = { NULL, NULL }, v;
    if (!be_is(dict, 'd'))
        return k;
    while (be_next(dict, &k)) {
        v = k;
        if (!be_next(dict, &v))
            break;
        const uint8_t *s;
        int n, i = 0;
        if (!be_text(k, &s, &n))
            break;
        while (i < n && key[i] && s[i] == (uint8_t)key[i])
            i++;
        if (i == n && !key[i])
            return v;
        k = v;
    }
    return (struct be){ NULL, NULL };
}
static bool be_get_int(struct be d, const char *key, int64_t *v) { return be_int(be_get(d, key), v); }
static bool be_get_text(struct be d, const char *key, const uint8_t **s, int *n) { return be_text(be_get(d, key), s, n); }
