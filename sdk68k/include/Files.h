/*
 * Files.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus HGetVol and DirCreate, the high-level forms
 * of PBHGetVol and PBDirCreate, as Inside Macintosh: Files (chapter 2)
 * gives them; and (since 0.64) the parameter-block calls in the form
 * Inside Macintosh gives them, PBHGetFInfo(paramBlock, async) and so
 * on, each choosing the Multiversal Sync or Async call.
 */
#ifndef __FILES__
#define __FILES__
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

static __inline__ OSErr HGetVol(StringPtr volName, short *vRefNum, long *dirID)
{
    WDPBRec pb;
    pb.ioCompletion = 0;
    pb.ioNamePtr = volName;
    OSErr e = PBHGetVolSync(&pb);
    *vRefNum = pb.ioVRefNum;
    *dirID = pb.ioWDDirID;
    return e;
}

static __inline__ OSErr DirCreate(short vRefNum, long parentDirID, ConstStr255Param directoryName, long *createdDirID)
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

#ifndef PBAllocate
#define PBAllocate(pb, async) ((async) ? PBAllocateAsync(pb) : PBAllocateSync(pb))
#endif
#ifndef PBCatMove
#define PBCatMove(pb, async) ((async) ? PBCatMoveAsync(pb) : PBCatMoveSync(pb))
#endif
#ifndef PBCatSearch
#define PBCatSearch(pb, async) ((async) ? PBCatSearchAsync(pb) : PBCatSearchSync(pb))
#endif
#ifndef PBClose
#define PBClose(pb, async) ((async) ? PBCloseAsync(pb) : PBCloseSync(pb))
#endif
#ifndef PBCloseWD
#define PBCloseWD(pb, async) ((async) ? PBCloseWDAsync(pb) : PBCloseWDSync(pb))
#endif
#ifndef PBControl
#define PBControl(pb, async) ((async) ? PBControlAsync(pb) : PBControlSync(pb))
#endif
#ifndef PBCreate
#define PBCreate(pb, async) ((async) ? PBCreateAsync(pb) : PBCreateSync(pb))
#endif
#ifndef PBCreateFileIDRef
#define PBCreateFileIDRef(pb, async) ((async) ? PBCreateFileIDRefAsync(pb) : PBCreateFileIDRefSync(pb))
#endif
#ifndef PBDTAddAPPL
#define PBDTAddAPPL(pb, async) ((async) ? PBDTAddAPPLAsync(pb) : PBDTAddAPPLSync(pb))
#endif
#ifndef PBDTAddIcon
#define PBDTAddIcon(pb, async) ((async) ? PBDTAddIconAsync(pb) : PBDTAddIconSync(pb))
#endif
#ifndef PBDTDelete
#define PBDTDelete(pb, async) ((async) ? PBDTDeleteAsync(pb) : PBDTDeleteSync(pb))
#endif
#ifndef PBDTFlush
#define PBDTFlush(pb, async) ((async) ? PBDTFlushAsync(pb) : PBDTFlushSync(pb))
#endif
#ifndef PBDTGetAPPL
#define PBDTGetAPPL(pb, async) ((async) ? PBDTGetAPPLAsync(pb) : PBDTGetAPPLSync(pb))
#endif
#ifndef PBDTGetComment
#define PBDTGetComment(pb, async) ((async) ? PBDTGetCommentAsync(pb) : PBDTGetCommentSync(pb))
#endif
#ifndef PBDTGetIcon
#define PBDTGetIcon(pb, async) ((async) ? PBDTGetIconAsync(pb) : PBDTGetIconSync(pb))
#endif
#ifndef PBDTGetIconInfo
#define PBDTGetIconInfo(pb, async) ((async) ? PBDTGetIconInfoAsync(pb) : PBDTGetIconInfoSync(pb))
#endif
#ifndef PBDTGetInfo
#define PBDTGetInfo(pb, async) ((async) ? PBDTGetInfoAsync(pb) : PBDTGetInfoSync(pb))
#endif
#ifndef PBDTRemoveAPPL
#define PBDTRemoveAPPL(pb, async) ((async) ? PBDTRemoveAPPLAsync(pb) : PBDTRemoveAPPLSync(pb))
#endif
#ifndef PBDTRemoveComment
#define PBDTRemoveComment(pb, async) ((async) ? PBDTRemoveCommentAsync(pb) : PBDTRemoveCommentSync(pb))
#endif
#ifndef PBDTReset
#define PBDTReset(pb, async) ((async) ? PBDTResetAsync(pb) : PBDTResetSync(pb))
#endif
#ifndef PBDTSetComment
#define PBDTSetComment(pb, async) ((async) ? PBDTSetCommentAsync(pb) : PBDTSetCommentSync(pb))
#endif
#ifndef PBDelete
#define PBDelete(pb, async) ((async) ? PBDeleteAsync(pb) : PBDeleteSync(pb))
#endif
#ifndef PBDeleteFileIDRef
#define PBDeleteFileIDRef(pb, async) ((async) ? PBDeleteFileIDRefAsync(pb) : PBDeleteFileIDRefSync(pb))
#endif
#ifndef PBDirCreate
#define PBDirCreate(pb, async) ((async) ? PBDirCreateAsync(pb) : PBDirCreateSync(pb))
#endif
#ifndef PBExchangeFiles
#define PBExchangeFiles(pb, async) ((async) ? PBExchangeFilesAsync(pb) : PBExchangeFilesSync(pb))
#endif
#ifndef PBFlushFile
#define PBFlushFile(pb, async) ((async) ? PBFlushFileAsync(pb) : PBFlushFileSync(pb))
#endif
#ifndef PBFlushVol
#define PBFlushVol(pb, async) ((async) ? PBFlushVolAsync(pb) : PBFlushVolSync(pb))
#endif
#ifndef PBGetCatInfo
#define PBGetCatInfo(pb, async) ((async) ? PBGetCatInfoAsync(pb) : PBGetCatInfoSync(pb))
#endif
#ifndef PBGetEOF
#define PBGetEOF(pb, async) ((async) ? PBGetEOFAsync(pb) : PBGetEOFSync(pb))
#endif
#ifndef PBGetFCBInfo
#define PBGetFCBInfo(pb, async) ((async) ? PBGetFCBInfoAsync(pb) : PBGetFCBInfoSync(pb))
#endif
#ifndef PBGetFInfo
#define PBGetFInfo(pb, async) ((async) ? PBGetFInfoAsync(pb) : PBGetFInfoSync(pb))
#endif
#ifndef PBGetFPos
#define PBGetFPos(pb, async) ((async) ? PBGetFPosAsync(pb) : PBGetFPosSync(pb))
#endif
#ifndef PBGetVInfo
#define PBGetVInfo(pb, async) ((async) ? PBGetVInfoAsync(pb) : PBGetVInfoSync(pb))
#endif
#ifndef PBGetVol
#define PBGetVol(pb, async) ((async) ? PBGetVolAsync(pb) : PBGetVolSync(pb))
#endif
#ifndef PBGetWDInfo
#define PBGetWDInfo(pb, async) ((async) ? PBGetWDInfoAsync(pb) : PBGetWDInfoSync(pb))
#endif
#ifndef PBHCopyFile
#define PBHCopyFile(pb, async) ((async) ? PBHCopyFileAsync(pb) : PBHCopyFileSync(pb))
#endif
#ifndef PBHCreate
#define PBHCreate(pb, async) ((async) ? PBHCreateAsync(pb) : PBHCreateSync(pb))
#endif
#ifndef PBHDelete
#define PBHDelete(pb, async) ((async) ? PBHDeleteAsync(pb) : PBHDeleteSync(pb))
#endif
#ifndef PBHGetDirAccess
#define PBHGetDirAccess(pb, async) ((async) ? PBHGetDirAccessAsync(pb) : PBHGetDirAccessSync(pb))
#endif
#ifndef PBHGetFInfo
#define PBHGetFInfo(pb, async) ((async) ? PBHGetFInfoAsync(pb) : PBHGetFInfoSync(pb))
#endif
#ifndef PBHGetLogInInfo
#define PBHGetLogInInfo(pb, async) ((async) ? PBHGetLogInInfoAsync(pb) : PBHGetLogInInfoSync(pb))
#endif
#ifndef PBHGetVInfo
#define PBHGetVInfo(pb, async) ((async) ? PBHGetVInfoAsync(pb) : PBHGetVInfoSync(pb))
#endif
#ifndef PBHGetVol
#define PBHGetVol(pb, async) ((async) ? PBHGetVolAsync(pb) : PBHGetVolSync(pb))
#endif
#ifndef PBHGetVolParms
#define PBHGetVolParms(pb, async) ((async) ? PBHGetVolParmsAsync(pb) : PBHGetVolParmsSync(pb))
#endif
#ifndef PBHMapID
#define PBHMapID(pb, async) ((async) ? PBHMapIDAsync(pb) : PBHMapIDSync(pb))
#endif
#ifndef PBHMapName
#define PBHMapName(pb, async) ((async) ? PBHMapNameAsync(pb) : PBHMapNameSync(pb))
#endif
#ifndef PBHMoveRename
#define PBHMoveRename(pb, async) ((async) ? PBHMoveRenameAsync(pb) : PBHMoveRenameSync(pb))
#endif
#ifndef PBHOpen
#define PBHOpen(pb, async) ((async) ? PBHOpenAsync(pb) : PBHOpenSync(pb))
#endif
#ifndef PBHOpenDF
#define PBHOpenDF(pb, async) ((async) ? PBHOpenDFAsync(pb) : PBHOpenDFSync(pb))
#endif
#ifndef PBHOpenDeny
#define PBHOpenDeny(pb, async) ((async) ? PBHOpenDenyAsync(pb) : PBHOpenDenySync(pb))
#endif
#ifndef PBHOpenRF
#define PBHOpenRF(pb, async) ((async) ? PBHOpenRFAsync(pb) : PBHOpenRFSync(pb))
#endif
#ifndef PBHRename
#define PBHRename(pb, async) ((async) ? PBHRenameAsync(pb) : PBHRenameSync(pb))
#endif
#ifndef PBHRstFLock
#define PBHRstFLock(pb, async) ((async) ? PBHRstFLockAsync(pb) : PBHRstFLockSync(pb))
#endif
#ifndef PBHSetDirAccess
#define PBHSetDirAccess(pb, async) ((async) ? PBHSetDirAccessAsync(pb) : PBHSetDirAccessSync(pb))
#endif
#ifndef PBHSetFInfo
#define PBHSetFInfo(pb, async) ((async) ? PBHSetFInfoAsync(pb) : PBHSetFInfoSync(pb))
#endif
#ifndef PBHSetFLock
#define PBHSetFLock(pb, async) ((async) ? PBHSetFLockAsync(pb) : PBHSetFLockSync(pb))
#endif
#ifndef PBHSetVol
#define PBHSetVol(pb, async) ((async) ? PBHSetVolAsync(pb) : PBHSetVolSync(pb))
#endif
#ifndef PBKillIO
#define PBKillIO(pb, async) ((async) ? PBKillIOAsync(pb) : PBKillIOSync(pb))
#endif
#ifndef PBLockRange
#define PBLockRange(pb, async) ((async) ? PBLockRangeAsync(pb) : PBLockRangeSync(pb))
#endif
#ifndef PBOpen
#define PBOpen(pb, async) ((async) ? PBOpenAsync(pb) : PBOpenSync(pb))
#endif
#ifndef PBOpenDF
#define PBOpenDF(pb, async) ((async) ? PBOpenDFAsync(pb) : PBOpenDFSync(pb))
#endif
#ifndef PBOpenRF
#define PBOpenRF(pb, async) ((async) ? PBOpenRFAsync(pb) : PBOpenRFSync(pb))
#endif
#ifndef PBOpenWD
#define PBOpenWD(pb, async) ((async) ? PBOpenWDAsync(pb) : PBOpenWDSync(pb))
#endif
#ifndef PBRead
#define PBRead(pb, async) ((async) ? PBReadAsync(pb) : PBReadSync(pb))
#endif
#ifndef PBRename
#define PBRename(pb, async) ((async) ? PBRenameAsync(pb) : PBRenameSync(pb))
#endif
#ifndef PBResolveFileIDRef
#define PBResolveFileIDRef(pb, async) ((async) ? PBResolveFileIDRefAsync(pb) : PBResolveFileIDRefSync(pb))
#endif
#ifndef PBRstFLock
#define PBRstFLock(pb, async) ((async) ? PBRstFLockAsync(pb) : PBRstFLockSync(pb))
#endif
#ifndef PBSetCatInfo
#define PBSetCatInfo(pb, async) ((async) ? PBSetCatInfoAsync(pb) : PBSetCatInfoSync(pb))
#endif
#ifndef PBSetEOF
#define PBSetEOF(pb, async) ((async) ? PBSetEOFAsync(pb) : PBSetEOFSync(pb))
#endif
#ifndef PBSetFInfo
#define PBSetFInfo(pb, async) ((async) ? PBSetFInfoAsync(pb) : PBSetFInfoSync(pb))
#endif
#ifndef PBSetFLock
#define PBSetFLock(pb, async) ((async) ? PBSetFLockAsync(pb) : PBSetFLockSync(pb))
#endif
#ifndef PBSetFPos
#define PBSetFPos(pb, async) ((async) ? PBSetFPosAsync(pb) : PBSetFPosSync(pb))
#endif
#ifndef PBSetFVers
#define PBSetFVers(pb, async) ((async) ? PBSetFVersAsync(pb) : PBSetFVersSync(pb))
#endif
#ifndef PBSetVInfo
#define PBSetVInfo(pb, async) ((async) ? PBSetVInfoAsync(pb) : PBSetVInfoSync(pb))
#endif
#ifndef PBSetVol
#define PBSetVol(pb, async) ((async) ? PBSetVolAsync(pb) : PBSetVolSync(pb))
#endif
#ifndef PBStatus
#define PBStatus(pb, async) ((async) ? PBStatusAsync(pb) : PBStatusSync(pb))
#endif
#ifndef PBUnlockRange
#define PBUnlockRange(pb, async) ((async) ? PBUnlockRangeAsync(pb) : PBUnlockRangeSync(pb))
#endif
#ifndef PBWrite
#define PBWrite(pb, async) ((async) ? PBWriteAsync(pb) : PBWriteSync(pb))
#endif

#endif
