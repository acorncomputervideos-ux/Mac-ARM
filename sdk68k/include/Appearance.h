/*
 * Appearance.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original. Ninefold has no Appearance Manager for 68k
 * programs and does not answer Gestalt 'appr', so a program that checks
 * for it (as it should: the manager arrived with Mac OS 8) takes its
 * classic Toolbox path. These declarations only let such a program build;
 * the calls do nothing and return unimpErr if made anyway.
 */
#pragma once
#include <MacTypes.h>

enum { gestaltAppearanceAttr = 'appr', gestaltAppearanceExists = 0 };

typedef SInt16 ThemeBrush;
typedef SInt16 ThemeTextColor;
enum { kThemeBrushDialogBackgroundActive = 1, kThemeBrushDialogBackgroundInactive = 2 };
enum { kThemeTextColorDialogActive = 1, kThemeTextColorDialogInactive = 2 };

static __inline__ OSErr SetThemeWindowBackground(WindowPtr w, ThemeBrush b, Boolean update)
{
    (void)w, (void)b, (void)update;
    return -4;  /* unimpErr */
}
static __inline__ OSErr SetThemeTextColor(ThemeTextColor c, SInt16 depth, Boolean isColorDev)
{
    (void)c, (void)depth, (void)isColorDev;
    return -4;  /* unimpErr */
}
static __inline__ OSErr RegisterAppearanceClient(void)
{
    return -4;  /* unimpErr */
}
static __inline__ OSErr UnregisterAppearanceClient(void)
{
    return -4;  /* unimpErr */
}
