/* Wire's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 50, 40, 50 + 268, 40 + 680 },
    noGrowDocProc, visible, goAway, 0, 128, "Wire", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 232, 584, 252, 664 }, Button { enabled, "Again" };
        { 16, 16, 32, 664 }, StaticText { disabled, "" };
        { 40, 16, 56, 664 }, StaticText { disabled, "" };
        { 64, 16, 80, 664 }, StaticText { disabled, "" };
        { 88, 16, 104, 664 }, StaticText { disabled, "" };
        { 112, 16, 128, 664 }, StaticText { disabled, "" };
        { 136, 16, 152, 664 }, StaticText { disabled, "" };
        { 160, 16, 176, 664 }, StaticText { disabled, "" };
        { 184, 16, 200, 664 }, StaticText { disabled, "" };
        { 236, 16, 252, 560 }, StaticText { disabled, "Open Transport: TCP, UDP, names, notifiers" };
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
