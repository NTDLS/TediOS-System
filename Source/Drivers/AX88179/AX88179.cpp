////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _AX88179_CPP_
#define _AX88179_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    USB network adapters with the chip ASIX AX88179 or AX88178A: Ethernet with up to 1 GBit/s.

    The chip has registers, which are read and written with requests to the device. The frames go over two pipes:
        - Received: the chip collects frames for a moment and sends them together. They come first, each filled up to a multiple of 8 bytes, then a word
            for each frame with its length, and at the end a word that says how many there are and where their words start.
        - Sent: each frame is a transfer of its own, with two words in front.

    There is no public manual. The meaning of the registers is from the driver "axge" of FreeBSD.

    There are RX_BUFFERS and TX_BUFFERS, which are used in a ring. A pipe only has one transfer at a time, and the function that is called at its end
        starts the next one at once. gUsb->pHost->Lock keeps that apart from Send() and Receive(), but nobody copies a frame while he has it.

    Everything that waits is done by the USB thread: the start, the end, and Work(), which looks for the cable and repairs a pipe.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The AX88179A has the numbers of the AX88179 and a higher release. It sends its frames in another way.
#define LAST_RELEASE		0x01FF

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "ASIX AX88179, USB", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_USB, { 0x0B95, 0x1790, 0, LAST_RELEASE } },
	{ DRIVERBUS_USB, { 0x0B95, 0x178A, 0, LAST_RELEASE } },	//AX88178A
	{ DRIVERBUS_USB, { 0x04B4, 0x3610, 0, LAST_RELEASE } },	//Cypress GX3
	{ DRIVERBUS_USB, { 0x04E8, 0xA100, 0, LAST_RELEASE } },	//Samsung
	{ DRIVERBUS_USB, { 0x050D, 0x0128, 0, LAST_RELEASE } },	//Belkin
	{ DRIVERBUS_USB, { 0x0711, 0x0179, 0, LAST_RELEASE } },	//Magic Control
	{ DRIVERBUS_USB, { 0x0930, 0x0A13, 0, LAST_RELEASE } },	//Toshiba
	{ DRIVERBUS_USB, { 0x0DF6, 0x0072, 0, LAST_RELEASE } },	//Sitecom
	{ DRIVERBUS_USB, { 0x17EF, 0x304B, 0, LAST_RELEASE } },	//Lenovo
	{ DRIVERBUS_USB, { 0x2001, 0x4A00, 0, LAST_RELEASE } }	//D-Link
}};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REQUEST_MAC			0x01	//The registers below.
#define REQUEST_PHY			0x02	//Those of the PHY, the part with the cable.
#define PHY_NUMBER			3

#define REG_RX_CONTROL		0x0B
#define RX_BROADCAST		0x0008
#define RX_START			0x0080
#define RX_DROP_BAD			0x0100

#define REG_MAC_ADDRESS		0x10

#define REG_MEDIUM			0x22
#define MEDIUM_GIGABIT		0x0001
#define MEDIUM_FULL_DUPLEX	0x0002
#define MEDIUM_CLOCK_125	0x0008
#define MEDIUM_RX_PAUSE		0x0010
#define MEDIUM_TX_PAUSE		0x0020
#define MEDIUM_RECEIVE		0x0100
#define MEDIUM_100			0x0200

#define REG_WAKE			0x24

#define REG_PHY_POWER		0x26
#define PHY_POWER_ON		0x0020

#define REG_RX_COLLECT		0x2E	//5 bytes, see COLLECT.

#define REG_CLOCK			0x33
#define CLOCK_ON			0x03

#define REG_RX_CHECKSUMS	0x34
#define REG_TX_CHECKSUMS	0x35

#define REG_PAUSE_HIGH		0x54	//When the chip asks the other side to wait, and when to go on.
#define REG_PAUSE_LOW		0x55

//The registers of the PHY are those that all have.
#define PHY_CONTROL			0
#define PHY_RESET			0x8000
#define PHY_NEGOTIATE		0x1200	//Agrees on the speed with the other side, from now on.
#define PHY_STATUS			1
#define PHY_LINK			0x0004
#define PHY_NEGOTIATED		0x0020
#define PHY_OFFER			4		//What this side can do, and what the other one can.
#define PHY_OTHER			5
#define OFFER_10_HALF		0x0020
#define OFFER_10_FULL		0x0040
#define OFFER_100_HALF		0x0080
#define OFFER_100_FULL		0x0100
#define OFFER_PAUSE			0x0400
#define PHY_GIGABIT_OFFER	9
#define PHY_GIGABIT_OTHER	10		//The bits are 2 places higher.
#define GIGABIT_FULL		0x0200

#define RX_WORD_BAD			0xA0000000u	//The frame was damaged or dropped.

#define RX_BUFFERS			4
#define RX_BUFFER_BYTES		0x8000
#define TX_BUFFERS			64
#define TX_BUFFER_BYTES		2048
#define TX_WORDS			8		//Bytes in front of a frame.
#define BUFFER_PAGES		((RX_BUFFERS * RX_BUFFER_BYTES + TX_BUFFERS * TX_BUFFER_BYTES) / USB_PAGE)
#define MAX_CRC				4		//In case that the length of a frame has it.

#define WORK_TIME			250		//Milliseconds.
#define LINK_TIME			1000

//How long the chip collects frames before it sends them, for REG_RX_COLLECT.
typedef struct _tag_Collect {
	byte uControl;
	byte uTimeLow;
	byte uTimeHigh;
	byte uKilobytes;	//At most, but the last frame can go beyond that.
	byte uGap;
} COLLECT;

static const COLLECT gCollectSuper = { 7, 0x4F, 0x00, 0x12, 0xFF };		//Gigabit, on USB 3.
static const COLLECT gCollectHigh = { 7, 0x20, 0x03, 0x16, 0xFF };		//Gigabit, on USB 2.
static const COLLECT gCollect100 = { 7, 0xAE, 0x07, 0x18, 0xFF };		//100 MBit/s.
static const COLLECT gCollectSlow = { 7, 0xCC, 0x4C, 0x18, 0x08 };		//Everything else.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUFFER_FREE			0
#define BUFFER_FILLING		1		//Send() copies a frame there.
#define BUFFER_READY		2		//It can be sent, or has frames for Receive().
#define BUFFER_MOVING		3		//The host reads or writes it.

typedef struct _tag_Buffer {
	byte *pData;
	uint uBytes;
	uint uState;
} BUFFER;

static USBDEVICE *gUsb;				//NULL while there is no adapter.
static NETDEVICE *gNetwork;
static byte *gMemory;
static USBPIPE gInPipe;
static USBPIPE gOutPipe;
static USBTRANSFER gIn;
static USBTRANSFER gOut;

//With the lock.
static BUFFER gRx[RX_BUFFERS];
static uint gRxMoving;				//The buffer that the host fills, or fills next.
static BUFFER gTx[TX_BUFFERS];
static uint gTxFree;				//The next one for Send().
static uint gTxMoving;				//The one that is sent, or is sent next.
static volatile bool gInFailed;		//Nothing is started until Work() has repaired the pipe.
static volatile bool gOutFailed;
static volatile bool gLink;

//Only for Receive(), which one thread calls.
static uint gRxReading;
static uint gRxFrames;				//That are left in the buffer.
static uint gRxAt;					//The next frame.
static uint gRxWords;				//Its word.
static uint gRxEnd;					//Where the frames end.

//Only for the USB thread.
static uint gLinkTime;
static uint gSpeed;					//In MBit/s.
static bool gFullDuplex;
static uint gRepairs;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadRegisters(byte uRegister, void *pData, uint uBytes)
{
	return UsbControl(gUsb, USB_IN | USB_VENDOR_REQUEST, REQUEST_MAC, uRegister, uBytes, pData, uBytes) == (int)uBytes;
}

static bool WriteRegisters(byte uRegister, const void *pData, uint uBytes)
{
	return UsbControl(gUsb, USB_VENDOR_REQUEST, REQUEST_MAC, uRegister, uBytes, (void *)pData, uBytes) == (int)uBytes;
}

static bool Write8(byte uRegister, byte uValue)
{
	return WriteRegisters(uRegister, &uValue, sizeof(uValue));
}

static bool Write16(byte uRegister, ushort uValue)
{
	return WriteRegisters(uRegister, &uValue, sizeof(uValue));
}

static bool ReadPhy(uint uRegister, ushort *pValue)
{
	return UsbControl(gUsb, USB_IN | USB_VENDOR_REQUEST, REQUEST_PHY, PHY_NUMBER, uRegister, pValue, sizeof(*pValue)) == sizeof(*pValue);
}

static bool WritePhy(uint uRegister, ushort uValue)
{
	return UsbControl(gUsb, USB_VENDOR_REQUEST, REQUEST_PHY, PHY_NUMBER, uRegister, &uValue, sizeof(uValue)) == sizeof(uValue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the host fill the next buffer, if it is free. With the lock.
static void StartIn(void)
{
	BUFFER *pBuffer = &gRx[gRxMoving];
	if(gInFailed || pBuffer->uState != BUFFER_FREE)
	{
		return; //Receive() starts it again when it has read a buffer.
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
	pBuffer->uState = BUFFER_FREE;
	if(pTransfer->uStatus != USB_DONE)
	{
		gInFailed = true;
		return;
	}
	if(pTransfer->uMoved > sizeof(uint)) //Else there is no frame in it.
	{
		pBuffer->uBytes = pTransfer->uMoved;
		pBuffer->uState = BUFFER_READY;
		gRxMoving = (gRxMoving + 1) % RX_BUFFERS;
		Network::Interrupt(gNetwork, 0);
	}
	StartIn();
}

//Sends the next frame, if there is one and none is on its way. With the lock.
static void StartOut(void)
{
	BUFFER *pBuffer = &gTx[gTxMoving];
	if(gOutFailed || pBuffer->uState != BUFFER_READY)
	{
		return;
	}
	gOut.pData = pBuffer->pData;
	gOut.uBytes = pBuffer->uBytes;
	pBuffer->uState = BUFFER_MOVING;
	if(!UsbSubmitLocked(&gOut))
	{
		pBuffer->uState = BUFFER_READY;
		gOutFailed = true;
	}
}

//The adapter has taken a frame. With the lock, on any CPU.
static void OutDone(USBTRANSFER *pTransfer)
{
	gTx[gTxMoving].uState = BUFFER_FREE;
	gTxMoving = (gTxMoving + 1) % TX_BUFFERS;
	gOutFailed = gOutFailed || pTransfer->uStatus != USB_DONE;
	StartOut();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A frame is lost if there is no room, like on any network.
static bool AX88179Send(const byte *pFrame, uint uLength, uint uQueue)
{
	(void)uQueue;
	KLOCK *pLock = &gUsb->pHost->Lock;
	if(uLength > ETH_MAX_FRAME)
	{
		return false;
	}
	uint uFlags = KLock_Acquire(pLock);
	BUFFER *pBuffer = &gTx[gTxFree];
	const bool bRoom = gLink && pBuffer->uState == BUFFER_FREE;
	if(bRoom)
	{
		pBuffer->uState = BUFFER_FILLING;
		gTxFree = (gTxFree + 1) % TX_BUFFERS;
	}
	KLock_Release(pLock, uFlags);
	if(!bRoom)
	{
		return false;
	}

	uint uBytes = (uLength < ETH_MIN_FRAME) ? ETH_MIN_FRAME : uLength;
	if((uBytes + TX_WORDS) % gOutPipe.uMaxPacket == 0)
	{
		uBytes++; //The chip sees the end by a packet that is not full. IP knows its own length, so the zero does not matter.
	}
	memcpy(pBuffer->pData + TX_WORDS, pFrame, uLength);
	memset(pBuffer->pData + TX_WORDS + uLength, 0, uBytes - uLength);
	((uint *)pBuffer->pData)[0] = uBytes;
	((uint *)pBuffer->pData)[1] = 0;
	pBuffer->uBytes = uBytes + TX_WORDS;

	uFlags = KLock_Acquire(pLock);
	pBuffer->uState = BUFFER_READY;
	StartOut();
	KLock_Release(pLock, uFlags);
	return true;
}

//Looks where the frames of a buffer are. What the adapter says is not trusted: a wrong number must not lead out of the buffer.
static void OpenBuffer(const BUFFER *pBuffer)
{
	uint uEnd;
	memcpy(&uEnd, pBuffer->pData + pBuffer->uBytes - sizeof(uEnd), sizeof(uEnd));
	gRxFrames = uEnd & 0xFFFF;
	gRxEnd = uEnd >> 16;
	gRxWords = gRxEnd;
	gRxAt = 0;
}

//Copies the next good frame of the buffer. Returns its length, 0 if there is none.
static uint NextFrame(const BUFFER *pBuffer, byte *pOut)
{
	while(gRxFrames > 0 && gRxWords + sizeof(uint) <= pBuffer->uBytes - sizeof(uint))
	{
		uint uWord;
		memcpy(&uWord, pBuffer->pData + gRxWords, sizeof(uWord));
		const uint uLength = (uWord >> 16) & 0x1FFF;
		const uint uAt = gRxAt;
		if(uAt + uLength > gRxEnd)
		{
			break;
		}
		gRxFrames--;
		gRxWords += sizeof(uint);
		gRxAt += (uLength + 7) & ~7u;
		if(!(uWord & RX_WORD_BAD) && uLength >= sizeof(ETHHEADER) && uLength <= ETH_MAX_FRAME + MAX_CRC)
		{
			const uint uBytes = (uLength < ETH_MAX_FRAME) ? uLength : ETH_MAX_FRAME;
			memcpy(pOut, pBuffer->pData + uAt, uBytes);
			return uBytes;
		}
	}
	gRxFrames = 0;
	return 0;
}

static uint AX88179Receive(byte *pOut, uint uQueue)
{
	(void)uQueue;
	KLOCK *pLock = &gUsb->pHost->Lock;
	for(;;)
	{
		BUFFER *pBuffer = &gRx[gRxReading];
		if(AtomicLoad(&pBuffer->uState) != BUFFER_READY)
		{
			return 0;
		}
		if(!gRxWords)
		{
			OpenBuffer(pBuffer);
		}
		const uint uBytes = NextFrame(pBuffer, pOut);
		if(uBytes)
		{
			return uBytes;
		}
		gRxWords = 0;
		gRxReading = (gRxReading + 1) % RX_BUFFERS;
		const uint uFlags = KLock_Acquire(pLock);
		pBuffer->uState = BUFFER_FREE;
		if(gRx[gRxMoving].uState == BUFFER_FREE && !gInPipe.pActive)
		{
			StartIn();
		}
		KLock_Release(pLock, uFlags);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Resets everything, and prepares it for frames. False if the chip does not answer.
static bool StartChip(byte *pMac)
{
	if(!Write16(REG_PHY_POWER, 0) || !Write16(REG_PHY_POWER, PHY_POWER_ON))
	{
		return false;
	}
	Sleep(250);
	if(!Write8(REG_CLOCK, CLOCK_ON))
	{
		return false;
	}
	Sleep(100);
	if(!ReadRegisters(REG_MAC_ADDRESS, pMac, 6) || (pMac[0] & 1) || !(pMac[0] | pMac[1] | pMac[2] | pMac[3] | pMac[4] | pMac[5]))
	{
		return false;
	}
	return Write8(REG_PAUSE_LOW, 0x34) && Write8(REG_PAUSE_HIGH, 0x52)
		&& Write8(REG_RX_CHECKSUMS, 0) && Write8(REG_TX_CHECKSUMS, 0) //The network stack does that itself.
		&& Write8(REG_WAKE, 0)
		&& Write16(REG_RX_CONTROL, RX_START | RX_DROP_BAD | RX_BROADCAST);
}

//Offers all speeds to the other side. That takes a second or two once there is a cable.
static bool StartPhy(void)
{
	ushort uControl = PHY_RESET;
	if(!WritePhy(PHY_CONTROL, PHY_RESET))
	{
		return false;
	}
	for(uint uTry = 0; uTry < 50 && (uControl & PHY_RESET); uTry++)
	{
		Sleep(10);
		if(!ReadPhy(PHY_CONTROL, &uControl))
		{
			return false;
		}
	}
	return !(uControl & PHY_RESET)
		&& WritePhy(PHY_OFFER, 1 | OFFER_10_HALF | OFFER_10_FULL | OFFER_100_HALF | OFFER_100_FULL | OFFER_PAUSE)
		&& WritePhy(PHY_GIGABIT_OFFER, GIGABIT_FULL)
		&& WritePhy(PHY_CONTROL, PHY_NEGOTIATE);
}

//What both sides have agreed on. False if there is no cable, or they still talk about it.
static bool ReadLink(uint *pSpeed, bool *pFullDuplex, bool *pPause)
{
	ushort uStatus, uOffer, uOther, uGigabitOffer, uGigabitOther;
	//The first one still says that the link was lost when it is back.
	if(!ReadPhy(PHY_STATUS, &uStatus) || !ReadPhy(PHY_STATUS, &uStatus) || (uStatus & (PHY_LINK | PHY_NEGOTIATED)) != (PHY_LINK | PHY_NEGOTIATED))
	{
		return false;
	}
	if(!ReadPhy(PHY_OFFER, &uOffer) || !ReadPhy(PHY_OTHER, &uOther) || !ReadPhy(PHY_GIGABIT_OFFER, &uGigabitOffer)
		|| !ReadPhy(PHY_GIGABIT_OTHER, &uGigabitOther))
	{
		return false;
	}
	const uint uBoth = uOffer & uOther;
	const bool bGigabit = (uGigabitOffer & (uGigabitOther >> 2) & GIGABIT_FULL) != 0;
	*pSpeed = bGigabit ? 1000 : (uBoth & (OFFER_100_FULL | OFFER_100_HALF)) ? 100 : 10;
	*pFullDuplex = bGigabit || (uBoth & OFFER_100_FULL) || (!(uBoth & OFFER_100_HALF) && (uBoth & OFFER_10_FULL));
	*pPause = *pFullDuplex && (uBoth & OFFER_PAUSE);
	return true;
}

//Tells the chip which speed it has.
static bool SetSpeed(uint uSpeed, bool bFullDuplex, bool bPause)
{
	const bool bFast = (gUsb->uSpeed == USB_SUPER || gUsb->uSpeed == USB_HIGH);
	COLLECT Collect = !bFast || uSpeed == 10 ? gCollectSlow : (uSpeed == 100) ? gCollect100 : (gUsb->uSpeed == USB_SUPER) ? gCollectSuper : gCollectHigh;
	const uint uMost = gIn.uBytes / 1024 - 2; //One more frame can follow, and the words.
	Collect.uKilobytes = (Collect.uKilobytes < uMost) ? Collect.uKilobytes : uMost;
	const uint uMedium = MEDIUM_RECEIVE | (bFullDuplex ? MEDIUM_FULL_DUPLEX : 0) | (bPause ? MEDIUM_RX_PAUSE | MEDIUM_TX_PAUSE : 0)
		| ((uSpeed == 1000) ? MEDIUM_GIGABIT | MEDIUM_CLOCK_125 : (uSpeed == 100) ? MEDIUM_100 : 0);
	return WriteRegisters(REG_RX_COLLECT, &Collect, sizeof(Collect)) && Write16(REG_MEDIUM, uMedium);
}

//Looks if there is a cable, and tells the network when that has changed.
static void CheckLink(void)
{
	uint uSpeed = 0;
	bool bFullDuplex = false;
	bool bPause = false;
	const bool bLink = ReadLink(&uSpeed, &bFullDuplex, &bPause);
	if(bLink && (!gLink || uSpeed != gSpeed || bFullDuplex != gFullDuplex))
	{
		if(!SetSpeed(uSpeed, bFullDuplex, bPause))
		{
			return; //The next time.
		}
		gSpeed = uSpeed;
		gNetwork->uSpeed = uSpeed;
		gFullDuplex = bFullDuplex;
		Serial->Log("Network: %s is connected with %u MBit/s%s.", gNetwork->sName, uSpeed, bFullDuplex ? "" : ", half duplex");
	}
	if(bLink != gLink)
	{
		gLink = bLink;
		if(!bLink && !gUsb->bGone)
		{
			Serial->Log("Network: %s has no cable anymore.", gNetwork->sName);
		}
		Network::SetLink(gNetwork, bLink);
	}
}

//Makes a pipe work again after a transfer that failed, and goes on.
static void Repair(USBPIPE *pPipe, volatile bool *pFailed, void (*pStart)(void))
{
	if(!*pFailed || pPipe->pActive)
	{
		return;
	}
	if(gRepairs++ < 10)
	{
		Serial->Log("Network: a transfer %s %s failed.", (pPipe == &gInPipe) ? "from" : "to", gNetwork->sName);
	}
	if(UsbClearHalt(pPipe))
	{
		const uint uFlags = KLock_Acquire(&gUsb->pHost->Lock);
		*pFailed = false;
		pStart();
		KLock_Release(&gUsb->pHost->Lock, uFlags);
	}
}

static void Work(void *pContext)
{
	(void)pContext;
	Repair(&gInPipe, &gInFailed, StartIn);
	Repair(&gOutPipe, &gOutFailed, StartOut);
	if(GetTickCount() - gLinkTime >= LINK_TIME)
	{
		gLinkTime = GetTickCount();
		CheckLink();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives everything back. The pipes can be open or not.
static void End(void)
{
	UsbClose(&gInPipe);
	UsbClose(&gOutPipe);
	UsbFreePages(gMemory, BUFFER_PAGES);
	gMemory = NULL;
	gNetwork = NULL;
	gUsb = NULL;
}

//The adapter was unplugged.
static void Detach(void *pContext)
{
	(void)pContext;
	gLink = false;
	Network::RemoveAdapter(gNetwork); //After this, nobody calls Send() or Receive().
	End();
}

//Shares the memory out, and forgets everything about an adapter that was there before.
static void PrepareBuffers(void)
{
	memset(gRx, 0, sizeof(gRx));
	memset(gTx, 0, sizeof(gTx));
	for(uint uBuffer = 0; uBuffer < RX_BUFFERS; uBuffer++)
	{
		gRx[uBuffer].pData = gMemory + uBuffer * RX_BUFFER_BYTES;
	}
	for(uint uBuffer = 0; uBuffer < TX_BUFFERS; uBuffer++)
	{
		gTx[uBuffer].pData = gMemory + RX_BUFFERS * RX_BUFFER_BYTES + uBuffer * TX_BUFFER_BYTES;
	}
	gRxMoving = gRxReading = gRxWords = gRxFrames = 0;
	gTxFree = gTxMoving = 0;
	gInFailed = gOutFailed = gLink = false;
	gSpeed = gRepairs = 0;
	gLinkTime = GetTickCount();

	memset(&gIn, 0, sizeof(gIn));
	gIn.pPipe = &gInPipe;
	gIn.uBytes = (gUsb->pHost->uMaxBytes < RX_BUFFER_BYTES) ? gUsb->pHost->uMaxBytes : RX_BUFFER_BYTES;
	gIn.pDone = InDone;
	memset(&gOut, 0, sizeof(gOut));
	gOut.pPipe = &gOutPipe;
	gOut.pDone = OutDone;
}

bool StartDriver(DRIVERSTART *pStart)
{
	const USBINTERFACE *pInterface = pStart->pUsbInterface;
	if(gUsb || !pInterface->BulkIn.uMaxPacket || !pInterface->BulkOut[0].uMaxPacket)
	{
		return false; //There is only room for one adapter.
	}
	gUsb = pStart->pUsb;
	gNetwork = pStart->pNetwork;
	gMemory = UsbPages(BUFFER_PAGES);
	if(!gMemory || !UsbOpen(&gInPipe, gUsb, &pInterface->BulkIn) || !UsbOpen(&gOutPipe, gUsb, &pInterface->BulkOut[0]))
	{
		End();
		return false;
	}
	PrepareBuffers();
	if(!StartChip(gNetwork->uMac) || !StartPhy())
	{
		Serial->Log("Network: the USB adapter does not answer as it should.");
		End();
		return false;
	}
	gNetwork->sName = (gUsb->uProduct == 0x178A) ? "ASIX AX88178A (USB)" : "ASIX AX88179 (USB)";
	gNetwork->uIrq = NO_IRQ;
	gNetwork->bOwnInterrupts = true;
	gNetwork->bParallel = true;
	gNetwork->bNoLink = true; //Until CheckLink() finds one.
	gNetwork->Send = AX88179Send;
	gNetwork->Receive = AX88179Receive;
	if(!UsbAddFunction(gUsb, Detach, NULL, Work, WORK_TIME))
	{
		End();
		return false;
	}
	const uint uFlags = KLock_Acquire(&gUsb->pHost->Lock);
	StartIn();
	KLock_Release(&gUsb->pHost->Lock, uFlags);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
