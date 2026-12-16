#pragma once
#include "types.h"

/*
 * The screen saver and Sleep (0.72; docs/DESKTOP.md). Both take over the
 * whole screen from the desktop thread until the mouse moves, a button
 * is pressed or a key is typed; programs wait meanwhile. The screen is
 * put back as it was.
 */
void saver_run(bool sleep);     /* sleep: a dark screen; else stars and a drifting clock */
void saver_idle(void);          /* call often: starts the saver after "desktop.saver" minutes */
