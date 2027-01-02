////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISPLAY_H_
#define _DISPLAY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The display driver: what drives the screen. It says which sizes the screen can have, and sets one. What is drawn on it is up to
        GraphicsScreen and TextScreen: a screen is a range of memory with the color of each pixel.

    There is one driver at a time. It is the one of the firmware (FirmwareDisplay.h) until another one is registered, like the one of Hyper-V
        (HyperV/SyntheticVideo.cpp). See Documentation/Kernel/Display.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../Core/BootInfo.h"
#include "PointerShapes.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_GRAPHICS_MODES		48

typedef struct _tag_Video_Mode {
	GRAPHICSMODE Size;
	ushort uNumber;			//Whatever the driver calls the mode.
	uintptr_t uMemoryAddress; //Physical, of the first pixel.
	uint uBytesPerLine;
	uint uScreenWidth;		//What the screen is set to. Size is the picture, which can be smaller or larger, see GraphicsScreen::StartAny().
	uint uScreenHeight;
	uint uLeft;				//Where the first pixel of the mode is on the screen.
	uint uTop;
	uint uOffset;			//Bytes from uMemoryAddress to the first pixel of a picture that is not as large as the mode. Only GraphicsScreen sets it.
	uint uShownWidth;		//Like Size, or less if the picture is too large for the screen: then it is made smaller.
	uint uShownHeight;
	bool bSetSize;			//The driver changes the size of the screen for this mode, otherwise it is a part of the screen that there is.
	BOOTCOLOR Red;
	BOOTCOLOR Green;
	BOOTCOLOR Blue;
} VIDEOMODE;

typedef struct _tag_Display_Modes {
	VIDEOMODE Modes[MAX_GRAPHICS_MODES];
	uint uCount;
} DISPLAYMODES;

//What a driver can do. Functions that it does not need are NULL. All but Changed() and ShowAll() are called with gDisplayLock.
typedef struct _tag_Display_Device {
	const char *sName;		//For people.
	//The sizes of the screen, each added with Display::AddMode().
	void (*ListModes)(DISPLAYMODES *pList);
	//A mode for a size that is not in the list. pColors is a mode of the list. False if there can be none. Can be NULL.
	bool (*MakeMode)(uint uWidth, uint uHeight, const VIDEOMODE *pColors, VIDEOMODE *pOut);
	//Sets a mode. Returns the memory at uMemoryAddress, uOffset and the lines that are shown from there can be written. NULL if that was not
	//	possible: SetTextMode() follows.
	byte *(*SetMode)(const VIDEOMODE *pMode);
	//Back to the screen that the system has started with. Can be NULL.
	void (*SetTextMode)(void);
	//Something was drawn on this part of the screen. Does not wait, also with gInputLock. NULL if the screen displays its memory by itself.
	void (*Changed)(uint uX, uint uY, uint uWidth, uint uHeight);
	//The whole screen is new, and the system halts next: no threads anymore. NULL like Changed.
	void (*ShowAll)(void);
	//A pointer that the screen draws itself, both NULL if it can not: then it is drawn into the memory. Both are called with gInputLock, so they
	//	must not wait. The shape counts from the next MovePointer() on, which has the place of its top left corner on the screen.
	void (*SetPointerShape)(const POINTERSHAPE *pShape);
	void (*MovePointer)(bool bShow, int iX, int iY);
} DISPLAYDEVICE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Display {
	//This driver drives the screen from now on. It must stay where it is.
	void Register(const DISPLAYDEVICE *pDevice);
	const DISPLAYDEVICE *Device(void);

	//Waits for drivers that can tell only later what the screen can do. Not with gDisplayLock.
	void WaitUntilReady(void);

	//For ListModes(): keeps one mode for each size, the one with the most colors. Sets the sizes of the screen and of what is shown to Size.
	void AddMode(DISPLAYMODES *pList, const VIDEOMODE *pMode);

	//The same as in DISPLAYDEVICE, for who draws.
	void Changed(uint uX, uint uY, uint uWidth, uint uHeight);
	void ShowAll(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
