/* virtio-net (device 1) for the network stack, on QEMU "virt" only. */
#include "drivers/virtio.h"
#include "net.h"
#include "dma.h"
#include "kprintf.h"

#define NET_HDR 12                  /* struct virtio_net_hdr with VERSION_1 */
#define RXBUFS 16
#define TXBUFS 16
#define BUFSZ (NET_HDR + 1518)

static struct virtio_dev dev;
static uint8_t *rxb[RXBUFS], *txb[TXBUFS];
static bool tx_busy[TXBUFS];
static struct netif vnif;

static void rx_post(int i)
{
    void *b[1] = { rxb[i] };
    uint32_t l[1] = { BUFSZ };
    virtq_add(&dev, 0, b, l, 0, 1, (void *)(uintptr_t)(i + 1));
}

static int vn_transmit(struct netif *n, const void *frame, size_t len)
{
    (void)n;
    uint32_t got;
    void *c;
    while ((c = virtq_get(&dev, 1, &got)))      /* reclaim sent buffers */
        tx_busy[(uintptr_t)c - 1] = false;
    for (int i = 0; i < TXBUFS; i++)
        if (!tx_busy[i]) {
            memset(txb[i], 0, NET_HDR);
            memcpy(txb[i] + NET_HDR, frame, len);
            void *b[1] = { txb[i] };
            uint32_t l[1] = { (uint32_t)(NET_HDR + len) };
            if (virtq_add(&dev, 1, b, l, 1, 0, (void *)(uintptr_t)(i + 1)))
                return E_BUSY;
            tx_busy[i] = true;
            virtq_kick(&dev, 1);
            return 0;
        }
    return E_BUSY;
}

struct netif *virtio_net_start(void)
{
    if (!virtio_find(1, &dev))
        return NULL;
    if (!virtio_start(&dev, 1ull << 32 | 1u << 5, 2, 32))   /* VERSION_1, MAC */
        return NULL;
    volatile uint8_t *c = virtio_config(&dev);
    for (int i = 0; i < 6; i++)
        vnif.mac[i] = c[i];
    for (int i = 0; i < RXBUFS; i++) {
        rxb[i] = dma_alloc(BUFSZ, 64);
        rx_post(i);
    }
    for (int i = 0; i < TXBUFS; i++)
        txb[i] = dma_alloc(BUFSZ, 64);
    virtq_kick(&dev, 0);
    vnif.name = "virtio-net";
    vnif.mtu = 1500;
    vnif.transmit = vn_transmit;
    return &vnif;
}

/* Tests may drop received frames on purpose. */
__attribute__((weak)) int virtio_net_drop_rx(const uint8_t *f, size_t len) { (void)f; (void)len; return 0; }

/* Hand received frames to the stack; returns how many. */
int virtio_net_poll(void)
{
    int n = 0;
    uint32_t len;
    void *c;
    while ((c = virtq_get(&dev, 0, &len))) {
        int i = (int)(uintptr_t)c - 1;
        if (len > NET_HDR && !virtio_net_drop_rx(rxb[i] + NET_HDR, len - NET_HDR))
            net_input(rxb[i] + NET_HDR, len - NET_HDR);
        rx_post(i);
        n++;
    }
    if (n)
        virtq_kick(&dev, 0);
    return n;
}
