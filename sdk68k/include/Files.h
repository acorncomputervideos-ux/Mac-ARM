/*
 * Files.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus HGetVol and DirCreate, the high-level forms
 * of PBHGetVol and PBDirCreate, as Inside Macintosh: Files (chapter 2)
 * gives them.
 */
#ifndef __FILES__
#define __FILES__
#include "Multiverse.h"

static inline OSErr HGetVol(StringPtr volName, short *vRefNum, long *dirID)
{
    WDPBRec pb;
    pb.ioCompletion = 0;
    pb.ioNamePtr = volName;
    OSErr e = PBHGetVolSync(&pb);
    *vRefNum = pb.ioVRefNum;
    *dirID = pb.ioWDDirID;
    return e;
}

static inline OSErr DirCreate(short vRefNum, long parentDirID, ConstStr255Param directoryName, long *createdDirID)
{
    HParamBlockRec pb;
    pb.fileParam.ioCompletion = 0;
    pb.fileParam.ioNamePtr = (StringPtr)directoryName;
    pb.fileParam.ioVRefNum = vRefNum;
    pb.fileParam.ioDirID = parentDirID;
    OSErr e = PBDirCreateSync(&pb);
    *createdDirID = pb.fileParam.ioDirID;
    return e;
}

#endif
