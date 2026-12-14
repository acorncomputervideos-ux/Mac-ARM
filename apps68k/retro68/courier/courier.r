/* Courier's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 60, 60, 60 + 170, 60 + 460 },
    noGrowDocProc, visible, goAway, 0, 128, "Courier", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 8, 16, 24, 444 }, StaticText { disabled, "" };
        { 26, 16, 42, 444 }, StaticText { disabled, "" };
        { 44, 16, 60, 444 }, StaticText { disabled, "" };
        { 62, 16, 78, 444 }, StaticText { disabled, "" };
        { 80, 16, 96, 444 }, StaticText { disabled, "" };
        { 98, 16, 114, 444 }, StaticText { disabled, "" };
        { 138, 16, 154, 444 }, StaticText { disabled, "Apple events: the required suite, and some sent to itself" };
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
