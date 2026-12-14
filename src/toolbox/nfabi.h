#pragma once
/*
 * What the kernel hands a native application when it starts it (original;
 * docs/NATIVE.md). Shared by the kernel (toolbox/process.c) and the SDK's
 * start-up code (sdk/crt.c), so both see one layout.
 *
 * The application's entry point is called as
 *     void _start(const struct nf_api *api)
 * on the application's own stack. `table` holds the Toolbox calls in the
 * order src/toolbox/nfapi.h lists them; `count` says how many this kernel
 * has, so an application built against a longer list can refuse to run
 * instead of calling past the end.
 */
#include "types.h"

#define NF_API_MAGIC   0x4e464150u      /* 'NFAP' */
#define NF_API_VERSION 1

struct nf_api {
    uint32_t magic;
    uint16_t version;
    uint16_t count;                     /* entries in table */
    const void *const *table;
    uint8_t *guest_mem;                 /* native address of guest address 0 */
    const char *path;                   /* the application file, as a VFS path */
    uint32_t guest_size;                /* bytes of guest memory (mactypes.h gx) */
};

typedef void (*nf_entry)(const struct nf_api *api);
