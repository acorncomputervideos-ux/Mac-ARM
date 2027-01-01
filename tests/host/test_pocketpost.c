/*
 * Pocket Post's web server (apps/pocketpost/web.h) without its window, on
 * this computer's own sockets and files (original).
 *     test_pocketpost FOLDER [PORTFILE]
 * The key is "abcdefghjk". Words from the phone that begin "say " are
 * answered with what follows; "file NAME" sends FOLDER/NAME; "quit" ends it.
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define ksnprintf snprintf
typedef int16_t OSErr;
typedef uint32_t OSType;
typedef struct { int16_t vRefNum; int32_t parID; uint8_t name[64]; } FSSpec;
enum { noErr = 0, eofErr = -39, fsRdPerm = 1, fsRdWrPerm = 3 };
#include "macroman.h"
static uint32_t TickCount(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 60 + t.tv_nsec / 16666667); }
static uint32_t NFClockNow(void) { return (uint32_t)time(NULL) + 2082844800u; }
static int NetTCPListen(uint16_t port)
{
    int s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0), on = 1;
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
    a.sin_addr.s_addr = htonl(0x7f000001);
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    if (bind(s, (void *)&a, sizeof a) || listen(s, 8)) { close(s); return -5; }
    return s;
}
static int NetTCPAccept(int l) { int s = accept4(l, NULL, NULL, SOCK_NONBLOCK); return s < 0 ? -11 : s; }
static int NetTCPSend(int c, const void *p, int n) { ssize_t k = send(c, p, (size_t)(n < 3000 ? n : 3000), MSG_NOSIGNAL); return k >= 0 ? (int)k : errno == EAGAIN ? -11 : -5; }
static int NetTCPReceive(int c, void *p, int n) { ssize_t k = recv(c, p, (size_t)(n > 1 ? 1 + rand() % n : n), 0); return k >= 0 ? (int)k : errno == EAGAIN ? -11 : -5; }
static int NetTCPClose(int c) { shutdown(c, SHUT_WR); return close(c); }
static void NetTCPAbort(int c) { close(c); }

static const char *root;
static char *path(const FSSpec *s) { static char p[700]; snprintf(p, sizeof p, "%s/%.*s", root, s->name[0], s->name + 1); return p; }
static FSSpec named(const char *n) { FSSpec s = { 0 }; s.name[0] = (uint8_t)strlen(n); memcpy(s.name + 1, n, s.name[0]); return s; }
static OSErr FSpOpenDF(const FSSpec *s, int8_t how, int16_t *ref) { int f = open(path(s), how == fsRdPerm ? O_RDONLY : O_RDWR); if (f < 0) return -43; *ref = (int16_t)f; return 0; }
static OSErr FSClose(int16_t f) { return close(f) ? -38 : 0; }
static OSErr GetEOF(int16_t f, int32_t *n) { struct stat s; fstat(f, &s); *n = (int32_t)s.st_size; return 0; }
static OSErr FSRead(int16_t f, int32_t *n, void *p) { ssize_t k = read(f, p, (size_t)*n); OSErr e = k < *n ? eofErr : 0; *n = (int32_t)k; return e; }
static OSErr FSWrite(int16_t f, int32_t *n, const void *p) { *n = (int32_t)write(f, p, (size_t)*n); return 0; }
static OSErr FSpDelete(const FSSpec *s) { return unlink(path(s)) ? -43 : 0; }

#include "apps/common/when.h"
#include "apps/pocketpost/web.h"
static bool quit;
static void pp_news(struct pp_item *it)
{
    if (it->kind != PP_WORDS)
        return;
    if (pp_begins(it->text, "quit")) {
        quit = true;
    } else if (pp_begins(it->text, "say ")) {
        char t[PP_TEXT + 1];
        strcpy(t, it->text + 4);
        strcpy(pp_add(PP_WORDS, true)->text, t);
    } else if (pp_begins(it->text, "file ")) {
        FSSpec s = named(it->text + 5);
        struct stat st = { 0 };
        stat(path(&s), &st);
        struct pp_item *to = pp_add(PP_FILE, true);
        bool shows;
        snprintf(to->name, sizeof to->name, "%.*s", s.name[0], s.name + 1), to->spec = s, to->size = (uint32_t)st.st_size;
        pp_type(to->name, &shows), to->kind = shows ? PP_PICTURE : PP_FILE;
    }
}
static bool pp_coming(const char *name, uint32_t size, FSSpec *part)
{
    static int k;
    char t[40];
    (void)name;
    if (size > 50000000)
        return false;
    snprintf(t, sizeof t, "Arriving %d", ++k), *part = named(t);
    int f = open(path(part), O_CREAT | O_TRUNC | O_WRONLY, 0600);
    return f >= 0 && !close(f);
}
static bool pp_landed(const char *name, const FSSpec *part, struct pp_item *it)
{
    char from[700], m[64];
    utf8_to_macroman(name, m, 60);
    for (char *p = m; *p; p++)
        if (*p == '/')
            *p = '_';
    strcpy(from, path(part));
    it->spec = named(m), it->kind = PP_FILE;
    snprintf(it->name, sizeof it->name, "%s", m);
    return !rename(from, path(&it->spec));
}
static bool pp_near(int sock) { (void)sock; return true; }

int main(int argc, char **argv)
{
    root = argv[1];
    FILE *f = fopen("apps/pocketpost/page.html", "rb");
    static uint8_t page[60000], rooms[PP_CONNS][PP_BUF];
    pp_npage = (int)fread(page, 1, sizeof page, f), pp_page = page, fclose(f);
    pp_icon = (const uint8_t *)"\211PNG", pp_nicon = 4;
    pp_item = calloc(PP_ITEMS, sizeof *pp_item);
    for (int i = 0; i < PP_CONNS; i++)
        pc[i].buf = rooms[i];
    strcpy(pp_key, "abcdefghjk"), strcpy(pp_who, "Jo \"Café\"'s Ninefold");
    while (!quit || pp_busy(&(uint32_t){ 0 }, &(const char *){ 0 }, &(bool){ 0 })) {
        int was = pp_listener;
        pp_tick(true);
        if (was < 0 && pp_listener >= 0 && argc > 2) {
            f = fopen(argv[2], "w"), fprintf(f, "%d", pp_port), fclose(f);
        }
        nanosleep(&(struct timespec){ 0, 1000000 }, NULL);
    }
    for (int i = 0; i < 50; i++)
        pp_tick(true), nanosleep(&(struct timespec){ 0, 1000000 }, NULL);
    pp_close();
    free(pp_item);
    return 0;
}
