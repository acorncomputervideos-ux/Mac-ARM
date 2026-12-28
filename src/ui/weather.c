/* The weather outside: see weather.h. Original code. */
#include "ui/weather.h"
#include "ui/sky.h"
#include "kprintf.h"
#include "settings.h"
#include "timer.h"
#include "net.h"
#include "secure.h"
#include "clock.h"
#include "timezone.h"
#include "errors.h"

static char town[64], text[128];
static int lat, lon, code = -1, temp;
static bool placed, changed;

/* ---- reading the answers ---- */
static const char *after(const char *s, const char *key)        /* what follows "key": */
{
    size_t n = strlen(key);
    for (; *s; s++) {
        if (*s != '"')
            continue;
        size_t i = 0;
        while (i < n && s[1 + i] == key[i])
            i++;
        if (i == n && s[1 + n] == '"' && s[2 + n] == ':')
            return s + 3 + n;
    }
    return NULL;
}

static bool tenths(const char *s, int *v)               /* -3.4394 as -34 */
{
    bool neg = *s == '-';
    if (neg)
        s++;
    if (*s < '0' || *s > '9')
        return false;
    int n = 0;
    while (*s >= '0' && *s <= '9' && n < 100000)
        n = n * 10 + *s++ - '0';
    n *= 10;
    if (*s == '.' && s[1] >= '0' && s[1] <= '9')
        n += s[1] - '0';
    *v = neg ? -n : n;
    return true;
}

static int word(const char *s, char *out, int cap)       /* "text"; none if it is not plain letters */
{
    int n = 0;
    if (s && *s++ == '"')
        for (; *s && *s != '"' && n < cap - 1; s++) {
            if (*s < ' ' || *s > '~' || *s == '\\' || *s == '=') {
                n = 0;
                break;
            }
            out[n++] = *s;
        }
    out[n] = 0;
    return n;
}

/* There is a Dunfermline in Illinois too: the one that keeps this
 * computer's time is meant, else the one where most people live. */
bool weather_find_place(const char *json, const char *zone, int *la, int *lo, char *name, int cap)
{
    static char one[1600];
    const char *r = after(json, "results");
    int best = -1;
    for (r = r ? after(r, "id") : NULL; r; ) {
        const char *next = after(r, "id"), *a, *b;
        int n = 0, x, y, people = 0;
        for (; r[n] && r + n != next && n < (int)sizeof one - 1; n++)
            one[n] = r[n];
        one[n] = 0;
        r = next;
        if (!(a = after(one, "latitude")) || !(b = after(one, "longitude")) || !tenths(a, &x) || !tenths(b, &y) || ABS(x) > 900 || ABS(y) > 1800)
            continue;
        char z[48];
        if ((a = after(one, "population")) && tenths(a, &people))
            people /= 10;
        if (word(after(one, "timezone"), z, sizeof z) && !strcmp(z, zone))
            people += 1000000000;
        if (people <= best)
            continue;
        best = people;
        *la = x, *lo = y;
        char where[48];
        int k = word(after(one, "name"), name, cap - 2);
        if (k && word(after(one, "country"), where, sizeof where))
            ksnprintf(name + k, (size_t)(cap - k), ", %s", where);
    }
    return best >= 0;
}

bool weather_find_now(const char *json, int *co, int *c10)
{
    const char *r = after(json, "current"), *a, *b;         /* ("current_units" is another) */
    int v;
    if (!r || !(a = after(r, "weather_code")) || !(b = after(r, "temperature_2m")) || !tenths(a, &v) || !tenths(b, c10))
        return false;
    *co = v / 10;
    return *co >= 0 && *co < 100 && ABS(*c10) < 1000;
}

int weather_sky(int c)
{
    return c <= 0 ? SKY_CLEAR : c <= 2 ? SKY_FAIR : c == 3 ? SKY_CLOUDY : c < 50 ? SKY_FOG : c >= 95 ? SKY_THUNDER
         : (c >= 71 && c <= 77) || c == 85 || c == 86 ? SKY_SNOW : SKY_RAIN;
}

const char *weather_word(int c)
{
    return c == 0 ? "clear" : c == 1 ? "mostly clear" : c == 2 ? "some clouds" : c == 3 ? "cloudy" : c < 50 ? "fog" : c < 60 ? "drizzle" : c >= 95 ? "thunder"
         : weather_sky(c) == SKY_SNOW ? "snow" : c >= 80 ? "showers" : "rain";
}

/* ---- keeping it ---- */
static void say(const char *what)
{
    ksnprintf(text, sizeof text, "%s: %s", town, what);
    changed = true;
}

static enum { IDLE, JOIN, READ } step;
static int h = -1, sent, got;
static bool asking_place;
static uint64_t next, late;
static char ask[320], in[12288];

static void end(uint32_t again)
{
    if (h >= 0)
        secure_close(h);
    h = -1;
    step = IDLE;
    next = timer_us() + (uint64_t)again * 1000000;
}

void weather_load(void)
{
    ksnprintf(town, sizeof town, "%s", settings_get("weather.town", ""));
    const char *p = settings_get("weather.place", "");      /* "560 -34" */
    const char *q = p;
    while (*q && *q != ' ')
        q++;
    int a, b;
    placed = *q && tenths(p, &a) && tenths(q + 1, &b);
    if (placed)
        lat = a / 10, lon = b / 10;
    if (town[0])
        say("not looked at yet");
}

const char *weather_town(void) { return town; }
const char *weather_text(void) { return town[0] ? text : "No town is given, so the weather is made up here."; }
int weather_kind(void) { return town[0] && code >= 0 ? weather_sky(code) : -1; }
const char *weather_now(int *c10) { *c10 = temp; return weather_word(code); }
bool weather_place(int *la, int *lo)
{
    *la = lat, *lo = lon;
    return town[0] && placed;
}
bool weather_changed(void)
{
    bool c = changed;
    changed = false;
    return c;
}

void weather_set_town(const char *name)
{
    end(0);
    int n = 0;
    for (; *name && n < (int)sizeof town - 1; name++)
        if (*name >= ' ' && *name != '=')
            town[n++] = *name;
    town[n] = 0;
    placed = false;
    code = -1;
    settings_set("weather.town", town);
    settings_set("weather.place", "");
    settings_save();
    if (n)
        say("being asked for\xE2\x80\xA6");
    changed = true;
}

static void answered(void)
{
    in[got] = 0;
    if (asking_place) {
        char name[64], v[24];
        if (!weather_find_place(in, zone_iana(clock_zone()), &lat, &lon, name, sizeof name)) {
            say("no town of that name was found");
            end(24 * 3600);
            return;
        }
        placed = true;
        if (name[0])
            ksnprintf(town, sizeof town, "%s", name);
        ksnprintf(v, sizeof v, "%d %d", lat, lon);
        settings_set("weather.town", town);
        settings_set("weather.place", v);
        settings_save();
        end(0);
        return;
    }
    if (!weather_find_now(in, &code, &temp)) {
        say("the weather service had no answer");
        end(3600);
        return;
    }
    int t = (temp + (temp < 0 ? -5 : 5)) / 10;
    char w[48];
    ksnprintf(w, sizeof w, "%s, %d\xC2\xB0" "C", weather_word(code), t);
    say(w);
    end(1800);
}

void weather_idle(void)
{
    if (!town[0] || timer_us() < next)
        return;
    if (step == IDLE) {
        if (!net_ready())
            return;
        asking_place = !placed;
        const char *host = asking_place ? "geocoding-api.open-meteo.com" : "api.open-meteo.com";
        char path[256];
        if (asking_place) {
            int n = ksnprintf(path, sizeof path, "/v1/search?count=10&format=json&name=");
            for (const char *c = town; *c && n < 240; c++)      /* (names go in plain letters; the rest as a space) */
                if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '-')
                    path[n++] = *c;
                else if (path[n - 1] != '=')
                    memcpy(path + n, "%20", 3), n += 3;
            path[n] = 0;
        } else {
            ksnprintf(path, sizeof path, "/v1/forecast?latitude=%s%d.%d&longitude=%s%d.%d&current=weather_code,temperature_2m",
                      lat < 0 ? "-" : "", ABS(lat) / 10, ABS(lat) % 10, lon < 0 ? "-" : "", ABS(lon) / 10, ABS(lon) % 10);
        }
        ksnprintf(ask, sizeof ask, "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: Ninefold\r\nAccept: application/json\r\nConnection: close\r\n\r\n", path, host);
        sent = got = 0;
        late = timer_us() + 40000000;
        h = secure_connect(host, 443);
        if (h < 0) {
            end(600);
            return;
        }
        step = JOIN;
        return;
    }
    int st = secure_state(h);
    if (st < 0 || timer_us() > late) {
        say(st < 0 ? secure_error_text(st) : "the weather service did not answer");
        kprintf("weather: %s\n", text);
        end(600);
        return;
    }
    if (step == JOIN) {
        if (st != 1)
            return;
        int n = secure_send(h, ask + sent, strlen(ask) - (size_t)sent);
        if (n > 0)
            sent += n;
        if (sent == (int)strlen(ask))
            step = READ;
        return;
    }
    int n = secure_receive(h, in + got, sizeof in - 1 - (size_t)got);
    if (n > 0)
        got += n;
    if (n == 0 || got == (int)sizeof in - 1)
        answered();
    else if (n < 0 && n != E_AGAIN)
        end(600);
}
