#pragma once
/*
 * Where printing goes, for the Print Manager (mac68k/printing.inc) and
 * NFPrintClose (nfsys.c): a PDF file in the card's Printouts folder.
 */
#include "settings.h"
#include "vfs.h"
#include "kprintf.h"
#include "toolbox/mactypes.h"

#include "toolbox/process.h"

/* To the printer Press Room has chosen (1.9)? Then the file goes to its
 * queue, and opening it there starts Press Room. */
#define PRINT_QUEUE "/boot/ninefold/Print Queue"
static bool print_to_printer(void) { return !strcmp(settings_get("print.to", "pdf"), "printer") && settings_get("print.name", "")[0]; }

/* the file: Printouts/<title>.pdf, or <title> 2.pdf and so on */
static int print_write(const char *title, const uint8_t *data, uint32_t len, char *path, size_t cap)
{
    char dir[64] = "/boot/Printouts";           /* or on the disk the Chooser names (0.72) */
    const char *vn = settings_get("print.volume", "");
    for (int i = 0; vn[0] && i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        if (v && v->writable && !strcmp(v->name, vn))
            ksnprintf(dir, sizeof dir, "/%s/Printouts", v->name);
    }
    bool queue = print_to_printer();
    if (queue)
        ksnprintf(dir, sizeof dir, PRINT_QUEUE);
    vfs_mkdir(dir);
    for (int n = 1; n < 1000; n++) {
        if (n == 1)
            ksnprintf(path, cap, "%s/%s.pdf", dir, title);
        else
            ksnprintf(path, cap, "%s/%s %d.pdf", dir, title, n);
        struct vfs_dirent e;
        if (vfs_stat(path, &e) != 0)
            break;
    }
    int r = vfs_write_file(path, data, len);
    if (!r)
        vfs_set_finder_info(path, FOUR_CC('P', 'D', 'F', ' '), queue ? FOUR_CC('N', 'f', 'P', 'r') : FOUR_CC('p', 'r', 'v', 'w'), 0);
    if (!r && queue)
        proc_request_open(path);
    return r;
}
