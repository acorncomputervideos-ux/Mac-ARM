#pragma once
/*
 * Papers as files of the start-up disk ("/boot/papers"), for looking at
 * Paper Round in an emulator without a network: a build with
 * -DPAPER_PRETEND, never the one on the card. An address's file is its
 * letters and digits with "-" between, the scheme left out. The calls of
 * apps/browser/fetch.h, a little at a time.
 */
enum { F_IDLE, F_LOOK, F_JOIN, F_SEND, F_HEAD, F_BODY, F_DONE, F_FAILED };
#define F_BUSY(f) ((f)->state >= F_LOOK && (f)->state <= F_BODY)
struct fetch {
    int state;
    char url[BW_URL_MAX];
    struct bw_http h;
    bool (*headed)(struct fetch *f);
    bool (*take)(struct fetch *f, const char *d, int n);
    void *owner;
    uint32_t got, since;
    bool cut, fresh;
    char why[200], head[8];
    const char *extra;
    int conn, head_n;
    int16_t ref;
};
#define NetGetInfo(i) ((i)->ready = true)
static void fetch_stop(struct fetch *f)
{
    if (F_BUSY(f) && f->ref)
        FSClose(f->ref);
    f->ref = 0;
    f->state = F_IDLE;
}
static void fetch_ready(struct fetch *f, const char *url, const char *post, const char *accept)
{
    (void)post, (void)accept;
    fetch_stop(f);
    ksnprintf(f->url, sizeof f->url, "%s", url);
    f->why[0] = 0;
}
static void fetch_ask(struct fetch *f)
{
    f->got = 0;
    f->cut = false;
    f->since = TickCount();
    f->state = F_LOOK;
}
static void fetch_step(struct fetch *f)
{
    static char buf[16384];
    if (f->state == F_LOOK) {
        if (TickCount() - f->since < 40)
            return;
        FSSpec s;
        char path[90] = "/boot/papers/";
        int32_t len = 0;
        int n = (int)strlen(path);
        const char *p = f->url;
        while (*p && *p != '/')
            p++;
        for (p += *p ? 2 : 0; *p && n < 60; p++)
            if (bw_alpha(*p) || bw_digit(*p))
                path[n++] = bw_lower(*p);
            else if (path[n - 1] != '-' && path[n - 1] != '/')
                path[n++] = '-';
        path[n - (path[n - 1] == '-')] = 0;
        memset(&f->h, 0, sizeof f->h);
        f->h.status = 200;
        if (NFPathToSpec(path, &s) || FSpOpenDF(&s, fsRdPerm, &f->ref))
            f->h.status = 404, f->ref = 0, kprintf("papers: no %s\n", path);
        else
            GetEOF(f->ref, &len);
        f->h.length = len;
        f->state = F_BODY;
        if (!f->headed(f))
            fetch_stop(f);
        else if (!len)
            f->state = F_DONE;
        return;
    }
    int32_t n = sizeof buf;
    OSErr e = FSRead(f->ref, &n, buf);
    f->got += (uint32_t)n;
    if (n && !f->take(f, buf, n))
        e = eofErr, f->cut = true;
    if (e || (long)f->got == f->h.length) {
        FSClose(f->ref);
        f->ref = 0;
        f->state = F_DONE;
    }
}
