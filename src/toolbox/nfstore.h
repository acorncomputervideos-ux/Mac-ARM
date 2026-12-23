#pragma once
/*
 * Large files, piece by piece, on a thread of the system's own (0.995;
 * Ninefold's calls; docs/NATIVE.md). FSWrite keeps a file in memory until
 * it is closed, which is right for documents and hopeless for a download
 * as big as the card. A store is a row of files laid end to end, reached
 * by a place in the whole row; its files get all their room on the card
 * at once, and are then read and written anywhere, while the program goes
 * on. Every request returns at once; NFStoreDone says how it went.
 *
 *   int s = NFStoreNew();
 *   NFStoreAddFile(s, "/boot/Downloads/Film.mp4", size, true);
 *   NFStorePrepare(s, true, 0);            the files are made
 *   NFStoreWrite(s, at, data, len, sha1, 7);
 *   ... while (NFStoreDone(s, &r, NULL, 0)) if (r.tag == 7) ...
 */
#include "toolbox/mactypes.h"

enum { kStorePrepare = 1, kStoreWrite, kStoreRead, kStoreHash };
enum { kStoreMost = 16 << 20 };         /* bytes in one request, at most */

typedef struct NFStoreResult {
    int32_t tag;                        /* what the request was given */
    int32_t op;                         /* kStorePrepare... */
    int32_t error;                      /* 0, or from errors.h; E_BADFS: not the SHA-1 it should have; E_NOENT: a file has gone, or isn't wanted; E_EXIST: another file, of another size, has that name */
    int32_t len;                        /* bytes read */
    int32_t there;                      /* kStorePrepare: files that were there before */
    int64_t at;
    uint8_t sha1[20];                   /* kStoreHash */
} NFStoreResult;

int  NFStoreNew(void);                  /* a store, or an error */
/* The next file of the row; its folders are made when it is. An unwanted
 * file is never made: what is written to its part of the row is dropped.
 * No path: there is no file, only noughts (padding). */
int  NFStoreAddFile(int store, const char *path, uint32_t size, bool wanted);
int  NFStoreWantFile(int store, int file, bool wanted);         /* prepare again after this */
int  NFStorePrepare(int store, bool make, int32_t tag);         /* make: those not there are made */
/* The data is copied: it is yours again at once. With a SHA-1, it is only
 * written if that is what it has. E_AGAIN: too much is waiting; ask later. */
int  NFStoreWrite(int store, int64_t at, const void *data, int32_t len, const uint8_t *sha1, int32_t tag);
int  NFStoreRead(int store, int64_t at, int32_t len, int32_t tag);
int  NFStoreHash(int store, int64_t at, int32_t len, int32_t tag);
/* The next request that is over: true, with what it read in buf. */
bool NFStoreDone(int store, NFStoreResult *r, void *buf, int32_t cap);
int  NFStoreWaiting(int store);         /* requests not over yet */
void NFStoreClose(int store);           /* what was asked for is still done */
int64_t NFStoreRoom(const char *path);  /* bytes free on the volume it is on; -1: unknown */
void NFSHA1(const void *data, int32_t len, uint8_t out[20]);

/* ---- native ---- */
void nfstore_owner_ended(uint32_t owner);
