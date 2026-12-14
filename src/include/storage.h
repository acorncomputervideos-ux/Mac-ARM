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

/* Removable disks (R4). USB disks are mounted by a thread of their own
 * when they arrive, and a diskEvt is posted when that is done or when one
 * is pulled out. The desktop then calls storage_reap(), which unmounts
 * the volumes of disks that are gone and frees the disks. */
void storage_reap(void);
/* Put away the disk volume `vol` is on (USB disk or disk image): unmount
 * all its volumes, then flush and stop the disk. E_BUSY if files are open
 * on it; E_INVAL for the SD card. Returns the number of volumes removed. */
int  storage_eject(int vol);
/* What kind of disk a volume is on, for its icon and Get Info. */
enum disk_kind { DISK_SD, DISK_USB, DISK_IMAGE };
enum disk_kind storage_disk_kind(int vol);
const char *storage_volume_name(void);   /* best label for the desktop icon */
