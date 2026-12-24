/*
 * The characters' voices: bleeps, one for every syllable or so, as in the
 * adventure games of the time. Each person has a note of their own, a tone
 * (round, a flute, a reed or a buzz), a pace, and a way of going up and
 * down; the letters choose the notes, from a scale in which any two sound
 * well together, so a line is always the same little tune. Whole numbers
 * only. Original code.
 */
#include <stdint.h>
#include <stdbool.h>

enum { VOICE_RATE = 11025, VOICE_MAX = VOICE_RATE * 12 };
struct voice {
    int16_t note;                       /* Hz: the middle of the voice */
    int8_t quick;                       /* 100: as many as anyone */
    int8_t tone;                        /* 0 round, 1 a flute, 2 a reed, 3 a buzz */
    int8_t range;                       /* how many steps of the scale it uses */
    int8_t shake;                       /* a tremble: 0 to 10 */
};

/* In the order of the speakers in story.txt. */
#if !defined(BOOK) || BOOK == 1
static const struct voice voices[] = {
    {  256, 104, 0,  7,  0 },     /* Tessel */
    {  445, 118, 1,  9,  0 },     /* Freddie */
    {  176,  92, 3,  5,  0 },     /* Inspector Grubb */
    {  332, 106, 0, 11,  3 },     /* Constable Wimple */
    {  202,  80, 0,  3,  1 },     /* Stokes */
    {  475,  92, 1,  9,  1 },     /* Lady Cordelia */
    {  269, 100, 0,  5,  0 },     /* Captain Carrow */
    {  428,  88, 1,  8,  3 },     /* Miss Ivy */
    {  231,  90, 0,  5,  2 },     /* Dr. Moule */
    {  403,  98, 1,  7,  5 },     /* Mrs. Pettigrew */
    {  298, 110, 0,  6,  2 },     /* Mr. Finch */
    {  281, 112, 0, 10,  1 },     /* Mr. Pottle */
    {  500, 120, 1,  9,  0 },     /* Miss Crumb */
    {  605, 120, 1, 12,  0 },     /* Tuppence */
    {  189,  80, 2,  4,  0 },     /* Mr. Sable */
    {  218,  84, 0,  6,  3 },     /* Mr. Trundle */
    {  206, 108, 2,  7,  0 },     /* Gus */
    {  517, 112, 1, 10,  1 },     /* Elsie */
    {  168,  80, 0,  3,  2 },     /* Mr. Dole */
    {  277,  90, 0, 12,  2 },     /* Mr. Vane */
    {  214, 104, 2,  7,  0 },     /* Bert Noakes */
    {  361,  80, 1, 12, 10 },     /* Madame Olga */
    {  311,  96, 3,  9,  0 },     /* Mrs. Lawes */
    {  193,  92, 2,  5,  0 },     /* Sergeant Huckaby */
    {  244,  92, 0, 12,  6 },     /* The Great Zambini */
    {  290,  84, 2,  6,  7 },     /* Mr. Tansy */
    {  416, 106, 1,  6,  0 },     /* Miss Quill */
    {  210, 108, 2,  5,  0 },     /* Sergeant-Major Bristow */
    {  454, 110, 1,  8,  0 },     /* Miss Farraday */
    {  265,  94, 0,  8,  4 },     /* Mr. Oakapple */
    {  760, 116, 0, 12,  8 },     /* The Commodore: a parrot */
    {  248,  92, 0,  5,  0 },     /* a voice */
};
#else
static const struct voice voices[] = {
    {  256, 104, 0,  7,  0 },     /* Tessel */
    {  445, 118, 1,  9,  0 },     /* Freddie */
    {  311,  96, 3,  9,  0 },     /* Mrs. Lawes */
    {  336,  94, 2, 12,  2 },     /* Miss Thorne */
    {  421, 108, 1,  7,  1 },     /* Miss Rannoch */
    {  184,  96, 3,  8,  0 },     /* Major Tulloch */
    {  366,  82, 1,  5,  4 },     /* Lady Kilbrannan */
    {  292, 122, 0, 11,  1 },     /* Mr. Tibbs */
    {  398, 104, 1,  5,  0 },     /* Dr. Sinclair */
    {  238,  92, 0,  7,  2 },     /* McPhee */
    {  172,  88, 2,  6,  1 },     /* Guard Tosh */
    {  268, 112, 2, 11,  0 },     /* Monsieur Pocock */
    {  160,  86, 3,  4,  0 },     /* Rab Gillespie */
    {  304, 120, 0, 12,  3 },     /* Angus Orr */
    {  276, 106, 1,  8,  0 },     /* P.C. Mackay */
    {  196,  84, 2,  4,  0 },     /* Mr. Crole */
    {  352, 116, 3, 10,  2 },     /* Wee Tam */
    {  248,  92, 0,  5,  0 },     /* a voice */
};
#endif

static const int16_t vo_scale[13] = {   /* five notes to the octave, 256 = the middle one */
    108, 128, 144, 171, 192, 215, 256, 287, 342, 383, 431, 512, 575,
};

/* One turn of a tone (0 to 65535), about -100 to 100: a sine by two
 * parabolas, with a few overtones for the reeds. */
static int vo_sine(uint32_t p)
{
    int x = (int)(p & 32767) - 16384, y = 100 - (int)((int64_t)x * x * 100 / (16384 * 16384));
    return p & 32768 ? -y : y;
}
static int vo_tone(int tone, uint32_t p)
{
    int s = vo_sine(p);
    switch (tone) {
    case 0: return (s * 9 + vo_sine(p * 2)) / 10;
    case 1: return (s * 8 + vo_sine(p * 2) * 2) / 10;
    case 2: return (s * 6 + vo_sine(p * 3) * 3 + vo_sine(p * 5)) / 10;
    default: return (s * 5 + vo_sine(p * 2) * 3 + vo_sine(p * 3) * 2 + vo_sine(p * 4)) / 11;
    }
}

/* The line s (n letters) in the voice of speaker who: 8-bit samples, 0x80
 * silence, into out (at most max). Returns how many. */
static int voice_say(int who, const char *s, int n, uint8_t *out, int max)
{
    if (who < 0 || who >= (int)(sizeof voices / sizeof voices[0]))
        who = (int)(sizeof voices / sizeof voices[0]) - 1;
    const struct voice *v = &voices[who];
    int at = 0, letters = 0, last = 6;
    bool ask = false;
    for (int i = 0; i < n; i++)
        ask = ask || s[i] == '?';
    for (int i = 0; i < n && at < max; i++) {
        char c = s[i];
        bool letter = (c | 32) >= 'a' && (c | 32) <= 'z', digit = c >= '0' && c <= '9';
        int gap = c == '.' || c == '!' || c == '?' ? 170 : c == ',' || c == ';' || c == ':' ? 110 : c == ' ' ? 22 : 0;
        bool first = i == 0 || s[i - 1] == ' ';
        if (first)
            letters = 0;
        if ((letter && letters++ % 3 == 0) || digit) {     /* every third letter: near enough a syllable */
            int step = 6 + ((c | 32) * 7 + i) % (2 * v->range / 2 + 1) - v->range / 2;
            if (step == last)                               /* never the same note twice */
                step += step > 6 ? -1 : 1;
            if (ask && i > n * 4 / 5)
                step += 2;                                  /* a question goes up at the end */
            step = step < 0 ? 0 : step > 12 ? 12 : step;
            last = step;
            int hz = v->note * vo_scale[step] / 256;
            hz = hz > 2400 ? hz / 2 : hz;
            int len = VOICE_RATE * 62 / 1000 * 100 / v->quick, rise = VOICE_RATE * 7 / 1000, fall = len * 6 / 10;
            uint32_t p = 0;
            for (int t = 0; t < len && at < max; t++) {
                /* a gentle start and a longer end, so that it never clicks */
                int e = t < rise ? t * 256 / rise : t > len - fall ? (len - t) * 256 / fall : 256;
                int f = hz + hz * v->shake * vo_sine((uint32_t)at * 65536u / 900) / 100 / 160;
                p += (uint32_t)f * 65536u / VOICE_RATE;
                out[at++] = (uint8_t)(128 + vo_tone(v->tone, p) * e * (first ? 70 : 54) / 25600);
            }
            gap += 16;
        }
        gap = VOICE_RATE / 100 * gap * 10 / v->quick;
        while (gap-- > 0 && at < max)
            out[at++] = 128;
    }
    while (at > 0 && out[at - 1] == 128)
        at--;
    return at;
}
