/*
 * apps/letterbox/mime.h by itself: messages read and written.
 *   test_mail read < message      what is shown, then the attachments
 *   test_mail write FILE... < NAME\0FROM\0TO\0CC\0SUBJECT\0REPLY\0REFS\0BODY\0
 *   test_mail                     dates, people, and nonsense
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ksnprintf snprintf
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#include "apps/letterbox/mime.h"

static int bad;
#define OK(c) ((c) ? 0 : (bad++, printf("  FAILED line %d: %s\n", __LINE__, #c)))
static struct ml_view v;
static char text[60000];

static int slurp(char *b, int cap) { return (int)fread(b, 1, (size_t)cap, stdin); }

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "read")) {
        char *raw = malloc(8000000);
        int n = slurp(raw, 8000000);
        char *m = malloc((size_t)n + 1), t[2000], w[500];       /* its own size, so that a step outside shows */
        memcpy(m, raw, (size_t)n);
        int h = ml_head_end(m, n);
        ml_header(m, h, "Subject", t, sizeof t);
        ml_words(t, w, sizeof w);
        printf("%s\n", w);
        ml_header(m, h, "From", t, sizeof t);
        int at = 0;
        char a[200] = "";
        w[0] = 0;
        ml_person(t, &at, w, sizeof w, a, sizeof a);
        ml_header(m, h, "Date", t, sizeof t);
        printf("%s|%s|%lld\n", w, a, (long long)ml_date(t));
        ml_read(&v, text, sizeof text, m, n);
        printf("%d %d %d\n", v.n, v.files, v.links);
        fwrite(text, 1, (size_t)v.n, stdout);
        for (int i = 0; i < v.files; i++) {
            struct ml_file *f = &v.file[i];
            int k = ml_unpack(m + f->at, f->n, f->enc);
            printf("\n%s|%s|%d|%d\n", f->name, f->type, k, f->size);
            fwrite(m + f->at, 1, (size_t)k, stdout);
        }
        for (int i = 0; i < v.links; i++)
            printf("\n%s", v.linktext + v.link[i]);
        free(raw), free(m);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "write")) {
        static char in[200000], out[3000000], data[20][100000];
        int n = slurp(in, sizeof in - 1), k = 0;
        const char *p[8];
        for (int i = 0; i < 8; i++)
            p[i] = in + k, k += (int)strlen(in + k) + 1;
        if (k > n + 1)
            return 3;
        struct ml_send f[20];
        for (int i = 2; i < argc; i++) {
            FILE *q = fopen(argv[i], "rb");
            f[i - 2] = (struct ml_send){ strrchr(argv[i], '/') + 1, data[i - 2], (int)fread(data[i - 2], 1, sizeof data[0], q) };
            fclose(q);
        }
        struct ml_letter l = { p[0], p[1], p[2], p[3], p[4], p[7], p[5], p[6], "Tue, 3 Feb 2026 14:05:09 +0000", "<1.2@example.org>", f, argc - 2 };
        n = ml_write(out, sizeof out, &l);
        if (n < 0)
            return 4;
        char *small = malloc(300);
        OK(ml_write(small, 300, &l) == -1);
        free(small);
        fwrite(out, 1, (size_t)n, stdout);
        return bad;
    }
    /* dates */
    OK(ml_date("Thu, 01 Jan 1970 00:00:00 +0000") == 0);
    OK(ml_date("Tue, 3 Feb 2026 14:05:09 +0100") == 1770123909);
    OK(ml_date("3 Feb 2026 14:05 -0800 (PST)") == 1770156300);
    OK(ml_date("Tue, 3 Feb 26 14:05:09 EST") == 1770145509);
    OK(ml_date("yesterday") == 0);
    OK(ml_date("") == 0);
    OK(ml_date("99 Feb 2026 14:05:09") == 0);
    char s[100];
    for (int64_t t = 86400; t < 4102444800; t += 9876543) {
        ml_put_date(s, sizeof s, t, true);
        OK(ml_date(s) == t);
        int64_t d = t;
        int c[6];
        ml_civil(d, c);
        OK(ml_day_number(c[0], c[1], c[2]) == t / 86400);
    }
    /* people */
    OK(ml_people_ok("Ann <ann@example.org>, \"Bee, B.\" <b@example.org>; c@example.org (Cee)", s, sizeof s) == 3);
    OK(ml_people_ok("ann", s, sizeof s) == -1 && !strcmp(s, "ann"));
    OK(ml_people_ok("a@example.org\r\nRCPT TO:<x@example.org>", s, sizeof s) == -1);
    OK(ml_people_ok("a@b@example.org", s, sizeof s) == -1);
    OK(ml_people_ok("  ,, ", s, sizeof s) == 0);
    OK(!ml_address_ok("a@b") && !ml_address_ok("@b.c") && !ml_address_ok("a@.") && !ml_address_ok("a>@b.c") && ml_address_ok("a+b@c.de"));
    int at = 0;
    char nm[100], ad[210];
    OK(ml_person("\"Bee, B.\" <b@example.org>, c@example.org (Cee)", &at, nm, sizeof nm, ad, sizeof ad) && !strcmp(nm, "Bee, B.") && !strcmp(ad, "b@example.org"));
    OK(ml_person("\"Bee, B.\" <b@example.org>, c@example.org (Cee)", &at, nm, sizeof nm, ad, sizeof ad) && !strcmp(nm, "Cee") && !strcmp(ad, "c@example.org"));
    /* nonsense */
    static const char *const bits[] = {
        "Content-Type: multipart/mixed; boundary=\"x\"\r\n\r\n", "--x\r\n", "--x--\r\n", "Content-Type: text/html; charset=utf-8\r\n\r\n", "\r\n\r\n", "<a href=\"http://e.org/", "\">", "</a>",
        "<style>", "&#x1f600;", "&eacute;", "\xf0\x9f\x98", "=?utf-8?Q?", "?=", "=C3", "=\r\n", "Content-Transfer-Encoding: base64\r\n", "AAAA", "=", "Content-Type: multipart/alternative; boundary=y\r\n\r\n",
        "--y\r\n", "Content-Disposition: attachment; filename*0*=utf-8''%C3%A9; filename*1=\"b", "\"\r\n", " ", "\n", "<!--", "-->", "<li>", "https://e.org/x ", "\x85", "charset=windows-1252", "; format=flowed\r\n",
        "Content-Type: text/plain", "Content-Transfer-Encoding: quoted-printable\r\n", "Subject: ", "(", "<", "\"", "\\",
    };
    srand(4);
    for (int r = 0; r < 60000; r++) {
        char *b = malloc(1500);
        int n = 0;
        for (int k = rand() % 40; k; k--) {
            const char *x = bits[(unsigned)rand() % (sizeof bits / sizeof *bits)];
            int len = (int)strlen(x);
            if (n + len < 1400)
                memcpy(b + n, x, (size_t)len), n += len;
        }
        if (rand() % 4 == 0 && n)
            b[rand() % n] = (char)rand();
        b = realloc(b, (size_t)n + 1);
        b[n] = 0;
        char o[300], a[60], c[60];
        ml_header(b, n, "Subject", o, sizeof o);
        ml_words(b, o, 1 + rand() % 299);
        ml_date(b);
        at = 0;
        for (int k = 0; ml_person(b, &at, a, sizeof a, c, sizeof c); k++)
            OK(k < 2000);
        ml_people_ok(b, a, sizeof a);
        b = realloc(b, (size_t)n + !n);  /* no end mark now */
        ml_read(&v, text, r % 3 ? (int)sizeof text : 1 + rand() % 60, b, n);
        for (int i = 0; i < v.files; i++) {
            OK(v.file[i].at >= 0 && v.file[i].n >= 0 && v.file[i].at + v.file[i].n <= n);
            ml_unpack(b + v.file[i].at, v.file[i].n, v.file[i].enc);
        }
        free(b);
    }
    printf("mail: %s\n", bad ? "FAILED" : "dates, people and 60000 bits of nonsense");
    return bad != 0;
}
