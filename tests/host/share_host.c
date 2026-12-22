/* File sharing (src/net/share.c) as a program of this computer (original
 * code): the real server and file system, with this computer's sockets in
 * place of Ninefold's, for tests/host/test_share.py and for trying it
 * with a browser.
 *
 *     share_host CARD.p1 PORT [seconds]     (password: fern-1234-lark)
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "vfs_shims.h"
#include "net.h"
#include "rng.h"
#include "share.h"
#include "timer.h"

uint64_t timer_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
}
bool rng_bytes(void *out, size_t n)
{
    FILE *f = fopen("/dev/urandom", "rb");
    bool ok = f && fread(out, 1, n, f) == n;
    if (f) fclose(f);
    return ok;
}
bool net_ready(void) { return true; }
void net_get_config(struct net_config *c) { memset(c, 0, sizeof *c); c->ip = 0x7f000001; c->mask = 0xff000000; }

static int quiet(int fd) { fcntl(fd, F_SETFL, O_NONBLOCK); return fd; }
int tcp_listen(uint16_t port)
{
    int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(0x7f000001) };
    if (bind(s, (void *)&a, sizeof a) || listen(s, 8)) { perror("listen"); exit(1); }
    return quiet(s);
}
int tcp_accept(int l) { int s = accept(l, NULL, NULL); return s < 0 ? E_AGAIN : quiet(s); }
int tcp_send(int h, const void *d, size_t n)
{
    ssize_t r = send(h, d, n, MSG_NOSIGNAL);
    return r >= 0 ? (int)r : errno == EAGAIN ? E_AGAIN : E_IO;
}
int tcp_recv(int h, void *b, size_t n)
{
    ssize_t r = recv(h, b, n, 0);
    return r >= 0 ? (int)r : errno == EAGAIN ? E_AGAIN : E_IO;
}
int tcp_shutdown(int h) { return shutdown(h, SHUT_WR); }
int tcp_close(int h) { return close(h); }
void tcp_abort(int h) { close(h); }
size_t tcp_unsent(int h) { (void)h; return 0; }
bool tcp_peer(int h, uint32_t *ip, uint16_t *port)
{
    struct sockaddr_in a;
    socklen_t n = sizeof a;
    if (getpeername(h, (void *)&a, &n)) return false;
    *ip = ntohl(a.sin_addr.s_addr);
    *port = ntohs(a.sin_port);
    return true;
}

/* The card's first partition starts at 1 MB. */
static int partition_scan_and_mount(void)
{
    uint32_t start = (uint32_t)img[454] | (uint32_t)img[455] << 8 | (uint32_t)img[456] << 16, n;
    memcpy(&n, img + 458, 4);
    return vfs_mount_fat(blockdev_partition(&mem_dev, "p1", start, n));
}

static volatile sig_atomic_t stop;
static void on_term(int s) { (void)s; stop = 1; }

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    if (!load_image(argv[1])) { perror(argv[1]); return 2; }
    mem_dev.nblocks = img_len / 512;
    if (partition_scan_and_mount() < 0) { printf("no volume\n"); return 2; }
    signal(SIGTERM, on_term);
    share_port = (uint16_t)atoi(argv[2]);
    share_configure(true, "fern-1234-lark");
    uint64_t end = timer_us() + (uint64_t)(argc > 3 ? atoi(argv[3]) : 60) * 1000000;
    while (!stop && timer_us() < end) {
        share_poll();
        usleep(500);
    }
    share_configure(false, "");
    share_poll();
    FILE *f = fopen(argv[1], "wb");                   /* for fsck and mtools */
    fwrite(img, 1, img_len, f);
    fclose(f);
    free(img);
    return 0;
}
