/* Ninefold's Bluetooth on a PC, for test_bluetooth.py: the wire is a TCP
 * connection to a chip that is not there. Orders come on standard input, a
 * line each; what happens goes to standard output. */
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "bluetooth/bt.h"
#include "bluetooth/sbc.h"

static int fd, tone, press;
static uint32_t baud = 115200;
int kprintf(const char *f, ...) { va_list a; va_start(a, f); printf("log "); int r = vprintf(f, a); va_end(a); return r; }
int ksnprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static uint64_t now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000; }
static void send_(const uint8_t *p, size_t n) { while (n) { ssize_t k = write(fd, p, n); if (k <= 0) exit(3); p += k; n -= (size_t)k; } }
static size_t receive(uint8_t *p, size_t n) { ssize_t k = recv(fd, p, n, MSG_DONTWAIT); if (!k) exit(0); return k < 0 ? 0 : (size_t)k; }
static void sleep_(int ms) { usleep((useconds_t)ms * 1000); }
static void speed(uint32_t b) { baud = b; printf("speed %u\n", b); }
static void button(int k) { press = k; printf("button %02x\n", k); }
static void mix(int16_t *p, uint32_t n)
{
    static uint32_t t;
    for (uint32_t i = 0; i < n; i++, t++) {
        p[2 * i] = tone ? (int16_t)(9000 * sin(t * 440 * 2 * M_PI / 44100)) : 0;
        p[2 * i + 1] = tone ? (int16_t)(9000 * sin(t * 1000 * 2 * M_PI / 44100)) : 0;
    }
}
static uint8_t patch[100000];
static size_t pn;
static const uint8_t *get_patch(int version, size_t *n) { printf("version %04x\n", version); *n = pn; return patch; }
static void address(const char *s, uint8_t a[6]) { unsigned v[6] = { 0 }; sscanf(s, "%x:%x:%x:%x:%x:%x", v + 5, v + 4, v + 3, v + 2, v + 1, v); for (int i = 0; i < 6; i++) a[i] = (uint8_t)v[i]; }

#define ADDR(a) (a)[5], (a)[4], (a)[3], (a)[2], (a)[1], (a)[0]
int main(int n, char **v)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (n < 3)
        return 2;
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons((uint16_t)atoi(v[1])), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(fd, (void *)&to, sizeof to))
        return 2;
    bt_platform = (struct bt_platform){ send_, receive, now, sleep_, speed, mix, button, NULL };
    FILE *f = fopen(v[2], "rb");
    if (f)
        pn = fread(patch, 1, sizeof patch, f), fclose(f), bt_platform.patch = get_patch;
    if (!bt_start((const uint8_t *)"\x11\x22\x33\x44\x55\x66", "Ninefold", 3000000))
        printf("failed %s\n", bt.failure);
    unsigned news = ~0u;
    for (;;) {
        bt_poll();
        if (news != bt.news) {
            news = bt.news;
            printf("state %d %02x:%02x:%02x:%02x:%02x:%02x searching %d failure %s\n", bt.state, ADDR(bt.peer), bt.searching, bt.failure);
            for (int i = 0; i < bt.nfound; i++)
                printf("found %02x:%02x:%02x:%02x:%02x:%02x sound %d name %s\n", ADDR(bt.found[i].addr), bt.found[i].sound, bt.found[i].name);
        }
        if (bt.paired_changed) {
            bt.paired_changed = false;
            printf("paired %d", bt.npaired);
            for (int i = 0; i < bt.npaired; i++)
                printf(" %02x:%02x:%02x:%02x:%02x:%02x=%s", ADDR(bt.paired[i].addr), bt.paired[i].name);
            printf("\n");
        }
        struct pollfd p[2] = { { fd, POLLIN, 0 }, { 0, POLLIN, 0 } };
        poll(p, 2, 3);
        if (p[1].revents) {
            char l[100];
            uint8_t a[6];
            int k = 0;
            while (k < 99 && read(0, l + k, 1) == 1 && l[k] != '\n')
                k++;
            if (!k)
                return 0;
            l[k] = 0;
            address(l + 2, a);
            switch (l[0]) {
            case 's': bt_search(l[2] == '1'); break;
            case 'c': bt_connect(a); break;
            case 'd': bt_disconnect(); break;
            case 'f': bt_forget(a); break;
            case 't': tone = l[2] == '1'; break;
            case 'q': printf("sent %u late %u lost %u\n", bt.sent, bt.late, bt.lost); return 0;
            }
        }
    }
}
