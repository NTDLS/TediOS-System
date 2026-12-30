////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DISPLAY_CPP_
#define _DISPLAY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Display.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "Display.h"
#include "FirmwareDisplay.h"
#include "SerialPort.h"

#include "../HyperV/SyntheticVideo.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DISPLAYDEVICE * volatile gDevice = &gFirmwareDisplay;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Display::Register(const DISPLAYDEVICE *pDevice)
{
	gDevice = pDevice;
	Serial->Log("Display driver: %s", pDevice->sName);
}

const DISPLAYDEVICE *Display::Device(void)
{
	return gDevice;
}

//Only Hyper-V answers later, and its driver registers itself with the answer.
void Display::WaitUntilReady(void)
{
	SyntheticVideo::WaitUntilReady();
}

void Display::AddMode(DISPLAYMODES *pList, const VIDEOMODE *pMode)
{
	uint uIndex = 0;
	while(uIndex < pList->uCount
		&& (pList->Modes[uIndex].Size.uWidth != pMode->Size.uWidth || pList->Modes[uIndex].Size.uHeight != pMode->Size.uHeight))
	{
		uIndex++;
	}

	if(uIndex == MAX_GRAPHICS_MODES || (uIndex < pList->uCount && pList->Modes[uIndex].Size.uBitsPerPixel >= pMode->Size.uBitsPerPixel))
	{
		return;
	}
	if(uIndex == pList->uCount)
	{
		pList->uCount++;
	}
	memcpy(&pList->Modes[uIndex], pMode, sizeof(VIDEOMODE));
	pList->Modes[uIndex].uScreenWidth = pMode->Size.uWidth;
	pList->Modes[uIndex].uScreenHeight = pMode->Size.uHeight;
	pList->Modes[uIndex].uShownWidth = pMode->Size.uWidth;
	pList->Modes[uIndex].uShownHeight = pMode->Size.uHeight;
}

void Display::Changed(uint uX, uint uY, uint uWidth, uint uHeight)
{
	const DISPLAYDEVICE *pDevice = gDevice;
	if(pDevice->Changed)
	{
		pDevice->Changed(uX, uY, uWidth, uHeight);
	}
}

void Display::ShowAll(void)
{
	const DISPLAYDEVICE *pDevice = gDevice;
	if(pDevice->ShowAll)
	{
		pDevice->ShowAll();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
