/* Abacus's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 60, 50, 60 + 196, 50 + 420 },
    noGrowDocProc, visible, goAway, 0, 128, "Abacus", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 160, 324, 180, 404 }, Button { enabled, "Again" };
        { 16, 16, 32, 404 }, StaticText { disabled, "" };
        { 40, 16, 56, 404 }, StaticText { disabled, "" };
        { 64, 16, 80, 404 }, StaticText { disabled, "" };
        { 88, 16, 104, 404 }, StaticText { disabled, "" };
        { 112, 16, 128, 404 }, StaticText { disabled, "" };
        { 164, 16, 180, 316 }, StaticText { disabled, "PowerPC code fragments" };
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
    256 * 1024,
    256 * 1024
};
