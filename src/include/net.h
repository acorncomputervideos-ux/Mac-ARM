#pragma once
/*
 * Ninefold's TCP/IP stack (src/net/net.c): Ethernet II, ARP, IPv4, ICMP
 * echo, UDP, TCP, a DHCP client and a DNS resolver, for one interface.
 *
 * Everything is polled: the driver hands received frames to net_input()
 * and something calls net_poll() every few milliseconds for the timers
 * (the kernel's "net" thread does both). The calls below never block;
 * those that must wait for the network return E_AGAIN until they are
 * done. They are safe from any thread: each takes the stack's lock.
 *
 * Addresses and ports are in host byte order (10.0.2.15 is 0x0a00020f).
 */
#include "types.h"
#include "errors.h"

struct netif {
    const char *name;
    uint8_t mac[6];
    uint16_t mtu;                                       /* 1500 */
    int (*transmit)(struct netif *nif, const void *frame, size_t len);
    bool (*link_up)(struct netif *nif);                 /* NULL: always up */
    void *priv;
};

/* The platform: time, a lock, and randomness for sequence numbers. */
struct net_platform {
    uint64_t (*now_us)(void);
    void (*lock)(void);
    void (*unlock)(void);
};
extern struct net_platform net_platform;

struct net_config {
    uint32_t ip, mask, gw, dns;
    bool dhcp;                  /* from DHCP (else set by hand) */
    uint32_t lease_s;           /* DHCP: seconds of the lease left */
    uint32_t server;            /* DHCP: the server */
};

struct net_stats {
    uint32_t rx_frames, tx_frames, rx_dropped, rx_bad;
    uint32_t arp_requests, tcp_retransmits, tcp_resets;
};

/* ---- the interface ---------------------------------------------------- */
void net_attach(struct netif *nif);     /* one interface; starts DHCP unless set by hand */
void net_detach(void);
bool net_attached(void);
void net_input(const void *frame, size_t len);
void net_poll(void);
bool net_ready(void);                   /* has an address */
void net_get_config(struct net_config *c);
void net_get_stats(struct net_stats *s);
void net_traffic(uint32_t *received, uint32_t *sent);   /* bytes since the start (they wrap round) */
void net_set_static(uint32_t ip, uint32_t mask, uint32_t gw, uint32_t dns);
void net_use_dhcp(void);
const uint8_t *net_mac(void);

/* "10.0.2.15" <-> address */
bool net_parse_ip(const char *s, uint32_t *ip);
void net_format_ip(uint32_t ip, char *buf, size_t n);

/* ---- ICMP echo -------------------------------------------------------- */
int net_ping(uint32_t ip, uint16_t seq);                /* send; 0 or an error */
int net_ping_reply(uint16_t seq, uint32_t *rtt_us);     /* 0: answered; E_AGAIN */

/* ---- DNS: 0 and *ip, E_AGAIN while asking, E_NOENT for no such name,
 * E_TIMEOUT. Dotted addresses are answered at once. ----------------------- */
int dns_lookup(const char *name, uint32_t *ip);
extern uint16_t net_dns_port;       /* the server's port: 53 (tests change it) */

/* ---- UDP -------------------------------------------------------------- */
int udp_open(uint16_t port);                            /* a handle; port 0: any */
int udp_send(int h, uint32_t ip, uint16_t port, const void *data, size_t n);
int udp_recv(int h, void *buf, size_t cap, uint32_t *ip, uint16_t *port);   /* bytes or E_AGAIN */
void udp_close(int h);

/* ---- TCP -------------------------------------------------------------- */
enum tcp_state { TCP_CLOSED, TCP_LISTEN, TCP_SYN_SENT, TCP_SYN_RCVD, TCP_ESTABLISHED,
                 TCP_FIN_WAIT_1, TCP_FIN_WAIT_2, TCP_CLOSE_WAIT, TCP_CLOSING, TCP_LAST_ACK,
                 TCP_TIME_WAIT };

int tcp_connect(uint32_t ip, uint16_t port);            /* a handle; see tcp_state */
int tcp_listen(uint16_t port);                          /* a handle */
int tcp_accept(int listener);                           /* a new handle, or E_AGAIN */
int tcp_send(int h, const void *data, size_t n);        /* bytes taken, E_AGAIN if full */
int tcp_recv(int h, void *buf, size_t cap);             /* bytes; 0 at the end; E_AGAIN */
int tcp_close(int h);                                   /* send FIN; frees the handle */
int tcp_shutdown(int h);                                /* send FIN, and still receive: a half close */
void tcp_abort(int h);                                  /* send RST; frees the handle */
enum tcp_state tcp_state(int h);
int tcp_error(int h);                                   /* why it closed: 0 or an E_ code */
size_t tcp_unsent(int h);                               /* bytes not yet acknowledged */
bool tcp_peer(int h, uint32_t *ip, uint16_t *port);
const char *tcp_state_name(enum tcp_state s);
void tcp_debug(int h);                                  /* print its state */
