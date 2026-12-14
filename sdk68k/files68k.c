/*
 * files68k.c - the File Manager's high-level calls for 68k applications
 * (Inside Macintosh: Files, chapter 2), written on the parameter-block
 * calls as the Mac's own glue was: each fills a block and runs the trap.
 * Original code. Also the Segment Loader's document calls (CountAppFiles,
 * GetAppFiles, ClrAppFiles), which read the Finder's AppParmHandle.
 */
#include "Mac.h"

_Static_assert(sizeof(IOParam) == 50, "IOParam");
_Static_assert(sizeof(FileParam) == 80, "FileParam");
_Static_assert(sizeof(HVolumeParam) == 122, "HVolumeParam");
_Static_assert(sizeof(HFileInfo) == 108, "HFileInfo");
_Static_assert(sizeof(DirInfo) == 104, "DirInfo");
_Static_assert(sizeof(WDPBRec) == 52, "WDPBRec");
_Static_assert(sizeof(FSSpec) == 70, "FSSpec");
_Static_assert(sizeof(SFReply) == 74, "SFReply");
_Static_assert(sizeof(StandardFileReply) == 88, "StandardFileReply");

static void clear(void *p, unsigned long n) { memset(p, 0, n); }

static OSErr open_it(short vRefNum, long dirID, ConstStr255Param name, SignedByte perm, short *refNum, int rsrc)
{
    HParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioNamePtr = (StringPtr)name;
    pb.ioParam.ioVRefNum = vRefNum;
    pb.ioParam.ioPermssn = perm;
    pb.fileParam.ioDirID = dirID;       /* the H calls read the directory at offset 48 */
    OSErr e = rsrc ? PBHOpenRFSync(&pb) : PBHOpenDFSync(&pb);
    *refNum = pb.ioParam.ioRefNum;
    return e;
}

OSErr FSOpen(ConstStr255Param fileName, short vRefNum, short *refNum)
{
    return open_it(vRefNum, 0, fileName, fsCurPerm, refNum, 0);
}
OSErr OpenRF(ConstStr255Param fileName, short vRefNum, short *refNum)
{
    return open_it(vRefNum, 0, fileName, fsCurPerm, refNum, 1);
}
OSErr HOpen(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission, short *refNum)
{
    return open_it(vRefNum, dirID, fileName, permission, refNum, 0);
}
OSErr HOpenDF(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission, short *refNum)
{
    return open_it(vRefNum, dirID, fileName, permission, refNum, 0);
}
OSErr HOpenRF(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission, short *refNum)
{
    return open_it(vRefNum, dirID, fileName, permission, refNum, 1);
}

static OSErr rw(short refNum, long *count, void *buf, int write)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    pb.ioParam.ioBuffer = buf;
    pb.ioParam.ioReqCount = *count;
    pb.ioParam.ioPosMode = fsAtMark;
    OSErr e = write ? PBWriteSync(&pb) : PBReadSync(&pb);
    *count = pb.ioParam.ioActCount;
    return e;
}
OSErr FSRead(short refNum, long *count, void *buffPtr) { return rw(refNum, count, buffPtr, 0); }
OSErr FSWrite(short refNum, long *count, const void *buffPtr) { return rw(refNum, count, (void *)buffPtr, 1); }

OSErr FSClose(short refNum)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    return PBCloseSync(&pb);
}

OSErr GetEOF(short refNum, long *logEOF)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    OSErr e = PBGetEOFSync(&pb);
    *logEOF = (long)pb.ioParam.ioMisc;
    return e;
}

OSErr SetEOF(short refNum, long logEOF)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    pb.ioParam.ioMisc = (Ptr)logEOF;
    return PBSetEOFSync(&pb);
}

OSErr GetFPos(short refNum, long *filePos)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    OSErr e = PBGetFPosSync(&pb);
    *filePos = pb.ioParam.ioPosOffset;
    return e;
}

OSErr SetFPos(short refNum, short posMode, long posOff)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    pb.ioParam.ioPosMode = posMode;
    pb.ioParam.ioPosOffset = posOff;
    return PBSetFPosSync(&pb);
}

OSErr Allocate(short refNum, long *count)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioRefNum = refNum;
    pb.ioParam.ioReqCount = *count;
    OSErr e = PBAllocateSync(&pb);
    *count = pb.ioParam.ioActCount;
    return e;
}

/* a block naming a file: volume or working directory, directory ID, name */
static void named(HParamBlockRec *pb, short vRefNum, long dirID, ConstStr255Param name)
{
    clear(pb, sizeof *pb);
    pb->fileParam.ioNamePtr = (StringPtr)name;
    pb->fileParam.ioVRefNum = vRefNum;
    pb->fileParam.ioDirID = dirID;
}

OSErr HCreate(short vRefNum, long dirID, ConstStr255Param fileName, OSType creator, OSType fileType)
{
    HParamBlockRec pb;
    named(&pb, vRefNum, dirID, fileName);
    OSErr e = PBHCreateSync(&pb);
    if (e)
        return e;
    named(&pb, vRefNum, dirID, fileName);
    if ((e = PBHGetFInfoSync(&pb)))
        return e;
    pb.fileParam.ioFlFndrInfo.fdType = fileType;
    pb.fileParam.ioFlFndrInfo.fdCreator = creator;
    pb.fileParam.ioDirID = dirID;
    return PBHSetFInfoSync(&pb);
}
OSErr Create(ConstStr255Param fileName, short vRefNum, OSType creator, OSType fileType)
{
    return HCreate(vRefNum, 0, fileName, creator, fileType);
}

OSErr HDelete(short vRefNum, long dirID, ConstStr255Param fileName)
{
    HParamBlockRec pb;
    named(&pb, vRefNum, dirID, fileName);
    return PBHDeleteSync(&pb);
}
OSErr FSDelete(ConstStr255Param fileName, short vRefNum) { return HDelete(vRefNum, 0, fileName); }

OSErr HRename(short vRefNum, long dirID, ConstStr255Param oldName, ConstStr255Param newName)
{
    HParamBlockRec pb;
    named(&pb, vRefNum, dirID, oldName);
    pb.ioParam.ioMisc = (Ptr)newName;
    pb.fileParam.ioDirID = dirID;
    return PBHRenameSync(&pb);
}
OSErr Rename(ConstStr255Param oldName, short vRefNum, ConstStr255Param newName)
{
    return HRename(vRefNum, 0, oldName, newName);
}

OSErr HGetFInfo(short vRefNum, long dirID, ConstStr255Param fileName, FInfo *fndrInfo)
{
    HParamBlockRec pb;
    named(&pb, vRefNum, dirID, fileName);
    OSErr e = PBHGetFInfoSync(&pb);
    if (!e)
        *fndrInfo = pb.fileParam.ioFlFndrInfo;
    return e;
}
OSErr HSetFInfo(short vRefNum, long dirID, ConstStr255Param fileName, const FInfo *fndrInfo)
{
    HParamBlockRec pb;
    named(&pb, vRefNum, dirID, fileName);
    OSErr e = PBHGetFInfoSync(&pb);
    if (e)
        return e;
    pb.fileParam.ioFlFndrInfo = *fndrInfo;
    pb.fileParam.ioDirID = dirID;
    return PBHSetFInfoSync(&pb);
}
OSErr GetFInfo(ConstStr255Param fileName, short vRefNum, FInfo *fndrInfo)
{
    return HGetFInfo(vRefNum, 0, fileName, fndrInfo);
}
OSErr SetFInfo(ConstStr255Param fileName, short vRefNum, const FInfo *fndrInfo)
{
    return HSetFInfo(vRefNum, 0, fileName, fndrInfo);
}

OSErr GetVol(StringPtr volName, short *vRefNum)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioNamePtr = volName;
    OSErr e = PBGetVolSync(&pb);
    *vRefNum = pb.ioParam.ioVRefNum;
    return e;
}
OSErr SetVol(ConstStr255Param volName, short vRefNum)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioNamePtr = (StringPtr)volName;
    pb.ioParam.ioVRefNum = vRefNum;
    return PBSetVolSync(&pb);
}
OSErr HGetVol(StringPtr volName, short *vRefNum, long *dirID)
{
    WDPBRec pb;
    clear(&pb, sizeof pb);
    pb.ioNamePtr = volName;
    OSErr e = PBHGetVolSync(&pb);
    *vRefNum = pb.ioVRefNum;
    *dirID = pb.ioWDDirID;
    return e;
}
OSErr HSetVol(ConstStr255Param volName, short vRefNum, long dirID)
{
    WDPBRec pb;
    clear(&pb, sizeof pb);
    pb.ioNamePtr = (StringPtr)volName;
    pb.ioVRefNum = vRefNum;
    pb.ioWDDirID = dirID;
    return PBHSetVolSync(&pb);
}
OSErr FlushVol(ConstStr255Param volName, short vRefNum)
{
    ParamBlockRec pb;
    clear(&pb, sizeof pb);
    pb.ioParam.ioNamePtr = (StringPtr)volName;
    pb.ioParam.ioVRefNum = vRefNum;
    return PBFlushVolSync(&pb);
}

OSErr DirCreate(short vRefNum, long parentDirID, ConstStr255Param directoryName, long *createdDirID)
{
    HParamBlockRec pb;
    named(&pb, vRefNum, parentDirID, directoryName);
    OSErr e = PBDirCreateSync(&pb);
    *createdDirID = pb.fileParam.ioDirID;
    return e;
}

OSErr GetWDInfo(short wdRefNum, short *vRefNum, long *dirID, long *procID)
{
    WDPBRec pb;
    clear(&pb, sizeof pb);
    pb.ioVRefNum = wdRefNum;
    OSErr e = PBGetWDInfoSync(&pb);
    *vRefNum = pb.ioWDVRefNum;
    *dirID = pb.ioWDDirID;
    *procID = pb.ioWDProcID;
    return e;
}

/* ---- the Finder's documents: AppParmHandle (low memory $AEC) ----
 * message, count, then each file: vRefNum, fType, versNum, fName padded
 * to an even length. A cleared file has fType 0. */
#define AppParmHandle (*(Handle *)0xAEC)

static unsigned char *app_file(short index)
{
    Handle h = AppParmHandle;
    if (!h || !*h || GetHandleSize(h) < 4)
        return nil;
    unsigned char *p = (unsigned char *)*h, *end = p + GetHandleSize(h);
    short count = *(short *)(p + 2);
    if (index < 1 || index > count)
        return nil;
    p += 4;
    for (short i = 1; i < index; i++) {
        p += 8 + ((p[8] + 2) & ~1);
        if (p + 9 > end)
            return nil;
    }
    return p;
}

void CountAppFiles(short *message, short *count)
{
    Handle h = AppParmHandle;
    *message = appOpen;
    *count = 0;
    if (h && *h && GetHandleSize(h) >= 4) {
        *message = *(short *)*h;
        *count = *(short *)(*h + 2);
    }
}

void GetAppFiles(short index, AppFile *theFile)
{
    unsigned char *p = app_file(index);
    clear(theFile, sizeof *theFile);
    if (!p)
        return;
    theFile->vRefNum = *(short *)p;
    theFile->fType = *(OSType *)(p + 2);
    theFile->versNum = *(short *)(p + 6);
    memcpy(theFile->fName, p + 8, (unsigned long)p[8] + 1);
}

void ClrAppFiles(short index)
{
    unsigned char *p = app_file(index);
    if (p)
        *(OSType *)(p + 2) = 0;
}
