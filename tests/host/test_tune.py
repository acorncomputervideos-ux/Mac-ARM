#!/usr/bin/env python3
"""The welcome's music comes out of src/ui/welcome.c as it went in: its own
filling routines, built here, against the tune decoded in one go. And nowhere
does MIN, MAX or ABS hold a call that changes something, since they work their
arguments out twice (2.2.1: that had turned the welcome's music to hiss).

    test_tune.py BUILD_FOLDER"""
import re
import subprocess
import sys

out = sys.argv[1]
src = open("src/ui/welcome.c").read()
cut = lambda a, b: src[src.index(a):src.index(b, src.index(a)) + len(b)]
c = """#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "media/mp3.h"
typedef uint32_t Ptr, SndChannelPtr;
static uint8_t mem[400000], file[4000000];
static uint8_t *Gn(Ptr p, int n) { (void)n; return mem + p; }
static void wr32(Ptr p, uint32_t v) { (void)p; (void)v; }
static const uint8_t *welcome_tune_start = file, *welcome_tune_end;
""" + cut("enum { PLAY", "} tune;") + "\n" + cut("static void tune_again(void)", "\n}\n") + cut("static void tune_fill(int i)", "\n}\n") + """
int main(int argc, char **argv)
{
    (void)argc;
    FILE *f = fopen(argv[1], "rb");
    welcome_tune_end = file + fread(file, 1, sizeof file, f);
    struct mp3_header h;
    struct mp3_decoder *d = calloc(1, sizeof *d);
    static int16_t whole[20000000], pcm[MP3_MAX_SAMPLES * 2];
    size_t n = 0;
    mp3_init(d);
    for (const uint8_t *p = file; n + sizeof pcm < sizeof whole / 2;) {
        int o = mp3_find(p, (int)(welcome_tune_end - p), &h);
        if (o < 0)
            break;
        p += o;
        int k = mp3_decode(d, p, h.bytes, pcm, &h);
        p += h.bytes;
        if (k > 0)
            memcpy(whole + 2 * n, pcm, (size_t)k * 4), n += (size_t)k;
    }
    tune.d = calloc(1, sizeof *tune.d), tune.buf[1] = 200000;
    tune_again();
    int skip = tune.skip;
    size_t len = tune.left, wrong = 0, at = 0;
    for (int i = 0; i < 2 * (int)(len / PLAY) + 4; i++) {           /* twice through */
        tune_fill(i & 1);
        const int16_t *o = (const int16_t *)(const void *)(mem + tune.buf[i & 1] + 16);
        for (int k = 0; k < PLAY; k++, at++)
            if (at % len > 4000)                                    /* (what was before the seam is heard for a moment) */
                for (int j = 0; j < 2; j++)
                    wrong += (int16_t)__builtin_bswap16((uint16_t)o[2 * k + j]) != whole[2 * ((size_t)skip + at % len) + (size_t)j];
    }
    printf("test_tune: %zu samples, %zu wrong\\n", at, wrong);
    return wrong != 0 || len < 2000000;
}
"""
open(out + "/tune.c", "w").write(c)
subprocess.run(["cc", "-std=gnu11", "-O2", "-w", "-Isrc", "-Isrc/include", out + "/tune.c", "src/media/mp3.c", "-o", out + "/test_tune"], check=True)
bad = subprocess.run([out + "/test_tune", "art/welcome/welcome.mp3"]).returncode

CHANGES = re.compile(r"\b(\w*(decode|recv|fread|_read|_pop|_next|_take|_write|_send)|read|write|roll|rand)\(|\+\+|--(?![>\"])")
for f in subprocess.run(["git", "ls-files", "src/*.c", "src/*.h", "src/*.inc", "apps/*.c", "apps/*.h"], capture_output=True, text=True, check=True).stdout.split():
    t = open(f, errors="replace").read()
    for m in re.finditer(r"\b(MIN|MAX|ABS)\((?!a\b|x\b)", t):
        i, d = m.end(), 1
        while d and i < len(t):
            d += {"(": 1, ")": -1}.get(t[i], 0)
            i += 1
        a = re.sub(r"'.'|\"[^\"]*\"", "0", t[m.end():i - 1])
        if CHANGES.search(a) and "\n" not in a:
            print("%s:%d: %s works this out twice: %s" % (f, t[:m.start()].count("\n") + 1, m.group(1), a))
            bad = 1
print("test_tune: %s" % ("FAILED" if bad else "ok"))
sys.exit(bad)
