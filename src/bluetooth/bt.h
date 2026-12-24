#pragma once
/*
 * Bluetooth: finding headphones and speakers, pairing with them and playing
 * to them (docs/BLUETOOTH.md). Original code from the Bluetooth
 * specifications; it knows nothing of the Pi, so the tests run it against
 * another make of Bluetooth on a PC. One thread calls everything here.
 */
#include "types.h"

enum { BT_FOUND_MAX = 24, BT_PAIRED_MAX = 8, BT_NAME = 40 };

struct bt_found {                       /* something that answered the search */
    uint8_t addr[6];                    /* the lowest byte first, as the chip has it */
    uint32_t kind;                      /* class of device */
    int8_t rssi;
    uint8_t repetition;
    uint16_t clock;
    bool asked, sound;                  /* its name was asked for; it is a sound device */
    char name[BT_NAME];
};
struct bt_paired { uint8_t addr[6], key[16]; char name[BT_NAME]; };

enum bt_state { BT_OFF, BT_IDLE, BT_CONNECTING, BT_PAIRING, BT_OPENING, BT_READY, BT_PLAYING };

struct bt {
    enum bt_state state;
    bool searching;
    uint8_t addr[6], peer[6];
    char peer_name[BT_NAME], failure[80];
    int nfound, npaired;
    struct bt_found found[BT_FOUND_MAX];
    struct bt_paired paired[BT_PAIRED_MAX];     /* the latest used first */
    bool paired_changed;                /* write them down */
    unsigned news;                      /* counts what there is to show */
    uint32_t sent, late, lost;          /* packets of sound; frames that came to nothing */
};
extern struct bt bt;

/* What it needs of its surroundings. */
struct bt_platform {
    void (*send)(const uint8_t *p, size_t n);
    size_t (*receive)(uint8_t *p, size_t cap);          /* what has come; may be nothing */
    uint64_t (*now)(void);                              /* microseconds */
    void (*sleep)(int ms);
    void (*speed)(uint32_t baud);                       /* of our side of the wire */
    void (*mix)(int16_t *pcm, uint32_t frames);         /* 44.1 kHz stereo */
    void (*button)(int key);                            /* one on the headset: BT_KEY_... */
    /* The chip's patch (a .hcd file) for its version; NULL: not to be had. No function: it needs none. */
    const uint8_t *(*patch)(int version, size_t *n);
};
extern struct bt_platform bt_platform;
enum { BT_KEY_LOUDER = 0x41, BT_KEY_QUIETER = 0x42, BT_KEY_MUTE = 0x43, BT_KEY_PLAY = 0x44, BT_KEY_STOP = 0x45, BT_KEY_PAUSE = 0x46,
       BT_KEY_NEXT = 0x4b, BT_KEY_BACK = 0x4c };

/* Wake the chip: the address it is to have, the name others see, how fast
 * the wire can go. bt.paired stays as it is. False: bt.failure says why. */
bool bt_start(const uint8_t addr[6], const char *name, uint32_t baud);
void bt_stop(void);                     /* the chip is to be turned off */
void bt_poll(void);                     /* often: every few milliseconds */
void bt_search(bool on);
void bt_connect(const uint8_t addr[6]);
void bt_disconnect(void);
void bt_forget(const uint8_t addr[6]);
/* True: this mixes the sound, so nobody else may. */
bool bt_has_sound(void);
