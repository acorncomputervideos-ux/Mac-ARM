/*
 * apps/tincans/wire.h over this machine's sockets, with Ninefold's own TLS:
 *   test_wire SERVICE HOST:PORT MODEL ROOTS NOW   (test_wire.py runs it)
 * For Claude the name is still api.anthropic.com, at 127.0.0.1:PORT.
 */
#include "tests/host/sockets.h"

enum { FR_SAY = 400 };
static char all[100000];
static int nall;
static bool over;
static void wire_words(const char *s, int n) { memcpy(all + nall, s, (size_t)n); nall += n; }
static void wire_failed(const char *why);
static void wire_over(void);
#include "apps/tincans/wire.h"
static void wire_failed(const char *why) { hang_up(); over = true; printf("F|%.*s|%s", nall, all, why); }
static void wire_over(void)
{
    static char say[TK_SAY];
    char why[320];
    int n = tk_end(&in, say, sizeof say);
    wire_words(say, n);
    tk_explain(&in, why, sizeof why);
    printf("%d|%.*s|%s", in.state, nall, all, why);
    hang_up();
    over = true;
}

int main(int argc, char **argv)
{
    static uint8_t roots[4096];
    static char chat[60000];
    if (argc < 6)
        return 2;
    FILE *f = fopen(argv[4], "rb");
    tls_extra_roots = roots;
    tls_extra_roots_size = f ? (uint32_t)fread(roots, 1, sizeof roots, f) : 0;
    if (f)
        fclose(f);
    now = atoll(argv[5]);
    int service = atoi(argv[1]), n = (int)fread(chat, 1, sizeof chat, stdin);
    if (service == TK_CLAUDE)
        claude_port = (uint16_t)atoi(strchr(argv[2], ':') + 1);
    struct tk_ask a = { service, service == TK_CLAUDE ? "api.anthropic.com" : argv[2], argv[3], "sk-secret", "You are a test.", chat, n };
    wire_begin(&a);
    uint32_t t0 = TickCount();
    while (!over && (int32_t)(TickCount() - t0) < 20 * 60) {
        wire_step();
        usleep(300);
    }
    for (size_t i = 0; i + 9 <= sizeof request; i++)
        if (!memcmp(request + i, "sk-secret", 9))
            return printf(" the key is still in memory"), 1;
    return !over || opened != shut || net.step != N_IDLE;
}
