/* Porter's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 50, 40, 50 + 120, 40 + 560 },
    noGrowDocProc, visible, goAway, 0, 128, "Porter", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 64, 136, 96, 544 }, StaticText { disabled, "" };
        { 100, 136, 116, 544 }, StaticText { disabled, "Drag the crate into the Dock window" };
        { 28, 24, 44, 104 }, StaticText { disabled, "Crate" };
        { 8, 136, 56, 544 }, StaticText { disabled, "" };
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
    512 * 1024,
    512 * 1024
};
