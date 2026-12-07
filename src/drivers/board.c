/* SoC detection and board information. */
#include "board.h"
#include "mbox.h"
#include "mmio.h"

uintptr_t mmio_base = 0xFE000000;
struct board_info board;

void board_early_init(void)
{
    uint64_t midr = READ_SYSREG(midr_el1);
    uint32_t part = (midr >> 4) & 0xfff;

    switch (part) {
    case 0xd03:
        board.soc = SOC_BCM2837;
        board.cpu_name = "ARM Cortex-A53";
        mmio_base = 0x3F000000;
        break;
    case 0xd08:
        board.soc = SOC_BCM2711;
        board.cpu_name = "ARM Cortex-A72";
        mmio_base = 0xFE000000;
        break;
    default:
        board.soc = SOC_BCM2711;
        board.cpu_name = "ARMv8-A (unknown)";
        mmio_base = 0xFE000000;
        break;
    }
}

/* New-style revision codes: bit 23 set, type in bits 4..11,
 * memory size in bits 20..22. */
static const char *model_name(uint32_t rev)
{
    if (!(rev & (1u << 23)))
        return "Raspberry Pi (old-style revision)";
    switch ((rev >> 4) & 0xff) {
    case 0x08: return "Raspberry Pi 3 Model B";
    case 0x0d: return "Raspberry Pi 3 Model B+";
    case 0x11: return "Raspberry Pi 4 Model B";
    case 0x13: return "Raspberry Pi 400";
    case 0x14: return "Raspberry Pi Compute Module 4";
    default:   return "Raspberry Pi (unknown model)";
    }
}

void board_query(void)
{
    uint32_t a = 0, b = 0;

    if (mbox_tag(TAG_GET_FW_REVISION, &a, &b, 0))
        board.fw_revision = a;
    if (mbox_tag(TAG_GET_BOARD_REV, &a, &b, 0)) {
        board.revision = a;
        board.model = model_name(a);
        if (a & (1u << 23))
            board.ram_mb = 256u << ((a >> 20) & 7);
    }
    if (!board.model)
        board.model = "Unknown board";
    if (mbox_tag(TAG_GET_BOARD_SERIAL, &a, &b, 0))
        board.serial = ((uint64_t)b << 32) | a;
    if (mbox_tag(TAG_GET_ARM_MEMORY, &a, &b, 0)) {
        board.arm_mem_base = a;
        board.arm_mem_size = b;
    }
    if (mbox_tag(TAG_GET_VC_MEMORY, &a, &b, 0)) {
        board.vc_mem_base = a;
        board.vc_mem_size = b;
    }
    a = CLOCK_ARM;
    if (mbox_tag(TAG_GET_CLOCK_RATE, &a, &b, 1))
        board.arm_clock_hz = b;
    if (!board.ram_mb)
        board.ram_mb = (board.arm_mem_size + board.vc_mem_size) >> 20;
}
