#pragma once
/*
 * Other people inside the program, for trying Magpie, its window and the
 * card in an emulator without a network: a build with -DMAGPIE_PRETEND,
 * never the one on the card. Seven people have "Harbour Film Club", whose
 * bytes follow from their places (tests/pretend/swarm.py makes its .torrent
 * file); each sends at a rate of its own. The Net... calls lead here.
 */
#include "errors.h"
enum { SW = 7, SW_OUT = 70000 };
static struct { bool on, met; int in, nout, at, budget; uint32_t t; uint8_t b[4000], out[SW_OUT]; } sw[SW];
static const int sw_rate[SW] = { 900000, 420000, 240000, 610000, 90000, 330000, 150000 };
static const char *const sw_name[SW] = { "Lantern 2.4", "Harbour 1.1", "Lantern 2.3", "Pebble 0.9", "Tidepool 3", "Harbour 1.0", "Lantern 2.4" };
static uint8_t sw_byte(uint32_t at) { uint32_t x = (at >> 2) * 2654435761u; return (uint8_t)((x ^ x >> 15) >> 8 * (at & 3)); }
static void sw_put(int k, const void *p, int n)
{
    if (sw[k].nout + n <= SW_OUT)
        memcpy(sw[k].out + sw[k].nout, p, (size_t)n), sw[k].nout += n;
}
static void sw_think(int k)
{
    uint8_t *b = sw[k].b, m[300];
    if (!sw[k].met && sw[k].in >= 68) {
        sw[k].met = true;
        memcpy(m, b, 68);
        memcpy(m + 48, "-PR0001-pretend-peer", 20);
        m[48 + 8] = (uint8_t)('a' + k);
        sw_put(k, m, 68);
        ksnprintf((char *)m + 6, 200, "d1:md11:ut_metadatai0ee1:v%d:%se", (int)strlen(sw_name[k]), sw_name[k]);
        int n = (int)strlen((char *)m + 6) + 2;
        m[0] = m[1] = m[2] = 0, m[3] = (uint8_t)n, m[4] = 20, m[5] = 0;
        int np = 1144, nb = (np + 7) / 8;       /* 300 MB in pieces of 256 KB */
        uint8_t f[5 + 143];
        f[0] = f[1] = f[2] = 0, f[3] = (uint8_t)(nb + 1), f[4] = 5;
        for (int i = 0; i < nb; i++)
            f[5 + i] = k == 4 ? (uint8_t)(i * 37 | 0x11) : k == 6 && i > 60 ? 0 : 0xff;
        if (np & 7)
            f[4 + nb] &= (uint8_t)(0xff00 >> (np & 7));
        sw_put(k, f, 5 + nb);
        sw_put(k, m, 4 + n);
        sw_put(k, "\0\0\0\1\1", 5);
        memmove(b, b + 68, (size_t)(sw[k].in -= 68));
    }
    while (sw[k].met && sw[k].in >= 4 && sw[k].in >= 4 + (b[2] << 8 | b[3])) {
        int n = 4 + (b[2] << 8 | b[3]);
        if (n == 17 && b[4] == 6) {
            if (sw[k].nout > SW_OUT - 17000)
                return;                         /* later */
            uint32_t p = (uint32_t)(b[5] << 24 | b[6] << 16 | b[7] << 8 | b[8]), o = (uint32_t)(b[9] << 24 | b[10] << 16 | b[11] << 8 | b[12]), l = (uint32_t)(b[15] << 8 | b[16]) + (uint32_t)(b[14] << 16);
            uint8_t h[13] = { 0, 0, (uint8_t)((l + 9) >> 8), (uint8_t)(l + 9), 7 };
            memcpy(h + 5, b + 5, 8);
            sw_put(k, h, 13);
            for (uint32_t i = 0, a = p * 262144u + o; i < l; i++)
                sw[k].out[sw[k].nout++] = sw_byte(a + i);
        }
        memmove(b, b + n, (size_t)(sw[k].in -= n));
    }
}
static void sw_info(NetInfo *i) { memset(i, 0, sizeof *i); i->ready = true; i->ip = 0xc0a80164; }
static int sw_connect(uint32_t ip, uint16_t port)
{
    (void)port;
    int k = (int)(ip & 255) - 20;
    if (k < 0 || k >= SW || sw[k].on)
        return E_CONNREFUSED;
    sw[k].on = true;
    sw[k].met = false;
    sw[k].in = sw[k].nout = sw[k].at = sw[k].budget = 0;
    sw[k].t = TickCount();
    return k;
}
static int sw_send(int k, const void *p, int n)
{
    n = MIN(n, (int)sizeof sw[k].b - sw[k].in);
    memcpy(sw[k].b + sw[k].in, p, (size_t)n);
    sw[k].in += n;
    sw_think(k);
    return n ? n : E_AGAIN;
}
static int sw_receive(int k, void *p, int cap)
{
    uint32_t now = TickCount(), gone = MIN(now - sw[k].t, 60u);
    if (gone) {
        sw[k].budget = MIN(sw[k].budget + (int)(gone * (uint32_t)sw_rate[k] / 60), 60000);
        sw[k].t = now;
    }
    sw_think(k);
    int n = MIN(MIN(cap, sw[k].nout), sw[k].budget);
    if (n <= 0)
        return E_AGAIN;
    memcpy(p, sw[k].out, (size_t)n);
    memmove(sw[k].out, sw[k].out + n, (size_t)(sw[k].nout -= n));
    sw[k].budget -= n;
    return n;
}
static void sw_abort(int k) { if (k >= 0 && k < SW) sw[k].on = false; }
static int sw_close(int k) { sw_abort(k); return 0; }
static int sw_listen(uint16_t p) { (void)p; return 100; }
static int sw_accept(int l) { (void)l; return E_AGAIN; }
static int sw_udp(uint16_t p) { (void)p; return 101; }
static int sw_usend(int u, uint32_t ip, uint16_t port, const void *d, int n) { (void)u, (void)ip, (void)port, (void)d; return n; }
static int sw_urecv(int u, void *b, int n, uint32_t *ip, uint16_t *port) { (void)u, (void)b, (void)n, (void)ip, (void)port; return E_AGAIN; }
static int sw_lookup(const char *s, uint32_t *ip) { (void)s, (void)ip; return E_NOENT; }
#define NetGetInfo sw_info
#define NetTCPConnect sw_connect
#define NetTCPState(h) sw_seen(h)
#define NetTCPSend sw_send
#define NetTCPReceive sw_receive
#define NetTCPAbort sw_abort
#define NetTCPClose sw_close
#define NetTCPListen sw_listen
#define NetTCPAccept sw_accept
#define NetUDPOpen sw_udp
#define NetUDPSend sw_usend
#define NetUDPReceive sw_urecv
#define NetLookup sw_lookup
static uint32_t sw_since[SW];
static int sw_seen(int k)               /* linked after a while of its own */
{
    if (!sw_since[k])
        sw_since[k] = TickCount();
    return TickCount() - sw_since[k] > 40u + (uint32_t)k * 25 ? kNetEstablished : kNetSynSent;
}
