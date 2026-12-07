/*
 * Start-up code for native applications (original; docs/NATIVE.md).
 * Linked first: _start is the entry point the kernel calls.
 */
#include "ninefold.h"
#include "toolbox/nfabi.h"

const void *const *__nf_table;          /* sdk/stubs.S calls through it */
uint8_t *guest_mem;                     /* mactypes.h: G(), rd16, wr32 ... */
extern const uint32_t __nf_count;       /* entries this application uses */

void _start(const struct nf_api *api) __attribute__((section(".text.start")));
void _start(const struct nf_api *api)
{
    /* An older kernel with fewer calls: quit rather than call past the end. */
    if (!api || api->magic != NF_API_MAGIC || api->count < __nf_count)
        return;
    __nf_table = api->table;
    guest_mem = api->guest_mem;
    main();
    ExitToShell();
}
