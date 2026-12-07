/*
 * Small helpers shared by the built-in applications (original): drawing
 * in 0xRRGGBB colours and C strings, and the Save dialog and alerts from
 * the built-in resources ('DLOG' 129, 'ALRT' 130, 140 and 141; tools/mkrom.py).
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/dialogs.h"
#include "toolbox/fonts.h"
#include "vfs.h"
#include "kprintf.h"

enum { ALRT_STOP = 130, ALRT_SAVE_CHANGES = 140, ALRT_NOTE = 141, DLOG_SAVE = 129 };
enum { SV_SAVE = 1, SV_CANCEL = 2, SV_PROMPT = 3, SV_NAME = 4 };

void app_inval(WindowPtr w)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    Rect r;
    GetPortRect(&r);
    InvalRect(&r);
    SetPort(save);
}

void app_set_title(WindowPtr w, const char *s)
{
    Str255 t;
    c2pstr_copy(t, s);
    SetWTitle(w, t);
}

void app_port_rect(WindowPtr w, Rect *r)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    GetPortRect(r);
    SetPort(save);
}

static RGBColor rgbc(uint32_t c)
{
    return (RGBColor){ (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                       (uint16_t)((c & 0xff) * 0x101) };
}

void app_rgb(uint32_t c)
{
    RGBColor k = rgbc(c);
    RGBForeColor(&k);
}

void app_rgb_back(uint32_t c)
{
    RGBColor k = rgbc(c);
    RGBBackColor(&k);
}

Rect app_rect(int l, int t, int r, int b)
{
    Rect x;
    SetRect(&x, (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b);
    return x;
}

void app_text(int h, int v, const char *s)
{
    MoveTo((int16_t)h, (int16_t)v);
    qd_draw_cstring(s);
}

int app_text_width(const char *s)
{
    int n = (int)strlen(s);
    return TextWidth(s, 0, (int16_t)MIN(n, 32767));
}

void app_text_centered(const Rect *r, int v, const char *s)
{
    app_text((r->left + r->right - app_text_width(s)) / 2, v, s);
}

void app_bevel(const Rect *r, bool raised)
{
    app_rgb(raised ? 0xffffff : 0x888888);
    MoveTo(r->left, (int16_t)(r->bottom - 1));
    LineTo(r->left, r->top);
    LineTo((int16_t)(r->right - 1), r->top);
    app_rgb(raised ? 0x888888 : 0xffffff);
    LineTo((int16_t)(r->right - 1), (int16_t)(r->bottom - 1));
    LineTo(r->left, (int16_t)(r->bottom - 1));
    app_rgb(0x000000);
}

static void param(const char *msg)
{
    Str255 t;
    c2pstr_copy(t, msg);
    ParamText(t, NULL, NULL, NULL);
}

void app_alert(const char *msg)
{
    param(msg);
    StopAlert(ALRT_STOP, NULL);
}

void app_note(const char *msg)
{
    param(msg);
    NoteAlert(ALRT_NOTE, NULL);
}

int app_ask_save(const char *doc)
{
    param(doc);
    switch (CautionAlert(ALRT_SAVE_CHANGES, NULL)) {
    case 1:  return 1;
    case 3:  return 2;
    default: return 0;
    }
}

bool app_ask_name(const char *prompt, const char *initial, char *out, int cap)
{
    param(prompt);
    DialogPtr d = GetNewDialog(DLOG_SAVE, 0, kFirstWindowOfClass);
    if (!d)
        return false;
    int16_t type;
    Handle h;
    Rect box;
    Str255 p;
    GetDialogItem(d, SV_NAME, &type, &h, &box);
    c2pstr_copy(p, initial);
    SetDialogItemText(h, p);
    SetDialogCancelItem(d, SV_CANCEL);
    SelectDialogItemText(d, SV_NAME, 0, 32767);
    ShowWindow(d);
    bool ok = false;
    for (;;) {
        int16_t item;
        do
            ModalDialog(NULL, &item);
        while (item != SV_SAVE && item != SV_CANCEL);
        if (item == SV_CANCEL)
            break;
        GetDialogItem(d, SV_NAME, &type, &h, &box);
        GetDialogItemText(h, p);
        int n = p[0];
        const char *bad = NULL;
        if (!n)
            bad = "Please type a name for the document.";
        else if (n >= cap || n > 64)
            bad = "That name is too long.";
        for (int i = 1; i <= n && !bad; i++)
            if (p[i] == '/' || p[i] == ':' || p[i] == '\\')
                bad = "A name can't contain \"/\", \":\" or \"\\\".";
        if (!bad) {
            memcpy(out, p + 1, (size_t)n);
            out[n] = 0;
            ok = true;
            break;
        }
        app_alert(bad);
        SelectDialogItemText(d, SV_NAME, 0, 32767);
    }
    DisposeDialog(d);
    return ok;
}

bool app_documents_folder(char *out, int cap)
{
    for (int i = 0; i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        if (!v || !v->writable)
            continue;
        ksnprintf(out, (size_t)cap, "/%s/Documents", v->name);
        struct vfs_dirent de;
        if (vfs_stat(out, &de) == 0 || vfs_mkdir(out) == 0)
            return true;
    }
    return false;
}

const char *app_leaf(const char *path)
{
    const char *t = path;
    for (const char *s = path; *s; s++)
        if (*s == '/')
            t = s + 1;
    return t;
}

ControlHandle app_track(WindowPtr w, Point local, ControlActionProcPtr action)
{
    ControlHandle c;
    if (!FindControl(local, w, &c))
        return 0;
    return TrackControl(c, local, action) ? c : 0;
}
