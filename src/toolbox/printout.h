#pragma once
/*
 * Where printing goes, for the Print Manager (mac68k/printing.inc) and
 * NFPrintClose (nfsys.c): a PDF file in the card's Printouts folder.
 */
#include "settings.h"
#include "vfs.h"
#include "kprintf.h"
#include "toolbox/mactypes.h"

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
        vfs_set_finder_info(path, FOUR_CC('P', 'D', 'F', ' '), FOUR_CC('p', 'r', 'v', 'w'), 0);
    return r;
}
