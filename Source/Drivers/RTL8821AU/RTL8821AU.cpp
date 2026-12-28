////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RTL8821AU_CPP_
#define _RTL8821AU_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    USB adapters for Wi-Fi with the chip Realtek RTL8811AU or RTL8821AU: 2.4 and 5 GHz, one antenna. See Chip.h for the chip.

    This file moves the frames between the adapter and Wifi.cpp, whose thread calls everything here that waits:
        - Received: a transfer has several frames, each with some words in front and filled up to a multiple of 8 bytes. If the buffer is full, the last frame goes
            on in the next one.
        - Sent: each frame is a transfer of its own, also with words in front. The adapter has several pipes: the first is for frames that start and keep a
            connection, another one for data.
    A pipe only has one transfer at a time, and the function that is called at its end starts the next one at once. The buffers are used in a ring.
        gUsb->pHost->Lock keeps that apart from the thread.

    Used are the speeds of 802.11a and 802.11g, up to 54 MBit/s. The chip can do more: 802.11n and 802.11ac need groups of frames, which WifiStation can not take apart.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"
#include "../../Kernel/Source/Core/Random.h"
#include "../../Kernel/Source/FileSystems/FileManager.h"
#include "Chip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Realtek RTL8811AU and RTL8821AU, USB, Wi-Fi", DRIVERKIND_WIFI, {
	{ DRIVERBUS_USB, { 0x0BDA, 0x0811 } },	//RTL8811AU
	{ DRIVERBUS_USB, { 0x0BDA, 0x0821 } },	//RTL8821AU
	{ DRIVERBUS_USB, { 0x0BDA, 0xA811 } },
	{ DRIVERBUS_USB, { 0x0411, 0x0242 } },	//Buffalo WI-U2-433DM
	{ DRIVERBUS_USB, { 0x0411, 0x029B } },	//Buffalo WI-U2-433DHP
	{ DRIVERBUS_USB, { 0x04BB, 0x0953 } },	//I-O Data WN-AC433UK
	{ DRIVERBUS_USB, { 0x056E, 0x4007 } },	//Elecom WDB-433SU2M2
	{ DRIVERBUS_USB, { 0x056E, 0x400E } },	//Elecom
	{ DRIVERBUS_USB, { 0x056E, 0x400F } },	//Elecom
	{ DRIVERBUS_USB, { 0x0846, 0x9052 } },	//Netgear A6100
	{ DRIVERBUS_USB, { 0x0E66, 0x0023 } },	//Hawking HD65U
	{ DRIVERBUS_USB, { 0x2001, 0x3314 } },	//D-Link DWA-171
	{ DRIVERBUS_USB, { 0x2001, 0x3318 } },	//D-Link DWA-172
	{ DRIVERBUS_USB, { 0x2019, 0xAB32 } },	//Planex GW-450S
	{ DRIVERBUS_USB, { 0x20F4, 0x804B } },	//TRENDnet TEW-804UB
	{ DRIVERBUS_USB, { 0x2357, 0x011E } },	//TP-Link Archer T2U Nano
	{ DRIVERBUS_USB, { 0x2357, 0x011F } },	//TP-Link Archer T2U
	{ DRIVERBUS_USB, { 0x2357, 0x0120 } },	//TP-Link Archer T2U Plus
	{ DRIVERBUS_USB, { 0x2357, 0x0122 } },	//TP-Link
	{ DRIVERBUS_USB, { 0x3823, 0x6249 } },	//Obihai
	{ DRIVERBUS_USB, { 0x7392, 0xA811 } },	//Edimax EW-7811UTC
	{ DRIVERBUS_USB, { 0x7392, 0xA812 } },	//Edimax EW-7811UTC
	{ DRIVERBUS_USB, { 0x7392, 0xA813 } }	//Edimax EW-7811UTC
}};

//The program for the processor of the chip. It is from Realtek, see RTL8821AU.license.txt.
#define FIRMWARE_FILE		"System\\Drivers\\RTL8821AU.fw"
#define FIRMWARE_MAX_BYTES	0x8000

static const byte gChannels[] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13,
	36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 140, 144, 149, 153, 157, 161, 165
};

#define RX_BUFFERS			8
#define RX_BUFFER_BYTES		0x4000
#define TX_BUFFERS			64
#define TX_BUFFER_BYTES		2048
#define TX_DATA_BUFFERS		48		//The others are for the frames that keep the connection.
#define BUFFER_PAGES		((RX_BUFFERS * RX_BUFFER_BYTES + TX_BUFFERS * TX_BUFFER_BYTES) / USB_PAGE)
#define CARRY_BYTES			4096	//The largest frame that goes on in the next buffer.
#define FRAME_CHECKSUM		4

#define WORK_TIME			500		//Milliseconds.
#define REPAIR_TIME			50
#define STUCK_TIME			3000	//A frame that was not sent by then never will be.
#define REPORT_TIME			10000
#define MAX_REPAIRS			20

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUFFER_FREE			0
#define BUFFER_READY		1		//It can be sent, or has frames.
#define BUFFER_MOVING		2		//The host reads or writes it.

typedef struct _tag_Buffer {
	byte *pData;
	uint uBytes;
	volatile uint uState;
} BUFFER;

//A pipe to the adapter. After Start(), everything is used with the lock.
typedef struct _tag_Queue {
	USBPIPE Pipe;
	USBTRANSFER Out;
	BUFFER *pBuffers;
	uint uCount;
	uint uFree;						//The next one for a frame.
	uint uMoving;					//The one that is sent, or is sent next.
	bool bEnd;						//The end of the last frame is on its way: an empty packet.
	volatile bool bFailed;			//Nothing is started until Work() has repaired the pipe.
	uint uStarted;					//When the last transfer has started.
} QUEUE;

static USBDEVICE *gUsb;				//NULL while there is no adapter.
static Chip gChip;
static byte *gMemory;
static byte *gFirmware;
static uint gFirmwareBytes;

static USBPIPE gInPipe;
static USBTRANSFER gIn;
static BUFFER gRx[RX_BUFFERS];
static uint gRxMoving;				//The buffer that the host fills, or fills next.
static uint gRxReading;				//Only for the thread.
static volatile bool gInFailed;

static BUFFER gTx[TX_BUFFERS];
static QUEUE gQueues[2];
static uint gQueueCount;			//1 if the adapter has only one pipe: then all frames go there.
#define DATA_QUEUE			0
#define CONTROL_QUEUE		1

//Only for the thread.
static byte gCarry[CARRY_BYTES];	//The start of a frame that goes on.
static uint gCarryBytes;
static uint gChannel;
static uint gRepairs;
static uint gStarted;
static bool gReported;
static uint gFramesIn;
static uint gFramesDamaged;
static uint gFramesOut;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the host fill the next buffer, if it is free. With the lock.
static void StartIn(void)
{
	BUFFER *pBuffer = &gRx[gRxMoving];
	if(gInFailed || gInPipe.pActive || pBuffer->uState != BUFFER_FREE)
	{
		return; //The thread starts it again when it has read a buffer.
	}
	gIn.pData = pBuffer->pData;
	pBuffer->uState = BUFFER_MOVING;
	if(!UsbSubmitLocked(&gIn))
	{
		pBuffer->uState = BUFFER_FREE;
		gInFailed = true;
	}
}

//The host has filled a buffer. With the lock, on any CPU.
static void InDone(USBTRANSFER *pTransfer)
{
	BUFFER *pBuffer = &gRx[gRxMoving];
	if(pTransfer->uStatus != USB_DONE)
	{
		pBuffer->uState = BUFFER_FREE;
		gInFailed = true;
	}
	else if(pTransfer->uMoved)
	{
		pBuffer->uBytes = pTransfer->uMoved;
		AtomicStore(&pBuffer->uState, BUFFER_READY);
		gRxMoving = (gRxMoving + 1) % RX_BUFFERS;
		StartIn();
	}
	else{
		pBuffer->uState = BUFFER_FREE;
		StartIn();
	}
	Wifi::Wake();
}

//Sends the next frame, if there is one and none is on its way. With the lock.
static void StartOut(QUEUE *pQueue)
{
	BUFFER *pBuffer = &pQueue->pBuffers[pQueue->uMoving];
	if(pQueue->bFailed || pQueue->Pipe.pActive || pBuffer->uState != BUFFER_READY)
	{
		return;
	}
	pQueue->Out.pData = pBuffer->pData;
	pQueue->Out.uBytes = pQueue->bEnd ? 0 : pBuffer->uBytes;
	pQueue->uStarted = GetTickCount();
	pBuffer->uState = BUFFER_MOVING;
	if(!UsbSubmitLocked(&pQueue->Out))
	{
		pBuffer->uState = BUFFER_READY;
		pQueue->bFailed = true;
	}
}

//The adapter has taken a frame. With the lock, on any CPU.
static void OutDone(USBTRANSFER *pTransfer)
{
	QUEUE *pQueue = (QUEUE *)pTransfer->pContext;
	BUFFER *pBuffer = &pQueue->pBuffers[pQueue->uMoving];
	const bool bGood = (pTransfer->uStatus == USB_DONE);
	//The adapter sees the end of a frame by a packet that is not full.
	if(bGood && !pQueue->bEnd && pBuffer->uBytes % pQueue->Pipe.uMaxPacket == 0)
	{
		pQueue->bEnd = true;
		pBuffer->uState = BUFFER_READY;
	}
	else{
		pQueue->bEnd = false;
		pBuffer->uState = BUFFER_FREE;
		pQueue->uMoving = (pQueue->uMoving + 1) % pQueue->uCount;
	}
	pQueue->bFailed = pQueue->bFailed || !bGood;
	StartOut(pQueue);
	Wifi::Wake();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasRoom(void *pContext)
{
	(void)pContext;
	const QUEUE *pQueue = &gQueues[DATA_QUEUE];
	return AtomicLoad(&pQueue->pBuffers[pQueue->uFree].uState) == BUFFER_FREE;
}

static bool Send(void *pContext, const byte *pFrame, uint uBytes, uint uRate)
{
	(void)pContext;
	const bool bData = (pFrame[0] & 0x0C) == 0x08 && !(pFrame[4] & 1);
	QUEUE *pQueue = &gQueues[(bData || gQueueCount == 1) ? DATA_QUEUE : CONTROL_QUEUE];
	BUFFER *pBuffer = &pQueue->pBuffers[pQueue->uFree];
	if(uBytes + CHIP_HEADER_BYTES > TX_BUFFER_BYTES || AtomicLoad(&pBuffer->uState) != BUFFER_FREE)
	{
		return false;
	}
	gChip.WriteHeader(pBuffer->pData, pFrame, uBytes, uRate);
	memcpy(pBuffer->pData + CHIP_HEADER_BYTES, pFrame, uBytes);
	pBuffer->uBytes = CHIP_HEADER_BYTES + uBytes;
	pQueue->uFree = (pQueue->uFree + 1) % pQueue->uCount;
	gFramesOut++;

	const uint uFlags = KLock_Acquire(&gUsb->pHost->Lock);
	pBuffer->uState = BUFFER_READY;
	StartOut(pQueue);
	KLock_Release(&gUsb->pHost->Lock, uFlags);
	return true;
}

static bool SetChannel(void *pContext, uint uChannel)
{
	(void)pContext;
	gChannel = uChannel;
	return gChip.SetChannel(uChannel);
}

static bool SetLink(void *pContext, const WIFILINK *pLink)
{
	(void)pContext;
	return gChip.SetLink(pLink);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the first bytes say about how long everything is. 0 if there is nothing more.
static uint TotalBytes(const byte *pData, uint uLength, CHIPRECEIVED *pOut)
{
	gChip.ReadHeader(pData, uLength, pOut);
	return pOut->uBytes ? CHIP_RECEIVED_BYTES + pOut->uOffset + pOut->uBytes : 0;
}

//One frame, with the words in front of it.
static void ReadFrame(byte *pData, uint uLength)
{
	CHIPRECEIVED Received;
	(void)TotalBytes(pData, uLength, &Received);
	if(Received.bReport)
	{
		return; //Like that the radio has been calibrated.
	}
	if(Received.bDamaged || Received.uBytes <= FRAME_CHECKSUM || Received.uBytes > WIFI_MAX_FRAME)
	{
		gFramesDamaged++;
		return;
	}
	gFramesIn++;
	const WIFIRECEIVED Info = { Received.iSignal, gChannel };
	Wifi::Input(pData + CHIP_RECEIVED_BYTES + Received.uOffset, Received.uBytes - FRAME_CHECKSUM, &Info);
}

//Adds what is missing to the frame that has started in the last buffer. Returns how many bytes it has used.
static uint FinishCarry(const byte *pData, uint uBytes)
{
	uint uUsed = 0;
	uint uTotal = CHIP_RECEIVED_BYTES;
	for(uint uStep = 0; uStep < 2; uStep++) //The words, and then all of it.
	{
		const uint uMissing = (gCarryBytes < uTotal) ? uTotal - gCarryBytes : 0;
		const uint uPart = (uMissing < uBytes - uUsed) ? uMissing : uBytes - uUsed;
		memcpy(gCarry + gCarryBytes, pData + uUsed, uPart);
		gCarryBytes += uPart;
		uUsed += uPart;
		if(gCarryBytes < uTotal)
		{
			return uUsed; //It goes on in the one after.
		}
		CHIPRECEIVED Received;
		uTotal = TotalBytes(gCarry, gCarryBytes, &Received);
		if(!uTotal || uTotal > CARRY_BYTES)
		{
			gCarryBytes = 0;
			return uBytes; //Nobody knows where the next one starts.
		}
	}
	ReadFrame(gCarry, uTotal);
	gCarryBytes = 0;
	return (uUsed + 7) & ~7u;
}

//All frames of a buffer. What the adapter says is not trusted: a wrong number must not lead out of the buffer.
static void ReadBuffer(byte *pData, uint uBytes, bool bFull)
{
	uint uAt = gCarryBytes ? FinishCarry(pData, uBytes) : 0;
	while(uAt < uBytes)
	{
		const uint uLeft = uBytes - uAt;
		CHIPRECEIVED Received;
		const uint uTotal = (uLeft >= CHIP_RECEIVED_BYTES) ? TotalBytes(pData + uAt, uLeft, &Received) : CHIP_RECEIVED_BYTES;
		if(!uTotal)
		{
			return;
		}
		if(uTotal > uLeft)
		{
			if(bFull && uTotal <= CARRY_BYTES)
			{
				memcpy(gCarry, pData + uAt, uLeft);
				gCarryBytes = uLeft;
			}
			return;
		}
		ReadFrame(pData + uAt, uTotal);
		uAt += (uTotal + 7) & ~7u;
	}
}

static void ReadBuffers(void)
{
	for(uint uRound = 0; uRound < RX_BUFFERS; uRound++)
	{
		BUFFER *pBuffer = &gRx[gRxReading];
		if(AtomicLoad(&pBuffer->uState) != BUFFER_READY)
		{
			return;
		}
		const bool bFull = (pBuffer->uBytes == gIn.uBytes);
		ReadBuffer(pBuffer->pData, pBuffer->uBytes, bFull);
		if(!bFull)
		{
			gCarryBytes = 0; //The adapter has ended it, so nothing follows.
		}
		gRxReading = (gRxReading + 1) % RX_BUFFERS;
		const uint uFlags = KLock_Acquire(&gUsb->pHost->Lock);
		pBuffer->uState = BUFFER_FREE;
		StartIn();
		KLock_Release(&gUsb->pHost->Lock, uFlags);
	}
	Wifi::Wake(); //There can be more.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a pipe work again after a transfer that failed. True if it does.
static bool RepairPipe(USBPIPE *pPipe, const char *sName)
{
	if(gRepairs++ < 5)
	{
		Serial->Log("Wi-Fi: a transfer of the pipe for %s failed.", sName);
	}
	return UsbClearHalt(pPipe);
}

//Returns whether everything works now.
static bool Repair(void)
{
	KLOCK *pLock = &gUsb->pHost->Lock;
	bool bGood = true;
	if(gInFailed && !gInPipe.pActive)
	{
		bGood = RepairPipe(&gInPipe, "received frames");
		if(bGood)
		{
			gCarryBytes = 0;
			const uint uFlags = KLock_Acquire(pLock);
			gInFailed = false;
			StartIn();
			KLock_Release(pLock, uFlags);
		}
	}
	for(uint uQueue = 0; uQueue < gQueueCount; uQueue++)
	{
		QUEUE *pQueue = &gQueues[uQueue];
		if(pQueue->bFailed && !pQueue->Pipe.pActive)
		{
			const bool bRepaired = RepairPipe(&pQueue->Pipe, (uQueue == DATA_QUEUE) ? "data" : "the connection");
			bGood = bGood && bRepaired;
			const uint uFlags = KLock_Acquire(pLock);
			pQueue->bFailed = !bRepaired;
			StartOut(pQueue);
			KLock_Release(pLock, uFlags);
		}
	}
	return bGood;
}

static bool IsStuck(void)
{
	for(uint uQueue = 0; uQueue < gQueueCount; uQueue++)
	{
		if(gQueues[uQueue].Pipe.pActive && (int)(GetTickCount() - gQueues[uQueue].uStarted) > STUCK_TIME)
		{
			Serial->Log("Wi-Fi: the adapter does not send anymore (%s).", (uQueue == DATA_QUEUE) ? "data" : "connection");
			return true;
		}
	}
	return false;
}

static uint Work(void *pContext, uint uNow)
{
	(void)pContext;
	ReadBuffers();
	const bool bGood = Repair();
	gChip.Calibrate(uNow);
	gChip.Blink(uNow);
	if(!gReported && uNow - gStarted >= REPORT_TIME)
	{
		gReported = true; //For someone who has to find out why there is no connection.
		Serial->Log("Wi-Fi: in the first %u seconds, %u frames were received, %u damaged ones, and %u were sent.", REPORT_TIME / 1000, gFramesIn, gFramesDamaged, gFramesOut);
	}
	if(gChip.IsBroken() || gRepairs > MAX_REPAIRS || IsStuck())
	{
		return WIFI_ADAPTER_BROKEN;
	}
	return bGood ? WORK_TIME : REPAIR_TIME;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Shares the memory out, and forgets everything that was there before. No transfer is on its way.
static void PrepareBuffers(void)
{
	for(uint uBuffer = 0; uBuffer < RX_BUFFERS; uBuffer++)
	{
		gRx[uBuffer].pData = gMemory + uBuffer * RX_BUFFER_BYTES;
		gRx[uBuffer].uState = BUFFER_FREE;
	}
	for(uint uBuffer = 0; uBuffer < TX_BUFFERS; uBuffer++)
	{
		gTx[uBuffer].pData = gMemory + RX_BUFFERS * RX_BUFFER_BYTES + uBuffer * TX_BUFFER_BYTES;
		gTx[uBuffer].uState = BUFFER_FREE;
	}
	gRxMoving = gRxReading = gCarryBytes = 0;
	gInFailed = gReported = false;
	gRepairs = gFramesIn = gFramesOut = gFramesDamaged = 0;

	memset(&gIn, 0, sizeof(gIn));
	gIn.pPipe = &gInPipe;
	gIn.uBytes = (gUsb->pHost->uMaxBytes < RX_BUFFER_BYTES) ? gUsb->pHost->uMaxBytes & ~(USB_PAGE - 1) : RX_BUFFER_BYTES;
	gIn.pDone = InDone;
	for(uint uQueue = 0; uQueue < gQueueCount; uQueue++)
	{
		QUEUE *pQueue = &gQueues[uQueue];
		pQueue->pBuffers = (uQueue == DATA_QUEUE) ? gTx : &gTx[TX_DATA_BUFFERS];
		pQueue->uCount = (uQueue == DATA_QUEUE) ? TX_DATA_BUFFERS : TX_BUFFERS - TX_DATA_BUFFERS;
		pQueue->uFree = pQueue->uMoving = 0;
		pQueue->bEnd = pQueue->bFailed = false;
		memset(&pQueue->Out, 0, sizeof(pQueue->Out));
		pQueue->Out.pPipe = &pQueue->Pipe;
		pQueue->Out.pDone = OutDone;
		pQueue->Out.pContext = pQueue;
	}
}

//Only once, it stays in memory.
static bool ReadFirmware(void)
{
	if(gFirmware)
	{
		return true;
	}
	MutexGuard Guard(&gStorageLock);
	SYSFILEINFO File;
	const uint uHandle = (Files->GetFileInfo(FIRMWARE_FILE, &File) && File.uSize <= FIRMWARE_MAX_BYTES) ? Files->OpenFile(FIRMWARE_FILE, FILE_READ) : 0;
	byte *pData = uHandle ? (byte *)calloc((uint)File.uSize, 1) : NULL;
	if(pData && Files->ReadFile(uHandle, pData, (uint)File.uSize) == File.uSize)
	{
		gFirmware = pData;
		gFirmwareBytes = (uint)File.uSize;
	}
	else{
		free(pData);
		Serial->Log("Wi-Fi: %s can not be read. The adapter does not work without it.", FIRMWARE_FILE);
	}
	if(uHandle)
	{
		Files->CloseFile(uHandle);
	}
	return gFirmware != NULL;
}

static void CancelTransfers(void)
{
	UsbCancel(&gIn);
	for(uint uQueue = 0; uQueue < gQueueCount; uQueue++)
	{
		UsbCancel(&gQueues[uQueue].Out);
	}
}

static bool Start(void *pContext)
{
	NETDEVICE *pNetwork = (NETDEVICE *)pContext;
	const uint uStart = GetTickCount();
	byte uMac[6];
	CancelTransfers();
	PrepareBuffers();
	if(!ReadFirmware() || (gChip.IsBroken() && !gChip.Open(gUsb, gChip.PipeCount(), uMac)) || !gChip.Start(pNetwork->uMac, gFirmware, gFirmwareBytes))
	{
		return false;
	}
	gChannel = 1;
	gStarted = GetTickCount();
	Serial->Log("Wi-Fi: %s has started, that took %u ms.", pNetwork->sName, gStarted - uStart);
	const uint uFlags = KLock_Acquire(&gUsb->pHost->Lock);
	StartIn();
	KLock_Release(&gUsb->pHost->Lock, uFlags);
	return true;
}

static void Stop(void *pContext)
{
	(void)pContext;
	CancelTransfers();
	gChip.Stop();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives everything back. The pipes can be open or not.
static void End(void)
{
	UsbClose(&gInPipe);
	for(uint uQueue = 0; uQueue < 2; uQueue++)
	{
		UsbClose(&gQueues[uQueue].Pipe);
	}
	UsbFreePages(gMemory, BUFFER_PAGES);
	gMemory = NULL;
	gUsb = NULL;
}

//The adapter was unplugged.
static void Detach(void *pContext)
{
	Wifi::Remove((NETDEVICE *)pContext); //After this, nobody calls the functions above.
	End();
}

//Which pipe is for what depends on how many there are, see Chip::StartMemory().
static bool OpenPipes(const USBINTERFACE *pInterface, uint uPipes)
{
	const uint uData = (uPipes >= 3) ? 2 : uPipes - 1;
	gQueueCount = (uPipes >= 2) ? 2 : 1;
	return UsbOpen(&gInPipe, gUsb, &pInterface->BulkIn) && UsbOpen(&gQueues[DATA_QUEUE].Pipe, gUsb, &pInterface->BulkOut[uData])
		&& (gQueueCount == 1 || UsbOpen(&gQueues[CONTROL_QUEUE].Pipe, gUsb, &pInterface->BulkOut[0]));
}

bool StartDriver(DRIVERSTART *pStart)
{
	const USBINTERFACE *pInterface = pStart->pUsbInterface;
	uint uPipes = 0;
	while(uPipes < USB_BULK_OUTS && pInterface->BulkOut[uPipes].uMaxPacket)
	{
		uPipes++;
	}
	if(gUsb || !uPipes || !pInterface->BulkIn.uMaxPacket)
	{
		return false; //There is only room for one of these.
	}
	gUsb = pStart->pUsb;
	NETDEVICE *pNetwork = pStart->pNetwork;
	memset(gQueues, 0, sizeof(gQueues));
	gMemory = UsbPages(BUFFER_PAGES);
	if(!gMemory || !OpenPipes(pInterface, uPipes) || !gChip.Open(gUsb, uPipes, pNetwork->uMac))
	{
		End();
		return false;
	}
	const byte *pMac = pNetwork->uMac;
	if((pMac[0] & 1) || !(pMac[0] | pMac[1] | pMac[2] | pMac[3] | pMac[4] | pMac[5]))
	{
		Serial->Log("Wi-Fi: the adapter has no address, so it gets another one at each start.");
		Random::Get(pNetwork->uMac, 6);
		pNetwork->uMac[0] = (pNetwork->uMac[0] & 0xFC) | 0x02;
	}
	pNetwork->sName = "Realtek RTL8811AU (Wi-Fi)";
	PrepareBuffers();

	WIFIDEVICE Device;
	memset(&Device, 0, sizeof(Device));
	Device.pNetwork = pNetwork;
	Device.pContext = pNetwork;
	Device.pChannels = gChannels;
	Device.uChannels = sizeof(gChannels);
	Device.Start = Start;
	Device.Stop = Stop;
	Device.Work = Work;
	Device.HasRoom = HasRoom;
	Device.SetChannel = SetChannel;
	Device.SetLink = SetLink;
	Device.Send = Send;
	if(!UsbAddFunction(gUsb, Detach, pNetwork))
	{
		End();
		return false;
	}
	if(!Wifi::Add(&Device))
	{
		Serial->Log("Wi-Fi: there are too many adapters, or there is not enough memory.");
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
