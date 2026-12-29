////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BATTERY_CPP_
#define _BATTERY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The batteries, the mains adapter and the lid, see Battery.h.

    A battery says what it holds in its static information (_BIF, or the newer _BIX), and how it is now in _BST. Capacities are
        in mWh or in mAh, the rate in mW or mA to match, so the time that is left is the same calculation for both.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Uacpi.h"

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Battery.h"
#include "Scheduler.h"

#include "../Drivers/SerialPort.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_BATTERIES		4
#define UNKNOWN				0xFFFFFFFFull
#define STATE_DISCHARGING	1u			//Bits of the first number of _BST.
#define STATE_CHARGING		2u
#define STA_BATTERY			0x10u		//In _STA of a battery device: there is a battery in it.

static uacpi_namespace_node *gBatteries[MAX_BATTERIES];
static uint gBatteryCount;
static uacpi_namespace_node *gAdapter;
static uacpi_namespace_node *gLid;

static MUTEX gLock;						//For gInfo.
static SYSPOWERINFO gInfo;
static bool gLidClosed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uacpi_iteration_decision TakeBattery(void *pArgument, uacpi_namespace_node *pNode, uacpi_u32 uDepth)
{
	(void)pArgument;
	(void)uDepth;
	if(gBatteryCount < MAX_BATTERIES)
	{
		gBatteries[gBatteryCount++] = pNode;
	}
	return UACPI_ITERATION_DECISION_CONTINUE;
}

static uacpi_iteration_decision TakeFirst(void *pArgument, uacpi_namespace_node *pNode, uacpi_u32 uDepth)
{
	(void)uDepth;
	*(uacpi_namespace_node **)pArgument = pNode;
	return UACPI_ITERATION_DECISION_BREAK;
}

//The numbers in the package that a program returns. Those that are not numbers, or missing, are UNKNOWN.
static bool ReadNumbers(uacpi_namespace_node *pNode, const char *sProgram, uacpi_u64 *pOut, uint uCount)
{
	uacpi_object *pResult = NULL;
	if(uacpi_eval_simple_package(pNode, sProgram, &pResult) != UACPI_STATUS_OK)
	{
		return false;
	}
	uacpi_object_array Items;
	const bool bResult = uacpi_object_get_package(pResult, &Items) == UACPI_STATUS_OK;
	for(uint uItem = 0; uItem < uCount; uItem++)
	{
		if(!bResult || uItem >= Items.count || uacpi_object_get_integer(Items.objects[uItem], &pOut[uItem]) != UACPI_STATUS_OK)
		{
			pOut[uItem] = UNKNOWN;
		}
	}
	uacpi_object_unref(pResult);
	return bResult;
}

//What it holds when full: the last value that it was charged to, else what it was made for.
static uacpi_u64 FullCapacity(uacpi_namespace_node *pNode)
{
	uacpi_u64 uValues[4];
	const bool bExtended = ReadNumbers(pNode, "_BIX", uValues, 4); //Its first number is a revision.
	if(!bExtended && !ReadNumbers(pNode, "_BIF", uValues, 3))
	{
		return 0;
	}
	const uacpi_u64 uDesign = uValues[bExtended ? 2 : 1];
	const uacpi_u64 uLast = uValues[bExtended ? 3 : 2];
	return (uLast && uLast != UNKNOWN) ? uLast : (uDesign != UNKNOWN) ? uDesign : 0;
}

void Battery::Refresh(void)
{
	uacpi_u64 uFull = 0, uRemaining = 0, uRate = 0;
	bool bCharging = false, bDischarging = false, bAny = false;
	for(uint uBattery = 0; uBattery < gBatteryCount; uBattery++)
	{
		uacpi_u32 uStatus = 0;
		if(uacpi_eval_sta(gBatteries[uBattery], &uStatus) != UACPI_STATUS_OK || !(uStatus & STA_BATTERY))
		{
			continue;
		}
		uacpi_u64 uState[3]; //State, rate, what is left.
		const uacpi_u64 uCapacity = FullCapacity(gBatteries[uBattery]);
		if(!uCapacity || !ReadNumbers(gBatteries[uBattery], "_BST", uState, 3) || uState[2] == UNKNOWN)
		{
			continue;
		}
		bAny = true;
		uFull += uCapacity;
		uRemaining += (uState[2] > uCapacity) ? uCapacity : uState[2];
		uRate += (uState[1] == UNKNOWN) ? 0 : uState[1];
		bCharging = bCharging || (uState[0] != UNKNOWN && (uState[0] & STATE_CHARGING));
		bDischarging = bDischarging || (uState[0] != UNKNOWN && (uState[0] & STATE_DISCHARGING));
	}

	uacpi_u64 uMains = 0;
	const bool bMains = (gAdapter && uacpi_eval_simple_integer(gAdapter, "_PSR", &uMains) == UACPI_STATUS_OK) ? uMains != 0 : !bDischarging;
	uacpi_u64 uOpen = 1;
	const bool bLid = gLid && uacpi_eval_simple_integer(gLid, "_LID", &uOpen) == UACPI_STATUS_OK;
	gLidClosed = bLid && !uOpen;

	MutexGuard Guard(&gLock);
	gInfo.uFlags = (bAny ? POWER_BATTERY : 0) | (bMains ? POWER_MAINS : 0) | ((bAny && bCharging) ? POWER_CHARGING : 0)
		| (bLid ? POWER_LID : 0) | (gLidClosed ? POWER_LID_CLOSED : 0);
	gInfo.uPercent = uFull ? (uint)((uRemaining * 100 + uFull / 2) / uFull) : 0;
	gInfo.uMinutes = 0;
	if(uRate && (bCharging || bDischarging))
	{
		const uacpi_u64 uToGo = bCharging ? uFull - uRemaining : uRemaining;
		gInfo.uMinutes = (uint)(uToGo * 60 / uRate);
	}
}

void Battery::Setup(void)
{
	(void)uacpi_find_devices("PNP0C0A", TakeBattery, NULL);
	(void)uacpi_find_devices("ACPI0003", TakeFirst, &gAdapter);
	(void)uacpi_find_devices("PNP0C0D", TakeFirst, &gLid);
	Serial->Log("ACPI: %u battery devices, %s adapter, %s lid", gBatteryCount, gAdapter ? "an" : "no", gLid ? "a" : "no");
	Battery::Refresh();
}

bool Battery::LidClosed(void)
{
	return gLidClosed;
}

void Battery::Get(SYSPOWERINFO *pOut)
{
	MutexGuard Guard(&gLock);
	*pOut = gInfo;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
