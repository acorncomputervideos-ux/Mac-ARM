#pragma once
/* The kernel's Bluetooth thread (src/kernel/bthost.c), as the desktop sees
 * it: a copy of how things are, and requests. */
#include "types.h"
#include "bluetooth/bt.h"

void bluetooth_start(void);

struct bluetooth_status {
    bool possible;                      /* this computer has the chip */
    bool on, starting;                  /* wanted; not there yet */
    bool needs_firmware;                /* it is not on the card */
    enum bt_state state;
    bool searching;
    uint8_t addr[6], peer[6];
    char peer_name[BT_NAME], note[80];  /* why it is not well, if so */
    int nfound, npaired;
    struct bt_found found[BT_FOUND_MAX];
    struct bt_paired paired[BT_PAIRED_MAX];     /* without their keys */
    unsigned news;
};
void bluetooth_get_status(struct bluetooth_status *s);
void bluetooth_turn(bool on);
void bluetooth_search(void);
void bluetooth_connect(const uint8_t addr[6]);
void bluetooth_disconnect(void);
void bluetooth_forget(const uint8_t addr[6]);
bool bluetooth_plays(void);             /* the sound goes there, so nobody else mixes it */
