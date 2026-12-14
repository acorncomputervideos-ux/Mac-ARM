/* Telegraph's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 300, 60, 300 + 196, 60 + 460 },
    noGrowDocProc, visible, goAway, 0, 128, "Telegraph", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 160, 16, 180, 116 }, Button { enabled, "Ping Courier" };
        { 160, 126, 180, 226 }, Button { enabled, "Send a Note" };
        { 160, 236, 180, 336 }, Button { enabled, "Open Letter" };
        { 160, 346, 180, 446 }, Button { enabled, "Quit Courier" };
        { 8, 16, 24, 444 }, StaticText { disabled, "" };
        { 32, 16, 48, 444 }, StaticText { disabled, "" };
        { 50, 16, 66, 444 }, StaticText { disabled, "" };
        { 68, 16, 84, 444 }, StaticText { disabled, "" };
        { 86, 16, 102, 444 }, StaticText { disabled, "" };
        { 126, 16, 142, 444 }, StaticText { disabled, "Apple events to another application and to the Finder" };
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
    isHighLevelEventAware,
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    128 * 1024,
    128 * 1024
};
