/* Gazette's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 50, 40, 50 + 224, 40 + 500 },
    noGrowDocProc, visible, goAway, 0, 128, "Gazette", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 8, 16, 24, 484 }, StaticText { disabled, "" };
        { 26, 16, 42, 484 }, StaticText { disabled, "" };
        { 44, 16, 60, 484 }, StaticText { disabled, "" };
        { 62, 16, 78, 484 }, StaticText { disabled, "" };
        { 80, 16, 96, 484 }, StaticText { disabled, "" };
        { 98, 16, 114, 484 }, StaticText { disabled, "" };
        { 116, 16, 132, 484 }, StaticText { disabled, "" };
        { 134, 16, 150, 484 }, StaticText { disabled, "" };
        { 152, 16, 168, 484 }, StaticText { disabled, "" };
        { 192, 16, 208, 484 }, StaticText { disabled, "International Utilities, Script, Process and Scrap Managers" };
        { 170, 16, 186, 484 }, StaticText { disabled, "" };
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
