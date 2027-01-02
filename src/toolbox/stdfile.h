#pragma once
/*
 * Standard File: the Open and Save dialogs (Inside Macintosh: Files,
 * chapter 3). Original code: Ninefold's own dialogs, on its Dialog
 * Manager, File Manager and VFS. The 68k Pack3 calls (SFGetFile,
 * StandardPutFile...) are turned into a request here by the 68k
 * dispatcher, and the answer back into an SFReply or StandardFileReply.
 *
 * The dialog lists a folder (folders first marked as such, then files,
 * in the Mac's catalog order), with a pop-up of the folders above it, a
 * Desktop button for the list of volumes, and Open/Save and Cancel. The
 * Save dialog has the name field, and asks before replacing a file.
 */
#include "toolbox/mactypes.h"
#include "toolbox/filemgr.h"

struct vfs_dirent;

struct sf_request {
    bool put;                           /* a Save dialog */
    const uint8_t *prompt;              /* Pascal string, or NULL */
    const uint8_t *name;                /* Save: the name to suggest (Pascal), or NULL */
    int ntypes;                         /* Open: -1 for every type, else types[0..ntypes) */
    const uint32_t *types;
    /* Open: true hides a file (an application's file filter); may be NULL */
    bool (*hide)(void *ctx, const char *path);
    void *ctx;
    /* A program of Ninefold's own: it opens in Documents, not in the folder the
     * program is in, and "every type" leaves out the programs. */
    bool documents;
};

struct sf_reply {
    bool good;                          /* Open or Save was chosen */
    bool replacing;                     /* Save: the file is there, and the user said Replace */
    char path[512];                     /* the file (Save: where it will be) */
    uint32_t type;                      /* Open: its type */
    uint16_t flags;                     /* Open: its Finder flags */
};

/* Run the dialog for an application. It starts in the folder `p` last
 * chose (sf_dir_vref/sf_dir), else the default directory, and leaves the
 * one chosen there. */
void sf_run(struct fm_proc *p, const struct sf_request *rq, struct sf_reply *out);
