#pragma once
/* BCM2711 GENET v5 Ethernet (Pi 4, Pi 400): see genet.c. Untested on
 * hardware. */
#include "net.h"

struct genet_link { bool up, full_duplex; int speed; };

struct netif *genet_init(void);          /* NULL if there is no GENET or no PHY */
int genet_poll(void);                    /* received frames to net_input() */
bool genet_check_link(struct genet_link *link);   /* true: up/down changed */
