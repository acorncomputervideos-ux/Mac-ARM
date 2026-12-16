#pragma once
/*
 * The Drag Manager for native applications (0.66) - original code,
 * written from Inside Macintosh: Drag and Drop. No Apple code or headers.
 *
 * The same Drag Manager 68k and PowerPC programs use (src/mac68k/
 * dragmgr.inc), with the same names, arguments, messages and result
 * codes: a native program's window takes drags from any program and from
 * the Finder, and its drags go to any program's windows and to the
 * Finder. Its handlers are ordinary C functions; they run as their own
 * program (its port, resource files and heap), whoever is dragging.
 *
 * What is Ninefold's own: a DragRef is a small block in the heap of the
 * program that made the drag, as for 68k programs. A native sender gives
 * its data when it adds a flavour, or promises it with data NULL (0.70;
 * before, NULL was an empty flavour): the send procedure it set with
 * SetDragSendProc is called, as the sender, when a receiver (or the
 * Finder) asks for the data, and gives it with SetDragItemFlavorData. A
 * promise not kept reads as cantGetFlavorErr. The drop
 * location is an AEDesc (src/toolbox/nfaevents.h). A handler must not
 * quit its program (ExitToShell) while it runs.
 */
#include "toolbox/mactypes.h"
#include "toolbox/quickdraw.h"
#include "toolbox/eventmgr.h"
#include "toolbox/windows.h"
#ifndef NFDRAG_CORE                     /* the Drag Manager itself (dragmgr.inc) has its own AEDesc */
#include "toolbox/nfaevents.h"
#endif

typedef uint32_t DragRef;
typedef uint32_t ItemReference;
typedef uint32_t FlavorType;
typedef uint32_t FlavorFlags;
typedef uint32_t DragAttributes;
typedef int16_t DragTrackingMessage;

enum {
    kDragTrackingEnterHandler = 1, kDragTrackingEnterWindow = 2, kDragTrackingInWindow = 3,
    kDragTrackingLeaveWindow = 4, kDragTrackingLeaveHandler = 5,
};
enum { kDragHasLeftSenderWindow = 1, kDragInsideSenderApplication = 2, kDragInsideSenderWindow = 4 };
enum {
    flavorSenderOnly = 1, flavorSenderTranslated = 2, flavorNotSaved = 4, flavorSystemTranslated = 0x100,
};
enum {
    badDragRefErr = -1850, badDragItemErr = -1851, badDragFlavorErr = -1852, duplicateFlavorErr = -1853,
    cantGetFlavorErr = -1854, duplicateHandlerErr = -1855, handlerNotFoundErr = -1856, dragNotAcceptedErr = -1857,
};
/* 'hfs ': a file (an HFSFlavor: type, creator, Finder flags, then a Mac
 * FSSpec, 80 bytes big-endian); 'TEXT': text; 'clnm': a clipping's name */
#define flavorTypeHFS FOUR_CC('h', 'f', 's', ' ')
#define flavorTypePromiseHFS FOUR_CC('p', 'h', 'f', 's')
#define kFlavorTypeClippingName FOUR_CC('c', 'l', 'n', 'm')

typedef OSErr (*DragTrackingHandlerProcPtr)(DragTrackingMessage message, WindowPtr theWindow, void *handlerRefCon,
                                            DragRef theDrag);
typedef OSErr (*DragReceiveHandlerProcPtr)(WindowPtr theWindow, void *handlerRefCon, DragRef theDrag);
typedef OSErr (*DragSendDataProcPtr)(FlavorType theType, void *dragSendRefCon, ItemReference theItemRef,
                                     DragRef theDrag);

/* handlers of one window, or (window NULL) of all the program's windows */
OSErr InstallTrackingHandler(DragTrackingHandlerProcPtr trackingHandler, WindowPtr theWindow, void *handlerRefCon);
OSErr InstallReceiveHandler(DragReceiveHandlerProcPtr receiveHandler, WindowPtr theWindow, void *handlerRefCon);
OSErr RemoveTrackingHandler(DragTrackingHandlerProcPtr trackingHandler, WindowPtr theWindow);
OSErr RemoveReceiveHandler(DragReceiveHandlerProcPtr receiveHandler, WindowPtr theWindow);

OSErr NewDrag(DragRef *theDrag);
OSErr DisposeDrag(DragRef theDrag);
OSErr AddDragItemFlavor(DragRef theDrag, ItemReference theItemRef, FlavorType theType, const void *dataPtr,
                        int32_t dataSize, FlavorFlags theFlags);
OSErr SetDragItemFlavorData(DragRef theDrag, ItemReference theItemRef, FlavorType theType, const void *dataPtr,
                            int32_t dataSize, uint32_t dataOffset);
/* follows the mouse until the button comes up: noErr if a window or the
 * Finder took the drag, else dragNotAcceptedErr */
OSErr TrackDrag(DragRef theDrag, const EventRecord *theEvent, RgnHandle theRegion);
OSErr SetDragSendProc(DragRef theDrag, DragSendDataProcPtr sendProc, void *dragSendRefCon);

OSErr CountDragItems(DragRef theDrag, uint16_t *numItems);
OSErr GetDragItemReferenceNumber(DragRef theDrag, uint16_t index, ItemReference *theItemRef);
OSErr CountDragItemFlavors(DragRef theDrag, ItemReference theItemRef, uint16_t *numFlavors);
OSErr GetFlavorType(DragRef theDrag, ItemReference theItemRef, uint16_t index, FlavorType *theType);
OSErr GetFlavorFlags(DragRef theDrag, ItemReference theItemRef, FlavorType theType, FlavorFlags *theFlags);
OSErr GetFlavorDataSize(DragRef theDrag, ItemReference theItemRef, FlavorType theType, int32_t *dataSize);
OSErr GetFlavorData(DragRef theDrag, ItemReference theItemRef, FlavorType theType, void *dataPtr, int32_t *dataSize,
                    uint32_t dataOffset);
OSErr GetDragItemBounds(DragRef theDrag, ItemReference theItemRef, Rect *itemBounds);
OSErr SetDragItemBounds(DragRef theDrag, ItemReference theItemRef, const Rect *itemBounds);
#ifndef NFDRAG_CORE
/* where the drag was dropped: for the Finder, a 'fss ' descriptor of the
 * folder (its handle belongs to the program that made the drag) */
OSErr GetDropLocation(DragRef theDrag, AEDesc *dropLocation);
#endif
OSErr GetDragAttributes(DragRef theDrag, DragAttributes *flags);
OSErr GetDragMouse(DragRef theDrag, Point *mouse, Point *pinnedMouse);
OSErr GetDragOrigin(DragRef theDrag, Point *initialMouse);
OSErr GetDragModifiers(DragRef theDrag, int16_t *modifiers, int16_t *mouseDownModifiers, int16_t *mouseUpModifiers);

/* a frame three pixels wide inside (or outside) the region, in the
 * window being tracked */
OSErr ShowDragHilite(DragRef theDrag, RgnHandle hiliteFrame, bool inside);
OSErr HideDragHilite(DragRef theDrag);
OSErr UpdateDragHilite(DragRef theDrag, RgnHandle updateRgn);
OSErr GetDragHiliteColor(WindowPtr window, RGBColor *color);
/* after a mouse-down: true once the mouse has moved 4 pixels or more
 * with the button down, false if the button came up first */
bool WaitMouseMoved(Point initialMouse);
