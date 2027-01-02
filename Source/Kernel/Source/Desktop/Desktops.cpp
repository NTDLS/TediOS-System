////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOPS_CPP_
#define _DESKTOPS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktops, see Desktops.h.

    Each desktop has an image of its whole screen (pScreen). Only what can be seen is copied to it, see DrawVisible():
        of each form the parts that no form above it covers, and the background color where there is no form. So
        each pixel is written once, and a form behind others costs next to nothing. What changed is then copied to the
        screen, if the console of the desktop is in front.
    When a form moves, opens or closes, its area is made again (Compose()). When a process draws in its form, only
        the visible parts of that form change (DrawForm()).
    The process and the kernel share the pixels of a form, see Paging_MapShared(). They belong to the address space of
        the process: when it exits they are freed with it, so only its own calls free them before that. The view that the
        kernel has of them goes with the form, see Paging_UnmapView().
    The forms of a desktop are in one list from the bottom up, in three layers: FORM_BOTTOM, normal, FORM_TOPMOST.
    gDisplayLock (see Consoles.h) covers all of it, except the queues of events: those have a KLOCK, because a console tells its host about new text,
        and that has only the lock of the text. A process makes its queue itself, and it goes with the process.
    The input thread waits until the console in front is a desktop and has a key or mouse event, and puts it in the
        queue of the process of the form it is for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "Desktops.h"

#include "../Core/Loader.H"
#include "../Core/MemoryManager.h"
#include "../Core/Paging.H"
#include "../Core/Scheduler.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INPUT_STACK_SIZE	16384
#define MAX_EVENTS			512		//In the queue of one process. Then the oldest ones are dropped: a client of RDP can type a lot while it is busy.
#define MAX_FORM_SIZE		4096	//Width and height, in pixels.
#define PREVIEW_OPACITY		80		//Of 256.
#define PREVIEW_BORDER		2

//Each form above replaces one part by at most four, so this is always enough.
#define PARTS_FOR(uForms)	((uForms) * 3 + 1)

#define LAYER_BOTTOM		0
#define LAYER_NORMAL		1
#define LAYER_TOPMOST		2

struct _tag_Desktop;

typedef struct _tag_Kernel_Form {
	uint uId;
	uint uProcessId;
	struct _tag_Desktop *pDesktop;
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
	uint uFlags;				//FORM_*
	uint uState;				//FORMSTATE_*
	uint uPointer;				//POINTER_*, see SYS_FORM_SETPOINTER.
	char sTitle[FORM_TITLE_SIZE];
	uint *pIcon;				//FORM_ICON_SIZE * FORM_ICON_SIZE, NULL for none.
	uint uIcon;					//See SYSFORMINFO.
	SYSTRAYICON *pTray;			//NULL for none.
	uint uTray;					//See SYSFORMINFO.
	uint *pPixels;				//uWidth * uHeight, line by line. The process draws in them too, at uProcessPixels.
	uintptr_t uProcessPixels;
	struct _tag_Kernel_Form *pAbove; //The next one up, NULL for the top one.
} KFORM;

typedef struct _tag_Desktop {
	uint uId;
	uint uOwnerId;
	VCONSOLE *pConsole;
	uint uWidth;
	uint uHeight;
	uint uOwnWidth;				//What its owner has set. It has another size while a remote user has asked for one.
	uint uOwnHeight;
	uint uBeforeWidth;			//The own size before the last change of it.
	uint uBeforeHeight;
	bool bOwnSize;				//Set while there was a remote user: it counts until that one asks again.
	uint uColor;				//Of the background.
	int iWorkX;					//What maximized forms get, see SYS_DESKTOP_SETWORKAREA.
	int iWorkY;
	uint uWorkWidth;
	uint uWorkHeight;
	uint *pScreen;				//The whole screen, as it can be seen.
	KFORM *pBottom;				//All forms, from the bottom up.
	KFORM *pActive;				//Gets the keys, NULL if no form can be seen.
	KFORM *pCapture;			//Gets the mouse while a button is down.
	KFORM *pHover;				//The form under the pointer, for FORMEVENT_MOUSELEAVE.
	uint uButtons;				//Of the mouse, that are down.
	KFORM *pDragSource;			//Files are dragged from it, see SYS_DRAG_START. NULL if there are none.
	KFORM *pDragTarget;			//The form that they are over.
	uint uDragButton;
	bool bSwitching;			//Since Alt+Tab: its owner gets all keys until Alt is released.
	KFORM *pPreviewForm;		//The one that is dragged, NULL without a preview. See SYS_FORM_SETPREVIEW.
	FORMPREVIEW Preview;
	struct _tag_Desktop *pNext;
} DESKTOP;

typedef struct _tag_Event_Queue {
	uint uProcessId;
	FORMEVENT Events[MAX_EVENTS]; //The oldest one first.
	uint uCount;
	WAITQUEUE Queue;			//Woken for every new event.
	struct _tag_Event_Queue *pNext;
} EVENTQUEUE;

//A part of the screen that DrawVisible() still has to look at.
typedef struct _tag_Screen_Part {
	int iLeft;
	int iTop;
	int iRight;					//The first column and line after it.
	int iBottom;
	const KFORM *pAbove;		//The forms from this one up may cover it. The ones below it do not.
} SCREENPART;

static SCREENPART *gParts;		//A stack, with space for PARTS_FOR(gFormCount).
static uint gPartsSize;
static uint gFormCount;			//On all desktops.

static DESKTOP *gDesktops;
static EVENTQUEUE *gQueues;
static KLOCK gEventLock;		//For gQueues and the events in them.

//What the keyboard asks for all the time, without a lock.
static volatile bool gDesktopInFront;
static volatile uint gFrontProcess;
static uint gNextDesktopId = 1;
static uint gNextFormId = 1;

//What is dragged, or was dragged last: whoever gets it can still ask for it. With gDisplayLock.
static void *gDragData;
static uint gDragBytes;
static uint gDragId;
static int gMouseX;			//Where the mouse was last, for UpdatePointer().
static int gMouseY;

//What the user at another system wants, see RemoteScreen.h. 0 if there is none.
static uint gRemoteWidth;
static uint gRemoteHeight;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Finding things.

static DESKTOP *FindDesktop(uint uId)
{
	DESKTOP *pDesktop = gDesktops;
	while(pDesktop && pDesktop->uId != uId)
	{
		pDesktop = pDesktop->pNext;
	}
	return pDesktop;
}

static bool FollowRemote(DESKTOP *pDesktop);

static DESKTOP *CurrentDesktop(void)
{
	const uint uId = CurrentProcess()->uDesktop;
	return uId ? FindDesktop(uId) : NULL;
}

//The desktop in front, or else the first one. NULL if there is none.
static DESKTOP *FrontDesktop(void)
{
	DESKTOP *pFound = gDesktops;
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		pFound = (pDesktop->pConsole == Consoles::Front()) ? pDesktop : pFound;
	}
	return pFound;
}

//For looking at a desktop, and bringing its forms to the front: a process that is on none can do that with the one in front.
static DESKTOP *SeenDesktop(void)
{
	return CurrentProcess()->uDesktop ? CurrentDesktop() : FrontDesktop();
}

static KFORM *FindForm(uint uId)
{
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		for(KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
		{
			if(pForm->uId == uId)
			{
				return pForm;
			}
		}
	}
	return NULL;
}

//A form that the current process may change: its own, or with bOwner any form of the desktop it owns.
static KFORM *GetForm(uint uId, bool bOwner)
{
	KFORM *pForm = FindForm(uId);
	if(!pForm)
	{
		return NULL;
	}
	const uint uProcessId = CurrentProcessId();
	if(pForm->uProcessId == uProcessId || (bOwner && pForm->pDesktop->uOwnerId == uProcessId))
	{
		return pForm;
	}
	return NULL;
}

static bool IsVisible(const KFORM *pForm)
{
	return pForm->uState != FORMSTATE_HIDDEN && pForm->uState != FORMSTATE_MINIMIZED;
}

static uint LayerOf(const KFORM *pForm)
{
	return (pForm->uFlags & FORM_BOTTOM) ? LAYER_BOTTOM : (pForm->uFlags & FORM_TOPMOST) ? LAYER_TOPMOST : LAYER_NORMAL;
}

static void CopyTitle(char *sOut, const char *sIn)
{
	uint uLength = 0;
	while(sIn[uLength] && uLength < FORM_TITLE_SIZE - 1)
	{
		sOut[uLength] = sIn[uLength];
		uLength++;
	}
	sOut[uLength] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Events.

//With gEventLock. The queue of the current process stays as long as the process.
static EVENTQUEUE *GetQueue(uint uProcessId, bool bCreate)
{
	EVENTQUEUE *pQueue = gQueues;
	while(pQueue && pQueue->uProcessId != uProcessId)
	{
		pQueue = pQueue->pNext;
	}
	if(!pQueue && bCreate)
	{
		pQueue = (EVENTQUEUE *)calloc(1, sizeof(EVENTQUEUE));
		if(pQueue)
		{
			pQueue->uProcessId = uProcessId;
			pQueue->pNext = gQueues;
			gQueues = pQueue;
		}
	}
	return pQueue;
}

static bool IsMove(const FORMEVENT *pEvent)
{
	return pEvent->uType == FORMEVENT_DRAG || (pEvent->uType == FORMEVENT_MOUSE && pEvent->Mouse.uChanged == 0 && pEvent->Mouse.iWheel == 0);
}

//Puts an event in the queue of a process. Movements of the mouse in a row become one event.
static void Post(uint uProcessId, const FORMEVENT *pEvent)
{
	const uint uFlags = KLock_Acquire(&gEventLock);
	EVENTQUEUE *pQueue = GetQueue(uProcessId, false);
	if(!pQueue)
	{
		KLock_Release(&gEventLock, uFlags);
		return; //It has ended.
	}

	FORMEVENT *pLast = (pQueue->uCount > 0) ? &pQueue->Events[pQueue->uCount - 1] : NULL;
	if(pLast && IsMove(pLast) && IsMove(pEvent) && pLast->uForm == pEvent->uForm && pLast->uType == pEvent->uType)
	{
		memcpy(pLast, pEvent, sizeof(FORMEVENT));
	}
	else{
		if(pQueue->uCount == MAX_EVENTS)
		{
			pQueue->uCount--;
			memmove(&pQueue->Events[0], &pQueue->Events[1], pQueue->uCount * sizeof(FORMEVENT));
		}
		memcpy(&pQueue->Events[pQueue->uCount++], pEvent, sizeof(FORMEVENT));
	}
	Scheduler::WakeAll(&pQueue->Queue);
	KLock_Release(&gEventLock, uFlags);
}

//Makes the queue of the current process. NULL without memory.
static EVENTQUEUE *OwnQueue(void)
{
	const uint uFlags = KLock_Acquire(&gEventLock);
	EVENTQUEUE *pQueue = GetQueue(CurrentProcessId(), true);
	KLock_Release(&gEventLock, uFlags);
	return pQueue;
}

static void PostSimple(const KFORM *pForm, uint uType, uint uData)
{
	FORMEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = uType;
	Event.uForm = pForm->uId;
	Event.uData = uData;
	Post(pForm->uProcessId, &Event);
}

//Tells the owner of the desktop that something about one of its forms changed, for the taskbar.
static void NotifyOwner(const DESKTOP *pDesktop, uint uForm)
{
	FORMEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = FORMEVENT_DESKTOP;
	Event.uForm = uForm;
	Post(pDesktop->uOwnerId, &Event);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing.

//Copies a part of the image of the desktop to the screen, if the desktop is in front.
static void ShowPart(const DESKTOP *pDesktop, const SCREENPART *pPart)
{
	if(pDesktop->pConsole != Consoles::Front())
	{
		return;
	}
	GRAPHICSIMAGE Image;
	Image.pPixels = pDesktop->pScreen;
	Image.uX = pPart->iLeft;
	Image.uY = pPart->iTop;
	Image.uWidth = pPart->iRight - pPart->iLeft;
	Image.uHeight = pPart->iBottom - pPart->iTop;
	if(Graphics->IsValid(&Image))
	{
		Graphics->Draw(&Image);
	}
}

//Makes the part smaller, so that it is inside the rectangle. False if nothing is left.
static bool Clip(SCREENPART *pPart, int iX, int iY, uint uWidth, uint uHeight)
{
	const int iRight = iX + (int)uWidth;
	const int iBottom = iY + (int)uHeight;
	pPart->iLeft = (pPart->iLeft > iX) ? pPart->iLeft : iX;
	pPart->iTop = (pPart->iTop > iY) ? pPart->iTop : iY;
	pPart->iRight = (pPart->iRight < iRight) ? pPart->iRight : iRight;
	pPart->iBottom = (pPart->iBottom < iBottom) ? pPart->iBottom : iBottom;
	return pPart->iLeft < pPart->iRight && pPart->iTop < pPart->iBottom;
}

//Mixes its color with what was just copied to this part of the image of the desktop. Each pixel is copied once, so it is mixed once.
static void DrawPreview(DESKTOP *pDesktop, const SCREENPART *pPart)
{
	const FORMPREVIEW *pPreview = &pDesktop->Preview;
	SCREENPART Area = *pPart;
	if(!Clip(&Area, pPreview->iX, pPreview->iY, pPreview->uWidth, pPreview->uHeight))
	{
		return;
	}
	const int iRight = pPreview->iX + (int)pPreview->uWidth - PREVIEW_BORDER;
	const int iBottom = pPreview->iY + (int)pPreview->uHeight - PREVIEW_BORDER;
	const uint uOddParts = (pPreview->uColor & 0x00FF00FF) * PREVIEW_OPACITY;	//Red and blue, and green, each with room for a product.
	const uint uGreen = (pPreview->uColor & 0x0000FF00) * PREVIEW_OPACITY;
	for(int iLine = Area.iTop; iLine < Area.iBottom; iLine++)
	{
		uint *pOut = pDesktop->pScreen + iLine * pDesktop->uWidth;
		const bool bBorderLine = iLine < pPreview->iY + PREVIEW_BORDER || iLine >= iBottom;
		for(int iColumn = Area.iLeft; iColumn < Area.iRight; iColumn++)
		{
			const uint uOld = pOut[iColumn];
			const bool bBorder = bBorderLine || iColumn < pPreview->iX + PREVIEW_BORDER || iColumn >= iRight;
			pOut[iColumn] = bBorder ? pPreview->uColor
				: ((((uOld & 0x00FF00FF) * (256 - PREVIEW_OPACITY) + uOddParts) >> 8) & 0x00FF00FF)
				| ((((uOld & 0x0000FF00) * (256 - PREVIEW_OPACITY) + uGreen) >> 8) & 0x0000FF00);
		}
	}
}

//Copies the pixels of the form to the image of the desktop, or the background color if pForm is NULL.
static void CopyPart(DESKTOP *pDesktop, const KFORM *pForm, const SCREENPART *pPart)
{
	const uint uWidth = pPart->iRight - pPart->iLeft;
	for(int iLine = pPart->iTop; iLine < pPart->iBottom; iLine++)
	{
		uint *pOut = pDesktop->pScreen + iLine * pDesktop->uWidth + pPart->iLeft;
		if(pForm)
		{
			memcpy(pOut, pForm->pPixels + (iLine - pForm->iY) * pForm->uWidth + (pPart->iLeft - pForm->iX),
				uWidth * sizeof(uint));
			continue;
		}
		for(uint uPixel = 0; uPixel < uWidth; uPixel++)
		{
			pOut[uPixel] = pDesktop->uColor;
		}
	}
	if(pDesktop->pPreviewForm && pDesktop->pPreviewForm != pForm)
	{
		DrawPreview(pDesktop, pPart);
	}
}

//Makes the stack of DrawVisible() large enough for one more form. False without memory.
static bool ReserveParts(void)
{
	const uint uNeeded = PARTS_FOR(gFormCount + 1);
	if(uNeeded > gPartsSize)
	{
		SCREENPART *pParts = (SCREENPART *)malloc(uNeeded * 2 * sizeof(SCREENPART)); //Not again for every form.
		if(!pParts)
		{
			return false;
		}
		if(gParts)
		{
			free(gParts);
		}
		gParts = pParts;
		gPartsSize = uNeeded * 2;
	}
	return true;
}

static void PushPart(uint *pCount, int iLeft, int iTop, int iRight, int iBottom, const KFORM *pAbove)
{
	if(iLeft < iRight && iTop < iBottom)
	{
		SCREENPART *pPart = &gParts[(*pCount)++];
		pPart->iLeft = iLeft;
		pPart->iTop = iTop;
		pPart->iRight = iRight;
		pPart->iBottom = iBottom;
		pPart->pAbove = pAbove;
	}
}

//Draws what can be seen of a form in the area, in the image of the desktop and with bShow also on the screen. With NULL
//	for the form, the background. A part that a form above covers is split into what is left around that form.
static void DrawVisible(DESKTOP *pDesktop, const KFORM *pForm, const SCREENPART *pArea, bool bShow)
{
	SCREENPART Part = *pArea;
	if(pForm && !Clip(&Part, pForm->iX, pForm->iY, pForm->uWidth, pForm->uHeight))
	{
		return;
	}

	uint uCount = 0;
	PushPart(&uCount, Part.iLeft, Part.iTop, Part.iRight, Part.iBottom, pForm ? pForm->pAbove : pDesktop->pBottom);
	while(uCount > 0)
	{
		Part = gParts[--uCount];
		const KFORM *pOver = Part.pAbove;
		SCREENPART Covered = Part;
		while(pOver && !(IsVisible(pOver) && Clip(&Covered, pOver->iX, pOver->iY, pOver->uWidth, pOver->uHeight)))
		{
			Covered = Part;
			pOver = pOver->pAbove;
		}

		if(!pOver)
		{
			CopyPart(pDesktop, pForm, &Part);
			if(bShow)
			{
				ShowPart(pDesktop, &Part);
			}
			continue;
		}

		//Above it, below it, and what is left of it and right of it between those.
		PushPart(&uCount, Part.iLeft, Part.iTop, Part.iRight, Covered.iTop, pOver->pAbove);
		PushPart(&uCount, Part.iLeft, Covered.iBottom, Part.iRight, Part.iBottom, pOver->pAbove);
		PushPart(&uCount, Part.iLeft, Covered.iTop, Covered.iLeft, Covered.iBottom, pOver->pAbove);
		PushPart(&uCount, Covered.iRight, Covered.iTop, Part.iRight, Covered.iBottom, pOver->pAbove);
	}
}

static KFORM *FormAt(const DESKTOP *pDesktop, int iX, int iY)
{
	KFORM *pFound = NULL;
	for(KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		if(IsVisible(pForm) && !(pForm->uFlags & FORM_NOMOUSE) && iX >= pForm->iX && iY >= pForm->iY
			&& iX < pForm->iX + (int)pForm->uWidth && iY < pForm->iY + (int)pForm->uHeight)
		{
			pFound = pForm; //The last one is the highest.
		}
	}
	return pFound;
}

//The pointer looks like the form that gets the mouse wants it. Also after forms opened, closed or moved below a mouse that did not.
static void UpdatePointer(const DESKTOP *pDesktop)
{
	if(pDesktop->pConsole != Consoles::Front())
	{
		return;
	}
	const KFORM *pForm = pDesktop->pDragSource ? pDesktop->pDragTarget
		: pDesktop->pCapture ? pDesktop->pCapture : FormAt(pDesktop, gMouseX, gMouseY);
	Graphics->SetPointerShape(pForm ? pForm->uPointer : POINTER_ARROW);
}

//Makes a part of the screen again from the background and the forms, and displays it at once.
static void Compose(DESKTOP *pDesktop, int iX, int iY, uint uWidth, uint uHeight)
{
	SCREENPART Area = { 0, 0, (int)pDesktop->uWidth, (int)pDesktop->uHeight, NULL };
	if(!Clip(&Area, iX, iY, uWidth, uHeight))
	{
		return;
	}

	DrawVisible(pDesktop, NULL, &Area, false);
	for(const KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		if(IsVisible(pForm))
		{
			DrawVisible(pDesktop, pForm, &Area, false);
		}
	}
	ShowPart(pDesktop, &Area);
	UpdatePointer(pDesktop);
}

//A part of the form changed: draws what can be seen of it. The rest of the screen stays as it is.
static void DrawForm(KFORM *pForm, uint uX, uint uY, uint uWidth, uint uHeight)
{
	SCREENPART Area = { 0, 0, (int)pForm->pDesktop->uWidth, (int)pForm->pDesktop->uHeight, NULL };
	if(IsVisible(pForm)
		&& Clip(&Area, pForm->iX + (int)uX, pForm->iY + (int)uY, uWidth, uHeight))
	{
		DrawVisible(pForm->pDesktop, pForm, &Area, true);
	}
}

static void ComposeForm(KFORM *pForm)
{
	Compose(pForm->pDesktop, pForm->iX, pForm->iY, pForm->uWidth, pForm->uHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The list of forms.

static void Unlink(KFORM *pForm)
{
	for(KFORM **ppLink = &pForm->pDesktop->pBottom; *ppLink; ppLink = &(*ppLink)->pAbove)
	{
		if(*ppLink == pForm)
		{
			*ppLink = pForm->pAbove;
			break;
		}
	}
	pForm->pAbove = NULL;
}

//Puts it on top of the forms of its layer.
static void LinkOnTop(KFORM *pForm)
{
	const uint uLayer = LayerOf(pForm);
	KFORM **ppLink = &pForm->pDesktop->pBottom;
	while(*ppLink && LayerOf(*ppLink) <= uLayer)
	{
		ppLink = &(*ppLink)->pAbove;
	}
	pForm->pAbove = *ppLink;
	*ppLink = pForm;
}

//For the keyboard: after another form is the active one, or another console is in front.
static void UpdateFront(void)
{
	const DESKTOP *pDesktop = Consoles::Front()->pDesktop;
	gFrontProcess = (pDesktop && pDesktop->pActive) ? pDesktop->pActive->uProcessId : 0;
	gDesktopInFront = (pDesktop != NULL);
}

static void SetActive(DESKTOP *pDesktop, KFORM *pForm)
{
	if(pDesktop->pActive == pForm)
	{
		return;
	}
	if(pDesktop->pActive)
	{
		if(Mouse->Captor() == pDesktop->pActive->uProcessId)
		{
			Mouse->EndCapture();
		}
		PostSimple(pDesktop->pActive, FORMEVENT_DEACTIVATED, 0);
	}
	pDesktop->pActive = pForm;
	UpdateFront();
	if(pForm)
	{
		PostSimple(pForm, FORMEVENT_ACTIVATED, 0);
		NotifyOwner(pDesktop, pForm->uId);
	}
}

//After the active form was hidden or closed: the highest visible normal form, else the highest visible one.
static void PickActive(DESKTOP *pDesktop)
{
	KFORM *pNormal = NULL;		//The highest visible normal form.
	KFORM *pAny = NULL;			//The highest visible form.
	for(KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		if(IsVisible(pForm) && !(pForm->uFlags & FORM_NOACTIVATE))
		{
			pAny = pForm;
			pNormal = (LayerOf(pForm) == LAYER_NORMAL) ? pForm : pNormal;
		}
	}
	SetActive(pDesktop, pNormal ? pNormal : pAny);
}

static void BringToTop(KFORM *pForm)
{
	Unlink(pForm);
	LinkOnTop(pForm);
	ComposeForm(pForm);
	if(!(pForm->uFlags & FORM_NOACTIVATE))
	{
		SetActive(pForm->pDesktop, pForm);
	}
}

//Nothing is dragged any more. The form that it was over gets a FORMEVENT_DRAGLEAVE, unless it was dropped there.
static void EndDrag(DESKTOP *pDesktop, bool bDropped)
{
	if(pDesktop->pDragTarget && !bDropped)
	{
		PostSimple(pDesktop->pDragTarget, FORMEVENT_DRAGLEAVE, gDragId);
	}
	if(pDesktop->pDragSource)
	{
		PostSimple(pDesktop->pDragSource, FORMEVENT_DRAGEND, gDragId);
	}
	pDesktop->pDragSource = NULL;
	pDesktop->pDragTarget = NULL;
}

//Displays the preview, or removes it with NULL.
static void ChangePreview(DESKTOP *pDesktop, KFORM *pForm, const FORMPREVIEW *pPreview)
{
	const bool bBefore = pDesktop->pPreviewForm != NULL;
	const FORMPREVIEW Before = pDesktop->Preview;
	pDesktop->pPreviewForm = pPreview ? pForm : NULL;
	if(pPreview)
	{
		pDesktop->Preview = *pPreview;
		pDesktop->Preview.uColor &= 0x00FFFFFF;
	}
	if(bBefore)
	{
		Compose(pDesktop, Before.iX, Before.iY, Before.uWidth, Before.uHeight);
	}
	if(pPreview)
	{
		Compose(pDesktop, pPreview->iX, pPreview->iY, pPreview->uWidth, pPreview->uHeight);
	}
}

//It goes away: its desktop forgets it. Does not free it.
static void Forget(KFORM *pForm)
{
	DESKTOP *pDesktop = pForm->pDesktop;
	Unlink(pForm);
	if(pDesktop->pCapture == pForm)
	{
		pDesktop->pCapture = NULL;
	}
	if(pDesktop->pDragTarget == pForm)
	{
		pDesktop->pDragTarget = NULL;
	}
	if(pDesktop->pDragSource == pForm)
	{
		EndDrag(pDesktop, false);
	}
	if(pDesktop->pHover == pForm)
	{
		pDesktop->pHover = NULL;
	}
	if(pDesktop->pPreviewForm == pForm)
	{
		ChangePreview(pDesktop, NULL, NULL);
	}
	if(pDesktop->pActive == pForm)
	{
		pDesktop->pActive = NULL;
		PickActive(pDesktop);
		UpdateFront();
	}
}

//Memory for the pixels of a form of the current process, black. Returns where the kernel has it, NULL without memory.
static uint *AllocPixels(uint uWidth, uint uHeight, uintptr_t *pProcessPixels)
{
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	const uint uBytes = uWidth * uHeight * sizeof(uint);
	uint *pPixels = (uint *)Paging_MapShared(pProcess->pDirectory, uBytes, pProcessPixels);
	pProcess->uFormBytes += pPixels ? uBytes : 0;
	return pPixels;
}

static void FreePixels(uintptr_t uProcessPixels, uint uWidth, uint uHeight)
{
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	const uint uBytes = uWidth * uHeight * sizeof(uint);
	Paging_UnmapShared(pProcess->pDirectory, uProcessPixels, uBytes);
	pProcess->uFormBytes -= uBytes;
}

//free(NULL) is not allowed in the kernel.
static void FreeIcon(KFORM *pForm)
{
	if(pForm->pIcon)
	{
		free(pForm->pIcon);
	}
	pForm->pIcon = NULL;
	pForm->uIcon = 0;
}

static void FreeTray(KFORM *pForm)
{
	if(pForm->pTray)
	{
		free(pForm->pTray);
	}
	pForm->pTray = NULL;
	pForm->uTray = 0;
}

//Its pixels are not freed, see the top of this file. Only the view of the kernel goes.
static void FreeForm(KFORM *pForm)
{
	DESKTOP *pDesktop = pForm->pDesktop;
	const uint uId = pForm->uId;
	Forget(pForm);
	ComposeForm(pForm);
	Paging_UnmapView(pForm->pPixels, pForm->uWidth * pForm->uHeight * sizeof(uint));
	FreeIcon(pForm);
	FreeTray(pForm);
	free(pForm);
	gFormCount--;
	NotifyOwner(pDesktop, uId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Input.

static void PostMouse(const KFORM *pForm, uint uType, uint uData, const MOUSEEVENT *pMouse, uint uChanged)
{
	FORMEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = uType;
	Event.uForm = pForm->uId;
	Event.uData = uData;
	memcpy(&Event.Mouse, pMouse, sizeof(MOUSEEVENT));
	Event.iScreenX = pMouse->iX;
	Event.iScreenY = pMouse->iY;
	Event.Mouse.iX -= pForm->iX;
	Event.Mouse.iY -= pForm->iY;
	Event.Mouse.uChanged = uChanged;
	Post(pForm->uProcessId, &Event);
}

//While files are dragged: the form under the pointer gets them, whose ever it is.
static void RouteDrag(DESKTOP *pDesktop, const MOUSEEVENT *pMouse)
{
	KFORM *pTarget = FormAt(pDesktop, pMouse->iX, pMouse->iY);
	if(pTarget != pDesktop->pDragTarget)
	{
		if(pDesktop->pDragTarget)
		{
			PostSimple(pDesktop->pDragTarget, FORMEVENT_DRAGLEAVE, gDragId);
		}
		pDesktop->pDragTarget = pTarget;
	}
	const bool bDown = (pMouse->uButtons & pDesktop->uDragButton) != 0;
	const bool bDrop = !bDown && (pMouse->uChanged & pDesktop->uDragButton);	//Else it went up while another console was in front.
	if(pTarget && (bDown || bDrop))
	{
		PostMouse(pTarget, bDrop ? FORMEVENT_DROP : FORMEVENT_DRAG, gDragId, pMouse, pDesktop->uDragButton);
	}
	if(!bDown)
	{
		EndDrag(pDesktop, bDrop);
	}
	if(pMouse->uButtons == 0)
	{
		pDesktop->pCapture = NULL;
	}
}

static void RouteMouse(DESKTOP *pDesktop, const MOUSEEVENT *pMouse)
{
	pDesktop->uButtons = pMouse->uButtons;
	gMouseX = pMouse->iX;
	gMouseY = pMouse->iY;
	if(pDesktop->pDragSource)
	{
		RouteDrag(pDesktop, pMouse);
		return;
	}
	KFORM *pTarget = pDesktop->pCapture ? pDesktop->pCapture : FormAt(pDesktop, pMouse->iX, pMouse->iY);
	if(Mouse->Captor() && pDesktop->pActive)
	{
		pTarget = pDesktop->pActive; //The pointer is hidden, wherever it is.
	}

	if(!pDesktop->pCapture && pDesktop->pHover != pTarget)
	{
		if(pDesktop->pHover)
		{
			PostSimple(pDesktop->pHover, FORMEVENT_MOUSELEAVE, 0);
		}
		pDesktop->pHover = pTarget;
	}
	if(!pTarget)
	{
		if(pMouse->uChanged & pMouse->uButtons)
		{
			SetActive(pDesktop, NULL); //A click on the empty desktop, which closes menus.
		}
		return;
	}

	if((pMouse->uChanged & pMouse->uButtons) && !pDesktop->pCapture)
	{
		pDesktop->pCapture = pTarget;
		if(pDesktop->pActive != pTarget || pTarget->pAbove)
		{
			BringToTop(pTarget);
		}
	}

	PostMouse(pTarget, FORMEVENT_MOUSE, 0, pMouse, pMouse->uChanged);

	if(pMouse->uButtons == 0)
	{
		pDesktop->pCapture = NULL;
	}
}

//Is it for the owner of the desktop, whichever form is active?
static bool IsSystemKey(const DESKTOP *pDesktop, const KEYPRESS *pKey)
{
	const uint uModifiers = pKey->uModifiers;
	return pDesktop->bSwitching || pKey->uKey == KEY_LWIN || pKey->uKey == KEY_PRINTSCREEN || (uModifiers & KEYMOD_WIN)
		|| (pKey->uKey == KEY_TAB && (uModifiers & (KEYMOD_ALT | KEYMOD_CTRL)) == KEYMOD_ALT)
		|| (pKey->uKey == KEY_ESCAPE && (uModifiers & (KEYMOD_ALT | KEYMOD_CTRL | KEYMOD_SHIFT)) == (KEYMOD_CTRL | KEYMOD_SHIFT));
}

static void PostKey(uint uProcessId, uint uType, uint uForm, const KEYPRESS *pKey)
{
	FORMEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = uType;
	Event.uForm = uForm;
	memcpy(&Event.Key, pKey, sizeof(KEYPRESS));
	Post(uProcessId, &Event);
}

//For the active form, or for the owner of the desktop.
static void RouteKey(DESKTOP *pDesktop, const KEYPRESS *pKey)
{
	const bool bReleased = pKey->uKey == KEY_ALT;
	if(pDesktop->bSwitching && (bReleased || !(pKey->uModifiers & KEYMOD_ALT)))
	{
		//Alt can also be released while another console is in front: then any key without it says so.
		const KEYPRESS Released = { 0, KEY_ALT, pKey->uModifiers };
		pDesktop->bSwitching = false;
		PostKey(pDesktop->uOwnerId, FORMEVENT_SYSTEMKEY, 0, &Released);
	}
	if(bReleased)
	{
		return;
	}
	if(pDesktop->pDragSource)
	{
		if(pKey->uKey == KEY_ESCAPE)
		{
			EndDrag(pDesktop, false);
		}
		return; //No keys while dragging.
	}
	if(IsSystemKey(pDesktop, pKey))
	{
		pDesktop->bSwitching = pDesktop->bSwitching || (pKey->uKey == KEY_TAB && !(pKey->uModifiers & KEYMOD_WIN));
		PostKey(pDesktop->uOwnerId, FORMEVENT_SYSTEMKEY, 0, pKey);
	}
	else if(pDesktop->pActive)
	{
		PostKey(pDesktop->pActive->uProcessId, FORMEVENT_KEY, pDesktop->pActive->uId, pKey);
	}
}

static void InputThread(void *pArgument)
{
	(void)Bkl::ReleaseAll(); //gDisplayLock is enough.
	for(;;)
	{
		PS2Controller::WaitForDesktopInput();

		//The front can change while waiting, but not while this runs. If it is not a desktop anymore, the input is not for this thread.
		MutexGuard Guard(&gDisplayLock);
		if(!gDesktopInFront)
		{
			continue;
		}
		VCONSOLE *pConsole = Consoles::Front();
		DESKTOP *pDesktop = gDesktops;
		while(pDesktop && pDesktop->pConsole != pConsole)
		{
			pDesktop = pDesktop->pNext;
		}

		MOUSEEVENT MouseEvent;
		while(Mouse->TakeEvent(&MouseEvent))
		{
			if(pDesktop)
			{
				RouteMouse(pDesktop, &MouseEvent);
				UpdatePointer(pDesktop);
			}
		}
		KEYPRESS Key;
		while(KBD->TakeKey(&Key))
		{
			if(pDesktop)
			{
				RouteKey(pDesktop, &Key);
			}
		}
	}
}

bool Desktops::Initialize()
{
	KLock_Init(&gEventLock, "events", LOCK_RANK_EVENTS);
	return Scheduler::CreateThread("Desktops", InputThread, NULL, INPUT_STACK_SIZE) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The desktop.

//For the console of the process, which is in front and has no desktop.
static bool CreateDesktop(PROCESS *pProcess, uint uWidth, uint uHeight, uint uColor)
{
	DESKTOP *pDesktop = (DESKTOP *)calloc(1, sizeof(DESKTOP));
	uint *pScreen = (pDesktop && uWidth <= MAX_FORM_SIZE && uHeight <= MAX_FORM_SIZE) ? (uint *)malloc(uWidth * uHeight * sizeof(uint)) : NULL;
	if(!pScreen)
	{
		if(pDesktop)
		{
			free(pDesktop); //free(NULL) is not allowed in the kernel.
		}
		return false;
	}

	//Its text continues in memory, like in SYS_GRAPHICS_START.
	VCONSOLE *pConsole = Consoles::Current();
	pConsole->Text.Detach();
	if(!Graphics->Start(uWidth, uHeight))
	{
		GRAPHICSMODE Mode;
		if(!Graphics->GetCurrentMode(&Mode))
		{
			pConsole->Text.Attach();
		}
		free(pScreen);
		free(pDesktop);
		return false;
	}
	Consoles::GraphicsStarted(uWidth, uHeight);

	pDesktop->uId = gNextDesktopId++;
	pDesktop->uOwnerId = pProcess->uId;
	pDesktop->pConsole = pConsole;
	pDesktop->uWidth = uWidth;
	pDesktop->uHeight = uHeight;
	pDesktop->uOwnWidth = uWidth;
	pDesktop->uOwnHeight = uHeight;
	pDesktop->uBeforeWidth = uWidth;
	pDesktop->uBeforeHeight = uHeight;
	pDesktop->uColor = uColor & 0x00FFFFFF;
	pDesktop->iWorkX = 0;
	pDesktop->iWorkY = 0;
	pDesktop->uWorkWidth = uWidth;
	pDesktop->uWorkHeight = uHeight;
	pDesktop->pScreen = pScreen;
	pDesktop->pNext = gDesktops;
	gDesktops = pDesktop;
	pConsole->pDesktop = pDesktop;
	pProcess->uDesktop = pDesktop->uId;
	UpdateFront();

	Compose(pDesktop, 0, 0, uWidth, uHeight);
	if(Mouse->IsPresent())
	{
		Graphics->ShowPointer(true);
	}
	Serial->Log("Desktop %u of %s: %u x %u", pDesktop->uId, pProcess->sPath, uWidth, uHeight);
	return true;
}

void Desktops::MouseArrived(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		pDesktop->pConsole->bPointer = true;
		if(pDesktop->pConsole == Consoles::Front())
		{
			Graphics->ShowPointer(true);
		}
	}
}

bool Desktops::Create(uint uWidth, uint uHeight, uint uColor)
{
	PROCESS *pProcess = CurrentProcess();
	if(!Consoles::CanUseGraphics() || !Consoles::LockFront())
	{
		return false;
	}
	const bool bResult = !pProcess->uDesktop && ReserveParts() && OwnQueue() && CreateDesktop(pProcess, uWidth, uHeight, uColor);
	if(bResult)
	{
		(void)FollowRemote(CurrentDesktop());
	}
	Scheduler::Unlock(&gDisplayLock);
	return bResult;
}

bool Desktops::GetInfo(SYSDESKTOPINFO *pOut)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop)
	{
		return false;
	}
	pOut->uWidth = pDesktop->uWidth;
	pOut->uHeight = pDesktop->uHeight;
	pOut->uOwnerId = pDesktop->uOwnerId;
	pOut->iWorkX = pDesktop->iWorkX;
	pOut->iWorkY = pDesktop->iWorkY;
	pOut->uWorkWidth = pDesktop->uWorkWidth;
	pOut->uWorkHeight = pDesktop->uWorkHeight;
	return true;
}

bool Desktops::Join(bool bJoin)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pFound = FrontDesktop();
	PROCESS *pProcess = CurrentProcess();
	if(bJoin && pFound && !pProcess->uDesktop)
	{
		pProcess->uDesktop = pFound->uId;
	}
	return pFound != NULL;
}

bool Desktops::SetWorkArea(int iX, int iY, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop || pDesktop->uOwnerId != CurrentProcessId() || iX < 0 || iY < 0 || uWidth == 0 || uHeight == 0
		|| uWidth > pDesktop->uWidth || uHeight > pDesktop->uHeight
		|| (uint)iX > pDesktop->uWidth - uWidth || (uint)iY > pDesktop->uHeight - uHeight)
	{
		return false;
	}
	pDesktop->iWorkX = iX;
	pDesktop->iWorkY = iY;
	pDesktop->uWorkWidth = uWidth;
	pDesktop->uWorkHeight = uHeight;
	return true;
}

//Does the screen have this size?
static bool HasMode(uint uWidth, uint uHeight)
{
	GRAPHICSMODE Mode;
	for(uint uIndex = 0; Graphics->GetMode(uIndex, &Mode); uIndex++)
	{
		if(Mode.uWidth == uWidth && Mode.uHeight == uHeight)
		{
			return true;
		}
	}
	return false;
}

//Gives the screen the size, for a desktop in front. When that fails it gets the one of the desktop back, and if that fails too, text mode.
static bool SetScreenSize(DESKTOP *pDesktop, uint uWidth, uint uHeight)
{
	const bool bPointer = Graphics->IsPointerShown();
	Mouse->EndCapture();
	const bool bStarted = Graphics->StartAny(uWidth, uHeight);
	if(!bStarted && !Graphics->StartAny(pDesktop->uWidth, pDesktop->uHeight))
	{
		pDesktop->pConsole->uGraphicsWidth = 0;
		pDesktop->pConsole->Text.Attach();
		return false;
	}
	if(!bStarted)
	{
		Compose(pDesktop, 0, 0, pDesktop->uWidth, pDesktop->uHeight);
	}
	Graphics->ShowPointer(bPointer);
	return bStarted;
}

//To any size. False if it keeps the one that it had.
static bool ChangeSize(DESKTOP *pDesktop, uint uWidth, uint uHeight)
{
	if(uWidth == pDesktop->uWidth && uHeight == pDesktop->uHeight)
	{
		return true;
	}
	uint *pScreen = (uint *)malloc(uWidth * uHeight * sizeof(uint));
	if(!pScreen)
	{
		return false;
	}
	//In the background, the screen gets the size when the desktop comes to the front.
	if(pDesktop->pConsole == Consoles::Front() && !SetScreenSize(pDesktop, uWidth, uHeight))
	{
		free(pScreen);
		return false;
	}
	pDesktop->pConsole->uGraphicsWidth = uWidth;
	pDesktop->pConsole->uGraphicsHeight = uHeight;

	//What the work area leaves out, like a taskbar, stays as wide and as high.
	const uint uOutsideX = pDesktop->uWidth - pDesktop->uWorkWidth;
	const uint uOutsideY = pDesktop->uHeight - pDesktop->uWorkHeight;
	if(uOutsideX < uWidth && uOutsideY < uHeight)
	{
		pDesktop->uWorkWidth = uWidth - uOutsideX;
		pDesktop->uWorkHeight = uHeight - uOutsideY;
	}
	else{
		pDesktop->iWorkX = 0;
		pDesktop->iWorkY = 0;
		pDesktop->uWorkWidth = uWidth;
		pDesktop->uWorkHeight = uHeight;
	}

	free(pDesktop->pScreen);
	pDesktop->pScreen = pScreen;
	pDesktop->uWidth = uWidth;
	pDesktop->uHeight = uHeight;
	Compose(pDesktop, 0, 0, uWidth, uHeight);
	for(const KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		PostSimple(pForm, FORMEVENT_SCREENSIZE, 0);
	}
	Serial->Log("Desktop %u: %u x %u", pDesktop->uId, uWidth, uHeight);
	return true;
}

//The size that the remote user wants, or the own one again when there is none any more.
static bool FollowRemote(DESKTOP *pDesktop)
{
	const bool bRemote = gRemoteWidth && !pDesktop->bOwnSize;
	return ChangeSize(pDesktop, bRemote ? gRemoteWidth : pDesktop->uOwnWidth, bRemote ? gRemoteHeight : pDesktop->uOwnHeight);
}

bool Desktops::SetSize(uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop)
	{
		return false;
	}
	if(gRemoteWidth && uWidth == gRemoteWidth && uHeight == gRemoteHeight)
	{
		//Back to it, after another size was tried.
		if(pDesktop->bOwnSize)
		{
			pDesktop->uOwnWidth = pDesktop->uBeforeWidth;
			pDesktop->uOwnHeight = pDesktop->uBeforeHeight;
			pDesktop->bOwnSize = false;
		}
		return FollowRemote(pDesktop);
	}
	if(uWidth > MAX_FORM_SIZE || uHeight > MAX_FORM_SIZE || !HasMode(uWidth, uHeight) || !ChangeSize(pDesktop, uWidth, uHeight))
	{
		return false;
	}
	pDesktop->uBeforeWidth = pDesktop->uOwnWidth;
	pDesktop->uBeforeHeight = pDesktop->uOwnHeight;
	pDesktop->uOwnWidth = uWidth;
	pDesktop->uOwnHeight = uHeight;
	pDesktop->bOwnSize = gRemoteWidth != 0;
	return true;
}

//The desktop in front follows at once, the others when they come to the front.
void Desktops::SetRemoteSize(uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	gRemoteWidth = uWidth;
	gRemoteHeight = uHeight;
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		pDesktop->bOwnSize = false;
	}
	if(Consoles::Front()->pDesktop)
	{
		(void)FollowRemote(Consoles::Front()->pDesktop);
	}
}

//One event for each process of the desktop, for its lowest form: for what concerns the whole application. With gDisplayLock.
static void PostToProcesses(const DESKTOP *pDesktop, uint uType)
{
	for(const KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		const KFORM *pFirst = pDesktop->pBottom;
		while(pFirst->uProcessId != pForm->uProcessId)
		{
			pFirst = pFirst->pAbove;
		}
		if(pFirst == pForm)
		{
			PostSimple(pForm, uType, 0);
		}
	}
}

void Desktops::PowerChanged(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(const DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		PostToProcesses(pDesktop, FORMEVENT_POWER);
	}
}

//See PostToProcesses().
bool Desktops::PreferencesChanged(void)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop)
	{
		return false;
	}
	PostToProcesses(pDesktop, FORMEVENT_PREFERENCES);
	return true;
}

uint Desktops::List(SYSFORMINFO *pOut, uint uMaxCount)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = SeenDesktop();
	if(!pDesktop)
	{
		return 0;
	}

	uint uCount = 0;
	for(KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		uCount++;
	}

	//The list goes up, the result goes down: the top one is first.
	uint uIndex = uCount;
	for(KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
	{
		uIndex--;
		if(uIndex < uMaxCount)
		{
			SYSFORMINFO *pInfo = &pOut[uIndex];
			pInfo->uForm = pForm->uId;
			pInfo->uProcessId = pForm->uProcessId;
			pInfo->iX = pForm->iX;
			pInfo->iY = pForm->iY;
			pInfo->uWidth = pForm->uWidth;
			pInfo->uHeight = pForm->uHeight;
			pInfo->uFlags = pForm->uFlags;
			pInfo->uState = pForm->uState;
			pInfo->uIcon = pForm->uIcon;
			pInfo->uTray = pForm->uTray;
			pInfo->bActive = (pDesktop->pActive == pForm);
			CopyTitle(pInfo->sTitle, pForm->sTitle);
		}
	}
	return uCount;
}

//Closes a desktop whose owner exited: the processes on it end too, and its console returns to text.
static void CloseDesktop(DESKTOP *pDesktop)
{
	Serial->Log("Desktop %u has closed", pDesktop->uId);
	KillDesktopProcesses(pDesktop->uId);
	while(pDesktop->pBottom)
	{
		KFORM *pForm = pDesktop->pBottom;
		pDesktop->pBottom = pForm->pAbove;
		FreeIcon(pForm);
		FreeTray(pForm);
		free(pForm); //The processes still run, their pixels are freed with them.
		gFormCount--;
	}
	for(DESKTOP **ppLink = &gDesktops; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pDesktop)
		{
			*ppLink = pDesktop->pNext;
			break;
		}
	}
	pDesktop->pConsole->pDesktop = NULL;
	UpdateFront();
	Consoles::StopGraphics(pDesktop->pConsole);
	free(pDesktop->pScreen);
	free(pDesktop);
}

void Desktops::CloseProcess(uint uProcessId)
{
	MutexGuard Guard(&gDisplayLock);
	if(Mouse->Captor() == uProcessId)
	{
		Mouse->EndCapture();
	}
	for(DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		KFORM *pForm = pDesktop->pBottom;
		while(pForm)
		{
			KFORM *pNext = pForm->pAbove;
			if(pForm->uProcessId == uProcessId)
			{
				FreeForm(pForm);
			}
			pForm = pNext;
		}
	}

	DESKTOP *pDesktop = gDesktops;
	while(pDesktop && pDesktop->uOwnerId != uProcessId)
	{
		pDesktop = pDesktop->pNext;
	}
	if(pDesktop)
	{
		CloseDesktop(pDesktop);
	}

	//Last, because closing forms tells the owner of the desktop.
	const uint uFlags = KLock_Acquire(&gEventLock);
	for(EVENTQUEUE **ppLink = &gQueues; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if((*ppLink)->uProcessId == uProcessId)
		{
			EVENTQUEUE *pQueue = *ppLink;
			*ppLink = pQueue->pNext;
			free(pQueue);
			break;
		}
	}
	KLock_Release(&gEventLock, uFlags);
}

uint Desktops::ActiveProcess(VCONSOLE *pConsole)
{
	DESKTOP *pDesktop = pConsole ? pConsole->pDesktop : NULL;
	KFORM *pActive = pDesktop ? pDesktop->pActive : NULL;
	return pActive ? pActive->uProcessId : 0;
}

uint Desktops::CurrentConsole(void)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = CurrentDesktop();
	return pDesktop ? pDesktop->pConsole->uIndex : 0;
}

void Desktops::ConsoleChanged(uint uHostId, uint uProcessId)
{
	FORMEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = FORMEVENT_CONSOLE;
	Event.uData = uProcessId;
	Post(uHostId, &Event);
}

void Desktops::FrontChanged(void)
{
	UpdateFront();
}

bool Desktops::IsFront(void)
{
	return gDesktopInFront;
}

uint Desktops::FrontProcess(void)
{
	return gFrontProcess;
}

void Desktops::NeedEvents(void)
{
	(void)OwnQueue();
}

void Desktops::AskToClose(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(const DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		for(const KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
		{
			if(pForm->uProcessId != pDesktop->uOwnerId)
			{
				PostSimple(pForm, FORMEVENT_CLOSE, 0);
			}
		}
	}
}

bool Desktops::RequestClose(uint uForm)
{
	MutexGuard Guard(&gDisplayLock);
	const KFORM *pForm = FindForm(uForm);
	if(pForm)
	{
		PostSimple(pForm, FORMEVENT_CLOSE, 0);
	}
	return pForm != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktops::ReadScreen(const VCONSOLE *pConsole, uint *pWidth, uint *pHeight, uint *pOut)
{
	const DESKTOP *pDesktop = pConsole->pDesktop;
	if(!pDesktop)
	{
		return false;
	}
	*pWidth = pDesktop->uWidth;
	*pHeight = pDesktop->uHeight;
	if(pOut)
	{
		memcpy(pOut, pDesktop->pScreen, pDesktop->uWidth * pDesktop->uHeight * sizeof(uint));
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What is on a form: one question at a time.
static MUTEX gDescribeLock;		//For the whole question. Before gDisplayLock.
static MUTEX gAnswerLock;		//For the variables below. Nothing else is locked with it.
static uint gDescribeId;		//Another one for each question, 0 when nobody waits.
static uint gLastDescribeId;
static char *gAnswer;			//Allocated. NULL until it is there.
static uint gAnswerBytes;
static WAITQUEUE gAnswered;

//Only from the process that has the form: that is the one that got the id.
bool Desktops::Answer(uint uId, const char *pIn, uint uBytes)
{
	MutexGuard Guard(&gAnswerLock);
	if(!uId || uId != gDescribeId || gAnswer || !(gAnswer = (char *)malloc(uBytes + 1)))
	{
		return false;
	}
	memcpy(gAnswer, pIn, uBytes);
	gAnswerBytes = uBytes;
	Scheduler::WakeAll(&gAnswered);
	return true;
}

uint Desktops::Describe(uint uForm, char *pOut, uint uBytes, uint uTimeout)
{
	MutexGuard Guard(&gDescribeLock);
	uint uId;
	{
		MutexGuard AnswerGuard(&gAnswerLock);
		gLastDescribeId += (gLastDescribeId == 0xFFFFFFFFu) ? 2 : 1;
		gDescribeId = gLastDescribeId;
		uId = gDescribeId;
	}
	uint uProcess = 0;
	{
		MutexGuard DisplayGuard(&gDisplayLock);
		const KFORM *pForm = FindForm(uForm);
		if(pForm)
		{
			uProcess = pForm->uProcessId;
			PostSimple(pForm, FORMEVENT_DESCRIBE, uId);
		}
	}
	const uint uStart = GetTickCount();
	bool bWait = uProcess != 0 && uProcess != CurrentProcessId();
	while(bWait)
	{
		const uint uSeen = gAnswered.uGeneration;
		{
			MutexGuard AnswerGuard(&gAnswerLock);
			bWait = gAnswer == NULL;
		}
		const uint uPassed = GetTickCount() - uStart;
		bWait = bWait && uPassed < uTimeout && Scheduler::Wait(&gAnswered, uSeen, uTimeout - uPassed, true) != WAKE_KILLED;
	}
	MutexGuard AnswerGuard(&gAnswerLock);
	const uint uLength = gAnswer ? gAnswerBytes : 0;
	if(gAnswer)
	{
		memcpy(pOut, gAnswer, (uLength < uBytes) ? uLength : uBytes);
		free(gAnswer);
	}
	gAnswer = NULL;
	gDescribeId = 0;
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Desktops::HasProcessForms(void)
{
	MutexGuard Guard(&gDisplayLock);
	for(const DESKTOP *pDesktop = gDesktops; pDesktop; pDesktop = pDesktop->pNext)
	{
		for(const KFORM *pForm = pDesktop->pBottom; pForm; pForm = pForm->pAbove)
		{
			if(pForm->uProcessId != pDesktop->uOwnerId)
			{
				return true;
			}
		}
	}
	return false;
}

void Desktops::ConsoleShown(VCONSOLE *pConsole)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = pConsole->pDesktop;
	if(pDesktop)
	{
		Compose(pDesktop, 0, 0, pDesktop->uWidth, pDesktop->uHeight);
		(void)FollowRemote(pDesktop);
		UpdatePointer(pDesktop);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Forms.

uint Desktops::CreateForm(const FORMCREATE *pIn)
{
	MutexGuard Guard(&gDisplayLock);
	DESKTOP *pDesktop = CurrentDesktop();
	if(!pDesktop || pIn->uWidth == 0 || pIn->uHeight == 0 || pIn->uWidth > MAX_FORM_SIZE || pIn->uHeight > MAX_FORM_SIZE
		|| !ReserveParts() || !OwnQueue())
	{
		return 0;
	}

	KFORM *pForm = (KFORM *)calloc(1, sizeof(KFORM));
	uintptr_t uProcessPixels = 0;
	uint *pPixels = pForm ? AllocPixels(pIn->uWidth, pIn->uHeight, &uProcessPixels) : NULL;
	if(!pPixels)
	{
		if(pForm)
		{
			free(pForm);
		}
		return 0;
	}

	gFormCount++;
	pForm->uId = gNextFormId++;
	pForm->uProcessId = CurrentProcessId();
	pForm->pDesktop = pDesktop;
	pForm->iX = pIn->iX;
	pForm->iY = pIn->iY;
	pForm->uWidth = pIn->uWidth;
	pForm->uHeight = pIn->uHeight;
	pForm->uFlags = pIn->uFlags & (FORM_BOTTOM | FORM_TOPMOST | FORM_NOTASKBAR | FORM_NOACTIVATE | FORM_NOMOUSE | FORM_NOMAXIMIZE);
	pForm->uState = FORMSTATE_HIDDEN;
	pForm->pPixels = pPixels;
	pForm->uProcessPixels = uProcessPixels;
	CopyTitle(pForm->sTitle, pIn->sTitle);
	LinkOnTop(pForm);
	NotifyOwner(pDesktop, pForm->uId);
	return pForm->uId;
}

bool Desktops::DestroyForm(uint uForm)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(!pForm)
	{
		return false;
	}
	const uintptr_t uProcessPixels = pForm->uProcessPixels;
	const uint uWidth = pForm->uWidth;
	const uint uHeight = pForm->uHeight;
	FreeForm(pForm);
	FreePixels(uProcessPixels, uWidth, uHeight);
	return true;
}

bool Desktops::SetBounds(uint uForm, int iX, int iY, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(!pForm || uWidth == 0 || uHeight == 0 || uWidth > MAX_FORM_SIZE || uHeight > MAX_FORM_SIZE)
	{
		return false;
	}

	if(uWidth != pForm->uWidth || uHeight != pForm->uHeight)
	{
		uintptr_t uProcessPixels = 0;
		uint *pPixels = AllocPixels(uWidth, uHeight, &uProcessPixels);
		if(!pPixels)
		{
			return false;
		}
		const uint uCopyWidth = (uWidth < pForm->uWidth) ? uWidth : pForm->uWidth;
		const uint uCopyHeight = (uHeight < pForm->uHeight) ? uHeight : pForm->uHeight;
		for(uint uLine = 0; uLine < uCopyHeight; uLine++)
		{
			memcpy(pPixels + uLine * uWidth, pForm->pPixels + uLine * pForm->uWidth, uCopyWidth * sizeof(uint));
		}
		Paging_UnmapView(pForm->pPixels, pForm->uWidth * pForm->uHeight * sizeof(uint));
		FreePixels(pForm->uProcessPixels, pForm->uWidth, pForm->uHeight);
		pForm->pPixels = pPixels;
		pForm->uProcessPixels = uProcessPixels;
	}

	//Where it was, and where it is now.
	const int iOldX = pForm->iX;
	const int iOldY = pForm->iY;
	const uint uOldWidth = pForm->uWidth;
	const uint uOldHeight = pForm->uHeight;
	pForm->iX = iX;
	pForm->iY = iY;
	pForm->uWidth = uWidth;
	pForm->uHeight = uHeight;
	if(IsVisible(pForm))
	{
		Compose(pForm->pDesktop, iOldX, iOldY, uOldWidth, uOldHeight);
		if(uWidth == uOldWidth && uHeight == uOldHeight)
		{
			ComposeForm(pForm);
		}
		//With a new size, the rest is displayed when the process draws it: until then the screen keeps what it had there,
		//which looks much better than the black of the new pixels while a form is being resized.
	}
	return true;
}

//For the process of the form, and for others that may change it.
static void ChangeState(KFORM *pForm, uint uState)
{
	if(pForm->uState == uState)
	{
		return;
	}

	DESKTOP *pDesktop = pForm->pDesktop;
	const bool bWasVisible = IsVisible(pForm);
	pForm->uState = uState;
	if(pForm->uProcessId != CurrentProcessId())
	{
		PostSimple(pForm, FORMEVENT_STATE, uState); //The owner of the desktop changed it.
	}

	if(IsVisible(pForm) && !bWasVisible)
	{
		BringToTop(pForm); //A form that appears is the active one.
	}
	else if(!IsVisible(pForm) && bWasVisible)
	{
		Forget(pForm);
		LinkOnTop(pForm); //Still in the list, it is only hidden.
		ComposeForm(pForm);
	}
	else{
		ComposeForm(pForm);
	}
	NotifyOwner(pDesktop, pForm->uId);
}

bool Desktops::SetState(uint uForm, uint uState)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, true);
	if(!pForm || uState > FORMSTATE_BOTTOMRIGHT)
	{
		return false;
	}
	ChangeState(pForm, uState);
	return true;
}

bool Desktops::SetTitle(uint uForm, const char *sTitle)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(pForm)
	{
		CopyTitle(pForm->sTitle, sTitle);
		NotifyOwner(pForm->pDesktop, pForm->uId);
	}
	return pForm != NULL;
}

bool Desktops::SetPointer(uint uForm, uint uShape)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, true);
	if(!pForm || uShape >= POINTER_COUNT)
	{
		return false;
	}
	pForm->uPointer = uShape;
	UpdatePointer(pForm->pDesktop);
	return true;
}

bool Desktops::SetLayer(uint uForm, uint uLayer)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, true);
	if(!pForm || (uLayer != 0 && uLayer != FORM_BOTTOM && uLayer != FORM_TOPMOST))
	{
		return false;
	}
	pForm->uFlags = (pForm->uFlags & ~(uint)(FORM_BOTTOM | FORM_TOPMOST)) | uLayer;
	if(IsVisible(pForm))
	{
		BringToTop(pForm); //Of its new layer.
	}
	NotifyOwner(pForm->pDesktop, pForm->uId);
	return true;
}

bool Desktops::SetIcon(uint uForm, const uint *pPixels)
{
	static uint uLastIcon;
	const uint uBytes = FORM_ICON_SIZE * FORM_ICON_SIZE * sizeof(uint);
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(!pForm)
	{
		return false;
	}
	if(!pPixels)
	{
		FreeIcon(pForm);
	}
	else{
		pForm->pIcon = pForm->pIcon ? pForm->pIcon : (uint *)malloc(uBytes);
		if(!pForm->pIcon)
		{
			pForm->uIcon = 0;
			return false;
		}
		memcpy(pForm->pIcon, pPixels, uBytes);
		uLastIcon += (uLastIcon == 0xFFFFFFFF) ? 2 : 1;
		pForm->uIcon = uLastIcon;
	}
	if(pForm->uState != FORMSTATE_HIDDEN)
	{
		NotifyOwner(pForm->pDesktop, pForm->uId);
	}
	return true;
}

bool Desktops::GetIcon(uint uForm, uint *pOut)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = SeenDesktop();
	const KFORM *pForm = FindForm(uForm);
	if(!pDesktop || !pForm || pForm->pDesktop != pDesktop || !pForm->pIcon)
	{
		return false;
	}
	memcpy(pOut, pForm->pIcon, FORM_ICON_SIZE * FORM_ICON_SIZE * sizeof(uint));
	return true;
}

bool Desktops::SetTray(uint uForm, const SYSTRAYICON *pIcon)
{
	static uint uLastTray;
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(!pForm)
	{
		return false;
	}
	if(!pIcon)
	{
		FreeTray(pForm);
	}
	else{
		pForm->pTray = pForm->pTray ? pForm->pTray : (SYSTRAYICON *)malloc(sizeof(SYSTRAYICON));
		if(!pForm->pTray)
		{
			pForm->uTray = 0;
			return false;
		}
		memcpy(pForm->pTray, pIcon, sizeof(SYSTRAYICON));
		pForm->pTray->sText[sizeof(pForm->pTray->sText) - 1] = '\0';
		uLastTray += (uLastTray == 0xFFFFFFFF) ? 2 : 1;
		pForm->uTray = uLastTray;
	}
	NotifyOwner(pForm->pDesktop, pForm->uId); //Also while it is hidden: that is when it matters.
	return true;
}

bool Desktops::GetTray(uint uForm, SYSTRAYICON *pOut)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = SeenDesktop();
	const KFORM *pForm = FindForm(uForm);
	if(!pDesktop || !pForm || pForm->pDesktop != pDesktop || !pForm->pTray)
	{
		return false;
	}
	memcpy(pOut, pForm->pTray, sizeof(SYSTRAYICON));
	return true;
}

bool Desktops::ClickTray(uint uForm, uint uWhat, int iX, int iY)
{
	MutexGuard Guard(&gDisplayLock);
	const KFORM *pForm = FindForm(uForm);
	if(!pForm || !pForm->pTray || pForm->pDesktop->uOwnerId != CurrentProcessId() || uWhat < TRAY_CLICK || uWhat > TRAY_MENU)
	{
		return false;
	}
	FORMEVENT Event;
	memset(&Event, 0, sizeof(Event));
	Event.uType = FORMEVENT_TRAY;
	Event.uForm = pForm->uId;
	Event.uData = uWhat;
	Event.iScreenX = iX;
	Event.iScreenY = iY;
	Post(pForm->uProcessId, &Event);
	return true;
}

bool Desktops::Activate(uint uForm)
{
	MutexGuard Guard(&gDisplayLock);
	//Any process of the desktop can do this, like the Task Manager.
	KFORM *pForm = FindForm(uForm);
	if(!pForm || pForm->pDesktop != SeenDesktop())
	{
		return false;
	}
	if(pForm->uState == FORMSTATE_MINIMIZED)
	{
		ChangeState(pForm, FORMSTATE_NORMAL); //Which also brings it to the top.
		return true;
	}
	if(!IsVisible(pForm))
	{
		return false;
	}
	BringToTop(pForm);
	return true;
}

void Desktops::ActivateProcess(uint uProcessId)
{
	uint uForm = 0;
	{
		MutexGuard Guard(&gDisplayLock);
		DESKTOP *pDesktop = SeenDesktop();
		uint uMinimized = 0;
		//From the bottom up: the last one that fits is the top one, like a dialog over its form.
		for(KFORM *pForm = pDesktop ? pDesktop->pBottom : NULL; pForm; pForm = pForm->pAbove)
		{
			if(pForm->uProcessId != uProcessId)
			{
				continue;
			}
			if(pForm->uState == FORMSTATE_MINIMIZED)
			{
				uMinimized = pForm->uId;
			}
			else if(IsVisible(pForm))
			{
				uForm = pForm->uId;
			}
		}
		uForm = uForm ? uForm : uMinimized;
	}
	if(uForm)
	{
		(void)Activate(uForm);
	}
}

bool Desktops::StartDrag(uint uForm, const void *pData, uint uBytes, uint uButton)
{
	void *pCopy = (uBytes && uBytes <= CLIPBOARD_MAX_SIZE) ? malloc(uBytes) : NULL;
	if(!pCopy)
	{
		return false;
	}
	memcpy(pCopy, pData, uBytes);
	bool bStarted = false;
	{
		MutexGuard Guard(&gDisplayLock);
		KFORM *pForm = GetForm(uForm, false);
		DESKTOP *pDesktop = pForm ? pForm->pDesktop : NULL;
		if(pDesktop && pDesktop->pCapture == pForm && !pDesktop->pDragSource && (pDesktop->uButtons & uButton))
		{
			void *pOld = gDragData;
			gDragData = pCopy;
			gDragBytes = uBytes;
			gDragId += (gDragId == 0xFFFFFFFFu) ? 2 : 1;	//Never 0.
			pDesktop->pDragSource = pForm;
			pDesktop->pDragTarget = NULL;
			pDesktop->uDragButton = uButton;
			pCopy = pOld;
			bStarted = true;
		}
	}
	if(pCopy)
	{
		free(pCopy);
	}
	return bStarted;
}

uint Desktops::GetDrag(uint uId, void *pOut, uint uBytes)
{
	MutexGuard Guard(&gDisplayLock);
	if(uId != gDragId || !gDragData)
	{
		return 0;
	}
	memcpy(pOut, gDragData, (uBytes < gDragBytes) ? uBytes : gDragBytes);
	return gDragBytes;
}

bool Desktops::SetPreview(uint uForm, const FORMPREVIEW *pPreview)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(!pForm || (pPreview && (pPreview->uWidth > MAX_FORM_SIZE || pPreview->uHeight > MAX_FORM_SIZE)))
	{
		return false;
	}
	if(pPreview || pForm->pDesktop->pPreviewForm == pForm)
	{
		ChangePreview(pForm->pDesktop, pForm, pPreview);
	}
	return true;
}

bool Desktops::Capture(uint uForm, uint *pOut, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	const DESKTOP *pDesktop = SeenDesktop();
	const KFORM *pForm = uForm ? FindForm(uForm) : NULL;
	if(!pDesktop || (uForm && (!pForm || pForm->pDesktop != pDesktop)))
	{
		return false;
	}
	if(uWidth != (pForm ? pForm->uWidth : pDesktop->uWidth) || uHeight != (pForm ? pForm->uHeight : pDesktop->uHeight))
	{
		return false;
	}
	memcpy(pOut, pForm ? pForm->pPixels : pDesktop->pScreen, uWidth * uHeight * sizeof(uint));
	return true;
}

uintptr_t Desktops::GetPixels(uint uForm)
{
	MutexGuard Guard(&gDisplayLock);
	const KFORM *pForm = GetForm(uForm, false);
	return pForm ? pForm->uProcessPixels : 0;
}

bool Desktops::Draw(uint uForm, uint uX, uint uY, uint uWidth, uint uHeight)
{
	MutexGuard Guard(&gDisplayLock);
	KFORM *pForm = GetForm(uForm, false);
	if(!pForm || uX > pForm->uWidth || uWidth > pForm->uWidth - uX || uY > pForm->uHeight || uHeight > pForm->uHeight - uY)
	{
		return false;
	}
	DrawForm(pForm, uX, uY, uWidth, uHeight);
	return true;
}

//Takes the oldest event out of the queue. False if it is empty.
static bool TakeEvent(EVENTQUEUE *pQueue, FORMEVENT *pOut)
{
	FORMEVENT Event; //pOut is in the process, which can take that memory away: not something to find out with a spinlock.
	const uint uFlags = KLock_Acquire(&gEventLock);
	const bool bEvent = pQueue->uCount > 0;
	if(bEvent)
	{
		memcpy(&Event, &pQueue->Events[0], sizeof(FORMEVENT));
		pQueue->uCount--;
		memmove(&pQueue->Events[0], &pQueue->Events[1], pQueue->uCount * sizeof(FORMEVENT));
	}
	KLock_Release(&gEventLock, uFlags);
	if(bEvent)
	{
		memcpy(pOut, &Event, sizeof(FORMEVENT));
	}
	return bEvent;
}

bool Desktops::WaitEvent(FORMEVENT *pOut, uint uTimeout)
{
	EVENTQUEUE *pQueue = OwnQueue();
	if(!pQueue)
	{
		return false;
	}

	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = pQueue->Queue.uGeneration;
		FORMEVENT Event; //The memory of the process must not be used with a KLOCK, it can cause a page fault.
		if(TakeEvent(pQueue, &Event))
		{
			memcpy(pOut, &Event, sizeof(FORMEVENT));
			return true;
		}
		const uint uPassed = GetTickCount() - uStart;
		if(uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
		{
			return false;
		}
		if(Scheduler::Wait(&pQueue->Queue, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED)
		{
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
