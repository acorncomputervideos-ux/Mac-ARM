/* Metronome's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 60, 50, 60 + 100, 50 + 560 },
    noGrowDocProc, visible, goAway, 0, 128, "Metronome", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 64, 464, 84, 544 }, Button { enabled, "Again" };
        { 16, 16, 48, 544 }, StaticText { disabled, "" };
        { 68, 16, 84, 450 }, StaticText { disabled, "The Time Manager and VBL tasks on the 68k" };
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
