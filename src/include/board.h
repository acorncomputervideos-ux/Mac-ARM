#pragma once
#include "types.h"

enum soc { SOC_BCM2837, SOC_BCM2711 };

struct board_info {
    enum soc soc;
    const char *cpu_name;      /* from MIDR_EL1 */
    uint32_t revision;         /* firmware board revision code */
    const char *model;         /* decoded from revision */
    uint32_t ram_mb;           /* total RAM from revision code */
    uint32_t arm_mem_base;     /* ARM-usable memory below 1 GiB (mailbox) */
    uint32_t arm_mem_size;
    uint32_t vc_mem_base;
    uint32_t vc_mem_size;
    uint32_t fw_revision;
    uint32_t arm_clock_hz;
    uint64_t serial;
};

extern struct board_info board;

void board_early_init(void);   /* SoC detection from MIDR - no MMIO */
void board_query(void);        /* fill board_info via the mailbox    */
