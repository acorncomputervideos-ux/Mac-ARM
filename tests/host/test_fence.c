/*
 * Over the Fence and apps/common/together.h, without a window (original):
 * each of two or three "computers" is a process of its own, with an
 * address 127.0.0.x and real sockets, and a folder for its card. Then
 * damaged greetings and lines, in one process.
 *     test_fence FOLDER
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define ksnprintf snprintf
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef int16_t OSErr;
typedef uint32_t OSType;
typedef struct { int16_t v, h; } Point;
typedef struct { int16_t vRefNum; int32_t parID; uint8_t name[64]; } FSSpec;
typedef struct { OSType fdType, fdCreator; uint16_t fdFlags; Point fdLocation; int16_t fdFldr; } FInfo;
enum { noErr = 0, eofErr = -39, fsRdPerm = 1, fsRdWrPerm = 3, fsFromStart = 1 };
typedef struct { bool ready; } NetInfo;
enum { kNetClosed = 0, kNetListen, kNetSynSent, kNetSynReceived, kNetEstablished, kNetCloseWait = 7 };

static int me, lose, fails, checks;     /* 127.0.0.me; packets lost, of 100 */
static uint32_t late;                   /* ticks added to the clock */
static char root[400];
#define CHECK(c) do { checks++; if (!(c)) fails++, printf("%d: failed, line %d: %s\n", me, __LINE__, #c); } while (0)
static uint32_t TickCount(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 240 + t.tv_nsec / 4166667) + late;     /* four times as fast */
}
static uint32_t NFClockNow(void) { return (uint32_t)time(NULL) + 2082844800u; }
static bool NFRandomBytes(void *p, int32_t n) { int f = open("/dev/urandom", O_RDONLY); bool ok = read(f, p, (size_t)n) == n; close(f); return ok; }
static uint8_t left[512];
static int nleft;
static int32_t NFTakeLeft(void *to, int32_t cap) { int n = nleft; if (cap < n) return 0; memcpy(to, left, (size_t)n); nleft = 0; return n; }

static struct sockaddr_in addr(uint32_t ip, uint16_t port) { struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) }; a.sin_addr.s_addr = htonl(ip); return a; }
#define MY (0x7f000000u + (uint32_t)me)
static int opened(int type, uint16_t port)
{
    int s = socket(AF_INET, type | SOCK_NONBLOCK, 0), on = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    struct sockaddr_in a = addr(MY, port);
    if (bind(s, (void *)&a, sizeof a)) { close(s); return -1; }
    return s;
}
static void NetGetInfo(NetInfo *i) { i->ready = true; }
static int NetTCPListen(uint16_t port) { int s = opened(SOCK_STREAM, port); listen(s, 8); return s; }
static int NetTCPAccept(int l) { int s = accept4(l, NULL, NULL, SOCK_NONBLOCK); return s < 0 ? -11 : s; }
static int NetTCPConnect(uint32_t ip, uint16_t port) { int s = opened(SOCK_STREAM, 0); struct sockaddr_in a = addr(ip, port); connect(s, (void *)&a, sizeof a); return s; }
static int NetTCPState(int c)
{
    struct sockaddr_in a;
    socklen_t n = sizeof a;
    int e = 0;
    socklen_t m = sizeof e;
    getsockopt(c, SOL_SOCKET, SO_ERROR, &e, &m);
    return e ? kNetClosed : getpeername(c, (void *)&a, &n) ? kNetSynSent : kNetEstablished;
}
static int NetTCPSend(int c, const void *p, int n) { ssize_t k = send(c, p, (size_t)MIN(n, 3000), MSG_NOSIGNAL); return k >= 0 ? (int)k : errno == EAGAIN ? -11 : -5; }
static int NetTCPReceive(int c, void *p, int n) { ssize_t k = recv(c, p, (size_t)n, 0); return k >= 0 ? (int)k : errno == EAGAIN ? -11 : -5; }
static int NetTCPClose(int c) { return close(c); }
static void NetTCPAbort(int c) { close(c); }
static bool NetTCPPeer(int c, uint32_t *ip, uint16_t *port) { struct sockaddr_in a; socklen_t n = sizeof a; if (getpeername(c, (void *)&a, &n)) return false; *ip = ntohl(a.sin_addr.s_addr), *port = ntohs(a.sin_port); return true; }
static int NetUDPOpen(uint16_t port) { return opened(SOCK_DGRAM, port); }
static int NetUDPSend(int u, uint32_t ip, uint16_t port, const void *p, int n)
{
    for (uint32_t k = 2; k < 5; k++)
        if (ip == 0xffffffffu || ip == 0x7f000000u + k) {
            struct sockaddr_in a = addr(0x7f000000u + k, port);
            if (rand() % 100 >= lose)
                sendto(u, p, (size_t)n, 0, (void *)&a, sizeof a);
        }
    return n;
}
static int NetUDPReceive(int u, void *p, int n, uint32_t *ip, uint16_t *port)
{
    struct sockaddr_in a;
    socklen_t m = sizeof a;
    ssize_t k = recvfrom(u, p, (size_t)n, 0, (void *)&a, &m);
    if (k < 0)
        return -11;
    *ip = ntohl(a.sin_addr.s_addr), *port = ntohs(a.sin_port);
    return (int)k;
}
static void NetUDPClose(int u) { close(u); }

/* files: both forks are files in `root` */
static char *fork_path(const FSSpec *s, int fork) { static char p[2][600]; snprintf(p[fork], 600, "%s/%d/%s%.*s", root, me, fork ? "._" : "", s->name[0], s->name + 1); return p[fork]; }
static OSErr fs_open(const FSSpec *s, int8_t how, int16_t *ref, int fork) { int f = open(fork_path(s, fork), how == fsRdPerm ? O_RDONLY : O_RDWR | O_CREAT, 0600); if (f < 0) return -43; *ref = (int16_t)f; return 0; }
static OSErr FSpOpenDF(const FSSpec *s, int8_t how, int16_t *ref) { return fs_open(s, how, ref, 0); }
static OSErr FSpOpenRF(const FSSpec *s, int8_t how, int16_t *ref) { return fs_open(s, how, ref, 1); }
static OSErr FSClose(int16_t f) { return close(f) ? -38 : 0; }
static OSErr GetEOF(int16_t f, int32_t *n) { struct stat s; fstat(f, &s); *n = (int32_t)s.st_size; return 0; }
static OSErr SetFPos(int16_t f, int16_t m, int32_t o) { (void)m; lseek(f, o, SEEK_SET); return 0; }
static OSErr FSRead(int16_t f, int32_t *n, void *p) { ssize_t k = read(f, p, (size_t)*n); OSErr e = k < *n ? eofErr : 0; *n = (int32_t)k; return e; }
static OSErr FSWrite(int16_t f, int32_t *n, const void *p) { *n = (int32_t)write(f, p, (size_t)*n); return 0; }
static FInfo info_of[2];                /* as set last */
static OSErr FSpGetFInfo(const FSSpec *s, FInfo *i) { *i = info_of[0]; return access(fork_path(s, 0), R_OK) ? -43 : 0; }
static OSErr FSpSetFInfo(const FSSpec *s, const FInfo *i) { (void)s; info_of[1] = *i; return 0; }
static OSErr FSpDelete(const FSSpec *s) { unlink(fork_path(s, 0)), unlink(fork_path(s, 1)); return 0; }
static FSSpec spec_named(const char *n) { FSSpec s = { 0 }; s.name[0] = (uint8_t)strlen(n); memcpy(s.name + 1, n, s.name[0]); return s; }
static OSErr FSpRename(const FSSpec *s, const uint8_t *n)
{
    FSSpec t = *s;
    memcpy(t.name, n, (size_t)n[0] + 1);
    for (int i = 0; i < 2; i++) {
        char from[600];
        strcpy(from, fork_path(s, i));
        rename(from, fork_path(&t, i));
    }
    return 0;
}

#include "apps/common/together.h"
#include "apps/fence/street.h"
static int news[16], opened_game = -1;
static void st_news(int n, int what) { (void)n; news[what]++; }
static void st_open_game(int game, const struct tw_note *note) { opened_game = game; memcpy(left, note, sizeof *note), nleft = sizeof *note; }
static bool st_fits(uint32_t n) { return n < 50000000; }
static bool st_coming(const char *name, struct handed *h)
{
    char t[80];
    snprintf(t, sizeof t, "%s (coming)", name);
    h->spec = spec_named(t), h->last = spec_named(name);
    return true;
}

static void nap(void) { struct timespec t = { 0, 2000000 }; nanosleep(&t, NULL); }
#define UNTIL(c, secs) ({ time_t u_ = time(NULL) + (secs) + 1; while (!(c) && time(NULL) < u_) st_tick(), nap(); bool ok_ = (c); CHECK(ok_ && #c); ok_; })
static void born(int who, const char *name, int seed)
{
    me = who, srand((unsigned)seed);
    for (int i = 0; i < 32; i++)
        lk_secret[i] = (uint8_t)(who * 77 + i * 13 + seed);
    x25519(lk_me, lk_secret, NULL);
    snprintf(st_name, sizeof st_name, "%s", name);
    st_games = 0x0f;
    memset(st_who, -1, sizeof st_who);
    char t[500];
    snprintf(t, sizeof t, "%s/%d", root, me);
    mkdir(t, 0700);
}
static struct nb *nb_named(const char *n) { for (int i = 0; i < ST_NBS; i++) if (nbs[i].used && !strcmp(nbs[i].k.name, n)) return &nbs[i]; return NULL; }
static int saw(const struct nb *b, const char *t) { int n = 0; for (int i = 0; i < b->nline; i++) n += !strcmp(b->line[i].text, t); return n; }
static int barrier[2][2];               /* a word between the processes */
static void post(int to, const char *s) { char b[40] = { 0 }; strncpy(b, s, 39); if (write(barrier[to][1], b, 40) != 40) abort(); }
static bool posted(int i, char *b)
{
    for (time_t t = time(NULL) + 25; time(NULL) < t; st_tick(), nap())
        if (read(barrier[i][0], b, 40) == 40)
            return true;
    return false;
}
static void make_file(const char *name, int n, int fork)
{
    FSSpec s = spec_named(name);
    FILE *f = fopen(fork_path(&s, fork), "wb");
    for (int i = 0; i < n; i++)
        fputc((i * 31 + i / 251 + fork) & 255, f);
    fclose(f);
}
static bool same_file(const char *name, int n, int fork)
{
    FSSpec s = spec_named(name);
    FILE *f = fopen(fork_path(&s, fork), "rb");
    bool ok = f != NULL;
    for (int i = 0; ok && i < n; i++)
        ok = fgetc(f) == ((i * 31 + i / 251 + fork) & 255);
    ok = ok && fgetc(f) == EOF;
    if (f)
        fclose(f);
    return ok;
}

/* a game: both must come to the same place, with packets lost, and out of step */
static void game(int seed)
{
    uint32_t state = 0;
    uint16_t a, b;
    int steps = 0, loops = 0;
    bool ok = tw_begin();
    CHECK(ok);
    state = tw.seed;
    lose = 20;
    for (time_t t = time(NULL) + 14; steps < 2000 && tw.state != TW_OVER && time(NULL) < t; loops++) {
        for (int n = 1 + rand() % 3; n-- > 0 && steps < 2000 && tw_step((uint16_t)(rand() & 0x3ff), &a, &b, state);)
            state = state * 1103515245u + a * 7u + b * 65537u + 12345u, steps++;
        tw_idle(), nap();
    }
    if (steps != 2000)
        printf("%d: %d steps, state %d, %s; mine to %u, they have %u, theirs to %u, at %u\n", me, steps, tw.state, tw.why ? tw.why : "", tw.mine_to, tw.they_have, tw.theirs_to, tw.at);
    CHECK(steps == 2000); CHECK(tw.state == TW_PLAYING);
    lose = 0;
    char t[40], u[40];
    snprintf(t, sizeof t, "%08x", state);
    post(me == 2, t);
    for (int i = 0; i < 400; i++)       /* the other may still need my last ones */
        tw_idle(), nap();
    CHECK(posted(me != 2, u)); CHECK(!strcmp(t, u));
    if (me == 2) {
        tw_leave();
    } else {
        for (int i = 0; i < 500 && tw.state != TW_OVER; i++)
            tw_idle(), nap();
        CHECK(tw.state == TW_OVER && !strcmp(tw_words(), "They have left the game"));
    }
    (void)seed;
}
static int alex(int seed)
{
    char t[40];
    born(2, "Alex", seed);
    make_file("Song", 300000, 0), make_file("Song", 5000, 1), make_file("Empty", 0, 0), make_file("Big", 3000000, 0);
    info_of[0] = (FInfo){ .fdType = 0x4d503320, .fdCreator = 0x4e664a42, .fdFlags = 0x2100 };
    UNTIL(nb_named("Sam"), 8);
    struct nb *b = nb_named("Sam");
    CHECK(!b->known);
    CHECK(!st_hand(b, &(FSSpec){ 0 }) || !b->ready);
    b->queued = 0;
    st_knock(b);
    UNTIL(b->knock == K_I_ASK, 8);
    post(1, b->words);
    st_same_words(b, true);
    UNTIL(b->ready && b->known, 8);
    st_talk(b, "Hello, neighbour"), st_talk(b, "Is this thing on?");
    UNTIL(saw(b, "Loud and clear"), 8);
    UNTIL(b->line[1].flags & LINE_GOT && b->line[2].flags & LINE_GOT, 8);
    FSSpec song = spec_named("Song"), empty = spec_named("Empty"), big = spec_named("Big");
    CHECK(st_hand(b, &song)); CHECK(st_hand(b, &empty));
    UNTIL(saw(b, "You handed over \xd2Song\xd3") && saw(b, "You handed over \xd2" "Empty\xd3"), 15);
    CHECK(st_hand(b, &big));
    UNTIL(saw(b, "They didn't take \xd2" "Big\xd3"), 8);
    /* the line breaks in the middle of a file: it is offered again */
    CHECK(st_hand(b, &big));
    UNTIL(b->out.state == H_GOING && b->out.done > 200000, 12);
    shutdown(st_lk[b->link].sock, SHUT_RDWR);
    UNTIL(!b->ready, 8);
    st_talk(b, "Said while you were out");
    UNTIL(b->ready && saw(b, "You handed over \xd2" "Big\xd3"), 30);
    CHECK(posted(0, t) && !strcmp(t, "play"));
    st_ask_game(b, 3);
    UNTIL(opened_game == 3, 8);
    game(seed);
    post(1, "forget");
    UNTIL(!b->known, 18);               /* they have forgotten me: found out by ringing, and it may be the other's turn to ring first */
    post(1, "gone");
    printf("alex: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
static int sam(int seed)
{
    char t[40];
    born(3, "Sam", seed);
    UNTIL(nb_named("Alex"), 8);
    struct nb *a = nb_named("Alex");
    UNTIL(a->knock == K_THEY_ASK, 8);
    CHECK(posted(1, t)); CHECK(!strcmp(t, a->words));
    CHECK(!a->ready);
    st_same_words(a, true);
    UNTIL(a->ready && a->known, 8);
    UNTIL(saw(a, "Is this thing on?"), 8);
    st_talk(a, "Loud and clear");
    UNTIL(a->in.state == H_OFFERED, 8);
    CHECK(!strcmp(a->in.name, "Song") && a->in.size[0] == 300000 && a->in.size[1] == 5000);
    st_take(a, true);
    UNTIL(news[NEWS_FILE] == 1, 12);
    CHECK(same_file("Song", 300000, 0) && same_file("Song", 5000, 1));
    CHECK(info_of[1].fdType == 0x4d503320 && info_of[1].fdFlags == 0x2000);
    UNTIL(a->in.state == H_OFFERED, 8);
    st_take(a, true);
    UNTIL(news[NEWS_FILE] == 2, 8);
    CHECK(same_file("Empty", 0, 0));
    UNTIL(a->in.state == H_OFFERED, 8);
    st_take(a, false);
    UNTIL(a->in.state == H_OFFERED, 8);
    st_take(a, true);
    UNTIL(!a->ready, 20);
    FSSpec half = spec_named("Big (coming)");
    CHECK(access(fork_path(&half, 0), F_OK));
    UNTIL(a->in.state == H_OFFERED, 20);
    st_take(a, true);
    UNTIL(news[NEWS_FILE] == 3, 20);
    CHECK(same_file("Big", 3000000, 0));
    CHECK(saw(a, "Said while you were out") == 1 && saw(a, "Hello, neighbour") == 1);
    post(0, "play");
    UNTIL(a->play_theirs == 4, 8);
    st_answer_game(a, true);
    CHECK(opened_game == 3);
    for (int i = 0; i < 100; i++)
        st_tick(), nap();
    game(seed);
    CHECK(posted(1, t) && !strcmp(t, "forget"));
    st_forget(a);
    CHECK(posted(1, t) && !strcmp(t, "gone"));
    CHECK(!a->ready && !a->known);
    printf("sam: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
/* Somebody else in the street: hidden, refused, and no neighbour of anybody. */
static int rude(int seed)
{
    born(4, "Robin", seed);
    UNTIL(nb_named("Alex") && nb_named("Sam"), 8);
    struct nb *b = nb_named("Sam");
    for (int i = 0; i < 1200; i++)
        st_tick(), nap();
    /* says it is a neighbour already, and talks */
    b->known = true, b->call_at = 0;
    st_call(b);
    for (int i = 0; i < 1000 && b->link >= 0; i++)
        st_tick(), nap();
    CHECK(!b->ready && !b->known);
    printf("robin: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}

/* ---- two lines in one process, and somebody who breaks things on the way ---- */
static uint8_t pipe_[2][70000];
static int plen[2];
static void pair(int seed, int harm, int *opened_ok)
{
    /* the two ends are made by hand, over a pair of sockets with a middle */
    static struct lk x, y;
    uint8_t secret[2][32], pub[2][32], d[LK_DATA];
    int a[2], b[2], n, said = 0;
    srand((unsigned)seed);
    for (int i = 0; i < 64; i++)
        secret[i / 32][i % 32] = (uint8_t)rand();
    x25519(pub[0], secret[0], NULL), x25519(pub[1], secret[1], NULL);
    socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, a), socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, b);
    memset(&x, 0, sizeof x), memset(&y, 0, sizeof y), plen[0] = plen[1] = 0;
#define AS(i) (memcpy(lk_secret, secret[i], 32), memcpy(lk_me, pub[i], 32))
    AS(0), lk_once(&x), x.step = LK_CALLING, x.asker = true, x.sock = a[0], x.born = x.heard = x.spoke = TickCount();
    AS(1), lk_answer(&y, b[0], TickCount());
    int passed = 0, at = harm ? rand() % 420 : -1, kx = 0, ky = 0;
    bool told = false;
    for (int r = 0; r < 60; r++) {
        AS(0);
        if (x.step != LK_OFF && (kx = lk_hear(&x, d, &n, TickCount())) < 0) lk_end(&x);
        if (x.step == LK_OPEN && !told) told = lk_say(&x, 7, "over the fence", 14);
        AS(1);
        if (y.step != LK_OFF && (ky = lk_hear(&y, d, &n, TickCount())) < 0) lk_end(&y);
        if (ky == 7) said++, checks++, fails += n != 14 || memcmp(d, "over the fence", 14), lk_say(&y, 8, "and back", 8), ky = 0;
        if (kx == 8) said++, kx = 0;
        for (int i = 0; i < 2; i++) {
            uint8_t t[4000];
            int k = (int)recv(i ? b[1] : a[1], t, sizeof t, 0);
            for (int j = 0; j < k; j++, passed++)
                if (passed == at)
                    t[j] ^= (uint8_t)(1 << rand() % 8);
            if (k > 0)
                send(i ? a[1] : b[1], t, (size_t)k, MSG_NOSIGNAL);
        }
    }
    if (!harm) {
        CHECK(said == 2); CHECK(!memcmp(x.word, y.word, 3)); CHECK(!memcmp(x.them, pub[1], 32) && !memcmp(y.them, pub[0], 32));
    } else if (said == 2) {
        ++*opened_ok;                   /* the damage was where nothing was any more */
        CHECK(at >= passed);
    }
    if (x.step != LK_OFF) lk_end(&x);
    if (y.step != LK_OFF) lk_end(&y);
    close(a[1]), close(b[1]);
}
static void nonsense(int seed)          /* to a line that has just been answered */
{
    static struct lk y;
    int s[2], n;
    uint8_t t[3000], d[LK_DATA];
    srand((unsigned)seed);
    socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, s);
    lk_answer(&y, s[0], TickCount());
    int k = 1 + rand() % (int)sizeof t;
    for (int i = 0; i < k; i++) t[i] = (uint8_t)rand();
    if (seed & 1) t[0] = 0, t[1] = 69, memcpy(t + 2, "NF2N\1", 5);
    if (seed & 2) t[71] = 0, t[72] = 32;
    send(s[1], t, (size_t)k, MSG_NOSIGNAL);
    int r = 0;
    for (int i = 0; i < 20 && r >= 0; i++) r = lk_hear(&y, d, &n, TickCount());
    CHECK(y.step != LK_OPEN);
    lk_end(&y), close(s[1]);
}

int main(int argc, char **argv)
{
    snprintf(root, sizeof root, "%s", argc > 1 ? argv[1] : "build/tests/fence");
    mkdir(root, 0700);
    me = 1;
    int lucky = 0;
    for (int i = 0; i < 20; i++) pair(i, 0, &lucky);
    for (int i = 0; i < 300; i++) pair(1000 + i, 1, &lucky);
    for (int i = 0; i < 2000; i++) nonsense(i);
    printf("lines: %d checks, %d failed\n", checks, fails);
    int bad = fails != 0;
    fflush(stdout);
    checks = fails = 0;
    for (int i = 0; i < 2; i++)
        if (pipe2(barrier[i], O_NONBLOCK)) return 1;
    pid_t p[3];
    int seed = (int)time(NULL);
    for (int i = 0; i < 3; i++)
        if (!(p[i] = fork())) {
            int r = i == 0 ? alex(seed) : i == 1 ? sam(seed) : rude(seed);
            fflush(stdout);
            _exit(r);
        }
    for (int i = 0; i < 3; i++) {
        int st;
        waitpid(p[i], &st, 0);
        bad |= st != 0;
    }
    return bad;
}
