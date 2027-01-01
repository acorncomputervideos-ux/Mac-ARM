/* Ninefold Radio's desk and running order (apps/radio/deck.h, show.h), for some hours of it at once:
 * never a long silence, nothing too loud, everything gets its turn, and each kind of news is read.
 *   test_radio AUDIO-FOLDER [SEED HOURS [OUT.raw]] */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ksnprintf snprintf
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "media/mp3.h"
#include "apps/radio/script.gen.h"
enum { kCatAway, kCatAbout, kCatAsleep, kCatOffended };
typedef struct { int32_t up; int16_t weather, tenths; char town[40]; int16_t bin, cat, fish, opened, quitBadly; char badly[32]; bool online; uint32_t backup; int32_t freeMB, totalMB; char user[32]; } NFTodayInfo;
static bool app_dirty;
static uint64_t frames;
static uint32_t seed;
static int cv_rand(int n) { seed = seed * 1103515245u + 12345; return (int)((seed >> 8) % (uint32_t)n); }
static int cv_sin(int a)                         /* near enough, for a whistle */
{
    a &= 255;
    int q = a & 127, v = q * (128 - q);
    return a > 127 ? -v : v;
}
static uint32_t TickCount(void) { return (uint32_t)(frames * 60 / 44100); }
static uint32_t NFClockNow(void) { return 3000000000u + seed % 3600 * 0 + (uint32_t)(frames / 44100); }
static const char *opened[] = { "Ninefold Radio", "Chess", "Foolscap", "VECTOR", "Something Else", "Letterbox" };
static int day;
static void NFToday(NFTodayInfo *i, int32_t n)
{
    (void)n;
    memset(i, 0, sizeof *i);
    day++;
    i->up = (int32_t)(frames / 44100) + day % 5 * 40000, i->weather = (int16_t)(day % 7 - 1), i->tenths = (int16_t)(day % 9 * 30 - 90), strcpy(i->town, "Dunfermline");
    i->bin = (int16_t)(day % 4 * 4), i->cat = (int16_t)(day % 4), i->fish = (int16_t)(day % 3), i->opened = (int16_t)(day % 13), i->online = day & 1, i->quitBadly = day % 11 == 3, strcpy(i->badly, "Chess");
    i->backup = day % 5 == 1, i->totalMB = 30000, i->freeMB = day % 9 ? 20000 : 300;
}
static bool NFTodayOpened(int16_t i, char name[32], int16_t *times)
{
    if (i >= 6 || i > day % 7)
        return false;
    strcpy(name, opened[i]), *times = (int16_t)(1 + i % 2);
    return true;
}
#include "apps/radio/deck.h"
#include "apps/radio/show.h"

static uint8_t *get(const char *dir, const char *name, int *len)
{
    char p[400];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f)
        perror(p), exit(1);
    fseek(f, 0, SEEK_END), *len = (int)ftell(f), rewind(f);
    uint8_t *d = malloc((size_t)*len);
    if (fread(d, 1, (size_t)*len, f) != (size_t)*len)
        exit(1);
    fclose(f);
    return d;
}
/* Each of the others, for a while: what it has is all heard, and it is never silent for long; then the whole dial, from end
 * to end and back: hiss between them, somebody where somebody should be, and nobody having stood still while we were away. */
static int others(int minutes)                   /* (less than none: only that long, and it needn't all be heard) */
{
    bool all = minutes > 0;
    minutes = ABS(minutes);
    static int16_t b[4096 * 2];
    int bad = 0;
    for (int s = 0; s < STATIONS; s++) {
        if (s == ST_US)
            continue;
        dial = dial_to = stations[s].freq, dial_goes(1);
        if (st != s)
            printf("radio: nobody at %d\n", dial), bad++;
        uint64_t end = frames + (uint64_t)minutes * 60 * 44100, quiet = 0, longest = 0;
        int had[TUNES] = { 0 }, was = -1, fed = 0, words = 0;
        long full = 0;
        for (int k = 0; frames < end; k++) {
            desk_ahead(20), desk_take(b, 4096), frames += 4096, dial_goes(4);
            int top = 0;
            for (int i = 0; i < 8192; i++) {
                int v = abs((int16_t)__builtin_bswap16((uint16_t)b[i]));
                top = MAX(top, v), full += v >= 32767;
            }
            quiet = top < 200 ? quiet + 4096 : 0, longest = MAX(longest, quiet);
            if (now_on.tune >= 0 && now_on.tune != was)
                had[now_on.tune]++;
            was = now_on.tune, words += now_on.words != NULL;
            if (k % 4001 == 4000) {
                if (s == ST_CAT) give(fed++ % (int)ARRAY_SIZE(foods)); else if (stations[s].n && k % 8002 == 8001) ask(record(cv_rand(stations[s].n))); else skip();
            }
        }
        int missed = 0, unsaid = 0;
        for (int i = 0; i < stations[s].n; i++)
            missed += !had[stations[s].rec[i].tune];
        for (int i = stations[s].hello0; i <= stations[s].hello1; i++)
            unsaid += !said[i];
        for (int i = stations[s].link0; i && i <= stations[s].link1; i++)
            unsaid += !said[i];
        printf("radio: %-16s %d minutes; longest silence %.1f s; %d of %d records not played, %d lines not said; %ld samples at the top\n", stations[s].name, minutes, (double)longest / 44100, missed, stations[s].n, unsaid, full);
        bad += (all ? missed + unsaid : 0) + (longest > 3 * 44100 + 4096) + (full > 400) + (s == ST_CAT && !words);
    }
    int between = 0, met = 0, last = -1;
    for (int go = 0; go < 2; go++)
        for (int f = LOW; f <= HIGH; f += 5) {
            dial = dial_to = go ? HIGH + LOW - f : f, dial_goes(1);
            desk_ahead(20), desk_take(b, 4096), frames += 4096;
            desk_ahead(20), desk_take(b, 4096), frames += 4096;
            int top = 0;
            for (int i = 0; i < 8192; i++)
                top = MAX(top, abs((int16_t)__builtin_bswap16((uint16_t)b[i])));
            bad += !heard(nearest()) && top < 300, between += !heard(nearest());
            if (heard(nearest()) && st != last)
                last = st, met++;
        }
    printf("radio: along the dial and back: %d stations met, hiss at %d places\n", met, between);
    if (met != STATIONS * 2 - 1)
        bad++;
    /* away for half a minute, in the middle of a record: it has gone on without us */
    dial = dial_to = stations[ST_SEA].freq, dial_goes(1), ask(11);
    while (!(now_on.tune == 11 && music[live].on))
        desk_ahead(20), desk_take(b, 4096), frames += 4096;
    int before = music[live].left / 44100;
    dial = dial_to = stations[ST_NIGHT].freq, dial_goes(1);
    for (uint64_t end = frames + 30 * 44100; frames < end;)
        desk_ahead(20), desk_take(b, 4096), frames += 4096;
    dial = dial_to = stations[ST_SEA].freq, dial_goes(1);
    for (int i = 0; i < 8; i++)
        desk_ahead(20), desk_take(b, 4096), frames += 4096;
    int after = music[live].left / 44100;
    printf("radio: away for 30 seconds: %d left, then %d\n", before, after);
    return bad + (now_on.tune != 11 || ABS(before - 30 - after) > 4);
}
int main(int argc, char **argv)
{
    static const char *const file[] = { "kettle", "lastbus", "mindcat", "tiles", "seven", "slowboat", "bleep", "skirting", "closing", "three", "blue", "force", "anchor", "dinner", "newsbed", "jolly", "smooth", "sailing", "creak", "ident1", "ident2", "newsting" };
    int n, hours = argc > 3 ? atoi(argv[3]) : 2, bad = 0;
    seed = argc > 2 ? (uint32_t)atoi(argv[2]) * 7919u + 5 : 1;
    voice_data = get(argv[1], "voice.bin", &n);
    if (n != clips[CLIPS - 1].at + clips[CLIPS - 1].len)
        printf("voice.bin and script.gen.h are not of the same making\n"), bad++;
    for (int i = 0; i < TUNES + STINGS; i++) {
        char t[40];
        snprintf(t, sizeof t, "%s.mp3", file[i]);
        reels[i].data = get(argv[1], t, &reels[i].len);
    }
    FILE *out = argc > 4 ? fopen(argv[4], "wb") : NULL;
    static int16_t b[4096 * 2];
    uint64_t end = (uint64_t)hours * 3600 * 44100, quiet = 0, longest = 0, at = 0;
    int played[TUNES] = { 0 }, was = -1, loud = 0, pages[16] = { 0 }, page = -1, turn = 0;
    long full = 0;
    if (getenv("OTHERS"))
        return others(atoi(getenv("OTHERS"))) != 0;
    while (frames < end) {
        desk_ahead(20), desk_take(b, 4096);
        frames += 4096;
        int top = 0;
        for (int i = 0; i < 8192; i++) {
            int v = (int16_t)__builtin_bswap16((uint16_t)b[i]);
            v = abs(v), top = MAX(top, v), full += v >= 32767;
        }
        loud = MAX(loud, top);
        quiet = top < 200 ? quiet + 4096 : 0;
        if (quiet > longest)
            longest = quiet, at = frames;
        if (now_on.tune >= 0 && now_on.tune != was)
            played[now_on.tune]++;
        was = now_on.tune;
        if (now_on.page != page)
            pages[page = now_on.page]++;
        if (out)
            fwrite(b, 4, 4096, out);
        if (!out && frames / 44100 / 613 != (uint64_t)turn) {       /* now and then somebody presses something */
            turn = (int)(frames / 44100 / 613);
            if (turn % 3 == 0) ask(cv_rand(OURS)); else if (turn % 3 == 1) news_now(); else skip();
        }
    }
    int never = 0;
    for (int i = 0; i < CLIPS; i++)
        never += !said[i] && (i < C_sh_hello1 || i > C_numbers2) && i < C_mew1;
    printf("radio: %d hours; longest silence %.1f s (at %d s); peak %d, %ld samples at the top; %d of %d lines not said; records", hours, (double)longest / 44100, (int)(at / 44100), loud, full, never, CLIPS);
    for (int i = 0; i < OURS; i++)
        printf(" %d", played[i]), bad += !played[i];
    printf("; pages");
    for (int i = 0; i <= PG_SERIAL; i++)
        printf(" %d", pages[i]), bad += hours > 1 && !pages[i];
    printf("\n");
    return bad || longest > 3 * 44100 || full > 2000;
}
