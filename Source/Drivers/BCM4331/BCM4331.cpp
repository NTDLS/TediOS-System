////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _BCM4331_CPP_
#define _BCM4331_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wi-Fi cards for PCI Express with the chip Broadcom BCM4331, as in MacBooks of 2011 and 2012. See Chip.h for the chip.

    2.4 GHz only, with the speeds of 802.11b and 802.11g, up to 54 MBit/s. This file is the adapter for Wifi.cpp, Mac.cpp moves the frames.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"
#include "../../Kernel/Source/Core/Random.h"
#include "../../Kernel/Source/FileSystems/FileManager.h"
#include "Mac.h"
#include "Radio.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Broadcom BCM4331, Wi-Fi", DRIVERKIND_WIFI, {
	{ DRIVERBUS_PCI, { 0x14E4, 0x4331 } }
}};

#define FIRMWARE_FILE			"System\\Drivers\\BCM4331.fw"
#define FIRMWARE_MAX_BYTES		(256 * 1024)
#define FIRMWARE_PARTS			3

static Chip gChip;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Splits the file into its parts. False if it is not there or damaged. The memory stays.
static bool LoadFile(FIRMWARE *pFirmware)
{
	SYSFILEINFO File;
	const uint uHandle = (Files->GetFileInfo(FIRMWARE_FILE, &File) && File.uSize <= FIRMWARE_MAX_BYTES) ? Files->OpenFile(FIRMWARE_FILE, FILE_READ) : 0;
	if(!uHandle)
	{
		return false;
	}
	byte *pData = (byte *)malloc((uint)File.uSize);
	const bool bRead = pData && Files->ReadFile(uHandle, pData, (uint)File.uSize) == File.uSize;
	Files->CloseFile(uHandle);

	const byte *pParts[FIRMWARE_PARTS];
	uint uBytes[FIRMWARE_PARTS];
	uint uAt = 0;
	for(uint uPart = 0; bRead && uPart < FIRMWARE_PARTS; uPart++)
	{
		if(uAt + 4 > File.uSize)
		{
			return false;
		}
		uBytes[uPart] = *(const uint *)(pData + uAt);
		uAt += 4;
		if(uBytes[uPart] > File.uSize - uAt)
		{
			return false;
		}
		pParts[uPart] = pData + uAt;
		uAt += uBytes[uPart];
	}
	if(!bRead)
	{
		return false;
	}
	pFirmware->pCode = pParts[0];
	pFirmware->uCodeBytes = uBytes[0];
	pFirmware->pValues = pParts[1];
	pFirmware->uValuesBytes = uBytes[1];
	pFirmware->pBandValues = pParts[2];
	pFirmware->uBandValuesBytes = uBytes[2];
	return true;
}

#define WORK_TIME				50			//Milliseconds. The interrupt wakes the thread before that.
#define POLL_TIME				4			//Without interrupts.
#define MAX_PER_WORK			64

static const byte gChannels[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

static FIRMWARE gFirmware;
static NETDEVICE *gNetwork;
static uint gChannel;
static uint gVector;					//Of the interrupt, 0 if it does not come.
static volatile uint gInterrupts;

//Only wakes the thread: the card is not touched here, as the thread may be looking at another of its cores.
static void Interrupt(struct regs *r)
{
	(void)r;
	gInterrupts++;
	Wifi::Wake();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Start(void *pContext)
{
	(void)pContext;
	const uint uStart = GetTickCount();
	if(!gChip.PowerOn() || !gChip.LoadFirmware(&gFirmware) || !Radio::Start(&gChip) || !Mac::Start(&gChip, gNetwork->uMac))
	{
		gChip.PowerOff();
		return false;
	}
	gChannel = 1;
	gInterrupts = 0;
	if(gVector)
	{
		gChip.RouteInterrupt();
		Mac::AllowInterrupts();
	}
	Mac::Run(true);
	Serial->Log("Wi-Fi: %s has started, that took %u ms.", gNetwork->sName, GetTickCount() - uStart);
	return true;
}

static void Stop(void *pContext)
{
	(void)pContext;
	Mac::Stop();
	Radio::Stop();
	gChip.PowerOff();
}

static bool SetChannel(void *pContext, uint uChannel)
{
	(void)pContext;
	if(uChannel == gChannel)
	{
		return true;
	}
	Mac::Run(false);
	const bool bChanged = Radio::SetChannel(uChannel);
	Mac::Run(true);
	gChannel = bChanged ? uChannel : 0;
	return bChanged;
}

static bool SetLink(void *pContext, const WIFILINK *pLink)
{
	(void)pContext;
	Mac::SetAccessPoint((pLink->bJoining || pLink->bJoined) ? pLink->uAddress : NULL, pLink->bScan);
	return true;
}

static bool HasRoom(void *pContext)
{
	(void)pContext;
	return Mac::HasRoom();
}

static bool Send(void *pContext, const byte *pFrame, uint uBytes, uint uRate)
{
	(void)pContext;
	return Mac::Send(pFrame, uBytes, uRate, gChannel);
}

static uint Work(void *pContext, uint uNow)
{
	(void)pContext;
	(void)uNow;
	Mac::TakeInterrupt();
	MACFRAME Frame;
	uint uCount = 0;
	while(uCount < MAX_PER_WORK && Mac::Receive(&Frame))
	{
		if(Frame.uBytes <= WIFI_MAX_FRAME)
		{
			const WIFIRECEIVED Info = { Frame.iSignal, gChannel };
			Wifi::Input(Frame.pFrame, Frame.uBytes, &Info);
		}
		Mac::Release();
		uCount++;
	}
	Mac::Reap();
	if(uCount == MAX_PER_WORK)
	{
		Wifi::Wake(); //There can be more.
	}
	return (gVector && gInterrupts) ? WORK_TIME : POLL_TIME;
}

bool StartDriver(DRIVERSTART *pStart)
{
	if(gNetwork)
	{
		return false; //There is only room for one of these.
	}
	if(!LoadFile(&gFirmware))
	{
		Serial->Log("Wi-Fi: the firmware %s is missing or damaged.", FIRMWARE_FILE);
		return false;
	}
	PCI::PowerOn(pStart->pPci);
	PCI::Enable(pStart->pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	if(!gChip.Open(pStart->pPci))
	{
		Serial->Log("Wi-Fi: the chip does not have a core for Wi-Fi.");
		return false;
	}
	gNetwork = pStart->pNetwork;
	memcpy(gNetwork->uMac, gChip.Calibration()->il0mac, 6);
	const byte *pMac = gNetwork->uMac;
	if((pMac[0] & 1) || !(pMac[0] | pMac[1] | pMac[2] | pMac[3] | pMac[4] | pMac[5]))
	{
		Serial->Log("Wi-Fi: the card has no address, so it gets another one at each start.");
		Random::Get(gNetwork->uMac, 6);
		gNetwork->uMac[0] = (gNetwork->uMac[0] & 0xFC) | 0x02;
	}
	gNetwork->sName = "Broadcom BCM4331 (Wi-Fi)";

	gVector = IRQ_AllocateVector("Wi-Fi", Interrupt, false);
	if(gVector && !PCI::EnableMsi(pStart->pPci, Scheduler::GetCpu(0)->uApicId, gVector))
	{
		IRQ_FreeVector(gVector);
		gVector = 0;
	}

	WIFIDEVICE Device;
	memset(&Device, 0, sizeof(Device));
	Device.pNetwork = gNetwork;
	Device.pContext = gNetwork;
	Device.pChannels = gChannels;
	Device.uChannels = sizeof(gChannels);
	Device.Start = Start;
	Device.Stop = Stop;
	Device.Work = Work;
	Device.HasRoom = HasRoom;
	Device.SetChannel = SetChannel;
	Device.SetLink = SetLink;
	Device.Send = Send;
	(void)Wifi::Add(&Device); //Also when there is no room for it: the card stays, but never connects.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
