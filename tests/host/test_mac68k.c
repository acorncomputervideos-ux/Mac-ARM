/* Host test for src/mac68k (68k applications: the trap dispatcher and the
 * Segment Loader):
 *
 *   test_mac68k ROM.rsrc System.rsrc TESTDIR [._Hello68k] [CARD.img ._Jotter]
 *
 * TESTDIR holds the hand-written programs from mk_mac68k_tests.py: memory
 * traps, a second code segment, Gestalt, trap addresses, Pack7, a 68k
 * filter procedure called back from Alert, and four ways to end badly.
 * With ._Hello68k (built with clang, sdk68k/), the real application runs
 * with scripted input: its window is drawn, a click leaves a mark, and
 * Command-Q quits it. With a card image (mksdimg.py --sample) and ._Jotter,
 * the text editor opens a document as the Finder gives it, saves it,
 * saves a new one through the Save dialog and opens it again through the
 * Open dialog, all with the File Manager on the real FAT driver. */
#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac68k/mac68k.h"
#include "toolbox/dialogs.h"
#include "toolbox/menus.h"
#include "toolbox/indigomenu.h"

static char asked_open[256];             /* what proc_request_open was given */
#include "toolbox/windows.h"
#include "toolbox/qdint.h"
#include "toolbox/resource.h"
#include "toolbox/sound.h"
#include "toolbox/nfdrag.h"
#include "toolbox/scrap.h"

#include "vfs_shims.h"

/* the keyboard layouts' setting (kchr.c): none here */
const char *settings_get(const char *key, const char *def) { (void)key; return def; }
void settings_set(const char *key, const char *value) { (void)key; (void)value; }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

/* ---- a network for Open Transport (opentransport.inc), made up here:
 * the stack's calls (net.h) answered by a small world: this machine at
 * 10.0.0.2, a router and DNS server at 10.0.0.1 (which refuses TCP),
 * a web server at 10.0.0.80 called example.com, and someone who calls
 * port 7007 once it listens, says a line and waits to hear it back.
 * Each call moves the world on a little, and the data comes in small
 * pieces, so that Open Transport's waiting and buffering are tried. */
#include "net.h"
#define FAKE_WEB 0x0A000050u
#define FAKE_ROUTER 0x0A000001u
enum { FC_FREE, FC_WEB, FC_REFUSED, FC_LISTENER, FC_CALLER, FC_UDP, FC_REAL, FC_GOPHER };
static const char fake_reply[] = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 1256\r\n\r\n";
static const char fake_said[] = "hello from the test\r\n";
/* a Gopher menu at 10.0.0.80:70, for programs tried from elsewhere (Geomys) */
static const char fake_gopher[] =
    "iA Gopher menu from the test harness\t\tfake\t70\r\n"
    "i \t\tfake\t70\r\n"
    "0About this server\t/about.txt\tgopher.test\t70\r\n"
    "1Another menu\t/more\tgopher.test\t70\r\n"
    ".\r\n";
static struct fake_conn {
    int kind, polls;
    enum tcp_state st;
    int err;
    char in[512];                   /* what the application sent */
    int inlen, out;                 /* how much of the reply it has had */
    bool fin;                       /* the application's FIN */
    uint16_t port;
    uint8_t dgram[512];
    int dlen, dwait;
    uint32_t dip;                   /* who was asked */
    int fd;                         /* FC_REAL: a socket on the host */
} fake[16];
static bool trying;                     /* NINEFOLD_TRY: unattended programs from elsewhere */
static int fake_listens, fake_callers, fake_echoed, fake_dns_asked, fake_web_requests;
static void fake_reset(void)
{
    memset(fake, 0, sizeof fake);
    fake_listens = fake_callers = fake_echoed = fake_dns_asked = fake_web_requests = 0;
}

static int fake_new(int kind)
{
    for (int i = 0; i < 16; i++)
        if (fake[i].kind == FC_FREE) {
            memset(&fake[i], 0, sizeof fake[i]);
            fake[i].kind = kind;
            return i;
        }
    return E_NOMEM;
}
static struct fake_conn *fake_of(int h) { return h >= 0 && h < 16 && fake[h].kind ? &fake[h] : NULL; }

bool net_ready(void) { return true; }
void net_get_config(struct net_config *c)
{
    memset(c, 0, sizeof *c);
    c->ip = 0x0A000002, c->mask = 0xFFFFFF00, c->gw = FAKE_ROUTER, c->dns = FAKE_ROUTER;
}
const uint8_t *net_mac(void) { static const uint8_t m[6] = { 2, 0, 0, 0, 0, 2 }; return m; }

int dns_lookup(const char *name, uint32_t *ip)
{
    static int asked;
    if (!strcmp(name, "example.com")) {
        if (asked++ % 2 == 0)
            return E_AGAIN;                 /* the answer takes a moment */
        *ip = FAKE_WEB;
        return 0;
    }
    unsigned a, b, c, d;
    if (sscanf(name, "%u.%u.%u.%u", &a, &b, &c, &d) == 4) {
        *ip = a << 24 | b << 16 | c << 8 | d;
        return 0;
    }
    if (trying && !strstr(name, ".invalid")) {  /* a program tried from elsewhere: any name is the web server */
        if (asked++ % 2 == 0)
            return E_AGAIN;
        fprintf(stderr, "  (looked up %s)\n", name);
        *ip = FAKE_WEB;
        return 0;
    }
    return E_NOENT;
}

/* NINEFOLD_TCP_BRIDGE="A.B.C.D:PORT=HOSTPORT": a connection to that
 * address goes to 127.0.0.1:HOSTPORT on the host, a real server (for
 * trying programs such as ssheven against one; nothing else uses it) */
static bool bridged(uint32_t ip, uint16_t port, uint16_t *hostport)
{
    const char *b = getenv("NINEFOLD_TCP_BRIDGE");
    unsigned a1, a2, a3, a4, p, hp;
    if (!b || sscanf(b, "%u.%u.%u.%u:%u=%u", &a1, &a2, &a3, &a4, &p, &hp) != 6)
        return false;
    *hostport = (uint16_t)hp;
    return ip == (a1 << 24 | a2 << 16 | a3 << 8 | a4) && port == p;
}

static int real_connect(uint16_t hostport)
{
    int h = fake_new(FC_REAL);
    if (h < 0)
        return h;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in sa = { .sin_family = AF_INET, .sin_port = htons(hostport) };
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (fd < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) < 0 ||
        (connect(fd, (struct sockaddr *)&sa, sizeof sa) < 0 && errno != EINPROGRESS)) {
        if (fd >= 0)
            close(fd);
        fake[h].st = TCP_CLOSED, fake[h].err = E_CONNREFUSED, fake[h].fd = -1;
        return h;
    }
    fake[h].fd = fd, fake[h].st = TCP_SYN_SENT;
    return h;
}

int tcp_connect(uint32_t ip, uint16_t port)
{
    uint16_t hp;
    if (bridged(ip, port, &hp))
        return real_connect(hp);
    int h = fake_new(ip == FAKE_WEB && port == 80 ? FC_WEB : ip == FAKE_WEB && port == 70 && trying ? FC_GOPHER : FC_REFUSED);
    if (h >= 0)
        fake[h].st = TCP_SYN_SENT;
    return h;
}
enum tcp_state tcp_state(int h)
{
    struct fake_conn *f = fake_of(h);
    if (!f)
        return TCP_CLOSED;
    if (f->kind == FC_REAL && f->st == TCP_SYN_SENT) {
        struct pollfd pf = { f->fd, POLLOUT, 0 };
        if (poll(&pf, 1, 0) == 1) {
            int e = 0;
            socklen_t l = sizeof e;
            getsockopt(f->fd, SOL_SOCKET, SO_ERROR, &e, &l);
            f->st = e ? TCP_CLOSED : TCP_ESTABLISHED;
            f->err = e ? E_CONNREFUSED : 0;
        }
        return f->st;
    }
    if (f->st == TCP_SYN_SENT && ++f->polls >= 3) {
        if (f->kind == FC_WEB || f->kind == FC_GOPHER)
            f->st = TCP_ESTABLISHED;
        else
            f->st = TCP_CLOSED, f->err = E_CONNREFUSED;
    }
    return f->st;
}
int tcp_error(int h) { struct fake_conn *f = fake_of(h); return f ? f->err : 0; }
size_t tcp_unsent(int h) { (void)h; return 0; }
bool tcp_peer(int h, uint32_t *ip, uint16_t *port)
{
    struct fake_conn *f = fake_of(h);
    if (!f)
        return false;
    *ip = f->kind == FC_WEB || f->kind == FC_GOPHER ? FAKE_WEB : f->kind == FC_CALLER ? 0x0A000009 : FAKE_ROUTER;
    *port = f->kind == FC_WEB ? 80 : f->kind == FC_GOPHER ? 70 : f->kind == FC_CALLER ? 50123 : 81;
    return true;
}
int tcp_send(int h, const void *data, size_t n)
{
    struct fake_conn *f = fake_of(h);
    if (!f || f->st != TCP_ESTABLISHED || f->fin)
        return E_NOTCONN;
    if (f->kind == FC_REAL) {
        ssize_t r = send(f->fd, data, n, MSG_NOSIGNAL | MSG_DONTWAIT);
        return r >= 0 ? (int)r : errno == EAGAIN ? E_AGAIN : E_NOTCONN;
    }
    if (n > 16)
        n = 16;                             /* a small window */
    if (f->inlen + (int)n > (int)sizeof f->in - 1)
        return E_AGAIN;
    memcpy(f->in + f->inlen, data, n);
    f->inlen += (int)n;
    f->in[f->inlen] = 0;
    if (f->kind == FC_WEB && strstr(f->in, "\r\n\r\n") && !strncmp(f->in, "HEAD / HTTP/1.0\r\n", 17))
        fake_web_requests++;
    if (f->kind == FC_CALLER && !strcmp(f->in, fake_said))
        fake_echoed++;
    return (int)n;
}
int tcp_recv(int h, void *buf, size_t cap)
{
    struct fake_conn *f = fake_of(h);
    if (!f)
        return E_NOTCONN;
    if (f->st == TCP_CLOSED)
        return f->err ? f->err : E_NOTCONN;
    if (f->kind == FC_REAL) {
        ssize_t r = recv(f->fd, buf, cap, MSG_DONTWAIT);
        return r >= 0 ? (int)r : errno == EAGAIN ? E_AGAIN : E_NOTCONN;
    }
    const char *say = f->kind == FC_WEB ? fake_reply : f->kind == FC_GOPHER ? fake_gopher : fake_said;
    bool ready = f->kind == FC_WEB ? strstr(f->in, "\r\n\r\n") != NULL || (trying && strstr(f->in, "\n\n")) : f->kind == FC_GOPHER ? strstr(f->in, "\r\n") != NULL : true;
    int len = (int)strlen(say);
    if (!ready)
        return E_AGAIN;
    if (f->out >= len) {
        /* the web server closes after its reply; the caller once it has
         * heard its line back */
        if (f->kind == FC_WEB || f->kind == FC_GOPHER || (f->kind == FC_CALLER && !strcmp(f->in, fake_said)))
            return 0;
        return E_AGAIN;
    }
    int n = len - f->out < 7 ? len - f->out : 7;
    if ((int)cap < n)
        n = (int)cap;
    memcpy(buf, say + f->out, (size_t)n);
    f->out += n;
    return n;
}
int tcp_shutdown(int h)
{
    struct fake_conn *f = fake_of(h);
    if (f && f->kind == FC_REAL && f->fd >= 0)
        shutdown(f->fd, SHUT_WR);
    if (f)
        f->fin = true;
    return 0;
}
int tcp_close(int h)
{
    struct fake_conn *f = fake_of(h);
    if (f && f->kind == FC_REAL && f->fd >= 0)
        close(f->fd);
    if (f)
        f->kind = FC_FREE;
    return 0;
}
void tcp_abort(int h) { tcp_close(h); }
int tcp_listen(uint16_t port)
{
    int h = fake_new(FC_LISTENER);
    if (h >= 0)
        fake[h].port = port, fake[h].st = TCP_LISTEN;
    fake_listens++;
    return h;
}
int tcp_accept(int l)
{
    struct fake_conn *f = fake_of(l);
    if (!f || f->kind != FC_LISTENER || f->port != 7007 || fake_callers || ++f->polls < 5)
        return E_AGAIN;
    int h = fake_new(FC_CALLER);
    if (h >= 0)
        fake[h].st = TCP_ESTABLISHED, fake_callers++;
    return h;
}

int udp_open(uint16_t port)
{
    int h = fake_new(FC_UDP);
    if (h >= 0)
        fake[h].port = port;
    return h;
}
void udp_close(int h) { tcp_close(h); }
int udp_send(int h, uint32_t ip, uint16_t port, const void *data, size_t n)
{
    struct fake_conn *f = fake_of(h);
    if (!f || f->kind != FC_UDP)
        return E_INVAL;
    if ((ip != FAKE_ROUTER && !trying) || port != 53 || n < 12 || n > 400)
        return 0;                           /* nobody answers (a program tried from elsewhere may ask its own server) */
    /* the DNS server's answer: the question back, and one A record */
    fake_dns_asked++;
    memcpy(f->dgram, data, n);
    f->dgram[2] = 0x81, f->dgram[3] = 0x80;
    f->dgram[7] = 1;
    static const uint8_t answer[16] = { 0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 0x0e, 0x10, 0, 4, 10, 0, 0, 80 };
    memcpy(f->dgram + n, answer, 16);
    f->dlen = (int)n + 16;
    f->dwait = 3;
    f->dip = ip;
    if (trying)
        fprintf(stderr, "  (asked %u.%u.%u.%u:53 by UDP, %d bytes)\n", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, (int)n);
    return (int)n;
}
int udp_recv(int h, void *buf, size_t cap, uint32_t *ip, uint16_t *port)
{
    struct fake_conn *f = fake_of(h);
    if (!f || !f->dlen || --f->dwait > 0)
        return E_AGAIN;
    int n = f->dlen < (int)cap ? f->dlen : (int)cap;
    memcpy(buf, f->dgram, (size_t)n);
    f->dlen = 0;
    *ip = f->dip;
    *port = 53;
    return n;
}

static uint64_t clock_us;
static uint64_t fake_now(void) { return clock_us; }

enum { MOVE, DOWN, UP, KEY, CMDKEY, SHIFTDOWN, SHIFTUP, SHOT, PAUSE };
struct step { int what, a, b; };
static struct step script[1024];
static int nscript, pos;
static void run_script(const struct step *s, int n) { memcpy(script, s, sizeof *s * (size_t)n); nscript = n; pos = 0; }
static int nested;                      /* another application runs while one waits in AESend */
static bool scripted;                   /* ... while NINEFOLD_TRY_TYPE's typing is still going */
static unsigned idle_waits;
static void dump_screen(const char *name);
static char shot_name[64];              /* SHOT: the screen saved as shot_name-N */
static void fake_wait(uint64_t timeout)
{
    clock_us += timeout ? timeout : 1000;
    if (trying && !scripted && timeout && pos >= nscript && ++idle_waits % 5000 == 0) {
        /* a modal dialog, most likely: Return, then Escape, so that a
         * dialog Return can't finish (a Save dialog with no folder to
         * save in) is cancelled rather than answered for ever */
        uint8_t k = idle_waits / 5000 % 2 ? '\r' : 0x1B;
        printf("  (still waiting with no input: %s pressed)\n", k == '\r' ? "Return" : "Escape");
        em_input_key(k, 0, true, false);
        em_input_key(k, 0, false, false);
    }
    /* the next step when the program waits; a program from elsewhere may
     * only ever poll (WaitNextEvent with no sleep while it is busy), so for
     * those, each poll too */
    if ((!timeout && !trying) || pos >= nscript || nested)
        return;
    struct step *s = &script[pos++];
    if (s->what == PAUSE) {             /* a second or two of waiting, as many times over */
        static int waited;
        if (++waited < 100 * s->a)
            pos--;
        else
            waited = 0;
        return;
    }
    if (s->what == SHOT) {              /* the program waits for input: the screen is as it shows it */
        char shot[96];
        snprintf(shot, sizeof shot, "%s-%d", shot_name, s->a);
        dump_screen(shot);
        return;
    }
    if (s->what == KEY || s->what == CMDKEY) {
        if (s->what == CMDKEY)
            em_input_modifiers(cmdKey);
        em_input_key((uint8_t)s->a, 0, true, false);
        em_input_key((uint8_t)s->a, 0, false, false);
        em_input_modifiers(0);
        return;
    }
    em_input_mouse_to(s->a, s->b);
    if (s->what == SHIFTDOWN || s->what == SHIFTUP) em_input_modifiers(shiftKey);
    if (s->what == DOWN || s->what == SHIFTDOWN) em_input_button(true, 0);
    if (s->what == UP || s->what == SHIFTUP) em_input_button(false, 0);
    if (s->what == SHIFTUP) em_input_modifiers(0);
}

static void logmsg(const char *m) { printf("  (%s)\n", m); }

/* Apple events reach the application running now, as the Process
 * Manager gives them to the process asking. */
static bool high_level(uint16_t mask, EventRecord *e, bool remove)
{
    return mac68k_high_level_event(mac68k_current, mask, e, remove);
}

/* ---- resource files ---- */
struct mem { const uint8_t *p; uint32_t n; };
static int rf_read(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    struct mem *m = ctx;
    if (off > m->n || n > m->n - off)
        return -1;
    memcpy(buf, m->p + off, n);
    return 0;
}
static uint8_t *slurp(const char *path, uint32_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *p = malloc((size_t)n);
    if (fread(p, 1, (size_t)n, f) != (size_t)n) { perror(path); exit(1); }
    fclose(f);
    *len = (uint32_t)n;
    return p;
}
static int16_t open_bytes(const uint8_t *p, uint32_t n, const char *name)
{
    struct mem *m = malloc(sizeof *m);
    *m = (struct mem){ p, n };
    struct res_io *io = malloc(sizeof *io);
    *io = (struct res_io){ rf_read, NULL, m, n, NULL };
    int16_t cur = CurResFile();
    int16_t r = OpenResFileWith(io, name);
    UseResFile(cur);
    CHECK(r > 0, "open %s", name);
    return r;
}
static int16_t open_path(const char *path)
{
    uint32_t n;
    uint8_t *p = slurp(path, &n);
    return open_bytes(p, n, path);
}
/* the resource fork out of an AppleDouble file (RFC 1740): entry 2 */
/* which AppleDouble file each resource file came from: a PowerPC
 * application's code is in the data fork beside it (9c) */
static struct { int16_t rf; char path[512]; } ad_paths[16];

static int16_t open_appledouble(const char *path)
{
    uint32_t n;
    uint8_t *p = slurp(path, &n);
    if (n < 26 || be32(p) != 0x00051607) { printf("FAIL %s is not AppleDouble\n", path); fails++; return -1; }
    int count = be16(p + 24);
    for (int i = 0; i < count; i++) {
        const uint8_t *e = p + 26 + 12 * i;
        if (be32(e) == 2) {
            int16_t rf = open_bytes(p + be32(e + 4), be32(e + 8), path);
            for (int k = 0; k < 16; k++)
                if (!ad_paths[k].rf || ad_paths[k].rf == rf) {
                    ad_paths[k].rf = rf;
                    snprintf(ad_paths[k].path, sizeof ad_paths[k].path, "%s", path);
                    break;
                }
            return rf;
        }
    }
    return -1;
}

static uint8_t *read_all(const char *path, uint32_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)(n > 0 ? n : 1));
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        b = NULL;
    }
    fclose(f);
    *len = (uint32_t)n;
    return b;
}

static bool is_ppc(int16_t rf)
{
    uint32_t off, len, stack;
    return rf > 0 && !mac68k_is_app(rf) && mac68k_is_ppc_app(rf, &off, &len, &stack);
}

static bool is_app(int16_t rf) { return rf > 0 && (mac68k_is_app(rf) || is_ppc(rf)); }

/* The host's library finder (9f): the "._" AppleDouble files in the
 * application's folder whose 'cfrg' has the library; its data fork is the
 * file of the same name without "._". */
static char lib_dir[512];
static int libs_found;
static bool hide_libs;                  /* as if the libraries weren't there */

static bool host_find_library(void *ctx, const char *name, struct mac68k_libcode *out)
{
    const char *dir = ctx;
    if (hide_libs)
        return false;
    DIR *d = opendir(dir);
    if (!d)
        return false;
    struct dirent *e;
    bool ok = false;
    while (!ok && (e = readdir(d))) {
        if (strncmp(e->d_name, "._", 2))
            continue;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        int16_t saved = CurResFile();
        int16_t rf = open_appledouble(path);
        UseResFile(saved);
        if (rf <= 0)
            continue;
        uint32_t off, len, cur, old, n = 0;
        if (mac68k_cfrg_library(rf, name, &off, &len, &cur, &old)) {
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name + 2);
            uint8_t *all = read_all(path, &n);
            if (all && off <= n) {
                if (!len || len > n - off)
                    len = n - off;
                memmove(all, all + off, len);
                *out = (struct mac68k_libcode){ all, len, cur, old };
                ok = true;
                libs_found++;
            } else {
                free(all);
            }
        }
        CloseResFile(rf);
        UseResFile(saved);
    }
    closedir(d);
    return ok;
}

static void host_release_library(void *ctx, uint8_t *data)
{
    (void)ctx;
    free(data);
}

/* Load the 68k or PowerPC application in resource file rf. For the
 * PowerPC, ._Name's data fork, Name, holds the code fragment. */
static int load_any(struct mac68k_app *a, int16_t rf, const char *name, char *why, int cap)
{
    if (mac68k_is_app(rf))
        return mac68k_load(a, rf, name, why, cap);
    uint32_t off = 0, len = 0, stack = 0, n = 0;
    if (!mac68k_is_ppc_app(rf, &off, &len, &stack)) {
        snprintf(why, (size_t)cap, "not an application");
        return -1;
    }
    char data[512] = "";
    for (int k = 0; k < 16; k++)
        if (ad_paths[k].rf == rf)
            snprintf(data, sizeof data, "%s", ad_paths[k].path);
    char *u = strstr(data, "._");
    if (u)
        memmove(u, u + 2, strlen(u + 2) + 1);
    uint8_t *code = read_all(data, &n);
    if (!code || off > n) {
        free(code);
        snprintf(why, (size_t)cap, "no data fork at %s", data);
        return -1;
    }
    if (!len || len > n - off)
        len = n - off;
    snprintf(lib_dir, sizeof lib_dir, "%s", data);
    char *slash = strrchr(lib_dir, '/');
    if (slash)
        *slash = 0;
    else
        snprintf(lib_dir, sizeof lib_dir, ".");
    static const struct mac68k_libfinder lf = { host_find_library, host_release_library, lib_dir };
    int r = mac68k_load_ppc(a, rf, name, code + off, len, stack, &lf, why, cap);
    free(code);
    if (!r)
        printf("  %s (PowerPC): code at %08x, data at %08x, %u imports, %u relocation instructions\n", name,
               a->frag.addr[0], a->frag.addr[1], a->frag.nimports, a->frag.nrelocs);
    return r;
}

/* how much it ran: instructions of its own processor, and Toolbox calls */
static unsigned long long ran(const struct mac68k_app *a)
{
    return (unsigned long long)(a->ppc ? a->pcpu.instructions : a->cpu.instructions);
}
static unsigned long long calls(const struct mac68k_app *a)
{
    return (unsigned long long)(a->ppc ? a->ppc_calls : a->traps);
}

#define SW 640
#define SH 480
static Ptr screen;
static uint32_t px(int x, int y)
{
    uint32_t a = screen + (uint32_t)(y * SW + x) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

static struct mac68k_app app;

static int16_t launch(int16_t rf, const char *name)
{
    char why[120] = "";
    /* On Ninefold each process has its own menu bar, and its windows close
     * when it ends; here applications run one after another, so the last
     * one's are put away first (a window left behind would ask for updates
     * forever, and its menus would answer the next one's keys). */
    for (WindowPtr w; (w = wm_first_window()) != 0;)
        IsDialogWindow(w) ? DisposeDialog(w) : DisposeWindow(w);
    ClearMenuBar();
    DrawMenuBar();                      /* as the Process Manager does */
    int r = load_any(&app, rf, name, why, sizeof why);
    CHECK(r == 0, "%s: load: %s", name, why);
    return (int16_t)r;
}

static void run_to_end(const char *name, uint64_t budget)
{
    unsigned long long start = ran(&app);
    while (mac68k_run(&app, 100000) && ran(&app) - start < budget)
        ;
    CHECK(app.done, "%s: still running after %llu instructions (pc %08x)", name, ran(&app) - start,
          app.ppc ? app.pcpu.pc : app.cpu.pc);
}

static void expect_crash(const char *dir, const char *file, const char *words)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, file);
    int16_t rf = open_path(path);
    if (launch(rf, file))
        return;
    run_to_end(file, 1000);
    CHECK(app.crashed && strstr(app.why, words), "%s: crashed (%d) because \"%s\", want \"%s\"", file,
          app.crashed, app.why, words);
    printf("  %s: \"...because %s\"\n", file, app.why);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Jotter: files ---- */
static void steps(const struct step *s, int n)
{
    run_script(s, n);
    for (int i = 0; i < 2000 && pos < nscript && !app.done; i++)
        mac68k_run(&app, 20000);
    for (int i = 0; i < 20 && !app.done; i++)        /* and let it finish what they started */
        mac68k_run(&app, 20000);
    CHECK(pos == nscript, "the script ran to its end (%d of %d steps)", pos, nscript);
}

static void typed(const char *text, struct step *s, int *n)
{
    for (; *text; text++)
        s[(*n)++] = (struct step){ KEY, (uint8_t)*text, 0 };
}

static bool title_is(const char *want)
{
    WindowPtr w = FrontWindow();
    if (!w)
        return false;
    Str255 t;
    GetWTitle(w, t);
    return t[0] == strlen(want) && !memcmp(t + 1, want, t[0]);
}

static int read_back(const char *path, char *buf, int cap)
{
    void *data;
    uint32_t len;
    if (vfs_read_file(path, &data, &len, (uint32_t)cap))
        return -1;
    memcpy(buf, data, len);
    kfree(data);
    return (int)len;
}

/* Find a resource in a resource fork's bytes (written separately from
 * resource.c, to check what it wrote). Returns its length, or -1. */
static int fork_find(const uint8_t *b, int n, uint32_t type, int16_t id, const uint8_t **out)
{
#define B32(p) ((uint32_t)(p)[0] << 24 | (uint32_t)(p)[1] << 16 | (uint32_t)(p)[2] << 8 | (p)[3])
#define B16(p) ((uint16_t)((p)[0] << 8 | (p)[1]))
    if (n < 16)
        return -1;
    uint32_t doff = B32(b), moff = B32(b + 4), dlen = B32(b + 8), mlen = B32(b + 12);
    if (doff + dlen > (uint32_t)n || moff + mlen > (uint32_t)n || mlen < 30)
        return -1;
    const uint8_t *m = b + moff, *tl = m + B16(m + 24);
    int nt = (int16_t)B16(tl) + 1;
    for (int i = 0; i < nt; i++) {
        const uint8_t *te = tl + 2 + 8 * i;
        if (B32(te) != type)
            continue;
        for (int j = 0; j <= (int16_t)B16(te + 4); j++) {
            const uint8_t *r = tl + B16(te + 6) + 12 * j;
            if ((int16_t)B16(r) != id)
                continue;
            const uint8_t *d = b + doff + (B32(r + 4) & 0xffffff);
            *out = d + 4;
            return (int)B32(d);
        }
    }
    return -1;
#undef B32
#undef B16
}

/* FindFolder (folder.rsrc), with the card mounted: Preferences is made
 * in ninefold/ when asked for, and its vRefNum and dirID are the File
 * Manager's own. */
static void test_find_folder(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/folder.rsrc", dir);
    vfs_mkdir("/boot/ninefold");
    vfs_delete("/boot/ninefold/Preferences");
    fm_changed();
    int16_t rf = open_path(path);
    if (launch(rf, "folder"))
        return;
    uint32_t a5 = app.a5;
    run_to_end("folder", 200000);
    CHECK(!app.crashed, "folder: ended normally (%s)", app.why);
    struct vfs_dirent pd;
    int16_t fv = 0;
    int32_t fpar;
    uint8_t fname[64];
    bool made = !vfs_stat("/boot/ninefold/Preferences", &pd) && pd.dir;
    bool same = made && !fm_path_spec("/boot/ninefold/Preferences", &fv, &fpar, fname) &&
                (int16_t)rd16(a5 - 64) == fv && (int32_t)rd32(a5 - 68) == fm_dir_id("/boot/ninefold/Preferences");
    CHECK((int16_t)rd32(a5 - 72) == 0 && made && same,
          "FindFolder(kOnSystemDisk, 'pref', kCreateFolder) makes ninefold/Preferences and finds it (%d, %d, vRefNum %d/%d, dirID %d)",
          (int16_t)rd32(a5 - 72), made, (int16_t)rd16(a5 - 64), fv, (int)rd32(a5 - 68));
    CHECK((int16_t)rd32(a5 - 76) == -43, "FindFolder of a type with no folder: fnfErr (%d)", (int16_t)rd32(a5 - 76));
    printf("  FindFolder: Preferences is vRefNum %d, dirID %d\n", (int16_t)rd16(a5 - 64), (int)rd32(a5 - 68));
    /* an alias to "p" in Preferences (not there): made, and resolved to the same FSSpec, with fnfErr */
    uint32_t alias = rd32(a5 - 204);
    CHECK((int16_t)rd32(a5 - 88) == 0 && alias && deref(alias) && rd16(deref(alias) + 4) == 76,
          "NewAliasMinimal makes an alias record (%d, size %u)", (int16_t)rd32(a5 - 88),
          alias && deref(alias) ? rd16(deref(alias) + 4) : 0);
    CHECK((int16_t)rd32(a5 - 92) == -43 && (int16_t)rd16(a5 - 290) == (int16_t)rd16(a5 - 64) &&
          rd32(a5 - 288) == rd32(a5 - 68) && rd16(a5 - 284) == 0x0170,
          "ResolveAlias gives back the FSSpec it was made from, and fnfErr for a file not there (%d)",
          (int16_t)rd32(a5 - 92));
    CHECK((int16_t)rd32(a5 - 96) == 0x100 && (int16_t)rd32(a5 - 100) == 0,
          "GetOutlinePreferred reads back SetOutlinePreferred(TRUE); IsOutline is FALSE (%x, %x)",
          (unsigned)rd32(a5 - 96), (unsigned)rd32(a5 - 100));
    CHECK((int16_t)rd32(a5 - 104) == -855 && rd32(a5 - 108) == 0,
          "HMGetHelpMenuHandle: no Help menu, hmHelpManagerNotInited (%d)", (int16_t)rd32(a5 - 104));
    printf("  aliases: NewAliasMinimal %d, ResolveAlias %d; outline preferred %x; Help menu %d\n",
           (int16_t)rd32(a5 - 88), (int16_t)rd32(a5 - 92), (unsigned)rd32(a5 - 96), (int16_t)rd32(a5 - 104));
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* The test card image, mounted as the card is (its first partition). */
static bool mount_card(const char *card)
{
    if (!load_image(card)) {
        CHECK(0, "no card image %s", card);
        return false;
    }
    mem_dev.nblocks = img_len / 512;
    uint32_t first = img[0x1be + 8] | img[0x1be + 9] << 8 | img[0x1be + 10] << 16 | (uint32_t)img[0x1be + 11] << 24;
    uint32_t count = img[0x1be + 12] | img[0x1be + 13] << 8 | img[0x1be + 14] << 16 | (uint32_t)img[0x1be + 15] << 24;
    bool ok = vfs_mount_fat(blockdev_partition(&mem_dev, "sd0p1", first, count)) == 0;
    CHECK(ok, "mount the card");
    return ok;
}

static void test_ppc_glue_files(void);

static void test_jotter(const char *card, const char *jotter)
{
    if (!mount_card(card))
        return;
    const char *doc = "/NINEBOOT/Jotter Note";
    CHECK(!vfs_write_file(doc, "first line\nsecond line\n", 23) &&
          !vfs_set_finder_info(doc, FOUR_CC('T', 'E', 'X', 'T'), FOUR_CC('N', 'f', 'J', 't'), 0),
          "a text document of Jotter's on the card");

    int16_t rf = open_appledouble(jotter);
    CHECK(rf > 0 && mac68k_is_app(rf), "Jotter is a 68k application");
    UseResFile(rf);
    if (rf <= 0 || launch(rf, "Jotter"))
        return;
    mac68k_files(&app, "/NINEBOOT", doc);       /* as the Finder opens a document */
    struct step none[] = { { MOVE, 300, 300 }, { MOVE, 300, 300 } };
    steps(none, 2);
    CHECK(!app.crashed, "Jotter: running (%s)", app.why);
    CHECK(title_is("Jotter Note"), "it opened the document the Finder gave it (AppParmHandle)");
    test_ppc_glue_files();

    /* type at the start, then Command-S: saved in place, with its LF line ends */
    struct step s1[40];
    int n = 0;
    typed("Hi! ", s1, &n);
    s1[n++] = (struct step){ CMDKEY, 's', 0 };
    s1[n++] = (struct step){ MOVE, 300, 300 };
    steps(s1, n);
    char buf[256];
    int len = read_back(doc, buf, sizeof buf);
    CHECK(len == 27 && !memcmp(buf, "Hi! first line\nsecond line\n", 27), "Command-S saved it (%d bytes: %.*s)",
          len, len > 0 ? len : 0, buf);

    /* and its state, in its resource fork (AddResource, CloseResFile) */
    struct vfs_dirent d;
    CHECK(!vfs_stat(doc, &d) && d.type == FOUR_CC('T', 'E', 'X', 'T') && d.creator == FOUR_CC('N', 'f', 'J', 't'),
          "its Finder info kept");
    int err;
    struct vfs_file *rf2 = vfs_open(doc, VFS_RSRC, &err);
    static uint8_t fork[4096];
    int flen = rf2 ? vfs_read(rf2, fork, sizeof fork) : -1;
    if (rf2)
        vfs_close(rf2);
    const uint8_t *st = NULL;
    int stlen = flen > 0 ? fork_find(fork, flen, FOUR_CC('J', 'S', 'T', 'A'), 128, &st) : -1;
    CHECK(stlen == 10 && st[4] == 0 && st[5] == 4 && st[6] == 0 && st[7] == 4,
          "a 'JSTA' resource in its resource fork, selection 4-4 (fork %d bytes, resource %d)", flen, stlen);

    /* close it, a new document, Command-S: the Save dialog; a name, Return */
    struct step s2[60];
    n = 0;
    s2[n++] = (struct step){ CMDKEY, 'w', 0 };
    s2[n++] = (struct step){ CMDKEY, 'n', 0 };
    typed("A new note.", s2, &n);
    s2[n++] = (struct step){ CMDKEY, 's', 0 };
    s2[n++] = (struct step){ MOVE, 300, 300 };
    typed("Saved Note", s2, &n);                /* replaces "untitled", selected */
    s2[n++] = (struct step){ KEY, 13, 0 };
    s2[n++] = (struct step){ MOVE, 300, 300 };
    steps(s2, n);
    CHECK(!app.crashed, "Jotter: still running (%s)", app.why);
    len = read_back("/NINEBOOT/Saved Note", buf, sizeof buf);
    CHECK(len == 11 && !memcmp(buf, "A new note.", 11), "saved through the Save dialog (%d bytes)", len);
    CHECK(!vfs_stat("/NINEBOOT/Saved Note", &d) && d.type == FOUR_CC('T', 'E', 'X', 'T') &&
          d.creator == FOUR_CC('N', 'f', 'J', 't'), "a TEXT file of Jotter's");
    CHECK(title_is("Saved Note"), "the window has its name");

    /* Command-O: the Open dialog, in the same folder; type "jot" to pick Jotter Note, Return */
    struct step s3[20];
    n = 0;
    s3[n++] = (struct step){ CMDKEY, 'w', 0 };
    s3[n++] = (struct step){ CMDKEY, 'o', 0 };
    s3[n++] = (struct step){ MOVE, 300, 300 };
    typed("jot", s3, &n);
    s3[n++] = (struct step){ KEY, 13, 0 };
    s3[n++] = (struct step){ MOVE, 300, 300 };
    steps(s3, n);
    CHECK(title_is("Jotter Note"), "opened through the Open dialog");

    /* its selection came back from its 'JSTA': typing goes in after "Hi! " */
    struct step s4[10];
    n = 0;
    typed("X", s4, &n);
    s4[n++] = (struct step){ CMDKEY, 's', 0 };
    s4[n++] = (struct step){ MOVE, 300, 300 };
    steps(s4, n);
    len = read_back(doc, buf, sizeof buf);
    CHECK(len == 28 && !memcmp(buf, "Hi! Xfirst line\nsecond line\n", 28),
          "the selection was restored from the resource (%d bytes: %.*s)", len, len > 0 ? len : 0, buf);

    if (getenv("MAC68K_SHOT_JOTTER")) {
        FILE *f = fopen(getenv("MAC68K_SHOT_JOTTER"), "wb");
        fprintf(f, "P6\n%d %d\n255\n", SW, SH);
        for (int y = 0; y < SH; y++)
            for (int x = 0; x < SW; x++) {
                uint32_t v = px(x, y);
                fputc((int)(v >> 16), f), fputc((int)(v >> 8 & 255), f), fputc((int)(v & 255), f);
            }
        fclose(f);
    }
    struct step q[] = { { CMDKEY, 'q', 0 } };
    run_script(q, 1);
    run_to_end("Jotter", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits it (%s)", app.why);
    printf("  Jotter: %llu instructions, %llu traps\n", (unsigned long long)app.cpu.instructions,
           (unsigned long long)app.traps);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Almanac, built with Retro68 (apps68k/retro68/almanac) ----
 * Its window (content at 60,70) lists the months in rows of 16 pixels
 * from 84; a selected row is inverted to its right end (x 360). */
static void drive(const struct step *s, int n)
{
    run_script(s, n);
    for (int i = 0; i < 400 && pos < nscript && !app.done; i++)
        mac68k_run(&app, 20000);
}
static bool row_selected(int row) { return px(356, 92 + 16 * row) == 0x000000; }
static void rows(char *out)
{
    out[0] = 0;
    for (int r = 0; r < 8; r++)
        strcat(out, row_selected(r) ? "#" : ".");
}

static void test_almanac(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Almanac is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Almanac")) {
        CloseResFile(rf);
        return;
    }
    char got[16];
    /* February, then Shift-click May: four months */
    struct step pick[] = { { DOWN, 150, 108 }, { UP, 150, 108 }, { MOVE, 150, 108 }, { MOVE, 150, 108 },
                           { SHIFTDOWN, 150, 156 }, { SHIFTUP, 150, 156 }, { MOVE, 150, 156 }, { MOVE, 150, 156 } };
    drive(pick, 8);
    CHECK(!app.crashed, "Almanac runs (%s)", app.why);
    rows(got);
    CHECK(!strcmp(got, ".####..."), "click February, Shift-click May: %s", got);
    /* a double-click on July selects it alone */
    struct step dbl[] = { { DOWN, 150, 188 }, { UP, 150, 188 }, { DOWN, 150, 188 }, { UP, 150, 188 },
                          { MOVE, 150, 188 }, { MOVE, 150, 188 } };
    drive(dbl, 6);
    rows(got);
    CHECK(!strcmp(got, "......#."), "double-click July: %s", got);
    /* the scroll bar's down arrow scrolls a row: July moves up */
    struct step arrow[] = { { DOWN, 368, 204 }, { UP, 368, 204 }, { MOVE, 368, 204 }, { MOVE, 368, 204 } };
    drive(arrow, 4);
    rows(got);
    CHECK(!strcmp(got, ".....#.."), "the down arrow scrolls the list: %s", got);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Almanac", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Almanac (%s)", app.why);
    printf("  Almanac%s: %llu instructions, %llu Toolbox calls\n", app.ppc ? " (PowerPC)" : "", ran(&app),
           calls(&app));
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Abacus and AbacusLib, built with Retro68 (apps68k/retro68/abacus):
 * PowerPC shared libraries (9f). Its dialog's lines are items 2 to 6. */
static bool line_is(int16_t item, const char *want);
static bool line_starts(int16_t item, const char *want);
static bool line_has(int16_t item, const char *want);
static const char *line_text(int16_t item);

static void test_abacus(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Abacus is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);

    /* without AbacusLib beside it, it doesn't start, and says why */
    char why[200] = "";
    hide_libs = true;
    int r = load_any(&app, rf, "Abacus", why, sizeof why);
    hide_libs = false;
    CHECK(r != 0 && strstr(why, "\"AbacusLib\""), "Abacus without AbacusLib: %d, \"%s\"", r, why);
    if (!r)
        mac68k_unload(&app);
    printf("  Abacus without its library: \"...because %s\"\n", why);

    int found = libs_found;
    wr32(0x0A78, 0);                    /* ApplScratch: AbacusLib's term routine writes there */
    wr32(0x0A7C, 0);
    if (launch(rf, "Abacus")) {
        CloseResFile(rf);
        return;
    }
    CHECK(libs_found == found + 1, "AbacusLib was found beside Abacus (%d)", libs_found - found);
    int n = app.ppc_nlibs;
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Abacus runs (%s)", app.why);
    CHECK(line_is(2, "AbacusLib: gcd(1071, 462) = 21, 12! = 479001600"), "calls into AbacusLib");
    CHECK(line_is(3, "MathLib: sqrt(2) = 1.414214, sin(30\xA1) = 0.500000"), "MathLib's sqrt and sin");
    CHECK(line_is(4, "1000 saved at 5% for 10 years: 1628.89"), "AbacusLib uses MathLib's pow");
    CHECK(line_is(5, "Found by name: AbacusLib 1.0, 8 symbols, 4 calls"),
          "GetSharedLibrary finds the same copy, started by its init routine");
    CHECK(line_is(6, "Asked for NoSuchLib: error -2804"), "a missing library is cfragNoLibraryErr");
    /* Return works it all out again: the library's count carries on */
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    CHECK(line_is(5, "Found by name: AbacusLib 1.0, 8 symbols, 8 calls"), "AbacusLib keeps its data");
    CHECK(app.ppc_nlibs == n, "GetSharedLibrary and CloseConnection leave the loaded libraries as they were (%d, %d)",
          n, app.ppc_nlibs);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Abacus", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Abacus (%s)", app.why);
    CHECK(rd32(0x0A78) == 0x41624C62 && rd32(0x0A7C) == 8, "AbacusLib's term routine ran as Abacus quit (%08x %u)",
          rd32(0x0A78), rd32(0x0A7C));
    printf("  Abacus (PowerPC): %d code fragments, %llu instructions, %llu Toolbox calls\n", app.ppc_nlibs,
           ran(&app), calls(&app));
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Wire, built with Retro68 (apps68k/retro68/wire): Open Transport,
 * over the made-up network above. Its dialog's lines are items 2 to 9. */
static bool wire_wait(int16_t item, const char *want)
{
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    for (int i = 0; i < 100 && !app.done && !line_is(item, want); i++)
        drive(idle, 2);
    return line_is(item, want);
}

static void test_wire(const char *path, bool ppc)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Wire is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    fake_reset();
    if (launch(rf, "Wire")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Wire runs (%s)", app.why);
    CHECK(line_is(2, "Interface: 10.0.0.2, mask 255.255.255.0, router 10.0.0.1, DNS 10.0.0.1, MTU 1500"),
          "OTInetGetInterfaceInfo");
    CHECK(line_is(3, "DNS: example.com is 10.0.0.80"), "OTInetStringToAddress waits for the answer");
    CHECK(line_is(4, "TCP (sync): HTTP/1.1 200 OK (66 bytes, released: state 2)"),
          "a synchronous, blocking endpoint: OTConnect, OTSnd, OTRcv to kOTLookErr, T_ORDREL, both releases");
    CHECK(fake_web_requests >= 1, "the whole request was sent (%d)", fake_web_requests);
    CHECK(line_is(6, "UDP: asked 10.0.0.1 port 53 myself: example.com is 10.0.0.80 (45 bytes)"),
          "OTSndUData and OTRcvUData: a DNS question by hand");
    CHECK(fake_dns_asked == 1, "one datagram to the DNS server (%d)", fake_dns_asked);
    CHECK(line_is(8, "Utilities: strings, memory, LIFO lists, atomic add, addresses, time: 10 of 10 agree"),
          "OTStrCopy, OTMemcmp, OTLIFO..., OTAtomicAdd32, OTInetStringToHost, time stamps");
    CHECK(wire_wait(5, "Async: open, bind, connect, data, release: HTTP/1.1 200 OK"),
          "an asynchronous endpoint, its notifier doing everything: T_OPENCOMPLETE, T_BINDCOMPLETE, a DNS address, "
          "T_CONNECT, T_DATA, T_ORDREL");
    CHECK(fake_web_requests == 2, "two requests, each sent whole (%d)", fake_web_requests);
    CHECK(wire_wait(9, "Errors: nowhere.invalid -3170 (kOTBadNameErr); router port 81: T_DISCONNECT, reason 61 (refused)"),
          "a name that isn't there; a refused connection: OTLook gives T_DISCONNECT, OTRcvDisconnect the reason");
    CHECK(wire_wait(7, "Server: listening on port 7007, 1 caller, the last said \"hello from the test\""),
          "a listener's notifier: T_LISTEN, OTListen, OTAccept on a worker that echoes, then T_ORDREL");
    CHECK(fake_listens == 1 && fake_callers == 1 && fake_echoed == 1, "the caller heard itself (%d %d %d)",
          fake_listens, fake_callers, fake_echoed);
    /* Again: it all works again, with new endpoints */
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    CHECK(line_is(4, "TCP (sync): HTTP/1.1 200 OK (66 bytes, released: state 2)") && fake_web_requests >= 2,
          "again: the synchronous connection (%d)", fake_web_requests);
    CHECK(wire_wait(5, "Async: open, bind, connect, data, release: HTTP/1.1 200 OK") && fake_web_requests == 4,
          "again: the asynchronous one (%d)", fake_web_requests);
    int open = 0;
    for (int i = 0; i < 16; i++)
        open += fake[i].kind != FC_FREE;
    CHECK(open == 1, "only the listener is still open (%d)", open);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Wire", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Wire (%s)", app.why);
    printf("  Wire (%s): Open Transport, %llu instructions, %llu calls\n", ppc ? "PowerPC" : "68k", ran(&app),
           calls(&app));
    mac68k_unload(&app);
    open = 0;
    for (int i = 0; i < 16; i++)
        open += fake[i].kind != FC_FREE;
    CHECK(open == 0, "quitting closes the listener (%d open)", open);
    CloseResFile(rf);
}

/* ---- Loom, built with Retro68 (apps68k/retro68/loom): Tally's thread
 * checks in a 68k application, through Ninefold's Thread Manager glue. */
static void test_loom(const char *path)
{
    static const char *want = "Threads: ababab|z, results 1001 2001 77, sums 13.5 6.75: all agree";
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Loom is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    fake_reset();
    if (launch(rf, "Loom")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Loom runs (%s)", app.why);
    CHECK(line_is(2, want), "68k threads: NewThread, yields, terminators, a switcher, states, a pool (%s)", line_text(2));
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    CHECK(!app.crashed && line_is(2, want), "again: new threads agree too (%s)", line_text(2));
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Loom", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Loom (%s)", app.why);
    printf("  Loom (68k): Thread Manager, %llu instructions, %llu calls\n", ran(&app), calls(&app));
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Metronome, built with Retro68 (apps68k/retro68/metronome): Time
 * Manager tasks (a drift-free one priming itself, a one-shot, one taken
 * out early) and a VBL task, checked by the program against the clock. */
static void test_metronome(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Metronome is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    fake_reset();
    if (launch(rf, "Metronome")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    const char *t = line_text(2);
    size_t n = strlen(t);
    CHECK(!app.crashed, "Metronome runs (%s)", app.why);
    CHECK(n > 11 && !strcmp(t + n - 11, ": all agree"), "Time Manager and VBL tasks (%s)", t);
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    t = line_text(2);
    n = strlen(t);
    CHECK(!app.crashed && n > 11 && !strcmp(t + n - 11, ": all agree"), "again (%s)", t);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Metronome", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Metronome (%s)", app.why);
    printf("  Metronome (68k): %s\n", t);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Porter, built with Retro68 (apps68k/retro68/porter): the Drag
 * Manager's calls and errors, then its crate dragged into the Dock window
 * (tracking messages, the hilite, a promised flavour) and onto the
 * desktop, where it isn't accepted. */
static void test_porter(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Porter is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    fake_reset();
    if (launch(rf, "Porter")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    const char *t = line_text(4);
    size_t n = strlen(t);
    CHECK(!app.crashed, "Porter runs (%s)", app.why);
    CHECK(n > 11 && !strcmp(t + n - 11, ": all agree"), "Drag Manager calls (%s)", t);
    printf("  Porter (68k): %s\n", t);
    /* the crate (global 56,66 to 152,106) into the Dock (content 40,200 to 600,320) */
    struct step drop[] = { { DOWN, 104, 86 }, { MOVE, 110, 90 }, { MOVE, 200, 150 }, { MOVE, 300, 250 },
                           { MOVE, 302, 252 }, { UP, 302, 252 }, { MOVE, 302, 252 }, { MOVE, 303, 252 } };
    drive(drop, 8);
    t = line_text(1);
    n = strlen(t);
    CHECK(!app.crashed && n > 11 && !strcmp(t + n - 11, ": all agree"), "dropped in the Dock (%s)", t);
    printf("  Porter (68k): %s\n", t);
    struct step away[] = { { DOWN, 104, 86 }, { MOVE, 110, 90 }, { MOVE, 300, 400 }, { UP, 300, 400 },
                           { MOVE, 300, 400 }, { MOVE, 301, 400 } };
    drive(away, 6);
    t = line_text(1);
    CHECK(!app.crashed && !strcmp(t, "Not accepted there (-1857)"), "dropped on the desktop (%s)", t);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Porter", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Porter (%s)", app.why);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Herald, built with Retro68 (apps68k/retro68/herald): the Notification
 * Manager's errors, a request's response (at once here: no alert is
 * shown), NMRemove, and a response of -1 taking the request out. */
static void test_herald(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Herald is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    fake_reset();
    if (launch(rf, "Herald")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    const char *t = line_text(2);
    size_t n = strlen(t);
    CHECK(!app.crashed, "Herald runs (%s)", app.why);
    CHECK(n > 11 && !strcmp(t + n - 11, ": all agree"), "Notification Manager (%s)", t);
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    t = line_text(2);
    n = strlen(t);
    CHECK(!app.crashed && n > 11 && !strcmp(t + n - 11, ": all agree"), "again (%s)", t);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Herald", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Herald (%s)", app.why);
    printf("  Herald (68k): %s\n", t);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Relay, built with Retro68 (apps68k/retro68/relay): MacTCP's
 * driver, over the made-up network. Its lines are items 3 to 7. */
static bool relay_wait(int16_t item, const char *want, bool prefix)
{
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    for (int i = 0; i < 100 && !app.done; i++) {
        const char *t = line_text(item);
        if (prefix ? !strncmp(t, want, strlen(want)) : !strcmp(t, want))
            break;
        drive(idle, 2);
    }
    return prefix ? line_starts(item, want) : line_is(item, want);
}

static void test_relay(const char *path, bool ppc)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Relay is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    fake_reset();
    if (launch(rf, "Relay")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Relay runs (%s)", app.why);
    CHECK(line_is(3, "MacTCP: driver -65, this machine 10.0.0.2, mask 255.255.255.0"),
          "PBOpen of .IPP, and ipctlGetAddr");
    CHECK(line_is(4, "Client (sync): HTTP/1.1 200 OK (66 bytes; state 8 while open; then -23005 (closing), closed 0)"),
          "synchronous TCPActiveOpen, TCPSend from a gather list, TCPStatus, TCPRcv to connectionClosing, TCPClose");
    CHECK(line_is(7, "Errors: port 81 at 10.0.0.1: -23015 (openFailed); UDP with no buffer: -23013; a bad stream: -23010"),
          "a refused connection is openFailed; UDPCreate without a buffer is invalidBufPtr; a stream that isn't one "
          "is invalidStreamPtr");
    CHECK(line_is(10, "UDP: port 49155 asked 10.0.0.1:53 for relay.ninefold, 10.0.0.1 answered 10.0.0.80 (48 bytes, "
                      "in the stream's buffer); ASR 1; released") && fake_dns_asked == 1,
          "UDP (0.64): UDPCreate gives a port; UDPWrite sends a DNS question from a write data structure; the "
          "notification routine hears UDPDataArrival once; UDPRead lends the answer from the stream's buffer, "
          "with who sent it; UDPBfrReturn; UDPRelease gives the buffer back (%d)", fake_dns_asked);
    CHECK(line_is(11, "Resolver: example.com: cacheFault, then 10.0.0.80 as example.com (result routine 1); "
                      "10.0.0.1: 10.0.0.1; nowhere.invalid: -23045 (both at once); ADDRTOSTR \"10.0.0.80\"; closed"),
          "the name resolver (0.65): the 'dnrp' code from the System resources, called as C calls it; StrToAddr "
          "asks and the result routine is called with the answer; an address and an unknown name are answered at "
          "once (authNameErr); AddrToStr; CloseResolver");
    CHECK(relay_wait(5, "Async: HTTP/1.1 200 OK (66 bytes in ", true) &&
              line_has(5, " lent buffers; ended -23005; ASR: ") && line_has(5, ", 1 closing; 4 completions)"),
          "PBControlAsync: ioResult in progress, then done; TCPNoCopyRcv and TCPRcvBfrReturn; the ASR told of the "
          "other side closing before the receive that ended; the completion routine called for each of the four "
          "calls with the parameter block in A0 (through a register-based routine descriptor, built for the PowerPC)");
    CHECK(relay_wait(6, "Server: listening on port 7007, 1 caller, the last said \"hello from the test\"", false),
          "an asynchronous TCPPassiveOpen, an echo from lent buffers, and listening again");
    CHECK(fake_callers == 1 && fake_echoed == 1 && fake_web_requests == 2, "the bytes that crossed (%d %d %d)",
          fake_callers, fake_echoed, fake_web_requests);
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    CHECK(line_is(4, "Client (sync): HTTP/1.1 200 OK (66 bytes; state 8 while open; then -23005 (closing), closed 0)"),
          "again");
    CHECK(relay_wait(5, "Async: HTTP/1.1 200 OK (66 bytes in ", true) && fake_web_requests == 4,
          "again, asynchronously (%d)", fake_web_requests);
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Relay", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Relay (%s)", app.why);
    printf("  Relay (%s): MacTCP, %llu instructions, %llu Toolbox calls\n", ppc ? "PowerPC" : "68k", ran(&app), calls(&app));
    mac68k_unload(&app);
    int open = 0;
    for (int i = 0; i < 16; i++)
        open += fake[i].kind != FC_FREE;
    CHECK(open == 0, "its connections are closed (%d open)", open);
    CloseResFile(rf);
}

/* ---- Tally, built with Retro68 (apps68k/retro68/tally): StdCLib. Every
 * C library call it makes is imported from "StdCLib", which Ninefold
 * supplies. Its dialog's lines are items 2 to 6. */
static void test_tally(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Tally is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Tally")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Tally runs (%s)", app.why);
    CHECK(line_is(2, "sprintf: 3.14159 | 2.718e+00 | 0x2a | -00042"), "sprintf through StdCLib");
    CHECK(line_is(3, "File: 5 lines (31 bytes) read back, sum 18.75, strtod 1500"),
          "fopen, fprintf, fgets, sscanf, fseek, ftell, strtod");
    CHECK(line_is(4, "qsort: 1 3 7 19 42 88; bsearch finds 19 at 3"), "qsort and bsearch call back into Tally");
    CHECK(line_is(5, "Missing file: NULL, errno 2 (No such file or directory)"), "errno, imported as data, and strerror");
    CHECK(line_starts(6, "Today: ") && line_has(6, "(run 1)"), "time, localtime, strftime");
    CHECK(line_starts(8, "Low memory: Tally, menu bar 20, mouse ") && line_has(8, ": all agree"),
          "InterfaceLib's low-memory accessors agree with direct reads (Ticks, CurApName, ApplScratch, DAStrings, Mouse)");
    CHECK(line_is(9, "Threads: ababab|z, results 1001 2001 77, sums 13.5 6.75: all agree"),
          "ThreadsLib: threads take turns, keep their own registers, end with results, terminators, switcher, pool");
    struct step again[] = { { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(again, 3);
    CHECK(line_has(6, "(run 2)") && line_is(9, "Threads: ababab|z, results 1001 2001 77, sums 13.5 6.75: all agree") && line_is(3, "File: 5 lines (31 bytes) read back, sum 18.75, strtod 1500"),
          "again: the file is written afresh");
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Tally", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Tally (%s)", app.why);
    printf("  Tally (PowerPC): StdCLib, %llu instructions, %llu calls\n", ran(&app), calls(&app));
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Interest, built with Retro68 (apps68k/retro68/interest): SANE ----
 * Its dialog's result lines are items 8 to 11; the amount field (item 3)
 * starts selected, so typing replaces it. */
static bool line_of(WindowPtr d, int16_t item, const char *want)
{
    int16_t type;
    Handle h;
    Rect box;
    uint8_t text[256];
    if (!d)
        return false;
    GetDialogItem(d, item, &type, &h, &box);
    GetDialogItemText(h, text);
    text[text[0] + 1] = 0;
    bool same = strlen(want) == text[0] && !memcmp(text + 1, want, text[0]);
    if (!same)
        printf("  (dialog item %d: \"%s\")\n", item, (const char *)text + 1);
    return same;
}
static bool line_is(int16_t item, const char *want) { return line_of(FrontWindow(), item, want); }

/* the front dialog's item as a C string */
static const char *line_text(int16_t item)
{
    static uint8_t text[257];
    int16_t type;
    Handle h;
    Rect box;
    text[0] = 0;
    if (!FrontWindow())
        return "";
    GetDialogItem(FrontWindow(), item, &type, &h, &box);
    GetDialogItemText(h, text);
    text[text[0] + 1] = 0;
    return (const char *)text + 1;
}
static bool line_starts(int16_t item, const char *want)
{
    const char *t = line_text(item);
    bool ok = !strncmp(t, want, strlen(want));
    if (!ok)
        printf("  (dialog item %d: \"%s\")\n", item, t);
    return ok;
}
static bool line_has(int16_t item, const char *want)
{
    const char *t = line_text(item);
    bool ok = strstr(t, want) != NULL;
    if (!ok)
        printf("  (dialog item %d: \"%s\")\n", item, t);
    return ok;
}

static void test_interest(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(rf > 0 && mac68k_is_app(rf), "Interest is a 68k application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Interest")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 300, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Interest runs (%s)", app.why);
    /* 100000 at 6.5% for 30 years */
    CHECK(line_is(8, "Monthly payment: 632.07"), "Interest: the monthly payment");
    CHECK(line_is(9, "Paid in all: 227544.49"), "Interest: paid in all");
    CHECK(line_is(10, "Of which interest: 127544.49"), "Interest: the interest");
    CHECK(line_is(11, "Saved instead, it grows to: 699179.80"), "Interest: compounded");
    /* type a new amount, then Return */
    struct step s[16];
    int n = 0;
    typed("250000\r", s, &n);
    s[n++] = (struct step){ MOVE, 300, 300 };
    drive(s, n);
    CHECK(line_is(8, "Monthly payment: 1580.17"), "Interest: 250000 typed in, Return");
    n = 0;
    typed("x\r", s, &n);
    drive(s, n);
    CHECK(line_is(8, "Please type a number in each box."), "Interest: not a number");
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Interest", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Interest (%s)", app.why);
    printf("  Interest: %llu instructions, %llu traps\n", (unsigned long long)app.cpu.instructions,
           (unsigned long long)app.traps);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Plotter, built with Retro68 for a 68881 (apps68k/retro68/plotter) ----
 * Its values, worked out with coprocessor instructions, must be the true
 * ones to twelve places; its count of points in the Mandelbrot set must be
 * the host's, worked out the same way in the same 80-bit format (the x87's
 * on an x86 host); and the plot must be drawn. */
/* the same in double, as the 68040 build of Plotter works (FDADD...) */
static long plotter_count_double(void)
{
    long count = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 96; x++) {
            volatile double cx = -2.2 + x * (3.0 / 96), cy = 1.0 - y * (2.0 / 64);
            volatile double zx = 0, zy = 0;
            int i = 0;
            while (i < 64 && zx * zx + zy * zy <= 4.0) {
                double t = zx * zx - zy * zy + cx;
                zy = 2 * zx * zy + cy;
                zx = t;
                i++;
            }
            count += i == 64;
        }
    return count;
}

static long plotter_count(void)
{
    long count = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 96; x++) {
            volatile long double cx = -2.2L + x * (3.0L / 96), cy = 1.0L - y * (2.0L / 64);
            volatile long double zx = 0, zy = 0;
            int i = 0;
            while (i < 64 && zx * zx + zy * zy <= 4.0L) {
                long double t = zx * zx - zy * zy + cx;
                zy = 2 * zx * zy + cy;
                zx = t;
                i++;
            }
            count += i == 64;
        }
    return count;
}

static void test_plotter(const char *path, bool m68040)
{
    int16_t rf = open_appledouble(path);
    CHECK(rf > 0 && mac68k_is_app(rf), "Plotter is a 68k application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Plotter")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 300, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Plotter runs (%s)", app.why);
    CHECK(line_is(1, "Square root of 2: 1.414213562373"), "Plotter: FSQRT");
    CHECK(line_is(2, "Pi, from the constant ROM: 3.141592653590"), "Plotter: FMOVECR");
    CHECK(line_is(3, "sin 1 + cos 1: 1.381773290676"), "Plotter: FSIN, FCOS");
    CHECK(line_is(4, "e: 2.718281828459"), "Plotter: FETOX");
#if defined(__x86_64__) || defined(__i386__)
    char want[64];
    snprintf(want, sizeof want, "Points in the Mandelbrot set: %ld", m68040 ? plotter_count_double() : plotter_count());
    CHECK(line_is(5, want), m68040 ? "Plotter for the 68040: the Mandelbrot set's points with FDADD, FDSUB, FDMUL, as in "
                                     "the host's double"
                                   : "Plotter: the Mandelbrot set's points, as on the x87");
#endif
    /* the plot (content at 60,50; the box at 84,104 in it; 2 pixels a point):
     * c = -0.2 is inside, c = -2.2 + i is not */
    CHECK(px(60 + 84 + 2 * 64, 50 + 104 + 2 * 32) == 0x000000, "Plotter: a point in the set is black");
    CHECK(px(60 + 84 + 4, 50 + 104 + 4) != 0x000000, "Plotter: a point outside is not");
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Plotter", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Plotter (%s)", app.why);
    printf("  Plotter%s: %llu instructions, %llu traps\n", m68040 ? " (68040)" : "", (unsigned long long)app.cpu.instructions,
           (unsigned long long)app.traps);
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Gazette, built with Retro68 (apps68k/retro68/gazette): milestone 8i's Toolbox ---- */
static void test_gazette(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(rf > 0 && mac68k_is_app(rf), "Gazette is a 68k application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Gazette")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 300, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Gazette runs (%s)", app.why);
    CHECK(line_is(1, "Tuesday, December 8, 2026"), "Gazette: IUDateString, long");
    CHECK(line_is(2, "12/8/26 1:05 PM, inches, itl0 and itl1"), "Gazette: short date, IUTimeString, IUMetric, IUGetIntl");
    CHECK(line_is(3, "Apple apple banana \x83" "clair eclair zebra"), "Gazette: IUMagString's order");
    CHECK(line_is(4, "Process: Gazette, an APPL, found in the list of 1"), "Gazette: Process Manager");
    CHECK(line_is(5, "Scrap: 24 bytes back, \"Hello from the clipboard\"; no PICT: -102"), "Gazette: Scrap Manager");
    CHECK(line_is(6, "PackBits: 64 bytes to 20, unpacked the same; StuffHex CAFE"), "Gazette: PackBits, UnpackBits, StuffHex");
    CHECK(line_is(7, "StringToDate: 12/25/2026, a Friday, day 359; 10 characters, status 2"), "Gazette: Script Manager dates");
    CHECK(line_is(8, "KeyTranslate: Aq; a senten\xc9 (truncated); time goes on"), "Gazette: KeyTranslate, TruncString, Microseconds");
    CHECK(line_is(9, "TempNewHandle: 1000 bytes (the size is right); some free"), "Gazette: temporary memory");
    CHECK(line_is(11, "Print Manager: PrError 0, a page of 540 x 720 at 72 dpi; a standard filter"),
          "Gazette: Print Manager (the PDF printer), GetStdFilterProc");
    struct step q[] = { { CMDKEY, 'q', 0 } };
    run_script(q, 1);
    run_to_end("Gazette", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Gazette (%s)", app.why);
    printf("  Gazette: %llu instructions, %llu traps\n", (unsigned long long)app.cpu.instructions,
           (unsigned long long)app.traps);
    mac68k_unload(&app);
    CloseResFile(rf);
}


/* ---- Courier, built with Retro68 (apps68k/retro68/courier): Apple events ----
 * It is high-level-event aware, so it is sent Open Application when it
 * starts; it installs handlers, sends itself events, and is then sent Open
 * Documents while it runs, as the Finder does. Command-Q sends it Quit. */
static void test_courier(const char *path)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Courier is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Courier")) {
        CloseResFile(rf);
        return;
    }
    CHECK(app.ae_aware, "Courier's SIZE says it takes high-level events");
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 300, 300 } };
    drive(idle, 2);
    CHECK(!app.crashed, "Courier runs (%s)", app.why);
    CHECK(line_is(1, "Gestalt: Apple events are there"), "Courier: Gestalt 'evnt'");
    CHECK(line_is(2, "Open Application (refcon 7)"), "Courier: oapp delivered");
    CHECK(line_is(3, "Handlers: 6 installed, oapp's found again, none for 'none'"), "Courier: AEGetEventHandler");
    CHECK(line_is(4, "Ping 41: pong 42"), "Courier: AESend to itself, kAEWaitReply");
    CHECK(line_is(5, "An event with no handler: AESend 0, the reply's error -1708"), "Courier: errAEEventNotHandled");
    void *data;
    uint32_t len;
    if (!vfs_read_file("/NINEBOOT/Jotter Note", &data, &len, 4096)) {
        CHECK(mac68k_open_document(&app, "/NINEBOOT/Jotter Note"), "Open Documents is sent to it while it runs");
        drive(idle, 2);
        CHECK(line_is(6, "Open Documents: Jotter Note (1 document)"), "Courier: odoc with an FSSpec");
    } else {
        printf("  (no card mounted: Open Documents while running was not tried)\n");
    }
    struct step q[] = { { CMDKEY, 'q', 0 } };
    run_script(q, 1);
    run_to_end("Courier", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Courier through its quit handler (%s)", app.why);
    printf("  Courier%s: %llu instructions, %llu Toolbox calls\n", app.ppc ? " (PowerPC)" : "", ran(&app),
           calls(&app));
    mac68k_unload(&app);
    CloseResFile(rf);
}

static const char *outdir;

static bool has_bytes(const void *data, uint32_t len, const char *what, size_t n)
{
    const char *d = data;
    for (uint32_t i = 0; i + n <= len; i++)
        if (!memcmp(d + i, what, n))
            return true;
    return false;
}

/* ---- Poster, built with Retro68 (apps68k/retro68/poster): Colour
 * QuickDraw's devices, an offscreen world, and printing to PDF ----
 * Its window's content is at (40, 50): the poster (500 x 306) above a
 * status line. */
static void test_poster(const char *path, bool ppc)
{
    int16_t rf = open_appledouble(path);
    CHECK(is_app(rf), "Poster is an application");
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Poster")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 }, { MOVE, 300, 300 } };
    drive(idle, 3);
    CHECK(!app.crashed, "Poster runs (%s)", app.why);
    /* the sun at the middle of the poster */
    uint32_t sun = px(40 + 250, 50 + 153);
    CHECK(sun >> 16 > 0xF0 && (sun >> 8 & 0xFF) > 0xC0 && (sun & 0xFF) < 0x40, "Poster: the sun, in RGB (%06x)", sun);
    /* the GWorld's tile, written pixel by pixel, copied to the window at (392, 230) */
    CHECK(px(40 + 392 + 1, 50 + 230 + 1) == 0x023C04, "Poster: the GWorld's pixels reach the window (%06x)",
          px(40 + 392 + 1, 50 + 230 + 1));
    CHECK(px(40 + 392 + 9, 50 + 230 + 1) == 0x18C804, "Poster: the tile's checks (%06x)", px(40 + 392 + 9, 50 + 230 + 1));
    /* its 'cicn' 128 (tools/icons.py), plotted at (456, 12): 8-bit pixels through
     * the icon's own colour table, and the sky showing where the mask is clear */
    int ix = 40 + 456, iy = 50 + 12;
    CHECK(px(ix + 16, iy + 17) == 0xFFCC33 && px(ix + 10, iy + 25) == 0x336633 && px(ix + 8, iy + 6) == 0x333366,
          "Poster: PlotCIcon, its colours from the icon's colour table (%06x %06x %06x)", px(ix + 16, iy + 17),
          px(ix + 10, iy + 25), px(ix + 8, iy + 6));
    CHECK(px(ix + 1, iy + 1) == px(ix - 3, iy + 1) && px(ix + 1, iy + 1) != 0xFFFFFF,
          "Poster: the icon's mask leaves the sky (%06x)", px(ix + 1, iy + 1));
    vfs_delete("/boot/Printouts");
    struct step print[] = { { CMDKEY, 'p', 0 }, { KEY, '\r', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(print, 4);
    CHECK(!app.crashed, "Poster prints (%s)", app.why);
    const char *pdf = "/boot/Printouts/Poster.pdf";
    struct vfs_dirent d;
    void *data = NULL;
    uint32_t len = 0;
    bool there = !vfs_stat(pdf, &d) && d.type == FOUR_CC('P', 'D', 'F', ' ');
    CHECK(there, "Print makes Printouts/Poster.pdf, a 'PDF ' file");
    if (there && !vfs_read_file(pdf, &data, &len, 1u << 22)) {
        CHECK(len > 1000 && !memcmp(data, "%PDF-", 5), "Poster.pdf is a PDF (%u bytes)", len);
        CHECK(has_bytes(data, len, "/Count 2", 8) && has_bytes(data, len, "/Title (Poster)", 15),
              "two pages, titled after the window");
        CHECK(has_bytes(data, len, "/MediaBox [0 0 612 792]", 23), "on US Letter");
        CHECK(has_bytes(data, len, "/Subtype /Image", 15), "the GWorld's tile, copied with CopyBits, is an image in it");
        kfree(data);
    }
    /* print again: a second file, not over the first */
    drive(print, 4);
    CHECK(!vfs_stat("/boot/Printouts/Poster 2.pdf", &d), "printing again makes Poster 2.pdf");
    char out[256];
    snprintf(out, sizeof out, "%s/poster%s.pdf", outdir, ppc ? "-ppc" : "");
    if (!vfs_read_file(pdf, &data, &len, 1u << 22)) {
        FILE *f = fopen(out, "wb");
        if (f) {
            fwrite(data, 1, len, f);
            fclose(f);
        }
        kfree(data);
    }
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Poster", 20000000);
    CHECK(app.done && !app.crashed, "Command-Q quits Poster (%s)", app.why);
    printf("  Poster%s: %llu instructions, %llu %s\n", ppc ? " (PowerPC)" : "", ran(&app),
           ppc ? calls(&app) : (unsigned long long)app.traps, ppc ? "calls" : "traps");
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- desk accessories: Scribble (apps68k/retro68/scribble), a 'DRVR'
 * in a 'dfil' file in ninefold/Indigo Menu Items, opened from Poster's
 * Indigo menu. Its window is at (120, 80), 240 x 140; its note's TEHandle
 * is the window's refCon. */
static WindowPtr window_titled(const char *want);

static void dump_screen(const char *name)
{
    char out[256];
    snprintf(out, sizeof out, "%s/%s.ppm", outdir, name);
    FILE *f = fopen(out, "wb");
    if (!f)
        return;
    fprintf(f, "P6\n%d %d\n255\n", SW, SH);
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            uint32_t c = px(x, y);
            uint8_t b[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
            fwrite(b, 1, 3, f);
        }
    fclose(f);
}

static void scribble_text(WindowPtr w, char *out, int cap)
{
    out[0] = 0;
    uint32_t te = w ? (uint32_t)GetWRefCon(w) : 0;
    if (!te || !rd32(te))
        return;
    uint32_t r = rd32(te);
    int n = (int16_t)rd16(r + 60);                  /* teLength, then hText */
    uint32_t h = rd32(r + 62);
    if (n < 0 || n >= cap || !h)
        return;
    memcpy(out, G(rd32(h)), (size_t)n);
    out[n] = 0;
}

static void test_scribble(const char *poster, const char *scribble, bool ppc)
{
    uint32_t len = 0;
    uint8_t *ad = slurp(scribble, &len);
    vfs_mkdir("/boot/ninefold");
    vfs_mkdir("/boot/ninefold/Indigo Menu Items");
    CHECK(!vfs_write_file("/boot/ninefold/Indigo Menu Items/Scribble", "", 0) &&
              !vfs_write_file("/boot/ninefold/Indigo Menu Items/._Scribble", ad, len),
          "Scribble goes in ninefold/Indigo Menu Items");
    for (size_t i = 0; i + 4 < (size_t)len; i++)     /* and a program there, "Toy" */
        if (!memcmp((char *)ad + i, "dfil", 4)) {
            memcpy((char *)ad + i, "APPL", 4);
            break;
        }
    CHECK(!vfs_write_file("/boot/ninefold/Indigo Menu Items/Toy", "", 0) &&
              !vfs_write_file("/boot/ninefold/Indigo Menu Items/._Toy", ad, len), "Toy too");
    free(ad);
    int16_t rf = open_appledouble(poster);
    if (rf <= 0)
        return;
    UseResFile(rf);
    if (launch(rf, "Poster")) {
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(idle, 2);
    MenuHandle apple = GetMenuHandle(128);
    Str255 item = { 0 };
    if (apple && CountMenuItems(apple) >= 3)
        GetMenuItemText(apple, 3, item);
    CHECK(item[0] == 8 && !memcmp(item + 1, "Scribble", 8),
          "AppendResMenu(apple, 'DRVR') lists the desk accessory file (%.*s)", item[0], (const char *)item + 1);
    {   /* The Indigo menu's own items, by name; and a program that quit leaves
         * no mark: its Quit was once taken for one of them (0.994) */
        uint8_t t[32];
        MenuHandle bar = GetMenuBar(), m = NewMenu(900, (memcpy(t, "\1A", 2), t));
        AppendMenu(m, (memcpy(t, "\10About me", 9), t));
        InsertMenu(m, 0);
        ami_extend(m);
        int16_t n = CountMenuItems(m);
        CHECK(n == 11, "the item, then ours (%d)", n);
        ami_setup();
        MenuHandle da = mm_hooks.submenu(242, true);
        uint8_t first[256] = { 0 };
        if (da)
            GetMenuItemText(da, 1, first);
        CHECK(da && CountMenuItems(da) == 1 && first[0] == 3 && !memcmp(first + 1, "Toy", 3), "Desk Accessories lists Toy");
        asked_open[0] = 0;
        CHECK(!ami_choose(900 << 16 | 1) && !asked_open[0], "the program's own item is its own");
        CHECK(ami_choose(242 << 16 | 1) && strstr(asked_open, "Toy"), "Toy is asked for (%s)", asked_open);
        CHECK(ami_choose(900 << 16 | 7) && asked_open[0] == 1, "Launcher is asked for");
        SetMenuItemText(m, 7, (memcpy(t, "\4Quit", 5), t));
        asked_open[0] = 0;
        CHECK(!ami_choose(900 << 16 | 7) && !asked_open[0], "another menu at the same place: its Quit is its own");
        SetMenuItemText(m, 7, (memcpy(t, "\10Launcher", 9), t));
        ami_forget(m, m + 4);
        CHECK(!ami_choose(900 << 16 | 7), "a program's menus are forgotten with it");
        DeleteMenu(900);
        DisposeMenu(m);
        SetMenuBar(bar);
        vfs_delete("/boot/ninefold/Indigo Menu Items/Toy");
    }
    /* Indigo menu > Scribble */
    struct step open[] = { { DOWN, 22, 10 }, { MOVE, 22, 30 }, { MOVE, 40, 63 }, { MOVE, 40, 64 }, { UP, 40, 64 },
                           { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(open, 7);
    WindowPtr w = window_titled("Scribble");
    CHECK(!app.crashed && w && FrontWindow() == w, "OpenDeskAcc opens Scribble in front (%s)", app.why);
    if (!w) {
        dump_screen(ppc ? "scribble-ppc-fail" : "scribble-fail");
        goto quit;
    }
    int16_t kind = (int16_t)rd16(w + wWindowKind);
    CHECK(kind == ~12, "its windowKind is its reference number (%d)", kind);
    WindowPtr hitw;
    CHECK(FindWindow((Point){ 150, 200 }, &hitw) == inSysWindow && hitw == w, "FindWindow: inSysWindow");
    /* typing goes to the accessory, not to Poster */
    struct step type[] = { { KEY, ' ', 0 }, { KEY, 'h', 0 }, { KEY, 'i', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(type, 5);
    char text[64];
    scribble_text(w, text, sizeof text);
    CHECK(!strcmp(text, "Notes: hi"), "keys go to the front accessory: accEvent (\"%s\")", text);
    /* a click and a Shift-click in its note select a word (Poster's
     * WaitNextEvent sleeps past the double-click time here), then Edit >
     * Cut by its key: through SystemEdit */
    struct step sel[] = { { DOWN, 123, 92 }, { UP, 123, 92 }, { SHIFTDOWN, 157, 92 }, { SHIFTUP, 157, 92 },
                          { MOVE, 300, 300 }, { MOVE, 301, 300 }, { CMDKEY, 'x', 0 }, { MOVE, 300, 300 },
                          { MOVE, 301, 300 } };
    drive(sel, 9);
    scribble_text(w, text, sizeof text);
    CHECK(!strcmp(text, ": hi"), "a click and a Shift-click in it (SystemClick, accEvent) and Command-X (SystemEdit, accCut) "
          "cut the first word (\"%s\")", text);
    struct step paste[] = { { CMDKEY, 'v', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(paste, 3);
    scribble_text(w, text, sizeof text);
    CHECK(!strcmp(text, "Notes: hi"), "Command-V pastes it back (accPaste: \"%s\")", text);
    dump_screen(ppc ? "scribble-ppc" : "scribble");
    /* Poster's window comes forward with a click (and hides Scribble's);
     * choosing Scribble again brings its window back */
    struct step back[] = { { DOWN, 450, 300 }, { UP, 450, 300 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(back, 4);
    CHECK(FrontWindow() != w, "a click in Poster's window brings it forward");
    drive(open, 7);
    CHECK(FrontWindow() == w, "OpenDeskAcc of an open accessory brings its window forward");
    /* File > Close: CloseDeskAcc */
    struct step close[] = { { CMDKEY, 'w', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    drive(close, 3);
    CHECK(!app.crashed && !window_titled("Scribble"), "Command-W: CloseDeskAcc closes it (%s)", app.why);
    /* open again, and quit with it open */
    drive(open, 7);
    CHECK(window_titled("Scribble") != 0, "it opens again");
quit:;
    struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(quit, 2);
    run_to_end("Poster", 20000000);
    CHECK(app.done && !app.crashed, "Poster quits with Scribble open (%s)", app.why);
    printf("  Scribble in Poster (%s): %llu instructions\n", ppc ? "PowerPC" : "68k", ran(&app));
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- any application (NINEFOLD_TRY="name=path:..."): launched, left
 * to run a while, its screen saved as try-NAME.ppm, then Command-Q. This
 * is for trying programs from elsewhere (docs/COMPAT.md): it reports what
 * happened and checks nothing. */
static void trace_trap(struct mac68k_app *a, uint16_t w)
{
    static uint16_t last;
    static unsigned repeats;
    if (w == last && ++repeats > 2)
        return;
    if (w != last)
        repeats = 0;
    last = w;
    printf("    trap %04X at %08X\n", w, a->cpu.insn_pc);
}

/* kill -USR1 while a program from elsewhere runs: its screen as it is
 * now, as try-now.ppm (to see where one is stuck; not async-signal-safe,
 * which a test tool can live with) */
static char recent[16][40];             /* the last calls, for snap() */
static unsigned nrecent;
static void note_trap(struct mac68k_app *a, uint16_t w)
{
    char *r = recent[nrecent++ % 16];
    uint32_t pb = a->cpu.a[0];
    if (w == 0xA004 && rd16(pb + 26) == 0x4E66) {      /* a library call: its name */
        uint32_t n = rd32(pb + 28);
        int i = 0;
        for (; i < 38 && rd8(n + (uint32_t)i); i++)
            r[i] = (char)rd8(n + (uint32_t)i);
        r[i] = 0;
    } else {
        snprintf(r, 40, "trap %04X", w);
    }
}

static void snap(int sig)
{
    (void)sig;
    dump_screen("try-now");
    for (unsigned i = 0; i < 16 && i < nrecent; i++)
        printf("    %s\n", recent[(nrecent - 16 + i) % 16]);
    printf("  (now: script step %d of %d, pc %08X, %llu traps)\n", pos, nscript, app.cpu.pc,
           (unsigned long long)app.traps);
    fflush(stdout);
}

static void try_app(const char *name, const char *path)
{
    signal(SIGUSR1, snap);
    if (!mac68k_hooks.trap)
        mac68k_hooks.trap = note_trap;
    idle_waits = 0;
    int16_t rf = open_appledouble(path);
    if (rf <= 0 || !is_app(rf)) {
        printf("  try %s: not an application (%s)\n", name, path);
        return;
    }
    UseResFile(rf);
    if (launch(rf, name)) {
        printf("  try %s: did not start: %s\n", name, app.why);
        CloseResFile(rf);
        return;
    }
    struct step idle[] = { { MOVE, 300, 300 }, { MOVE, 301, 300 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
    scripted = getenv("NINEFOLD_TRY_TYPE") != NULL;
    if (!scripted)                      /* else the script answers any first dialog */
        drive(idle, 4);
    if (scripted) {
        /* some typing, as a person would: ^x is Command-x, \r and \t
         * Return and Tab, _ waits a little (100 waits for input), ~ forty
         * times that (a long computation, or a real server:
         * NINEFOLD_TCP_BRIDGE), {x,y} clicks there, and @ saves
         * the screen when the program next waits for input, as try-NAME-1,
         * try-NAME-2... */
        const char *c = getenv("NINEFOLD_TRY_TYPE");
        int shots = 0;
        snprintf(shot_name, sizeof shot_name, "try-%s", name);
        /* all of it at once: a program may be inside a modal dialog's
         * loop, which doesn't come back here, when it needs the next step */
        static struct step t[1024];
        int n = 0;
        for (; *c && n < 1016; c++) {
            int x, y, len;
            if (*c == '@')
                t[n++] = (struct step){ SHOT, ++shots, 0 };
            else if (*c == '_')
                t[n++] = (struct step){ PAUSE, 1, 0 };
            else if (*c == '~')
                t[n++] = (struct step){ PAUSE, 40, 0 };
            else if (*c == '{' && sscanf(c, "{%d,%d}%n", &x, &y, &len) == 2) {
                t[n++] = (struct step){ MOVE, x, y };
                t[n++] = (struct step){ DOWN, x, y };
                t[n++] = (struct step){ UP, x, y };
                c += len - 1;
            } else if (*c == '^' && c[1])
                t[n++] = (struct step){ CMDKEY, (uint8_t)*++c, 0 };
            else if (*c == '\\' && (c[1] == 'r' || c[1] == 't'))
                t[n++] = (struct step){ KEY, *++c == 'r' ? '\r' : '\t', 0 };
            else
                t[n++] = (struct step){ KEY, (uint8_t)*c, 0 };
            t[n++] = (struct step){ MOVE, 300 + n % 2, 300 };
        }
        t[n++] = (struct step){ MOVE, 300, 300 };
        t[n++] = (struct step){ MOVE, 301, 300 };
        run_script(t, n);
        for (int i = 0; i < 100000 && pos < nscript && !app.done; i++)
            mac68k_run(&app, 20000);
        printf("  (try %s: script done, %llu instructions so far)\n", name, ran(&app));
        scripted = false;
    }
    char shot[80];
    snprintf(shot, sizeof shot, "try-%s", name);
    dump_screen(shot);
    if (app.done) {
        printf("  try %s: ended after %llu instructions%s%s\n", name, ran(&app), app.crashed ? ": " : "",
               app.crashed ? app.why : "");
        if (app.crashed && !app.ppc) {          /* where, to find it in the program's own code */
            printf("    code at %08X:", app.cpu.insn_pc);
            for (int i = 0; i < 16; i++)
                printf(" %02X", rd8(app.cpu.insn_pc + (uint32_t)i));
            printf("\n    d0-d7");
            for (int i = 0; i < 8; i++)
                printf(" %08X", app.cpu.d[i]);
            printf("\n    a0-a7");
            for (int i = 0; i < 8; i++)
                printf(" %08X", app.cpu.a[i]);
            printf("\n");
            for (unsigned i = 0; i < 16 && i < nrecent; i++)
                printf("    %s\n", recent[(nrecent - 16 + i) % 16]);
        }
    } else {
        struct step quit[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 }, { MOVE, 301, 300 } };
        drive(quit, 3);
        unsigned long long start = ran(&app);
        while (!app.done && mac68k_run(&app, 100000) && ran(&app) - start < 400000000)
            ;
        printf("  try %s: ran %llu instructions, %llu traps; Command-Q: %s%s\n", name, ran(&app),
               (unsigned long long)app.traps, app.done ? (app.crashed ? "crashed: " : "quit") : "still running",
               app.crashed ? app.why : "");
    }
    mac68k_unload(&app);
    CloseResFile(rf);
}

/* ---- Telegraph and Courier together (8k): Apple events between them ----
 * As the Process Manager does: Courier is process 1, Telegraph process 2,
 * the Finder process 0 (here a stand-in that answers Open Documents).
 * Telegraph runs; while it waits in AESend, Courier runs. */
static struct mac68k_app app2;
static struct mac68k_app *tp[4] = { NULL, &app, &app2, NULL };   /* 3: a native program (0.66) */
static int running = 1;
static GrafPtr ports[4];
static int16_t curres[4];
static struct mac68k_ae finder_ev;
static uint32_t finder_cls, finder_id;
static char finder_path[256];

static int t_current(void) { return running; }
static const char *t_name(int p)
{
    if (p == 0)
        return "Finder";
    if (p < 1 || p > 2 || !tp[p]->a5 || tp[p]->done)
        return NULL;
    return p == 1 ? "Courier" : "Telegraph";
}
static const char *t_path(int p) { return !t_name(p) || !p ? NULL : p == 1 ? "/NINEBOOT/Courier" : "/NINEBOOT/Telegraph"; }

static void switch_proc(int p)
{
    GetPort(&ports[running]);
    curres[running] = CurResFile();
    running = p;
    SetPort(ports[p]);
    UseResFile(curres[p]);
    mac68k_current = tp[p];
    if (tp[p])
        mac68k_sync(tp[p]);
}

static OSErr t_reply(int to, Handle reply, int16_t rtid, uint8_t mode)
{
    if (to == 0 || !t_name(to))
        return -600;
    return mac68k_ae_reply(tp[to], reply, rtid, mode == 2) ? noErr : -609;
}

static OSErr t_send(int to, const struct mac68k_ae *ae)
{
    if (to == 0) {
        if (finder_ev.ev)
            return memFullErr;
        finder_ev = *ae;
        return noErr;
    }
    if (!t_name(to))
        return -600;
    return mac68k_ae_post(tp[to], ae) ? noErr : -609;
}

static void fake_finder(void)
{
    if (!finder_ev.ev)
        return;
    char paths[1][256];
    int n = mac68k_ae_read(finder_ev.ev, &finder_cls, &finder_id, paths, 1);
    if (n)
        snprintf(finder_path, sizeof finder_path, "%s", paths[0]);
    Handle r = mac68k_ae_answer(finder_ev.rtid, n ? noErr : -1715);
    if (r && t_reply(finder_ev.from, r, finder_ev.rtid, finder_ev.mode) != noErr)
        DisposeHandle(r);
    DisposeHandle(finder_ev.ev);
    finder_ev.ev = 0;
}

static bool t_wait(struct mac68k_app *w, uint32_t until, int from)
{
    int me = running;
    bool ok = true;
    nested++;
    while (!w->ae_reply) {
        if (from == 0) {
            fake_finder();
            break;
        }
        if (!t_name(from)) {
            ok = false;
            break;
        }
        if (TickCount() >= until)
            break;
        switch_proc(from);
        mac68k_run(tp[from], 20000);
        switch_proc(me);
        clock_us += 16667;
    }
    nested--;
    return ok;
}

static void run_other(int p, uint64_t budget)        /* let process p run a while */
{
    int me = running;
    switch_proc(p);
    for (int i = 0; i < 20 && !tp[p]->done; i++)
        mac68k_run(tp[p], budget / 20);
    switch_proc(me);
}

static void drive2(const struct step *s, int n)
{
    run_script(s, n);
    for (int i = 0; i < 400 && pos < nscript && !app2.done; i++)
        mac68k_run(&app2, 20000);
    for (int i = 0; i < 20 && !app2.done; i++)
        mac68k_run(&app2, 20000);
}

static WindowPtr window_titled(const char *want)
{
    for (WindowPtr w = wm_first_window(); w; w = GetNextWindow(w)) {
        Str255 t;
        GetWTitle(w, t);
        if (t[0] == strlen(want) && !memcmp(t + 1, want, t[0]))
            return w;
    }
    return 0;
}

static void click_at(int x, int y)
{
    struct step s[] = { { MOVE, x, y }, { DOWN, x, y }, { UP, x, y }, { MOVE, x, y } };
    drive2(s, 4);
}

static void test_telegraph(const char *courier, const char *telegraph)
{
    /* The applications' files, as the Process Manager knows them: their
     * Finder info gives their signatures. */
    CHECK(!vfs_write_file("/NINEBOOT/Courier", "", 0) &&
          !vfs_set_finder_info("/NINEBOOT/Courier", FOUR_CC('A', 'P', 'P', 'L'), FOUR_CC('N', 'f', 'C', 'o'), 0) &&
          !vfs_write_file("/NINEBOOT/Telegraph", "", 0) &&
          !vfs_set_finder_info("/NINEBOOT/Telegraph", FOUR_CC('A', 'P', 'P', 'L'), FOUR_CC('N', 'f', 'T', 'g'), 0),
          "Courier and Telegraph on the card");
    int16_t rf1 = open_appledouble(courier), rf2 = open_appledouble(telegraph);
    CHECK(is_app(rf1) && is_app(rf2), "Courier and Telegraph are applications");
    if (rf1 <= 0 || rf2 <= 0)
        return;
    mac68k_hooks.proc_current = t_current;
    mac68k_hooks.proc_name = t_name;
    mac68k_hooks.proc_path = t_path;
    mac68k_hooks.ae_send = t_send;
    mac68k_hooks.ae_reply = t_reply;
    mac68k_hooks.ae_wait = t_wait;
    running = 1;
    UseResFile(rf1);
    if (launch(rf1, "Courier"))
        return;
    struct step idle[] = { { MOVE, 600, 700 }, { MOVE, 600, 700 } };
    drive(idle, 2);
    CHECK(!app.crashed && line_is(2, "Open Application (refcon 7)"), "Courier runs (%s)", app.why);

    GrafPtr wmgr;
    GetWMgrPort(&wmgr);
    ports[2] = wmgr;
    UseResFile(rf2);
    curres[2] = rf2;
    char why[120] = "";
    int r = load_any(&app2, rf2, "Telegraph", why, sizeof why);
    CHECK(r == 0, "Telegraph: load: %s", why);
    if (r)
        return;
    mac68k_files(&app2, "/NINEBOOT", NULL);
    switch_proc(2);
    drive2(idle, 2);
    WindowPtr tg = window_titled("Telegraph"), co = window_titled("Courier");
    CHECK(!app2.crashed && tg && co, "Telegraph runs beside Courier (%s)", app2.why);
    CHECK(line_of(tg, 5, "Courier is running"), "Telegraph finds Courier by its signature (GetNextProcess)");

    click_at(126, 470);                         /* Ping Courier */
    CHECK(line_of(tg, 6, "Ping 41: Courier answered 42 and \"pong\""), "Telegraph: ping, kAEWaitReply, Courier's reply");
    click_at(236, 470);                         /* Send a Note */
    CHECK(line_of(tg, 7, "Note: sent \"Hello from Telegraph\", no reply wanted"), "Telegraph: kAENoReply");
    run_other(1, 200000);
    CHECK(line_of(co, 6, "Note from Telegraph: Hello from Telegraph"), "Courier: the note, and who sent it");
    click_at(346, 470);                         /* Open Letter: to the Finder */
    CHECK(finder_cls == FOUR_CC('a', 'e', 'v', 't') && finder_id == FOUR_CC('o', 'd', 'o', 'c') &&
          !strcmp(finder_path, "/NINEBOOT/Mac Documents/Letter for Courier"),
          "the Finder got Open Documents for the letter (\"%s\")", finder_path);
    CHECK(line_of(tg, 8, "Finder: it opened \"Letter for Courier\""), "Telegraph: the Finder's reply");
    click_at(456, 470);                         /* Quit Courier */
    CHECK(line_of(tg, 9, "Quit: Courier agreed to quit"), "Telegraph: Courier answered Quit Application");
    run_other(1, 2000000);
    CHECK(app.done && !app.crashed, "Courier quit when Telegraph asked (%s)", app.why);
    drive2(idle, 2);
    CHECK(line_of(tg, 5, "Courier isn't running"), "Telegraph sees Courier gone");
    click_at(126, 470);
    CHECK(line_of(tg, 6, "Ping 41: error -600 (it isn't running)"), "Telegraph: procNotFound");
    printf("  Telegraph and Courier%s: %llu and %llu instructions\n", app.ppc ? " (PowerPC)" : "", ran(&app2),
           ran(&app));

    mac68k_unload(&app);
    CloseResFile(rf1);
    DeleteMenu(128);                            /* Courier's menus go with it */
    DeleteMenu(129);
    struct step q[] = { { CMDKEY, 'q', 0 } };
    drive2(q, 1);
    CHECK(app2.done && !app2.crashed, "Command-Q quits Telegraph (%s)", app2.why);
    mac68k_unload(&app2);
    CloseResFile(rf2);
    mac68k_hooks.proc_current = NULL;
    mac68k_hooks.proc_name = NULL;
    mac68k_hooks.proc_path = NULL;
    mac68k_hooks.ae_send = NULL;
    mac68k_hooks.ae_reply = NULL;
    mac68k_hooks.ae_wait = NULL;
}

/* ---- Two Porters and a stand-in Finder (0.62): drags between programs ----
 * Porter 1 is process 1 (app), Porter 2 process 2 (app2), each with its
 * windows; the Drag Manager runs the other one's handlers as it. The
 * Finder here takes drops to the right of x = 610, in /NINEBOOT/Drops. */
static WindowPtr pw_win[16];
static int pw_proc[16], npw;
static void pw_created(WindowPtr w)
{
    if (npw < 16)
        pw_win[npw] = w, pw_proc[npw++] = running;
}
static struct mac68k_app *pw_app(uint32_t w)
{
    for (int i = 0; i < npw; i++)
        if (pw_win[i] == w)
            return !tp[pw_proc[i]] || tp[pw_proc[i]]->done ? NULL : tp[pw_proc[i]];
    return NULL;
}
/* ---- a native program, process 3 (0.66): the test itself, with C handlers */
static int pw_native(uint32_t w)
{
    for (int i = 0; i < npw; i++)
        if (pw_win[i] == w)
            return pw_proc[i] == 3 ? 3 : 0;
    return 0;
}
static int pn_enter(int p)
{
    if (p != 3 || p == running)
        return -1;
    int from = running;
    switch_proc(p);
    return from;
}
static int16_t nat_msgs[8];
static int nat_nmsg, nat_hilites, nat_received;
static bool nat_as_itself = true;
static char nat_text[32], nat_kept[8];
static DragAttributes nat_attrs;
static OSErr nat_track(DragTrackingMessage msg, WindowPtr w, void *rc, DragRef drag)
{
    if (running != 3 || mac68k_current || rc != (void *)33)
        nat_as_itself = false;
    if (msg == kDragTrackingEnterHandler)
        nat_nmsg = 0;
    if (nat_nmsg < 8 && (nat_nmsg == 0 || nat_msgs[nat_nmsg - 1] != msg))
        nat_msgs[nat_nmsg++] = msg;
    if (msg == kDragTrackingEnterWindow) {
        RgnHandle r = NewRgn();
        SetRectRgn(r, 0, 0, 160, 100);
        if (!ShowDragHilite(drag, r, true))
            nat_hilites++;
        DisposeRgn(r);
    } else if (msg == kDragTrackingLeaveWindow) {
        HideDragHilite(drag);
    }
    (void)w;
    return noErr;
}
static OSErr nat_receive(WindowPtr w, void *rc, DragRef drag)
{
    uint16_t n = 0;
    ItemReference item = 0;
    if (running != 3 || mac68k_current || rc != (void *)44)
        nat_as_itself = false;
    GetDragAttributes(drag, &nat_attrs);
    if (CountDragItems(drag, &n) || n < 1 || GetDragItemReferenceNumber(drag, 1, &item))
        return dragNotAcceptedErr;
    int32_t size = sizeof nat_text - 1, ksize = 4;
    if (GetFlavorData(drag, item, FOUR_CC('T', 'E', 'X', 'T'), nat_text, &size, 0))
        return dragNotAcceptedErr;
    nat_text[size] = 0;
    if (GetFlavorData(drag, item, FOUR_CC('P', 'R', 'M', 'S'), nat_kept, &ksize, 0) || ksize != 4)  /* promised */
        return dragNotAcceptedErr;
    nat_received++;
    (void)w;
    return noErr;
}
static bool nat_five(void)
{
    return nat_nmsg == 5 && nat_msgs[0] == kDragTrackingEnterHandler && nat_msgs[1] == kDragTrackingEnterWindow &&
           nat_msgs[2] == kDragTrackingInWindow && nat_msgs[3] == kDragTrackingLeaveWindow &&
           nat_msgs[4] == kDragTrackingLeaveHandler;
}
/* its promise (0.70): kept as itself, when the receiver asks */
static int nat_sends;
static bool nat_send_as_itself = true;
static OSErr nat_send(FlavorType type, void *rc, ItemReference item, DragRef drag)
{
    if (running != 3 || mac68k_current || rc != (void *)55)
        nat_send_as_itself = false;
    nat_sends++;
    if (type != FOUR_CC('P', 'R', 'M', 'S'))
        return cantGetFlavorErr;
    return SetDragItemFlavorData(drag, item, type, "kept", 4, 0);
}
/* the native program drags from (h, v) along these steps */
static OSErr nat_drag(int h, int v, const struct step *s, int n, const char *clip, uint32_t *drop_type)
{
    DragRef d = 0;
    OSErr e = NewDrag(&d);
    if (!e)
        e = AddDragItemFlavor(d, 1, FOUR_CC('T', 'E', 'X', 'T'), "Native cargo", 12, 0);
    if (!e)
        e = AddDragItemFlavor(d, 1, FOUR_CC('P', 'R', 'M', 'S'), NULL, 0, 0);    /* a promise */
    if (!e)
        e = SetDragSendProc(d, nat_send, (void *)55);
    if (!e && clip)
        e = AddDragItemFlavor(d, 1, kFlavorTypeClippingName, clip, clip[0] + 1, 0);
    if (e)
        return e;
    RgnHandle o = NewRgn();
    SetRectRgn(o, (int16_t)(h - 16), (int16_t)(v - 8), (int16_t)(h + 16), (int16_t)(v + 8));
    run_script(s, n);
    em_input_mouse_to(h, v);
    em_input_button(true, 0);
    EventRecord ev = { mouseDown, 0, 0, { (int16_t)v, (int16_t)h }, 0 };
    e = TrackDrag(d, &ev, o);
    AEDesc loc = { 0, 0 };
    GetDropLocation(d, &loc);
    *drop_type = loc.descriptorType;
    DisposeRgn(o);
    if (DisposeDrag(d) || DisposeDrag(d) != badDragRefErr)
        e = 1;
    return e;
}
static bool pw_mine(WindowPtr w)              /* its update and activate events */
{
    for (int i = 0; i < npw; i++)
        if (pw_win[i] == w)
            return pw_proc[i] == running;
    return true;
}
static int pw_enter(struct mac68k_app *a)
{
    int p = a == &app ? 1 : a == &app2 ? 2 : -1;
    if (p < 0 || p == running)
        return -1;
    int from = running;
    switch_proc(p);
    return from;
}
static void pw_leave(int from)
{
    if (from > 0)
        switch_proc(from);
}
static char pf_dir[256], pf_text[64], pf_name[64];
static int pf_drops, pf_files;
static bool pf_folder(int gx, int gy, char *dir, int cap)
{
    (void)gy;
    if (gx < 610)
        return false;
    snprintf(dir, (size_t)cap, "%s", gy < 40 ? MAC68K_BIN_DIR : "/NINEBOOT/Drops");   /* the Bin: top right (0.68) */
    return true;
}
static int pf_hl_on, pf_hl_stray;               /* the Finder's frame (0.67): asked for over it; elsewhere */
static bool pf_hl_shown;
static void pf_hilite(int gx, int gy, bool on)
{
    (void)gy;
    if (on && gx >= 610)
        pf_hl_on++;
    else if (on)
        pf_hl_stray++;
    pf_hl_shown = on;
}
static char pf_path0[256];
static bool pf_drop(const char *dir, char (*paths)[256], int n, const uint8_t *text, uint32_t len, const char *name)
{
    if (!strcmp(dir, MAC68K_BIN_DIR) && !n)
        return false;                               /* as the Finder: the Bin takes files */
    snprintf(pf_path0, sizeof pf_path0, "%s", n ? paths[0] : "");
    snprintf(pf_dir, sizeof pf_dir, "%s", dir);
    snprintf(pf_text, sizeof pf_text, "%.*s", text ? (int)len : 0, text ? (const char *)text : "");
    snprintf(pf_name, sizeof pf_name, "%s", name);
    pf_files = n;
    pf_drops++;
    return true;
}
static WindowPtr window_of(int p, bool dialog)
{
    for (int i = 0; i < npw; i++)
        if (pw_proc[i] == p && IsDialogWindow(pw_win[i]) == dialog && wm_is_visible(pw_win[i]))
            return pw_win[i];
    return 0;
}

static void test_porter_pair(const char *path)
{
    int16_t rf1 = open_appledouble(path), rf2 = open_appledouble(path);
    if (rf1 <= 0 || rf2 <= 0)
        return;
    vfs_mkdir("/NINEBOOT/Drops");
    wm_hooks.created = pw_created;
    wm_hooks.mine = pw_mine;
    npw = 0;
    mac68k_hooks.window_app = pw_app;
    mac68k_hooks.drag_enter = pw_enter;
    mac68k_hooks.drag_leave = pw_leave;
    mac68k_hooks.finder_folder = pf_folder;
    mac68k_hooks.finder_drop = pf_drop;
    mac68k_hooks.finder_hilite = pf_hilite;
    running = 1;
    UseResFile(rf1);
    if (launch(rf1, "Porter"))
        return;
    struct step idle[] = { { MOVE, 600, 700 }, { MOVE, 601, 700 } };
    drive(idle, 2);
    GrafPtr wmgr;
    GetWMgrPort(&wmgr);
    ports[2] = wmgr;
    UseResFile(rf2);
    curres[2] = rf2;
    char why[120] = "";
    int r = load_any(&app2, rf2, "Porter", why, sizeof why);
    CHECK(r == 0, "Porter 2: load: %s", why);
    if (r)
        return;
    mac68k_files(&app2, "/NINEBOOT", NULL);
    switch_proc(2);
    drive2(idle, 2);
    WindowPtr d1 = window_of(1, true), k1 = window_of(1, false), d2 = window_of(2, true), k2 = window_of(2, false);
    CHECK(!app2.crashed && d1 && k1 && d2 && k2, "two Porters, each with its windows (%s)", app2.why);
    if (!d1 || !k1 || !d2 || !k2)
        return;
    MoveWindow(k2, 40, 340, false);             /* Porter 2's Dock below Porter 1's windows */
    MoveWindow(d2, 40, 470, false);             /* (its dialog mostly off the screen) */
    drive2(idle, 2);
    switch_proc(1);
    drive(idle, 2);

    /* Porter 1's crate into Porter 2's Dock */
    struct step to2[] = { { DOWN, 104, 86 }, { MOVE, 110, 90 }, { MOVE, 200, 300 }, { MOVE, 300, 400 },
                          { MOVE, 302, 402 }, { UP, 302, 402 }, { MOVE, 302, 402 }, { MOVE, 303, 402 } };
    drive(to2, 8);
    CHECK(!app.crashed && !app2.crashed && line_of(d1, 1, "Delivered to another program (promise kept 1 time): all agree"),
          "Porter 1: delivered, its promise kept as itself (%s)", app.why);
    CHECK(line_of(d2, 1, "Took \"Cargo\" from another program (5 messages): all agree"),
          "Porter 2: its handlers ran as Porter 2, five messages, the crate taken");

    /* onto the Finder: a clipping and a promised file */
    struct step fin[] = { { DOWN, 104, 86 }, { MOVE, 110, 90 }, { MOVE, 500, 300 }, { MOVE, 620, 300 },
                          { MOVE, 622, 300 }, { UP, 622, 300 }, { MOVE, 622, 300 }, { MOVE, 623, 300 } };
    drive(fin, 8);
    CHECK(line_of(d1, 1, "Left with the Finder in \"Drops\" (manifest made 1 time): all agree"),
          "Porter 1: left with the Finder, the drop location its folder");
    CHECK(pf_drops == 1 && !strcmp(pf_dir, "/NINEBOOT/Drops") && !strcmp(pf_text, "Cargo") &&
          !strcmp(pf_name, "Crate cargo") && pf_files == 0,
          "the Finder: the text as a clipping called \"%s\" (\"%s\" in %s)", pf_name, pf_text, pf_dir);
    CHECK(pf_hl_on >= 2 && !pf_hl_stray && !pf_hl_shown,
          "the Finder framed its folder while the drag was over it, and nowhere else, then took the frame away (%d %d)",
          pf_hl_on, pf_hl_stray);
    void *buf = NULL;
    uint32_t len = 0;
    CHECK(!vfs_read_file("/NINEBOOT/Drops/Crate manifest", &buf, &len, 100) && len == 15 &&
          !memcmp(buf, "1 crate: Cargo\r", 15), "the promised manifest, made by Porter 1 in the drop location");
    free(buf);

    /* the Finder's drag of that file into Porter 2's Dock */
    char paths[1][256] = { "/NINEBOOT/Drops/Crate manifest" };
    RgnHandle o = NewRgn();
    SetRectRgn(o, 608, 84, 640, 116);
    struct step fdrag[] = { { MOVE, 620, 100 }, { MOVE, 500, 380 }, { MOVE, 300, 400 }, { MOVE, 301, 400 },
                            { UP, 301, 400 }, { MOVE, 301, 400 } };
    run_script(fdrag, 6);
    em_input_mouse_to(620, 100);
    em_input_button(true, 0);
    Point end = { 0, 0 };
    int took = mac68k_finder_drag(paths, 1, o, (Point){ 100, 620 }, &end);
    DisposeRgn(o);
    CHECK(took == 1 && end.h == 301 && end.v == 400, "the Finder's drag taken by Porter 2 (%d, at %d,%d)", took, end.h,
          end.v);
    CHECK(line_of(d2, 1, "Took \"Crate manifest\" (TEXT) from the Finder (5 messages): all agree"),
          "Porter 2: the file, by its flavorTypeHFS flavour");
    printf("  Porter and Porter: between programs, to the Finder and from it\n");

    /* A native program (0.66): its window takes Porter 1's crate, and its
     * own drags go to Porter 2's Dock and to the Finder. */
    mac68k_hooks.window_native = pw_native;
    mac68k_hooks.native_enter = pn_enter;
    mac68k_hooks.proc_current = t_current;
    ports[3] = wmgr;
    curres[3] = curres[1];
    switch_proc(3);
    Rect nr = { 360, 440, 460, 600 };
    WindowPtr nw = NewCWindow(0, &nr, (const uint8_t *)"\x06" "Native", true, 0, (WindowPtr)-1, false, 0);
    SetPort(nw);
    CHECK(nw && !InstallTrackingHandler(nat_track, nw, (void *)33) && !InstallReceiveHandler(nat_receive, 0, (void *)44) &&
          InstallReceiveHandler(nat_receive, 0, (void *)44) == duplicateHandlerErr,
          "native: handlers installed (a second time: duplicateHandlerErr)");
    switch_proc(1);
    WindowPtr hit = 0;
    FindWindow((Point){ 410, 520 }, &hit);
    CHECK(hit == nw, "native: its window is where the drags go");
    struct step ton[] = { { DOWN, 104, 86 }, { MOVE, 110, 90 }, { MOVE, 300, 300 }, { MOVE, 520, 410 },
                          { MOVE, 522, 410 }, { UP, 522, 410 }, { MOVE, 522, 410 }, { MOVE, 523, 410 } };
    drive(ton, 8);
    CHECK(!app.crashed && nat_received == 1 && !strcmp(nat_text, "Cargo") && !memcmp(nat_kept, "kept", 4) &&
          nat_five() && nat_hilites == 1 && nat_as_itself && !(nat_attrs & kDragInsideSenderApplication),
          "native: took Porter 1's crate as itself, five messages, the promise asked of Porter 1 (\"%s\", %d messages)",
          nat_text, nat_nmsg);
    CHECK(line_of(d1, 1, "Delivered to another program (promise kept 1 time): all agree"),
          "Porter 1: delivered to the native program, its promise kept as itself");

    switch_proc(3);
    uint32_t loc = 0;
    struct step to2n[] = { { MOVE, 400, 400 }, { MOVE, 302, 402 }, { MOVE, 303, 402 }, { UP, 303, 402 },
                           { MOVE, 303, 402 } };
    CHECK(SetDragSendProc(0, nat_send, NULL) == badDragRefErr, "native: SetDragSendProc needs a drag");
    OSErr ne = nat_drag(520, 410, to2n, 5, NULL, &loc);
    CHECK(ne == noErr && running == 3 && line_of(d2, 1, "Took \"Native cargo\" from another program (5 messages): all agree"),
          "native: its drag taken by Porter 2's Dock, Porter 2's handlers run as Porter 2 (%d)", ne);
    CHECK(nat_sends == 1 && nat_send_as_itself,
          "native: its promise asked of it once, by Porter 2, and kept as itself (%d)", nat_sends);
    int drops_before = pf_drops;
    struct step tof[] = { { MOVE, 560, 300 }, { MOVE, 620, 300 }, { MOVE, 622, 300 }, { UP, 622, 300 },
                          { MOVE, 622, 300 } };
    ne = nat_drag(520, 410, tof, 5, "\x0b" "Native clip", &loc);
    CHECK(ne == noErr && pf_drops == drops_before + 1 && !strcmp(pf_text, "Native cargo") && !strcmp(pf_name, "Native clip") &&
          loc == FOUR_CC('f', 's', 's', ' '), "native: its drag left with the Finder as a clipping (\"%s\" called \"%s\")",
          pf_text, pf_name);
    struct step nowhere[] = { { MOVE, 300, 30 }, { MOVE, 301, 30 }, { UP, 301, 30 }, { MOVE, 301, 30 } };
    ne = nat_drag(520, 410, nowhere, 4, NULL, &loc);
    CHECK(ne == dragNotAcceptedErr, "native: dropped where nobody takes it: dragNotAcceptedErr (%d)", ne);
    /* the Bin (0.68): text isn't taken there, nor framed; a file is */
    struct step tobin[] = { { MOVE, 600, 20 }, { MOVE, 620, 20 }, { MOVE, 622, 20 }, { UP, 622, 20 }, { MOVE, 622, 20 } };
    int hl_before = pf_hl_on, drops_then = pf_drops;
    ne = nat_drag(520, 410, tobin, 5, NULL, &loc);
    CHECK(ne == dragNotAcceptedErr && pf_hl_on == hl_before && pf_drops == drops_then,
          "native: text dropped on the Bin isn't taken there, and the Bin isn't framed for it (%d)", ne);
    {
        int16_t vref;
        int32_t par;
        uint8_t name[64], hf[80];
        DragRef fd = 0;
        CHECK(!fm_path_spec("/NINEBOOT/Drops/Crate manifest", &vref, &par, name), "the manifest's FSSpec");
        memset(hf, 0, sizeof hf);
        memcpy(hf, "TEXTNfPt", 8);
        hf[10] = (uint8_t)((uint16_t)vref >> 8), hf[11] = (uint8_t)vref;
        hf[12] = (uint8_t)((uint32_t)par >> 24), hf[13] = (uint8_t)((uint32_t)par >> 16);
        hf[14] = (uint8_t)((uint32_t)par >> 8), hf[15] = (uint8_t)par;
        memcpy(hf + 16, name, 64);
        OSErr fe = NewDrag(&fd);
        if (!fe)
            fe = AddDragItemFlavor(fd, 1, flavorTypeHFS, hf, 80, 0);
        RgnHandle o = NewRgn();
        SetRectRgn(o, 504, 402, 536, 418);
        run_script(tobin, 5);
        em_input_mouse_to(520, 410);
        em_input_button(true, 0);
        EventRecord ev = { mouseDown, 0, 0, { 410, 520 }, 0 };
        if (!fe)
            fe = TrackDrag(fd, &ev, o);
        DisposeRgn(o);
        DisposeDrag(fd);
        CHECK(fe == noErr && pf_drops == drops_then + 1 && !strcmp(pf_dir, MAC68K_BIN_DIR) && pf_files == 1 &&
                  !strcmp(pf_path0, "/NINEBOOT/Drops/Crate manifest") && pf_hl_on > hl_before && !pf_hl_shown,
              "native: a file dropped on the Bin goes to the Finder's Bin, framed while over it (%d, \"%s\")", fe,
              pf_path0);
    }
    CHECK(!RemoveTrackingHandler(nat_track, nw) && RemoveTrackingHandler(nat_track, nw) == handlerNotFoundErr,
          "native: RemoveTrackingHandler, then handlerNotFoundErr");
    mac68k_drag_native_gone(3);
    CHECK(RemoveReceiveHandler(nat_receive, 0) == handlerNotFoundErr, "native: its handlers go when it ends");
    DisposeWindow(nw);
    switch_proc(1);
    mac68k_hooks.window_native = NULL;
    mac68k_hooks.native_enter = NULL;
    mac68k_hooks.proc_current = NULL;
    printf("  Porter and a native program: drags both ways, and to the Finder\n");

    struct step q[] = { { CMDKEY, 'q', 0 }, { MOVE, 300, 300 } };
    drive(q, 2);
    run_to_end("Porter 1", 20000000);
    switch_proc(2);
    drive2(q, 2);
    CHECK(app.done && !app.crashed && app2.done && !app2.crashed, "Command-Q quits both (%s %s)", app.why, app2.why);
    mac68k_unload(&app);
    mac68k_unload(&app2);
    CloseResFile(rf1);
    CloseResFile(rf2);
    running = 1;
    wm_hooks.created = NULL;
    wm_hooks.mine = NULL;
    mac68k_hooks.window_app = NULL;
    mac68k_hooks.drag_enter = NULL;
    mac68k_hooks.drag_leave = NULL;
    mac68k_hooks.finder_folder = NULL;
    mac68k_hooks.finder_drop = NULL;
    mac68k_hooks.finder_hilite = NULL;
}

/* The Process Manager is not in this test: an Indigo menu item's program
 * would be opened by the Finder (indigomenu.c) */
void proc_request_open(const char *path) { snprintf(asked_open, sizeof asked_open, "%s", path); }

/* The InterfaceLib calls 0.73 added for PowerPC programs (Aura): their 68k
 * glue in tools/traps68k.py is written word by word, so each runs here, on
 * a running 68k program's processor, against the native Toolbox. */
uint32_t mac68k_test_glue(struct mac68k_app *app, const char *name, const uint32_t *args, int n);
static uint32_t G1(const char *name, uint32_t a, uint32_t b, uint32_t c2, uint32_t d, uint32_t e)
{
    uint32_t args[5] = { a, b, c2, d, e };
    return mac68k_test_glue(&app, name, args, 5);
}

static void test_ppc_glue(WindowPtr w)
{
    Ptr buf = NewPtrClear(256);
    /* the Memory Manager */
    Handle h = NewHandle(10);
    CHECK((uint8_t)G1("HGetState", h, 0, 0, 0, 0) == HGetState(h), "glue: HGetState");
    G1("HSetState", h, 0x80, 0, 0, 0);
    CHECK(HGetState(h) & 0x80, "glue: HSetState locks");
    HUnlock(h);
    CHECK(G1("HandleZone", h, 0, 0, 0, 0) == HandleZone(h), "glue: HandleZone");
    Ptr p = NewPtr(20);
    CHECK(G1("GetPtrSize", p, 0, 0, 0, 0) == 20, "glue: GetPtrSize");
    G1("SetPtrSize", p, 12, 0, 0, 0);
    CHECK(GetPtrSize(p) == 12, "glue: SetPtrSize (%d)", (int)GetPtrSize(p));
    CHECK((int32_t)G1("MaxBlock", 0, 0, 0, 0, 0) > 0, "glue: MaxBlock");
    CHECK(G1("GetApplLimit", 0, 0, 0, 0, 0) == rd32(0x130) && G1("GetDblTime", 0, 0, 0, 0, 0) == rd32(0x2F0),
          "glue: GetApplLimit, GetDblTime");
    CHECK(G1("HoldMemory", p, 4, 0, 0, 0) == 0 && G1("UnholdMemory", p, 4, 0, 0, 0) == 0, "glue: Hold/UnholdMemory");
    /* time and place */
    CHECK(G1("ReadDateTime", buf, 0, 0, 0, 0) == 0 && rd32(buf) > 0x80000000u, "glue: ReadDateTime (%u)", rd32(buf));
    G1("Microseconds", buf, 0, 0, 0, 0);
    uint64_t m1 = (uint64_t)rd32(buf) << 32 | rd32(buf + 4);
    G1("Microseconds", buf, 0, 0, 0, 0);
    uint64_t m2 = (uint64_t)rd32(buf) << 32 | rd32(buf + 4);
    CHECK(m1 && m2 >= m1, "glue: Microseconds, high and low words");
    memset(G(buf), 0xFF, 12);
    G1("ReadLocation", buf, 0, 0, 0, 0);
    CHECK(!rd32(buf) && !rd32(buf + 4) && !rd32(buf + 8) && rd8(buf + 12) == 0, "glue: ReadLocation reads zeros");
    /* TextEdit's scrap and the desk scrap */
    if (!rd32(0xAB4))
        wr32(0xAB4, NewHandle(0));
    ZeroScrap();
    memcpy(G(buf), "abc", 3);
    PutScrap(3, FOUR_CC('T', 'E', 'X', 'T'), buf);
    CHECK(G1("TEFromScrap", 0, 0, 0, 0, 0) == 0 && G1("TEGetScrapLength", 0, 0, 0, 0, 0) == 3 &&
          !memcmp(G(deref(G1("TEScrapHandle", 0, 0, 0, 0, 0))), "abc", 3), "glue: TEFromScrap, TEGetScrapLength");
    Handle th = rd32(0xAB4);
    SetHandleSize(th, 4);
    memcpy(G(deref(th)), "wxyz", 4);
    wr16(0xAB0, 4);
    Handle got = NewHandle(0);
    uint32_t off = 0;
    CHECK(G1("TEToScrap", 0, 0, 0, 0, 0) == 0 && GetScrap(got, FOUR_CC('T', 'E', 'X', 'T'), &off) == 4 &&
          !memcmp(G(deref(got)), "wxyz", 4), "glue: TEToScrap");
    /* AppearanceLib's control calls, on a button in the window */
    ControlHandle c = NewControl(w, &(Rect){ 10, 10, 30, 90 }, (const uint8_t *)"\x02" "OK", true, 0, 0, 1,
                                 pushButProc, 0);
    G1("DeactivateControl", c, 0, 0, 0, 0);
    CHECK(GetControlHilite(c) == 255, "glue: DeactivateControl");
    G1("ActivateControl", c, 0, 0, 0, 0);
    CHECK(GetControlHilite(c) == 0, "glue: ActivateControl");
    G1("SetControlVisibility", c, 0, 1, 0, 0);
    CHECK(!IsControlVisible(c), "glue: SetControlVisibility hides");
    G1("SetControlVisibility", c, 1, 1, 0, 0);
    CHECK(IsControlVisible(c), "glue: SetControlVisibility shows");
    wr16(buf, 0);
    CHECK(G1("FindControlUnderMouse", 20u << 16 | 40, w, buf, 0, 0) == c && rd16(buf) == inButton,
          "glue: FindControlUnderMouse (part %d)", rd16(buf));
    CHECK(G1("FindControlUnderMouse", 200u << 16 | 200, w, 0, 0, 0) == 0, "glue: nothing there");
    wr32(buf, 1);
    CHECK((int16_t)G1("GetKeyboardFocus", w, buf, 0, 0, 0) == -4 && rd32(buf) == 0,
          "glue: GetKeyboardFocus: unimpErr, no control");
    DisposeControl(c);
    /* the Component Manager has no components */
    CHECK(G1("FindNextComponent", 0, buf, 0, 0, 0) == 0 && G1("OpenDefaultComponent", 1, 2, 0, 0, 0) == 0,
          "glue: no components");
    DisposePtr(p);
    DisposeHandle(h);
    DisposeHandle(got);
    DisposePtr(buf);
    printf("  PowerPC InterfaceLib glue (0.73's calls): checked on Hello 68k's processor\n");
}

/* ... and HOpenDF, once a volume is mounted (from test_jotter) */
static void test_ppc_glue_files(void)
{
    Ptr buf = NewPtrClear(256);
    uint8_t name[] = "\x08GlueTest";
    memcpy(G(buf), name, 9);
    OSErr me = fm_make_spec(&app.fm, 0, 0, buf, buf + 32);
    OSErr ce = fm_spec_create(&app.fm, buf + 32, FOUR_CC('t', 'e', 's', 't'), FOUR_CC('T', 'E', 'X', 'T'));
    uint32_t vref = (uint16_t)rd16(buf + 32), dir = rd32(buf + 34);   /* the FSSpec: vRefNum, parID */
    wr16(buf + 100, 0);
    int32_t e = (int32_t)G1("HOpenDF", vref, dir, buf, 1, buf + 100);
    CHECK(!me || me == -43, "glue test: FSMakeFSSpec (%d)", me);
    CHECK(!ce, "glue test: FSpCreate (%d)", ce);
    int16_t ref = (int16_t)rd16(buf + 100);
    CHECK(e == 0 && ref > 0, "glue: HOpenDF (%d, refNum %d)", e, ref);
    Ptr pb = buf + 128;
    memset(G(pb), 0, 80);
    wr16(pb + 24, (uint16_t)ref);
    CHECK(ref <= 0 || G1("PBCloseSync", pb, 0, 0, 0, 0) == 0, "glue: the file closes");
    memcpy(G(buf + 200), "\x06NoSuch", 7);
    e = (int32_t)G1("HOpenDF", vref, dir, buf + 200, 1, buf + 100);
    CHECK(e == -43, "glue: HOpenDF, no such file: fnfErr (%d)", e);
    memset(G(pb), 0, 80);
    wr32(pb + 18, buf);
    G1("PBHDeleteSync", pb, 0, 0, 0, 0);
    DisposePtr(buf);
    printf("  PowerPC InterfaceLib glue: HOpenDF checked on Jotter's processor\n");
}

int main(int argc, char **argv)
{
    if (argc < 4) { printf("usage: test_mac68k ROM.rsrc System.rsrc TESTDIR [._Hello68k] [CARD.img ._Jotter]\n"); return 2; }
    const char *hello = NULL, *card = NULL, *jotter = NULL;
    for (int i = 4; i < argc; i++) {
        if (strstr(argv[i], "._Hello68k"))
            hello = argv[i];
        else if (strstr(argv[i], "._Jotter"))
            jotter = argv[i];
        else if (strstr(argv[i], ".img"))
            card = argv[i];
    }
    uint32_t size = 24u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x10000, size, 256);       /* below: low memory, as in the kernel */
    open_path(argv[1]);
    open_path(argv[2]);
    screen = NewPtrClear(SW * SH * 4);
    qd_init_screen(screen, SW, SH, SW * 4);
    InitGraf(NewPtrClear(256) + 200);
    em_hooks = (struct em_hooks){ .wait = fake_wait, .now_us = fake_now, .high_level = high_level };
    Rect sb = { 0, 0, SH, SW };
    em_init(&sb, (Point){ 200, 300 });
    InitWindows();
    InitMenus();
    GrafPtr wmgr;
    GetWMgrPort(&wmgr);
    SetPort(wmgr);
    mac68k_hooks.log = logmsg;

    /* ---- the hand-written programs ---- */
    char path[512];
    outdir = argv[3];
    if (getenv("NINEFOLD_TRY_ONLY"))
        goto try_only;
    snprintf(path, sizeof path, "%s/traps.rsrc", argv[3]);
    int16_t rf = open_path(path);
    CHECK(mac68k_is_app(rf), "traps.rsrc is a 68k application");
    if (!launch(rf, "traps")) {
        uint32_t a5 = app.a5;
        CHECK(rd16(0x934) == 32 && rd32(0x904) == a5, "CurJTOffset, CurrentA5 in low memory");
        run_to_end("traps", 200000);
        CHECK(!app.crashed, "traps: ended normally (%s)", app.why);
        Handle h = rd32(a5 - 4);
        CHECK(h && GetHandleSize(h) == 300 && (int32_t)rd32(a5 - 8) == 300, "NewHandle, SetHandleSize, GetHandleSize: %d",
              (int)rd32(a5 - 8));
        CHECK(rd32(a5 - 12) == 42 && app.seg[2], "a routine in CODE 2, through the jump table and _LoadSeg");
        CHECK(rd16(app.jt + 8 + 2) == 0x4EF9 && rd32(app.jt + 8 + 4) == deref(app.seg[2]) + 4,
              "the jump table entry now jumps into the loaded segment");
        CHECK(rd32(a5 - 16) == TickCount() || rd32(a5 - 16) + 2 >= TickCount(), "TickCount");
        CHECK(rd32(a5 - 20) == 0x0700, "Gestalt('sysv')");
        CHECK(rd32(a5 - 48) == 5 && rd32(a5 - 52) == 4,
              "a 68040: Gestalt('proc') %u, CPUFlag %u, and CPUSHA runs", rd32(a5 - 48), rd32(a5 - 52));
        CHECK(rd32(a5 - 24) != rd32(a5 - 28) && rd32(a5 - 32) == rd32(a5 - 28),
              "trap addresses: WaitNextEvent is there, Launch is _Unimplemented's");
        CHECK(rd8(a5 - 96) == 5 && !memcmp(G(a5 - 95), "-1234", 5) && (int32_t)rd32(a5 - 36) == -1234,
              "NumToString, StringToNum");
        CHECK(rd32(a5 - 40) == 2 && rd32(a5 - 44) && !FrontWindow(),
              "Alert with a 68k filter procedure: it was called with the alert and chose item 2 (got %d)",
              (int)rd32(a5 - 40));
        CHECK((rd32(a5 - 56) & 0xffff) == 0 && (rd32(a5 - 60) & 0xffff) == 20 && !mm_bar_hidden(),
              "MBarHeight 0 hides the menu bar and stays 0 across traps (%u), 20 shows it again (%u)",
              rd32(a5 - 56) & 0xffff, rd32(a5 - 60) & 0xffff);
        printf("  traps: %llu instructions, %llu traps\n", (unsigned long long)app.cpu.instructions,
               (unsigned long long)app.traps);
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    expect_crash(argv[3], "illegal.rsrc", "doesn't know ($4AFC");
    expect_crash(argv[3], "missing.rsrc", "Launch");
    expect_crash(argv[3], "buserr.rsrc", "$F0000000");
    snprintf(path, sizeof path, "%s/files.rsrc", argv[3]);
    rf = open_path(path);
    if (!launch(rf, "files")) {
        run_to_end("files", 1000);
        int16_t e = (int16_t)rd32(app.a5 - 4);
        CHECK(!app.crashed && e < 0 && (int16_t)rd16(app.a5 - 80 + 16) == e,
              "files: _Open of nothing: an error in D0 and ioResult (%d), no crash (%s)", e, app.why);
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* SetDialogItem's parameters, in Pascal order on the stack */
    snprintf(path, sizeof path, "%s/dialog.rsrc", argv[3]);
    rf = open_path(path);
    UseResFile(rf);
    if (!launch(rf, "dialog")) {
        run_to_end("dialog", 2000);
        uint32_t a5 = app.a5;
        Rect got;
        rd_rect(a5 - 28, &got);
        CHECK(!app.crashed && rd32(a5 - 4), "dialog: GetNewDialog from DLOG 128 (%s)", app.why);
        CHECK(rd16(a5 - 8) == 8 && rd32(a5 - 12) == 0x12345678 && got.top == 20 && got.left == 30 &&
              got.bottom == 40 && got.right == 200,
              "dialog: SetDialogItem's type, handle and box read back (%d %08x %d,%d,%d,%d)", rd16(a5 - 8),
              rd32(a5 - 12), got.top, got.left, got.bottom, got.right);
        CHECK(!FrontWindow(), "dialog: DisposeDialog closed it");
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* a window whose definition is a 68k 'WDEF' (8f) */
    snprintf(path, sizeof path, "%s/wdef.rsrc", argv[3]);
    rf = open_path(path);
    UseResFile(rf);
    if (!launch(rf, "wdef")) {
        run_to_end("wdef", 5000);
        uint32_t a5 = app.a5;
        int n[7];
        for (int m = 0; m < 7; m++)
            n[m] = (int16_t)rd16(a5 - 120 + 2 * m);
        CHECK(!app.crashed && rd32(a5 - 4), "wdef: NewWindow (%s)", app.why);
        CHECK(n[3] == 1 && n[2] >= 1 && n[0] >= 1 && n[1] >= 1 && n[4] == 1,
              "wdef: messages new %d, calcRgns %d, draw %d, hit %d, dispose %d", n[3], n[2], n[0], n[1], n[4]);
        CHECK(rd32(a5 - 12) == inContent && rd32(a5 - 8) == rd32(a5 - 4),
              "wdef: FindWindow in its region: the WDEF's wInContent (%d)", (int)rd32(a5 - 12));
        CHECK(rd32(a5 - 16) == inDesk, "wdef: FindWindow outside its region: inDesk (%d)", (int)rd32(a5 - 16));
        CHECK(!FrontWindow(), "wdef: DisposeWindow");
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* a control whose definition is a 68k 'CDEF' (8f) */
    snprintf(path, sizeof path, "%s/cdef.rsrc", argv[3]);
    rf = open_path(path);
    UseResFile(rf);
    if (!launch(rf, "cdef")) {
        run_to_end("cdef", 5000);
        uint32_t a5 = app.a5;
        int n[9];
        for (int m = 0; m < 9; m++)
            n[m] = (int16_t)rd16(a5 - 160 + 2 * m);
        CHECK(!app.crashed && rd32(a5 - 8), "cdef: NewControl (%s)", app.why);
        CHECK(n[3] == 1 && n[0] >= 1 && n[1] == 1 && n[4] == 1,
              "cdef: messages init %d, draw %d, test %d, dispose %d", n[3], n[0], n[1], n[4]);
        CHECK(rd32(a5 - 16) >> 8 & 0xff, "cdef: drawCntl painted the control (GetPixel %08x)", rd32(a5 - 16));
        CHECK(rd32(a5 - 12) == inButton, "cdef: TestControl gives the CDEF's part (%d)", (int)rd32(a5 - 12));
        CHECK(!FrontWindow(), "cdef: DisposeWindow");
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* a menu whose definition is a 68k 'MDEF' (8f) */
    snprintf(path, sizeof path, "%s/mdef.rsrc", argv[3]);
    rf = open_path(path);
    UseResFile(rf);
    if (!launch(rf, "mdef")) {
        struct step ms[] = { { DOWN, 30, 5 }, { MOVE, 40, 40 }, { MOVE, 41, 41 }, { UP, 41, 41 } };
        steps(ms, 4);
        run_to_end("mdef", 100000);
        uint32_t a5 = app.a5;
        int n[4];
        for (int m = 0; m < 4; m++)
            n[m] = (int16_t)rd16(a5 - 180 + 2 * m);
        CHECK(!app.crashed && rd32(a5 - 4), "mdef: GetMenu (%s)", app.why);
        CHECK(n[2] >= 1 && n[0] == 1 && n[1] >= 1, "mdef: messages size %d, draw %d, choose %d", n[2], n[0], n[1]);
        CHECK(rd32(a5 - 12) == (100u << 16 | 40), "mdef: mSizeMsg's size (%08x)", rd32(a5 - 12));
        CHECK(rd32(a5 - 8) == (200u << 16 | 2), "mdef: MenuSelect gives the MDEF's item (%08x)", rd32(a5 - 8));
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* SANE: FP68K, Elems68K and Pack7's decimal calls (8g) */
    snprintf(path, sizeof path, "%s/sane.rsrc", argv[3]);
    rf = open_path(path);
    if (!launch(rf, "sane")) {
        run_to_end("sane", 10000);
        uint32_t a5 = app.a5;
        CHECK(!app.crashed, "sane: ended normally (%s)", app.why);
        static const uint8_t third[10] = { 0x3f, 0xfd, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xab };
        CHECK(!memcmp(G(a5 - 20), third, 10), "sane: FDIVI 1 / 3");
        CHECK(rd8(a5 - 100) == 0 && (int16_t)rd16(a5 - 98) == -10 && rd8(a5 - 96) == 10 &&
              !memcmp(G(a5 - 95), "3333333333", 10), "sane: FX2DEC to 10 digits");
        CHECK(rd8(a5 - 200) == 14 && !memcmp(G(a5 - 199), "3.333333333e-1", 14), "sane: Dec2Str \"%.*s\"",
              rd8(a5 - 200), (const char *)G(a5 - 199));
        CHECK(rd8(a5 - 162) == 0xff && rd8(a5 - 164) == 0xff, "sane: FCMPX 1/3 < 0.5 sets N and C");
        CHECK(rd16(a5 - 54) == 3, "sane: log2 8 through Elems68K, FX2I: %d", (int16_t)rd16(a5 - 54));
        CHECK(rd16(a5 - 56) == 10 && rd8(a5 - 142) == 0 && rd8(a5 - 140) == 1 && rd8(a5 - 136) == 3,
              "sane: PStr2Dec stops at the x (index %d)", (int16_t)rd16(a5 - 56));
        CHECK(rd32(a5 - 150) == 0xC0938800 && rd32(a5 - 146) == 0, "sane: FDEC2D -1250 (%08x)", rd32(a5 - 150));
        CHECK(rd16(a5 - 160) == 0x1000, "sane: the environment has inexact (%04x)", rd16(a5 - 160));
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* the Sound Manager through its traps and _SoundDispatch (11e) */
    snprintf(path, sizeof path, "%s/sound.rsrc", argv[3]);
    rf = open_path(path);
    if (!launch(rf, "sound")) {
        int open_before = snd_channels_open();
        run_to_end("sound", 2000);
        uint32_t a5 = app.a5;
        CHECK(!app.crashed, "sound: ended normally (%s)", app.why);
        CHECK(rd32(a5 - 8) == 0 && rd32(a5 - 4), "sound: SndNewChannel gave a channel (%d)", (int16_t)rd32(a5 - 8));
        CHECK(rd32(a5 - 12) == SndSoundManagerVersion(), "sound: SndSoundManagerVersion %08x", rd32(a5 - 12));
        CHECK(rd32(a5 - 16) == 0, "sound: SndDoCommand freqDurationCmd (%d)", (int16_t)rd32(a5 - 16));
        CHECK(rd32(a5 - 20) == 0 && rd8(a5 - 80 + 12) == 1,
              "sound: SndChannelStatus says busy with the note (%d, busy %d)", (int16_t)rd32(a5 - 20), rd8(a5 - 68));
        CHECK(rd32(a5 - 24) == 0 && snd_channels_open() == open_before,
              "sound: SndDisposeChannel (%d), no channel left open", (int16_t)rd32(a5 - 24));
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* traps added for compatibility (12) */
    snprintf(path, sizeof path, "%s/compat.rsrc", argv[3]);
    rf = open_path(path);
    if (!launch(rf, "compat")) {
        run_to_end("compat", 2000);
        uint32_t a5 = app.a5;
        CHECK(!app.crashed, "compat: ended normally (%s)", app.why);
        CHECK(rd32(a5 - 4) == 0x18000 && rd32(a5 - 8) == 16, "compat: FixDiv %08x, BitShift %d", rd32(a5 - 4),
              rd32(a5 - 8));
        CHECK(rd32(a5 - 12) == (29u << 16 | 20), "compat: PinRect %08x", rd32(a5 - 12));
        CHECK(rd32(a5 - 16) == 0, "compat: SystemEdit false");
        CHECK(rd32(a5 - 40) == 0xfffffffe && rd32(a5 - 36) == 0, "compat: LongMul %08x %08x", rd32(a5 - 40), rd32(a5 - 36));
        CHECK(rd32(a5 - 20) == rd32(a5 - 24), "compat: the stack is where it was (%08x, %08x)", rd32(a5 - 20),
              rd32(a5 - 24));
        mac68k_unload(&app);
    }
    CloseResFile(rf);

    /* ---- Hello 68k, compiled with clang ---- */
    if (hello) {
        rf = open_appledouble(hello);
        CHECK(rf > 0 && mac68k_is_app(rf), "Hello68k is a 68k application");
        UseResFile(rf);                 /* as the Process Manager does: its resources come first */
        if (rf > 0 && !launch(rf, "Hello 68k")) {
            /* a click in the window (WIND 128: 70,60 - 380,540), then Command-Q */
            struct step s[] = { { MOVE, 300, 300 }, { MOVE, 300, 300 }, { DOWN, 200, 250 }, { UP, 200, 250 },
                                { MOVE, 200, 250 }, { MOVE, 200, 250 } };
            run_script(s, 6);
            for (int i = 0; i < 200 && pos < nscript && !app.done; i++)
                mac68k_run(&app, 20000);
            CHECK(!app.crashed, "Hello 68k: running (%s)", app.why);
            WindowPtr w = FrontWindow();
            CHECK(w && rd32(app.qd_port_var) == w, "its window is in front, and qd.thePort is it");
            /* text in the window's top band, the purple spot where we clicked */
            int dark = 0;
            for (int y = 80; y < 100; y++)
                for (int x = 70; x < 250; x++)
                    dark += px(x, y) == 0x000000;
            CHECK(dark > 100, "\"Hello from 68k code!\" drawn (%d black pixels)", dark);
            CHECK(px(200, 250) == 0x662397, "the click left a purple mark (pixel %06x)", px(200, 250));
            CHECK(px(200 + 20, 250) != 0x662397, "only 12 pixels wide");
            test_ppc_glue(w);
            if (getenv("MAC68K_SHOT")) {   /* a picture of the screen, to look at */
                FILE *f = fopen(getenv("MAC68K_SHOT"), "wb");
                fprintf(f, "P6\n%d %d\n255\n", SW, SH);
                for (int y = 0; y < SH; y++)
                    for (int x = 0; x < SW; x++) {
                        uint32_t v = px(x, y);
                        fputc((int)(v >> 16), f), fputc((int)(v >> 8 & 255), f), fputc((int)(v & 255), f);
                    }
                fclose(f);
            }
            struct step q[] = { { CMDKEY, 'q', 0 } };
            run_script(q, 1);
            run_to_end("Hello 68k", 20000000);
            CHECK(app.done && !app.crashed, "Command-Q quits it (%s)", app.why);
            printf("  Hello 68k: %llu instructions, %llu traps\n", (unsigned long long)app.cpu.instructions,
                   (unsigned long long)app.traps);
            mac68k_unload(&app);
        }
    } else {
        printf("  (no ._Hello68k given: the compiled application was not tried)\n");
    }

    if (card && jotter) {
        test_jotter(card, jotter);
        test_find_folder(outdir);
    }
    else
        printf("  (no card image and ._Jotter given: Jotter was not tried)\n");

    const char *almanac = getenv("NINEFOLD_ALMANAC");
    if (almanac)
        test_almanac(almanac);
    else
        printf("  (NINEFOLD_ALMANAC not set: Almanac, built with Retro68, was not tried)\n");
    const char *interest = getenv("NINEFOLD_INTEREST");
    if (interest)
        test_interest(interest);
    else
        printf("  (NINEFOLD_INTEREST not set: Interest, built with Retro68, was not tried)\n");
    const char *plotter = getenv("NINEFOLD_PLOTTER");
    if (plotter)
        test_plotter(plotter, false);
    else
        printf("  (NINEFOLD_PLOTTER not set: Plotter, built with Retro68 for a 68881, was not tried)\n");
    const char *plotter040 = getenv("NINEFOLD_PLOTTER040");
    if (plotter040)
        test_plotter(plotter040, true);
    const char *gazette = getenv("NINEFOLD_GAZETTE");
    if (gazette)
        test_gazette(gazette);
    else
        printf("  (NINEFOLD_GAZETTE not set: Gazette, built with Retro68, was not tried)\n");
    const char *courier = getenv("NINEFOLD_COURIER");
    if (courier)
        test_courier(courier);
    else
        printf("  (NINEFOLD_COURIER not set: Courier, built with Retro68, was not tried)\n");
    const char *relay = getenv("NINEFOLD_RELAY");
    if (relay)
        test_relay(relay, false);
    const char *wire68 = getenv("NINEFOLD_WIRE");
    if (wire68)
        test_wire(wire68, false);
    const char *loom = getenv("NINEFOLD_LOOM");
    if (loom)
        test_loom(loom);
    const char *metronome = getenv("NINEFOLD_METRONOME");
    if (metronome)
        test_metronome(metronome);
    const char *herald = getenv("NINEFOLD_HERALD");
    if (herald)
        test_herald(herald);
    const char *porter = getenv("NINEFOLD_PORTER");
    if (porter)
        test_porter(porter);
    if (porter && card)
        test_porter_pair(porter);
    const char *poster = getenv("NINEFOLD_POSTER");
    if (poster && card && jotter)
        test_poster(poster, false);
    else
        printf("  (NINEFOLD_POSTER or the card not given: Poster, built with Retro68, was not tried)\n");
try_only:
    if (getenv("NINEFOLD_TRY_ONLY") && card && mount_card(card))   /* a System Folder, files to open */
        vfs_mkdir("/boot/ninefold");
    if (getenv("NINEFOLD_TRY")) {                       /* programs from elsewhere, tried and reported */
        trying = true;
        if (getenv("NINEFOLD_TRY_TRACE"))
            mac68k_hooks.trap = trace_trap;
        char list[2048];
        snprintf(list, sizeof list, "%s", getenv("NINEFOLD_TRY"));
        for (char *e = strtok(list, ":"); e; e = strtok(NULL, ":")) {
            char *eq = strchr(e, '=');
            if (eq) {
                *eq = 0;
                try_app(e, eq + 1);
            }
        }
        trying = false;
        mac68k_hooks.trap = NULL;
        if (getenv("NINEFOLD_TRY_ONLY"))
            return 0;
    }
    const char *scribble = getenv("NINEFOLD_SCRIBBLE");
    courier = getenv("NINEFOLD_COURIER"), poster = getenv("NINEFOLD_POSTER");     /* (set again: try_only skips them) */
    if (poster && scribble && card && jotter)
        test_scribble(poster, scribble, false);
    else
        printf("  (NINEFOLD_SCRIBBLE or Poster not given: the desk accessory was not tried)\n");
    const char *telegraph = getenv("NINEFOLD_TELEGRAPH");
    if (courier && telegraph && card && jotter)
        test_telegraph(courier, telegraph);
    else
        printf("  (NINEFOLD_TELEGRAPH, NINEFOLD_COURIER or the card not given: Telegraph was not tried)\n");

    /* 9c: the same programs built for the PowerPC, under the same checks */
    const char *almanac_ppc = getenv("NINEFOLD_PPC_ALMANAC");
    const char *courier_ppc = getenv("NINEFOLD_PPC_COURIER");
    const char *telegraph_ppc = getenv("NINEFOLD_PPC_TELEGRAPH");
    if (almanac_ppc)
        test_almanac(almanac_ppc);
    if (courier_ppc)
        test_courier(courier_ppc);
    if (courier_ppc && telegraph_ppc && card && jotter)
        test_telegraph(courier_ppc, telegraph_ppc);
    const char *abacus = getenv("NINEFOLD_PPC_ABACUS");
    if (abacus)
        test_abacus(abacus);
    const char *tally = getenv("NINEFOLD_PPC_TALLY");
    if (tally)
        test_tally(tally);
    const char *wire = getenv("NINEFOLD_PPC_WIRE");
    if (wire)
        test_wire(wire, true);
    const char *relay_ppc = getenv("NINEFOLD_PPC_RELAY");
    if (relay_ppc)
        test_relay(relay_ppc, true);
    const char *poster_ppc = getenv("NINEFOLD_PPC_POSTER");
    if (poster_ppc && card && jotter)
        test_poster(poster_ppc, true);
    if (poster_ppc && scribble && card && jotter)
        test_scribble(poster_ppc, scribble, true);
    if (!almanac_ppc)
        printf("  (NINEFOLD_PPC_ALMANAC not set: no PowerPC applications were tried; see docs/PPC.md)\n");

    printf("test_mac68k: %s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
