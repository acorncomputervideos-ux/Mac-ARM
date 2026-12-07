#pragma once
#include "partition.h"
#include "blockdev.h"

enum storage_state { STORAGE_PROBING, STORAGE_READY, STORAGE_NO_CARD, STORAGE_ERROR };

struct storage_status {
    enum storage_state state;
    int error;
    struct blockdev *disk;
    struct part_table parts;
    uint32_t read_kbps;          /* sequential read benchmark */
    bool selftest_ok;
    const char *selftest_msg;
    bool scratch_tested;         /* write test ran on a 0xDA partition */
};

extern struct storage_status storage;

void storage_start(void);        /* spawns the "storage" thread */
const char *storage_volume_name(void);   /* best label for the desktop icon */
