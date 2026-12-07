#pragma once
#include "blockdev.h"

struct sd_card_info {
    bool present;
    bool sdhc;               /* block addressing (SDHC/SDXC) */
    uint32_t rca;
    uint32_t cid[4], csd[4];
    uint64_t blocks;
    char product[6];         /* CID product name */
    uint8_t manufacturer;
    uint32_t serial;
    uint16_t mfg_year;
    uint8_t mfg_month;
    uint32_t clock_hz;       /* current SD clock */
    uint32_t base_clock_hz;
    int bus_width;
    uint8_t host_version;    /* SDHCI spec version field */
    const char *controller;
};

extern struct sd_card_info sd_info;

/* Probe the controller and card; registers block device "sd0". */
int sdhci_init(struct blockdev **out);
