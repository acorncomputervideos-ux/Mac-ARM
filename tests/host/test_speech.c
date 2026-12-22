/* Tests of the speech engine (src/media/speech.c): what words become, the
 * sound's length and loudness, buffers' edges, and random text (original). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "media/speech.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static struct phone ph[4000];

static const char *say(const char *s)           /* the phonemes, without stress or pauses */
{
    static char out[4000];
    int n = speech_phonemes(s, ph, 4000);
    out[0] = 0;
    for (int i = 0; i < n; i++) {
        const char *p = speech_phone_name(ph[i].ph);
        if (strchr(",.?!", p[0]))
            continue;
        if (out[0])
            strcat(out, " ");
        strcat(out, p);
    }
    return out;
}

int main(void)
{
    /* plain words, checked against how they are said (cmudict's symbols) */
    static const char *const words[][2] = {
        { "cat", "K AE T" }, { "ship", "SH IH P" }, { "see", "S IY" }, { "make", "M EY K" }, { "the", "DH AX" },
        { "computer", "K AX M P Y UW T ER" }, { "nine", "N AY N" }, { "one", "W AH N" },
    };
    for (unsigned i = 0; i < sizeof words / sizeof words[0]; i++)
        CHECK(!strcmp(say(words[i][0]), words[i][1]), "%s: %s", words[i][0], say(words[i][0]));
    char one[4000];
    static const char *const same[][2] = { { "21", "twenty one" }, { "Cat", "cat" }, { "USB", "U S B" }, { "105", "one hundred and five" } };
    for (unsigned i = 0; i < sizeof same / sizeof same[0]; i++) {
        strcpy(one, say(same[i][0]));
        CHECK(!strcmp(one, say(same[i][1])), "%s: %s, not %s", same[i][0], one, say(same[i][1]));
    }
    /* every voice: some sound, not silent, not stuck at its loudest, as long as promised */
    int n = speech_phonemes("Hello, I am your computer.", ph, 4000);
    for (int v = 0; v < speech_nvoices; v++) {
        uint32_t len = speech_sound(ph, n, &speech_voices[v], 100, NULL, 0);
        uint8_t *b = malloc(len);
        uint32_t got = speech_sound(ph, n, &speech_voices[v], 100, b, len), clip = 0;
        double e = 0;
        CHECK(got == len, "%s: %u samples of %u", speech_voices[v].name, got, len);
        CHECK(len > SPEECH_RATE && len < 4 * SPEECH_RATE, "%s: %u samples long", speech_voices[v].name, len);
        for (uint32_t i = 0; i < got; i++) {
            e += (b[i] - 128.0) * (b[i] - 128.0);
            clip += b[i] == 0 || b[i] == 255;
        }
        CHECK(e / got > 40, "%s is too quiet: %.1f", speech_voices[v].name, e / got);
        CHECK(clip < got / 50, "%s clips: %u of %u", speech_voices[v].name, clip, got);
        CHECK(speech_sound(ph, n, &speech_voices[v], 200, NULL, 0) < len * 7 / 10, "twice the speed is shorter");
        /* a buffer too small */
        uint8_t *s = malloc(1000);
        CHECK(speech_sound(ph, n, &speech_voices[v], 100, s, 1000) == 1000, "stops at the buffer's end");
        free(s);
        free(b);
    }
    /* anything at all: no crash, no overrun (AddressSanitizer and UBSan watch) */
    srand(9);
    struct phone *few = malloc(37 * sizeof *few);
    for (int i = 0; i < 4000; i++) {
        int k = rand() % 60, words_only = rand() % 2;
        char *t = malloc((size_t)k + 1);
        for (int j = 0; j < k; j++)
            t[j] = (char)(words_only ? "abcdefghijklmnopqrstuvwxyz '.,?!0123456789"[rand() % 42] : 1 + rand() % 255);
        t[k] = 0;
        CHECK(speech_phonemes(t, few, 37) <= 37, "at most cap");
        if (i % 40 == 0) {
            int m = speech_phonemes(t, ph, 4000);
            uint32_t len = speech_sound(ph, m, &speech_voices[i / 40 % speech_nvoices], 50 + rand() % 200, NULL, 0);
            uint8_t *b = malloc(len + 1);
            speech_sound(ph, m, &speech_voices[i / 40 % speech_nvoices], 250, b, len);
            free(b);
        }
        free(t);
    }
    free(few);
    printf("speech: %s\n", fails ? "FAILED" : "all checks passed");
    return fails != 0;
}
