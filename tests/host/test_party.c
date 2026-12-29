/*
 * apps/partyline/irc.h over this machine's sockets, with Ninefold's own
 * TLS (test_party.py runs it, with servers to talk to):
 *   test_party ROOTS NOW < script       lines: "net I HOST:PORT tls|plain NICK
 *       PASS JOIN RUN", "@I room" (go there), "> words" (type), "wait TEXT",
 *       "until STATE I", "meet I room" (until it is there), "ignore MASKS", "words W,W", "show", "people", "got N" (until N
 *       rooms are listed), "rest MS"
 *   test_party fuzz SEED                lines made of rubbish
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "tls.h"
#include "errors.h"
#define ksnprintf snprintf
#define kvsnprintf vsnprintf
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
enum { kNetClosed = 0, kNetSynSent = 2, kNetEstablished = 4 };
static int64_t now;
static uint32_t ahead;
static struct { int fd; struct tls *t; bool used; } con[16];
static int opened, shut;
enum { SPEED = 12 };                   /* its minutes are our five seconds */
static uint32_t real(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 60 + ts.tv_nsec / 16666667);
}
static uint32_t TickCount(void) { return real() * SPEED + ahead; }
static bool NetParseAddress(const char *s, uint32_t *ip) { return inet_pton(AF_INET, s, ip) == 1 ? (*ip = ntohl(*ip), true) : false; }
static int NetLookup(const char *s, uint32_t *ip) { return strcmp(s, "localhost") ? E_NOENT : (*ip = INADDR_LOOPBACK, 0); }
static int NetTCPConnect(uint32_t ip, uint16_t port)
{
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(ip) };
    int h = 0;
    while (con[h].used)
        h++;
    con[h].used = true;
    con[h].fd = socket(AF_INET, SOCK_STREAM, 0);
    fcntl(con[h].fd, F_SETFL, O_NONBLOCK);
    if (connect(con[h].fd, (struct sockaddr *)&to, sizeof to) && errno != EINPROGRESS)
        printf("connect: %s\n", strerror(errno));
    opened++;
    return h;
}
static int NetTCPState(int h)
{
    int e = 0;
    socklen_t n = sizeof e, m = sizeof(struct sockaddr_in);
    struct sockaddr_in who;
    getsockopt(con[h].fd, SOL_SOCKET, SO_ERROR, &e, &n);
    return e ? kNetClosed : getpeername(con[h].fd, (struct sockaddr *)&who, &m) ? kNetSynSent : kNetEstablished;
}
static int NetTCPSend(int h, const void *d, int n)
{
    ssize_t k = send(con[h].fd, d, (size_t)MIN(n, 100), MSG_NOSIGNAL);         /* a little at a time */
    return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNRESET;
}
static int NetTCPReceive(int h, void *b, int cap)
{
    ssize_t k = recv(con[h].fd, b, (size_t)cap, 0);
    return k >= 0 ? (int)k : errno == EAGAIN ? E_AGAIN : E_CONNRESET;
}
static void NetTCPAbort(int h) { close(con[h].fd); con[h].used = false; shut++; }
static int turn(int h)
{
    struct tls *t = con[h].t;
    const uint8_t *p;
    uint8_t b[2048];
    size_t n;
    int k;
    if (NetTCPState(h) != kNetEstablished)
        return NetTCPState(h) == kNetClosed ? E_CONNREFUSED : 0;
    for (int i = 0; i < 8; i++) {
        while ((n = tls_out(t, &p)) != 0 && (k = NetTCPSend(h, p, (int)n)) > 0)
            tls_sent(t, (size_t)k);
        k = NetTCPReceive(h, b, (int)MIN(sizeof b, tls_room(t)));
        if (k > 0)
            tls_feed(t, b, (size_t)k);
        if (tls_error(t))
            return tls_error(t);
        if (tls_ended(t))
            return 2;
        if (k != E_AGAIN && k <= 0)
            return E_CONNRESET;
    }
    return tls_ready(t) ? 1 : 0;
}
static int NetTLSConnect(const char *host, uint16_t port)
{
    uint8_t r[64];
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(r, 1, 64, f) != 64)
        return E_IO;
    fclose(f);
    int h = NetTCPConnect(INADDR_LOOPBACK, port);
    con[h].t = tls_new(host, now, r);
    return h;
}
static int NetTLSState(int h) { return turn(h); }
static int NetTLSSend(int h, const void *d, int n) { int e = turn(h), k = e < 0 ? e : tls_write(con[h].t, d, (size_t)n); turn(h); return k ? k : E_AGAIN; }
static int NetTLSReceive(int h, void *b, int cap) { int e = turn(h), k = tls_read(con[h].t, b, (size_t)cap); return k ? k : e < 0 ? e : e == 2 ? 0 : E_AGAIN; }
static int NetTLSClose(int h) { tls_free(con[h].t); con[h].t = NULL; NetTCPAbort(h); return 0; }
static const char *NetTLSErrorText(int e) { return e <= -200 ? tls_error_text(e) : "The connection did not work."; }

#include "apps/partyline/irc.h"

static void *ir_alloc(size_t n) { return calloc(1, n); }
static void ir_free(void *p) { free(p); }
static uint32_t clock_now;
static uint32_t ir_clock(void) { return clock_now; }
static void ir_opened(struct ir_room *r) { (void)r; }
static struct ir_room *here;
static bool quiet;
static void ir_called(struct ir_room *r, const struct ir_line *l) { if (!quiet) printf("called %s <%s> %s\n", r->shown, l->who, l->text); }
static void ir_gone(struct ir_room *r) { if (here == r) here = NULL; for (int i = 0; i < IR_NETS; i++) if (ir_asked_in[i] == r) ir_asked_in[i] = NULL; }
static void ir_arrived(struct ir_room *r) { here = r; }
static void ir_friend(struct ir_net *n, const struct ir_pal *p, bool first) { if (!quiet) printf("friend %d %s %s%s\n", (int)(n - ir_net), p->nick, p->here >> (n - ir_net) & 1 ? "here" : "gone", first ? " first" : ""); }

static bool said(const char *what)
{
    for (int i = 0; i < ir_rooms; i++) {
        struct ir_room *r = ir_room[i];
        for (uint32_t k = r->total > IR_LINES ? r->total - IR_LINES : 0; k < r->total; k++) {
            char t[700];
            const struct ir_line *l = &r->line[k % IR_LINES];
            snprintf(t, sizeof t, "<%s> %s", l->who, l->text);
            if (strstr(t, what))
                return true;
        }
    }
    return false;
}
static void show(void)
{
    static const char kinds[] = "sani*!d";
    for (int i = 0; i < ir_rooms; i++) {
        struct ir_room *r = ir_room[i];
        printf("room %d %s joined=%d people=%d unread=%d called=%d modes=%s topic=%s\n", r->net, r->kind ? r->shown : "(server)", r->joined, r->people, r->unread, r->called, r->modes, r->topic);
        for (uint32_t k = 0; k < r->total; k++)
            printf("  %c%s <%s> %s\n", kinds[r->line[k % IR_LINES].kind], r->line[k % IR_LINES].flags & F_MINE ? "m" : "", r->line[k % IR_LINES].who, r->line[k % IR_LINES].text);
    }
}
static void sound(void)                 /* everything as it should be, whatever was said */
{
    for (int i = 0; i < ir_rooms; i++) {
        struct ir_room *r = ir_room[i];
        if (r->people < 0 || r->people > IR_PEOPLE || (r->people && r->kind != R_CHANNEL))
            printf("BROKEN people\n"), exit(1);
        for (int k = 1; k < r->people; k++)
            if (ir_order(r, &r->who[k - 1], &r->who[k]) > 0)
                printf("BROKEN order\n"), exit(1);
        if (strlen(r->name) >= IR_NAME || strlen(r->topic) >= IR_TEXT)
            printf("BROKEN text\n"), exit(1);
    }
}
static int fuzz(unsigned seed)
{
    static const char *const word[] = { "PRIVMSG", "NOTICE", "JOIN", "PART", "QUIT", "NICK", "MODE", "KICK", "TOPIC", "353", "366", "332", "324", "005", "001", "322", "323", "321", "433", "CAP", "LS", "ACK",
        "AUTHENTICATE", "#a", "#b", "&c", "me", "bob", "@bob", "+al", "\001ACTION x\001", "\001PING 5\001", "\001", "PREFIX=(qaohv)~&@%+", "PREFIX=(ov", "CHANMODES=a,b,c,d", "CHANTYPES=", "+ov-l", "+kkb", "311", "317", "319",
        "\0033,4hi", "\003", "\xc3\xa9\xf0\x9f\x98\x80", "99999999999999", "*", ":", "::", "sasl", "multi-prefix", "=", "900", "471", "INVITE", "AWAY", "ERROR", "CASEMAPPING=ascii", "303", "730", "731", "MONITOR=9", "bob!u@h,al", "CHGHOST", "\004ff", "401", "404", "PONG", "PING" };
    static char l[20000];
    srand(seed);
    quiet = true;
    struct ir_net *n = &ir_net[0];
    n->set.used = 1, n->c = -1;
    strcpy(n->set.host, "x"), strcpy(n->set.nick, "me"), strcpy(n->set.pass, "p"), strcpy(n->nick, "me");
    ir_open(n, R_SERVER, "");
    ir_befriend("bob", true), ir_befriend("al", true);
    clock_now = 3800000000u;
    strcpy(ir_ignored, "al!*@* *z*"), strcpy(ir_words, "hi, two words");
    for (int i = 0; i < 60000; i++) {
        if (i % 500 == 0)
            ir_usual(n);
        if (n->state != IR_HELLO && n->state != IR_ON)
            n->state = rand() % 3 ? IR_ON : IR_HELLO, n->secure = rand() % 2, strcpy(n->nick, "me");
        l[0] = 0;
        if (rand() % 8)
            sprintf(l, "%s:%s!u@h ", rand() % 5 ? "" : rand() % 2 ? "@time=2026-12-29T16:40:05.000Z " : "@a=b;time=2026-1", rand() % 3 ? word[23 + rand() % 7] : "x[y]");
        int k = rand() % 40 ? 1 + rand() % 7 : 300;
        while (k--) {
            strcat(l, rand() % 30 ? word[(unsigned)rand() % ARRAY_SIZE(word)] : "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz");
            strcat(l, " ");
            if (rand() % 6 == 0)
                strcat(l, ":");
        }
        for (k = rand() % 4 ? 0 : rand() % 5; k; k--)
            l[(size_t)rand() % (strlen(l) + 1)] = (char)(rand() % 255 + 1);
        strcat(l, "\r\n");
        n->c = -1;
        ir_take(n, l, (int)strlen(l));
        n->out_n = rand() % 9 ? n->out_n : 0;
        if (rand() % 5 == 0 && ir_rooms) {      /* and rubbish typed */
            char t[300];
            bool list;
            snprintf(t, sizeof t, "/%s %s %s %s", ir_cmds[(unsigned)rand() % ARRAY_SIZE(ir_cmds)].name, word[(unsigned)rand() % ARRAY_SIZE(word)], word[(unsigned)rand() % ARRAY_SIZE(word)], word[(unsigned)rand() % ARRAY_SIZE(word)]);
            if (!strncmp(t, "/quit", 5) || !strncmp(t, "/bye", 4) || strstr(t, "connect"))
                continue;
            n->wire_n = n->wire_at = 0;
            ir_typed(ir_room[rand() % ir_rooms], t, &list);
        }
        sound();
    }
    printf("fuzz %u ok, %d rooms\n", seed, ir_rooms);
    while (ir_rooms)
        ir_shut(ir_room[0]);
    return 0;
}

int main(int argc, char **argv)
{
    static uint8_t roots[4096];
    static char l[6000];
    (void)ml_write, (void)ml_read, (void)ml_put_date, (void)ml_people_ok, (void)ml_date, (void)ml_person;
    setvbuf(stdout, NULL, _IOLBF, 0);
    for (int i = 0; i < IR_NETS; i++)
        ir_net[i].c = -1;
    if (argc == 3 && !strcmp(argv[1], "fuzz"))
        return fuzz((unsigned)atoi(argv[2]));
    if (argc < 3)
        return 2;
    FILE *f = fopen(argv[1], "rb");
    tls_extra_roots = roots;
    tls_extra_roots_size = f ? (uint32_t)fread(roots, 1, sizeof roots, f) : 0;
    if (f)
        fclose(f);
    now = atoll(argv[2]);
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0;
        char *a = strchr(l, ' ');
        a = a ? a + 1 : l + strlen(l);
        if (!strncmp(l, "net ", 4)) {
            char *w[8] = { 0 };
            int k = 0;
            for (char *p = strtok(a, "\t"); p && k < 8; p = strtok(NULL, "\t"))
                w[k++] = p;
            struct ir_net *n = &ir_net[atoi(w[0])];
            memset(&n->set, 0, sizeof n->set);
            n->set.used = 1;
            strcpy(n->set.name, "Test"), strcpy(n->set.host, w[1]);
            n->set.tls = !strcmp(w[2], "tls");
            strcpy(n->set.nick, w[3]);
            strcpy(n->set.pass, strcmp(w[4], "-") ? w[4] : "");
            strcpy(n->set.join, strcmp(w[5], "-") ? w[5] : "");
            strcpy(n->set.run, strcmp(w[6], "-") ? w[6] : "");
            here = ir_open(n, R_SERVER, "");
            ir_connect(n);
        } else if (l[0] == '@') {
            struct ir_net *n = &ir_net[l[1] - '0'];
            here = *a ? ir_find(n, a) : ir_server(n);
            printf("%s\n", here ? "here" : "NO SUCH ROOM");
        } else if (l[0] == '>') {
            bool list;
            struct ir_room *r = here ? ir_typed(here, a, &list) : NULL;
            if (!here)
                here = ir_server(&ir_net[0]);
            if (r)
                here = r;
        } else if (!strncmp(l, "wait", 4) || !strncmp(l, "meet", 4) || !strncmp(l, "until", 5) || !strncmp(l, "got ", 4) || !strncmp(l, "rest", 4)) {
            uint32_t t0 = real();
            bool ok = false, rest = l[0] == 'r';
            int ticks = rest ? atoi(a) * 60 / 1000 : 9 * 60;
            while (!ok && (int32_t)(real() - t0) < ticks) {
                ir_step();
                ok = !rest && (l[0] == 'w' ? said(a) : l[0] == 'm' ? ir_find(&ir_net[a[0] - '0'], a + 2) != NULL : l[0] == 'g' ? ir_listed >= atoi(a) : ir_net[a[2] - '0'].state == a[0] - '0');
                usleep(300);
            }
            if (!rest)
                printf("%s %s\n", ok ? "saw" : "NEVER", a);
        } else if (!strcmp(l, "show")) {
            show();
        } else if (!strcmp(l, "people")) {
            for (int i = 0; here && i < here->people; i++)
                printf("%c%s%s ", ir_sign(&ir_net[here->net], here->who[i].modes) ? ir_sign(&ir_net[here->net], here->who[i].modes) : ' ', here->who[i].nick, here->who[i].away ? "(away)" : "");
            printf("\n");
        } else if (!strcmp(l, "list")) {
            printf("list %d:", ir_listed);
            for (int i = 0; i < MIN(ir_listed, 5); i++)
                printf(" %s=%d(%s)", ir_list[i].name, ir_list[i].users, ir_list[i].topic);
            printf("\n");
        } else if (!strncmp(l, "ignore ", 7)) {
            strcpy(ir_ignored, a);
        } else if (!strncmp(l, "words ", 6)) {
            strcpy(ir_words, a);
        } else if (!strncmp(l, "clock ", 6)) {
            clock_now = (uint32_t)strtoul(a, NULL, 10);
        } else if (!strcmp(l, "times")) {
            for (int i = 0; here && i < (int)here->total; i++)
                printf("at %u %d %s\n", here->line[i % IR_LINES].when, here->line[i % IR_LINES].flags, here->line[i % IR_LINES].text);
        } else if (!strncmp(l, "later ", 6)) {
            ahead += (uint32_t)atoi(a) * 60;
        }
        sound();
    }
    for (int i = 0; i < IR_NETS; i++)
        if (ir_net[i].set.used)
            ir_quit(&ir_net[i], "bye");
    while (ir_rooms)
        ir_shut(ir_room[0]);
    printf(opened == shut ? "closed all\n" : "LEFT OPEN\n");
    return opened != shut;
}
