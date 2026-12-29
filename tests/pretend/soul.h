#pragma once
/*
 * Things to look at in Flipside for a machine with no network: a build with
 * -DFLIPSIDE_PRETEND, never the one on the card. Invented people, invented
 * music; nothing goes anywhere.
 */
#define so_hits (hunts[so_at].l)
static uint32_t pretend_say(const char *s) { return list_room(&so_hits, 300, 1000, 1000000) ? list_say(&so_hits, NULL, 0, (const uint8_t *)s, (int)strlen(s)) : 0; }
static void pretend(void)
{
    static const char *const bands[] = { "Harbour Lights", "The Paper Lanterns", "Kelpie & Co", "Marram Grass" }, *const albums[] = { "Low Water", "Tin Roof Sessions", "North Pier", "Evening Post" },
        *const songs[] = { "Morning Ferry", "Lantern Street", "Rope and Tar", "Nine Greens", "Slack Tide", "The Long Way Home", "Coal Smoke", "Gulls" }, *const who[] = { "saltmarsh", "vinyl_attic", "fife_tapes", "nightbus42", "ottoline" };
    static uint32_t last;
    static int n;
    online = true;
    so_now = TickCount();
    if (so_wanted && so_state != SO_ON) {
        static const char *const kinds[] = { "Indie", "Jazz", "The Tape Corner", "Ambient", "Folk and Fiddles", "Vinyl Lovers", "Dub", "Soundtracks", "Quiet Room", "Scotland" };
        so_state = SO_ON;
        ksnprintf(so_me, sizeof so_me, "%s", prefs.name);
        so_note(N_STATE, 0);
        for (int i = 0; i < 10; i++) {
            ksnprintf(so_listed[i].name, SO_ROOM, "%s", kinds[i]);
            so_listed[i].people = 900 / (i + 1) - i;
        }
        so_nlisted = 10;
        for (int i = 0; i < 4; i++)
            so_befriend(who[i], true), friends[i].state = (uint8_t)(i % 3), friends[i].files = 4000 + i * 777, friends[i].speed = 300000 + i * 90000;
        word_keep("saltmarsh", "Thanks for the ferry songs. Have you the other side of that record?", false, 0);
        word_keep("saltmarsh", "Yes, I'll put it in tonight", true, 0);
        word_keep("teacup", "hello!", false, 0);
        hunt_new("paper lanterns b sides", true);
        so_info.state = 2, so_info.slots = 3, so_info.queue = 12, so_info.open = true;
        ksnprintf(so_info.who, SO_NAME, "saltmarsh");
        ksnprintf(so_info.text, sizeof so_info.text, "Mostly folk, taped off the radio in the eighties. Take what you like, and say hello if you play the fiddle: I am always after tunes.");
    }
    for (int i = 0; i < so_nrooms; i++)
        if (!rooms[i].in && so_state == SO_ON) {
            struct room *r = &rooms[i];
            r->in = true;
            for (int k = 0; k < 5; k++)
                ksnprintf(r->crowd[k].name, SO_NAME, "%s", who[k]), r->crowd[k].state = (uint8_t)(k == 3 ? 1 : 2);
            r->people = 5;
            crowd_sort(r);
            room_say(r, "", "You are in the room.", 2);
            room_say(r, "ottoline", "Has anyone heard the new Marram Grass? It is all played on instruments found on a beach.", 0);
            room_say(r, "fife_tapes", "I was there when they recorded it. The seagulls are real.", 0);
            room_say(r, "nightbus42", "came in.", 2);
            room_say(r, so_me, "I have the first two, if somebody wants them", 1);
            room_say(r, "vinyl_attic", "yes please, and welcome back!", 3);
        }
    if (so_now - last < 20)
        return;
    last = so_now;
    if (so_hunts && so_hits.n < 300 && so_state == SO_ON) {
        int w = n % 5;
        uint32_t name = pretend_say(who[w]);
        hunts[so_at].answers++;
        for (int i = 0; i < 6; i++, n++) {
            char p[200];
            int f = n % 7 == 3 ? 2 : n % 3 == 1;
            ksnprintf(p, sizeof p, "Music\\%s\\%s\\%02d %s.%s", bands[n / 7 % 4], albums[n / 11 % 4], n % 8 + 1, songs[n * 5 % 8], f == 2 ? "exe" : f ? "flac" : "mp3");
            struct found x = { .name = pretend_say(p), .who = name, .size = (f == 1 ? 24000000 : 7000000) + n * 37777 % 3000000, .kbps = f ? 0 : n % 4 ? 320 : 192, .secs = 170 + n * 31 % 200,
                .rate = f == 1 ? 44100 : 0, .bits = f == 1 ? 16 : 0, .open = w % 2 == 0, .queue = w * 9, .speed = 100000 * w, .kind = (uint8_t)kind_of(p) };
            if (list_room(&so_hits, 0, 1000, 1000000))
                so_hits.f[so_hits.n++] = x;
        }
        so_note(N_FOUND, 0);
    }
    for (int i = 0; i < SO_GETS; i++) {
        struct get *g = &gets[i];
        if (g->state == G_WAIT)
            g->state = i % 3 == 2 ? G_ASKED : G_MOVE, g->place = 4;
        if (g->state == G_MOVE) {
            g->speed = 400000 + i * 90000;
            g->sure = g->got = MIN(g->got + g->speed / 3, g->size);
            if (g->got == g->size) {
                g->state = G_DONE;
                g->speed = 0;
                so_note(N_DONE, i);
            }
        }
    }
}
