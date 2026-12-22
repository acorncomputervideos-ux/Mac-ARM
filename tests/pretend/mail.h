#pragma once
/*
 * A mail server inside the program, for looking at Letterbox's window in
 * an emulator without a network: a build with -DLETTERBOX_PRETEND, never
 * the one on the card. The Net... calls lead here.
 */
#include "apps/letterbox/mime.h"
static char pm_out[2][200000], pm_in[2][400000];
static int pm_nout[2], pm_at[2], pm_nin[2], pm_box, pm_data;
static struct { int uid, box; const char *flags; char text[20000]; } pm_mail[24];
static int pm_count, pm_app;

static void pm_say(int c, const char *s) { int n = (int)strlen(s); memcpy(pm_out[c] + pm_nout[c], s, (size_t)n + 1); pm_nout[c] += n; }
static void pm_add(int box, const char *flags, const char *from, const char *subject, const char *date, const char *rest)
{
    pm_mail[pm_count].uid = pm_count + 1;
    pm_mail[pm_count].box = box;
    pm_mail[pm_count].flags = flags;
    ksnprintf(pm_mail[pm_count].text, 20000, "From: %s\r\nTo: Sam Porter <sam@example.org>, Kit <kit@example.org>\r\nSubject: %s\r\nDate: %s\r\nMessage-ID: <%d@example.org>\r\n%s", from, subject, date, pm_count + 1, rest);
    pm_count++;
}
static void pm_fill(void)
{
#define P "Content-Type: text/plain; charset=utf-8\r\n\r\n"
    if (pm_count)
        return;
    static const char *const who[] = { "Ada Marsh <ada@example.org>", "\"Harbour Museum\" <news@example.net>", "Jo <jo@example.com>" };
    for (int i = 0; i < 11; i++)
        pm_add(0, "\\Seen", who[i % 3], i % 3 == 1 ? "What's on this month" : i % 3 ? "Lunch?" : "The attic, part two", "Mon, 1 Dec 2025 10:00:00 +0000", P "Words.\r\n");
    pm_add(0, "\\Seen \\Answered", who[2], "Re: Saturday", "Sat, 19 Dec 2026 09:12:00 +0000", P "Yes please. Bring the big umbrella.\r\n\r\n> Shall we walk to the lighthouse?\r\n");
    pm_add(0, "\\Seen \\Flagged", who[0], "The house keys", "Sun, 20 Dec 2026 18:30:00 +0000", P "They are under the blue pot.\r\n");
    pm_add(0, "", who[1], "=?utf-8?Q?Caf=C3=A9_evenings_are_back?=", "Mon, 21 Dec 2026 12:00:00 +0000",
           "Content-Type: text/html; charset=utf-8\r\n\r\n<h1>Caf\xc3\xa9 evenings</h1><p>From January the <b>museum caf\xc3\xa9</b> stays open late.</p><ul><li>Soup and stories, Thursdays<li>Model boats, Fridays</ul>"
           "<p><a href=\"https://example.net/evenings?from=letter&amp;n=12\">Book a table</a> or just turn up.</p><p>\xe2\x80\x9cThe best soup in the harbour\xe2\x80\x9d</p>");
    pm_add(0, "", who[0], "The old computer from the attic", "Tue, 22 Dec 2026 14:05:00 +0000",
           "Content-Type: multipart/mixed; boundary=zz\r\n\r\n--zz\r\n" P
           "Dear Sam,\r\n\r\nYou won't believe what was behind the water tank. A computer, a mouse and two boxes of disks, all with labels in your handwriting. One of them says \xe2\x80\x9cIMPORTANT, DO NOT LOSE\xe2\x80\x9d and I am afraid that nobody has seen it since.\r\n\r\n"
           "I plugged it in. It thought about it for a while, and then it smiled at me.\r\n\r\nThere is a page about how to clean the drives at https://example.org/drives, if you want to have a go. I've put a picture and my list with this.\r\n\r\nLove,\r\nAda\r\n"
           "--zz\r\nContent-Type: image/jpeg; name=\"attic.jpg\"\r\nContent-Transfer-Encoding: base64\r\nContent-Disposition: attachment; filename=\"attic.jpg\"\r\n\r\n/9j/4AAQSkZJRgABAQ==\r\n"
           "--zz\r\nContent-Type: text/plain; name=\"list of disks.txt\"\r\nContent-Disposition: attachment; filename=\"list of disks.txt\"\r\n\r\nOne. Two. Three.\r\n--zz--\r\n");
#undef P
}
static int pm_seq(int i) { int n = 0; for (int k = 0; k <= i; k++) n += pm_mail[k].box == pm_box; return n; }
static void pm_imap(const char *l)
{
    char tag[12], t[600];
    int k = 0;
    while (*l && *l != ' ' && k < 11)
        tag[k++] = *l++;
    tag[k] = 0;
    l++;
    if (ml_begins(l, "CAPABILITY"))
        pm_say(0, "* CAPABILITY IMAP4rev1 MOVE UIDPLUS\r\n");
    else if (ml_begins(l, "LIST"))
        pm_say(0, "* LIST () \"/\" INBOX\r\n* LIST (\\Sent) \"/\" Sent\r\n* LIST (\\Trash) \"/\" Trash\r\n* LIST (\\Drafts) \"/\" Drafts\r\n* LIST () \"/\" Recipes\r\n* LIST (\\Junk) \"/\" Junk\r\n");
    else if (ml_begins(l, "SELECT")) {
        static const char *const box[] = { "INBOX", "Sent", "Trash", "Drafts", "Recipes", "Junk" };
        int n = 0;
        for (int i = 0; i < 6; i++)
            if (ml_begins(l + 8, box[i]))
                pm_box = i;
        for (int i = 0; i < pm_count; i++)
            n += pm_mail[i].box == pm_box;
        ksnprintf(t, sizeof t, "* %d EXISTS\r\n", n);
        pm_say(0, t);
    } else if (ml_begins(l, "FETCH")) {
        for (int i = 0; i < pm_count; i++)
            if (pm_mail[i].box == pm_box) {
                int h = ml_head_end(pm_mail[i].text, (int)strlen(pm_mail[i].text));
                ksnprintf(t, sizeof t, "* %d FETCH (UID %d FLAGS (%s) RFC822.SIZE %d BODY[HEADER.FIELDS (FROM)] {%d}\r\n", pm_seq(i), pm_mail[i].uid, pm_mail[i].flags, (int)strlen(pm_mail[i].text), h);
                pm_say(0, t);
                memcpy(pm_out[0] + pm_nout[0], pm_mail[i].text, (size_t)h);
                pm_nout[0] += h;
                pm_say(0, ")\r\n");
            }
    } else if (ml_begins(l, "UID FETCH") || ml_begins(l, "UID MOVE")) {
        int u = 0;
        const char *p = l + 9;
        while (*p == ' ')
            p++;
        while (*p >= '0' && *p <= '9')
            u = u * 10 + *p++ - '0';
        for (int i = 0; i < pm_count; i++)
            if (pm_mail[i].uid == u) {
                if (ml_begins(l, "UID MOVE")) {
                    ksnprintf(t, sizeof t, "* %d EXPUNGE\r\n", pm_seq(i));
                    pm_mail[i].box = ml_begins(p, " \"Rec") ? 4 : 2;
                    pm_say(0, t);
                } else {
                    ksnprintf(t, sizeof t, "* %d FETCH (UID %d BODY[]<0> {%d}\r\n", pm_seq(i), u, (int)strlen(pm_mail[i].text));
                    pm_say(0, t);
                    pm_say(0, pm_mail[i].text);
                    pm_say(0, ")\r\n");
                }
            }
    } else if (ml_begins(l, "APPEND")) {
        pm_app = 0;
        for (const char *p = l; *p; p++)
            if (*p == '{')
                for (p++; *p >= '0' && *p <= '9'; p++)
                    pm_app = pm_app * 10 + *p - '0';
        pm_app += 2;
        pm_say(0, "+ go on\r\n");
        ksnprintf(pm_mail[23].text, 20, "%s", tag);
        return;
    }
    ksnprintf(t, sizeof t, "%s OK done\r\n", tag);
    pm_say(0, t);
}
static int NetPretendConnect(uint16_t port)
{
    int c = port != 993;
    pm_fill();
    pm_nout[c] = pm_at[c] = pm_nin[c] = pm_data = 0;
    pm_say(c, c ? "220 hello\r\n" : "* OK hello\r\n");
    return c;
}
static int NetPretendSend(int c, const void *d, int n)
{
    memcpy(pm_in[c] + pm_nin[c], d, (size_t)n);
    pm_nin[c] += n;
    for (;;) {
        int e = 0;
        if (!c && pm_app) {
            if (pm_nin[c] < pm_app)
                return n;
            int k = MIN(pm_app - 2, 19999);
            char tag[24], t[60];
            ksnprintf(tag, sizeof tag, "%s", pm_mail[23].text);
            memcpy(pm_mail[pm_count].text, pm_in[c], (size_t)k);
            pm_mail[pm_count].text[k] = 0;
            pm_mail[pm_count].uid = pm_count + 1, pm_mail[pm_count].box = 1, pm_mail[pm_count].flags = "\\Seen", pm_count++;
            pm_nin[c] -= pm_app;
            memmove(pm_in[c], pm_in[c] + pm_app, (size_t)pm_nin[c]);
            pm_app = 0;
            ksnprintf(t, sizeof t, "%s OK kept\r\n", tag);
            pm_say(0, t);
            continue;
        }
        while (e < pm_nin[c] && pm_in[c][e] != '\n')
            e++;
        if (e == pm_nin[c])
            return n;
        pm_in[c][e && pm_in[c][e - 1] == '\r' ? e - 1 : e] = 0;
        const char *l = pm_in[c];
        if (!c)
            pm_imap(l);
        else if (pm_data) {
            if (l[0] == '.' && !l[1])
                pm_data = 0, pm_say(1, "250 queued\r\n");
        } else if (ml_begins(l, "EHLO"))
            pm_say(1, "250-hello\r\n250 AUTH PLAIN\r\n");
        else if (ml_begins(l, "AUTH"))
            pm_say(1, "235 in\r\n");
        else if (ml_begins(l, "DATA"))
            pm_data = 1, pm_say(1, "354 go on\r\n");
        else if (ml_begins(l, "RCPT TO:<nobody"))
            pm_say(1, "550 There is nobody here of that name\r\n");
        else
            pm_say(1, "250 ok\r\n");
        pm_nin[c] -= e + 1;
        memmove(pm_in[c], pm_in[c] + e + 1, (size_t)pm_nin[c]);
    }
}
static int NetPretendReceive(int c, void *b, int cap)
{
    int k = MIN(MIN(cap, 3000), pm_nout[c] - pm_at[c]);
    memcpy(b, pm_out[c] + pm_at[c], (size_t)k);
    pm_at[c] += k;
    if (pm_at[c] == pm_nout[c])
        pm_at[c] = pm_nout[c] = 0;
    return k ? k : E_AGAIN;
}
#define NetTLSConnect(host, port) NetPretendConnect(port)
#define NetTLSState(c) ((void)(c), 1)
#define NetTLSSend(c, d, n) NetPretendSend(c, d, n)
#define NetTLSReceive(c, d, n) NetPretendReceive(c, d, n)
#define NetTLSClose(c) ((void)(c), 0)
#undef NetGetInfo
#define NetGetInfo(i) ((i)->ready = true)
