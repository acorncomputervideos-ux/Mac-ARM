#pragma once
/*
 * The people next door: who is at home, who may come to the fence, what is
 * said there, and what is handed over it (2.0; original code; docs/FENCE.md).
 * No window here: fence.c is that, and the host's tests are another. They
 * have: st_news(neighbour, what), st_open_game(game, note).
 *
 * Nobody who is not a neighbour can do more than knock; to be neighbours
 * both people say yes, with the same three words on both screens; and a
 * neighbour's file or game waits until it is taken.
 */
#include "apps/fence/link.h"
enum { ST_PORT = 5409, ST_NBS = 24, ST_KEPT = 8, ST_LINES = 120, ST_TEXT = 240, ST_LINKS = 12, ST_QUEUE = 12, ST_HOME = 1100, ST_BEACON = 240 };
enum { SAY_HELLO = 1, SAY_YES, SAY_NO, SAY_TALK, SAY_GOT, SAY_TYPING, SAY_OFFER, SAY_TAKE, SAY_REFUSE, SAY_PART, SAY_DONE, SAY_STOP, SAY_PLAY, SAY_PLAYYES, SAY_PLAYNO, SAY_BYE };
enum { LINE_MINE = 1, LINE_GOT = 2, LINE_NOTE = 4 };            /* a note: what happened, not what was said */
enum { NEWS_HOME, NEWS_AWAY, NEWS_TALK, NEWS_KNOCK, NEWS_FRIEND, NEWS_REFUSED, NEWS_OFFER, NEWS_FILE, NEWS_FILE_BAD, NEWS_PLAY, NEWS_PLAYNO, NEWS_GOT };
enum { K_NONE, K_CALLING, K_THEY_ASK, K_I_ASK };                /* wanting to be neighbours: a line being made; they knocked; I did */

struct line { uint32_t when, id; uint8_t flags, pad[3]; char text[ST_TEXT]; };
struct kept_nb { uint8_t key[32]; char name[32]; uint8_t face, pad[3]; };       /* on the card */
struct handed {                         /* a file on its way, out or in */
    int state;                          /* H_ */
    uint32_t id, size[2], done, began;
    OSType type, creator;
    uint16_t flags;
    int16_t ref;
    int fork;
    FSSpec spec, last;                  /* where it is; (coming) its name at the end */
    char name[64];
};
enum { H_NONE, H_OFFERED, H_GOING };
struct nb {
    bool used, known;
    struct kept_nb k;
    /* now */
    uint32_t ip, seen;                  /* when a word of theirs last came */
    uint16_t port;
    int link;                           /* -1: none */
    bool ready;                         /* and both said hello, and both are neighbours */
    uint32_t call_at;
    int knock;
    bool i_said, they_said;             /* yes, the words are the same */
    char words[40];
    uint32_t games, games_ver;          /* a bit for each that they have */
    uint32_t typing;
    struct handed out, in;
    FSSpec queue[ST_QUEUE];
    int queued;
    int play_mine, play_theirs;         /* a game + 1 that I, they, asked for */
    uint32_t play_at;
    struct tw_note note;
    int nline, unread;
    struct line line[ST_LINES];
};
static struct nb nbs[ST_NBS];
static struct lk st_lk[ST_LINKS];
static int8_t st_who[ST_LINKS];         /* whose, or -1 until it is known */
static int st_listen = -1, st_udp = -1;
static char st_name[32];
static uint8_t st_face;
static bool st_hidden;                  /* only neighbours can find this computer */
static uint32_t st_games;               /* those this computer has */
static uint32_t st_beacon_at, st_last_id, st_up_at;
static uint8_t st_refused[8][32];       /* who was sent away since it opened */
static int st_nrefused;
static bool st_changed, st_said;        /* to be kept: the neighbours; the talk */

static void st_news(int n, int what);
static void st_open_game(int game, const struct tw_note *note);
static bool st_fits(uint32_t size);
static bool st_coming(const char *name, struct handed *h);      /* makes the file to write to, and h->last */

static int st_index(const struct nb *b) { return (int)(b - nbs); }
static uint32_t st_id(void)
{
    uint32_t t = NFClockNow();
    st_last_id = t > st_last_id ? t : st_last_id + 1;
    return st_last_id;
}
/* A name that came from somewhere: letters only, and not too many. */
static void st_clean(char *to, int cap, const uint8_t *s, int n)
{
    int k = 0;
    for (int i = 0; i < n && k < cap - 1; i++)
        if (s[i] >= 32 && s[i] != 127)
            to[k++] = (char)s[i];
    while (k && to[k - 1] == ' ')
        k--;
    to[k] = 0;
}
static struct nb *st_find(const uint8_t key[32])
{
    for (int i = 0; i < ST_NBS; i++)
        if (nbs[i].used && !memcmp(nbs[i].k.key, key, 32))
            return &nbs[i];
    return NULL;
}
static int st_kept(void) { int n = 0; for (int i = 0; i < ST_NBS; i++) n += nbs[i].used && nbs[i].known; return n; }
static bool st_home(const struct nb *b) { return b->ready || (b->ip && TickCount() - b->seen < ST_HOME); }
static struct nb *st_add(const uint8_t key[32], const char *name)
{
    struct nb *b = NULL;
    for (int i = 0; i < ST_NBS && !b; i++)
        if (!nbs[i].used)
            b = &nbs[i];
    for (int i = 0; i < ST_NBS && !b; i++)     /* in the place of a stranger who has gone */
        if (!nbs[i].known && !nbs[i].knock && !st_home(&nbs[i]) && nbs[i].link < 0)
            b = &nbs[i];
    if (!b)
        return NULL;
    memset(b, 0, sizeof *b);
    b->used = true, b->link = -1;
    memcpy(b->k.key, key, 32);
    ksnprintf(b->k.name, sizeof b->k.name, "%s", name);
    return b;
}
static struct line *st_line(struct nb *b, int flags, uint32_t id, const char *text)
{
    if (b->nline == ST_LINES)
        memmove(b->line, b->line + 1, (ST_LINES - 1) * sizeof b->line[0]), b->nline--;
    struct line *l = &b->line[b->nline++];
    memset(l, 0, sizeof *l);
    l->when = NFClockNow(), l->id = id, l->flags = (uint8_t)flags;
    ksnprintf(l->text, sizeof l->text, "%s", text);
    st_said = true;
    return l;
}
static bool st_tell(struct nb *b, int kind, const void *d, int n) { return b->link >= 0 && lk_say(&st_lk[b->link], kind, d, n); }

/* ---- files ---- */
static uint8_t st_buf[LK_DATA];
static void st_file_end(struct handed *h, bool coming, bool good)
{
    if (h->state == H_GOING) {
        if (h->ref)
            FSClose(h->ref);
        if (coming && good) {
            FInfo f;
            memset(&f, 0, sizeof f);
            if (!FSpGetFInfo(&h->spec, &f)) {
                f.fdType = h->type, f.fdCreator = h->creator, f.fdFlags = h->flags & 0x2000;    /* whether it has a picture of its own */
                FSpSetFInfo(&h->spec, &f);
            }
            if (FSpRename(&h->spec, h->last.name))
                h->last = h->spec;
        } else if (coming) {
            FSpDelete(&h->spec);
        }
    }
    FSSpec last = h->last;
    memset(h, 0, sizeof *h);
    h->last = last;                     /* (the window can show it) */
}
static void st_offer_next(struct nb *b)
{
    while (b->ready && b->out.state == H_NONE && b->queued) {
        struct handed *h = &b->out;
        FSSpec s = b->queue[0];
        FInfo f;
        int16_t ref;
        int32_t n[2] = { 0, 0 };
        memmove(b->queue, b->queue + 1, (size_t)--b->queued * sizeof s);
        if (FSpGetFInfo(&s, &f))
            continue;
        if (!FSpOpenDF(&s, fsRdPerm, &ref))
            GetEOF(ref, &n[0]), FSClose(ref);
        if (!FSpOpenRF(&s, fsRdPerm, &ref))
            GetEOF(ref, &n[1]), FSClose(ref);
        memset(h, 0, sizeof *h);
        h->spec = s, h->id = st_id(), h->size[0] = (uint32_t)n[0], h->size[1] = (uint32_t)n[1], h->type = f.fdType, h->creator = f.fdCreator, h->flags = f.fdFlags;
        int k = s.name[0] > 62 ? 62 : s.name[0];
        memcpy(h->name, s.name + 1, (size_t)k);
        uint8_t m[22 + 63];
        tw_p32(m, h->id), tw_p32(m + 4, h->size[0]), tw_p32(m + 8, h->size[1]), tw_p32(m + 12, h->type), tw_p32(m + 16, h->creator), m[20] = (uint8_t)(h->flags >> 8), m[21] = (uint8_t)h->flags;
        memcpy(m + 22, h->name, (size_t)k);
        if (st_tell(b, SAY_OFFER, m, 22 + k))
            h->state = H_OFFERED;
    }
}
static bool st_hand(struct nb *b, const FSSpec *s)
{
    if (b->queued == ST_QUEUE)
        return false;
    b->queue[b->queued++] = *s;
    st_offer_next(b);
    return true;
}
static bool st_fork(struct handed *h, int fork, bool write)     /* on to the next part of it: what it holds, then a Mac file's resources */
{
    if (h->ref)
        FSClose(h->ref);
    h->ref = 0, h->fork = fork;
    int8_t how = write ? fsRdWrPerm : fsRdPerm;
    return !(fork ? FSpOpenRF(&h->spec, how, &h->ref) : FSpOpenDF(&h->spec, how, &h->ref));
}
static void st_more(struct nb *b)       /* of the file that is going */
{
    struct handed *h = &b->out;
    for (int i = 0; i < 4 && h->state == H_GOING; i++) {
        struct lk *l = &st_lk[b->link];
        uint32_t all = h->size[0] + h->size[1];
        if (l->ntx > LK_OUT - 2 * (LK_PIECE + 2))
            return;
        if (h->done == all) {
            uint8_t m[4];
            tw_p32(m, h->id);
            if (st_tell(b, SAY_DONE, m, 4)) {
                char t[100];
                ksnprintf(t, sizeof t, "You handed over \xd2%s\xd3", h->name);
                st_file_end(h, false, true), st_line(b, LINE_NOTE | LINE_MINE | LINE_GOT, 0, t), st_news(st_index(b), NEWS_GOT);
            }
            return;
        }
        bool second = h->done >= h->size[0];
        if (second && !h->fork && !st_fork(h, 1, false))
            goto bad;
        int32_t n = (int32_t)MIN((second ? all : h->size[0]) - h->done, (uint32_t)(LK_DATA - 4));
        OSErr e = FSRead(h->ref, &n, st_buf + 4);
        if (n <= 0 || (e && e != eofErr))
            goto bad;
        tw_p32(st_buf, h->id);
        if (!st_tell(b, SAY_PART, st_buf, n + 4)) {
            SetFPos(h->ref, fsFromStart, (int32_t)(h->done - (second ? h->size[0] : 0)));
            return;
        }
        h->done += (uint32_t)n;
    }
    return;
bad:;
    uint8_t m[4];
    tw_p32(m, h->id);
    st_tell(b, SAY_STOP, m, 4);
    st_file_end(h, false, false), st_news(st_index(b), NEWS_FILE_BAD);
}
static void st_take(struct nb *b, bool yes)     /* my answer to their file */
{
    struct handed *h = &b->in;
    uint8_t m[4];
    if (h->state != H_OFFERED)
        return;
    tw_p32(m, h->id);
    if (yes && st_coming(h->name, h) && st_fork(h, 0, true)) {
        h->state = H_GOING, h->began = TickCount();
        if (st_tell(b, SAY_TAKE, m, 4))
            return;
    } else if (yes) {
        st_news(st_index(b), NEWS_FILE_BAD);
    }
    st_tell(b, SAY_REFUSE, m, 4);
    st_file_end(h, true, false);
}
static void st_stop_file(struct nb *b, bool coming)
{
    struct handed *h = coming ? &b->in : &b->out;
    uint8_t m[4];
    if (h->state == H_NONE)
        return;
    tw_p32(m, h->id);
    st_tell(b, SAY_STOP, m, 4);
    st_file_end(h, coming, false);
    st_offer_next(b);
}
static bool st_part(struct nb *b, const uint8_t *p, int n)
{
    struct handed *h = &b->in;
    while (n > 0) {
        bool second = h->done >= h->size[0];
        uint32_t room = (second ? h->size[0] + h->size[1] : h->size[0]) - h->done;
        if (!room)
            return false;               /* more than they said */
        if (second && !h->fork && !st_fork(h, 1, true))
            return false;
        int32_t k = (int32_t)MIN((uint32_t)n, room), was = k;
        if (FSWrite(h->ref, &k, p) || k != was)
            return false;
        h->done += (uint32_t)k, p += k, n -= k;
    }
    return true;
}

/* ---- games ---- */
static void st_ask_game(struct nb *b, int game)
{
    uint8_t m[38];
    memset(&b->note, 0, sizeof b->note);
    if (!b->ready || !NFRandomBytes(b->note.key, 32) || !NFRandomBytes(&b->note.seed, 4))
        return;
    b->note.magic = TW_MAGIC, b->note.version = TW_VERSION, b->note.ip = b->ip;
    m[0] = (uint8_t)game, m[1] = TW_VERSION, tw_p32(m + 2, b->note.seed), memcpy(m + 6, b->note.key, 32);
    if (st_tell(b, SAY_PLAY, m, 38))
        b->play_mine = game + 1, b->play_at = TickCount();
    crypto_wipe(m, sizeof m);
}
static void st_start_game(struct nb *b, int game, int side)
{
    b->note.side = (uint16_t)side, b->note.ip = b->ip;
    ksnprintf(b->note.me, sizeof b->note.me, "%s", st_name), ksnprintf(b->note.them, sizeof b->note.them, "%s", b->k.name);
    st_open_game(game, &b->note);
    crypto_wipe(&b->note, sizeof b->note);
    b->play_mine = b->play_theirs = 0;
}
static void st_answer_game(struct nb *b, bool yes)
{
    int g = b->play_theirs - 1;
    uint8_t m = (uint8_t)g;
    if (g < 0)
        return;
    if (st_tell(b, yes ? SAY_PLAYYES : SAY_PLAYNO, &m, 1) && yes)
        st_start_game(b, g, 1);
    b->play_theirs = 0;
}

/* ---- talk ---- */
static bool st_tell_line(struct nb *b, const struct line *l)
{
    uint8_t m[4 + ST_TEXT];
    int n = (int)strlen(l->text);
    tw_p32(m, l->id), memcpy(m + 4, l->text, (size_t)n);
    return st_tell(b, SAY_TALK, m, n + 4);
}
static void st_talk(struct nb *b, const char *text)     /* if they are out, it waits for them */
{
    struct line *l = st_line(b, LINE_MINE, st_id(), text);
    if (b->ready)
        st_tell_line(b, l);
}

/* ---- lines ---- */
static void st_hello(struct nb *b)
{
    uint8_t m[8 + 32];
    int n = (int)strlen(st_name);
    m[0] = TW_VERSION, m[1] = (uint8_t)(b->known | (b->knock == K_I_ASK || b->knock == K_CALLING) << 1), m[2] = st_face, m[3] = 0, tw_p32(m + 4, st_games);
    memcpy(m + 8, st_name, (size_t)n);
    st_tell(b, SAY_HELLO, m, 8 + n);
}
static void st_hang_up(struct nb *b)
{
    bool was = b->ready;
    if (b->link >= 0) {
        st_who[b->link] = -1;
        lk_close(&st_lk[b->link]);
    }
    b->link = -1, b->ready = false, b->typing = 0;
    st_file_end(&b->in, true, false);
    if (b->out.state != H_NONE) {       /* again when they are back */
        FSSpec s = b->out.spec;
        st_file_end(&b->out, false, false);
        if (b->queued < ST_QUEUE)
            memmove(b->queue + 1, b->queue, (size_t)b->queued++ * sizeof s), b->queue[0] = s;
    }
    b->play_mine = b->play_theirs = 0;
    if (b->knock) {
        int k = b->knock;
        b->knock = K_NONE, b->i_said = b->they_said = false;
        st_news(st_index(b), k == K_THEY_ASK ? NEWS_AWAY : NEWS_REFUSED);
    }
    b->call_at = TickCount() + 180;
    if (was)
        b->seen = TickCount() - ST_HOME, st_news(st_index(b), NEWS_AWAY);
}
static int st_free_link(void)
{
    for (int i = 0; i < ST_LINKS; i++)
        if (st_lk[i].step == LK_OFF)
            return i;
    return -1;
}
static void st_call(struct nb *b)
{
    int i = st_free_link();
    b->call_at = TickCount() + 900;
    if (i < 0 || b->link >= 0 || !b->ip || !lk_call(&st_lk[i], b->ip, b->port, TickCount()))
        return;
    st_who[i] = (int8_t)st_index(b), b->link = i;
}
static void st_knock(struct nb *b)      /* I would like to be neighbours */
{
    if (b->known || b->knock || st_kept() >= ST_KEPT)
        return;
    b->knock = K_CALLING, b->i_said = b->they_said = false;
    if (b->link < 0)
        st_call(b);
    if (b->link < 0)
        b->knock = K_NONE, st_news(st_index(b), NEWS_REFUSED);
}
static void st_ready(struct nb *b)      /* both sides are neighbours, and there is a line */
{
    b->knock = K_NONE, b->i_said = b->they_said = false;
    if (b->ready)
        return;
    b->ready = true;
    st_news(st_index(b), NEWS_HOME);
    for (int i = 0; i < b->nline; i++)
        if ((b->line[i].flags & (LINE_MINE | LINE_GOT)) == LINE_MINE)
            st_tell_line(b, &b->line[i]);
    st_offer_next(b);
}
static void st_maybe_friends(struct nb *b)
{
    if (!b->i_said || !b->they_said)
        return;
    b->known = true, st_changed = true;
    st_line(b, LINE_NOTE, 0, "You are neighbours now");
    st_news(st_index(b), NEWS_FRIEND);
    st_ready(b);
}
static void st_same_words(struct nb *b, bool yes)       /* my answer */
{
    if (!b->knock || b->knock == K_CALLING)
        return;
    yes = yes && st_kept() < ST_KEPT;
    st_tell(b, yes ? SAY_YES : SAY_NO, NULL, 0);
    if (yes) {
        b->i_said = true;
        st_maybe_friends(b);
        return;
    }
    if (b->knock == K_THEY_ASK)
        memcpy(st_refused[st_nrefused++ % 8], b->k.key, 32);
    b->knock = K_NONE, b->i_said = b->they_said = false;
    st_hang_up(b);
}
static void st_forget(struct nb *b)
{
    st_hang_up(b);
    uint32_t ip = b->ip, seen = b->seen;
    uint16_t port = b->port;
    struct kept_nb k = b->k;
    memset(b, 0, sizeof *b);
    b->used = true, b->link = -1, b->k = k, b->ip = ip, b->port = port, b->seen = seen;
    st_changed = st_said = true;
}
static void st_heard(struct nb *b, int kind, const uint8_t *d, int n)
{
    int me = st_index(b);
    struct lk *l = &st_lk[b->link];
    uint32_t id = n >= 4 ? tw_g32(d) : 0;
    b->seen = TickCount();
    if (kind == SAY_HELLO && n >= 8) {
        bool first = !l->words, knows = d[1] & 1, asks = d[1] & 2;
        l->words = 1;
        st_clean(b->k.name, sizeof b->k.name, d + 8, n - 8);
        b->k.face = d[2], b->games = d[0] == TW_VERSION ? tw_g32(d + 4) : 0;
        if (b->known)
            st_changed = true;
        if (first && l->asker == false)
            st_hello(b);
        if (b->known && knows) {
            st_ready(b);
        } else if (b->known || (!asks && b->knock != K_CALLING && b->knock != K_I_ASK)) {
            if (b->known && asks) {     /* they have forgotten, and knock again: I am asked again too */
                b->known = false, st_changed = true;
                goto knocks;
            }
            b->known = false, st_changed = true;
            st_tell(b, SAY_NO, NULL, 0), st_hang_up(b);
        } else {
knocks:
            for (int i = 0; i < 8; i++)
                if (i < st_nrefused && asks && !memcmp(st_refused[i], b->k.key, 32)) {
                    st_tell(b, SAY_NO, NULL, 0), st_hang_up(b);
                    return;
                }
            lk_words(l, b->words, sizeof b->words);
            b->knock = b->knock == K_CALLING ? K_I_ASK : K_THEY_ASK;
            st_news(me, NEWS_KNOCK);
        }
        return;
    }
    if (kind == SAY_NO || kind == SAY_BYE) {
        if (kind == SAY_NO && b->known)
            b->known = false, st_changed = true;
        st_hang_up(b);
        return;
    }
    if (kind == SAY_YES && (b->knock == K_I_ASK || b->knock == K_THEY_ASK)) {
        b->they_said = true;
        st_maybe_friends(b);
        return;
    }
    if (!b->ready)                      /* a stranger says no more than that */
        return;
    switch (kind) {
    case SAY_TALK: {
        if (n < 5)
            return;
        st_tell(b, SAY_GOT, d, 4);
        b->typing = 0;
        for (int i = b->nline - 1; i >= 0; i--)
            if (!(b->line[i].flags & LINE_MINE) && b->line[i].id == id)
                return;                 /* said twice, because the line broke */
        char t[ST_TEXT];
        st_clean(t, sizeof t, d + 4, n - 4);
        st_line(b, 0, id, t);
        b->unread++;
        st_news(me, NEWS_TALK);
        return;
    }
    case SAY_GOT:
        for (int i = 0; i < b->nline; i++)
            if (b->line[i].flags & LINE_MINE && b->line[i].id == id && id)
                b->line[i].flags |= LINE_GOT, st_said = true;
        st_news(me, NEWS_GOT);
        return;
    case SAY_TYPING: b->typing = TickCount(), st_news(me, NEWS_GOT); return;
    case SAY_OFFER: {
        struct handed *h = &b->in;
        if (n < 23 || h->state != H_NONE)
            return;
        memset(h, 0, sizeof *h);
        h->id = id, h->size[0] = tw_g32(d + 4), h->size[1] = tw_g32(d + 8), h->type = tw_g32(d + 12), h->creator = tw_g32(d + 16), h->flags = (uint16_t)(d[20] << 8 | d[21]);
        st_clean(h->name, sizeof h->name, d + 22, n - 22);
        if (h->size[0] > 0x7fff0000u || h->size[1] > 0x00ffffffu || !st_fits(h->size[0] + h->size[1])) {
            st_tell(b, SAY_REFUSE, d, 4);
            memset(h, 0, sizeof *h);
            return;
        }
        h->state = H_OFFERED;
        st_news(me, NEWS_OFFER);
        return;
    }
    case SAY_TAKE:
        if (b->out.state == H_OFFERED && b->out.id == id) {
            b->out.state = H_GOING, b->out.began = TickCount();
            if (!st_fork(&b->out, 0, false))
                st_stop_file(b, false);
        }
        return;
    case SAY_REFUSE:
        if (b->out.state == H_OFFERED && b->out.id == id) {
            char t[100];
            ksnprintf(t, sizeof t, "They didn't take \xd2%s\xd3", b->out.name);
            st_line(b, LINE_NOTE | LINE_MINE | LINE_GOT, 0, t);
            st_file_end(&b->out, false, false), st_offer_next(b), st_news(me, NEWS_GOT);
        }
        return;
    case SAY_PART:
        if (b->in.state == H_GOING && b->in.id == id && !st_part(b, d + 4, n - 4))
            st_stop_file(b, true), st_news(me, NEWS_FILE_BAD);
        return;
    case SAY_DONE:
        if (b->in.state == H_GOING && b->in.id == id) {
            bool good = b->in.done == b->in.size[0] + b->in.size[1];
            char t[100];
            ksnprintf(t, sizeof t, good ? "They handed you \xd2%s\xd3" : "\xd2%s\xd3 did not come whole", b->in.name);
            st_file_end(&b->in, true, good);
            st_line(b, LINE_NOTE, 0, t);
            st_news(me, good ? NEWS_FILE : NEWS_FILE_BAD);
        }
        return;
    case SAY_STOP:
        if (b->in.state != H_NONE && b->in.id == id)
            st_file_end(&b->in, true, false), st_news(me, NEWS_FILE_BAD);
        else if (b->out.state != H_NONE && b->out.id == id)
            st_file_end(&b->out, false, false), st_offer_next(b), st_news(me, NEWS_GOT);
        return;
    case SAY_PLAY:
        if (n < 38 || d[1] != TW_VERSION || d[0] >= 32 || !(st_games >> d[0] & 1)) {
            st_tell(b, SAY_PLAYNO, d, 1);
            return;
        }
        if (b->play_mine && memcmp(lk_me, b->k.key, 32) < 0)
            return;                     /* both asked at once: mine is the one that counts */
        memset(&b->note, 0, sizeof b->note);
        b->note.magic = TW_MAGIC, b->note.version = TW_VERSION, b->note.seed = tw_g32(d + 2), memcpy(b->note.key, d + 6, 32);
        b->play_mine = 0, b->play_theirs = d[0] + 1, b->play_at = TickCount();
        st_news(me, NEWS_PLAY);
        return;
    case SAY_PLAYYES:
        if (n && b->play_mine == d[0] + 1)
            st_start_game(b, d[0], 0);
        return;
    case SAY_PLAYNO:
        if (n && b->play_mine == d[0] + 1)
            b->play_mine = 0, st_news(me, NEWS_PLAYNO);
        return;
    }
}

/* ---- finding one another ---- */
static void st_beacon(uint32_t ip, uint16_t port)
{
    uint8_t m[40 + 32];
    int n = (int)strlen(st_name);
    memcpy(m, "NF2N", 4), m[4] = 1, m[5] = st_face, m[6] = ST_PORT >> 8, m[7] = ST_PORT & 255;
    memcpy(m + 8, lk_me, 32), memcpy(m + 40, st_name, (size_t)n);
    NetUDPSend(st_udp, ip, port, m, 40 + n);
}
static void st_look(void)
{
    uint8_t m[1500];
    uint32_t ip, now = TickCount();
    uint16_t port;
    int n;
    for (int i = 0; i < 16 && (n = NetUDPReceive(st_udp, m, sizeof m, &ip, &port)) > 0; i++) {
        if (n < 41 || n > 71 || memcmp(m, "NF2N\1", 5) || !memcmp(m + 8, lk_me, 32))
            continue;
        char name[32];
        st_clean(name, sizeof name, m + 40, n - 40);
        if (!name[0])
            continue;
        struct nb *b = st_find(m + 8);
        bool fresh = !b || !st_home(b);
        if (!b && !(b = st_add(m + 8, name)))
            continue;
        if (b->link < 0)
            b->ip = ip, b->port = (uint16_t)(m[6] << 8 | m[7]);
        if (!b->known)
            ksnprintf(b->k.name, sizeof b->k.name, "%s", name), b->k.face = m[5];
        b->seen = now;
        if (fresh) {
            if (!st_hidden || b->known)
                st_beacon(ip, ST_PORT);         /* and here am I */
            b->call_at = now;
            st_news(st_index(b), NEWS_GOT);
        }
    }
    if (!st_hidden && now - st_beacon_at > ST_BEACON)
        st_beacon_at = now, st_beacon(0xffffffffu, ST_PORT);
}
static bool st_up(void)                 /* the doors are open */
{
    uint32_t now = TickCount();
    if (st_listen >= 0 && st_udp >= 0)
        return true;
    NetInfo i;
    if (now - st_up_at < 60 || (NetGetInfo(&i), !i.ready))
        return false;
    st_up_at = now;
    if (st_listen < 0)
        st_listen = NetTCPListen(ST_PORT);
    if (st_udp < 0)
        st_udp = NetUDPOpen(ST_PORT);
    st_beacon_at = now - ST_BEACON - 1;
    return st_listen >= 0 && st_udp >= 0;
}
/* This line is open: whose is it? One that came is asked when its first
 * sealed words are here, for only they prove that the key is its own. */
static void st_met(int i)
{
    struct lk *l = &st_lk[i];
    struct nb *b = st_find(l->them);
    if (l->asker) {                     /* somebody else's house: not them */
        if (st_who[i] < 0 || b != &nbs[st_who[i]]) {
            struct nb *was = st_who[i] < 0 ? NULL : &nbs[st_who[i]];
            if (was)
                st_hang_up(was), was->ip = 0;
            else
                lk_end(l);
            return;
        }
        st_hello(b);
        return;
    }
    uint32_t ip = 0;
    uint16_t port;
    NetTCPPeer(l->sock, &ip, &port);
    if (!b && !(b = st_add(l->them, "Somebody"))) {
        lk_end(l);
        return;
    }
    if (b->link >= 0) {                 /* there is one already: the older if it lives, and isn't just being made */
        struct lk *o = &st_lk[b->link];
        if (o->step == LK_OPEN ? TickCount() - o->heard < 400 : memcmp(lk_me, b->k.key, 32) < 0) {
            lk_end(l);
            return;
        }
        int k = b->knock;
        b->knock = K_NONE;
        st_hang_up(b);
        b->knock = k == K_CALLING ? k : K_NONE;
    }
    b->ip = ip, b->port = b->port ? b->port : ST_PORT, b->seen = TickCount();
    st_who[i] = (int8_t)st_index(b), b->link = i;
}
static void st_tick(void)
{
    static uint8_t d[LK_DATA];
    uint32_t now = TickCount();
    if (!st_up())
        return;
    st_look();
    for (int c; (c = NetTCPAccept(st_listen)) >= 0;) {
        int i = st_free_link();
        if (i < 0 || !lk_answer(&st_lk[i], c, now)) {
            if (i < 0)
                NetTCPAbort(c);
            continue;
        }
        st_who[i] = -1;
    }
    for (int i = 0; i < ST_LINKS; i++) {
        struct lk *l = &st_lk[i];
        for (int k = 0; k < 24 && l->step != LK_OFF; k++) {
            int n = 0, was = l->step, kind = lk_hear(l, d, &n, now);
            if (kind < 0) {
                if (st_who[i] >= 0)
                    st_hang_up(&nbs[st_who[i]]);
                else
                    lk_end(l);
                break;
            }
            if (l->step == LK_OPEN && (l->asker ? was != LK_OPEN : kind && st_who[i] < 0)) {
                st_met(i);
                if (l->step != LK_OPEN)
                    break;
            }
            if (!kind)
                break;
            if (st_who[i] >= 0)
                st_heard(&nbs[st_who[i]], kind, d, n);
        }
    }
    now = TickCount();
    for (int i = 0; i < ST_NBS; i++) {
        struct nb *b = &nbs[i];
        if (!b->used)
            continue;
        if (b->known && b->link < 0 && st_home(b) && (int32_t)(now - b->call_at) >= 0 && (memcmp(lk_me, b->k.key, 32) < 0 || now - b->call_at > 600))
            st_call(b);
        if (b->link >= 0 && b->out.state == H_GOING)
            st_more(b);
        if (b->ready && b->out.state == H_NONE && b->queued)
            st_offer_next(b);
        if (b->play_mine && now - b->play_at > 3600)
            b->play_mine = 0, st_news(i, NEWS_PLAYNO);
    }
}
static void st_goodbye(void)
{
    for (int i = 0; i < ST_NBS; i++)
        if (nbs[i].used && nbs[i].link >= 0)
            st_tell(&nbs[i], SAY_BYE, NULL, 0), nbs[i].knock = K_NONE, st_hang_up(&nbs[i]);
}
