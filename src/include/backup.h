#pragma once
#include <stdbool.h>
#include <stdint.h>
/*
 * Safety Net: a copy of the start-up card on a USB stick, kept up to date
 * by itself, and what the files were like on days before (docs/SAFETYNET.md).
 *
 * On the stick, plain folders that any computer can read:
 *
 *     Safety Net/About Safety Net.txt     this is a Safety Net stick
 *     Safety Net/Latest/...               the card as it was last time
 *     Safety Net/Days/2026-12-31 20.51.30/
 *         Files/...       what that backup replaced or removed from Latest
 *         Changes.txt     what it added ("+"), changed ("*"), removed ("-")
 *
 * So the card as it was after one backup is Latest, with what later ones
 * added taken away and what they set aside put back, the latest first.
 */
enum backup_state { BACKUP_IDLE, BACKUP_LOOKING, BACKUP_COPYING, BACKUP_TIDYING, BACKUP_RESTORING };

struct backup_status {
    enum backup_state state;
    char stick[32];                     /* its volume, or "" when none is in */
    uint32_t done_kb, total_kb;
    uint32_t files;                     /* copied (or put back) so far, or the last time */
    uint32_t kept;                      /* put back: files that were there, and were renamed */
    uint32_t last;                      /* when it was last up to date: seconds since 1904, or 0 */
    uint32_t next_s;                    /* seconds until the next by itself; 0: not known */
    uint32_t serial;                    /* goes up when the backups on the stick change */
    bool restart;                       /* settings were put back: restart to use them */
    char note[160];                     /* what went wrong, or "" */
};
void backup_get_status(struct backup_status *s);

struct backup_run {
    char name[24];                      /* its folder's name */
    uint32_t when;                      /* seconds since 1904 */
    uint32_t added, changed, removed;
};
struct backup_item {
    char name[256];
    bool dir;
    uint32_t size;
    uint16_t date, time;                /* as in a FAT folder */
    int from;                           /* 0: Latest; n: put aside by the n-th run from the newest */
};

void backup_start(void);                /* the thread, once at start-up */
void backup_options(bool automatic, bool applications);        /* from the settings */
bool backup_is_stick(int volume);       /* it has a Safety Net on it */
int  backup_use(int volume);            /* begin one on this disk */
void backup_now(void);
void backup_stop(void);
/* These wait for the disk; E_BUSY while a backup is being made. */
int  backup_runs(struct backup_run *out, int max);              /* the newest first; how many */
int  backup_list(const char *run, const char *folder, struct backup_item *out, int max, int *total);
int  backup_where(const char *run, const char *path, char *out, int cap);       /* the copy itself, on the stick */
/* A file, or a folder and all in it ("": everything) as it was then. What is
 * there now and is different is renamed, not lost. Goes on by itself. */
int  backup_put_back(const char *run, const char *path);
/* native */
void backup_poll(uint32_t ms);          /* the thread's work, once */
