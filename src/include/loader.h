#pragma once
#include "types.h"

/* Serial kernel loader. Called right after uart_init(), before the MMU is
 * on. Announces itself with "NINEFOLD-LOADER-READY" and waits
 * LOADER_WAIT_MS for a host (tools/sendkernel.py) to start a transfer;
 * returns if none comes. On a good transfer it never returns: the new
 * kernel replaces this one at 0x80000 and starts with the same DTB.
 *
 * Protocol (all integers little-endian):
 *   host -> pi   "NFLD" u32 size, u32 crc32 (zlib), u32 baud (0 = keep)
 *   pi   -> host "OK\n"  (or "ERR <reason>\n"), then switches baud
 *   host -> pi   size bytes
 *   pi   -> host "GO\n"  (or "ERR <reason>\n", and normal boot continues)
 */
void loader_run(uint64_t dtb);
uint32_t crc32_update(uint32_t crc, const void *data, size_t n);
