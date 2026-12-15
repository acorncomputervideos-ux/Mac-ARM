/* Poster's resources (original). */
#include "Processes.r"
#include "Menus.r"

resource 'MENU' (128) { 128, textMenuProc, 0x7FFFFFFD, enabled, apple, { "About Poster\0xC9", noIcon, noKey, noMark, plain; "-", noIcon, noKey, noMark, plain } };
resource 'MENU' (129) { 129, textMenuProc, 0x7FFFFFFF, enabled, "File", {
    "Page Setup\0xC9", noIcon, noKey, noMark, plain;
    "Print\0xC9", noIcon, "P", noMark, plain;
    "-", noIcon, noKey, noMark, plain;
    "Quit", noIcon, "Q", noMark, plain
} };
resource 'MBAR' (128) { { 128, 129 } };

resource 'WIND' (128) {
    { 50, 40, 50 + 330, 40 + 500 }, noGrowDocProc, visible, goAway, 0, "Poster", noAutoCenter
};

resource 'SIZE' (-1) {
    reserved, acceptSuspendResumeEvents, reserved, canBackground, doesActivateOnFGSwitch,
    backgroundAndForeground, dontGetFrontClicks, ignoreChildDiedEvents, is32BitCompatible,
    notHighLevelEventAware, onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
    reserved, reserved, reserved, 512 * 1024, 512 * 1024
};
