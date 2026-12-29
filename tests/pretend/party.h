#pragma once
/*
 * An IRC server and a few guests inside the program, for looking at Party
 * Line's window in an emulator without a network: a build with
 * -DPARTYLINE_PRETEND, never the one on the card. The Net... calls lead
 * here. The people and what they say are made up.
 */
static char pp_out[8][60000], pp_in[8][3000], pp_nick[8][40];
static int pp_nout[8], pp_at[8], pp_nin[8], pp_step[8], pp_used;
static uint32_t pp_when[8];
static void pp_say(int c, const char *f, ...)
{
    va_list a;
    va_start(a, f);
    kvsnprintf(pp_out[c] + pp_nout[c], sizeof pp_out[c] - (size_t)pp_nout[c] - 3, f, a);
    va_end(a);
    pp_nout[c] += (int)strlen(pp_out[c] + pp_nout[c]);
    pp_out[c][pp_nout[c]++] = '\r', pp_out[c][pp_nout[c]++] = '\n';
}
static bool pp_is(const char *s, const char *w) { while (*w) if (*s++ != *w++) return false; return true; }
static void pp_line(int c, char *l)
{
    const char *me = pp_nick[c];
    if (pp_is(l, "NICK ")) {
        if (me[0])
            pp_say(c, ":%s!me@pi NICK :%s", me, l + 5);
        ksnprintf(pp_nick[c], 40, "%s", l + 5);
    } else if (pp_is(l, "CAP LS"))
        pp_say(c, ":pretend CAP * LS :multi-prefix away-notify server-time");
    else if (pp_is(l, "CAP END")) {
        pp_say(c, ":pretend 001 %s :Welcome to the Harbour network, %s", me, me);
        pp_say(c, ":pretend 005 %s NETWORK=Harbour PREFIX=(ov)@+ CHANTYPES=# CHANMODES=beI,k,l,imnpst ELIST=U MONITOR=100 :are supported", me);
        pp_say(c, ":pretend 372 %s :- Tea is served at four. Be kind to one another.", me);
        pp_say(c, ":pretend 376 %s :End", me);
    } else if (pp_is(l, "MONITOR +")) {
        pp_say(c, ":pretend 730 %s :tilly!t@h,oldcoat!o@h", me);
        pp_say(c, ":pretend 731 %s :heron", me);
    } else if (pp_is(l, "PING"))
        pp_say(c, ":pretend PONG pretend :party-line");
    else if (pp_is(l, "JOIN ")) {
        char *s = l + 5;
        while (*s) {
            char r[64];
            int k = 0;
            while (*s && *s != ',' && *s != ' ' && k < 63)
                r[k++] = *s++;
            r[k] = 0;
            while (*s && *s++ != ',')
                ;
            pp_say(c, ":%s!me@pi JOIN %s", me, r);
            bool pi = pp_is(r, "#model");
            pp_say(c, ":pretend 332 %s %s :%s", me, r, pi ? "Boats, trains and glue \xe2\x80\xa2 this month: \x02lighthouses\x02 \xe2\x80\xa2 pictures at https://example.org/boats" : "Old computers, still going");
            pp_say(c, ":pretend 353 %s = %s :@marsh @tilly +oldcoat +wick %s anchor bramble cobweb dory ember fennel gull hopper isla juniper kestrel lantern moss nettle otter pebble quill rook saffron teasel umber vane willow yarrow", me, r, me);
            pp_say(c, ":pretend 366 %s %s :End", me, r);
            pp_say(c, ":gull!g@h AWAY :Lunch");
            pp_say(c, ":otter!g@h AWAY :Swimming");
            pp_say(c, ":pretend 324 %s %s +nt", me, r);
            if (pi) {
                pp_say(c, ":oldcoat!o@h PRIVMSG %s :Has anybody built the one with the red stripes?", r);
                pp_say(c, ":tilly!t@h PRIVMSG %s :Twice! The second time I read the instructions first. That was better.", r);
                pp_say(c, ":wick!w@h PRIVMSG %s :\001ACTION looks for the tweezers under the sofa again\001", r);
                pp_say(c, ":pebble!p@h QUIT :Dinner");
                pp_say(c, ":marsh!m@h PRIVMSG %s :The lamp really turns, if you use a slow motor. It took me three evenings, a good deal of tea and one very small screwdriver, but from across the room you would think there were a harbour on the shelf.", r);
                pp_say(c, ":tilly!t@h PRIVMSG %s :\0034Red\003, \0032blue\003 and \0033green\003 paint are \x02half price\x02 this week. \x1dHurry\x1d!", r);
                pp_say(c, ":pebble!p@h JOIN %s", r);
                pp_say(c, ":oldcoat!o@h PRIVMSG %s :%s: welcome! What are you building? There are plans at https://example.org/plans and more people in #trains", r, me);
                pp_step[c] = 1, pp_when[c] = TickCount();
            }
        }
    } else if (pp_is(l, "WHOIS ")) {
        pp_say(c, ":pretend 311 %s tilly tilly harbour.example * :Tilly, of the paint shop", me);
        pp_say(c, ":pretend 319 %s tilly :@#model-boats #trains", me);
        pp_say(c, ":pretend 317 %s tilly 130 :idle", me);
        pp_say(c, ":pretend 318 %s tilly :End", me);
    } else if (pp_is(l, "LIST")) {
        static const char *const t[] = { "Boats, trains and glue", "Old computers, still going", "Steam, diesel and the little ones", "Soup of the day: leek", "Say hello", "Crosswords and other torments", "Bread, and what goes on it", "Birds seen from windows" };
        static const char *const r[] = { "#model-boats", "#old-computers", "#trains", "#soup", "#lounge", "#crosswords", "#bread", "#birds" };
        for (int i = 0; i < 60; i++)
            if (i < 8)
                pp_say(c, ":pretend 322 %s %s %d :%s", me, r[i], 260 - i * 27, t[i]);
            else
                pp_say(c, ":pretend 322 %s #room-%d %d :Number %d", me, i, 60 - i, i);
        pp_say(c, ":pretend 323 %s :End", me);
    } else if (pp_is(l, "MODE ") || pp_is(l, "USER") || pp_is(l, "CAP") || pp_is(l, "PRIVMSG") || pp_is(l, "PASS"))
        ;
    else if (pp_is(l, "PART ")) {
        char *e = l + 5;
        while (*e && *e != ' ')
            e++;
        *e = 0;
        pp_say(c, ":%s!me@pi PART %s", me, l + 5);
    } else
        pp_say(c, ":pretend 421 %s :What was that?", me);
}
static int pp_connect(void) { pp_nick[pp_used][0] = 0; pp_nout[pp_used] = pp_at[pp_used] = pp_nin[pp_used] = pp_step[pp_used] = 0; return pp_used < 7 ? pp_used++ : 7; }
static int pp_send(int c, const char *d, int n)
{
    for (int i = 0; i < n; i++) {
        if (d[i] == '\n') {
            pp_in[c][pp_nin[c]] = 0;
            pp_nin[c] = 0;
            pp_line(c, pp_in[c]);
        } else if (d[i] != '\r' && pp_nin[c] < 2999)
            pp_in[c][pp_nin[c]++] = d[i];
    }
    return n;
}
static int pp_receive(int c, char *b, int cap)
{
    if (pp_step[c] == 1 && TickCount() - pp_when[c] > 300) {
        pp_step[c] = 2;
        pp_say(c, ":tilly!t@h PRIVMSG %s :Shall I keep a tin of the red for you?", pp_nick[c]);
    }
    int k = MIN(MIN(cap, 700), pp_nout[c] - pp_at[c]);
    memcpy(b, pp_out[c] + pp_at[c], (size_t)k);
    pp_at[c] += k;
    if (pp_at[c] == pp_nout[c])
        pp_at[c] = pp_nout[c] = 0;
    return k ? k : E_AGAIN;
}
#define NetTLSConnect(h, p) ((void)(h), pp_connect())
#define NetTLSState(c) ((void)(c), 1)
#define NetTLSSend(c, d, n) pp_send(c, d, n)
#define NetTLSReceive(c, b, n) pp_receive(c, b, n)
#define NetTLSClose(c) ((void)(c), 0)
