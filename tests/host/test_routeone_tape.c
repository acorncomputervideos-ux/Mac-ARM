/*
 * Route One's commentator and crowd songs, as they come out of the Sound
 * Manager: the game's own tape_ code (tests/routeone_tape.py cuts it out of
 * routeone.c), the real mixer, and frames that come at uneven times.
 * test_routeone_tape FOLDER OUT: FOLDER has 200.mp3...; OUT gets ID.raw (mono, 44100 Hz).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/memory.h"
#include "toolbox/sound.h"
#define MP3_NO_STRING
#include "media/mp3.c"
#undef Q
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#undef FOUR_CC
#define FOUR_CC(a, b, c, d) 0
#include "apps/vector/player.h"
#include "apps/routeone/voices.gen.h"
static const char *folder;
static Handle GetResource(uint32_t type, int16_t id)
{
    char p[300];
    (void)type;
    snprintf(p, sizeof p, "%s/%d.mp3", folder, id);
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    static uint8_t b[1 << 20];
    int n = (int)fread(b, 1, sizeof b, f);
    fclose(f);
    Handle h = NewHandle(n);
    memcpy(G(rd32(h)), b, (size_t)n);
    return h;
}
#define ReleaseResource DisposeHandle
#define Gn(p, n) G(p)
static void chan_loud(SndChannelPtr c, int v)
{
    SndCommand q = { volumeCmd, 0, (int32_t)((uint32_t)v << 16 | (uint32_t)v) };
    if (c) SndDoImmediate(c, &q);
}
#include "build/tests/routeone_tape.h"
static uint32_t owner(void) { return 7; }
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    uint32_t size = 64u << 20;
    guest_init(calloc(1, size), size);
    SetZone(InitZone(0x1000, size, 64));
    snd_platform.owner = owner, snd_output = true, folder = argv[1];
    int32_t space = FreeMem();
    srand(5);
    for (int k = 0; k < (int)(sizeof v_len / sizeof *v_len + sizeof t_len / sizeof *t_len); k++) {
        int voices = sizeof v_len / sizeof *v_len, song = k >= voices, id = song ? 300 + k - voices : 200 + k, len = song ? t_len[k - voices] : v_len[k];
        struct tape_ *p = song ? &choir : &mic;
        char o[300];
        snprintf(o, sizeof o, "%s/%d.raw", argv[2], id);
        FILE *f = fopen(o, "wb");
        tape_play(p, id, len, 255);
        if (!p->c) { printf("FAIL %d: does not play\n", id); return 1; }
        for (int t = 0; p->c && t < len + 200;) {
            int steps = 1 + (rand() % 9 == 0 ? rand() % 4 : 0);    /* now and then a late frame */
            static int16_t b[2 * 735 * 5];
            snd_mix(b, (uint32_t)(735 * steps));
            for (int i = 0; i < 735 * steps; i++) fwrite(&b[i * 2], 2, 1, f);
            tape_tick(p, 255, steps), t += steps;
        }
        if (p->c) { printf("FAIL %d: never stops\n", id); return 1; }
        fclose(f);
    }
    if (FreeMem() < space - 4096) { printf("FAIL: %d bytes lost\n", (int)(space - FreeMem())); return 1; }
    return 0;
}
