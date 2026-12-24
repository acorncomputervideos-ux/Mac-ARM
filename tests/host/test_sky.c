/* The Living Desktop: src/ui/sky.c at every hour, season, place and weather
 * (nights dark, days light, nothing out of its picture), and the reading of
 * the weather service's answers in src/ui/weather.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
#include "../../src/ui/sky.c"
#define mix mix2
#include "../../src/ui/weather.c"
uint64_t timer_us(void) { return 0; }
bool net_ready(void) { return false; }
const char *settings_get(const char *k, const char *d) { (void)k; return d; }
void settings_set(const char *k, const char *v) { (void)k, (void)v; }
int settings_save(void) { return 0; }
int kprintf(const char *f, ...) { (void)f; return 0; }
int ksnprintf(char *b, size_t n, const char *f, ...) { __builtin_va_list a; __builtin_va_start(a, f); int r = vsnprintf(b, n, f, a); __builtin_va_end(a); return r; }
int clock_zone(void) { return 0; }
const char *zone_iana(int z) { (void)z; return "Europe/London"; }
int secure_connect(const char *a, uint16_t p) { (void)a, (void)p; return -1; }
int secure_state(int a) { (void)a; return -1; }
int secure_send(int a, const void *d, size_t n) { (void)a, (void)d, (void)n; return -1; }
int secure_receive(int a, void *d, size_t n) { (void)a, (void)d, (void)n; return -1; }
void secure_close(int a) { (void)a; }
const char *secure_error_text(int e) { (void)e; return ""; }

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 10) { printf("FAIL %s:%d ", #c, __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)

static int bright(const uint32_t *p, int n)
{
    int64_t s = 0;
    for (int i = 0; i < n; i++)
        s += (p[i] >> 16 & 255) + (p[i] >> 8 & 255) * 2 + (p[i] & 255);
    return (int)(s / 4 / n);
}

int main(void)
{
    static const int size[][2] = { { 320, 256 }, { 480, 270 }, { 97, 61 } };
    CHECK(sky_sun(720, 172, 54) > 3300 && sky_sun(0, 172, 54) < 0 && sky_sun(720, 355, 54) < 1000 && sky_sun(720, 355, 54) > 600, "the sun at 54 north");
    CHECK(sky_sun(720, 355, -34) > 3900 && sky_sun(0, 172, 80) > 0 && sky_sun(720, 355, 80) < 0, "the sun elsewhere");
    for (int z = 0; z < 3; z++) {
        int w = size[z][0], h = size[z][1];
        struct sky *s = sky_new(w, h);
        uint32_t *p = malloc((size_t)(w * h) * 4);
        for (int i = 0; i < (z ? 30 : 120); i++) {
            struct sky_when t = { .minute = i * 47 % 1440, .yday = i * 31 % 366, .lat = i % 5 ? 54 : i % 19 * 10 - 90, .kind = i % SKY_KINDS, .drift = (uint32_t)i * 777777u };
            memset(p, 0xff, (size_t)(w * h) * 4);
            sky_begin(s, &t);
            int n = 0;
            while (!sky_more(s, p, 7))
                CHECK(n++ < 10000, "never ends");
            int b = bright(p, w * h), sun = sky_sun(t.minute, t.yday, t.lat);
            for (int k = 0; k < w * h; k++)
                CHECK(!(p[k] >> 24), "a hole at %d, %d", k % w, k / w);
            CHECK(sun < -1700 ? b < 85 : sun > 1200 ? b > 90 : true, "sun %d, weather %d: brightness %d", sun, t.kind, b);
        }
        /* the same moment gives the same picture, however it is cut up */
        struct sky_when t = { .minute = 1100, .yday = 200, .lat = 54, .kind = SKY_FAIR, .drift = 5 };
        uint32_t *q = malloc((size_t)(w * h) * 4);
        sky_begin(s, &t);
        while (!sky_more(s, p, 1000)) ;
        sky_begin(s, &t);
        while (!sky_more(s, q, 1)) ;
        CHECK(!memcmp(p, q, (size_t)(w * h) * 4), "two pictures of one moment");
        /* colourful at every hour, and a minute later nearly the same, midnight and the end of the drift too */
        for (int i = 0; i < 1440; i += z ? 97 : 31) {
            uint32_t at = i % 2 ? 65536u - 30 : (uint32_t)i * 60;
            struct sky_when u = { .minute = i ? i : 1439, .yday = 100, .lat = 54, .kind = i % SKY_KINDS, .drift = at }, v = u;
            v.minute = (u.minute + 1) % 1440, v.yday += v.minute == 0, v.drift += 60;
            sky_begin(s, &u);
            while (!sky_more(s, p, 1000)) ;
            sky_begin(s, &v);
            while (!sky_more(s, q, 1000)) ;
            int64_t rich = 0, moved = 0;
            for (int k = 0; k < w * h; k++) {
                int r = p[k] >> 16 & 255, g = p[k] >> 8 & 255, c = p[k] & 255;
                rich += MAX(MAX(r, g), c) - MIN(MIN(r, g), c);
                moved += ABS(r - (int)(q[k] >> 16 & 255)) + ABS(g - (int)(q[k] >> 8 & 255)) + ABS(c - (int)(q[k] & 255));
            }
            CHECK(rich / (w * h) > (u.kind == SKY_FOG || u.kind == SKY_SNOW ? 25 : 35), "minute %d, weather %d: grey, %d", u.minute, u.kind, (int)(rich / (w * h)));
            CHECK(moved / (w * h) < 12, "minute %d: jumps by %d", u.minute, (int)(moved / (w * h)));
        }
        free(p), free(q), sky_free(s);
    }
    int a, b;
    char name[40];
    static const char two[] = "{\"results\":[{\"id\":4890291,\"name\":\"Dunfermline\",\"latitude\":40.49115,\"longitude\":-90.03178,\"admin1_id\":4896861,\"timezone\":\"America/Chicago\",\"population\":288,\"country\":\"United States\"},"
                              "{\"id\":2650752,\"name\":\"Dunfermline\",\"latitude\":56.07156,\"longitude\":-3.45887,\"timezone\":\"Europe/London\",\"population\":50380,\"country\":\"United Kingdom\"}],\"generationtime_ms\":0.09}";
    CHECK(weather_find_place(two, "Europe/London", &a, &b, name, 40) && a == 560 && b == -34 && !strcmp(name, "Dunfermline, United Kingdom"), "Dunfermline: %d %d %s", a, b, name);
    CHECK(weather_find_place(two, "America/Chicago", &a, &b, name, 40) && a == 404 && !strcmp(name, "Dunfermline, United States"), "in Illinois: %d %s", a, name);
    CHECK(weather_find_place(two, "Asia/Tokyo", &a, &b, name, 40) && a == 560, "the bigger: %d", a);
    for (size_t n = 0; n < sizeof two; n++) {           /* cut off anywhere: nothing out of it (AddressSanitizer) */
        char *c = strndup(two, n);
        weather_find_place(c, "Europe/London", &a, &b, name, 12);
        free(c);
    }
    CHECK(!weather_find_place("{\"generationtime_ms\":0.6}", "", &a, &b, name, 40) && !weather_find_place("{\"results\":[{\"id\":1,\"latitude\":", "", &a, &b, name, 40)
          && !weather_find_place("{\"results\":[{\"id\":1,\"latitude\":99999,\"longitude\":1}]}", "", &a, &b, name, 40) && !weather_find_place("", "", &a, &b, name, 40), "no place");
    const char *now = "HTTP/1.1 200 OK\r\n\r\n5f\r\n{\"current_units\":{\"weather_code\":\"wmo code\",\"temperature_2m\":\"x\"},\"current\":{\"interval\":900,\"weather_code\":61,\"temperature_2m\":-0.7}}";
    CHECK(weather_find_now(now, &a, &b) && a == 61 && b == -7 && weather_sky(a) == SKY_RAIN, "now: %d %d", a, b);
    for (size_t n = 0; n < strlen(now) - 5; n++) {      /* cut off anywhere */
        char *c = strdup(now);
        c[n] = 0;
        CHECK(!weather_find_now(c, &a, &b), "found in half an answer: %zu", n);
        free(c);
    }
    static const int kinds[][2] = { { 0, SKY_CLEAR }, { 2, SKY_FAIR }, { 3, SKY_CLOUDY }, { 45, SKY_FOG }, { 55, SKY_RAIN }, { 75, SKY_SNOW }, { 82, SKY_RAIN }, { 86, SKY_SNOW }, { 99, SKY_THUNDER } };
    for (size_t i = 0; i < ARRAY_SIZE(kinds); i++)
        CHECK(weather_sky(kinds[i][0]) == kinds[i][1], "code %d", kinds[i][0]);
    printf("sky: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
