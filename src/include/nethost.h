#pragma once
/* The kernel's network thread (src/kernel/nethost.c). */
#include "types.h"

void net_start(void);
extern const char *net_status;          /* for the Network control panel */
struct genet_link;
bool net_link(int *speed, bool *full);  /* the Ethernet link */
