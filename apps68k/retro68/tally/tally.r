/* Tally's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 60, 50, 60 + 220, 50 + 520 },
    noGrowDocProc, visible, goAway, 0, 128, "Tally", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 184, 424, 204, 504 }, Button { enabled, "Again" };
        { 16, 16, 32, 504 }, StaticText { disabled, "" };
        { 40, 16, 56, 504 }, StaticText { disabled, "" };
        { 64, 16, 80, 504 }, StaticText { disabled, "" };
        { 88, 16, 104, 504 }, StaticText { disabled, "" };
        { 112, 16, 128, 504 }, StaticText { disabled, "" };
        { 188, 16, 204, 416 }, StaticText { disabled, "StdCLib, low memory and threads" };
        { 136, 16, 152, 504 }, StaticText { disabled, "" };
        { 160, 16, 176, 504 }, StaticText { disabled, "" };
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
