/* apps/shop/shelf.h: the shop's list, whole and damaged.   test_shelf CATALOGUE */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ksnprintf snprintf
#include "apps/shop/shelf.h"

static int checks, fails;
#define CHECK(c) (checks++, (c) ? 0 : (fails++, printf("FAIL %d: %s\n", __LINE__, #c)))
#define SUM "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"
static struct shelf s;
static bool one(const char *lines)      /* is an item with these lines fit? */
{
    static char t[8000];
    snprintf(t, sizeof t, "Ninefold Shelf 1\nissue 3\nitem Thing\nversion 1.0\nshelf Games\n%s\n", lines);
    return shelf_read(&s, t) && s.n == 1;
}

int main(int argc, char **argv)
{
    static char t[300000], bad[300000];
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f)
        return 2;
    size_t n = fread(t, 1, sizeof t - 1, f);
    fclose(f);
    int items = 0, systems = 0;
    for (const char *p = t; (p = strstr(p, "\nitem ")); p++)
        items++;
    CHECK(shelf_read(&s, t));
    CHECK(s.issue > 0 && s.n == items && items > 1 && s.sheet[0] && s.date[0]);     /* every one is fit */
    for (int i = 0; i < s.n; i++) {
        struct shelf_item *k = &s.item[i];
        systems += k->system;
        CHECK(k->line[0] && k->about[0] && k->notes[0] && k->icon >= 0 && k->by[0] && k->needs[0]);
        CHECK(k->system || (k->file[0] && k->size && k->opens[0]));
        for (int j = 0; j < i; j++)
            CHECK(strcmp(s.item[j].name, k->name));
    }
    CHECK(systems == 1);

    CHECK(one("file a-1.nfapp 10 " SUM));
    CHECK(s.item[0].size == 10 && s.item[0].sum[1] == 0x11 && s.item[0].sum[31] == 0xff && s.item[0].icon == -1);
    CHECK(!one(""));                                                /* nothing to fetch */
    CHECK(!one("file ../a.nfapp 10 " SUM));
    CHECK(!one("file a/b.nfapp 10 " SUM));
    CHECK(!one("file .nfapp 10 " SUM));
    CHECK(!one("file a%2f.nfapp 10 " SUM));
    CHECK(!one("file a.nfapp 0 " SUM));
    CHECK(!one("file a.nfapp 99999999999999999999 " SUM));
    CHECK(!one("file a.nfapp 167772161 " SUM));
    CHECK(!one("file a.nfapp 10 " SUM "0"));
    CHECK(!one("file a.nfapp 10 0011"));
    CHECK(!one("file a.nfapp 10"));
    CHECK(!one("file a.nfapp"));
    CHECK(!one("file a.zip 10 " SUM));
    CHECK(!one("file a.nfapp 10 " SUM "\nopens ninefold/System.rsrc"));
    CHECK(!one("file a.nfapp 10 " SUM "\nopens Applications/../kernel8.img"));
    CHECK(!one("file a.nfapp 10 " SUM "\npicture ../x.jpg"));
    CHECK(one("file a.nfapp 10 " SUM "\nfuture something new\n\n"));       /* what is not known is passed over */
    CHECK(one("shelf System"));
    CHECK(s.item[0].system);
    CHECK(one("shelf System\nfile ninefold-1.3-update.zip 10 " SUM));
    CHECK(!one("shelf System\nfile ninefold.nfapp 10 " SUM));
    memset(bad, 'x', 900), strcpy(bad + 900, "\nfile a.nfapp 10 " SUM);
    CHECK(!one(bad));
    CHECK(!shelf_read(&s, "Ninefold Shelf 2\n") && !shelf_read(&s, "<html>") && !shelf_read(&s, ""));
    CHECK(shelf_read(&s, "Ninefold Shelf 1") && !s.n);

    CHECK(shelf_compare("1.0", "1.0") == 0 && shelf_compare("1.2", "1.10") < 0 && shelf_compare("2.1", "2.0.9") > 0 && shelf_compare("1", "1.1") < 0);

    srand(5);                                                       /* damaged lists: no more than what is there */
    for (int k = 0; k < 4000; k++) {
        memcpy(bad, t, n + 1);
        for (int j = rand() % 12; j >= 0; j--)
            bad[(size_t)rand() % n] = (char)(rand() % 3 ? rand() : "\n /.\0"[rand() % 5]);
        if (k % 4 == 0)
            bad[(size_t)rand() % n] = 0;
        if (shelf_read(&s, bad)) {
            CHECK(s.n >= 0 && s.n <= 64);
            for (int i = 0; i < s.n; i++)
                if (!shelf_name(s.item[i].file) && !s.item[i].system)
                    CHECK(false);
        }
    }
    static char many[64 * 1024];
    strcpy(many, "Ninefold Shelf 1\n");
    for (int i = 0; i < 90; i++)
        sprintf(many + strlen(many), "item N%d\nversion 1\nshelf Games\nfile a%d.nfapp 1 %s\n", i, i, SUM);
    CHECK(shelf_read(&s, many) && s.n == 64);
    printf("test_shelf: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
