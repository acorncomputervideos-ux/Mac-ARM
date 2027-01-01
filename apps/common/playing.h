#pragma once
/* What this program is playing, for the widget on the desktop (Ninefold 2.2;
 * docs/NATIVE.md): call it as often as you like; "" when nothing is. An
 * older Ninefold takes no notice. Original code. */
static void playing_say(const char *title, const char *by)
{
    static char said[130] = "\r";
    char t[130];
    int n = 0;
    for (const char *s = title; *s && n < 63; s++)
        t[n++] = *s;
    t[n++] = '\r';
    for (const char *s = by; title[0] && *s && n < 127; s++)
        t[n++] = *s;
    t[n] = 0;
    if (!strcmp(t, said))
        return;
    memcpy(said, t, sizeof said);
    NFLeaveFor("*Playing", t, n);
}
