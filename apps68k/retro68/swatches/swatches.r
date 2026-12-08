/* Swatches' resources (original). */
#include "Menus.r"
#include "Processes.r"

/* The Colour menu: its definition is MDEF 128. The item names are what
 * MenuKey and the Menu Manager's records use; SwatchMDEF draws swatches. */
resource 'MENU' (130) {
    130, 128;
    allEnabled, enabled;
    "Colour";
    {
        "Red", noIcon, "1", noMark, plain;
        "Orange", noIcon, "2", noMark, plain;
        "Yellow", noIcon, "3", noMark, plain;
        "Green", noIcon, "4", noMark, plain;
        "Teal", noIcon, "5", noMark, plain;
        "Blue", noIcon, "6", noMark, plain;
        "Purple", noIcon, "7", noMark, plain;
        "Brown", noIcon, "8", noMark, plain;
    }
};

/* 68k code: move.l L1(pc),-(sp) / rts / L1: dc.l 0. The application puts
 * the address of its definition at L1 before the definition is used. */
data 'MDEF' (128, locked) {
    $"2F3A 0004 4E75 0000 0000"
};

data 'CDEF' (128, locked) {
    $"2F3A 0004 4E75 0000 0000"
};

resource 'SIZE' (-1) {
    reserved,
    acceptSuspendResumeEvents,
    reserved,
    canBackground,
    doesActivateOnFGSwitch,
    backgroundAndForeground,
    dontGetFrontClicks,
    ignoreChildDiedEvents,
    is32BitCompatible,
    notHighLevelEventAware,
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    128 * 1024,
    128 * 1024
};
