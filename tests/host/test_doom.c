/*
 * The parts of the Doom port that are ours, on the build machine: the
 * music (apps/doom/synth.h) and the little C library (apps/doom/libc).
 *   test_doom               the checks
 *   test_doom fuzz SEED     damaged music
 *   test_doom play WAD LUMP OUT.wav SECONDS
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "apps/doom/synth.h"
int doom_vsnprintf(char *out, size_t cap, const char *f, va_list a);
int doom_vsscanf(const char *s, const char *f, va_list a);

static int bad, done;
#define OK(x) do { done++; if (!(x)) { bad++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static struct synth s;
static int32_t buf[SY_RATE * 2];
static uint8_t gm[175 * 36];
static double tone(int n, double hz)    /* how much of it there is */
{
    double a = 0, b = 0;
    for (int i = 0; i < n; i++)
        a += buf[i * 2] * cos(2 * M_PI * hz * i / SY_RATE), b += buf[i * 2] * sin(2 * M_PI * hz * i / SY_RATE);
    return 2 * sqrt(a * a + b * b) / n;
}
static void plain(void)                 /* every instrument a sine: the modulator silent */
{
    for (int i = 0; i < 175; i++) {
        uint8_t *d = gm + i * 36 + 4;
        gm[i * 36 + 2] = 128;
        d[0] = 0x21, d[1] = 0, d[2] = 0x0f, d[5] = 63;      /* (it never starts) */
        d[7] = 0x21, d[8] = 0xf0, d[9] = 0x0f;
    }
}
static int fmt(char *o, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = doom_vsnprintf(o, n, f, a); va_end(a); return r; }
static int scan(const char *t, const char *f, ...) { va_list a; va_start(a, f); int r = doom_vsscanf(t, f, a); va_end(a); return r; }

int main(int argc, char **argv)
{
    if (argc == 6 && !strcmp(argv[1], "play")) {
        FILE *f = fopen(argv[2], "rb");
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        rewind(f);
        uint8_t *w = malloc((size_t)n);
        if (fread(w, 1, (size_t)n, f) != (size_t)n)
            return 1;
        int32_t h[2];
        memcpy(h, w + 4, 8);
        const uint8_t *song = NULL;
        uint32_t len = 0;
        for (int i = 0; i < h[0]; i++) {
            const uint8_t *e = w + h[1] + i * 16;
            int32_t at[2];
            memcpy(at, e, 8);
            if (!strncmp((const char *)e + 8, "GENMIDI", 8))
                s.genmidi = w + at[0] + 8;
            if (!strncmp((const char *)e + 8, argv[3], 8))
                song = w + at[0], len = (uint32_t)at[1];
        }
        int secs = atoi(argv[5]), top = 0;
        double sum = 0;
        if (!song || !sy_play(&s, song, len, true))
            return 1;
        FILE *o = fopen(argv[4], "wb");
        uint32_t bytes = (uint32_t)secs * SY_RATE * 4, r[11] = { 0x46464952, bytes + 36, 0x45564157, 0x20746d66, 16, 0x20001, SY_RATE, SY_RATE * 4, 0x100004, 0x61746164, bytes };
        fwrite(r, 1, 44, o);
        for (int k = 0; k < secs; k++) {
            memset(buf, 0, sizeof buf);
            sy_render(&s, buf, SY_RATE);
            for (int i = 0; i < SY_RATE * 2; i++) {
                top = abs(buf[i]) > top ? abs(buf[i]) : top;
                sum += (double)buf[i] * buf[i];
                int16_t v = (int16_t)(buf[i] > 32767 ? 32767 : buf[i] < -32768 ? -32768 : buf[i]);
                fwrite(&v, 2, 1, o);
            }
        }
        fclose(o);
        printf("%s: loudest %d, usual %.0f\n", argv[3], top, sqrt(sum / secs / SY_RATE / 2));
        return 0;
    }
    plain();
    s.genmidi = gm;
    if (argc == 3) {
        srand((unsigned)atoi(argv[2]));
        for (int r = 0; r < 4000; r++) {
            uint32_t n = 14 + (uint32_t)rand() % 300;
            uint8_t *d = malloc(n);     /* exactly as long, for the sanitizer */
            for (uint32_t i = 0; i < n; i++)
                d[i] = rand() % 3 ? (uint8_t)rand() : (uint8_t)(0x80 | rand() % 0x70);
            if (r & 1)
                memcpy(d, "MUS\x1a", 4), d[6] = 16, d[7] = 0, d[5] = 0;
            else
                memcpy(d, "MThd\0\0\0\x6\0\1\0\1\0\x60", 14);
            if (!(r & 1) && n > 24)
                memcpy(d + 14, "MTrk\0\0", 6);
            memset(buf, 0, 4096 * 8);
            if (sy_play(&s, d, n, r & 2))
                sy_render(&s, buf, 4096);
            s.playing = false;
            free(d);
        }
        printf("doom music fuzz %s: ok\n", argv[2]);
        return 0;
    }
    /* A4 is 440 Hz, at a sensible level, and stops after its release */
    static const uint8_t midi[] = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 100, 'M', 'T', 'r', 'k', 0, 0, 0, 28,
        0, 0xff, 0x51, 3, 0x0f, 0x42, 0x40, 0, 0xb0, 7, 127, 0, 0x90, 69, 127, 50, 0xe0, 0x7f, 0x7f, 50, 0x80, 69, 0, 0, 0xff, 0x2f, 0, 0 };
    OK(sy_play(&s, midi, sizeof midi, false));
    memset(buf, 0, sizeof buf);
    sy_render(&s, buf, SY_RATE / 2);    /* half a second: 50 ticks of 100 to a beat of one second */
    double a = tone(SY_RATE / 2, 440);
    OK(a > 3800 && a < 4200);
    OK(tone(SY_RATE / 2, 880) < a / 50 && tone(SY_RATE / 2, 452) < a / 10);
    memset(buf, 0, sizeof buf);
    sy_render(&s, buf, SY_RATE / 2);    /* bent up by (nearly) two semitones */
    OK(tone(SY_RATE / 2, 493.8) > 3000);
    OK(!s.playing || s.left < 3);
    sy_render(&s, buf, SY_RATE / 2);
    memset(buf, 0, sizeof buf);
    sy_render(&s, buf, 1000);
    int loud = 0;
    for (int i = 0; i < 2000; i++)
        loud |= buf[i];
    OK(!loud && !s.playing);
    /* half as fast a velocity is 12 dB less; the pan */
    sy_quiet(&s);
    sy_control(&s, 0, 7, 127);
    sy_control(&s, 0, 10, 0);
    sy_on(&s, 0, 69, 64);
    memset(buf, 0, sizeof buf);
    sy_render(&s, buf, SY_RATE / 2);
    double b = tone(SY_RATE / 2, 440);
    OK(b > a / 4.4 && b < a / 3.6);
    for (int i = 0; i < SY_RATE; i += 2) {
        int t = buf[i];
        buf[i] = buf[i + 1], buf[i + 1] = t;
    }
    OK(tone(SY_RATE / 2, 440) < b / 3);
    /* MUS: note 69 on channel 0, a wait of 140 (a second), off, the end */
    static const uint8_t mus[] = { 'M', 'U', 'S', 26, 9, 0, 16, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0x40, 3, 127, 0x90, 0x80 | 69, 127, 0x81, 0x0c, 0x60 };
    OK(sy_play(&s, mus, sizeof mus, false));
    memset(buf, 0, sizeof buf);
    sy_render(&s, buf, SY_RATE / 2);
    OK(tone(SY_RATE / 2, 440) > 3800);
    sy_render(&s, buf, SY_RATE / 2 - 100);
    OK(s.playing);
    sy_render(&s, buf, 300);
    OK(!s.playing);
    OK(!sy_play(&s, "nothing of the kind", 19, false));

    char t[64], w[64];
    int x = 0, y = 0;
#define FMT(want, ...) (fmt(t, sizeof t, __VA_ARGS__), snprintf(w, sizeof w, "%s", want), !strcmp(t, w) ? 1 : (printf("got [%s] not [%s]\n", t, w), 0))
    OK(FMT("STCFN033", "STCFN%.3d", 33));
    OK(FMT("WIA00102|MAP07| -5|7  |ff|0X1F|a%", "WIA%d%.2d%.2d|MAP%02d|%3i|%-3u|%x|0X%X|%c%%", 0, 1, 2, 7, -5, 7u, 255, 31, 'a'));
    OK(FMT("abc  |  abc|ab|(null)", "%-5s|%5s|%.2s|%s", "abc", "abc", "abc", (char *)0));
    OK(FMT("4294967296 -2147483648 0", "%ld %d %d", 4294967296L, -2147483647 - 1, 0));
    OK(FMT("-007 ab", "%04d %.*s", -7, 2, "abc"));
    OK(fmt(t, 4, "%s", "long") == 4 && !strcmp(t, "lon"));
    OK(scan(" 0x1f", " 0x%x", &x) == 1 && x == 31);
    OK(scan("12", " 0x%x", &x) == 0 && scan("017", " 0%o", &x) == 1 && x == 15);
    OK(scan(" -42", " %d", &x) == 1 && x == -42 && scan("0x20", "%i", &x) == 1 && x == 32);
    OK(scan("key_up   0xad and\nmore", "%79s %99[^\n]\n", t, w) == 2 && !strcmp(t, "key_up") && !strcmp(w, "0xad and"));
    OK(scan("3,4", "%d,%d", &x, &y) == 2 && x == 3 && y == 4);
    printf("doom: %d of %d checks ok\n", done - bad, done);
    return bad != 0;
}
