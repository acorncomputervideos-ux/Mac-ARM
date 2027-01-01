#pragma once
/* The Indigo menu: the one under the logo, the same in every program
 * (indigomenu.c; docs/DESKTOP.md). */
#include "toolbox/menus.h"

/* The desktop's panels, as proc_request_open is asked for them: AMI_PANEL
 * and the number (src/ui/desktop.c opens them). */
#define AMI_PANEL "\x01"
enum { kPanelAppearance = 1, kPanelDesktop, kPanelSaver, kPanelBluetooth, kPanelControllers, kPanelKeyboard, kPanelSound, kPanelNetwork,
       kPanelSharing, kPanelWiFi, kPanelDateTime, kPanelLauncher, kPanelChooser, kPanelUpdate, kPanelForceQuit, kPanelForgetRecent, kPanelLogin, kPanelAnything };

/* At the start, when the disk is there */
void ami_setup(void);
/* The path of the desk accessory called `name` (case ignored), if there is one */
bool ami_path(const char *name, char *path, int cap);
/* Puts the system's items under the program's own (once) */
void ami_extend(MenuHandle m);
/* The memory from lo to hi goes, with any menus that were in it */
void ami_forget(uint32_t lo, uint32_t hi);
/* A MenuSelect result that is one of them: asks the Finder to open it
 * and is true (the program never sees it) */
bool ami_choose(int32_t result);
