#pragma once
/*
 * The shop's shelf as a folder of the start-up disk ("/boot/shelf"), for
 * looking at Corner Shop in an emulator without a network: a build with
 * -DSHOP_PRETEND, never the one on the card. The calls of
 * apps/browser/fetch.h, a little at a time. A file "slow" there makes it slower.
 */
enum { F_IDLE, F_LOOK, F_JOIN, F_SEND, F_HEAD, F_BODY, F_DONE, F_FAILED };
#define F_BUSY(f) ((f)->state >= F_LOOK && (f)->state <= F_BODY)
#define FETCH_HEAD_MAX 24576
struct fetch {
    int state;
    char url[BW_URL_MAX];
    struct bw_http h;
    bool (*headed)(struct fetch *f);
    bool (*take)(struct fetch *f, const char *d, int n);
    uint32_t got, since;
    bool cut, fresh;
    char why[200];
    int conn;
    int16_t ref;
};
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
    static char buf[65536];
    if (f->state == F_LOOK) {
        if (TickCount() - f->since < 10)
            return;
        const char *p = f->url, *at = NULL;
        for (; *p; p++)
            if (p[0] == '/' && p[1] == 'm' && p[2] == 'a' && p[3] == 'i' && p[4] == 'n' && p[5] == '/')
                at = p + 6;
        FSSpec s;
        char path[300];
        int32_t len = 0;
        ksnprintf(path, sizeof path, "/boot/shelf/%s", at ? at : "none");
        memset(&f->h, 0, sizeof f->h);
        f->h.status = 200;
        if (NFPathToSpec(path, &s) || FSpOpenDF(&s, fsRdPerm, &f->ref))
            f->h.status = 404, f->ref = 0;
        else
            GetEOF(f->ref, &len);
        f->h.length = len;
        f->state = F_BODY;
        if (!f->headed(f))
            fetch_stop(f);
        return;
    }
    int32_t n = f->h.length > 200000 ? 65536 : 16384;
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
