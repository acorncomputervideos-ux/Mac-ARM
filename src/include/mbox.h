#pragma once
#include "types.h"

#define MBOX_CH_PROP 8

#define MBOX_REQUEST   0x00000000
#define MBOX_RESPONSE  0x80000000
#define MBOX_TAG_LAST  0x00000000

/* Property tags used so far (Raspberry Pi firmware mailbox interface). */
#define TAG_GET_FW_REVISION    0x00000001
#define TAG_GET_BOARD_REV      0x00010002
#define TAG_GET_MAC_ADDRESS    0x00010003
#define TAG_GET_BOARD_SERIAL   0x00010004
#define TAG_GET_ARM_MEMORY     0x00010005
#define TAG_GET_VC_MEMORY      0x00010006
#define TAG_GET_CLOCK_RATE     0x00030002
#define TAG_GET_MAX_CLOCK_RATE 0x00030004
#define TAG_GET_TEMPERATURE    0x00030006
#define TAG_SET_CLOCK_RATE     0x00038002
#define TAG_NOTIFY_XHCI_RESET  0x00030058
#define TAG_FB_ALLOCATE        0x00040001
#define TAG_FB_GET_PITCH       0x00040008
#define TAG_FB_GET_DISPLAY_ID  0x00040016
#define TAG_GET_DISPLAY_TIMING 0x00040017
#define TAG_FB_GET_PHYS_WH     0x00040003
#define TAG_FB_SET_PHYS_WH     0x00048003
#define TAG_FB_SET_VIRT_WH     0x00048004
#define TAG_FB_SET_DEPTH       0x00048005
#define TAG_FB_SET_PIXEL_ORDER 0x00048006
#define TAG_FB_SET_VIRT_OFFSET 0x00048009

#define TAG_FB_WAIT_VSYNC      0x0004800E

/* Answered when the display begins its next picture; false: not within
 * 50 ms, or not by this firmware. Not to be asked again after that. */
bool mbox_wait_vsync(void);

#define CLOCK_UART 2
#define CLOCK_ARM  3
#define CLOCK_CORE 4

extern volatile uint32_t mbox[64];

/* Around any use of mbox[] once threads run (mbox_tag does it itself). */
void mbox_begin(void);
void mbox_end(void);

/* Send mbox[] on the given channel; returns true on firmware success. */
bool mbox_call(uint8_t channel);

/* Convenience: single tag with up to 2 in/out words. */
bool mbox_tag(uint32_t tag, uint32_t *v0, uint32_t *v1, int nin);
