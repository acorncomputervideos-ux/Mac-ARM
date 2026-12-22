/*
 * apps/letterbox/post.h over this machine's sockets, with Ninefold's own
 * TLS (test_post.py runs it, with servers to talk to):
 *   test_post imap HOST:PORT USER PASS ROOTS NOW STEP...
 *   test_post smtp HOST:PORT USER PASS ROOTS NOW FROM PEOPLE < letter
 * Steps: open NAME, read UID, star UID, bin UID (to the Trash), kill UID,
 * keep NAME TEXT, older, wait (for the next minute's news), show.
 */
#include "tests/host/sockets.h"
#include "apps/letterbox/post.h"

static bool over;
static void im_news(int n) { printf("news %d\n", n); }
static void im_letter(uint32_t uid, const char *msg, int n, bool cut) { printf("letter %u %d%s\n%.*s\n", uid, n, cut ? " cut" : "", MIN(n, 300), msg); }
static void im_failed(const char *why) { printf("failed %s\n", why); }
static void sm_over(const char *why) { printf("over %s\n", why ? why : "sent"); over = true; }

static void run(void)
{
    uint32_t t0 = TickCount();
    do {
        im_step();
        usleep(200);
    } while ((im_busy() || im.now.kind) && (int32_t)(TickCount() - t0) < 1200);
    im_step();
}
static bool holds(const void *m, size_t n, const char *s)
{
    const char *p = m;
    for (size_t i = 0; i + strlen(s) <= n; i++)
        if (!memcmp(p + i, s, strlen(s)))
            return true;
    return false;
}

int main(int argc, char **argv)
{
    static uint8_t roots[4096];
    (void)ml_write, (void)ml_read, (void)ml_put_date, (void)ml_people_ok;
    if (argc < 7)
        return 2;
    FILE *f = fopen(argv[5], "rb");
    tls_extra_roots = roots;
    tls_extra_roots_size = f ? (uint32_t)fread(roots, 1, sizeof roots, f) : 0;
    if (f)
        fclose(f);
    now = atoll(argv[6]);
    if (!strcmp(argv[1], "smtp")) {
        int n = (int)fread(po_out, 1, sizeof po_out, stdin);
        if (strstr(argv[2], ":465:")) {         /* the port for a line secure from the start, wherever it is here */
            claude_port = (uint16_t)atoi(strstr(argv[2], ":465:") + 5);
            sm_begin("mail.test:465", argv[3], argv[4], argv[7], argv[8], n);
        } else
            sm_begin(argv[2], argv[3], argv[4], argv[7], argv[8], n);
        uint32_t t0 = TickCount();
        while (!over && (int32_t)(TickCount() - t0) < 1500) {
            sm_step();
            usleep(200);
        }
        if (holds(&sm, sizeof sm, argv[4]))
            printf("the password is still there\n");
        return !over || opened != shut;
    }
    im_begin(argv[2], argv[3], argv[4]);
    run();
    if (holds(&im, sizeof im, argv[4]))
        printf("the password is still there\n");
    for (int i = 7; i < argc && im.step == IM_READY; i++) {
        const char *s = argv[i];
        if (!strcmp(s, "open") || !strcmp(s, "keep")) {
            const char *name = argv[++i];
            int k = 0;
            while (k < im_folders && strcmp(im_folder[k].wire, name))
                k++;
            if (*s == 'o')
                im_open(k);
            else {
                i++;
                im_keep(k, argv[i], (int)strlen(argv[i]));
            }
        } else if (!strcmp(s, "read"))
            im_fetch((uint32_t)atoi(argv[++i]));
        else if (!strcmp(s, "star"))
            im_mark((uint32_t)atoi(argv[++i]), "+FLAGS.SILENT (\\Flagged)");
        else if (!strcmp(s, "bin"))
            im_put((uint32_t)atoi(argv[++i]), im_kind(FO_TRASH));
        else if (!strcmp(s, "kill"))
            im_put((uint32_t)atoi(argv[++i]), -1);
        else if (!strcmp(s, "older"))
            printf("older %d\n", im_older());
        else if (!strcmp(s, "wait"))
            im.l.since -= 61 * 60;
        else if (!strcmp(s, "folders"))
            for (int k = 0; k < im_folders; k++)
                printf("folder %d %s|%s\n", im_folder[k].kind, im_folder[k].wire, im_folder[k].name);
        else if (!strcmp(s, "show"))
            for (int k = 0; k < im_heads; k++)
                printf("head %u %d %d%d%d %d %lld|%s|%s|%s|%s\n", im_head[k].uid, im_head[k].seq, im_head[k].seen, im_head[k].starred, im_head[k].answered,
                       im_head[k].size, (long long)im_head[k].date, im_head[k].from, im_head[k].addr, im_head[k].to, im_head[k].subject);
        run();
    }
    if (im.step != IM_OFF)
        im_off();
    return opened != shut;
}
