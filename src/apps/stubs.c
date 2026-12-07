#include "apps/app.h"
const struct app app_notepad = { .name = "Note Pad", .width = 200, .height = 200 };
const struct app app_paint = { .name = "Paint", .width = 200, .height = 200 };
const struct app app_datetime = { .name = "Date & Time", .width = 200, .height = 200, .flags = APP_PANEL };
const struct app app_mouse = { .name = "Mouse", .width = 200, .height = 200, .flags = APP_PANEL };
const struct app app_keyboard = { .name = "Keyboard", .width = 200, .height = 200, .flags = APP_PANEL };
const struct app app_console = { .name = "Console", .width = 200, .height = 200 };
bool paint_open_file(const char *path) { return false; }
void panels_settings_loaded(void) {}
