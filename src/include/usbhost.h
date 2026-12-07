#pragma once
/* Starts the kernel "usb" thread (PCIe + VL805 + xHCI on Pi 4 / Pi 400). */
void usb_start(void);
extern const char *usb_status;   /* one-line state for the desktop's About box */
