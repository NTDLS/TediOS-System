////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The screen of a Bay Trail chip, without tearing, and with a pointer that the hardware draws.

    TightOS draws into ordinary memory, and says what has changed (DISPLAYDEVICE::Changed). A thread copies that with the copy engine into a picture
        that is not on the screen, and shows that one from the next frame on: a "flip". There are two such pictures, which take turns, so each
        one also gets what changed for the other one. The pointer is a picture of its own, which the screen lays over them.

    The two pictures and those of the pointer are in the memory that the firmware has set aside for the graphics, which the screen reads without
        looking at the caches of the CPU. The screen of the firmware, which is at the start of it, stays as it is for the text mode.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Efi.h"
#include "../../Kernel/Source/Drivers/FirmwareDisplay.h"

#include "IntelGraphics.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers of the first pipe, the one of a laptop's own screen.
#define PIPEA_CONF			0x1F0008
#define PLANEA_CNTR			0x1F0180
#define PLANEA_STRIDE		0x1F0188
#define PLANEA_SURF			0x1F019C	//Where the picture is. Taken over at the start of the next frame.
#define PLANEA_SURFLIVE		0x1F01AC	//Where the one that is shown now is.
#define CURSORA_CNTR		0x1F0080
#define CURSORA_BASE		0x1F0084	//Writing it makes the others count.
#define CURSORA_POS			0x1F0088
#define PIPE_ENABLE			0x80000000
#define CURSOR_64_ARGB		0x27		//64 x 64 pixels with alpha, the colors already multiplied with it.
#define CURSOR_SIZE			64

//Of the configuration space: how much memory the firmware has set aside, and where.
#define PCI_GRAPHICS_CONTROL	0x50
#define PCI_STOLEN_BASE			0x5C

//Where in that memory, which is also where in the table.
#define PICTURE_0			0x01000000
#define PICTURE_1			0x02000000
#define POINTER_0			0x03000000
#define PICTURE_MAX_BYTES	(PICTURE_1 - PICTURE_0)
#define POINTER_BYTES		(CURSOR_SIZE * CURSOR_SIZE * sizeof(uint))
#define STOLEN_NEEDED		(POINTER_0 + 2 * POINTER_BYTES + 0x100000)	//The last MB has something of the firmware.

#define PTE_STOLEN			0x3			//There, and can be written. The caches of the CPU are not looked at.

#define FLIP_TIMEOUT		50
#define STACK_SIZE			16384

typedef struct _tag_Part {
	int iLeft, iTop, iRight, iBottom;	//Empty when iRight is not larger than iLeft.
} PART;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint guWidth, guHeight, guPitch;
static byte *gpShadow;					//What TightOS draws into.
static uint guShadow;					//Its address for the graphics processor.
static volatile uint *gpPointer[2];		//The pictures of the pointer, through the window of the CPU.
static uint guPointer;					//Which of the two is shown.

static KLOCK gLock;						//For what changed.
static WAITQUEUE gQueue;
static PART gChanged;					//Not copied yet.
static MUTEX gPresent;					//While a frame is on the way.
static volatile bool gbActive;			//In graphics mode.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Add(PART *pTo, const PART *pMore)
{
	if(pMore->iRight <= pMore->iLeft)
	{
		return;
	}
	if(pTo->iRight <= pTo->iLeft)
	{
		*pTo = *pMore;
		return;
	}
	pTo->iLeft = (pMore->iLeft < pTo->iLeft) ? pMore->iLeft : pTo->iLeft;
	pTo->iTop = (pMore->iTop < pTo->iTop) ? pMore->iTop : pTo->iTop;
	pTo->iRight = (pMore->iRight > pTo->iRight) ? pMore->iRight : pTo->iRight;
	pTo->iBottom = (pMore->iBottom > pTo->iBottom) ? pMore->iBottom : pTo->iBottom;
}

//Does not wait: it is also called with the lock of the input.
static void Changed(uint uX, uint uY, uint uWidth, uint uHeight)
{
	if(!gbActive || uX >= guWidth || uY >= guHeight)
	{
		return;
	}
	uWidth = (uWidth > guWidth - uX) ? guWidth - uX : uWidth;
	uHeight = (uHeight > guHeight - uY) ? guHeight - uY : uHeight;
	const PART More = { (int)uX, (int)uY, (int)(uX + uWidth), (int)(uY + uHeight) };
	const uint uFlags = KLock_Acquire(&gLock);
	Add(&gChanged, &More);
	KLock_Release(&gLock, uFlags);
	Scheduler::WakeAll(&gQueue);
}

//The screen shows this picture from the next frame on. Waits for that.
static void Flip(uint uPicture)
{
	Intel::Write(PLANEA_SURF, uPicture);
	const uint uStart = GetTickCount();
	while(Intel::Read(PLANEA_SURFLIVE) != uPicture && GetTickCount() - uStart < FLIP_TIMEOUT)
	{
		Sleep(1);
	}
}

static void PresentThread(void *pArgument)
{
	(void)pArgument;
	uint uNext = PICTURE_0;
	PART Before = { 0, 0, 0, 0 };	//What the other picture got last, and this one did not.
	while(true)
	{
		const uint uSeen = gQueue.uGeneration;
		const uint uFlags = KLock_Acquire(&gLock);
		const PART New = gChanged;
		gChanged.iRight = gChanged.iLeft = 0;
		KLock_Release(&gLock, uFlags);
		if(New.iRight <= New.iLeft)
		{
			(void)Scheduler::Wait(&gQueue, uSeen, WAIT_FOREVER, false);
			continue;
		}

		MutexGuard Guard(&gPresent);
		if(!gbActive)
		{
			continue;
		}
		PART Both = New;
		Add(&Both, &Before);
		Before = New;
		const uint uWidth = Both.iRight - Both.iLeft;
		const uint uHeight = Both.iBottom - Both.iTop;
		const GPUPICTURE From = { guShadow, guPitch, (uint)Both.iLeft, (uint)Both.iTop };
		const GPUPICTURE To = { uNext, guPitch, (uint)Both.iLeft, (uint)Both.iTop };
		if(Intel::Copy(&To, &From, uWidth, uHeight))
		{
			Flip(uNext);
			uNext = (uNext == PICTURE_0) ? PICTURE_1 : PICTURE_0;
		}
		else{
			//The engine has stopped: the CPU copies into the screen of the firmware from here on.
			byte *pScreen = Efi::ScreenMemory();
			for(int iLine = Both.iTop; iLine < Both.iBottom; iLine++)
			{
				const uint uOffset = iLine * guPitch + Both.iLeft * sizeof(uint);
				memcpy(pScreen + uOffset, gpShadow + uOffset, uWidth * sizeof(uint));
			}
			Intel::Write(PLANEA_SURF, 0);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void MovePointer(bool bShow, int iX, int iY)
{
	//The position has a bit for the sign of each part.
	const uint uX = (iX < 0) ? 0x8000 | (uint)-iX : (uint)iX;
	const uint uY = (iY < 0) ? 0x8000 | (uint)-iY : (uint)iY;
	Intel::Write(CURSORA_CNTR, (bShow && gbActive) ? CURSOR_64_ARGB : 0);
	Intel::Write(CURSORA_POS, uY << 16 | uX);
	Intel::Write(CURSORA_BASE, POINTER_0 + guPointer * POINTER_BYTES);
}

//Into the picture that is not shown: the next MovePointer() shows it.
static void SetPointerShape(const POINTERSHAPE *pShape)
{
	guPointer ^= 1;
	volatile uint *pOut = gpPointer[guPointer];
	for(uint uY = 0; uY < CURSOR_SIZE; uY++)
	{
		for(uint uX = 0; uX < CURSOR_SIZE; uX++)
		{
			uint uColor = (uX < pShape->uWidth && uY < pShape->uHeight) ? pShape->uPixels[uY * pShape->uWidth + uX] : 0;
			const uint uAlpha = uColor >> 24;
			if(uAlpha < 255)
			{
				uint uMixed = uAlpha << 24;
				for(uint uShift = 0; uShift < 24; uShift += 8)
				{
					uMixed |= (((uColor >> uShift) & 0xFF) * uAlpha / 255) << uShift;
				}
				uColor = uMixed;
			}
			*pOut++ = uColor;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ListModes(DISPLAYMODES *pList)
{
	FirmwareDisplay::ListSizes(pList, NULL);
}

static byte *SetMode(const VIDEOMODE *pMode)
{
	{
		MutexGuard Guard(&gPresent);
		memset(gpShadow, 0, (size_t)guPitch * guHeight);
		gbActive = true;
	}
	//Both pictures get all of it: the first one now, and the other one with the next change.
	Changed(0, 0, guWidth, guHeight);
	return gpShadow + (pMode->uMemoryAddress - Efi::Info()->uScreen);
}

//Back to the screen of the firmware. Also on the blue screen, where there are no threads anymore.
static void ShowFirmwareScreen(void)
{
	gbActive = false;
	Intel::Write(CURSORA_CNTR, 0);
	Intel::Write(CURSORA_BASE, 0);
	Intel::Write(PLANEA_SURF, 0);
}

static void SetTextMode(void)
{
	MutexGuard Guard(&gPresent);	//No frame is on the way after it.
	ShowFirmwareScreen();
}

static const DISPLAYDEVICE gDisplay = { "Intel graphics (Bay Trail)", ListModes, NULL, SetMode, SetTextMode, Changed, ShowFirmwareScreen,
	SetPointerShape, MovePointer };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The entries of the table for memory that the firmware has set aside.
static void MapStolen(uintptr_t uStolen, uint uOffset, uint uBytes)
{
	for(uint uPage = 0; uPage < (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE; uPage++)
	{
		const uint uAt = uOffset + uPage * MEMORY_PAGE_SIZE;
		Intel::Write(GTT_OFFSET + uAt / MEMORY_PAGE_SIZE * sizeof(uint), (uint)(uStolen + uAt) | PTE_STOLEN);
	}
}

const DISPLAYDEVICE *StartScreen(const PCIDEVICE *pPci)
{
	const BOOTEFI *pEfi = Efi::Info();
	if(!pEfi || !pEfi->uScreen || !Efi::ScreenMemory() || !Intel::MapRegisters(PIPEA_CONF, 4)
		|| !Intel::MapRegisters(CURSORA_CNTR, PLANEA_SURFLIVE + 4 - CURSORA_CNTR))
	{
		return NULL;
	}
	guWidth = pEfi->uScreenWidth;
	guHeight = pEfi->uScreenHeight;
	guPitch = pEfi->uScreenLine;
	const uint uBytes = guPitch * guHeight;

	//It must be the first pipe that shows the screen of UEFI, from the start of the table.
	if(!(Intel::Read(PIPEA_CONF) & PIPE_ENABLE) || !(Intel::Read(PLANEA_CNTR) & PIPE_ENABLE) || Intel::Read(PLANEA_SURF) != 0
		|| Intel::Read(PLANEA_STRIDE) != guPitch || uBytes > PICTURE_MAX_BYTES)
	{
		Serial->Log("Intel graphics: the screen is not set up as expected, the one of the firmware stays");
		return NULL;
	}

	const uintptr_t uStolen = PCI::Read(pPci, PCI_STOLEN_BASE) & 0xFFF00000;
	const uint uStolenBytes = ((PCI::Read(pPci, PCI_GRAPHICS_CONTROL) >> 3) & 0x1F) * 0x2000000;
	const uintptr_t uWindow = pPci->uBars[2] & ~(uintptr_t)0xF;	//Where the CPU sees what the table has.
	if(!uStolen || uStolenBytes < STOLEN_NEEDED || !uWindow || !Intel::MapRegisters(GTT_OFFSET, STOLEN_NEEDED / MEMORY_PAGE_SIZE * sizeof(uint))
		|| (Intel::Read(GTT_OFFSET) & 0xFFFFF000) != uStolen)
	{
		Serial->Log("Intel graphics: there is not enough memory for the screen, the one of the firmware stays");
		return NULL;
	}
	for(uint uPage = 0; uPage < 2 * POINTER_BYTES / MEMORY_PAGE_SIZE; uPage++)
	{
		if(!Paging_MapRegisters(uWindow + POINTER_0 + uPage * MEMORY_PAGE_SIZE))
		{
			return NULL;
		}
	}

	byte *pMemory = (byte *)malloc(uBytes + MEMORY_PAGE_SIZE);
	if(!pMemory)
	{
		return NULL;
	}
	gpShadow = (byte *)(((uintptr_t)pMemory + MEMORY_PAGE_SIZE - 1) & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1));
	if(!Intel::MapMemory(gpShadow, uBytes, &guShadow))
	{
		return NULL;
	}

	MapStolen(uStolen, PICTURE_0, uBytes);
	MapStolen(uStolen, PICTURE_1, uBytes);
	MapStolen(uStolen, POINTER_0, 2 * POINTER_BYTES);
	Intel::FlushTable();
	gpPointer[0] = (volatile uint *)RegistersToPointer(uWindow + POINTER_0);
	gpPointer[1] = (volatile uint *)RegistersToPointer(uWindow + POINTER_0 + POINTER_BYTES);

	KLock_Init(&gLock, "screen frames", LOCK_RANK_VIDEO);
	if(!Scheduler::CreateThread("Screen", PresentThread, NULL, STACK_SIZE))
	{
		return NULL;
	}
	return &gDisplay;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
