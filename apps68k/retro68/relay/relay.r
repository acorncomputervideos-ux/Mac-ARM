/* Relay's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 60, 40, 60 + 268, 40 + 680 },
    noGrowDocProc, visible, goAway, 0, 128, "Relay", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 232, 584, 252, 664 }, Button { enabled, "Connect" };
        { 16, 90, 32, 300 }, EditText { enabled, "10.0.0.80:80" };
        { 48, 16, 64, 664 }, StaticText { disabled, "" };
        { 72, 16, 88, 664 }, StaticText { disabled, "" };
        { 96, 16, 112, 664 }, StaticText { disabled, "" };
        { 120, 16, 136, 664 }, StaticText { disabled, "" };
        { 144, 16, 160, 664 }, StaticText { disabled, "" };
        { 16, 16, 32, 84 }, StaticText { disabled, "Address:" };
        { 236, 16, 252, 560 }, StaticText { disabled, "MacTCP: the .IPP driver, TCP and UDP streams, ASRs, the name resolver" };
        { 168, 16, 184, 664 }, StaticText { disabled, "" };
        { 192, 16, 208, 664 }, StaticText { disabled, "" };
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
