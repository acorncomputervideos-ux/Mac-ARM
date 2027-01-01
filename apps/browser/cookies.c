/*
 * Ninefold Navigator - cookies (original code): the small notes a site asks the
 * browser to keep and send back, which is how it knows who is signed in.
 * Written from RFC 6265 and what browsers do since: a cookie goes back
 * only to the site it is from, a secure one only over a secure connection,
 * and pictures and style sheets from other sites neither leave nor see any.
 * No Ninefold calls: tests/host/test_browser.c runs it on a PC. Times are
 * seconds since 1970.
 */
struct cookie {
    char name[128], value[2048], domain[128], path[128];
    int64_t until;              /* 0: until the browser quits */
    uint32_t used;
    bool only_host;             /* not for hosts below its domain */
    bool secure, strict;        /* strict: not when coming from another site */
    bool unseen;                /* not for the page's scripts */
    bool secret;                /* a private tab's: never kept, never mixed with the others */
};
#define MAX_COOKIES 150
static struct cookie cookies[MAX_COOKIES];
static int ncookies;
static uint32_t cookie_clock;
static bool cookies_changed;
enum { COOKIES_KEEP, COOKIES_UNTIL_QUIT, COOKIES_NONE };
static int cookie_rule = COOKIES_KEEP;
static bool for_script;         /* it is a script that sets or reads them */
static bool for_secret;         /* it is for a private tab */

static bool ip_host(const char *h)
{
    for (; *h; h++)
        if (!bw_digit(*h) && *h != '.' && *h != ':' && *h != '[')
            return false;
    return true;
}

/* The part of a host's name that someone owns: "example.co.uk" of
 * "www.example.co.uk". There is a list of every ending that is shared; this
 * goes by their shape instead, and takes too much for shared, not too little. */
static const char *site_of(const char *host)
{
    const char *dots[3] = { NULL, NULL, NULL }, *end = host + strlen(host);
    if (ip_host(host))
        return host;
    for (const char *p = end; p > host && !dots[2];)
        if (*--p == '.')
            dots[!dots[0] ? 0 : !dots[1] ? 1 : 2] = p;
    if (!dots[1])
        return host;
    int last = (int)(end - dots[0]) - 1, second = (int)(dots[0] - dots[1]) - 1;
    bool shared = (last == 2 && second <= 3) || bw_eq(dots[1], ".github.io") || bw_eq(dots[1], ".gitlab.io") || bw_eq(dots[1], ".pages.dev") ||
                  bw_eq(dots[1], ".vercel.app") || bw_eq(dots[1], ".netlify.app") || bw_eq(dots[1], ".blogspot.com") || bw_eq(dots[1], ".herokuapp.com") ||
                  bw_eq(dots[1], ".neocities.org");
    return !shared ? dots[1] + 1 : dots[2] ? dots[2] + 1 : host;
}

static bool same_site(const char *a, const char *b) { return bw_eq(site_of(a), site_of(b)); }

/* Is `host` the domain, or below it? */
static bool in_domain(const char *host, const char *domain)
{
    int h = (int)strlen(host), d = (int)strlen(domain);
    return h >= d && bw_eq(host + h - d, domain) && (h == d || (host[h - d - 1] == '.' && !ip_host(host)));
}

static bool in_path(const char *path, const char *of)
{
    int n = (int)strlen(of);
    return (int)strlen(path) >= n && !memcmp(path, of, (size_t)n) && (of[n - 1] == '/' || !path[n] || path[n] == '/' || path[n] == '?');
}

/* "Wed, 21 Oct 2026 07:28:00 GMT", with dashes or not. 0: it makes no sense. */
static int64_t cookie_date(const char *s, int n)
{
    static const char months[] = "janfebmaraprmayjunjulaugsepoctnovdec";
    int day = 0, mon = 0, year = -1, t[3] = { -1, 0, 0 };
    for (int i = 0; i < n;) {
        if (bw_digit(s[i])) {
            int v = 0, from = i;
            while (i < n && bw_digit(s[i]) && i - from < 5)
                v = v * 10 + s[i++] - '0';
            if (i < n && s[i] == ':' && t[0] < 0) {
                t[0] = v;
                for (int k = 1; k < 3 && i < n && s[i] == ':'; k++)
                    for (i++; i < n && bw_digit(s[i]) && t[k] < 100; i++)
                        t[k] = t[k] * 10 + s[i] - '0';
            } else if (!day && i - from <= 2) {
                day = v;
            } else if (year < 0) {
                year = i - from <= 2 ? v + (v < 70 ? 2000 : 1900) : v;
            }
        } else if (bw_alpha(s[i])) {
            for (int m = 0; m < 12 && !mon && i + 3 <= n; m++) {
                char w[4] = { months[m * 3], months[m * 3 + 1], months[m * 3 + 2], 0 };
                if (bw_starts(s + i, 3, w))
                    mon = m + 1;
            }
            while (i < n && bw_alpha(s[i]))
                i++;
        } else {
            i++;
        }
    }
    if (day < 1 || day > 31 || !mon || year < 1601 || year > 9999 || t[0] > 23 || t[1] > 59 || t[2] > 60)
        return 0;
    int64_t y = year - (mon <= 2), era = y / 400, yoe = y - era * 400;         /* days since 1970 */
    int64_t doy = (153 * (mon + (mon > 2 ? -3 : 9)) + 2) / 5 + day - 1, days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    int64_t at = days * 86400 + (t[0] < 0 ? 0 : t[0]) * 3600 + t[1] * 60 + t[2];
    return at > 0 ? at : 1;
}

static void drop_cookie(int i)
{
    cookies_changed = cookies_changed || (cookies[i].until && !cookies[i].secret);
    memmove(&cookies[i], &cookies[i + 1], sizeof cookies[0] * (size_t)(ncookies - i - 1));
    ncookies--;
}

/* The server at u says "Set-Cookie: s[0..n)". */
static void cookie_set(const struct bw_url *u, const char *s, int n, int64_t now)
{
    static struct cookie c;
    if (cookie_rule == COOKIES_NONE)
        return;
    memset(&c, 0, sizeof c);
    bool https = bw_eq(u->scheme, "https"), gone = false, aged = false;
    for (int i = 0, first = 1; i <= n; first = 0) {
        int e = i, eq;
        while (e < n && s[e] != ';')
            e++;
        for (eq = i; eq < e && s[eq] != '='; eq++)
            ;
        int a = i, b = eq, v = eq < e ? eq + 1 : e, w = e;
        while (a < b && bw_space(s[a]))
            a++;
        while (b > a && bw_space(s[b - 1]))
            b--;
        while (v < w && bw_space(s[v]))
            v++;
        while (w > v && bw_space(s[w - 1]))
            w--;
        const char *name = s + a, *val = s + v;
        int nl = b - a, vl = w - v;
        i = e + 1;
        if (first) {
            if (eq >= e || !nl || nl >= (int)sizeof c.name || vl >= (int)sizeof c.value)
                return;                         /* (half of one would be no use) */
            bw_copy(c.name, sizeof c.name, name, nl);
            bw_copy(c.value, sizeof c.value, val, vl);
            for (int k = 0; k < nl + vl; k++)
                if ((uint8_t)(k < nl ? name[k] : val[k - nl]) < ' ')
                    return;
        } else if (css_is(name, nl, "domain") && vl) {
            if (val[0] == '.')
                val++, vl--;
            if (vl <= 0 || vl >= (int)sizeof c.domain)
                return;
            bw_copy(c.domain, sizeof c.domain, val, vl);
        } else if (css_is(name, nl, "path") && vl && val[0] == '/') {
            if (vl >= (int)sizeof c.path)
                return;
            bw_copy(c.path, sizeof c.path, val, vl);
        } else if (css_is(name, nl, "secure")) {
            c.secure = true;
        } else if (css_is(name, nl, "httponly")) {
            c.unseen = true;
        } else if (css_is(name, nl, "samesite")) {
            c.strict = css_is(val, vl, "strict");
        } else if (css_is(name, nl, "max-age")) {
            int64_t age = 0;
            bool neg = vl && val[0] == '-';
            for (int k = 0; k < vl && bw_digit(val[k]) && age < 400000000; k++)
                age = age * 10 + val[k] - '0';
            aged = true;
            gone = neg || !age;
            c.until = now + age;
        } else if (css_is(name, nl, "expires") && !aged) {
            c.until = cookie_date(val, vl);
            gone = c.until && c.until <= now;
        }
    }
    if ((c.secure && !https) || (for_script && c.unseen))
        return;
    if (bw_starts(c.name, strlen(c.name), "__secure-") && !c.secure)
        return;
    if (bw_starts(c.name, strlen(c.name), "__host-") && (!c.secure || c.domain[0] || strcmp(c.path, "/")))
        return;
    if (c.domain[0]) {
        /* its own or one above, but not one that others share */
        if (!in_domain(u->host, c.domain) || (!bw_eq(c.domain, u->host) && strlen(c.domain) < strlen(site_of(u->host))))
            return;
    } else {
        bw_copy(c.domain, sizeof c.domain, u->host, -1);
        c.only_host = true;
    }
    if (!c.path[0]) {                           /* the folder it was asked for in */
        int k = 0, slash = 0;
        for (; u->path[k] && u->path[k] != '?'; k++)
            if (u->path[k] == '/')
                slash = k;
        bw_copy(c.path, sizeof c.path, u->path, slash ? slash : 1);
    }
    c.used = ++cookie_clock;
    int at = -1;
    for (int i = 0; i < ncookies && at < 0; i++)
        if (cookies[i].secret == for_secret && !strcmp(cookies[i].name, c.name) && bw_eq(cookies[i].domain, c.domain) && !strcmp(cookies[i].path, c.path))
            at = i;
    if (at >= 0 && ((cookies[at].secure && !https) || (for_script && cookies[at].unseen)))
        return;                                 /* someone in between may not change it */
    if (gone) {
        if (at >= 0)
            drop_cookie(at);
        return;
    }
    if (at < 0) {
        int same = 0, old = -1, oldest = 0;
        for (int i = 0; i < ncookies; i++) {
            if (bw_eq(cookies[i].domain, c.domain)) {
                same++;
                if (old < 0 || cookies[i].used < cookies[old].used)
                    old = i;
            }
            if (cookies[i].used < cookies[oldest].used)
                oldest = i;
        }
        if (same >= 40)
            drop_cookie(old);                   /* no site pushes out all the others' */
        else if (ncookies == MAX_COOKIES)
            drop_cookie(oldest);
        at = ncookies++;
    }
    c.secret = for_secret;
    cookies_changed = cookies_changed || (!c.secret && (c.until || cookies[at].until));
    cookies[at] = c;
}

/* What to send to u: "a=1; b=2" in out; its length. cross: another site's
 * page leads there. */
static int cookies_for(const struct bw_url *u, bool cross, int64_t now, char *out, int cap)
{
    int n = 0;
    bool https = bw_eq(u->scheme, "https");
    out[0] = 0;
    for (int i = ncookies - 1; i >= 0; i--)
        if (cookies[i].until && cookies[i].until <= now)
            drop_cookie(i);
    for (int len = (int)sizeof cookies[0].path; len > 0; len--)         /* the longest paths first */
        for (int i = 0; i < ncookies; i++) {
            struct cookie *c = &cookies[i];
            if ((int)strlen(c->path) != len || c->secret != for_secret || (c->secure && !https) || (c->strict && cross) || (for_script && c->unseen) || !in_path(u->path, c->path) ||
                !(c->only_host ? bw_eq(u->host, c->domain) : in_domain(u->host, c->domain)))
                continue;
            int k = (int)(strlen(c->name) + strlen(c->value)) + 3;
            if (n + k >= cap)
                continue;
            if (n)
                bw_cat(out, cap, "; ", 2);
            bw_cat(out, cap, c->name, -1);
            bw_cat(out, cap, "=", 1);
            bw_cat(out, cap, c->value, -1);
            n = (int)strlen(out);
            c->used = ++cookie_clock;
        }
    return n;
}
