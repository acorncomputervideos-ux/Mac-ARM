#pragma once
/* The kernel's network thread (src/kernel/nethost.c). */
#include "types.h"
#include "cyw43.h"

void net_start(void);
extern const char *net_status;          /* for the Network control panel */
struct genet_link;
bool net_link(int *speed, bool *full);  /* the Ethernet link */

/* Wi-Fi, for the Wi-Fi control panel: a copy of the state, refreshed by
 * the net thread every 200 ms, and requests it carries out. */
struct wifi_status {
    bool present;                       /* the chip is running */
    enum wifi_state state;
    bool scanning;
    bool using_wifi;                    /* the stack's interface */
    int rssi;
    char chip[24];
    uint8_t mac[6];
    char ssid[33];                      /* joined or being joined */
    char failure[80];                   /* why the last join failed */
    char note[96];                      /* why there is no Wi-Fi */
    int nbss;
    struct wifi_bss bss[WIFI_MAX_BSS];
};
void wifi_get_status(struct wifi_status *s);
void wifi_request_scan(void);
void wifi_request_join(const char *ssid, const char *password);
void wifi_request_leave(void);
/* Counts how often joining a network has ended, well or not. */
unsigned wifi_news(void);
