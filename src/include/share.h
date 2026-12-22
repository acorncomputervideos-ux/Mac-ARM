#pragma once
#include "types.h"
/*
 * File sharing (0.87; docs/SHARING.md): a small web server, so that any
 * computer or phone on the same network can fetch files from this one and
 * send it files, with its web browser. Off unless turned on. Original
 * code (src/net/share.c). It speaks plain HTTP: the password crosses the
 * network unencrypted.
 */
#define SHARE_PASSWORD_MAX 32

struct share_status {
    bool on, listening;
    uint32_t sent, received, refused;   /* files, files, wrong passwords */
    uint32_t in_use;                    /* connections open now */
    char last[80];                      /* the last thing done: "Got \"Holiday.jpg\"" */
    uint32_t changes;                   /* counts up when a file came or a folder was made */
};
void share_start(void);                 /* the thread, once at start-up */
void share_configure(bool on, const char *password);    /* a new password signs everyone out */
void share_get_status(struct share_status *s);
/* A new password that is easy to read out: "fern-4826-lark"; false: no random numbers. */
bool share_new_password(char *out, size_t cap);

void share_poll(void);                  /* one round of the server (the thread, and the host test) */
extern uint16_t share_port;             /* 80 */
