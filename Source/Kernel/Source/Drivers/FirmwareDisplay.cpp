////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FIRMWAREDISPLAY_CPP_
#define _FIRMWAREDISPLAY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See FirmwareDisplay.h. With a BIOS, the VESA functions of the video BIOS (VBE 2.0 or newer) are only used to find and set the mode,
        after that the screen is simply a range of memory with the color of each pixel.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "FirmwareDisplay.h"
#include "Consoles.h"

#include "../Core/BIOS.H"
#include "../Core/Efi.h"
#include "../Core/Paging.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VBE_SUCCESS				0x004F
#define VBE_USE_LINEAR_MEMORY	0x4000
#define VBE_LIST_END			0xFFFF

//Supported by this monitor and card, graphics, and all pixels are in one range of memory.
#define VBE_MODE_REQUIRED		(0x0001 | 0x0010 | 0x0080)
#define VBE_MODEL_DIRECT_COLOR	6

#define MODE_INFO_ADDRESS		(BIOS_BUFFER_ADDRESS + 0x800u) //The list of modes can be in the first part.

#define MAX_LISTED_MODES		256

typedef struct _tag_VBE_Info {
	char sSignature[4];
	ushort uVersion;
	uint uOEMText;
	uint uCapabilities;
	ushort uModesOffset;
	ushort uModesSegment;
	ushort uMemory;
} __attribute__((packed)) VBEINFO;

typedef struct _tag_VBE_Mode_Info {
	ushort uAttributes;
	byte uWindows[14];
	ushort uBytesPerLine;
	ushort uWidth;
	ushort uHeight;
	byte uCharacterWidth;
	byte uCharacterHeight;
	byte uPlanes;
	byte uBitsPerPixel;
	byte uBanks;
	byte uMemoryModel;
	byte uUnused[3];
	BOOTCOLOR Red;
	BOOTCOLOR Green;
	BOOTCOLOR Blue;
	BOOTCOLOR Reserved;
	byte uDirectColor;
	uint uMemoryAddress;
	uint uUnused2;
	ushort uUnused3;
	//VBE 3.0, for linear memory:
	ushort uLinearBytesPerLine;
	byte uLinearPages[2];
	BOOTCOLOR LinearRed;
	BOOTCOLOR LinearGreen;
	BOOTCOLOR LinearBlue;
} __attribute__((packed)) VBEMODEINFO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool CallVBE(uint uFunction, uint uBX, uint uCX, uint uBufferAddress)
{
	BIOSREGS Regs;
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = uFunction;
	Regs.ebx = uBX;
	Regs.ecx = uCX;
	Regs.es = BIOS_SEGMENT(uBufferAddress);
	CallBIOS(BIOS_INT_VIDEO, &Regs);
	return (Regs.eax & 0xFFFF) == VBE_SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsValidColor(const BOOTCOLOR *pColor, uint uBitsPerPixel)
{
	return pColor->uBits >= 1 && pColor->uBits <= 8 && pColor->uPosition + pColor->uBits <= uBitsPerPixel;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FirmwareDisplay::ListSizes(DISPLAYMODES *pList, bool (*HasSize)(uint uWidth, uint uHeight))
{
	static const ushort uSizes[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 800 }, { 1280, 1024 },
		{ 1366, 768 }, { 1440, 900 }, { 1600, 900 }, { 1600, 1200 }, { 1680, 1050 }, { 1920, 1080 }, { 1920, 1200 }, { 2560, 1440 } };
	const BOOTEFI *pEfi = Efi::Info();
	if(!Efi::ScreenMemory())
	{
		return;
	}

	VIDEOMODE Mode;
	memset(&Mode, 0, sizeof(Mode));
	Mode.Size.uBitsPerPixel = 32;
	Mode.Red = pEfi->Red;
	Mode.Green = pEfi->Green;
	Mode.Blue = pEfi->Blue;
	for(uint uSize = 0; uSize <= sizeof(uSizes) / sizeof(uSizes[0]); uSize++)
	{
		const bool bAll = (uSize == sizeof(uSizes) / sizeof(uSizes[0]));
		Mode.Size.uWidth = bAll ? pEfi->uScreenWidth : uSizes[uSize][0];
		Mode.Size.uHeight = bAll ? pEfi->uScreenHeight : uSizes[uSize][1];
		Mode.bSetSize = HasSize && HasSize(Mode.Size.uWidth, Mode.Size.uHeight);
		if(Mode.bSetSize)
		{
			Mode.uBytesPerLine = Mode.Size.uWidth * sizeof(uint);
			Mode.uMemoryAddress = pEfi->uScreen;
			Mode.uLeft = 0;
			Mode.uTop = 0;
			Display::AddMode(pList, &Mode);
		}
		else if(Mode.Size.uWidth <= pEfi->uScreenWidth && Mode.Size.uHeight <= pEfi->uScreenHeight)
		{
			Mode.uBytesPerLine = pEfi->uScreenLine;
			Mode.uLeft = (pEfi->uScreenWidth - Mode.Size.uWidth) / 2;
			Mode.uTop = (pEfi->uScreenHeight - Mode.Size.uHeight) / 2;
			Mode.uMemoryAddress = pEfi->uScreen + (ui64)Mode.uTop * pEfi->uScreenLine + Mode.uLeft * sizeof(uint);
			Display::AddMode(pList, &Mode);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ListModes(DISPLAYMODES *pList)
{
	if(Efi::Info())
	{
		FirmwareDisplay::ListSizes(pList, NULL);
		return;
	}

	VBEINFO *pInfo = (VBEINFO *)PhysicalToPointer(BIOS_BUFFER_ADDRESS);
	memset(pInfo, 0, BIOS_BUFFER_SIZE);
	memcpy(pInfo->sSignature, "VBE2", 4); //Asks for the information of version 2.0 and newer.

	if(!CallVBE(0x4F00, 0, 0, BIOS_BUFFER_ADDRESS) || strncmp(pInfo->sSignature, "VESA", 4) != 0 || pInfo->uVersion < 0x0200)
	{
		return;
	}

	//Copy the list, the BIOS is allowed to reuse its memory in the next call.
	static ushort uNumbers[MAX_LISTED_MODES];
	const uint uList = BIOS_LINEAR(pInfo->uModesSegment, pInfo->uModesOffset);
	const ushort *pNumbers = (const ushort *)PhysicalToPointer(uList);
	const ushort uVersion = pInfo->uVersion;
	uint uCount = 0;

	if(uList < MEMORY_PAGE_SIZE)
	{
		return; //Not a valid address, and it is not mapped.
	}
	while(uCount < MAX_LISTED_MODES && pNumbers[uCount] != VBE_LIST_END)
	{
		uNumbers[uCount] = pNumbers[uCount];
		uCount++;
	}

	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		VBEMODEINFO *pMode = (VBEMODEINFO *)PhysicalToPointer(MODE_INFO_ADDRESS);
		memset(pMode, 0, 256);

		if(!CallVBE(0x4F01, 0, uNumbers[uIndex], MODE_INFO_ADDRESS)
			|| (pMode->uAttributes & VBE_MODE_REQUIRED) != VBE_MODE_REQUIRED
			|| pMode->uMemoryModel != VBE_MODEL_DIRECT_COLOR
			|| pMode->uBitsPerPixel < 15 || pMode->uBitsPerPixel > 32
			|| !pMode->uMemoryAddress)
		{
			continue;
		}

		VIDEOMODE Mode;
		memset(&Mode, 0, sizeof(Mode));
		Mode.Size.uWidth = pMode->uWidth;
		Mode.Size.uHeight = pMode->uHeight;
		Mode.Size.uBitsPerPixel = pMode->uBitsPerPixel;
		Mode.uNumber = uNumbers[uIndex];
		Mode.uMemoryAddress = pMode->uMemoryAddress;
		Mode.uBytesPerLine = pMode->uBytesPerLine;
		Mode.Red = pMode->Red;
		Mode.Green = pMode->Green;
		Mode.Blue = pMode->Blue;

		if(uVersion >= 0x0300 && pMode->uLinearBytesPerLine && pMode->LinearRed.uBits)
		{
			Mode.uBytesPerLine = pMode->uLinearBytesPerLine;
			Mode.Red = pMode->LinearRed;
			Mode.Green = pMode->LinearGreen;
			Mode.Blue = pMode->LinearBlue;
		}

		if(Mode.Size.uWidth < 1 || Mode.Size.uHeight < 1
			|| Mode.uBytesPerLine < Mode.Size.uWidth * ((Mode.Size.uBitsPerPixel + 7) / 8)
			|| Mode.uBytesPerLine * Mode.Size.uHeight > DEVICE_MAX_BYTES
			|| !IsValidColor(&Mode.Red, Mode.Size.uBitsPerPixel)
			|| !IsValidColor(&Mode.Green, Mode.Size.uBitsPerPixel)
			|| !IsValidColor(&Mode.Blue, Mode.Size.uBitsPerPixel))
		{
			continue;
		}

		Display::AddMode(pList, &Mode);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte *SetMode(const VIDEOMODE *pMode)
{
	if(Efi::Info())
	{
		//Its memory is always there.
		return Efi::ScreenMemory() + (pMode->uMemoryAddress - Efi::Info()->uScreen);
	}
	byte *pMemory = (byte *)Paging_MapDevice(pMode->uMemoryAddress, pMode->uOffset + pMode->uBytesPerLine * pMode->uShownHeight);
	return (pMemory && CallVBE(0x4F02, pMode->uNumber | VBE_USE_LINEAR_MEMORY, 0, BIOS_BUFFER_ADDRESS)) ? pMemory : NULL;
}

static void SetTextMode(void)
{
	if(!Efi::Info())
	{
		BIOSREGS Regs;
		memset(&Regs, 0, sizeof(Regs));
		Regs.eax = Consoles::Get(0)->Text.GetTextMode(); //AH = 0, set the mode. Every console has the same.
		CallBIOS(BIOS_INT_VIDEO, &Regs);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const DISPLAYDEVICE gFirmwareDisplay = { "Firmware", ListModes, NULL, SetMode, SetTextMode, NULL, NULL, NULL, NULL };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
