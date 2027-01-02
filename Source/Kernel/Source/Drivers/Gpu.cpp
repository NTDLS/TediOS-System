////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GPU_CPP_
#define _GPU_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starts the driver of the graphics processor, and checks it. See Gpu.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "../Core/DriverLoader.h"
#include "Gpu.h"
#include "PCI.h"
#include "SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEST_WIDTH		64
#define TEST_HEIGHT		32
#define TEST_PITCH		(TEST_WIDTH * 4)
#define TEST_BYTES		(TEST_PITCH * TEST_HEIGHT)	//Of one picture, two pages.

#define TEST_BACKGROUND	0xFF204060
#define TEST_BOX		0xFFFFB000
#define TEST_UNTOUCHED	0x11111111

static GPUDEVICE gDevice;
static bool gbWorks = false;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const GPUDEVICE *Gpu::Device(void)
{
	return gbWorks ? &gDevice : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Fills a box on a background, copies a part of that to another picture, and compares every pixel of both with what the CPU expects.
static bool Draws(uint *pFirst, uint *pSecond, uint uFirst, uint uSecond)
{
	for(uint uPixel = 0; uPixel < TEST_WIDTH * TEST_HEIGHT; uPixel++)
	{
		pFirst[uPixel] = TEST_UNTOUCHED;
		pSecond[uPixel] = TEST_UNTOUCHED;
	}
	const GPUPICTURE All = { uFirst, TEST_PITCH, 0, 0 };
	const GPUPICTURE Box = { uFirst, TEST_PITCH, 8, 4 };
	const GPUPICTURE From = { uFirst, TEST_PITCH, 2, 1 };
	const GPUPICTURE To = { uSecond, TEST_PITCH, 10, 5 };
	if(!gDevice.Fill(&All, TEST_WIDTH, TEST_HEIGHT, TEST_BACKGROUND) || !gDevice.Fill(&Box, 16, 8, TEST_BOX)
		|| !gDevice.Copy(&To, &From, 40, 20))
	{
		return false;
	}
	for(uint uY = 0; uY < TEST_HEIGHT; uY++)
	{
		for(uint uX = 0; uX < TEST_WIDTH; uX++)
		{
			const bool bBox = uX >= 8 && uX < 24 && uY >= 4 && uY < 12;
			uint uCopied = TEST_UNTOUCHED;
			if(uX >= 10 && uX < 50 && uY >= 5 && uY < 25)
			{
				const uint uFromX = uX - 8;
				const uint uFromY = uY - 4;
				uCopied = (uFromX >= 8 && uFromX < 24 && uFromY >= 4 && uFromY < 12) ? TEST_BOX : TEST_BACKGROUND;
			}
			if(pFirst[uY * TEST_WIDTH + uX] != (bBox ? TEST_BOX : TEST_BACKGROUND) || pSecond[uY * TEST_WIDTH + uX] != uCopied)
			{
				return false;
			}
		}
	}
	return true;
}

static bool Check(void)
{
	byte *pMemory = (byte *)malloc(2 * TEST_BYTES + MEMORY_PAGE_SIZE);
	if(!pMemory)
	{
		return false;
	}
	byte *pPictures = (byte *)(((uintptr_t)pMemory + MEMORY_PAGE_SIZE - 1) & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1));
	uint uAddress = 0;
	bool bDraws = false;
	if(gDevice.Map(pPictures, 2 * TEST_BYTES, &uAddress))
	{
		bDraws = Draws((uint *)pPictures, (uint *)(pPictures + TEST_BYTES), uAddress, uAddress + TEST_BYTES);
		gDevice.Unmap(uAddress, 2 * TEST_BYTES);
	}
	//If it did not finish, it may still write there: then the memory is not given back.
	if(bDraws)
	{
		free(pMemory);
	}
	return bDraws;
}

bool Gpu::Initialize(BootStatusMsg bootStatusMsg)
{
	char sText[128];
	DRIVERSTART Start;
	memset(&Start, 0, sizeof(Start));
	Start.pGraphics = &gDevice;
	if(!DriverLoader::Start(DRIVERKIND_GRAPHICS, &Start))
	{
		return true;	//Without one, the CPU draws everything, as it does anyway.
	}
	gbWorks = Check();
	snprintf(sText, sizeof(sText), "Graphics: %s, %s.", gDevice.sName, gbWorks ? "its fills and copies are right" : "it draws wrong, not used");
	bootStatusMsg(BMS_VERBOSE, sText);
	Serial->Log("%s", sText);
	if(gbWorks && gDevice.pDisplay)
	{
		Display::Register(gDevice.pDisplay);
	}
	return gbWorks;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
