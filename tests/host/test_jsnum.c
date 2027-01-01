/* Web Browser's JavaScript numbers against the C library's. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../apps/browser/jsnum.c"
static int checks, bad;
static uint64_t seed = 88172645463325252ull;
static uint64_t rnd(void) { seed ^= seed << 13, seed ^= seed >> 7, seed ^= seed << 17; return seed; }
static void ok(bool b, const char *what, double x, double y) { checks++; if (!b && bad++ < 30) printf("BAD %s %.17g %.17g\n", what, x, y); }
static void text(double d, const char *want) { char t[40]; t[js_num_text(d, t)] = 0; checks++; if (strcmp(t, want) && bad++ < 30) printf("BAD text %s, not %s\n", t, want); }
static double ulps(double a, double b)
{
    if (a == b || (a != a && b != b)) return 0;
    if (isnan(a) || isnan(b) || isinf(a) || isinf(b)) return 1e9;
    return fabs(a - b) / (nextafter(fabs(b), INFINITY) - fabs(b));
}
static void one(double d)
{
    char t[40], w[40];
    t[js_num_text(d, t)] = 0;
    ok(strtod(t, NULL) == d, "reads back", d, strtod(t, NULL));
    double b;
    int n = js_read_num(t + (d < 0), (int)strlen(t) - (d < 0), &b);
    ok(n == (int)strlen(t) - (d < 0) && b == fabs(d), "read", d, b);
    char g[20]; int p, m = js_digits(fabs(d), g, &p);       /* no shorter one does */
    if (m > 1) { snprintf(w, sizeof w, "%.*e", m - 2, fabs(d)); ok(strtod(w, NULL) != fabs(d), "shortest", d, m); }
}
int main(void)
{
    text(0, "0"), text(-0.0, "0"), text(1, "1"), text(.1, "0.1"), text(.1 + .2, "0.30000000000000004"), text(1e21, "1e+21"), text(123456789012345680000.0, "123456789012345680000"), text(1e-6, "0.000001"), text(1e-7, "1e-7"), text(-1.5e300, "-1.5e+300"), text(5e-324, "5e-324"), text(1.7976931348623157e308, "1.7976931348623157e+308"), text(NAN, "NaN"), text(-INFINITY, "-Infinity"), text(4294967296.0, "4294967296"), text(9007199254740993.0, "9007199254740992"), text(100, "100"), text(1234.5, "1234.5");
    for (int i = 0; i < 60000; i++) {
        uint64_t u = rnd() & ~(1ull << 63);
        if (i % 10 == 0) u &= (1ull << 52) - 1;
        if (i % 10 == 1) u &= ~((1ull << 52) - 1);
        if (u >> 52 == 2047 || !u) continue;
        one(of_bits(u)), one((double)(rnd() % 100000000) / 1000), one(-(double)(int64_t)rnd());
    }
    for (int i = 0; i < 60000; i++) {                       /* long decimals, and halves between two doubles */
        char t[80]; double b;
        snprintf(t, sizeof t, "%llu%llu.%llue%d", (unsigned long long)rnd(), (unsigned long long)rnd() % 100000, (unsigned long long)rnd(), (int)(rnd() % 660) - 350);
        int n = js_read_num(t, (int)strlen(t), &b);
        ok(n == (int)strlen(t) && b == strtod(t, NULL), t, b, strtod(t, NULL));
        uint64_t m = (1ull << 53) + 2 * (rnd() >> 12) + 1;
        snprintf(t, sizeof t, "%llu", (unsigned long long)m), js_read_num(t, (int)strlen(t), &b), ok(b == strtod(t, NULL), t, b, strtod(t, NULL));
        /* toFixed: exact */
        double d = (double)(rnd() % 1000000000) / 1000; char g[64], w[64]; int p, k = (int)(rnd() % 8), c = js_round_digits(d, k, false, g, 60, &p); char o[80]; int q = 0;
        if (p <= 0) o[q++] = '0';
        for (int j = 0; j < p; j++) o[q++] = j < c ? g[j] : '0';
        if (k) { o[q++] = '.'; for (int j = 0; j < k; j++) o[q++] = p + j < 0 ? '0' : p + j < c ? g[p + j] : '0'; }
        o[q] = 0, snprintf(w, sizeof w, "%.*f", k, d);
        double two = d * pow(2, 20); if (two != floor(two)) { checks++; if (strcmp(o, w) && bad++ < 30) printf("BAD fixed %.17g %d: %s %s\n", d, k, o, w); }
    }
    double worst[12] = { 0 };
    static const char *const nm[] = { "sin", "cos", "tan", "atan", "exp", "log", "pow", "asin", "acos", "log2", "log10", "atan2" };
    for (int i = 0; i < 200000; i++) {
        double x = ((double)(int64_t)rnd() / 9.3e18) * (i % 3 ? 10 : 1000), u = (double)(int64_t)rnd() / 9.3e18, a = fabs(x) + 1e-9, y = u * 20;
        double r[12] = { ulps(js_sin(x), sin(x)), ulps(js_cos(x), cos(x)), ulps(js_tan(x), tan(x)), ulps(js_atan(x), atan(x)), ulps(js_exp(x / 2), exp(x / 2)), ulps(js_log(a), log(a)), ulps(js_pow(a, y), pow(a, y)), ulps(js_asin(u), asin(u)), ulps(js_acos(u), acos(u)), ulps(js_log2(a), log2(a)), ulps(js_log10(a), log10(a)), ulps(js_atan2(x, y), atan2(x, y)) };
        for (int k = 0; k < 12; k++) if (r[k] > worst[k]) worst[k] = r[k];
        double b = exp(u * 30); ok(js_mod(x, b) == fmod(x, b), "mod", x, b), ok(js_mod(floor(x * 1000), floor(b) + 1) == fmod(floor(x * 1000), floor(b) + 1), "mod", x, b);
        double big = (double)(int64_t)rnd() / (1 << (i % 30)); ok(js_int32(big) == (int32_t)(uint32_t)(int64_t)fmod(trunc(big), 4294967296.0), "int32", big, js_int32(big));
    }
    for (int k = 0; k < 12; k++) { printf("%s %.2f  ", nm[k], worst[k]); ok(worst[k] < 5, nm[k], worst[k], 0); }
    ok(js_pow(2, 10) == 1024 && js_pow(10, 15) == 1e15 && js_pow(-2, 3) == -8 && js_pow(2, -1) == .5 && js_pow(4, .5) == 2 && isnan(js_pow(-1, .5)) && isnan(js_pow(1, INFINITY)) && js_pow(0, -1) == INFINITY && js_log2(8) == 3 && js_log10(1000) == 3 && js_cos(0) == 1, "exact ones", js_log2(8), js_log10(1000));
    printf("\njsnum: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
