#pragma once
/*
 * The File Manager and Standard File for native applications (original
 * code; docs/NATIVE.md). The calls are the high-level ones Inside
 * Macintosh: Files documents (FSSpec calls, FSRead/FSWrite and the file
 * mark, StandardGetFile/StandardPutFile), with the same names and
 * arguments; the structures are ordinary C structs in the application's
 * own memory. Each call works on the calling application's File Manager
 * state (its open files and default folder), the same File Manager
 * (src/toolbox/filemgr.c) 68k applications use, so the two kinds see the
 * same files, names and rules.
 */
#include "toolbox/mactypes.h"
#include "toolbox/quickdraw.h"
#include "toolbox/filemgr.h"              /* the result codes */

typedef struct FSSpec {
    int16_t vRefNum;
    int32_t parID;
    uint8_t name[64];                   /* Str63 */
} FSSpec;

typedef struct FInfo {
    OSType fdType, fdCreator;
    uint16_t fdFlags;
    Point fdLocation;
    int16_t fdFldr;
} FInfo;

typedef struct StandardFileReply {
    bool sfGood, sfReplacing;
    OSType sfType;
    FSSpec sfFile;
    int16_t sfScript;
    int16_t sfFlags;
    bool sfIsFolder, sfIsVolume;
} StandardFileReply;

enum { fsCurPerm = 0, fsRdPerm = 1, fsWrPerm = 2, fsRdWrPerm = 3 };
enum { fsAtMark = 0, fsFromStart = 1, fsFromLEOF = 2, fsFromMark = 3 };
enum { smSystemScript = -1 };

OSErr FSMakeFSSpec(int16_t vRefNum, int32_t dirID, const uint8_t *fileName, FSSpec *spec);
OSErr FSpOpenDF(const FSSpec *spec, int8_t permission, int16_t *refNum);
OSErr FSpOpenRF(const FSSpec *spec, int8_t permission, int16_t *refNum);
OSErr FSpCreate(const FSSpec *spec, OSType creator, OSType fileType, int16_t scriptTag);
OSErr FSpDelete(const FSSpec *spec);
OSErr FSpRename(const FSSpec *spec, const uint8_t *newName);
OSErr FSpGetFInfo(const FSSpec *spec, FInfo *fndrInfo);
OSErr FSpSetFInfo(const FSSpec *spec, const FInfo *fndrInfo);
OSErr FSRead(int16_t refNum, int32_t *count, void *buffPtr);
OSErr FSWrite(int16_t refNum, int32_t *count, const void *buffPtr);
OSErr FSClose(int16_t refNum);
OSErr GetEOF(int16_t refNum, int32_t *logEOF);
OSErr SetEOF(int16_t refNum, int32_t logEOF);
OSErr GetFPos(int16_t refNum, int32_t *filePos);
OSErr SetFPos(int16_t refNum, int16_t posMode, int32_t posOff);

/* The Open dialog: files of the given types (numTypes -1: all); the
 * filter is not called yet and must be NULL. */
void StandardGetFile(void *fileFilter, int16_t numTypes, const OSType *typeList, StandardFileReply *reply);
/* The Save dialog, with a prompt and a name to suggest. */
void StandardPutFile(const uint8_t *prompt, const uint8_t *defaultName, StandardFileReply *reply);

/* Ninefold: what a folder holds, one item at a time, in the order a
 * Finder window lists it (invisible items left out). index counts from 1;
 * fnfErr after the last. Asking for item 1 (or about another folder than
 * the last) reads the folder afresh. */
typedef struct NFCatItem {
    FSSpec spec;
    bool isFolder;
    int32_t dataSize;                   /* the data fork's length (files) */
    OSType fdType, fdCreator;
} NFCatItem;
OSErr NFGetIndItem(const FSSpec *folder, int16_t index, NFCatItem *item);
/* Ninefold: an FSSpec for a path as the Finder's volumes name them
 * ("/boot/Music": the card's Music folder), and the path of an FSSpec.
 * fnfErr (with the spec made) if only its folder exists. */
OSErr NFPathToSpec(const char *path, FSSpec *spec);
OSErr NFSpecToPath(const FSSpec *spec, char *path, int cap);
/* Ninefold: a new folder (its directory ID in *dirID). */
OSErr FSpDirCreate(const FSSpec *spec, int16_t scriptTag, int32_t *createdDirID);

/* ---- native ---- */
/* The calling native application's File Manager state (process.c). */
struct fm_proc;
struct fm_proc *proc_fm(void);
