#pragma once
/*
 * H.264 pictures (original code, written from ITU-T H.264; docs/FLEAPIT.md):
 * Baseline, Main and High, 8 bits, 4:2:0, whole frames (not interlaced).
 *
 * The work is in two parts that go on at the same time on several of the
 * computer's cores. hv_feed reads one picture's bits (one caller at a time);
 * hv_work makes pictures out of what has been read, a row at a time (any
 * number of callers), rows a little behind each other like a staircase.
 */
#include "types.h"

enum { HV_OK, HV_FULL, HV_BAD, HV_NOT };        /* read; come back later; damaged; a kind it can't do (hv_why) */
enum { HV_JOBS = 4, HV_PICS = 30 };
struct hv_pic {
    uint8_t *y, *u, *v;                 /* rows are hv->stride and half of it apart */
    int64_t pts;
    int poc, epoch;                     /* in order of these, for who has no pts */
    volatile int users;                 /* 0: free */
    volatile bool ready, shown;         /* made; no longer wanted for showing */
    bool left_out;                      /* there was no time for it: nothing in it */
    bool ref;
    /* for the pictures after it */
    uint32_t serial;
    int32_t *mv[2];                     /* 16 to a macroblock, y << 16 | x */
    int8_t *ri[2];                      /* 4 to a macroblock, -1: none */
    uint16_t *slice;
    uint32_t (*list)[2][32];            /* each slice's pictures, by serial */
};
struct hv;
struct hv *hv_new(void *(*grab)(size_t));
int  hv_setup(struct hv *h, const uint8_t *avcc, int len);      /* an MP4's 'avcC'; HV_ */
int  hv_feed(struct hv *h, const uint8_t *d, int len, int64_t pts);     /* one picture, as MP4 keeps it */
bool hv_work(struct hv *h);             /* false: nothing to do just now */
bool hv_busy(struct hv *h);             /* some of what was fed has not been made yet */
struct hv_pic *hv_find(struct hv *h, int64_t pts);      /* fed and not shown, or NULL */
struct hv_pic *hv_any(struct hv *h, int i);             /* 0 to HV_PICS - 1, for a look at them */
bool hv_ready(struct hv_pic *p);
void hv_shown(struct hv *h, struct hv_pic *p);
void hv_hurry(struct hv *h, bool late); /* leave out the pictures nothing depends on */
void hv_restart(struct hv *h);          /* before feeding from another place; nobody may be working */
const char *hv_why(struct hv *h);
void hv_size(struct hv *h, int *w, int *ht, int *stride, int *x, int *y, int *aspect_w, int *aspect_h, int *matrix, bool *full);   /* what is seen of a picture, from x, y */
