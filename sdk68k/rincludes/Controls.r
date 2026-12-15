/*
 * The control template, 'CNTL', for Rez, for programs built with Retro68
 * (its Rez includes have none). Original; the format is the one "Inside
 * Macintosh: Macintosh Toolbox Essentials" gives in chapter 5, and the
 * names are that chapter's: the standard controls' IDs, and, for a
 * pop-up menu control, the value field's title alignments.
 */
#ifndef __CONTROLS_R__
#define __CONTROLS_R__

type 'CNTL'
{
    rect;                                       /* boundsRect */
    integer popupTitleLeftJust = 0, popupTitleCenterJust = 1,
            popupTitleRightJust = 255;          /* value */
    byte invisible, visible;
    fill byte;
    integer;                                    /* max */
    integer;                                    /* min */
    integer pushButProc = 0, checkBoxProc = 1, radioButProc = 2,
            pushButProcUseWFont = 8, checkBoxProcUseWFont = 9,
            radioButProcUseWFont = 10, scrollBarProc = 16,
            popupMenuProc = 1008;               /* procID */
    longint;                                    /* refCon */
    pstring;                                    /* title */
};

#endif
