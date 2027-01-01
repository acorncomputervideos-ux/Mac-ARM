#pragma once
/*
 * A film's file: what is in it, and its packets in order (original code,
 * from ISO/IEC 14496-12 and -14 for MP4 and MOV, and RFC 8794 and 9559 for
 * Matroska). One reader asks reel_want what to read next and hands it to
 * reel_took, which puts the packets in two queues, pictures and sound;
 * each is emptied by one other (on any core). Times are in millionths of
 * a second.
 */
#include "types.h"

enum { REEL_V, REEL_A };
enum { SOUND_NONE, SOUND_AAC, SOUND_MP3, SOUND_OTHER };         /* other: one the Fleapit hasn't got (r->a_name) */
enum { REEL_ENT = 8192, REEL_KEY = 1, REEL_STEP = 1 << 20 };
struct shot { int64_t at, pts; uint32_t size; uint32_t flags; };
struct packet { uint32_t at, size; int64_t pts; uint32_t flags; };
struct pqueue {
    uint8_t *ring;
    uint32_t cap, w;                    /* where the next goes */
    volatile uint32_t head, tail;       /* of ent: first held, and the one after the last */
    struct packet ent[REEL_ENT];
};
struct reel {
    const char *why;
    char a_name[24];
    int64_t size, length;
    bool mkv, over[2];                  /* over: nothing more is to come */
    int turn;                           /* quarter turns to the right it is to be shown with */
    uint8_t *v_extra, a_extra[64];
    int v_len, a_len, sound, a_rate;
    int w, h, dw, dh;                   /* as it is to be shown, if it says (dw) */
    struct pqueue q[2];
    /* MP4: every packet of both */
    struct shot *shot[2];
    int nshot[2], next[2];
    int64_t lo[2];                      /* being read */
    /* Matroska: read from front to back */
    int64_t clusters, at, scale, cluster_ms;
    int v_num, a_num, strip_n[2];
    uint8_t strip[2][32];
    int64_t a_step, a_delay;
    struct cue { int64_t us, at; } *cue;
    int ncue;
    uint8_t *part;                      /* read, and not yet made sense of */
    int part_n, part_cap;
    int64_t skip;
    bool lost;                          /* looking for the next cluster */
    int64_t from;                       /* after a jump: no packets before the first key picture */
    bool seen_key;
    void *(*grab)(size_t);
};

/* false: why says what is the matter. read: bytes read, all asked for unless the file ends. */
bool reel_open(struct reel *r, int64_t size, int (*read)(int64_t at, void *to, int n), void *(*grab)(size_t));
/* Go to the last whole picture at or before this time. The queues are
 * emptied: nobody may be using them. Nothing asked for before may be given to reel_took. */
void reel_seek(struct reel *r, int64_t us);
/* What to read next: true, and where, how much, and for which. */
bool reel_want(struct reel *r, int which, int64_t *at, int *len);
void reel_took(struct reel *r, int which, int64_t at, const uint8_t *d, int len);
struct packet *reel_packet(struct reel *r, int which);          /* the next, or NULL */
static inline const uint8_t *reel_bytes(struct reel *r, int which, struct packet *p) { return r->q[which].ring + p->at; }
void reel_used(struct reel *r, int which);
