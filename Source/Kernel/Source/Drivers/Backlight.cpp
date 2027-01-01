////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BACKLIGHT_CPP_
#define _BACKLIGHT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The brightness of the screen, see Backlight.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Core/Uacpi.h"

#include "../../../Common/STDLib.H"
#include "../../../Common/SysCall.H"

#include "Backlight.h"
#include "PCI.h"
#include "SerialPort.h"

#include "../Core/Paging.H"
#include "../Core/Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Intel Bay Trail: the upper 16 bits of the register are the frequency of the backlight, the lower ones how much of it is on.
#define BAY_TRAIL_VENDOR	0x8086
#define BAY_TRAIL_CONTROL	0x1E1254

//Intel Sandy Bridge and Ivy Bridge in laptops: how much of the backlight is on, and how often it is switched.
#define SANDY_DUTY			0x48254		//The lower 16 bits.
#define SANDY_PERIOD		0xC8254		//The upper 16 bits, the most that the duty can be.

#define MAX_LEVELS			101
#define KEY_STEP			10

static MUTEX gLock;
static volatile uint *gRegister;		//NULL without it.
static volatile uint *gDuty;			//Of Sandy Bridge, with gPeriod. NULL without it.
static uint gPeriod;
static uacpi_namespace_node *gScreen;	//With _BCM, NULL without it.
static byte gLevels[MAX_LEVELS];		//Of _BCL, from small to large.
static uint gLevelCount;
static uint gPercent;
static bool gBlank;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FindRegister(void)
{
	static const ushort uDevices[] = { 0x0F31, 0 };
	PCIDEVICE Device;
	if(!PCI::Find(BAY_TRAIL_VENDOR, uDevices, &Device))
	{
		return;
	}
	const uintptr_t uBase = PCI::MemoryBase(&Device);
	void *pRegister = uBase ? Paging_MapRegisters(uBase + BAY_TRAIL_CONTROL) : NULL;
	if(pRegister && (*(volatile uint *)pRegister >> 16))
	{
		gRegister = (volatile uint *)pRegister;
	}
}

static void FindSandyBridge(void)
{
	static const ushort uDevices[] = { 0x0106, 0x0116, 0x0126, 0x0156, 0x0166, 0 };
	PCIDEVICE Device;
	if(!PCI::Find(BAY_TRAIL_VENDOR, uDevices, &Device))
	{
		return;
	}
	const uintptr_t uBase = PCI::MemoryBase(&Device);
	volatile uint *pDuty = uBase ? (volatile uint *)Paging_MapRegisters(uBase + SANDY_DUTY) : NULL;
	volatile uint *pPeriod = uBase ? (volatile uint *)Paging_MapRegisters(uBase + SANDY_PERIOD) : NULL;
	if(!pDuty || !pPeriod)
	{
		return;
	}
	const uint uPeriod = *pPeriod >> 16;
	Serial->Log("Backlight: duty %x, period %x", *pDuty, uPeriod);
	if(uPeriod && (*pDuty & 0xFFFF) && (*pDuty & 0xFFFF) <= uPeriod)	//Else the firmware sets the brightness in another way.
	{
		gDuty = pDuty;
		gPeriod = uPeriod;
	}
}

//The first two numbers of _BCL are what the firmware likes on mains and battery, the rest are all the levels.
static uacpi_iteration_decision TakeScreen(void *pArgument, uacpi_namespace_node *pNode, uacpi_u32 uDepth)
{
	(void)pArgument;
	(void)uDepth;
	uacpi_object *pResult = NULL;
	if(uacpi_eval_simple_package(pNode, "_BCL", &pResult) != UACPI_STATUS_OK)
	{
		return UACPI_ITERATION_DECISION_CONTINUE;
	}
	uacpi_object_array Items;
	bool bUsed[MAX_LEVELS] = { false };
	for(uint uItem = 2; uacpi_object_get_package(pResult, &Items) == UACPI_STATUS_OK && uItem < Items.count; uItem++)
	{
		uacpi_u64 uLevel = 0;
		if(uacpi_object_get_integer(Items.objects[uItem], &uLevel) == UACPI_STATUS_OK && uLevel < MAX_LEVELS)
		{
			bUsed[uLevel] = true;
		}
	}
	uacpi_object_unref(pResult);
	for(uint uLevel = 0; uLevel < MAX_LEVELS; uLevel++)
	{
		if(bUsed[uLevel])
		{
			gLevels[gLevelCount++] = (byte)uLevel;
		}
	}
	if(!gLevelCount)
	{
		return UACPI_ITERATION_DECISION_CONTINUE;
	}
	gScreen = pNode;
	return UACPI_ITERATION_DECISION_BREAK;
}

//Writes the brightness to what we use. 0 is off, which only the register can.
static void Apply(uint uPercent)
{
	if(gRegister)
	{
		const uint uValue = *gRegister;
		const uint uFrequency = uValue >> 16;
		*gRegister = (uValue & 0xFFFF0000u) | (uFrequency * uPercent / 100);
		return;
	}
	if(gDuty)
	{
		*gDuty = (*gDuty & 0xFFFF0000u) | (gPeriod * uPercent / 100);
		return;
	}
	if(!gScreen)
	{
		return;
	}
	uint uBest = 0;
	const uint uWanted = uPercent * gLevels[gLevelCount - 1] / 100;
	for(uint uLevel = 0; uLevel < gLevelCount; uLevel++)
	{
		const int iOff = (int)gLevels[uLevel] - (int)uWanted;
		const int iBest = (int)gLevels[uBest] - (int)uWanted;
		uBest = ((iOff < 0 ? -iOff : iOff) < (iBest < 0 ? -iBest : iBest)) ? uLevel : uBest;
	}
	uacpi_object *pLevel = uacpi_object_create_integer(gLevels[uBest]);
	if(pLevel)
	{
		uacpi_object_array Arguments;
		Arguments.objects = &pLevel;
		Arguments.count = 1;
		(void)uacpi_execute(gScreen, "_BCM", &Arguments);
		uacpi_object_unref(pLevel);
	}
}

void Backlight::Setup(void)
{
	MutexGuard Guard(&gLock);
	FindRegister();
	FindSandyBridge();
	if(!gRegister && !gDuty && uacpi_namespace_root())
	{
		(void)uacpi_namespace_for_each_child(uacpi_namespace_root(), TakeScreen, NULL, UACPI_OBJECT_DEVICE_BIT, UACPI_MAX_DEPTH_ANY, NULL);
	}
	gPercent = 100; //_BCM can not be read back reliably.
	if(gRegister)
	{
		const uint uValue = *gRegister;
		gPercent = ((uValue & 0xFFFF) * 100 + (uValue >> 16) / 2) / (uValue >> 16);
		gPercent = (gPercent > 100) ? 100 : gPercent;
	}
	else if(gDuty)
	{
		gPercent = ((*gDuty & 0xFFFF) * 100 + gPeriod / 2) / gPeriod;
	}
	Serial->Log("Backlight: %s", gRegister || gDuty ? "register of the graphics" : gScreen ? "ACPI" : "can not be set");
}

bool Backlight::Get(uint *pPercent)
{
	MutexGuard Guard(&gLock);
	*pPercent = gPercent;
	return gRegister || gDuty || gScreen;
}

bool Backlight::Set(uint uPercent)
{
	MutexGuard Guard(&gLock);
	if(!gRegister && !gDuty && !gScreen)
	{
		return false;
	}
	gPercent = (uPercent < POWER_DIMMEST) ? POWER_DIMMEST : (uPercent > 100) ? 100 : uPercent;
	if(!gBlank)
	{
		Apply(gPercent);
	}
	return true;
}

void Backlight::Step(bool bUp)
{
	uint uPercent = 0;
	if(Backlight::Get(&uPercent))
	{
		(void)Backlight::Set(bUp ? uPercent + KEY_STEP : (uPercent > KEY_STEP) ? uPercent - KEY_STEP : 0);
	}
}

void Backlight::Blank(bool bBlank)
{
	MutexGuard Guard(&gLock);
	if((gRegister || gDuty || gScreen) && bBlank != gBlank)
	{
		gBlank = bBlank;
		Apply(bBlank ? 0 : gPercent);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
