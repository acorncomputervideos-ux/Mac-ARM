#pragma once
/*
 * Engaged Tone (original): the telephone line, and what goes wrong with it.
 * Nothing here is connected to anything. It draws nothing; web.h does.
 */
#include <stdbool.h>
#include <stdint.h>

enum { L_IDLE, L_TONE, L_DIAL, L_BUSY, L_RING, L_SCREECH, L_LOGIN, L_ON };
enum { SO_TONE = 200, SO_DIGIT, SO_BUSY = 211, SO_RING, SO_SCREECH, SO_CLICK, SO_KEY, SO_POST, SO_DING, SO_NOISE, SO_DROP, SO_BOING, SO_MEOW };
enum { MINUTE = 600 };                                  /* ticks: time flies on the internet */
enum { SPEEDS = 4, NUMBER = 24, ISPS = 4 };
static void line_sound(int id);                         /* the line has a loudspeaker of its own; 0: hush */
static void play_sound(int id);
static const char number_first[] = "01383 736850";      /* until another is typed. None of them is ever rung */
static const char *const isps[ISPS] = { "Freeserve", "Virgin.net", "AOL", "PigeonNet" };
static const struct { const char *name, *got, *rate; int bytes, screech; } speeds[SPEEDS] = {
    { "14.4 (V.32bis)", "CONNECT 12000", "12,000 bps", 1500, 570 }, { "28.8 (V.34)", "CONNECT 26400", "26,400 bps", 2600, 570 },
    { "33.6 (V.34+)", "CONNECT 31200", "31,200 bps", 3300, 570 }, { "56K (V.90)", "CONNECT 44000", "44,000 bps", 4600, 570 } };
static struct line { uint8_t state, speed, engaged, log_n, asked, mum, mum_say, dropped; int t, digit, on, mum_in, mum_left; char log[7][40], number[NUMBER]; uint8_t isp; } ln;

static uint32_t dice = 1997;
static int toss(int n) { dice = dice * 1103515245u + 12345u; return (int)((dice >> 12) % (uint32_t)n); }
static void put_text(char *to, int cap, const char *a, const char *b)
{
    int n = 0;
    for (; *a && n < cap - 1; a++) to[n++] = *a;
    for (; b && *b && n < cap - 1; b++) to[n++] = *b;
    to[n] = 0;
}
static void log_line(const char *a, const char *b)
{
    if (ln.log_n == 7) {
        for (int i = 0; i < 6; i++) put_text(ln.log[i], 40, ln.log[i + 1], 0);
        ln.log_n = 6;
    }
    put_text(ln.log[ln.log_n++], 40, a, b);
}
static void line_to(int s) { ln.state = (uint8_t)s, ln.t = 0; }
static int line_digit(int n)                            /* the n'th digit of the number; -1: there are no more */
{
    for (const char *s = ln.number; *s; s++)
        if (*s >= '0' && *s <= '9' && n-- == 0) return *s - '0';
    return -1;
}
static void line_dial(void)                             /* ln.number, ln.isp and ln.speed say where and how */
{
    ln.log_n = ln.mum = ln.dropped = 0, ln.digit = ln.on = 0;
    log_line("ATZ", 0), log_line("OK", 0), log_line("ATDT ", ln.number);
    line_to(L_TONE), line_sound(SO_TONE);
}
static void mum_again(void) { ln.mum_in = 2400 + toss(4200) - (ln.asked > 3 ? 1200 : ln.asked * 400); }
static void line_drop(void)
{
    line_sound(SO_DROP), ln.dropped = 1, ln.mum = 0;
    ln.log_n = 0, log_line("NO CARRIER", 0);
    line_to(L_IDLE);
}
static int line_minutes(void) { return ln.on / MINUTE + 1; }
static int line_pence(void) { return line_minutes() * 4 + 5; }  /* daytime. It is always daytime */
/* one tick; true: it has just connected */
static bool line_step(void)
{
    ln.t++;
    switch (ln.state) {
    case L_TONE:
        if (ln.t >= 80) line_to(L_DIAL), ln.digit = 0;
        break;
    case L_DIAL:
        if (ln.t % 9 == 1 && line_digit(ln.digit) >= 0)
            line_sound(SO_DIGIT + line_digit(ln.digit)), ln.digit++;
        if (ln.t > ln.digit * 9 + 50) {
            /* the first time ever, of course; then two times in five, but never three running */
            bool busy = ln.engaged == 0 || (ln.engaged > 1 && ln.engaged < 4 && toss(5) < 2);
            if (busy) ln.engaged = ln.engaged ? (uint8_t)(ln.engaged + 1) : 1, line_to(L_BUSY), line_sound(SO_BUSY), log_line("BUSY", 0);
            else ln.engaged = 2, line_to(L_RING), line_sound(SO_RING), log_line("RINGING", 0);
        }
        break;
    case L_BUSY:
        if (ln.t > 200) line_to(L_IDLE), line_sound(0);
        break;
    case L_RING:
        if (ln.t > 178) line_to(L_SCREECH), line_sound(SO_SCREECH);
        break;
    case L_SCREECH:
        if (ln.t == 200) log_line("CARRIER", 0);
        if (ln.t == 380) log_line("PROTOCOL: LAPM, or thereabouts", 0);
        if (ln.t > speeds[ln.speed].screech) line_to(L_LOGIN), line_sound(0), log_line(speeds[ln.speed].got, 0);
        break;
    case L_LOGIN:
        if (ln.t == 40) log_line("PPP: name and password sent", 0);
        if (ln.t == 90) log_line("PPP: welcome to ", isps[ln.isp]);
        if (ln.t > 170) { line_to(L_ON), ln.on = 0, mum_again(); return true; }
        break;
    case L_ON:
        ln.on++;
        if (ln.mum) {
            if (--ln.mum_left <= 0) line_drop();
        } else if (--ln.mum_in <= 0) {
            ln.mum = 1, ln.mum_left = 900, ln.mum_say = (uint8_t)toss(6), line_sound(SO_NOISE);
        }
        break;
    }
    return false;
}
/* "Five more minutes!" It works less well each time. */
static bool mum_plead(void)
{
    bool yes = toss(6) >= ln.asked + 1;
    if (ln.asked < 5) ln.asked++;
    ln.mum = 0;
    if (yes) mum_again(), line_sound(SO_CLICK);
    else line_drop();
    return yes;
}
