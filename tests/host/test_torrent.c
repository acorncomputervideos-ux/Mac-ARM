/*
 * Magpie's engine (apps/magpie/torrent.h) and the system's store
 * (src/toolbox/nfstore.c) over this machine's sockets and files;
 * test_torrent.py runs it, with trackers and other people to talk to.
 *   test_torrent fuzz FILE.torrent          rubbish of all sorts
 *   test_torrent PORT FOLDER STATE SECONDS [option...]
 * Options: add FILE | magnet LINK | load (from STATE) | not N (file N isn't
 * wanted) | want N (once the rest is here) | peer PORT (+ 65536 for each
 * address after 127.0.0.1) | node PORT | down N,
 * up N (limits, bytes a second) | stay (don't end when all is here) |
 * nodht | half (stop, as if the power went, when half is here) | ratio N
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "types.h"
#include "errors.h"
#include "vfs.h"
#include "mutex.h"

void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return MIN(r, (int)n - 1);
}
void spin_lock(spinlock_t *l) { (void)l; }
void spin_unlock(spinlock_t *l) { (void)l; }
int proc_current(void) { return 0; }

/* ---- the card: a folder here ---- */
struct vfs_file { int fd; uint32_t size, pos; };
static char root[300];
static int64_t room = 1ll << 40;
static const char *where(const char *p) { static char b[1200]; snprintf(b, sizeof b, "%s%s", root, p); return b; }
int vfs_resolve(const char *p, struct vfs_volume **v, const char **rel) { (void)p; *v = NULL; *rel = NULL; return 0; }
int64_t vfs_free_bytes(struct vfs_volume *v) { (void)v; return room; }
int vfs_mkdir(const char *p) { return mkdir(where(p), 0755) ? E_IO : 0; }
int vfs_stat(const char *p, struct vfs_dirent *d)
{
    struct stat st;
    if (stat(where(p), &st))
        return E_NOENT;
    d->dir = S_ISDIR(st.st_mode);
    return 0;
}
struct vfs_file *vfs_open_random(const char *p, uint32_t size, bool make, int *err)
{
    int fd = open(where(p), O_RDWR | (make ? O_CREAT : 0), 0644);
    struct stat st;
    *err = E_NOENT;
    if (fd < 0)
        return NULL;
    fstat(fd, &st);
    if (st.st_size != size && (!make || st.st_size)) {
        *err = make ? E_EXIST : E_RANGE;
        close(fd);
        return NULL;
    }
    if (ftruncate(fd, size))
        return NULL;
    struct vfs_file *f = malloc(sizeof *f);
    *f = (struct vfs_file){ fd, size, 0 };
    *err = 0;
    return f;
}
int vfs_seek(struct vfs_file *f, uint64_t at) { f->pos = (uint32_t)at; return at > f->size ? E_RANGE : 0; }
int vfs_read(struct vfs_file *f, void *b, uint32_t n) { int r = (int)pread(f->fd, b, MIN(n, f->size - f->pos), f->pos); f->pos += (uint32_t)MAX(r, 0); return r; }
int vfs_write(struct vfs_file *f, const void *b, uint32_t n) { int r = n > f->size - f->pos ? E_RANGE : (int)pwrite(f->fd, b, n, f->pos); f->pos += (uint32_t)MAX(r, 0); return r; }
void vfs_close(struct vfs_file *f) { close(f->fd); free(f); }
#include "src/toolbox/nfstore.c"

/* ---- the network: this machine's ---- */
typedef struct NetInfo { bool ready; uint32_t ip; } NetInfo;
enum { kNetClosed = 0, kNetSynSent = 2, kNetEstablished = 4 };
static uint32_t TickCount(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 60 + ts.tv_nsec / 16666667);
}
static int opened;
static int quick(int fd) { fcntl(fd, F_SETFL, O_NONBLOCK); opened++; return fd; }
static struct sockaddr_in at(uint32_t ip, uint16_t port) { return (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(ip) }; }
static bool NetParseAddress(const char *s, uint32_t *ip) { return inet_pton(AF_INET, s, ip) == 1 ? (*ip = ntohl(*ip), true) : false; }
static int NetLookup(const char *s, uint32_t *ip)
{
    static int later;
    return ++later % 3 ? E_AGAIN : strcmp(s, "localhost") ? E_NOENT : (*ip = INADDR_LOOPBACK, 0);
}
static int NetTCPConnect(uint32_t ip, uint16_t port)
{
    struct sockaddr_in to = at(ip, port);
    int fd = quick(socket(AF_INET, SOCK_STREAM, 0));
    connect(fd, (struct sockaddr *)&to, sizeof to);
    return fd;
}
static int NetTCPState(int h)
{
    int e = 0;
    socklen_t n = sizeof e;
    struct sockaddr_in who;
    socklen_t m = sizeof who;
    getsockopt(h, SOL_SOCKET, SO_ERROR, &e, &n);
    return e ? kNetClosed : getpeername(h, (struct sockaddr *)&who, &m) ? kNetSynSent : kNetEstablished;
}
static int NetTCPListen(uint16_t port)
{
    struct sockaddr_in me = at(INADDR_LOOPBACK, port);
    int fd = quick(socket(AF_INET, SOCK_STREAM, 0)), one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (bind(fd, (struct sockaddr *)&me, sizeof me) || listen(fd, 16)) {
        close(fd);
        opened--;
        return E_BUSY;
    }
    return fd;
}
static int NetTCPAccept(int l) { int fd = accept(l, NULL, NULL); return fd < 0 ? E_AGAIN : quick(fd); }
static int NetTCPSend(int h, const void *d, int n) { ssize_t k = send(h, d, (size_t)MIN(n, 5000), MSG_NOSIGNAL); return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNRESET; }
static int NetTCPReceive(int h, void *b, int cap) { ssize_t k = recv(h, b, (size_t)MIN(cap, 16384), 0); return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNRESET; }
static void NetTCPAbort(int h) { close(h); opened--; }
static int NetTCPClose(int h) { NetTCPAbort(h); return 0; }
static bool NetTCPPeer(int h, uint32_t *ip, uint16_t *port)
{
    struct sockaddr_in who;
    socklen_t m = sizeof who;
    if (getpeername(h, (struct sockaddr *)&who, &m))
        return false;
    *ip = ntohl(who.sin_addr.s_addr);
    *port = ntohs(who.sin_port);
    return true;
}
static int NetUDPOpen(uint16_t port)
{
    struct sockaddr_in me = at(INADDR_LOOPBACK, port);
    int fd = quick(socket(AF_INET, SOCK_DGRAM, 0));
    return bind(fd, (struct sockaddr *)&me, sizeof me) ? (close(fd), opened--, E_BUSY) : fd;
}
static int NetUDPSend(int u, uint32_t ip, uint16_t port, const void *d, int n) { struct sockaddr_in to = at(ip, port); return (int)sendto(u, d, (size_t)n, 0, (struct sockaddr *)&to, sizeof to); }
static int NetUDPReceive(int u, void *b, int cap, uint32_t *ip, uint16_t *port)
{
    struct sockaddr_in who;
    socklen_t m = sizeof who;
    ssize_t k = recvfrom(u, b, (size_t)cap, 0, (struct sockaddr *)&who, &m);
    *ip = ntohl(who.sin_addr.s_addr);
    *port = ntohs(who.sin_port);
    return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNREFUSED;
}
static void NetUDPClose(int u) { close(u); opened--; }
static int NetTLSConnect(const char *h, uint16_t p) { (void)h, (void)p; return E_HOSTUNREACH; }
static int NetTLSState(int t) { (void)t; return E_NOTCONN; }
static int NetTLSSend(int t, const void *d, int n) { (void)t, (void)d, (void)n; return E_NOTCONN; }
static int NetTLSReceive(int t, void *b, int n) { (void)t, (void)b, (void)n; return E_NOTCONN; }
static void NetTLSClose(int t) { (void)t; }
static const char *NetTLSErrorText(int e) { (void)e; return "No secure connection"; }

static int64_t held_mem;                /* what the engine has allocated, to see that all of it is freed */
static void *tt_alloc(size_t n) { size_t *p = malloc(n + 16); *p = n; held_mem += (int64_t)n; return (char *)p + 16; }
static void tt_free(void *p) { if (p) { size_t *q = (size_t *)((char *)p - 16); held_mem -= (int64_t)*q; free(q); } }
static uint32_t seed = 1;
#include "apps/magpie/torrent.h"
static uint32_t tt_random(void) { return seed = seed * 1664525 + 1013904223, seed >> 8 ^ seed << 20; }
static void tt_rest(void) { usleep(500); }

static char *state_path;
static bool quiet;
static uint8_t *slurp(const char *path, int *n)
{
    FILE *f = fopen(path, "rb");
    *n = 0;
    if (!f)
        return NULL;
    uint8_t *b = malloc(16 << 20);
    *n = (int)fread(b, 1, 16 << 20, f);
    fclose(f);
    return b;
}
static void put(const char *ext, const void *b, int n)
{
    char p[400];
    snprintf(p, sizeof p, "%s%s", state_path, ext);
    FILE *f = fopen(p, "wb");
    fwrite(b, 1, (size_t)n, f);
    fclose(f);
}
static void save(int i)
{
    static uint8_t b[100000];
    int n = tt_save(i, b, sizeof b);
    if (!n)
        exit(4);
    put(".state", b, n);
}
static void tt_note(int t, int what)
{
    static const char *const n[] = { "", "changed", "info", "done" };
    if (what == N_INFO)
        put(".info", tts[t].info, tts[t].ninfo);
    if (what != N_SAVE && !quiet)
        printf("%s %d %s\n", n[what], t, tts[t].base);
}

static int fuzz(const char *path)
{
    int n;
    uint8_t *b = slurp(path, &n), *w = malloc((size_t)n + 64);
    int took = 0;
    strcpy(root, "/nonexistent");
    quiet = true;
    room = 0;                           /* nothing is to be made on this machine */
    tt_now = TickCount();
    for (int round = 0; round < 6000; round++) {
        int m = n;
        const char *why = NULL;
        memcpy(w, b, (size_t)n);
        for (int k = (int)(tt_random() % 6); k >= 0; k--) {
            int p = (int)(tt_random() % (uint32_t)MIN(m, tt_random() % 2 ? m : 400)), what = (int)(tt_random() % 5);
            if (what == 0)
                w[p] = (uint8_t)tt_random();
            else if (what == 1)
                m = p + 1;
            else if (what == 2)
                w[p] = "0123456789ilde:"[tt_random() % 15];
            else
                w[p] ^= (uint8_t)(1 << tt_random() % 8);
        }
        uint8_t *exact = malloc((size_t)m);     /* so that a step past the end is seen */
        memcpy(exact, w, (size_t)m);
        int t = tt_add_file(exact, m, &why);
        if (t < 0 && !why)
            return 1;
        if (t >= 0) {
            took++;
            for (int i = 0; i < tts[t].m.nfiles; i++) {
                const char *f = tts[t].m.files[i].path;
                if (f && (f[0] == '/' || f[0] == '.' || strstr(f, "/.") || strstr(f, "//") || !*f))
                    return printf("a bad name got through: %s\n", f), 1;
                for (int j = 0; j < i; j++)
                    if (f && tts[t].m.files[j].path && !strcasecmp(f, tts[t].m.files[j].path) && tts[t].m.files[i].size)
                        return printf("two of one name: %s\n", f), 1;
            }
            save(t);
            int ns, ni = tts[t].ninfo;
            char p[400];
            snprintf(p, sizeof p, "%s.state", state_path);
            uint8_t *s = slurp(p, &ns), *info = malloc((size_t)ni);
            memcpy(info, tts[t].info, (size_t)ni);
            tt_clear(&tts[t]);
            if (round % 2)
                s[tt_random() % (uint32_t)ns] ^= (uint8_t)(1 << tt_random() % 8);
            t = tt_load(s, ns, info, ni, &why);
            if (t < 0 && !(round % 2))
                return printf("it can't read its own notes: %s\n", why), 1;
            if (t >= 0)
                tt_clear(&tts[t]);
            free(s);
            free(info);
        }
        /* the same rubbish from a peer, a tracker and the hash table */
        tts[0].state = T_META;
        tts[0].tr = tt_alloc(sizeof(struct tracker));
        tts[0].cand = tt_alloc(sizeof(struct cand) * TT_CANDS);
        tts[0].store = -1;
        memset(tts[0].tr, 0, sizeof(struct tracker));
        tts[0].ntr = 1;
        struct conn *c = conn_new(open("/dev/null", O_RDWR), 0, 0x01020304, 5);
        opened++;
        c->state = C_OPEN;
        c->ext = true;
        for (int k = 0; k < 30 && c->state; k++) {
            uint8_t msg[300];
            int len = (int)(tt_random() % 200), from = (int)(tt_random() % (uint32_t)MAX(m - len, 1));
            memcpy(msg, exact + from, (size_t)MIN(len, m - from));
            static const char *const good[] = { "\0d1:md11:ut_metadatai3e6:ut_pexi1ee13:metadata_sizei20000e1:pi70000ee",
                "\2d8:msg_typei1e5:piecei0e10:total_sizei20000ee", "\2d8:msg_typei0e5:piecei-1ee", "\1d5:added12:abcdefghijkle" };
            if (k % 2) {
                const char *g = good[tt_random() % 4];
                len = 1 + (int)strlen(g + 1);
                memcpy(msg, g, (size_t)len);
                if (k % 4 == 1)
                    msg[tt_random() % (uint32_t)len] ^= (uint8_t)(1 << tt_random() % 8);
            }
            uint8_t *x = malloc((size_t)MAX(len, 1));
            memcpy(x, msg, (size_t)len);
            message(c, k % 2 ? 20 : (int)(tt_random() % 22), x, len);
            free(x);
        }
        hang_up(c);
        asks[0] = (struct ask){ .state = A_READ, .t = 0, .k = 0, .h = -1 };
        strcpy(asks[0].host, "h");
        static const char *const heads[] = { "HTTP/1.1 200 OK\r\n\r\n", "HTTP/1.0 302 No\r\nLocation: /x\r\n\r\n", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n",
            "HTTP/1.0 200 OK\r\n\r\nd8:intervali60e5:peersld2:ip9:127.0.0.14:porti80eeee", "" };
        const char *head = heads[tt_random() % 5];
        memcpy(asks[0].buf, head, strlen(head));
        memcpy(asks[0].buf + strlen(head), exact, (size_t)MIN(m, 2000));
        asks[0].n = (int)strlen(head) + MIN(m, 2000);
        if (round % 3 == 0)
            asks[0].buf[tt_random() % (uint32_t)asks[0].n] ^= (uint8_t)(1 << tt_random() % 8);
        http_over(&asks[0]);
        ask_forget(0);
        uint8_t dg[200] = "d1:rd2:id20:abcdefghijklmnopqrst5:nodes26:abcdefghijklmnopqrstuvwxyz5:token2:ab6:valuesl6:abcdefee1:t2:\0\1" "1:y1:re";
        int nd = 107;
        queries[0] = (typeof(queries[0])){ .used = true, .tid = { 0, 1 }, .ip = 9, .port = 9 };
        seek.on = true;
        seek.t = 0;
        near_add(b, 0x05050505, 9);
        if (round % 4)
            dg[tt_random() % (uint32_t)nd] ^= (uint8_t)(1 << tt_random() % 8);
        dht_says(9, 9, dg, nd);
        udp_says(9, exact, MIN(m, 1400));
        if (round % 100 == 0)
            memset(&seek, 0, sizeof seek);
        tt_clear(&tts[0]);
        free(exact);
        char link[200] = "magnet:?xt=urn:btih:ABCDEFGHIJKLMNOPQRSTUVWXYZ234567&dn=A%20name%2F..&tr=udp%3A%2F%2Fx.y%3A80&x.pe=1.2.3.4:5";
        struct link l;
        if (round % 4)
            link[tt_random() % strlen(link)] = (char)(1 + tt_random() % 255);
        else if (magnet_read(&l, link) || strcmp(l.name, "A name_") || strcmp(l.tr[0], "udp://x.y:80") || l.npeer != 1)
            return printf("the link was misread: %s\n", l.name), 1;
        magnet_read(&l, link);
    }
    free(b);
    free(w);
    printf("fuzz: 6000 rounds, %d of the torrents were whole enough to take; %lld bytes and %d sockets left over\n", took, (long long)held_mem, opened);
    return held_mem != 0 || opened != 0 || took < 100;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc > 3 && !strcmp(argv[1], "fuzz")) {
        state_path = argv[3];
        return fuzz(argv[2]);
    }
    if (argc < 5)
        return 2;
    seed = (uint32_t)getpid() * 7919u;
    int port = atoi(argv[1]), secs = atoi(argv[4]), t = -1, want = -1;
    bool stay = false, half = false, late = false;
    const char *why = NULL;
    snprintf(root, sizeof root, "%s", argv[2]);
    vfs_mkdir("");
    vfs_mkdir("/boot");
    state_path = argv[3];
    tt_local = true;
    tt_ratio = 0;
    tt_begin(port);
    uint32_t t0 = TickCount();
    for (int i = 5; i < argc; i++) {
        const char *o = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        int n;
        if (!strcmp(o, "stay") || !strcmp(o, "half") || !strcmp(o, "nodht")) {
            stay |= o[0] == 's';
            half |= o[0] == 'h';
            tt_use_dht &= o[0] != 'n';
            continue;
        }
        if (!strcmp(o, "load")) {
            char p[400];
            int ni;
            snprintf(p, sizeof p, "%s.state", state_path);
            uint8_t *s = slurp(p, &n);
            snprintf(p, sizeof p, "%s.info", state_path);
            uint8_t *info = slurp(p, &ni);
            t = tt_load(s, n, info, ni, &why);
            printf("loaded: %d of %d pieces\n", t < 0 ? -1 : tts[t].nhave, t < 0 ? -1 : tts[t].m.npieces);
            free(s);
            free(info);
            continue;
        }
        i++;
        if (!strcmp(o, "add")) {
            uint8_t *b = slurp(v, &n);
            t = tt_add_file(b, n, &why);
            free(b);
        } else if (!strcmp(o, "magnet"))
            t = tt_add_magnet(v, &why);
        else if (!strcmp(o, "not"))
            tt_want(t, atoi(v), false);
        else if (!strcmp(o, "check"))
            tt_pause(t), tt_check_all(t);
        else if (!strcmp(o, "want"))
            want = atoi(v);
        else if (!strcmp(o, "peer"))
            peer_found(&tts[t], INADDR_LOOPBACK + (uint32_t)atoi(v) / 65536, (uint16_t)atoi(v));
        else if (!strcmp(o, "node"))
            dht_heard(INADDR_LOOPBACK, (uint16_t)atoi(v));
        else if (!strcmp(o, "down"))
            tt_limit_down = atoi(v);
        else if (!strcmp(o, "up"))
            tt_limit_up = atoi(v);
        else if (!strcmp(o, "ratio"))
            tt_ratio = atoi(v);
        else if (!strcmp(o, "room"))
            room = atoll(v);
        else
            return 2;
        if (t < 0 && why) {
            printf("refused: %s\n", why);
            return 3;
        }
    }
    uint32_t said = TickCount();
    int r = 1;
    while (TickCount() - t0 < (uint32_t)secs * 60) {
        struct torrent *x = &tts[t];
        tt_step();
        usleep(300);
        if (TickCount() - said > 60) {
            said = TickCount();
            printf("state %d have %d/%d want %d down %lld up %lld wasted %lld peers %d of %d %s\n", x->state, x->nhave, x->m.npieces, x->nwant,
                   (long long)x->down, (long long)x->up, (long long)x->wasted, conns_of(t), x->ncand, x->ntr ? x->tr[0].say : "");
        }
        if (x->state == T_ERROR) {
            printf("error: %s\n", x->why);
            r = 5;
            break;
        }
        if (x->state == T_RUN && want >= 0 && tt_done(x)) {
            tt_want(t, want, true);
            want = -1;
            late = true;
        }
        if (half && x->state == T_RUN && x->nhave * 2 >= x->m.npieces) {
            save(t);                    /* some of what comes after this is on the card but not in the notes */
            uint32_t t1 = TickCount();
            while (TickCount() - t1 < 10)
                tt_step(), usleep(300);
            printf("the power goes\n");
            _exit(0);
        }
        if ((x->state == T_RUN && tt_done(x) && !stay) || (stay && x->state == T_PAUSED)) {
            r = 0;
            break;
        }
        char c;
        if (stay && poll(&(struct pollfd){ .fd = 0, .events = POLLIN }, 1, 0) > 0 && read(0, &c, 1) == 0) {       /* the test is over */
            r = 0;
            break;
        }
    }
    struct torrent *x = &tts[t];
    printf("end: state %d have %d/%d up %lld down %lld wasted %lld%s in %.1f s\n", x->state, x->nhave, x->m.npieces, (long long)x->up, (long long)x->down,
           (long long)x->wasted, late ? " late" : "", (TickCount() - t0) / 60.0);
    save(t);
    tt_remove(t);
    for (uint32_t t1 = TickCount(); tts[t].state && TickCount() - t1 < 360;)
        tt_step(), usleep(300);
    tt_end();
    while (one())
        ;
    if (held_mem || opened) {
        printf("left over: %lld bytes, %d sockets\n", (long long)held_mem, opened);
        r = 6;
    }
    return r;
}
