#pragma once
/*
 * A link opened in the Web Browser: a small page of ours, kept among the
 * preferences, sends it there. (Web Browser 3.1 goes by itself; one before
 * it shows the page, to be clicked.) After app.h.
 */
static bool web_open(const char *program, const char *url)     /* in UTF-8 */
{
    static char x[6000], t[12400];
    char name[64];
    FSSpec s;
    int k = 0;
    for (const char *p = url; *p; p++) {
        if (k > (int)sizeof x - 8)
            return false;
        if (*p == '&')
            memcpy(x + k, "&amp;", 5), k += 5;
        else if ((uint8_t)*p <= 32 || (uint8_t)*p > 126 || *p == '"' || *p == '<' || *p == '>' || *p == '\'' || *p == ';')
            k += ksnprintf(x + k, 4, "%%%02X", (uint8_t)*p);
        else
            x[k++] = *p;
    }
    x[k] = 0;
    const char *pre = (x[0] | 32) == 'w' && (x[1] | 32) == 'w' && (x[2] | 32) == 'w' && x[3] == '.' ? "https://" : "";
    int n = ksnprintf(t, sizeof t, "<title>%s</title><meta http-equiv=\"refresh\" content=\"0;url=%s%s\"><h2><a href=\"%s%s\">Open the link</a></h2>", program, pre, x, pre, x);
    ksnprintf(name, sizeof name, "%s Link.html", program);
    return !app_pref(name, &s) && !app_write(&s, t, n, FOUR_CC('N', 'f', 'W', 'b'), FOUR_CC('T', 'E', 'X', 'T')) && !NFOpenInFinder(&s);
}
