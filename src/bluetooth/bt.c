/*
 * Bluetooth (bt.h). From the top of this file to its end:
 *
 *   the wire      packets to and from the chip ("H4"), commands one at a time
 *   the chip      its patch, its speed, how it is set up
 *   links         searching, names, connecting, pairing, keys
 *   L2CAP         channels over a link
 *   SDP           the little card that says what we are
 *   AVRCP         the buttons on the headset
 *   AVDTP         agreeing how the sound is sent
 *   sound         mixing, coding and sending it in time
 *
 * Everything that comes from the air is checked against its length before
 * it is believed.
 */
#include "bt.h"
#include "sbc.h"
#include "kprintf.h"

struct bt bt;
struct bt_platform bt_platform;

#define SECOND 1000000ull
static uint64_t now(void) { return bt_platform.now(); }
static uint32_t le16(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t be16(const uint8_t *p) { return (uint32_t)(p[0] << 8 | p[1]); }
static uint8_t *w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); return p + 2; }
static bool same(const uint8_t *a, const uint8_t *b) { return !memcmp(a, b, 6); }
static void copy_name(char to[BT_NAME], const uint8_t *s, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; i < n && s[i] && k < BT_NAME - 1; i++)
        if (s[i] >= ' ' && s[i] != 0x7f)
            to[k++] = (char)s[i];
    while (k && ((uint8_t)to[k - 1] & 0xc0) == 0x80 && n > BT_NAME - 1)
        k--;                                    /* do not cut a letter in half */
    to[k] = 0;
}

/* ---- the wire ---- */
enum { H4_COMMAND = 1, H4_ACL = 2, H4_EVENT = 4 };
enum { CMDS = 24, PDUS = 24, PDU = 1040 };

static struct { uint16_t op; uint8_t n, p[255]; } cmds[CMDS];
static int cmd_at, cmd_n, cmd_room;
static uint64_t cmd_sent;

static struct pdu { uint16_t handle, n, done; bool sound; uint8_t p[PDU]; } pdus[PDUS];
static int pdu_at, pdu_n, acl_room, acl_max, acl_size;

static uint8_t in[1100];
static size_t in_n;
static void event(int code, const uint8_t *p, int n);
static void acl(const uint8_t *p, int n);

/* For bt_start, which waits for each answer: */
static int wait_op = -1, wait_status, wait_n;
static uint8_t wait_data[72];

static void push_commands(void)
{
    if (cmd_n && !cmd_room && now() - cmd_sent > 3 * SECOND)
        cmd_room = 1;                           /* an answer went missing: go on */
    while (cmd_n && cmd_room > 0) {
        uint8_t b[4 + 255];
        b[0] = H4_COMMAND;
        w16(b + 1, cmds[cmd_at].op);
        b[3] = cmds[cmd_at].n;
        memcpy(b + 4, cmds[cmd_at].p, cmds[cmd_at].n);
        size_t n = 4u + cmds[cmd_at].n;
        cmd_at = (cmd_at + 1) % CMDS;
        cmd_n--;
        cmd_room--;
        cmd_sent = now();
        bt_platform.send(b, n);
    }
}

static void command(int op, const void *p, int n)
{
    if (cmd_n == CMDS || n > 255) {
        kprintf("bt: command %04x dropped\n", op);
        return;
    }
    int i = (cmd_at + cmd_n++) % CMDS;
    cmds[i].op = (uint16_t)op;
    cmds[i].n = (uint8_t)n;
    memcpy(cmds[i].p, p, (size_t)n);
    push_commands();
}
static void command_addr(int op, const uint8_t a[6]) { command(op, a, 6); }

static void on_air(int handle, int more);        /* packets the chip holds for a link */
static void push_acl(void)
{
    while (pdu_n && acl_room > 0) {
        struct pdu *d = &pdus[pdu_at];
        uint8_t b[5 + PDU];
        int n = MIN(d->n - d->done, acl_size);
        b[0] = H4_ACL;
        w16(b + 1, d->handle | (d->done ? 1u : 2u) << 12);
        w16(b + 3, (uint32_t)n);
        memcpy(b + 5, d->p + d->done, (size_t)n);
        bt_platform.send(b, 5 + (size_t)n);
        acl_room--;
        on_air(d->handle, 1);
        d->done = (uint16_t)(d->done + n);
        if (d->done == d->n) {
            pdu_at = (pdu_at + 1) % PDUS;
            pdu_n--;
        }
    }
}

/* One packet of a channel. Sound may not take the last places. */
static bool send_pdu(int handle, int cid, const uint8_t *p, int n, bool sound)
{
    if (n + 4 > PDU || pdu_n >= (sound ? PDUS / 2 : PDUS))
        return false;
    struct pdu *d = &pdus[(pdu_at + pdu_n++) % PDUS];
    d->handle = (uint16_t)handle;
    d->n = (uint16_t)(n + 4);
    d->done = 0;
    d->sound = sound;
    w16(w16(d->p, (uint32_t)n), (uint32_t)cid);
    memcpy(d->p + 4, p, (size_t)n);
    push_acl();
    return true;
}

static void drop_pdus(int handle)               /* the link is gone */
{
    int n = pdu_n, at = pdu_at, to = pdu_at;
    for (int i = 0; i < n; i++, at = (at + 1) % PDUS)
        if (pdus[at].handle != handle) {
            if (at != to)
                pdus[to] = pdus[at];
            to = (to + 1) % PDUS;
        } else {
            pdu_n--;
        }
}

static void hear(void)
{
    uint8_t b[512];
    size_t n;
    while ((n = bt_platform.receive(b, sizeof b)) > 0)
        for (size_t i = 0; i < n; i++) {
            if (!in_n && b[i] != H4_ACL && b[i] != H4_EVENT)
                continue;                       /* out of step: look for a beginning */
            in[in_n++] = b[i];
            size_t want = in[0] == H4_EVENT ? (in_n < 3 ? 3 : 3u + in[2]) : (in_n < 5 ? 5 : 5u + le16(in + 3));
            if (want > sizeof in) {
                in_n = 0;
                continue;
            }
            if (in_n < want || in_n < 3)
                continue;
            in_n = 0;
            if (in[0] == H4_EVENT)
                event(in[1], in + 3, in[2]);
            else
                acl(in + 1, (int)want - 1);
        }
}

/* ---- the chip ---- */
static bool ask(int op, const void *p, int n, int ms)
{
    wait_op = op, wait_status = -1, wait_n = 0;
    cmd_room = 1;
    command(op, p, n);
    uint64_t end = now() + (uint64_t)ms * 1000;
    while (wait_status < 0 && now() < end) {
        hear();
        if (wait_status < 0)
            bt_platform.sleep(1);
    }
    wait_op = -1;
    return wait_status == 0;
}

static bool fail(const char *why)
{
    ksnprintf(bt.failure, sizeof bt.failure, "%s", why);
    kprintf("bt: %s\n", why);
    bt.news++;
    return false;
}

static void forget_links(void);

void bt_stop(void)
{
    forget_links();
    in_n = 0, cmd_n = 0, pdu_n = 0;
    bt.searching = false;
    bt.nfound = 0;
    bt.state = BT_OFF;
    bt.failure[0] = 0;
    bt.news++;
}

bool bt_start(const uint8_t addr[6], const char *name, uint32_t baud)
{
    bool known = false;
    const uint8_t *patch = NULL;
    size_t n = 0;
    bt_stop();
    for (int i = 0; i < 4 && !known; i++)
        known = ask(0x0c03, "", 0, 500);                        /* Reset */
    if (!known)
        return fail("the Bluetooth chip does not answer");
    if (bt_platform.patch) {
        int version = ask(0x1001, "", 0, 500) && wait_n >= 8 ? (int)le16(wait_data + 6) : 0;
        if (!(patch = bt_platform.patch(version, &n)))
            return fail("the Bluetooth chip's firmware is not on the card");
    }
    if (patch) {                                                /* a list of commands, as it comes */
        if (!ask(0xfc2e, "", 0, 2000))
            return fail("the Bluetooth chip did not take its firmware");
        bt_platform.sleep(50);
        size_t at = 0;
        while (at + 3 <= n) {
            size_t len = patch[at + 2];
            if (at + 3 + len > n)
                return fail("the Bluetooth firmware is damaged");
            if (!ask((int)le16(patch + at), patch + at + 3, (int)len, 2000))
                return fail("the Bluetooth chip refused its firmware");
            at += 3 + len;
        }
        bt_platform.sleep(250);
        bt_platform.speed(115200);                              /* it starts again */
        known = false;
        for (int i = 0; i < 4 && !known; i++)
            known = ask(0x0c03, "", 0, 500);
        if (!known)
            return fail("the Bluetooth chip did not start with its firmware");
        bt_platform.sleep(100);
    }
    if (baud > 115200) {
        uint8_t b[6] = { 0, 0, (uint8_t)baud, (uint8_t)(baud >> 8), (uint8_t)(baud >> 16), (uint8_t)(baud >> 24) };
        if (ask(0xfc18, b, 6, 1000)) {
            bt_platform.speed(baud);
            bt_platform.sleep(10);
            if (!ask(0x0c03, "", 0, 1000))
                return fail("the Bluetooth chip went quiet at full speed");
        }
    }
    if (patch)
        ask(0xfc01, addr, 6, 1000);
    if (ask(0x1009, "", 0, 1000) && wait_n >= 6)                /* its address */
        memcpy(bt.addr, wait_data, 6);
    acl_size = 339, acl_max = 1;
    if (ask(0x1005, "", 0, 1000) && wait_n >= 7) {              /* what it can hold */
        acl_size = MAX(27, MIN((int)le16(wait_data), PDU));
        acl_max = MAX(1, (int)le16(wait_data + 3));
    }
    acl_room = acl_max;
    ask(0x0c01, "\xff\xff\xfb\xff\x07\xf8\xbf\x3d", 8, 1000);   /* which events: pairing's too */
    static uint8_t who[248];
    memset(who, 0, sizeof who);
    for (int i = 0; name[i] && i < 247; i++)
        who[i] = (uint8_t)name[i];
    ask(0x0c13, who, 248, 1000);
    ask(0x0c24, "\x04\x01\x20", 3, 1000);                       /* a desktop computer, with sound */
    if (!ask(0x0c56, "\x01", 1, 1000))
        kprintf("bt: no simple pairing\n");
    ask(0x0c45, "\x02", 1, 1000);                               /* names come with the search */
    ask(0x0c18, "\x00\x20", 2, 1000);                           /* give up calling after 5 s */
    ask(0x080f, "\x05\x00", 2, 1000);                           /* roles may change, sniffing too */
    ask(0x0c1a, "\x02", 1, 1000);                               /* paired things may call us */
    cmd_room = 1;
    bt.failure[0] = 0;
    bt.state = BT_IDLE;
    bt.news++;
    kprintf("bt: ready as %02x:%02x:%02x:%02x:%02x:%02x, %d packets of %d\n",
            bt.addr[5], bt.addr[4], bt.addr[3], bt.addr[2], bt.addr[1], bt.addr[0], acl_max, acl_size);
    return true;
}

/* ---- links ---- */
enum { LINKS = 3, CHANS = 12, MTU_IN = 1000 };
enum { L_FREE, L_CALLING, L_PROVING, L_CODING, L_OPEN };

static struct link {
    int step, handle;
    uint8_t peer[6];
    bool ours, again, closing;          /* we called; the old key was refused, so pair anew; it is to end */
    uint64_t due;                       /* the step has taken too long */
    int unacked, got, want;
    uint8_t pdu[MTU_IN + 4];            /* being put together */
} links[LINKS];

static uint64_t name_due;
static int name_for = -1;
static int why_down;
static bool redial;                     /* call again once the old link is gone */

static void sound_link_open(struct link *l);
static void sound_link_gone(struct link *l);
static void channels_gone(struct link *l);

static struct link *link_by(const uint8_t *a)
{
    for (int i = 0; i < LINKS; i++)
        if (links[i].step != L_FREE && same(links[i].peer, a))
            return &links[i];
    return NULL;
}
static struct link *link_of(int handle)
{
    for (int i = 0; i < LINKS; i++)
        if (links[i].step > L_CALLING && links[i].handle == handle)
            return &links[i];
    return NULL;
}
static void on_air(int handle, int more)
{
    struct link *l = link_of(handle);
    if (l)
        l->unacked = MAX(0, l->unacked + more);
}
static struct link *new_link(const uint8_t *a)
{
    for (int i = 0; i < LINKS; i++)
        if (links[i].step == L_FREE) {
            memset(&links[i], 0, sizeof links[i]);
            memcpy(links[i].peer, a, 6);
            links[i].handle = -1;
            return &links[i];
        }
    return NULL;
}

static struct bt_paired *key_of(const uint8_t *a)
{
    for (int i = 0; i < bt.npaired; i++)
        if (same(bt.paired[i].addr, a))
            return &bt.paired[i];
    return NULL;
}
static const char *name_of(const uint8_t *a)
{
    for (int i = 0; i < bt.nfound; i++)
        if (same(bt.found[i].addr, a) && bt.found[i].name[0])
            return bt.found[i].name;
    struct bt_paired *k = key_of(a);
    return k ? k->name : "";
}
static void keep_key(const uint8_t *a, const uint8_t key[16])
{
    struct bt_paired p;
    memcpy(p.addr, a, 6);
    memcpy(p.key, key, 16);
    ksnprintf(p.name, sizeof p.name, "%s", name_of(a));
    int i = 0;
    while (i < bt.npaired && !same(bt.paired[i].addr, a))
        i++;
    if (i == bt.npaired) {
        if (bt.npaired < BT_PAIRED_MAX)
            bt.npaired++;
        else
            i--;
    }
    for (; i > 0; i--)
        bt.paired[i] = bt.paired[i - 1];
    bt.paired[0] = p;
    bt.paired_changed = true;
    bt.news++;
}
static void lose_key(const uint8_t *a)
{
    for (int i = 0; i < bt.npaired; i++)
        if (same(bt.paired[i].addr, a)) {
            for (bt.npaired--; i < bt.npaired; i++)
                bt.paired[i] = bt.paired[i + 1];
            bt.paired_changed = true;
            bt.news++;
            return;
        }
}

static void hang_up(struct link *l, int why)
{
    l->closing = true;
    if (l->step == L_CALLING && l->handle < 0) {
        command_addr(0x0408, l->peer);                          /* stop calling */
        return;
    }
    uint8_t b[3];
    w16(b, (uint32_t)l->handle);
    b[2] = (uint8_t)why;
    command(0x0406, b, 3);
    l->due = now() + 5 * SECOND;
}

static void prove(struct link *l)
{
    uint8_t b[2];
    w16(b, (uint32_t)l->handle);
    l->step = L_PROVING;
    l->due = now() + 40 * SECOND;
    if (same(l->peer, bt.peer) && !key_of(l->peer)) {
        bt.state = BT_PAIRING;
        bt.news++;
    }
    command(0x0411, b, 2);
}

static void give_up(struct link *l, const char *why)
{
    if (bt.state >= BT_CONNECTING && same(l->peer, bt.peer)) {
        fail(why);
        bt.state = BT_IDLE;
    }
    hang_up(l, 0x13);
}

static const char *reason(int status)
{
    switch (status) {
    case 0x04: case 0x3c: return "it does not answer. Is it on, and near?";
    case 0x05: case 0x06: case 0x18: return "it would not pair. Put it in pairing mode and try again";
    case 0x08: case 0x22: return "the connection was lost";
    case 0x0d: case 0x0e: case 0x0f: case 0x09: return "it is taken by something else";
    case 0x13: case 0x14: case 0x15: return "it ended the connection";
    }
    return "the connection failed";
}

static void link_gone(struct link *l, int status)
{
    if (l->handle >= 0)
        drop_pdus(l->handle);
    acl_room = MIN(acl_max, acl_room + l->unacked);
    sound_link_gone(l);
    channels_gone(l);
    l->step = L_FREE;
    if (redial && same(l->peer, bt.peer)) {
        redial = false;
        bt.state = BT_IDLE;
        bt_connect(bt.peer);
        return;
    }
    if (same(l->peer, bt.peer) && bt.state >= BT_CONNECTING) {
        bool asked = why_down == 0x16;
        bt.state = BT_IDLE;
        bt.news++;
        if (!asked)
            fail(reason(status));
    }
    kprintf("bt: link gone (%02x)\n", status);
}

/* What the search found: `p` has the address, then what the kind of event
 * has; `more` is what the device says of itself. */
static void found(const uint8_t *a, int repetition, const uint8_t *kind, uint32_t clock, int rssi, const uint8_t *more, int n)
{
    int i = 0;
    while (i < bt.nfound && !same(bt.found[i].addr, a))
        i++;
    if (i == BT_FOUND_MAX)
        return;
    struct bt_found *f = &bt.found[i];
    if (i == bt.nfound) {
        memset(f, 0, sizeof *f);
        memcpy(f->addr, a, 6);
        ksnprintf(f->name, sizeof f->name, "%s", name_of(a));
        bt.nfound++;
        bt.news++;
    }
    f->kind = (uint32_t)(kind[0] | kind[1] << 8 | kind[2] << 16);
    f->sound = (f->kind >> 8 & 31) == 4;        /* sound and pictures: headsets, speakers */
    f->repetition = (uint8_t)repetition;
    f->clock = (uint16_t)clock;
    f->rssi = (int8_t)rssi;
    while (n >= 2 && more[0] && more[0] < n) {
        if ((more[1] == 8 || more[1] == 9) && !f->name[0]) {
            copy_name(f->name, more + 2, more[0] - 1u);
            bt.news++;
        }
        n -= more[0] + 1;
        more += more[0] + 1;
    }
}

static void ask_names(void)
{
    if (bt.searching || name_for >= 0 || bt.state != BT_IDLE)
        return;
    for (int i = 0; i < bt.nfound; i++) {
        struct bt_found *f = &bt.found[i];
        if (f->name[0] || f->asked || !f->sound)
            continue;
        uint8_t b[10];
        memcpy(b, f->addr, 6);
        b[6] = f->repetition, b[7] = 0;
        w16(b + 8, f->clock | 0x8000u);
        f->asked = true;
        name_for = i;
        name_due = now() + 8 * SECOND;
        command(0x0419, b, 10);
        return;
    }
}

void bt_search(bool on)
{
    if (bt.state == BT_OFF || on == bt.searching)
        return;
    if (on) {
        bt.nfound = 0;
        name_for = -1;
        command(0x0401, "\x33\x8b\x9e\x08\x00", 5);             /* ten seconds, whoever is there */
    } else {
        command(0x0402, "", 0);
    }
    bt.searching = on;
    bt.news++;
}

void bt_connect(const uint8_t a[6])
{
    if (bt.state == BT_OFF)
        return;
    bt_disconnect();
    bt_search(false);
    bt.failure[0] = 0;
    memmove(bt.peer, a, 6);
    a = bt.peer;
    ksnprintf(bt.peer_name, sizeof bt.peer_name, "%s", name_of(a));
    bt.state = BT_CONNECTING;
    bt.news++;
    why_down = 0;
    struct link *l = link_by(a);
    redial = l && l->closing;
    if (l) {
        l->ours = true;
        if (l->step == L_OPEN && !redial)
            sound_link_open(l);
        return;
    }
    if (!(l = new_link(a))) {
        fail("too many Bluetooth connections");
        bt.state = BT_IDLE;
        return;
    }
    l->step = L_CALLING;
    l->ours = true;
    l->due = now() + 12 * SECOND;
    uint8_t b[13] = { 0 };
    memcpy(b, a, 6);
    w16(b + 6, 0xcc18);                         /* every size of packet */
    b[8] = 1;
    for (int i = 0; i < bt.nfound; i++)
        if (same(bt.found[i].addr, a)) {
            b[8] = bt.found[i].repetition;
            w16(b + 10, bt.found[i].clock | 0x8000u);
        }
    b[12] = 1;
    command(0x0405, b, 13);
}

void bt_disconnect(void)
{
    if (bt.state < BT_CONNECTING)
        return;
    struct link *l = link_by(bt.peer);
    why_down = 0x16;
    redial = false;
    bt.state = BT_IDLE;
    bt.news++;
    if (l) {
        sound_link_gone(l);
        hang_up(l, 0x13);
    }
}

void bt_forget(const uint8_t a[6])
{
    uint8_t copy[6];                            /* (it may be the list's own) */
    memcpy(copy, a, 6);
    if (bt.state >= BT_CONNECTING && same(copy, bt.peer))
        bt_disconnect();
    lose_key(copy);
}

static void event(int code, const uint8_t *p, int n)
{
    struct link *l;
    switch (code) {
    case 0x0e:                                  /* a command is done */
        if (n < 3)
            return;
        cmd_room = p[0];
        if ((int)le16(p + 1) == wait_op) {
            wait_status = n > 3 ? p[3] : 0;
            wait_n = MAX(0, MIN(n - 4, (int)sizeof wait_data));
            memcpy(wait_data, p + 4, (size_t)wait_n);
        }
        break;
    case 0x0f:                                  /* a command is begun, or refused */
        if (n < 4)
            return;
        cmd_room = p[1];
        if ((int)le16(p + 2) == wait_op)
            wait_status = p[0];
        if (p[0]) {
            int op = (int)le16(p + 2);
            kprintf("bt: command %04x refused (%02x)\n", op, p[0]);
            if (op == 0x0401)
                bt.searching = false, bt.news++;
            if (op == 0x0419)
                name_for = -1;
            for (int i = 0; op == 0x0405 && i < LINKS; i++)
                if (links[i].step == L_CALLING) {
                    link_gone(&links[i], p[0]);
                    break;
                }
        }
        break;
    case 0x01:                                  /* the search is over */
        bt.searching = false;
        bt.news++;
        break;
    case 0x02:                                  /* found, without a strength */
        for (int i = 0, k = n ? p[0] : 0; i < k && 1 + 14 * k <= n; i++)
            found(p + 1 + 6 * i, p[1 + 6 * k + i], p + 1 + 9 * k + 3 * i, le16(p + 1 + 12 * k + 2 * i), 0, NULL, 0);
        break;
    case 0x22:                                  /* with one */
        for (int i = 0, k = n ? p[0] : 0; i < k && 1 + 14 * k <= n; i++)
            found(p + 1 + 6 * i, p[1 + 6 * k + i], p + 1 + 8 * k + 3 * i, le16(p + 1 + 11 * k + 2 * i), (int8_t)p[1 + 13 * k + i], NULL, 0);
        break;
    case 0x2f:                                  /* and with what it says of itself */
        if (n >= 15)
            found(p + 1, p[7], p + 9, le16(p + 12), (int8_t)p[14], p + 15, n - 15);
        break;
    case 0x07:                                  /* a name */
        if (n < 7)
            return;
        name_for = -1;
        for (int i = 0; i < bt.nfound && !p[0]; i++)
            if (same(bt.found[i].addr, p + 1))
                copy_name(bt.found[i].name, p + 7, (size_t)(n - 7));
        if (!p[0] && same(p + 1, bt.peer) && !bt.peer_name[0])
            copy_name(bt.peer_name, p + 7, (size_t)(n - 7));
        if (!p[0])
            for (int i = 0; i < bt.npaired; i++)
                if (same(bt.paired[i].addr, p + 1) && !bt.paired[i].name[0]) {
                    copy_name(bt.paired[i].name, p + 7, (size_t)(n - 7));
                    bt.paired_changed = true;
                }
        bt.news++;
        break;
    case 0x04: {                                /* somebody calls */
        if (n < 10)
            return;
        uint8_t b[7];
        memcpy(b, p, 6);
        bool busy = bt.state >= BT_CONNECTING && !same(p, bt.peer);
        if (p[9] != 1 || !key_of(p) || busy || link_by(p) || !(l = new_link(p))) {
            b[6] = busy ? 0x0d : 0x0f;
            command(0x040a, b, 7);
            break;
        }
        l->step = L_CALLING;
        l->due = now() + 12 * SECOND;
        b[6] = 0;                               /* and we lead */
        command(0x0409, b, 7);
        break;
    }
    case 0x03:                                  /* connected, or not */
        if (n < 11 || p[9] != 1)
            return;
        if (!(l = link_by(p + 3)) || l->step != L_CALLING) {
            if (!p[0] && !l) {                  /* one we had given up */
                uint8_t b[3];
                w16(b, le16(p + 1));
                b[2] = 0x13;
                command(0x0406, b, 3);
            }
            break;
        }
        if (p[0]) {
            link_gone(l, p[0]);
            break;
        }
        l->handle = (int)(le16(p + 1) & 0xfff);
        l->step = L_PROVING;
        l->due = now() + 40 * SECOND;
        if (l->ours && !(bt.state >= BT_CONNECTING && same(l->peer, bt.peer)))
            hang_up(l, 0x13);                   /* not wanted any more */
        else if (l->ours)
            prove(l);
        else                                    /* it called us: let it begin, and see to it if it does not */
            l->due = now() + 2 * SECOND;
        break;
    case 0x05:                                  /* disconnected */
        if (n >= 4 && !p[0] && (l = link_of((int)(le16(p + 1) & 0xfff))))
            link_gone(l, p[3]);
        break;
    case 0x17: {                                /* the key? */
        if (n < 6)
            return;
        struct bt_paired *k = key_of(p);
        l = link_by(p);
        if (k && !(l && l->again)) {
            uint8_t b[22];
            memcpy(b, p, 6);
            memcpy(b + 6, k->key, 16);
            command(0x040b, b, 22);
        } else {
            command_addr(0x040c, p);
        }
        break;
    }
    case 0x16: {                                /* a number, for things from before 2007: theirs is always this */
        if (n < 6)
            return;
        uint8_t b[23] = { 0 };
        memcpy(b, p, 6);
        b[6] = 4;
        memcpy(b + 7, "0000", 4);
        if (bt.state >= BT_CONNECTING && same(p, bt.peer))
            command(0x040d, b, 23);
        else
            command_addr(0x040e, p);
        break;
    }
    case 0x31: {                                /* what can you show? Nothing: a headset cannot either */
        if (n < 6)
            return;
        uint8_t b[9];
        memcpy(b, p, 6);
        l = link_by(p);
        if (l && bt.state >= BT_CONNECTING && same(p, bt.peer)) {
            b[6] = 3, b[7] = 0, b[8] = 4;       /* no screen or keys; keep the key */
            command(0x042b, b, 9);
        } else {                                /* nobody asked for this one */
            b[6] = 0x18;
            command(0x0434, b, 7);
        }
        break;
    }
    case 0x33:                                  /* the same number? */
        if (n >= 6)
            command_addr(same(p, bt.peer) && bt.state >= BT_CONNECTING ? 0x042c : 0x042d, p);
        break;
    case 0x34:                                  /* type a number: not here */
        if (n >= 6)
            command_addr(0x042f, p);
        break;
    case 0x18:                                  /* the new key */
        if (n >= 23)
            keep_key(p, p + 6);
        break;
    case 0x06:                                  /* proved, or not */
        if (n < 3 || !(l = link_of((int)(le16(p + 1) & 0xfff))))
            return;
        if (!p[0]) {
            uint8_t b[3];
            w16(b, (uint32_t)l->handle);
            b[2] = 1;
            l->step = L_CODING;
            l->due = now() + 10 * SECOND;
            command(0x0413, b, 3);
        } else if ((p[0] == 0x06 || p[0] == 0x05) && !l->again && key_of(l->peer) && l->ours) {
            l->again = true;                    /* it has forgotten us */
            prove(l);
            if (same(l->peer, bt.peer))
                bt.state = BT_PAIRING, bt.news++;
        } else {
            give_up(l, reason(p[0] == 0x05 || p[0] == 0x06 ? 0x05 : p[0]));
        }
        break;
    case 0x08: case 0x30:                       /* in code */
        if (code == 0x30 || n < 4 || !(l = link_of((int)(le16(p + 1) & 0xfff))))
            return;
        if (p[0] || !p[3]) {
            give_up(l, "it would not use a private connection");
            break;
        }
        if (l->step == L_OPEN)
            break;
        l->step = L_OPEN;
        l->due = 0;
        l->again = false;
        if (l->ours) {
            sound_link_open(l);
        } else if (bt.state < BT_CONNECTING) {  /* it came back by itself */
            memcpy(bt.peer, l->peer, 6);
            ksnprintf(bt.peer_name, sizeof bt.peer_name, "%s", name_of(l->peer));
            bt.failure[0] = 0;
            bt.state = BT_OPENING;
            why_down = 0;
            bt.news++;
            sound_link_open(l);
        } else if (same(l->peer, bt.peer)) {
            sound_link_open(l);
        }
        break;
    case 0x13:                                  /* packets have gone out */
        for (int i = 0; n >= 1 && i < p[0] && 1 + 4 * (i + 1) <= n; i++)
            acl_room += (int)le16(p + 3 + 4 * i), on_air((int)(le16(p + 1 + 4 * i) & 0xfff), -(int)le16(p + 3 + 4 * i));
        acl_room = MIN(acl_room, acl_max);
        push_acl();
        break;
    }
    push_commands();
}

/* ---- L2CAP ---- */
enum { PSM_SDP = 1, PSM_AVCTP = 0x17, PSM_AVDTP = 0x19 };
static struct chan {
    struct link *link;                  /* NULL: free */
    int psm, theirs, mtu;
    bool connected, told, heard, open;  /* our settings accepted; theirs too */
    uint8_t id;
} chans[CHANS];
#define CID(c) (0x40 + (int)((c) - chans))
static uint8_t sig_id;

static void chan_open(struct chan *c);
static void chan_gone(struct chan *c);
static void sdp(struct chan *c, const uint8_t *p, int n);
static void avctp(struct chan *c, const uint8_t *p, int n);
static void avdtp(struct chan *c, const uint8_t *p, int n);

static void signal(struct link *l, int code, int id, const uint8_t *p, int n)
{
    uint8_t b[64];
    b[0] = (uint8_t)code, b[1] = (uint8_t)id;
    w16(b + 2, (uint32_t)n);
    memcpy(b + 4, p, (size_t)n);
    send_pdu(l->handle, 1, b, n + 4, false);
}
static uint8_t next_id(void) { return sig_id = (uint8_t)(sig_id == 255 ? 1 : sig_id + 1); }
static bool chan_send(struct chan *c, const uint8_t *p, int n) { return c && c->open && send_pdu(c->link->handle, c->theirs, p, n, false); }

static struct chan *new_chan(struct link *l, int psm)
{
    for (int i = 0; i < CHANS; i++)
        if (!chans[i].link) {
            chans[i] = (struct chan){ .link = l, .psm = psm, .mtu = 672 };
            return &chans[i];
        }
    return NULL;
}
static void configure(struct chan *c)
{
    uint8_t b[8];
    w16(w16(w16(w16(b, (uint32_t)c->theirs), 0), 0x0201), MTU_IN);      /* how long a packet we take */
    signal(c->link, 4, next_id(), b, 8);
}
static struct chan *call(struct link *l, int psm)
{
    struct chan *c = new_chan(l, psm);
    if (!c)
        return NULL;
    uint8_t b[4];
    w16(w16(b, (uint32_t)psm), (uint32_t)CID(c));
    c->id = next_id();
    signal(l, 2, c->id, b, 4);
    return c;
}
static void close_chan(struct chan *c)
{
    uint8_t b[4];
    w16(w16(b, (uint32_t)c->theirs), (uint32_t)CID(c));
    signal(c->link, 6, next_id(), b, 4);
}
static struct chan *chan_of(struct link *l, uint32_t cid)
{
    if (cid < 0x40 || cid >= 0x40 + CHANS || chans[cid - 0x40].link != l)
        return NULL;
    return &chans[cid - 0x40];
}
static void free_chan(struct chan *c)
{
    chan_gone(c);
    c->link = NULL;
}
static void channels_gone(struct link *l)
{
    for (int i = 0; i < CHANS; i++)
        if (chans[i].link == l)
            free_chan(&chans[i]);
}
static void maybe_open(struct chan *c)
{
    if (c->told && c->heard && !c->open) {
        c->open = true;
        chan_open(c);
    }
}

static void signalled(struct link *l, int code, int id, const uint8_t *p, int n)
{
    uint8_t b[32];
    struct chan *c;
    switch (code) {
    case 2: {                                   /* a channel, please */
        if (n < 4)
            break;
        int psm = (int)le16(p);
        bool known = psm == PSM_SDP || ((psm == PSM_AVCTP || psm == PSM_AVDTP) && l->step == L_OPEN);
        c = known ? new_chan(l, psm) : NULL;
        w16(w16(w16(w16(b, c ? (uint32_t)CID(c) : 0), le16(p + 2)), c ? 0 : known ? 4 : psm == PSM_AVDTP || psm == PSM_AVCTP ? 3 : 2), 0);
        signal(l, 3, id, b, 8);
        if (c) {
            c->theirs = (int)le16(p + 2);
            c->connected = true;
            configure(c);
        }
        break;
    }
    case 3:                                     /* ours is given */
        if (n < 8 || !(c = chan_of(l, le16(p + 2))) || c->connected)
            break;
        if (le16(p + 4) == 1)                   /* in a moment */
            break;
        if (le16(p + 4)) {
            kprintf("bt: channel %02x refused (%u)\n", c->psm, le16(p + 4));
            free_chan(c);
            break;
        }
        c->theirs = (int)le16(p);
        c->connected = true;
        configure(c);
        break;
    case 4: {                                   /* their settings */
        if (n < 4 || !(c = chan_of(l, le16(p))))
            break;
        int out = 6;
        uint32_t result = 0;
        w16(w16(w16(b, (uint32_t)c->theirs), 0), 0);
        for (int i = 4; i + 2 <= n && i + 2 + p[i + 1] <= n; i += 2 + p[i + 1]) {
            int type = p[i] & 0x7f, len = p[i + 1];
            if (type == 1 && len == 2) {
                c->mtu = MAX(48, (int)le16(p + i + 2));
            } else if (type == 4 && len == 9) {
                if (p[i + 2]) {                 /* only the plain way */
                    result = 1;
                    memset(b + 6, 0, 11);
                    b[6] = 4, b[7] = 9;
                    out = 17;
                }
            } else if (type > 7 && !(p[i] & 0x80)) {
                result = 3;
            }
        }
        w16(b + 4, result);
        if (le16(p + 2) & 1)                    /* more to come */
            w16(b + 2, 1);
        signal(l, 5, id, b, out);
        if (!result && !(le16(p + 2) & 1)) {
            c->heard = true;
            maybe_open(c);
        }
        break;
    }
    case 5:                                     /* ours are accepted */
        if (n < 6 || !(c = chan_of(l, le16(p))))
            break;
        if (le16(p + 4) == 0) {
            c->told = true;
            maybe_open(c);
        } else if (le16(p + 4) != 4) {
            close_chan(c);
            free_chan(c);
        }
        break;
    case 6:                                     /* a channel is over */
        if (n < 4)
            break;
        memcpy(b, p, 4);
        if ((c = chan_of(l, le16(p)))) {
            signal(l, 7, id, b, 4);
            free_chan(c);
        } else {
            uint8_t no[6];
            w16(no, 2);
            memcpy(no + 2, p, 4);
            signal(l, 1, id, no, 6);
        }
        break;
    case 8:
        signal(l, 9, id, p, MIN(n, 40));
        break;
    case 10: {                                  /* what else can you do? Nothing */
        if (n < 2)
            break;
        uint32_t what = le16(p);
        memset(b, 0, sizeof b);
        w16(w16(b, what), what == 2 || what == 3 ? 0 : 1);
        if (what == 3)
            b[4] = 2;                           /* this very channel */
        signal(l, 11, id, b, what == 2 ? 8 : what == 3 ? 12 : 4);
        break;
    }
    case 1: case 7: case 9: case 11:
        break;
    default:
        signal(l, 1, id, (const uint8_t *)"\0", 2);
    }
}

static void pdu_in(struct link *l, const uint8_t *p, int n)
{
    uint32_t cid = le16(p + 2);
    p += 4, n -= 4;
    if (cid == 1) {
        while (n >= 4 && (int)le16(p + 2) <= n - 4) {
            int len = (int)le16(p + 2);
            signalled(l, p[0], p[1], p + 4, len);
            p += 4 + len, n -= 4 + len;
        }
        return;
    }
    struct chan *c = chan_of(l, cid);
    if (!c || !c->open || n < 1)
        return;
    if (c->psm == PSM_SDP)
        sdp(c, p, n);
    else if (c->psm == PSM_AVCTP)
        avctp(c, p, n);
    else
        avdtp(c, p, n);
}

static void acl(const uint8_t *p, int n)
{
    if (n < 4)
        return;
    uint32_t h = le16(p);
    struct link *l = link_of((int)(h & 0xfff));
    p += 4, n -= 4;
    if (!l)
        return;
    if ((h >> 12 & 3) != 1) {                   /* a beginning */
        l->got = 0;
        l->want = n >= 2 ? (int)le16(p) + 4 : 0;
        if (n < 4 || l->want > (int)sizeof l->pdu || n > l->want) {
            l->want = 0;
            return;
        }
    }
    if (!l->want || l->got + n > l->want) {
        l->want = 0;
        return;
    }
    memcpy(l->pdu + l->got, p, (size_t)n);
    l->got += n;
    if (l->got == l->want) {
        l->want = 0;
        pdu_in(l, l->pdu, l->got);
    }
}

/* ---- SDP: what we are ----
 * Two cards: a source of sound (A2DP 1.3), and a player whose buttons may be
 * pressed from afar (AVRCP 1.0). Whatever is asked, both are given. */
static const uint8_t card_source[] = {
    0x35, 50,
    0x09, 0, 0, 0x0a, 0, 1, 0, 1,                                               /* its number */
    0x09, 0, 1, 0x35, 3, 0x19, 0x11, 0x0a,                                      /* AudioSource */
    0x09, 0, 4, 0x35, 16, 0x35, 6, 0x19, 1, 0, 0x09, 0, 0x19, 0x35, 6, 0x19, 0, 0x19, 0x09, 1, 3,    /* over L2CAP and AVDTP 1.3 */
    0x09, 0, 9, 0x35, 8, 0x35, 6, 0x19, 0x11, 0x0d, 0x09, 1, 3,                 /* A2DP 1.3 */
};
static const uint8_t card_buttons[] = {
    0x35, 50,
    0x09, 0, 0, 0x0a, 0, 1, 0, 2,
    0x09, 0, 1, 0x35, 3, 0x19, 0x11, 0x0c,                                      /* a player with buttons */
    0x09, 0, 4, 0x35, 16, 0x35, 6, 0x19, 1, 0, 0x09, 0, 0x17, 0x35, 6, 0x19, 0, 0x17, 0x09, 1, 0,
    0x09, 0, 9, 0x35, 8, 0x35, 6, 0x19, 0x11, 0x0e, 0x09, 1, 0,
};
_Static_assert(sizeof card_source == 52 && sizeof card_buttons == 52, "a card's length");

static void sdp(struct chan *c, const uint8_t *p, int n)
{
    if (n < 5)
        return;
    uint8_t out[160] = { 0 };
    int id = p[0], k = 5;
    memcpy(out + 1, p + 1, 2);
    /* does the search name one of ours? A search without a name is not one */
    bool src = false, but = false;
    for (int i = 5; i + 2 <= n; i++) {
        uint32_t u = be16(p + i);
        src |= u == 0x110a || u == 0x0100 || u == 0x0019 || u == 0x110d;
        but |= u == 0x110c || u == 0x0100 || u == 0x0017 || u == 0x110e;
    }
    if (id == 2) {                              /* which cards? */
        int cards = src + but;
        out[0] = 3;
        out[k++] = 0, out[k++] = (uint8_t)cards, out[k++] = 0, out[k++] = (uint8_t)cards;
        for (int i = 0; i < 2; i++)
            if (i ? but : src)
                out[k++] = 0, out[k++] = 1, out[k++] = 0, out[k++] = (uint8_t)(1 + i);
        out[k++] = 0;
    } else if (id == 4 && n >= 11) {            /* a card */
        const uint8_t *card = p[8] == 2 ? card_buttons : card_source;
        out[0] = 5;
        out[k++] = 0, out[k++] = 52;
        memcpy(out + k, card, 52);
        k += 52;
        out[k++] = 0;
    } else if (id == 6) {                       /* the cards about something */
        int bytes = 2 + 52 * (src + but);
        out[0] = 7;
        out[k++] = 0, out[k++] = (uint8_t)bytes;
        out[k++] = 0x35, out[k++] = (uint8_t)(bytes - 2);
        if (src)
            memcpy(out + k, card_source, 52), k += 52;
        if (but)
            memcpy(out + k, card_buttons, 52), k += 52;
        out[k++] = 0;
    } else {
        out[0] = 1;
        out[k++] = 0, out[k++] = 3;
    }
    out[4] = (uint8_t)(k - 5);
    if (k > c->mtu) {                           /* (nobody's is so small; say so rather than cut it) */
        out[0] = 1, out[4] = 2, out[5] = 0, out[6] = 6;
        k = 7;
    }
    chan_send(c, out, k);
}

/* ---- AVRCP: the buttons ---- */
static void avctp(struct chan *c, const uint8_t *p, int n)
{
    if (n < 3 || p[0] & 0x0e)                   /* an answer, or in pieces: not for us */
        return;
    uint8_t out[32];
    if (be16(p + 1) != 0x110e) {
        out[0] = (uint8_t)(p[0] | 3), out[1] = p[1], out[2] = p[2];
        chan_send(c, out, 3);
        return;
    }
    if (n < 6)
        return;
    int op = p[5], len = MIN(n, (int)sizeof out);
    memcpy(out, p, (size_t)len);
    out[0] |= 2;
    out[3] = 8;                                 /* not here */
    if (op == 0x7c && n >= 8) {                 /* a button */
        out[3] = 9;
        if (!(p[6] & 0x80) && bt_platform.button && bt.state >= BT_READY)
            bt_platform.button(p[6] & 0x7f);
    } else if (op == 0x30) {                    /* who are you: a panel */
        out[3] = 0x0c;
        memcpy(out + 6, "\x07\x48\xff\xff\xff", 5);
        len = 11;
    } else if (op == 0x31) {
        out[3] = 0x0c;
        memcpy(out + 6, "\x07\x48\xff\xff\xff", 5);
        len = 11;
    }
    chan_send(c, out, len);
}

/* ---- AVDTP: agreeing about sound ---- */
enum { DISCOVER = 1, CAPABILITIES, SET, GET, CHANGE, OPEN, START, CLOSE, SUSPEND, ABORT, ALL_CAPABILITIES = 0x0c, DELAY = 0x0d };
enum { S_NONE, S_CALLING, S_LISTENING, S_ASKED, S_SET, S_OPENED, S_WAITS, S_STARTING, S_STREAM, S_STOPPING };
static struct {
    struct link *link;
    struct chan *talk, *media;
    int step, label, asked;             /* the question that has no answer yet */
    uint8_t ends[16];                   /* theirs that take sound */
    int nends, at, theirs;
    uint8_t choice[4];                  /* the agreed way */
    int pool, per_packet;
    uint64_t due, begun;
} a2;
static struct sbc sbc;

static void question(int what, const uint8_t *p, int n)
{
    uint8_t b[24];
    a2.label = (a2.label + 1) & 15;
    a2.asked = what;
    a2.due = now() + 8 * SECOND;
    b[0] = (uint8_t)(a2.label << 4), b[1] = (uint8_t)what;
    memcpy(b + 2, p, (size_t)n);
    chan_send(a2.talk, b, n + 2);
}
static void question_end(int what) { uint8_t e = (uint8_t)(a2.theirs << 2); question(what, &e, 1); }
static void answer(struct chan *c, const uint8_t *q, bool yes, const uint8_t *p, int n)
{
    uint8_t b[32];
    b[0] = (uint8_t)((q[0] & 0xf0) | (yes ? 2 : 3)), b[1] = q[1] & 0x3f;
    memcpy(b + 2, p, (size_t)n);
    chan_send(c, b, n + 2);
}

static void no_sound(const char *why)
{
    if (a2.link)
        give_up(a2.link, why);
}

static void sound_link_open(struct link *l)
{
    if (a2.link == l && a2.step != S_NONE)
        return;
    memset(&a2, 0, sizeof a2);
    a2.link = l;
    bt.state = BT_OPENING;
    bt.news++;
    a2.due = now() + 8 * SECOND;
    for (int i = 0; i < CHANS; i++)             /* it may have been quicker */
        if (chans[i].link == l && chans[i].psm == PSM_AVDTP)
            a2.talk = &chans[i];
    if (l->ours && !a2.talk) {
        a2.step = S_CALLING;
        a2.talk = call(l, PSM_AVDTP);
    } else {                                    /* it called: a moment, for it to begin */
        a2.step = S_LISTENING;
        a2.due = now() + 3 * SECOND / 2;
    }
}
static void sound_link_gone(struct link *l)
{
    if (a2.link == l)
        memset(&a2, 0, sizeof a2);
}

static void next_end(void)
{
    if (a2.at >= a2.nends) {
        no_sound("it does not play music sent by Bluetooth");
        return;
    }
    a2.theirs = a2.ends[a2.at++];
    question_end(CAPABILITIES);
}

static void ready(void)                         /* the channel for sound is there */
{
    int room = MIN(a2.media->mtu, PDU - 4) - 13;
    a2.per_packet = MAX(1, MIN(15, room / SBC_FRAME(a2.pool)));
    while (a2.pool > 10 && SBC_FRAME(a2.pool) > room)
        a2.pool--;
    a2.step = S_WAITS;
    a2.due = 0;
    sbc_start(&sbc);
    bt.state = BT_READY;
    bt.news++;
    struct bt_paired *k = key_of(a2.link->peer);
    if (k) {                                    /* the latest used goes first */
        uint8_t key[16];
        memcpy(key, k->key, 16);
        if (k != bt.paired)
            keep_key(a2.link->peer, key);
    }
    kprintf("bt: \"%s\" is ready for sound (quality %d, %d frames a packet)\n", bt.peer_name, a2.pool, a2.per_packet);
}

static void chan_open(struct chan *c)
{
    if (c->psm != PSM_AVDTP || c->link != a2.link) {
        if (c->psm == PSM_AVDTP && !a2.link)    /* before the link was in code: kept */
            return;
        return;
    }
    if (!a2.talk || a2.talk == c) {
        a2.talk = c;
        if (a2.step == S_CALLING) {
            a2.step = S_ASKED;
            question(DISCOVER, (const uint8_t *)"", 0);
        }
    } else if (!a2.media || a2.media == c) {
        a2.media = c;
        if (a2.step == S_OPENED)
            ready();
    }
}
static void chan_gone(struct chan *c)
{
    if (!a2.link || c->link != a2.link)
        return;
    if (c == a2.media) {
        a2.media = NULL;
        if (a2.step >= S_OPENED)
            a2.step = S_LISTENING, a2.due = now() + 2 * SECOND;
        if (bt.state >= BT_READY)
            bt.state = BT_OPENING, bt.news++;
    } else if (c == a2.talk) {
        a2.talk = NULL;
        if (a2.step != S_NONE)
            no_sound("it does not play music sent by Bluetooth");
    }
}

/* Is that how we send sound? If so, note it. */
static bool agreed(const uint8_t *p, int n)
{
    for (; n >= 2 && p[1] + 2 <= n; n -= p[1] + 2, p += p[1] + 2)
        if (p[0] == 7 && p[1] == 6 && !(p[2] >> 4) && !p[3] && p[4] == 0x21 && p[5] == 0x15 && p[7] >= 2) {
            memcpy(a2.choice, p + 4, 4);
            a2.pool = MIN(53, p[7]);
            return true;
        }
    return false;
}

static void avdtp_asked(struct chan *c, const uint8_t *p, int n)
{
    static const uint8_t ours[] = { 1, 0, 7, 6, 0, 0, 0x21, 0x15, 2, 53 };
    int what = p[1] & 0x3f;
    bool live = c->link == a2.link;
    switch (what) {
    case DISCOVER:
        answer(c, p, true, (const uint8_t[]){ 1 << 2 | (live && a2.step >= S_SET ? 2 : 0), 0 }, 2);     /* one end, a source */
        if (live && a2.step == S_LISTENING)
            a2.due = now() + 3 * SECOND;
        break;
    case CAPABILITIES: case ALL_CAPABILITIES:
        answer(c, p, true, ours, sizeof ours);
        break;
    case SET:
        if (!live || n < 4 || a2.step >= S_SET || !agreed(p + 4, n - 4)) {
            answer(c, p, false, (const uint8_t[]){ 7, 0x29 }, 2);       /* that way is not known */
            break;
        }
        a2.theirs = p[3] >> 2;
        a2.step = S_SET;
        a2.asked = 0;
        a2.due = now() + 8 * SECOND;
        answer(c, p, true, (const uint8_t *)"", 0);
        break;
    case GET: {
        uint8_t b[10];
        memcpy(b, ours, 10);
        if (live && a2.pool)
            memcpy(b + 6, a2.choice, 4);
        answer(c, p, true, b, 10);
        break;
    }
    case OPEN:
        if (live && a2.step == S_SET) {
            a2.step = S_OPENED;                 /* and it calls for the channel */
            a2.due = now() + 8 * SECOND;
            answer(c, p, true, (const uint8_t *)"", 0);
        } else {
            answer(c, p, false, (const uint8_t[]){ 0x31 }, 1);
        }
        break;
    case START:
        if (live && (a2.step == S_WAITS || a2.step == S_STARTING)) {
            answer(c, p, true, (const uint8_t *)"", 0);
            a2.step = S_STREAM;
            a2.begun = 0;
            bt.state = BT_PLAYING;
            bt.news++;
        } else {
            answer(c, p, false, (const uint8_t[]){ 1 << 2, 0x31 }, 2);
        }
        break;
    case SUSPEND:
        if (live && a2.step >= S_WAITS) {
            answer(c, p, true, (const uint8_t *)"", 0);
            a2.step = S_WAITS;
            a2.due = now() + 2 * SECOND;        /* it wants a rest */
            bt.state = BT_READY;
            bt.news++;
        } else {
            answer(c, p, false, (const uint8_t[]){ 1 << 2, 0x31 }, 2);
        }
        break;
    case CLOSE: case ABORT:
        answer(c, p, true, (const uint8_t *)"", 0);
        if (live && a2.step >= S_SET) {
            a2.step = S_LISTENING;
            a2.due = now() + 2 * SECOND;
            if (bt.state >= BT_READY)
                bt.state = BT_OPENING, bt.news++;
        }
        break;
    case DELAY:
        answer(c, p, true, (const uint8_t *)"", 0);
        break;
    default:
        answer(c, p, false, (const uint8_t[]){ 0x19 }, 1);
    }
}

static void avdtp(struct chan *c, const uint8_t *p, int n)
{
    if (c == a2.media || n < 2 || (p[0] >> 2 & 3))      /* (long ones in pieces: nobody sends them) */
        return;
    int type = p[0] & 3, what = p[1] & 0x3f;
    if (type == 0) {
        avdtp_asked(c, p, n);
        return;
    }
    if (c != a2.talk || p[0] >> 4 != a2.label || what != a2.asked)
        return;
    a2.asked = 0;
    a2.due = 0;
    bool yes = type == 2;
    switch (what) {
    case DISCOVER:
        for (int i = 2; yes && i + 2 <= n; i += 2)      /* free, for sound, and an ear */
            if (!(p[i] & 2) && !(p[i + 1] >> 4) && p[i + 1] & 8 && a2.nends < (int)sizeof a2.ends)
                a2.ends[a2.nends++] = p[i] >> 2;
        next_end();
        break;
    case CAPABILITIES: {
        const uint8_t *q = p + 2;
        int k = yes ? n - 2 : 0;
        bool ok = false;
        for (; k >= 2 && q[1] + 2 <= k && !ok; k -= q[1] + 2, q += q[1] + 2)
            if (q[0] == 7 && q[1] >= 6 && !(q[2] >> 4) && !q[3] && (q[4] & 0x21) == 0x21 && (q[5] & 0x15) == 0x15) {
                a2.pool = MAX(2, MIN(53, (int)q[7]));
                ok = true;
            }
        if (!ok) {
            next_end();
            break;
        }
        uint8_t b[12] = { (uint8_t)(a2.theirs << 2), 1 << 2, 1, 0, 7, 6, 0, 0, 0x21, 0x15, 2, (uint8_t)a2.pool };
        memcpy(a2.choice, b + 8, 4);
        question(SET, b, 12);
        break;
    }
    case SET:
        if (!yes) {
            next_end();
            break;
        }
        a2.step = S_SET;
        question_end(OPEN);
        break;
    case OPEN:
        if (!yes) {
            no_sound("it would not open for sound");
            break;
        }
        a2.step = S_OPENED;
        a2.due = now() + 8 * SECOND;
        if (!(a2.media = call(a2.link, PSM_AVDTP)))
            no_sound("too many Bluetooth channels");
        break;
    case START:
        if (a2.step != S_STARTING)
            break;
        a2.step = yes ? S_STREAM : S_WAITS;
        a2.begun = 0;
        if (yes)
            bt.state = BT_PLAYING, bt.news++;
        else
            a2.due = now() + 2 * SECOND;
        break;
    case SUSPEND:
        if (a2.step == S_STOPPING)
            a2.step = S_WAITS;
        break;
    }
}

static void forget_links(void)
{
    memset(&a2, 0, sizeof a2);
    memset(links, 0, sizeof links);
    memset(chans, 0, sizeof chans);
    name_for = -1;
    redial = false;
}

/* ---- sound ----
 * While something is connected this mixes, whether it is heard or not, 128
 * samples each time so many have gone by. Frames wait in a row until there
 * is a packet's worth; the row is where the wait for "start" is made good. */
enum { ROW = 160, REST = 45 };                  /* frames kept; seconds of silence before the headset may rest */
static uint8_t row[ROW][SBC_FRAME_MAX];
static int row_at, row_n;
static uint64_t mix_begun, mixed, quiet_since;
static uint32_t stamp;
static uint16_t sequence;

bool bt_has_sound(void) { return a2.step >= S_WAITS; }

static void send_sound(void)
{
    while (row_n >= a2.per_packet) {
        uint8_t b[PDU];
        int n = 13, len = SBC_FRAME(a2.pool);
        b[0] = 0x80, b[1] = 0x60, b[2] = (uint8_t)(sequence >> 8), b[3] = (uint8_t)sequence;
        for (int i = 0; i < 4; i++)
            b[4 + i] = (uint8_t)(stamp >> (24 - 8 * i));
        memcpy(b + 8, "\0\0\0\1", 4);
        b[12] = (uint8_t)a2.per_packet;
        for (int i = 0; i < a2.per_packet; i++, n += len)
            memcpy(b + n, row[(row_at + i) % ROW], (size_t)len);
        if (!send_pdu(a2.link->handle, a2.media->theirs, b, n, true)) {
            bt.late++;                          /* the air is busy: next time */
            return;
        }
        row_at = (row_at + a2.per_packet) % ROW;
        row_n -= a2.per_packet;
        sequence++;
        stamp += (uint32_t)(a2.per_packet * SBC_SAMPLES);
        bt.sent++;
    }
}

static void sound(void)
{
    static bool was;
    if (!bt_has_sound()) {
        was = false;
        return;
    }
    uint64_t t = now();
    if (!was) {
        was = true;
        mix_begun = t, mixed = 0, quiet_since = t, row_n = 0;
    }
    uint64_t due = (t - mix_begun) * 441 / 10000;
    if (due > mixed + 44100)                    /* held up for a second: do not chase it */
        mix_begun = t, mixed = 0, due = 0;
    for (; mixed + SBC_SAMPLES <= due; mixed += SBC_SAMPLES) {
        int16_t pcm[2 * SBC_SAMPLES];
        bt_platform.mix(pcm, SBC_SAMPLES);
        bool loud = false;
        for (int i = 0; i < 2 * SBC_SAMPLES && !loud; i++)
            loud = pcm[i] != 0;
        if (loud)
            quiet_since = t;
        else if (a2.step == S_WAITS || a2.step == S_STOPPING)
            continue;                           /* silence, and it rests */
        if (row_n == ROW) {
            row_at = (row_at + 1) % ROW;
            row_n--;
            bt.lost++;
        }
        sbc_encode(&sbc, pcm, a2.pool, row[(row_at + row_n++) % ROW]);
    }
    if (a2.step == S_WAITS && row_n && !a2.due) {
        a2.step = S_STARTING;
        question_end(START);
    } else if (a2.step == S_STREAM && t - quiet_since > REST * SECOND) {
        a2.step = S_STOPPING;
        bt.state = BT_READY;
        bt.news++;
        row_n = 0;
        question_end(SUSPEND);
    }
    if (a2.step == S_STREAM && a2.media && a2.media->open)
        send_sound();
}

/* ---- all the time ---- */
void bt_poll(void)
{
    hear();
    if (bt.state == BT_OFF)
        return;
    uint64_t t = now();
    for (int i = 0; i < LINKS; i++) {
        struct link *l = &links[i];
        if (l->step == L_FREE || !l->due || t < l->due)
            continue;
        if (l->step == L_PROVING && !l->ours) { /* it called and says nothing: begin ourselves */
            uint8_t b[2];
            w16(b, (uint32_t)l->handle);
            l->due = t + 20 * SECOND;
            l->step = L_CODING;
            command(0x0411, b, 2);
        } else if (l->closing && l->step != L_CALLING) {
            link_gone(l, 0x08);                 /* not even that was answered */
        } else if (l->step == L_CALLING) {
            if (l->ours && l->handle < 0)
                command_addr(0x0408, l->peer);
            link_gone(l, 0x04);
        } else {
            give_up(l, reason(0x08));
        }
    }
    if (a2.link && a2.due && t >= a2.due) {
        a2.due = 0;
        if (a2.step == S_LISTENING && !a2.talk) {
            a2.step = S_CALLING;
            a2.due = t + 8 * SECOND;
            a2.talk = call(a2.link, PSM_AVDTP);
        } else if (a2.step == S_LISTENING && a2.talk->open) {
            a2.step = S_ASKED;
            a2.nends = a2.at = 0;
            question(DISCOVER, (const uint8_t *)"", 0);
        } else if (a2.step == S_STARTING || a2.step == S_STOPPING) {
            a2.step = S_WAITS;
            a2.asked = 0;
        } else if (a2.step != S_WAITS) {
            no_sound("it does not answer about sound");
        }
    }
    if (name_for >= 0 && t > name_due)
        name_for = -1;
    ask_names();
    push_commands();
    push_acl();
    sound();
}
