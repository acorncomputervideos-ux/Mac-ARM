/* config.txt's lines for the display's signal (src/ui/hdmitext.h). */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/ui/hdmitext.h"
int ksnprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { printf("FAILED: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    static char a[70000], b[70000], c[70000];
    FILE *f = fopen("boot/config.txt", "rb");
    uint32_t n = (uint32_t)fread(a, 1, 60000, f), m, k;
    fclose(f);
    CHECK(hdmi_rate_of(a, n) == 0);             /* the lines in a comment don't count */
    memcpy(c, a, n);
    k = n;
    for (int turn = 0; turn < 40; turn++) {     /* from any to any, and nothing piles up */
        int r = turn * 7 % HDMI_RATES;
        m = hdmi_rate_put(c, k, r, b);
        CHECK(m <= k + 160 && hdmi_rate_of(b, m) == r && !memcmp(a, b, n) && m <= n + 160);
        CHECK(r || m == n);
        memcpy(c, b, k = m);
    }
    m = hdmi_rate_put(a, n, 1, b);
    b[m] = 0;
    CHECK(strstr(b, "\n[all]\nhdmi_group:0=1\nhdmi_mode:0=16\nhdmi_group:1=1\nhdmi_mode:1=16\n"));
    /* what somebody wrote by hand */
    const char *own = "hdmi_group:0=2\r\nhdmi_mode:0=82\r\nkernel=x\r\n[pi4]\r\nhdmi_enable_4kp60=1\nhdmi_drive=2\nhdmi_mode_x=4\n#hdmi_mode=3\nlast";
    CHECK(hdmi_rate_of(own, (uint32_t)strlen(own)) == -1);
    m = hdmi_rate_put(own, (uint32_t)strlen(own), 2, b);
    b[m] = 0;
    CHECK(!strcmp(b, "kernel=x\r\n[pi4]\r\nhdmi_drive=2\nhdmi_mode_x=4\n#hdmi_mode=3\nlast\n" HDMI_MARK "\n[all]\nhdmi_group:0=1\nhdmi_mode:0=4\nhdmi_group:1=1\nhdmi_mode:1=4\n"));
    CHECK(hdmi_rate_of("hdmi_group=1\nhdmi_mode=16", 25) == 1 && hdmi_rate_of("", 0) == 0);
    CHECK(hdmi_rate_of("hdmi_group=1\nhdmi_mode=95\n", 26) == -1);
    srand(3);
    for (int t = 0; t < 200000; t++) {          /* rubbish: in bounds, and it comes to rest */
        static const char *const bits[] = { "hdmi_group", "hdmi_mode", "=", ":0", ":", "16", "1", "\n", "\r", "[all]", HDMI_MARK, " ", "#", "x", "99999999999" };
        char s[400], *q;
        uint32_t len = 0;
        for (int i = rand() % 14; i; i--) {
            const char *w = bits[rand() % 15];
            memcpy(s + len, w, strlen(w));
            len += (uint32_t)strlen(w);
        }
        int r = rand() % HDMI_RATES;
        q = malloc(len + 160);
        char *in = malloc(len ? len : 1);
        memcpy(in, s, len);
        m = hdmi_rate_put(in, len, r, q);
        CHECK(m <= len + 160 && hdmi_rate_of(q, m) == r);
        free(in);
        char *q2 = malloc(m + 160);
        CHECK(hdmi_rate_put(q, m, r, q2) == m && !memcmp(q, q2, m));
        free(q);
        free(q2);
    }
    printf("hdmitext: %d checks passed\n", checks);
    return 0;
}
