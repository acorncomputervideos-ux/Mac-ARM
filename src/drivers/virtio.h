#pragma once
/*
 * virtio over MMIO, version 2 ("modern"), split virtqueues: just enough
 * for the network and sound devices of QEMU's "virt" machine, which the
 * test harnesses use (the Pi has no virtio devices). From the OASIS
 * "Virtual I/O Device (VIRTIO) Version 1.1" specification.
 */
#include "types.h"

#define VIRTQ_DESC_F_NEXT  1
#define VIRTQ_DESC_F_WRITE 2

struct virtq_desc { uint64_t addr; uint32_t len; uint16_t flags, next; };

struct virtq {
    uint16_t size, last_used, free_head, nfree;
    struct virtq_desc *desc;
    volatile uint16_t *avail;           /* flags, idx, ring[size] */
    volatile uint8_t *used;             /* flags, idx, ring[size] of {id u32, len u32} */
    void **cookie;                      /* per head descriptor */
};

struct virtio_dev {
    volatile uint8_t *base;
    uint32_t device_id;
    struct virtq q[4];
};

/* Find the first device with this ID among QEMU virt's 32 transports. */
bool virtio_find(uint32_t device_id, struct virtio_dev *d);
/* Reset, negotiate (features must include VIRTIO_F_VERSION_1, bit 32),
 * set up nq queues, and go. */
bool virtio_start(struct virtio_dev *d, uint64_t features, int nq, uint16_t qsize);
volatile uint8_t *virtio_config(struct virtio_dev *d);
/* Put a chain of buffers (out ones first, then in ones) on queue qi. */
int virtq_add(struct virtio_dev *d, int qi, void *const *bufs, const uint32_t *lens, int nout, int nin,
              void *cookie);
void virtq_kick(struct virtio_dev *d, int qi);
/* A finished chain: its cookie, and the bytes the device wrote. NULL if none. */
void *virtq_get(struct virtio_dev *d, int qi, uint32_t *len);
