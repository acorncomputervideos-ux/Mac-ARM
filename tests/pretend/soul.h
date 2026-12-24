#pragma once
/*
 * Things to look at in Flipside for a machine with no network: a build with
 * -DFLIPSIDE_PRETEND, never the one on the card. Invented people, invented
 * music; nothing goes anywhere.
 */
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
        so_state = SO_ON;
        so_note(N_STATE, 0);
    }
    if (so_now - last < 20)
        return;
    last = so_now;
    if (so_search_token && so_hits.n < 300 && so_state == SO_ON) {
        int w = n % 5;
        uint32_t name = pretend_say(who[w]);
        so_answers++;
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
