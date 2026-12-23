/*
 * The wall clock.
 *
 * The Raspberry Pi 400 has no real-time clock with a battery, so the clock
 * is kept like this:
 *
 *  - the time is an offset from the ARM generic timer, which counts from
 *    power-on at a fixed rate on every board;
 *  - setting the time in Date & Time changes the offset and saves the time
 *    as clock.time in /boot/ninefold/settings.txt;
 *  - the time is saved again every 15 minutes and at Restart and Shut Down;
 *  - at start the clock carries on from the saved time (or from the time
 *    this kernel was built, if that is more than a day later). Time spent
 *    switched off is lost, so after a long power-off the clock is behind
 *    until it is set;
 *  - with a network, a time server is asked (SNTP: src/net/secure.c) as
 *    soon as there is an address and every six hours, and its answer and
 *    the time zone (timezone.c) set the clock. Daylight saving comes and
 *    goes by itself from then on.
 *
 * Saving needs a writable card (ninefold/allow-writes); without one the
 * clock starts from the build time each time. Clean-room code.
 */
#include "clock.h"
#include "settings.h"
#include "timer.h"
#include "net.h"
#include "secure.h"
#include "timezone.h"
#include "kprintf.h"
#include "toolbox/utils.h"

#define SAVE_EVERY_US (15ull * 60 * 1000000)

static volatile int64_t offset_us;       /* Mac time in microseconds - timer_us() */
static enum clock_state state = CLOCK_GUESS;
static uint64_t last_save_us;
static bool h24 = false, menubar = true, network = true;
static int zone;
static enum clock_net net_state = CLOCK_NET_NO_NETWORK;
static uint64_t next_ask;
static uint32_t answered;

#define UNIX_FROM_1904 2082844800ll
#define ASK_EVERY_US (6ull * 3600 * 1000000)
#define ASK_AGAIN_US (60ull * 1000000)

static uint32_t build_time(void);
static void set_quietly(uint32_t secs);

static int64_t now_us(void)
{
    static bool started;
    if (!started) {                         /* before the card is read */
        started = true;
        if (!__atomic_load_n(&offset_us, __ATOMIC_RELAXED))
            set_quietly(build_time());
    }
    return (int64_t)timer_us() + __atomic_load_n(&offset_us, __ATOMIC_RELAXED);
}

uint32_t clock_now(void)
{
    return (uint32_t)(now_us() / 1000000);
}

static void set_quietly(uint32_t secs)
{
    __atomic_store_n(&offset_us, (int64_t)secs * 1000000 - (int64_t)timer_us(), __ATOMIC_RELAXED);
}

/* "Mmm dd yyyy" and "hh:mm:ss" from the compiler. */
static uint32_t build_time(void)
{
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *d = __DATE__, *t = __TIME__;
    DateTimeRec r = { .month = 1 };
    for (int i = 0; i < 12; i++)
        if (!memcmp(d, mon + i * 3, 3))
            r.month = (int16_t)(i + 1);
    r.day = (int16_t)((d[4] == ' ' ? 0 : d[4] - '0') * 10 + d[5] - '0');
    r.year = (int16_t)((d[7] - '0') * 1000 + (d[8] - '0') * 100 + (d[9] - '0') * 10 + d[10] - '0');
    r.hour = (int16_t)((t[0] - '0') * 10 + t[1] - '0');
    r.minute = (int16_t)((t[3] - '0') * 10 + t[4] - '0');
    r.second = (int16_t)((t[6] - '0') * 10 + t[7] - '0');
    return DateToSeconds(&r);
}

static uint32_t parse_u32(const char *s)
{
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (uint32_t)(*s++ - '0');
    return v;
}

static bool yes(const char *key, bool def)
{
    const char *v = settings_get(key, def ? "yes" : "no");
    return !strcmp(v, "yes") || !strcmp(v, "1") || !strcmp(v, "true");
}

void clock_load(void)
{
    uint32_t built = build_time(), saved = parse_u32(settings_get("clock.time", "0"));
    h24 = yes("clock.24h", false);
    menubar = yes("clock.menubar", true);
    network = yes("clock.network", true);
    zone = zone_find(settings_get("clock.zone", "london"));
    if (zone < 0)
        zone = zone_find("london");
    if (state >= CLOCK_SET)                 /* set before the card was read */
        return;
    /* The saved time, unless this kernel was built more than a day after
     * it (a new kernel on a card left alone a long while); the build time
     * is in the builder's time zone, so a few hours either way prove nothing. */
    if (saved && saved + 86400 > built) {
        set_quietly(saved);
        state = CLOCK_RESUMED;
    } else {
        set_quietly(built);
        state = CLOCK_GUESS;
    }
    last_save_us = timer_us();
    DateTimeRec r;
    SecondsToDate(clock_now(), &r);
    kprintf("clock: %04d-%02d-%02d %02d:%02d (%s)\n", r.year, r.month, r.day, r.hour, r.minute,
            state == CLOCK_RESUMED ? "resumed from the last saved time" : "build time; not set yet");
}

static void put_time(void)
{
    char v[16];
    ksnprintf(v, sizeof v, "%u", clock_now());
    settings_set("clock.time", v);
}

void clock_save(void)
{
    last_save_us = timer_us();
    if (state == CLOCK_GUESS)               /* nothing worth keeping */
        return;
    put_time();
    settings_save();
}

void clock_set(uint32_t secs)
{
    set_quietly(secs);
    state = CLOCK_SET;
    clock_save();
}

enum clock_state clock_state(void) { return state; }

/* ---- the time server ---- */
int64_t clock_utc(void)
{
    int64_t t = secure_utc();
    if (t)
        return t;
    t = (int64_t)clock_now() - UNIX_FROM_1904;
    return t - zone_offset(zone, t - zone_offset(zone, t));
}

static void follow(void)                    /* the clock shows the server's time, in this zone */
{
    int64_t utc = secure_utc();
    if (!network || !utc)
        return;
    int64_t want = utc + zone_offset(zone, utc) + UNIX_FROM_1904, now = clock_now();
    if (state == CLOCK_NETWORK && ABS(want - now) < 2)
        return;
    set_quietly((uint32_t)want);
    if (state != CLOCK_NETWORK || ABS(want - now) >= 60) {
        state = CLOCK_NETWORK;
        clock_save();
    }
}

static void ask(void)
{
    if (!network) {
        net_state = CLOCK_NET_OFF;
        return;
    }
    if (!net_ready()) {
        if (net_state != CLOCK_NET_OK)
            net_state = CLOCK_NET_NO_NETWORK;
        next_ask = 0;                       /* as soon as there is one */
        return;
    }
    if (timer_us() < next_ask)
        return;
    if (net_state != CLOCK_NET_OK)
        net_state = CLOCK_NET_ASKING;
    int r = secure_ask_time();
    if (!r)
        return;
    next_ask = timer_us() + (r > 0 ? ASK_EVERY_US : ASK_AGAIN_US);
    net_state = r > 0 ? CLOCK_NET_OK : CLOCK_NET_NO_ANSWER;
    if (r > 0) {
        follow();
        answered = clock_now();
        kprintf("clock: set by %s, zone %s\n", secure_time_server, zone_id(zone));
    }
}

enum clock_net clock_net_state(void) { return net_state; }
uint32_t clock_net_when(void) { return answered; }
bool clock_network(void) { return network; }
int clock_zone(void) { return zone; }

void clock_net_ask(void)
{
    next_ask = 0;
    net_state = CLOCK_NET_ASKING;
}

void clock_set_network(bool on)
{
    network = on;
    settings_set("clock.network", on ? "yes" : "no");
    settings_save();
    if (on)
        clock_net_ask();
    else
        net_state = CLOCK_NET_OFF;
}

void clock_set_zone(int z)
{
    if (z < 0 || z >= zone_count())
        return;
    zone = z;
    settings_set("clock.zone", zone_id(z));
    follow();
    settings_save();
}

void clock_idle(void)
{
    static uint64_t next;
    ask();
    if (timer_us() >= next) {               /* daylight saving */
        next = timer_us() + 1000000;
        follow();
    }
    if (timer_us() - last_save_us >= SAVE_EVERY_US)
        clock_save();
}

void clock_dos(uint16_t *date, uint16_t *time)
{
    DateTimeRec r;
    SecondsToDate(clock_now(), &r);
    if (r.year < 1980) {                    /* FAT cannot say earlier */
        *date = 1 << 5 | 1;
        *time = 0;
        return;
    }
    *date = (uint16_t)((r.year - 1980) << 9 | r.month << 5 | r.day);
    *time = (uint16_t)(r.hour << 11 | r.minute << 5 | r.second / 2);
}

bool clock_24h(void) { return h24; }
bool clock_in_menubar(void) { return menubar; }

void clock_set_options(bool a, bool b)
{
    h24 = a;
    menubar = b;
    settings_set("clock.24h", a ? "yes" : "no");
    settings_set("clock.menubar", b ? "yes" : "no");
    if (state != CLOCK_GUESS)
        put_time();
    settings_save();
}
