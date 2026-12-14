#!/usr/bin/env python3
"""The low-memory accessor functions PowerPC code imports from InterfaceLib
(LMGetTicks, LMSetCurApName and the rest): writes src/mac68k/lowmem_gen.inc.

On a Power Macintosh the system globals keep their 68k addresses in low
memory, and Universal Interfaces' LowMem.h gives PowerPC code functions
to read and write them. Each row is a global as InterfaceLib names it
(without LMGet/LMSet), its address, its type, and which of the two
functions InterfaceLib exports ("G", "S").

Sources: the names, and which exist, are InterfaceLib's exports as
listed by Retro68's import library (libInterfaceLib.a, names only). The
addresses and types are the low-memory lists of Inside Macintosh,
checked against the multiversal interface definitions Retro68 uses
(defs/*.yaml). Where those don't list a global, the address is Inside
Macintosh's alone (marked "IM" below). One place they disagree:
multiversal puts MouseLocation at $82C, which Inside Macintosh gives as
RawMouse; Mouse, the processed location, is $830.

How each kind of global is passed (as LowMem.h declares them):
  a value of 1, 2 or 4 bytes   T LMGetX(void); void LMSetX(T)
  a Point                      Point LMGetX(void); void LMSetX(Point): a
                               structure result, so returned through a
                               pointer the caller passes in r3
  a structure (Rect, Pattern,  void LMGetX(T *); void LMSetX(const T *)
    RGBColor, Cursor)
  a string                     StringPtr LMGetX(void); void LMSetX(ConstStrNParam)
  a byte array or queue header Ptr LMGetX(void); void LMSetX(const void *) (copies it)
  a table of handles or procs  T LMGetX(short i); void LMSetX(T, short i)

Original code.
"""
import sys

ROWS = [
    ("ABusDCE", 0x2DC, "Ptr", "GS"),
    ("ABusGlobals", 0x2D8, "Ptr", "GS"),
    ("ACount", 0xA9A, "INTEGER", "GS"),
    ("ANumber", 0xA98, "INTEGER", "GS"),
    ("ATalkHk2", 0x324, "Ptr", "GS"),  # IM
    ("ApFontID", 0x984, "INTEGER", "GS"),
    ("AppParmHandle", 0xAEC, "Handle", "GS"),
    ("ApplLimit", 0x130, "Ptr", "GS"),
    ("ApplScratch", 0xA78, "Byte[12]", "GS"),
    ("ApplZone", 0x2AA, "THz", "GS"),
    ("AtMenuBottom", 0xA0C, "INTEGER", "GS"),
    ("AuxWinHead", 0xCD0, "AuxWinHandle", "GS"),
    ("BootDrive", 0x210, "INTEGER", "GS"),
    ("BufPtr", 0x10C, "Ptr", "GS"),
    ("BufTgDate", 0x304, "LONGINT", "GS"),
    ("BufTgFBkNum", 0x302, "INTEGER", "GS"),
    ("BufTgFFlg", 0x300, "INTEGER", "GS"),
    ("BufTgFNum", 0x2FC, "LONGINT", "GS"),
    ("CPUFlag", 0x12F, "Byte", "GS"),
    ("CaretTime", 0x2F4, "LONGINT", "GS"),
    ("CrsrBusy", 0x8CD, "Byte", "GS"),
    ("CrsrThresh", 0x8EC, "INTEGER", "GS"),
    ("CurActivate", 0xA64, "WindowPtr", "GS"),
    ("CurApName", 0x910, "Byte[34]", "GS"),
    ("CurApRefNum", 0x900, "INTEGER", "GS"),
    ("CurDeactive", 0xA68, "WindowPtr", "GS"),
    ("CurDirStore", 0x398, "LONGINT", "GS"),
    ("CurJTOffset", 0x934, "INTEGER", "GS"),
    ("CurMap", 0xA5A, "INTEGER", "GS"),
    ("CurPageOption", 0x936, "INTEGER", "GS"),
    ("CurPitch", 0x280, "INTEGER", "GS"),
    ("CurStackBase", 0x908, "Ptr", "GS"),
    ("CurrentA5", 0x904, "Ptr", "GS"),
    ("CursorNew", 0x8CE, "Byte", "GS"),  # IM
    ("DABeeper", 0xA9C, "SoundUPP", "GS"),
    ("DAStrings", 0xAA0, "Handle[4]", "GS"),
    ("DSAlertRect", 0x3F8, "Rect", "GS"),
    ("DSAlertTab", 0x2BA, "Ptr", "GS"),
    ("DSErrCode", 0xAF0, "INTEGER", "GS"),
    ("DTQueue", 0xD92, "QHdr", "GS"),
    ("DefVCBPtr", 0x352, "VCBPtr", "GS"),
    ("DefltStack", 0x322, "LONGINT", "GS"),
    ("DeskCPat", 0xCD8, "PixPatHandle", "GS"),
    ("DeskHook", 0xA6C, "ProcPtr", "GS"),
    ("DeskPattern", 0xA3C, "Pattern", "GS"),
    ("DeviceList", 0x8A8, "GDHandle", "GS"),
    ("DiskFormatingHFSDefaults", 0x39E, "Ptr", "GS"),  # IM
    ("DlgFont", 0xAFA, "INTEGER", "GS"),
    ("DoubleTime", 0x2F0, "LONGINT", "GS"),
    ("DragHook", 0x9F6, "ProcPtr", "GS"),
    ("DragPattern", 0xA34, "Pattern", "GS"),
    ("DrvQHdr", 0x308, "QHdr", "GS"),
    ("EventQueue", 0x14A, "QHdr", "GS"),
    ("ExtStsDT", 0x2BE, "ProcPtr[4]", "GS"),
    ("FCBSPtr", 0x34E, "Ptr", "GS"),
    ("FSFCBLen", 0x3F6, "INTEGER", "GS"),
    ("FSQHdr", 0x360, "QHdr", "G"),
    ("FScaleDisable", 0xA63, "Byte", "GS"),
    ("FinderName", 0x2E0, "Byte[16]", "GS"),
    ("FractEnable", 0xBF4, "Byte", "GS"),
    ("GNEFilter", 0x29A, "ProcPtr", "GS"),  # IM
    ("GZMoveHnd", 0x330, "Handle", "GS"),
    ("GZRootHnd", 0x328, "Handle", "GS"),
    ("GhostWindow", 0xA84, "WindowPtr", "GS"),
    ("GrayRgn", 0x9EE, "RgnHandle", "GS"),
    ("HWCfgFlags", 0xB22, "INTEGER", "GS"),  # IM
    ("HeapEnd", 0x114, "Ptr", "GS"),
    ("HighHeapMark", 0xBAE, "Ptr", "GS"),  # IM
    ("HiliteMode", 0x938, "Byte", "GS"),
    ("HiliteRGB", 0xDA0, "RGBColor", "GS"),
    ("IntlSpec", 0xBA0, "LONGINT", "GS"),
    ("JDTInstall", 0xD9C, "ProcPtr", "GS"),
    ("JFetch", 0x8F4, "Ptr", "GS"),
    ("JIODone", 0x8FC, "Ptr", "GS"),
    ("JStash", 0x8F8, "Ptr", "GS"),
    ("JVBLTask", 0xD28, "ProcPtr", "GS"),
    ("JournalRef", 0x8E8, "INTEGER", "GS"),
    ("KbdLast", 0x218, "Byte", "GS"),
    ("KbdType", 0x21E, "Byte", "GS"),
    ("KeyRepThresh", 0x190, "INTEGER", "GS"),
    ("KeyThresh", 0x18E, "INTEGER", "GS"),
    ("KeyTime", 0x186, "LONGINT", "GS"),  # IM
    ("LastFOND", 0xBC2, "FamRecHandle", "GS"),
    ("LastSPExtra", 0xB4C, "LONGINT", "GS"),
    ("Lo3Bytes", 0x31A, "LONGINT", "GS"),
    ("Lvl2DT", 0x1B2, "ProcPtr[8]", "GS"),
    ("MBTicks", 0x16E, "LONGINT", "GS"),  # IM
    ("MBarEnable", 0xA20, "INTEGER", "GS"),
    ("MBarHeight", 0xBAA, "INTEGER", "GS"),
    ("MBarHook", 0xA2C, "ProcPtr", "GS"),
    ("MMU32Bit", 0xCB2, "Byte", "GS"),
    ("MainDevice", 0x8A4, "GDHandle", "GS"),
    ("MemErr", 0x220, "INTEGER", "GS"),
    ("MemTop", 0x108, "Ptr", "GS"),
    ("MenuCInfo", 0xD50, "MCTableHandle", "GS"),
    ("MenuDisable", 0xB54, "LONGINT", "GS"),
    ("MenuFlash", 0xA24, "INTEGER", "GS"),
    ("MenuHook", 0xA30, "ProcPtr", "GS"),
    ("MenuList", 0xA1C, "Handle", "GS"),
    ("MinStack", 0x31E, "LONGINT", "GS"),
    ("MinusOne", 0xA06, "LONGINT", "GS"),
    ("MouseButtonState", 0x172, "Byte", "GS"),
    ("MouseLocation", 0x830, "Point", "GS"),  # IM (see above)
    ("MouseTemp", 0x828, "Point", "GS"),
    ("OldContent", 0x9EA, "RgnHandle", "GS"),
    ("OldStructure", 0x9E6, "RgnHandle", "GS"),
    ("OneOne", 0xA02, "LONGINT", "GS"),
    ("PaintWhite", 0x9DC, "INTEGER", "GS"),
    ("PortAInfo", 0x290, "Byte", "GS"),
    ("PortBUse", 0x291, "Byte", "GS"),
    ("PrintErr", 0x944, "INTEGER", "GS"),
    ("QDColors", 0x8B0, "Byte", "GS"),
    ("RAMBase", 0x2B2, "Ptr", "GS"),
    ("ROM85", 0x28E, "INTEGER", "GS"),
    ("ROMBase", 0x2AE, "Ptr", "GS"),
    ("ROMFont0", 0x980, "Handle", "GS"),
    ("ROMMapHandle", 0xB06, "Handle", "GS"),  # IM
    ("ROMMapInsert", 0xB9E, "Byte", "GS"),
    ("RawMouseLocation", 0x82C, "Point", "GS"),  # IM
    ("ResErr", 0xA60, "INTEGER", "GS"),
    ("ResErrProc", 0xAF2, "ProcPtr", "GS"),
    ("ResLoad", 0xA5E, "Boolean", "GS"),
    ("ResumeProc", 0xA8C, "ProcPtr", "GS"),
    ("RndSeed", 0x156, "LONGINT", "GS"),
    ("SCCRd", 0x1D8, "Ptr", "GS"),
    ("SCCWr", 0x1DC, "Ptr", "GS"),
    ("SEvtEnb", 0x15C, "Byte", "GS"),
    ("SFSaveDisk", 0x214, "INTEGER", "GS"),
    ("SPATalkA", 0x1F9, "Byte", "GS"),
    ("SPATalkB", 0x1FA, "Byte", "GS"),
    ("SPAlarm", 0x200, "LONGINT", "GS"),
    ("SPClikCaret", 0x209, "Byte", "GS"),
    ("SPConfig", 0x1FB, "Byte", "GS"),
    ("SPFont", 0x204, "INTEGER", "GS"),
    ("SPKbd", 0x206, "Byte", "GS"),
    ("SPMisc2", 0x20B, "Byte", "GS"),
    ("SPPortA", 0x1FC, "INTEGER", "GS"),
    ("SPPortB", 0x1FE, "INTEGER", "GS"),
    ("SPPrint", 0x207, "Byte", "GS"),
    ("SPValid", 0x1F8, "Byte", "GS"),
    ("SPVolCtl", 0x208, "Byte", "GS"),
    ("SaveUpdate", 0x9DA, "INTEGER", "GS"),
    ("SaveVisRgn", 0x9F2, "RgnHandle", "GS"),
    ("ScrDmpEnb", 0x2F8, "Byte", "GS"),
    ("ScrHRes", 0x104, "INTEGER", "GS"),
    ("ScrVRes", 0x102, "INTEGER", "GS"),
    ("ScrapCount", 0x968, "INTEGER", "GS"),
    ("ScrapHandle", 0x964, "Handle", "GS"),
    ("ScrapName", 0x96C, "StringPtr", "GS"),
    ("ScrapSize", 0x960, "LONGINT", "GS"),
    ("ScrapState", 0x96A, "INTEGER", "GS"),
    ("Scratch20", 0x1E4, "Byte[20]", "GS"),
    ("ScrnBase", 0x824, "Ptr", "GS"),
    ("SdVolume", 0x260, "Byte", "GS"),
    ("SoundBase", 0x266, "Ptr", "GS"),
    ("SoundLevel", 0x27F, "Byte", "GS"),
    ("SoundPtr", 0x262, "FTSndRecPtr", "GS"),
    ("StackLowPoint", 0x110, "Ptr", "GS"),  # IM
    ("SynListHandle", 0xD32, "Handle", "GS"),
    ("SysEvtMask", 0x144, "INTEGER", "GS"),
    ("SysFontFam", 0xBA6, "INTEGER", "GS"),
    ("SysFontSize", 0xBA8, "INTEGER", "GS"),
    ("SysMap", 0xA58, "INTEGER", "GS"),
    ("SysMapHndl", 0xA54, "Handle", "GS"),
    ("SysResName", 0xAD8, "Byte[20]", "GS"),
    ("SysZone", 0x2A6, "THz", "GS"),
    ("TEDoText", 0xA70, "ProcPtr", "GS"),
    ("TERecal", 0xA74, "ProcPtr", "GS"),
    ("TEScrpHandle", 0xAB4, "Handle", "GS"),
    ("TEScrpLength", 0xAB0, "INTEGER", "GS"),
    ("TESysJust", 0xBAC, "INTEGER", "GS"),
    ("TheCursor", 0x844, "Cursor", "GS"),  # IM
    ("TheGDevice", 0xCC8, "GDHandle", "GS"),
    ("TheMenu", 0xA26, "INTEGER", "GS"),
    ("TheZone", 0x118, "THz", "GS"),
    ("Ticks", 0x16A, "ULONGINT", "GS"),
    ("Time", 0x20C, "ULONGINT", "GS"),
    ("TimeDBRA", 0xD00, "INTEGER", "GS"),
    ("TimeSCCDB", 0xD02, "INTEGER", "GS"),
    ("TimeSCSIDB", 0xDA6, "INTEGER", "GS"),
    ("TmpResLoad", 0xB9F, "Byte", "GS"),
    ("ToExtFS", 0x3F2, "Ptr", "GS"),
    ("ToolScratch", 0x9CE, "Byte[8]", "GS"),
    ("TopMapHndl", 0xA50, "Handle", "GS"),
    ("TopMenuItem", 0xA0A, "INTEGER", "GS"),
    ("UTableBase", 0x11C, "DCtlHandlePtr", "GS"),
    ("UnitTableEntryCount", 0x1D2, "INTEGER", "GS"),
    ("VBLQueue", 0x160, "QHdr", "GS"),
    ("VCBQHdr", 0x356, "QHdr", "GS"),
    ("VIA", 0x1D4, "Ptr", "GS"),
    ("WMgrPort", 0x9DE, "GrafPtr", "GS"),
    ("WidthListHand", 0x8E4, "Handle", "GS"),
    ("WidthPtr", 0xB10, "WidthTablePtr", "GS"),
    ("WidthTabHandle", 0xB2A, "WidthTableHandle", "GS"),
    ("WindowList", 0x9D6, "WindowPeek", "GS"),
    ("WordRedraw", 0xBA5, "Byte", "GS"),  # IM
]

STRINGS = {"CurApName": 32, "FinderName": 16, "SysResName": 20}   # Str31, Str15, Str19
INDEXED = {"DAStrings", "Lvl2DT", "ExtStsDT"}
STRUCTS = {"Rect": 8, "Pattern": 8, "RGBColor": 6, "Cursor": 68}
SIZES = {"Byte": 1, "Boolean": 1, "INTEGER": 2, "QHdr": 10}


def kind(name, typ):
    """(kind, size, signed) for a row"""
    if name in STRINGS:
        return "LMK_STR", STRINGS[name], 0
    if "[" in typ:
        base, n = typ[:-1].split("[")
        if name in INDEXED:
            return "LMK_INDEX", int(n), 0
        return "LMK_BYTES", int(n) * (1 if base == "Byte" else 4), 0
    if typ == "Point":
        return "LMK_POINT", 4, 0
    if typ in STRUCTS:
        return "LMK_STRUCT", STRUCTS[typ], 0
    if typ == "QHdr":
        return "LMK_BYTES", 10, 0
    return "LMK_VALUE", SIZES.get(typ, 4), int(typ == "INTEGER")


def main(out):
    lines = ["/* Generated by tools/lowmem.py: the low-memory accessors InterfaceLib",
             " * exports, each a get or set of one global. Don't edit. */",
             "static const struct lm_fn { const char *name; uint16_t addr; uint8_t kind, size, set, sign; } lm_fns[] = {"]
    for name, addr, typ, gs in sorted(ROWS):
        k, size, sign = kind(name, typ)
        for op in "GS":
            if op in gs:
                lines.append('    { "LM%set%s", 0x%03X, %s, %d, %d, %d },' % (op, name, addr, k, size, op == "S", sign))
    lines += ["};", "#define LM_COUNT (sizeof lm_fns / sizeof lm_fns[0])", ""]
    open(out, "w").write("\n".join(lines))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "src/mac68k/lowmem_gen.inc")
