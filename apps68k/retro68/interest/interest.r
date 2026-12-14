/* Interest's resources (original). */
#include "Processes.r"

resource 'DLOG' (128) {
    { 60, 60, 60 + 236, 60 + 340 },
    noGrowDocProc, visible, goAway, 0, 128, "Interest", noAutoCenter
};

resource 'DITL' (128) {
    {
        { 200, 236, 220, 324 }, Button { enabled, "Calculate" };
        { 16, 16, 32, 156 }, StaticText { disabled, "Loan amount:" };
        { 16, 164, 32, 324 }, EditText { enabled, "100000" };
        { 42, 16, 58, 156 }, StaticText { disabled, "Yearly rate (%):" };
        { 42, 164, 58, 324 }, EditText { enabled, "6.5" };
        { 68, 16, 84, 156 }, StaticText { disabled, "Years:" };
        { 68, 164, 84, 324 }, EditText { enabled, "30" };
        { 100, 16, 116, 324 }, StaticText { disabled, "" };
        { 120, 16, 136, 324 }, StaticText { disabled, "" };
        { 140, 16, 156, 324 }, StaticText { disabled, "" };
        { 160, 16, 176, 324 }, StaticText { disabled, "" };
        { 204, 16, 220, 228 }, StaticText { disabled, "80-bit SANE arithmetic" };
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
