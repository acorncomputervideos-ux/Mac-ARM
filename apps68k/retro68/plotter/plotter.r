/* Plotter's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 50, 60, 50 + 272, 60 + 360 },
    noGrowDocProc, visible, goAway, 0, 128, "Plotter", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 8, 16, 24, 344 }, StaticText { disabled, "" };
        { 26, 16, 42, 344 }, StaticText { disabled, "" };
        { 44, 16, 60, 344 }, StaticText { disabled, "" };
        { 62, 16, 78, 344 }, StaticText { disabled, "" };
        { 80, 16, 96, 344 }, StaticText { disabled, "" };
        { 104, 84, 104 + 2 * 64, 84 + 2 * 96 }, UserItem { disabled };
        { 244, 16, 260, 344 }, StaticText { disabled, "68881/68882 instructions, compiled with -m68881" };
    }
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
