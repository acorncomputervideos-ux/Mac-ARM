/* Subtitles: good ones, and rubbish for as many seconds as asked. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../subs.h"
int main(int argc, char **argv)
{
    static const char good[] = "\xef\xbb\xbf""1\r\n00:00:01,500 --> 00:00:03,000\r\n<i>Hello</i>\r\nthere\r\n\r\n2\n0:00:04.000 --> 0:00:05.250 X1:3\n{\\an8}Caf\xc3\xa9 \xe2\x80\x94 no\n\n3\n01:00:00,000 --> 01:00:01,000\nlate";
    subs_read(good, sizeof good - 1);
    assert(ncues == 3);
    assert(!subs_at(1499) && !strcmp(subs_at(1500), "Hello\nthere") && !subs_at(3000));
    assert(!strcmp(subs_at(5000), "Caf\x8e \xd1 no") && !strcmp(subs_at(3600500), "late") && !strcmp(subs_at(2000), "Hello\nthere"));
    srand(9);
    long rounds = 0;
    for (time_t t = time(0) + (argc > 1 ? atoi(argv[1]) : 1); time(0) < t; rounds++) {
        int n = 1 + rand() % 4000;
        char *d = malloc((size_t)n);
        for (int i = 0; i < n; i++)
            d[i] = rand() % 30 ? good[(i + rounds) % (int)(sizeof good - 1)] : (char)rand();
        subs_read(d, n);
        for (int i = 0; i < 20; i++) {
            const char *s = subs_at(rand() % 5000000);
            assert(!s || strlen(s) < WORDS);
        }
        free(d);
    }
    printf("subtitles: %ld lots of rubbish\n", rounds);
    return 0;
}
