#pragma once
/*
 * Networking for native applications (Ninefold's own calls; a Mac
 * application used MacTCP or Open Transport, which Ninefold does not
 * have yet). A thin layer over the kernel's TCP/IP stack (src/net/net.c,
 * docs/NETWORK.md): every call returns at once. Results: 0 or more for
 * success, E_AGAIN (-11) for "not yet, ask again later" (call it again
 * from your event loop), or another negative error from errors.h
 * (E_NETDOWN, E_CONNREFUSED, E_CONNRESET, E_HOSTUNREACH, E_NOTCONN...).
 *
 * Connections and ports belong to the application that opened them and
 * are closed when it quits.
 */
#include "toolbox/mactypes.h"

typedef struct NetInfo {
    bool ready;                         /* an address, and the link up */
    bool dhcp;
    uint32_t ip, mask, router, dns;     /* host byte order: 10.0.2.15 is 0x0A00020F */
    uint8_t mac[6];
    char status[48];                    /* "connected", "no cable", ... */
} NetInfo;

enum { kNetClosed = 0, kNetListen, kNetSynSent, kNetSynReceived, kNetEstablished, kNetFinWait1,
       kNetFinWait2, kNetCloseWait, kNetClosing, kNetLastAck, kNetTimeWait };

void NetGetInfo(NetInfo *info);
int NetGetRandom(void *out, int len);              /* BCM2711 hardware RNG; 0 when filled */
bool NetClockIsSet(void);                          /* Date & Time set since boot */
uint32_t NetGetTime(void);                         /* Mac seconds since 1904; local time */
bool NetParseAddress(const char *s, uint32_t *ip);
void NetFormatAddress(uint32_t ip, char *out, int cap);
int  NetLookup(const char *name, uint32_t *ip);       /* DNS: 0 (ip set), E_AGAIN, or an error */
int  NetPing(uint32_t ip, uint16_t seq);
int  NetPingReply(uint16_t seq, uint32_t *rtt_us);    /* 0 when the reply has come */

int  NetTCPConnect(uint32_t ip, uint16_t port);       /* a connection; wait for kNetEstablished */
int  NetTCPListen(uint16_t port);
int  NetTCPAccept(int listener);                      /* a connection, or E_AGAIN */
int  NetTCPSend(int c, const void *data, int len);    /* bytes taken (may be fewer than len) */
int  NetTCPReceive(int c, void *buf, int cap);        /* bytes; 0: the other side closed */
int  NetTCPState(int c);                              /* kNet... */
int  NetTCPClose(int c);                              /* an orderly close; the handle is freed */
void NetTCPAbort(int c);
bool NetTCPPeer(int c, uint32_t *ip, uint16_t *port);

int  NetUDPOpen(uint16_t port);                       /* 0: any port */
int  NetUDPSend(int u, uint32_t ip, uint16_t port, const void *data, int len);
int  NetUDPReceive(int u, void *buf, int cap, uint32_t *ip, uint16_t *port);
void NetUDPClose(int u);

/* ---- native ---- */
void nfnet_owner_ended(uint32_t owner);               /* the Process Manager: a program quit */
