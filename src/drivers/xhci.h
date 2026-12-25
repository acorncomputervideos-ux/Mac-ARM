#pragma once
/* xHCI host controller driver (eXtensible Host Controller Interface 1.2,
 * Intel's public specification). Polled: events are collected from the
 * event ring by xhci_poll(); no interrupts are used yet. */
#include "usb.h"

#define XHCI_MAX_SLOTS 32

int  xhci_init(struct xhci **out, uintptr_t mmio);
int  xhci_port_count(struct xhci *x);
uint32_t xhci_portsc(struct xhci *x, int port);
bool xhci_port_changed(struct xhci *x, int port);   /* clears the change bits */
int  xhci_port_reset(struct xhci *x, int port);     /* -> speed, or error */
void xhci_poll(struct xhci *x);
const char *xhci_version(struct xhci *x);

/* Device lifecycle: d->speed/route/root_port/tt_* must be set first. */
int  xhci_address_device(struct xhci *x, struct usb_device *d);
int  xhci_set_mps0(struct xhci *x, struct usb_device *d, uint16_t mps);
int  xhci_configure_hub(struct xhci *x, struct usb_device *d, int nports, int ttt, bool mtt);
void xhci_disable_device(struct xhci *x, struct usb_device *d);

int  xhci_control(struct xhci *x, struct usb_device *d, const struct usb_setup *s,
                  void *data);                      /* -> bytes transferred or error */
int  xhci_open_pipe(struct xhci *x, struct usb_pipe *p, const struct usb_endpoint *ep);
int  xhci_submit(struct xhci *x, struct usb_pipe *p);
/* Keeps several transfers waiting on an interrupt IN pipe, so that a device
 * with more than one thing to say is not made to wait for us between them.
 * Each calls p->complete with p->buf at what came, and is put back by
 * itself. After an error the endpoint has stopped: xhci_listen_again. */
int  xhci_listen(struct xhci *x, struct usb_pipe *p);
int  xhci_listen_again(struct xhci *x, struct usb_pipe *p);
/* A bulk endpoint; p->buf is set by the caller (a DMA buffer that does not
 * cross a 64 KB boundary). */
int  xhci_open_bulk(struct xhci *x, struct usb_pipe *p, const struct usb_endpoint *ep);
/* One synchronous bulk transfer of len bytes to or from p->buf (len at most
 * 64 KB). Returns the bytes moved, E_PIPE after a stall (the endpoint is
 * reset on the controller's side; the caller clears the device's halt), or
 * E_TIMEOUT (the transfer is cancelled). */
int  xhci_bulk(struct xhci *x, struct usb_pipe *p, int len, uint32_t timeout_ms);
