/*
 * The Doom engine and its Ninefold side (apps/doom/glue.c) on an ordinary
 * computer, with pretend time and pretend keys. `make doom-check` runs it
 * with AddressSanitizer: test_doom_engine WAD FIRST LAST
 * goes to levels FIRST to LAST (counted from 0) by the idclev code, plays
 * each a little at random, saves and loads.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/doom/port.h"

char port_saves[40] = "test ";
extern int gameepisode, gamemap, gametic;
static uint32_t ms, shown, sum;
static int16_t snd[1260 * 2];
static long loud;
void port_show(const uint8_t *px, const uint32_t pal[256])
{
    shown++;
    for (int i = 0; i < 64000; i += 97)
        sum = sum * 31 + pal[px[i]];
}
uint32_t port_ms(void) { return ms; }
void port_sleep(void) { ms += 5; }
void port_poll(void) {}
void port_say(const char *s) { fputs(s, stderr); }
_Noreturn void port_leave(const char *why)
{
    printf("left: %s\n", why ? why : "quit");
    exit(why != NULL);
}

static void run(int tics)
{
    for (int i = 0; i < tics; i++) {
        ms += 29;
        glue_tick();
        glue_sound(snd, 1260);
        for (int k = 0; k < 2520; k++)
            loud += abs(snd[k]);
    }
}
static void key(int k, int ch)
{
    glue_key(true, k, ch);
    glue_key(false, k, 0);
}
static void type(const char *s)
{
    for (; *s; s++) {
        /* letters that walk have the walking key's code, as in doom.c */
        int k = *s == 'w' ? 0xad : *s == 's' ? 0xaf : *s == 'a' ? 0xa0 : *s == 'd' ? 0xa1 : *s == 'e' ? 0xa2 : *s;
        key(glue_playing() ? k : *s, *s);
        run(1);
    }
}

int main(int argc, char **argv)
{
    static const uint8_t keys[] = { 0xad, 0xad, 0xad, 0xac, 0xae, 0xa3, 0xa2, 0xa0, 0xb6 };
    if (argc < 4)
        return 2;
    char *arg[] = { "doom", "-iwad", argv[1], NULL };
    int first = atoi(argv[2]), last = atoi(argv[3]), bad = 0;
    bool two = strstr(argv[1], "2.wad") != NULL;
    srand(1);
    glue_start(3, arg);
    run(70);
    key(27, 27);
    run(4);
    for (int i = 0; i < (two ? 2 : 3); i++) {
        key(13, 13);
        run(12);
    }
    run(60);
    if (!glue_playing()) {
        printf("no game started\n");
        bad++;
    }
    for (int n = first; n <= last; n++) {
        int e = two ? 1 : n / 9 + 1, m = two ? n + 1 : n % 9 + 1;
        char t[32];
        if (two)
            snprintf(t, sizeof t, "idclev%02d", m);
        else
            snprintf(t, sizeof t, "idclev%d%d", e, m);
        type(t);
        run(60);
        if (gameepisode != e || gamemap != m) {
            printf("%s went to %d %d\n", t, gameepisode, gamemap);
            bad++;
        }
        type("iddqd");
        type("idkfa");
        for (int i = 0; i < 40; i++) {
            int k = keys[(unsigned)rand() % sizeof keys];
            glue_key(true, k, 0);
            glue_mouse(rand() & 1, rand() % 200 - 100);
            if (!(rand() % 6)) {
                int w = '1' + rand() % 7;
                key(w, w);
            }
            run(rand() % 14 + 1);
            glue_key(false, k, 0);
        }
        glue_mouse(0, 0);
        if (n == first) {               /* F6 saves (the first time it asks where), F9 loads */
            key(0xc0, 0);
            run(3);
            key(13, 13);
            run(2);
            type("abc");
            key(13, 13);
            run(10);
            key(0xc3, 0);
            run(4);
            type("y");
            run(40);
            if (!glue_playing()) {
                printf("not playing after loading\n");
                bad++;
            }
        }
    }
    printf("%s, levels %d to %d: %d tics, %u pictures, sound %s, %d faults\n", argv[1], first, last, gametic, shown, loud ? "yes" : "NO", bad);
    glue_stop();
    return bad || !loud;
}
