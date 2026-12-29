/*
 * Flipside's engine (apps/flipside/soul.h) and the system's store over this
 * machine's sockets and files. test_soul.py runs it, with a server and
 * another make of Soulseek to talk to; `fuzz` feeds it rubbish.
 *   test_soul fuzz SEED
 *   test_soul SERVERPORT OURPORT FOLDER        then orders on stdin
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
static int64_t held_mem;                /* what the engine has allocated, to see that all of it is freed */
static void *so_alloc(size_t n) { size_t *p = malloc(n + 16); *p = n; held_mem += (int64_t)n; return (char *)p + 16; }
static void so_free(void *p) { if (p) { size_t *q = (size_t *)((char *)p - 16); held_mem -= (int64_t)*q; free(q); } }
#define SO_TEST_LOCAL
static uint32_t seed = 1;
static uint32_t so_random(void) { return seed = seed * 1664525 + 1013904223, seed >> 8 ^ seed << 20; }
#include "apps/flipside/soul.h"
#include "src/media/inflate.c"
#include <dirent.h>
#define so_hits (hunts[so_at].l)

static bool quiet;
static bool so_exists(const char *p) { return !access(where(p), F_OK); }
static void so_delete(const char *p) { unlink(where(p)); }
static void so_note(int what, int i)
{
    static const char *const st[] = { "off", "lookup", "calling", "signing", "on", "waiting" };
    if (quiet)
        return;
    if (what == N_STATE)
        printf("state %s %s\n", st[so_state], so_why);
    else if (what == N_TROUBLE)
        printf("trouble %s\n", so_why);
    else if (what == N_FOUND)
        printf("found %d from %d\n", so_hits.n, hunts[so_at].answers);
    else if (what == N_WISH)
        printf("wish %d %s: %d, %d new\n", i, hunts[i].words, hunts[i].l.n, hunts[i].fresh), hunts[i].fresh = 0;
    else if (what == N_ROOM && rooms[i].total)
        printf("room %s <%s> %s (%d)\n", rooms[i].name, rooms[i].say[(rooms[i].total - 1) % SO_SAID].who, rooms[i].say[(rooms[i].total - 1) % SO_SAID].text, rooms[i].say[(rooms[i].total - 1) % SO_SAID].kind);
    else if (what == N_ROOMS)
        printf("rooms %d %s\n", so_nlisted, so_nlisted ? so_listed[0].name : "");
    else if (what == N_PERSON)
        printf("person %d %s %d| %s\n", so_nfriends ? friends[0].state : -1, so_nfriends ? friends[0].name : "", so_info.state, so_info.text);
    else if (what == N_SHELF)
        printf("shelf %d %d\n", so_shelf_state, so_shelf.n);
    else if (what == N_WORD)
        printf("word %s %s: %s\n", so_words_kept[i].ours ? "to" : "from", so_words_kept[i].who, so_words_kept[i].text);
    else if (what == N_GET || what == N_DONE)
        printf("get %d %d%s %lld %s| %s\n", i, gets[i].state, gets[i].odd ? " odd" : "", (long long)gets[i].sure, gets[i].why, gets[i].local ? gets[i].local : "");
    else if (what == N_GIVE)
        printf("give %d %d %s\n", i, gives[i].state, gives[i].user);
}
static void share_dir(const char *dir, const char *name)
{
    DIR *d = opendir(where(dir));
    struct dirent *e;
    char p[1000], q[1000], sub[100][300];
    int ns = 0;
    while (d && (e = readdir(d))) {
        struct stat st;
        if (e->d_name[0] == '.')
            continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        snprintf(q, sizeof q, "%s\\%s", name, e->d_name);
        stat(where(p), &st);
        if (S_ISDIR(st.st_mode))
            snprintf(sub[ns++], 300, "%s", e->d_name);
        else
            so_share_add(p, q, (uint32_t)st.st_size);
    }
    if (d)
        closedir(d);
    for (int i = 0; i < ns; i++) {
        snprintf(p, sizeof p, "%s/%s", dir, sub[i]);
        snprintf(q, sizeof q, "%s\\%s", name, sub[i]);
        share_dir(p, q);
    }
}
static void show(const struct list *l)
{
    for (int i = 0; i < l->n; i++)
        printf("item %d %lld %d %d %s\n", i, (long long)l->f[i].size, l->f[i].kbps, l->f[i].secs, said(l, l->f[i].name));
    printf("end\n");
}
static void order(char *s)
{
    static uint8_t b[1 << 20];
    char *a = strchr(s, ' ');
    if (a)
        *a++ = 0;
    else
        a = s + strlen(s);
    if (!strcmp(s, "on")) { char *p = strchr(a, ' '); *p++ = 0; so_begin(a, p); }
    else if (!strcmp(s, "off")) so_stop("");
    else if (!strcmp(s, "deaf")) so_ears(false);
    else if (!strcmp(s, "share")) { so_share_none(); if (*a) share_dir(a, "Shared"); so_share_ready(); printf("shared %d %d\n", nshares, so_share_dirs); }
    else if (!strcmp(s, "search")) so_search(a);
    else if (!strcmp(s, "hits")) show(&so_hits);
    else if (!strcmp(s, "shelf")) show(&so_shelf);
    else if (!strcmp(s, "get")) { const char *why; int i = atoi(a); if (so_fetch(said(&so_hits, so_hits.f[i].who), said(&so_hits, so_hits.f[i].name), so_hits.f[i].size, &why) < 0) printf("no %s\n", why); }
    else if (!strcmp(s, "want")) { const char *why; char *p = strchr(a, ' '), *z; *p++ = 0; z = strchr(p, ' '); *z++ = 0; if (so_fetch(a, z, atoll(p), &why) < 0) printf("no %s\n", why); }
    else if (!strcmp(s, "folder")) { int i = atoi(a); so_fetch_folder(said(&so_hits, so_hits.f[i].who), said(&so_hits, so_hits.f[i].name)); }
    else if (!strcmp(s, "browse")) so_browse(a);
    else if (!strcmp(s, "tell")) { char *p = strchr(a, ' '); *p++ = 0; so_tell(a, p); }
    else if (!strcmp(s, "wish")) hunt_new(a, true), so_wish_when = so_now;
    else if (!strcmp(s, "again")) so_wish_when = so_now;
    else if (!strcmp(s, "enter")) { if (!so_enter(a)) printf("no room\n"); }
    else if (!strcmp(s, "leave")) so_leave(atoi(a));
    else if (!strcmp(s, "say")) printf(so_room_tell(&rooms[0], a) ? "said\n" : "not said\n");
    else if (!strcmp(s, "crowd")) { for (int i = 0; i < rooms[0].people; i++) printf("in %s %d %d\n", rooms[0].crowd[i].name, rooms[0].crowd[i].state, rooms[0].crowd[i].files); }
    else if (!strcmp(s, "rooms")) { struct wr w = msg_begin(64, false); msg_send(&srv, &w); }
    else if (!strcmp(s, "friend")) so_befriend(a, true);
    else if (!strcmp(s, "who")) so_who(a);
    else if (!strcmp(s, "hush")) so_hush(a);
    else if (!strcmp(s, "limit")) so_down_limit = atoi(a);
    else if (!strcmp(s, "pause")) so_get_pause(atoi(a));
    else if (!strcmp(s, "resume")) so_get_resume(atoi(a));
    else if (!strcmp(s, "remove")) so_get_remove(atoi(a));
    else if (!strcmp(s, "save")) { int n = so_save(b, sizeof b); FILE *f = fopen(where("/state"), "wb"); fwrite(b, 1, (size_t)n, f); fclose(f); printf("saved %d\n", n); }
    else if (!strcmp(s, "load")) { FILE *f = fopen(where("/state"), "rb"); int n = (int)fread(b, 1, sizeof b, f); fclose(f); so_load(b, n); printf("loaded\n"); }
    fflush(stdout);
}

/* ---- rubbish ---- */
static uint8_t junk[70000];
static int some(struct wr *w, int kind)         /* something nearly right, for the message `kind` */
{
    static const char *const names[] = { "friend", "enemy", "me", "", "a\\b\\Song.mp3", "Shared\\One\\Song.mp3", "..\\..\\x", "Queued", "File not shared.", "P", "F", "D", "Shared\\One", "INVALIDPASS", "harbour", "harbour", "nowhere", "friend: me!" };
    int n = (int)(so_random() % 12);
    for (int i = 0; i < n; i++)
        switch (so_random() % 6) {
        case 0: wr_8(w, (int)(so_random() % 3)); break;
        case 1: wr_32(w, so_random() % 4); break;
        case 2: wr_32(w, so_random()); break;
        case 3: wr_64(w, so_random() % 9000); break;
        default: wr_str(w, names[so_random() % 18]);
        }
    return kind;
}
static int fuzz(int s)
{
    static const int codes[] = { 1, 3, 5, 7, 18, 22, 26, 41, 93, 102, 130, 160, 1001, 64, 13, 14, 16, 17, 36, 104, 14, 17 }, peer[] = { 4, 5, 9, 15, 16, 36, 37, 40, 41, 43, 44, 46, 50, 51, 52 };
    seed = (uint32_t)s * 7919 + 1;
    quiet = true;
    strcpy(root, "/nonexistent");
    so_now = TickCount();
    strcpy(so_me, "me");
    for (int round = 0; round < 400000; round++) {
        if (round % 500 == 0) {
            so_stop("");
            so_state = SO_ON;
            so_wanted = false;
            so_share_none();
            so_share_add("/a/Song.mp3", "Shared\\One\\Song.mp3", 5000);
            so_share_add("/a/Other.flac", "Shared\\One\\Other.flac", 7000);
            so_share_ready();
            for (int i = 0; i < 6; i++) {
                const char *why;
                so_fetch(i % 2 ? "friend" : "enemy", i < 4 ? "a\\b\\Song.mp3" : "x.exe", 8000, &why);
            }
            so_fetch_folder("friend", "a\\b\\c");
            so_browse("friend");
            while (so_hunts)
                hunt_drop(0);
            hunt_new("gold", true);
            so_search("song");
            so_enter("harbour");
            so_befriend("friend", true);
            so_who("friend");
        }
        if (so_random() % 50 == 0 && so_nrooms)
            rooms[0].in = true;
        so_now += so_random() % 40;
        so_state = SO_ON;
        struct wr w = { junk, 0, 60000, false };
        int which = (int)(so_random() % 4);
        if (which == 0) {
            wr_32(&w, (uint32_t)codes[so_random() % 22]);
        } else if (which == 1) {
            wr_32(&w, (uint32_t)peer[so_random() % 15]);
        } else {
            wr_8(&w, (int)(so_random() % 8));
        }
        int code = (int)le32(junk);
        if (which == 0 && (code == 13 || code == 14 || code == 16 || code == 17) && so_random() % 6)
            wr_str(&w, "harbour");
        if (which == 0 && code == 14 && so_random() % 3) {      /* a crowd, nearly right */
            uint32_t k = so_random() % 5;
            wr_32(&w, k);
            for (uint32_t i = 0; i < k; i++)
                wr_str(&w, i & 1 ? "friend" : "zed");
            wr_32(&w, so_random() % 6);
        }
        some(&w, code);
        if (which == 1 && (code == 5 || code == 9 || code == 37) && so_random() % 8) {   /* squeezed, and right in part */
            static uint8_t body[9000], work[DEFLATE_WORK];
            struct wr b = { body, 0, sizeof body, false };
            if (code == 9) { wr_str(&b, "friend"); wr_32(&b, hunts[so_random() % 2].token); }
            if (code == 37) { wr_32(&b, so_wish[0].token); wr_str(&b, "a\\b"); }
            wr_32(&b, so_random() % 3 + 1);
            if (code != 9) { wr_str(&b, "a\\b"); wr_32(&b, so_random() % 3 + 1); }
            for (int i = 0; i < 2; i++) { wr_8(&b, 1); wr_str(&b, "Song.mp3"); wr_64(&b, 5); wr_str(&b, ""); wr_32(&b, 1); wr_32(&b, 0); wr_32(&b, 320); }
            some(&b, 0);
            if (so_random() % 3 == 0)
                body[so_random() % (uint32_t)b.n] ^= (uint8_t)(1 << so_random() % 8);
            w.n = 4;
            size_t k = deflate_zlib(body, (size_t)b.n, junk + 4, 50000, work);
            w.n += (int)k;
        }
        if (so_random() % 6 == 0)
            junk[so_random() % (uint32_t)w.n] ^= (uint8_t)(1 << so_random() % 8);
        int n = so_random() % 6 ? w.n : (int)(so_random() % (uint32_t)(w.n + 1));
        uint8_t *exact = malloc((size_t)n + !n);
        memcpy(exact, junk, (size_t)n);
        if (which == 0) {
            server_says(exact, n);
        } else {
            int fd = open("/dev/null", O_RDWR);
            struct conn *c = conn_new(which == 2 ? K_GREET : K_OPEN, fd, which == 3 ? 'D' : 'P', so_random() % 2 ? "friend" : "enemy");
            opened++;
            if (!c) {
                NetTCPAbort(fd);
                so_stop("");
            } else {
                if (which == 1)
                    peer_says(c, exact, n);
                else if (which == 3)
                    parent_says(c, exact, n);
                else if (!met(c, exact, n))
                    conn_drop(c);
                if (c->state && so_random() % 3)
                    conn_drop(c);
            }
        }
        free(exact);
        char safe[60];
        uint8_t raw[80];
        int nr = (int)(so_random() % 79);
        for (int i = 0; i < nr; i++)
            raw[i] = so_random() % 4 ? (uint8_t)"./\\: a\303\251\342\202\254.mp3"[so_random() % 16] : (uint8_t)so_random();
        so_safe(safe, (int)(so_random() % 40) + 20, (const char *)raw, nr);
        if (!safe[0] || safe[0] == '.' || strchr(safe, '/') || strchr(safe, '\\') || strchr(safe, ':'))
            return printf("a bad name got through: %s\n", safe), 1;
        if (so_nrooms > SO_ROOMS || so_nfriends > SO_FRIENDS || (so_nrooms && (rooms[0].people < 0 || rooms[0].people > SO_CROWD)) || so_nlisted > SO_LISTED)
            return printf("too many people\n"), 1;
        if (srv.txn > 1 << 20)
            srv.txn = 0;
        for (int i = 0; i < SO_GETS; i++)
            if (gets[i].state && (strncmp(gets[i].local, so_folder, strlen(so_folder)) || strstr(gets[i].local, "/.") || strstr(gets[i].local, "//")))
                return printf("a bad place: %s\n", gets[i].local), 1;
        if (round % 5000 == 0) {                /* its own notes, whole and damaged */
            static uint8_t b[1 << 20];
            int k = so_save(b, sizeof b);
            for (int i = 0; i < SO_GETS; i++)
                so_get_remove(i);
            if (round % 10000)
                b[so_random() % (uint32_t)MAX(k, 1)] ^= 4;
            so_load(b, k);
        }
    }
    so_end();
    printf("soul fuzz %d: %lld bytes and %d connections left over\n", s, (long long)held_mem, opened);
    return held_mem || so_held || opened;
}
int main(int argc, char **argv)
{
    /* as others have it */
    uint8_t h[16];
    char hex[33];
    md5((const uint8_t *)"usernamepassword", 16, h);
    for (int i = 0; i < 16; i++)
        sprintf(hex + 2 * i, "%02x", h[i]);
    if (strcmp(hex, "d51c9a7e9353746a6020f9602d452929"))
        return printf("MD5 is wrong: %s\n", hex), 1;
    if (argc == 3 && !strcmp(argv[1], "fuzz"))
        return fuzz(atoi(argv[2]));
    strcpy(so_host, "localhost");
    so_port = atoi(argv[1]);
    so_mine = atoi(argv[2]);
    strcpy(root, argv[3]);
    seed = (uint32_t)getpid();
    so_ears(true);
    fcntl(0, F_SETFL, O_NONBLOCK);
    char line[3000];
    int n = 0;
    for (;;) {
        char c;
        ssize_t k = read(0, &c, 1);
        if (k == 0)
            break;
        if (k == 1) {
            if (c == '\n') {
                line[n] = 0;
                n = 0;
                order(line);
            } else if (n < 2999) {
                line[n++] = c;
            }
            continue;
        }
        so_step();
        fflush(stdout);
        usleep(500);
    }
    so_end();
    printf("over %lld %d\n", (long long)held_mem, opened);
    return held_mem || opened;
}
