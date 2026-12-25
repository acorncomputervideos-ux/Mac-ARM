#pragma once
/*
 * The signal the firmware sends to the display, as lines of config.txt
 * (1.7.2): hdmi_group and hdmi_mode. Text in, text out, for Desktop
 * Settings and tests/host/test_hdmitext.c. All other lines are kept.
 */
#include "kprintf.h"
#include "types.h"

struct hdmi_rate { uint16_t group, mode, w, h, hz; };
static const struct hdmi_rate hdmi_rates[] = {
    { 0, 0, 0, 0, 0 },                  /* what the display asks for */
    { 1, 16, 1920, 1080, 60 },
    { 1, 4, 1280, 720, 60 },
    { 1, 31, 1920, 1080, 50 },
    { 2, 35, 1280, 1024, 60 },          /* a monitor's, not a TV's */
};
#define HDMI_RATES ((int)(sizeof hdmi_rates / sizeof *hdmi_rates))
#define HDMI_MARK "# The signal to the display: Desktop Settings"

static bool ht_starts(const char *l, const char *e, const char *what, const char **after)
{
    while (l < e && (*l == ' ' || *l == '\t'))
        l++;
    for (; *what; l++, what++)
        if (l >= e || *l != *what)
            return false;
    *after = l;
    return true;
}

/* 1 hdmi_group, 2 hdmi_mode, 3 hdmi_enable_4kp60, for either socket (":0", ":1"); 0 another line */
static int ht_key(const char *l, const char *e, uint32_t *val)
{
    static const char *const keys[] = { "hdmi_group", "hdmi_mode", "hdmi_enable_4kp60" };
    for (int k = 0; k < 3; k++) {
        const char *p;
        if (!ht_starts(l, e, keys[k], &p))
            continue;
        if (p + 1 < e && *p == ':' && (p[1] == '0' || p[1] == '1'))
            p += 2;
        if (p >= e || *p != '=')
            continue;
        *val = 0;
        for (p++; p < e && *p >= '0' && *p <= '9' && *val < 100000; p++)
            *val = *val * 10 + (uint32_t)(*p - '0');
        return k + 1;
    }
    return 0;
}

/* Which of hdmi_rates the text asks for, or -1: something else. */
static int hdmi_rate_of(const char *s, uint32_t len)
{
    uint32_t v, is[4] = { 0, 0, 0, 0 };
    for (uint32_t i = 0, j; i < len; i = j + 1) {
        for (j = i; j < len && s[j] != '\n'; j++)
            ;
        int k = ht_key(s + i, s + j, &v);
        is[k] = k ? v : 0;
    }
    if (is[3])
        return -1;
    for (int i = 0; i < HDMI_RATES; i++)
        if (hdmi_rates[i].group == is[1] && (hdmi_rates[i].mode == is[2] || !is[1]))
            return i;
    return -1;
}

/* The text with that rate; out has room for len + 160. Returns its length. */
static uint32_t hdmi_rate_put(const char *s, uint32_t len, int rate, char *out)
{
    uint32_t n = 0, v;
    bool ours = false;                          /* the line before was our mark: its "[all]" goes too */
    const char *p;
    for (uint32_t i = 0, j; i < len; i = j + 1) {
        for (j = i; j < len && s[j] != '\n'; j++)
            ;
        bool mark = ht_starts(s + i, s + j, HDMI_MARK, &p);
        if (mark || ht_key(s + i, s + j, &v) || (ours && ht_starts(s + i, s + j, "[all]", &p))) {
            ours = mark;
            continue;
        }
        ours = false;
        for (uint32_t k = i; k < j + (j < len); k++)
            out[n++] = s[k];
    }
    if (rate > 0 && rate < HDMI_RATES)
        n += (uint32_t)ksnprintf(out + n, 160, "%s" HDMI_MARK "\n[all]\nhdmi_group:0=%u\nhdmi_mode:0=%u\nhdmi_group:1=%u\nhdmi_mode:1=%u\n",
                                 n && out[n - 1] != '\n' ? "\n" : "", hdmi_rates[rate].group, hdmi_rates[rate].mode,
                                 hdmi_rates[rate].group, hdmi_rates[rate].mode);     /* without a number it is the first socket's */
    return n;
}
