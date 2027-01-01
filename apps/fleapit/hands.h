#pragma once
/*
 * The hands backstage (original code; docs/FLEAPIT.md): what the helpers
 * on the other cores do for a film. Any of them does whatever is wanted
 * next: decode some sound, read a picture, make a piece of one, or paint a
 * strip of it in the window's colours and size. The program itself
 * (film.c, core 0) fills the reel, says what the time is, and shows the
 * painted pictures. Only hands.c, h264.c and aac.c use floating point and
 * NEON, and the program never calls them, except hands_step by way of
 * NFHelpersStart.
 */
#include "apps/fleapit/reel.h"

enum { PCM_CAP = 1 << 17, PCM_KEEP = 1 << 15, WIDEST = 4096 };  /* frames of sound; those kept after they are heard, for a pause */
enum { E_FREE, E_PAINTING, E_DONE, E_ON_SHOW };
struct easel { uint32_t *px; volatile int state; int64_t pts; };
struct hands {
    /* ---- by the program, while nobody is at work ---- */
    struct reel *reel;
    int16_t *pcm;                       /* PCM_CAP frames, two sides */
    struct easel easel[2];
    int ow, oh;                         /* how large it is painted */
    int64_t from;                       /* after a jump: the time to show first */
    volatile int begin;                 /* from there; nought when that is done */
    /* ---- by the program, at any time ---- */
    volatile int hold;                  /* leave off */
    volatile int64_t now;               /* of the film */
    volatile uint32_t heard;            /* frames of sound taken from pcm */
    volatile bool closing;
    /* ---- by the helpers ---- */
    volatile int inside;
    volatile bool ready;                /* set up; w, h and rate are right */
    const char *volatile why;           /* or it can't be done */
    int w, h, aw, ah, rate;             /* rate 0: no sound */
    volatile uint32_t made;             /* frames of sound put in pcm */
    volatile bool sound_over, pictures_over, first;     /* first: the first picture since the jump is painted */
    volatile int late_ms;               /* of the pictures */
    int next_band, bands_done, bands_of;        /* of the picture being painted; next_band >= bands_of: there is none */
    /* ---- memory: a helper asks, the program fetches it ---- */
    volatile size_t need;
    void *volatile got;
    uint8_t *arena;
    size_t arena_n, arena_used;
};
bool hands_step(void *about, int16_t which);
