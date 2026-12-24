/* grow.h - a window made another size, for programs with an event loop of
 * their own (1.6; those on app.h have it there). Original. */
#pragma once
/* True if it has another size now: draw it again. `part` is inGrow,
 * inZoomIn or inZoomOut. */
static bool grow_window(WindowPtr w, int part, Point where, int minw, int minh)
{
    if (part == inGrow) {
        Rect limits = { (int16_t)minh, (int16_t)minw, 3000, 4000 };
        int32_t size = GrowWindow(w, where, &limits);
        if (!size)
            return false;
        SizeWindow(w, (int16_t)(size & 0xffff), (int16_t)(size >> 16), true);
    } else {
        if (!TrackBox(w, where, (int16_t)part))
            return false;
        ZoomWindow(w, (int16_t)part, false);
    }
    Rect r;
    SetPort(w);
    GetPortRect(&r);
    EraseRect(&r);
    InvalRect(&r);
    return true;
}
