/*
 * Control part codes under their later names, for programs built with
 * Retro68 to run on Ninefold. Original; the values are the part codes
 * Retro68's Multiversal Interfaces already give ("Inside Macintosh:
 * Macintosh Toolbox Essentials", chapter 5). kControlIndicatorPart is
 * in Ninefold's MacTypes.h, which this includes.
 */
#ifndef __CONTROLDEFINITIONS__
#define __CONTROLDEFINITIONS__
#include <MacTypes.h>

enum { kControlButtonPart = inButton, kControlCheckBoxPart = inCheckBox, kControlUpButtonPart = inUpButton,
       kControlDownButtonPart = inDownButton, kControlPageUpPart = inPageUp, kControlPageDownPart = inPageDown };

#endif
