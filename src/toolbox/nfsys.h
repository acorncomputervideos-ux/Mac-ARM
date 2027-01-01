#pragma once
/*
 * Ninefold's own calls for its newer programs (0.81; original;
 * docs/NATIVE.md): picture files, the desktop picture, what the computer
 * is doing, and reminders.
 */
#include "toolbox/mactypes.h"
#include "toolbox/nffiles.h"
#include "toolbox/picture.h"

/* ---- picture files (BMP, JPEG, PNG, GIF, WebP, SVG) ---- */
typedef struct NFPictureInfo {
    int32_t width, height;
    int16_t frames;                     /* more than one: a moving GIF */
    int16_t format;                     /* 1 BMP, 2 JPEG, 3 PNG, 4 GIF, 5 WebP, 6 SVG */
} NFPictureInfo;
/* Reads a picture file; a number above 0 to know it by, or an error. It
 * is let go when the program quits, or by NFClosePicture. */
int32_t NFOpenPicture(const FSSpec *spec, NFPictureInfo *info);
void NFClosePicture(int32_t ref);
int16_t NFPictureDelay(int32_t ref, int16_t frame);     /* milliseconds */
/* Copies the part (x, y, w, h) of a frame, scaled smoothly, over toW x
 * toH pixels at `to` (32 bits each, 00 RR GG BB in memory, a row every
 * `row` pixels). turn: quarter turns clockwise; x, y, w and h are in the
 * turned picture. */
OSErr NFCopyPicture(int32_t ref, int16_t frame, int16_t turn, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t *to, int32_t row, int32_t toW, int32_t toH);
/* The same from bytes in memory (0.83), as they came from a network: they
 * are copied if they are still needed. */
int32_t NFOpenPictureData(const void *data, int32_t len, NFPictureInfo *info);
/* For drawing a picture again and again (0.83): the part (x, y, w, h) of
 * the picture as it looks at showW x showH, at `to` as above. The picture
 * at that size is kept until another one is asked for. */
OSErr NFShowPicture(int32_t ref, int16_t frame, int32_t showW, int32_t showH, int32_t x, int32_t y, int32_t w, int32_t h,
                    uint32_t *to, int32_t row);
/* The same (0.84), but the picture's clear parts let what is at `to`
 * through, where the calls above make them white. */
OSErr NFShowPictureOver(int32_t ref, int16_t frame, int32_t showW, int32_t showH, int32_t x, int32_t y, int32_t w, int32_t h,
                        uint32_t *to, int32_t row);
bool NFPictureIsClear(int32_t ref);     /* it has clear parts */
/* The pointer is an hourglass while this program is in front (0.84), as
 * long as it is on; the program goes on taking events. When a program
 * takes none for half a second the hourglass shows by itself. */
void NFSetBusy(bool on);
bool nfsys_front_busy(void);            /* (the desktop's) */
/* Writes a PNG file (0.88): w x h pixels, 32 bits each, 00 RR GG BB in
 * memory, a row every `row` pixels. The file belongs to `creator`. */
OSErr NFSavePicture(const FSSpec *spec, OSType creator, const uint32_t *px, int32_t row, int32_t w, int32_t h);
/* The same in memory (0.98): a new handle with the PNG file's bytes, or 0. */
Handle NFPackPicture(const uint32_t *px, int32_t row, int32_t w, int32_t h);
OSErr NFUseAsDesktopPicture(const FSSpec *spec);

/* ---- what the computer is doing ---- */
typedef struct NFSystemStats {
    int16_t cores;
    int16_t load[4];                    /* percent of the last second each core was busy */
    int16_t celsius;                    /* tenths of a degree; 0: not known */
    int32_t clockMHz;
    uint32_t memoryKB, memoryFreeKB;    /* the computer's */
    uint32_t zoneKB, zoneFreeKB;        /* what programs' memory comes from */
    uint32_t received, sent;            /* network bytes since it started (they wrap round) */
    uint32_t seconds;                   /* since it started */
} NFSystemStats;
void NFGetSystemStats(NFSystemStats *s);

typedef struct NFTaskStats {
    char name[32];
    bool application;                   /* else a thread of the system */
    int16_t process;                    /* an application's number, for NFBringToFront */
    uint32_t milliseconds;              /* of processor time so far */
    uint32_t memoryKB;                  /* applications */
} NFTaskStats;
int16_t NFGetTasks(NFTaskStats *tasks, int16_t max);    /* how many */
void NFBringToFront(int16_t process);
OSErr NFAskToQuit(int16_t process);     /* as Quit in its File menu */
OSErr NFForceQuit(int16_t process);     /* without asking: what it had not saved is lost */
bool NFNotResponding(int16_t process);

/* ---- the mouse's wheel (1.0) ---- */
/* How many notches it has turned since the last call, over a window of
 * this program: above 0 towards the hand, down the page. The first call
 * says that the program knows wheels; WaitNextEvent then returns a null
 * event early when there is something to take. Without it, the wheel
 * works the arrows of the window's scroll bar. */
int16_t NFTakeWheel(uint32_t *window);

/* The program's own file (1.0). */
OSErr NFMyFile(FSSpec *spec);
/* The Finder opens it, as a double-click would (1.0). */
OSErr NFOpenInFinder(const FSSpec *spec);
/* Which Ninefold this is, as "1.2" (1.2). */
void NFSystemVersion(char version[16]);
/* New letters have come: Edwin, if he is out, brings them, and a click on
 * him opens this program (1.4). */
void NFPostArrived(int16_t letters);
/* Shake the controller that was used last (1.8.11): its heavy motor and its
 * light one, 0 to 255, for so many milliseconds, at most 2000. Nothing
 * happens if the keyboard was used last, or if it has no motors. */
void NFRumble(int16_t strong, int16_t weak, int16_t ms);
/* What was used last (1.8.11): 0 the keyboard, 1 a controller, 2 a
 * controller with a cross, a circle, a square and a triangle on it. */
int16_t NFLastInput(void);
/* How far the sticks of that controller are pushed (2.2.2): the left one's
 * x and y, the right one's x and y, -32767 to 32767, right and down above 0.
 * (A stick is also the keys it stands for, pushed half way or more.) False,
 * and all 0, if the keyboard was used last. The middle is seldom quite 0. */
bool NFSticks(int16_t stick[4]);
/* The Games Room (2.0; docs/GAMESROOM.md). A trophy, number n of this game's,
 * has been won: a cup slides up over the screen, and it is remembered. True
 * the first time; after that nothing happens, so a game may say it as often
 * as it likes. */
bool NFTrophy(const char *game, int16_t n, const char *title);
/* A score, for the game's best five; lowest: the fewer the better. Its place
 * among them, from 1, or 0. */
int16_t NFScore(const char *game, int32_t value, bool lowest);
/* This program was opened from the Games Room: it might begin with the whole screen. */
bool NFFromGamesRoom(void);
/* News from a program that may be behind others (2.0): a card slides up over
 * the screen, as for a trophy. 47 and 63 characters are kept; no sound. */
void NFTell(const char *title, const char *words);
/* Bytes nobody could guess, from the chip (2.0). False: there were none, and
 * nothing secret may be made of what is there. */
bool NFRandomBytes(void *to, int32_t n);
/* A note from one program to another that it is about to open (2.0; docs/FENCE.md):
 * up to 512 bytes, kept in memory and not on the card, given once, to the program of that name only,
 * and for two minutes. NFTakeLeft: how long it was, or 0;
 * with no place to put it, it stays and only its length is told. */
bool NFLeaveFor(const char *program, const void *note, int32_t n);
int32_t NFTakeLeft(void *to, int32_t cap);
/* This program opens by itself when the computer starts (2.0). It should
 * then stay out of the way: NFCameWithComputer, NFHide. */
OSErr NFStartWithComputer(bool on);
bool NFStartsWithComputer(void);
bool NFCameWithComputer(void);
void NFHide(void);                      /* as Hide in the Application menu */
/* What a program is playing, for the widget on the desktop (2.2): a note
 * left for the program "*Playing", "title\rwho by", or "\r" when it stops. */
struct nf_playing { char title[64], by[64]; int owner; };
const struct nf_playing *nf_playing(void);
extern void (*nf_post_hook)(int letters);      /* the Finder sets it */
/* As Restart in the Special menu: every program is asked to quit, this one
 * too, so it returns first (1.9). */
void NFRestart(void);
extern bool nf_restart_wanted;          /* (the Finder's) */

/* ---- packages: one program, to install or remove (1.0; docs/INSTALLER.md) ---- */
typedef struct NFPackageInfo {
    char name[64], version[16], by[64], needs[16];
    char have[16];                      /* the version of it that is installed, or "" */
    char opens[200];                    /* its program, from the top of the start-up disk */
    char notes[1200];                   /* what is new: lines */
    int32_t kb, files;
} NFPackageInfo;
/* note: 160 characters for what is wrong, in words, or "". */
OSErr NFPackageLook(const FSSpec *spec, NFPackageInfo *info, char *note);
OSErr NFPackageInstalled(int16_t index, NFPackageInfo *info);   /* 0 on; fnfErr: no more */
OSErr NFPackageInstall(const FSSpec *spec);     /* starts; fBsyErr: another is being installed */
bool NFPackageStatus(int32_t *doneKB, int32_t *totalKB, OSErr *result, char *note);     /* true while it goes on */
OSErr NFPackageRemove(const char *name, char *note);

/* ---- reminders ---- */
/* The Calendar file (ninefold/Preferences/Calendar, see agenda.h) has
 * changed: the Finder reads it again. */
void NFRemindersChanged(void);

/* ---- .zip archives ---- */
typedef struct NFUnzipInfo {
    int32_t doneKB, totalKB, files, failed;
    char made[80];                      /* the folder or file it became, beside the archive */
    char note[120];                     /* when it is over: what went wrong, or "" */
} NFUnzipInfo;
OSErr NFUnzip(const FSSpec *spec);      /* starts; fBsyErr: another is being unpacked */
bool NFUnzipStatus(NFUnzipInfo *info);  /* true while it goes on */
void NFUnzipStop(void);

/* ---- printing (0.95) ---- */
/* Each page is a picture (OpenPicture to ClosePicture) of the whole sheet,
 * whose size is in points, 72 to the inch. NFPrintClose makes the PDF
 * file, in Printouts; fileName, a Str63 or NULL, is what it is called.
 * Without a title what was printed so far is thrown away. */
OSErr NFPrintOpen(int16_t paperW, int16_t paperH);      /* fBsyErr: another program is printing */
OSErr NFPrintPage(PicHandle page);
OSErr NFPrintClose(const uint8_t *title, uint8_t *fileName);

/* A printer on the network (1.9; docs/PRINTING.md), which Press Room finds
 * and looks after. While one is chosen, what is printed goes to it by way
 * of Press Room's queue; otherwise it becomes a PDF file in Printouts. */
void  NFPrinter(char name[64]);         /* "": none, PDF files */
void  NFSetPrinter(const char *name);   /* (Press Room and the Chooser) */
OSErr NFPrintFile(const FSSpec *spec);  /* a PDF file or a picture: Press Room asks how, and prints it */

/* ---- the clock ---- */
bool NFClock24(void);
uint32_t NFClockNow(void);              /* local time, seconds since 1 January 1904 */
int64_t NFClockUTC(void);               /* 0.89: UTC, seconds since 1970, from a time server; 0: not asked yet (a secure connection asks) */

/* ---- Safety Net (1.9; docs/SAFETYNET.md) ---- */
/* Backups of the start-up card on a USB stick. Paths are from the top of the
 * card, as "Documents/Letters"; "" is all of it; names in Mac Roman. */
enum { kSafetyIdle, kSafetyLooking, kSafetyCopying, kSafetyTidying, kSafetyPuttingBack };
typedef struct NFSafetyInfo {
    int16_t state;
    bool automatic, applications;       /* by itself, each hour; Applications too */
    bool restart;                       /* settings were put back: restart to use them */
    char stick[32];                     /* its name, or "": none is in */
    int32_t doneKB, totalKB;
    int32_t files, kept;                /* copied or put back; and those there that were renamed */
    uint32_t last;                      /* seconds since 1904; 0: never */
    int32_t next;                       /* seconds to go; 0: not known */
    int32_t serial;                     /* another one when the backups are not the same any more */
    char note[160];                     /* what went wrong, or "" */
} NFSafetyInfo;
typedef struct NFSafetyDay { char name[24]; uint32_t when; int32_t added, changed, removed; } NFSafetyDay;
typedef struct NFSafetyItem { char name[256]; bool folder; uint32_t size, modified; } NFSafetyItem;
void  NFSafetyStatus(NFSafetyInfo *info);
void  NFSafetySet(bool automatic, bool applications);
OSErr NFSafetyDisk(int16_t index, char name[32], int32_t *freeMB, int32_t *totalMB, bool *used);        /* USB disks it could use, from 0; used: it has one on it */
OSErr NFSafetyUse(const char *disk);            /* begin one there */
void  NFSafetyNow(void);
void  NFSafetyStop(void);
/* How many; -1: busy, ask again; -2: no stick. The newest first. */
int32_t NFSafetyDays(NFSafetyDay *days, int32_t max);
int32_t NFSafetyList(const char *day, const char *folder, NFSafetyItem *items, int32_t max);
OSErr NFSafetyWhere(const char *day, const char *path, FSSpec *spec);   /* the copy on the stick: only to read */
OSErr NFSafetyPutBack(const char *day, const char *path);       /* begins; NFSafetyStatus tells how it goes */

/* ---- what has been happening (1.9): for the news on Ninefold Radio ---- */
enum { kCatAway, kCatAbout, kCatAsleep, kCatOffended };
typedef struct NFTodayInfo {
    int32_t up;                         /* seconds since it was switched on */
    int16_t weather, tenths;            /* 0 clear, 1 cloud, 2 fog, 3 rain, 4 snow, 5 storm, -1 not known; of a degree Celsius */
    char town[40];                      /* whose weather, or "" */
    int16_t bin;                        /* things in the Bin */
    int16_t cat, fish;                  /* kCat...; fish he has been given */
    int16_t opened;                     /* programs, since it was switched on */
    int16_t quitBadly;
    char badly[32];                     /* the last one that did */
    bool online;
    uint32_t backup;                    /* seconds since 1904, when Safety Net last was up to date; 0: never, or no stick is in */
    int32_t freeMB, totalMB;            /* of the card */
    char user[32];                      /* who it says it belongs to, or "" */
} NFTodayInfo;
void  NFToday(NFTodayInfo *info, int32_t size);         /* size: sizeof *info */
bool  NFTodayOpened(int16_t index, char name[32], int16_t *times);      /* programs opened, from 0; the last one first */

/* ---- native ---- */
void nfsafety_load(void);
void nfsys_start_programs(void);        /* the Finder, once: those that open with the computer */
void nfsys_owner_ended(int process);    /* its pictures are let go */
bool reminders_due(char *text, int cap);        /* the Finder, each second: a reminder to show */
