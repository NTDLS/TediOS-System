////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _AR9485_CPP_
#define _AR9485_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wi-Fi cards for PCI Express with the chip Atheros AR9485: 2.4 GHz, one antenna. They are inside of many laptops. See Chip.h for the chip.

    This file moves the frames between the card and Wifi.cpp, whose thread calls everything here but the interrupt. The card reads and writes the memory itself:
        - Received: it takes the addresses of free buffers, up to 128 at once, and fills one after the other. In front of each frame it writes words about it, the last
            one of them when all is there. There are two such queues. Urgent frames for a station that sleeps come in the second, so it hardly has any.
        - Sent: each frame has a descriptor, which says how and how often to send it. They are chained, and the card takes the address of the first of each chain,
            up to 8 of them. When a frame is done, it writes that into a ring.
    The interrupt only wakes the thread. If the PC does not deliver them, the thread looks by itself.

    Used are the speeds of 802.11b and 802.11g, up to 54 MBit/s. The chip can do more: 802.11n needs groups of frames, which WifiStation can not take apart.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"
#include "../../Kernel/Source/Core/Random.h"
#include "Chip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Atheros AR9485, Wi-Fi", DRIVERKIND_WIFI, {
	{ DRIVERBUS_PCI, { 0x168C, 0x0032 } }
}};

static const byte gChannels[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 };

#define ATHEROS				0x168C		//In the words that the card writes.
#define FRAME_CHECKSUM		4
#define ALIGN				128

#define RX_BUFFERS			72
#define RX_URGENT			8			//How many of them are for the second queue.
#define RX_BUFFER_BYTES		4096		//802.11n can put frames together in one of 3839 bytes.
#define TX_BUFFERS			64
#define TX_KEEP				8			//Only for the frames that keep the connection.
#define TX_BUFFER_BYTES		2304		//With the descriptor.
#define TX_CHAINS			8
#define STATUS_COUNT		256
#define MEMORY_BYTES		(RX_BUFFERS * RX_BUFFER_BYTES + TX_BUFFERS * TX_BUFFER_BYTES + STATUS_COUNT * sizeof(TXSTATUS) + 2 * ALIGN)

#define WORK_TIME			100			//Milliseconds.
#define POLL_TIME			5			//Without interrupts.
#define STUCK_TIME			2000		//A frame that was not sent by then never will be.
#define SILENT_TIME			5000		//The access point sends 10 beacons in a second, so the card does not hear anymore.
#define DRAIN_TIME			30
#define REPORT_TIME			10000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the card writes in front of a received frame.
typedef struct _tag_Rx_Status {
	uint uInfo;
	uint uRate;							//And the signal of each antenna.
	uint uLength;
	uint uTime;
	uint uMore;
	uint uSignal;
	uint uErrors[5];
	uint uDone;
} RXSTATUS;

#define RX_LENGTH			0x0FFF		//Of uLength.
#define RX_MORE				0x1000		//The frame goes on in the next buffer.
#define RX_DONE				0x0001		//Of uDone.
#define RX_BAD_CHECKSUM		0x0004
#define RX_BAD_SIGNAL		0x0010
#define RX_MORE_GROUPED		0x00010000	//Also of uDone: more frames of the same group follow. Only the last one says how strong it was.
#define RX_GROUPED			0x00020000
#define RX_NO_SIGNAL		0x80		//The highest byte of uSignal, if it is not known.

//How a frame is sent. The numbers of the words are those of FreeBSD.
typedef struct _tag_Tx_Descriptor {
	uint uInfo;
	volatile uint uNext;				//The address of the next one, or 0.
	struct {
		uint uAddress;
		uint uLength;
	} Parts[4];
	volatile uint uCheck;				//Number and checksum of what is before.
	uint uControl[13];					//11 to 23.
	uint uFill[8];
} TXDESCRIPTOR;

#define TX_INFO				((ATHEROS << 16) | 0xC000 | 0x17)	//A descriptor for sending with 23 words, for the first queue.
#define TX_CONTROL(uWord)	uControl[(uWord) - 11]
#define TX_POWER			(63u << 16)	//11: as much as the rate can have, see Chip::SetPower().
#define TX_UNBLOCK			0x01000000	//Also if a frame before did not arrive.
#define TX_INTERRUPT		0x20000000
#define TX_CTS				0x80000000	//First a frame that every old device understands.
#define TX_NO_ANSWER		0x01000000	//12.
#define TX_NOT_SOUNDING		0x20000000	//19.
#define TX_SHORT_GI			0x02		//18, for each of the 4 rates, 5 bits apart.

//What the card writes when it is done with one.
typedef struct _tag_Tx_Status {
	uint uInfo;
	uint uNumber;						//In the upper half.
	uint uSignal;
	uint uErrors;
	uint uWords[4];
	uint uDone;
} TXSTATUS;

#define TX_FAILED			0x0E		//Of uErrors: nobody confirmed it, or it came too late from the memory.
#define TX_DONE				0x01

typedef struct _tag_Tx_Buffer {
	TXDESCRIPTOR *pDescriptor;
	byte *pFrame;
	bool bLast;							//Of its chain.
	uint uStarted;
} TXBUFFER;

typedef struct _tag_Rx_Queue {
	byte *pBuffers;
	uint uCount;
	uint uNext;							//The one that the card fills next.
	bool bSkip;							//The next one is the rest of a frame that is too long.
} RXQUEUE;

static Chip gChip;
static NETDEVICE *gNetwork;				//NULL until the driver has started.
static byte *gMemory;
static TXSTATUS *gStatus;
static RXQUEUE gRx[2];
static TXBUFFER gTx[TX_BUFFERS];

static uint gVector;					//0 without interrupts.
static volatile bool gListening;		//The interrupt may use the card.
static volatile bool gFailed;
static volatile uint gInterrupts;

//Only for the thread. The buffers for sending are used in a ring.
static uint gTxFirst;					//The oldest that the card has.
static uint gTxGiven;					//How many it has, from there on.
static uint gTxWaiting;					//How many come after them.
static uint gTxChains;
static uint gStatusNext;
static uint gChannel;
static WIFILINK gLink;
static uint gStarted;
static uint gLastFrame;
static bool gReported;
static uint gFramesIn;
static uint gFramesDamaged;
static uint gFramesOut;
static uint gFramesLost;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Rate {
	byte uRate;							//In 500 kBit/s.
	byte uCode;							//How the chip names it.
	byte uAnswer;						//The rate of the confirmation, a rate that everybody has.
} RATE;

static const RATE gRates[] = {
	{ 2, 0x1B, 2 }, { 4, 0x1A, 4 }, { 11, 0x19, 4 }, { 22, 0x18, 4 },
	{ 12, 0x0B, 12 }, { 18, 0x0F, 12 }, { 24, 0x0A, 24 }, { 36, 0x0E, 24 }, { 48, 0x09, 48 }, { 72, 0x0D, 48 }, { 96, 0x08, 48 }, { 108, 0x0C, 48 }
};
#define FIRST_OFDM			4
#define RATE_CTS			1
#define RATE_MCS_CODE		0x80		//How the chip names those of 802.11n: with their number.

static uint FindRate(uint uRate)
{
	for(uint uIndex = 0; uIndex < sizeof(gRates) / sizeof(gRates[0]); uIndex++)
	{
		if(gRates[uIndex].uRate == uRate)
		{
			return uIndex;
		}
	}
	return 0;
}

//The rate of the confirmation of a frame.
static uint AnswerRate(uint uRate)
{
	if(uRate & WIFI_RATE_MCS)
	{
		const uint uNumber = uRate & 7;
		return (uNumber >= 3) ? 48 : uNumber ? 24 : 12;
	}
	return gRates[FindRate(uRate)].uAnswer;
}

//How long a frame is on the air, in microseconds.
static uint AirTime(uint uRate, uint uBytes, bool bShort)
{
	if(uRate & WIFI_RATE_MCS)
	{
		static const ushort uBits[8] = { 26, 52, 78, 104, 156, 208, 234, 260 };	//In each symbol.
		const uint uPerSymbol = uBits[uRate & 7];
		const uint uSymbols = (22 + uBytes * 8 + uPerSymbol - 1) / uPerSymbol;
		return 42 + (gLink.bShortGi ? (uSymbols * 36 + 9) / 10 : uSymbols * 4);
	}
	if(uRate == 2 || uRate == 4 || uRate == 11 || uRate == 22)
	{
		return ((bShort && uRate != 2) ? 96 : 192) + (uBytes * 16 + uRate - 1) / uRate;
	}
	const uint uBitsPerSymbol = uRate * 2;
	return 26 + 4 * ((22 + uBytes * 8 + uBitsPerSymbol - 1) / uBitsPerSymbol);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Checksum(const TXDESCRIPTOR *pDescriptor)
{
	uint uSum = pDescriptor->uInfo + pDescriptor->uNext;
	for(uint uPart = 0; uPart < 4; uPart++)
	{
		uSum += pDescriptor->Parts[uPart].uAddress + pDescriptor->Parts[uPart].uLength;
	}
	return ((uSum & 0xFFFF) + (uSum >> 16)) & 0xFFFF;
}

static void SetNext(uint uBuffer, uint uNext)
{
	TXDESCRIPTOR *pDescriptor = gTx[uBuffer].pDescriptor;
	pDescriptor->uNext = uNext;
	pDescriptor->uCheck = (uBuffer << 16) | Checksum(pDescriptor);
}

//Gives the card all frames that wait, as one chain. If it has enough of them, they wait until it is done with one.
static void GiveFrames(void)
{
	if(!gTxWaiting || gTxChains == TX_CHAINS)
	{
		return;
	}
	const uint uFirst = (gTxFirst + gTxGiven) % TX_BUFFERS;
	for(uint uIndex = 0; uIndex < gTxWaiting; uIndex++)
	{
		const uint uBuffer = (uFirst + uIndex) % TX_BUFFERS;
		const bool bLast = (uIndex + 1 == gTxWaiting);
		SetNext(uBuffer, bLast ? 0 : DeviceAddress(gTx[(uBuffer + 1) % TX_BUFFERS].pDescriptor));
		gTx[uBuffer].bLast = bLast;
		gTx[uBuffer].uStarted = GetTickCount();
	}
	gTxGiven += gTxWaiting;
	gTxWaiting = 0;
	gTxChains++;
	gChip.StartSending(DeviceAddress(gTx[uFirst].pDescriptor));
}

//Takes back what the card has sent.
static void FinishFrames(void)
{
	for(uint uCount = 0; uCount < STATUS_COUNT; uCount++)
	{
		TXSTATUS *pStatus = &gStatus[gStatusNext];
		if(!(*(volatile uint *)&pStatus->uDone & TX_DONE))
		{
			break;
		}
		KeepOrder();
		const uint uBuffer = pStatus->uNumber >> 16;
		const bool bGood = (pStatus->uInfo >> 16) == ATHEROS;
		const bool bLost = (pStatus->uErrors & TX_FAILED) != 0;
		memset(pStatus, 0, sizeof(TXSTATUS));
		gStatusNext = (gStatusNext + 1) % STATUS_COUNT;
		//What the card says is not trusted. It does the frames in their order, so those before are done too.
		const uint uDone = (uBuffer + TX_BUFFERS - gTxFirst) % TX_BUFFERS;
		if(!bGood || uBuffer >= TX_BUFFERS || uDone >= gTxGiven)
		{
			continue;
		}
		gFramesLost += bLost ? 1 : 0;
		for(uint uIndex = 0; uIndex <= uDone; uIndex++)
		{
			gTxChains -= gTx[gTxFirst].bLast ? 1 : 0;
			gTxFirst = (gTxFirst + 1) % TX_BUFFERS;
			gTxGiven--;
		}
	}
	GiveFrames();
}

static uint FreeBuffers(void)
{
	return TX_BUFFERS - gTxGiven - gTxWaiting;
}

static bool HasRoom(void *pContext)
{
	(void)pContext;
	if(FreeBuffers() <= TX_KEEP)
	{
		FinishFrames();
	}
	return FreeBuffers() > TX_KEEP;
}

//The length of the header of a frame. The chip wants the data after it at a multiple of 4 bytes.
static uint HeaderBytes(const byte *pFrame, uint uBytes)
{
	const uint uKind = (pFrame[0] >> 2) & 3;
	uint uHeader = 24;
	if(uKind == 2)
	{
		uHeader += ((pFrame[1] & 3) == 3) ? 6 : 0;
		uHeader += (pFrame[0] & 0x80) ? 2 : 0;
		uHeader += ((pFrame[0] & 0x80) && (pFrame[1] & 0x80)) ? 4 : 0;	//What 802.11n can add.
	}
	return (uKind == 1 || uHeader > uBytes) ? uBytes : uHeader;
}

//The same for a rate of 802.11n: it, then slower ones of those, and at last one that every station knows.
static void SetFastRates(TXDESCRIPTOR *pDescriptor, uint uRate, uint uBytes, bool bAnswer)
{
	const uint uNumber = uRate & 7;
	const uint uNumbers[3] = { uNumber, uNumber ? uNumber - 1 : 0, (uNumber > 3) ? uNumber - 3 : 0 };
	uint uTries = 0;
	uint uCodes = 0;
	uint uTimes[4] = { 0, 0, 0, 0 };
	for(uint uStep = 0; uStep < (bAnswer ? 4u : 1u); uStep++)
	{
		const uint uThis = (uStep < 3) ? (WIFI_RATE_MCS | uNumbers[uStep]) : gRates[FIRST_OFDM].uRate;
		const uint uCode = (uStep < 3) ? (RATE_MCS_CODE | uNumbers[uStep]) : gRates[FIRST_OFDM].uCode;
		uTries |= (bAnswer ? 4u : 1u) << (16 + 4 * uStep);
		uCodes |= uCode << (8 * uStep);
		uTimes[uStep] = AirTime(uThis, uBytes, false) + (bAnswer ? 10 + AirTime(AnswerRate(uThis), 14, false) : 0);
		if(gLink.bShortGi && uStep < 3)
		{
			pDescriptor->TX_CONTROL(18) |= TX_SHORT_GI << (5 * uStep);
		}
		if(gLink.bProtect)
		{
			uTimes[uStep] |= 0x8000;
			pDescriptor->TX_CONTROL(11) |= TX_CTS;
		}
	}
	pDescriptor->TX_CONTROL(13) = uTries;
	pDescriptor->TX_CONTROL(14) = uCodes;
	pDescriptor->TX_CONTROL(15) = uTimes[0] | (uTimes[1] << 16);
	pDescriptor->TX_CONTROL(16) = uTimes[2] | (uTimes[3] << 16);
}

//Up to 4 rates for a frame, one after the other until somebody confirms it: how the chip names them, and how often it tries each.
static void SetRates(TXDESCRIPTOR *pDescriptor, uint uRate, uint uBytes, bool bAnswer)
{
	//The antenna, for each.
	pDescriptor->TX_CONTROL(18) = (1 << 2) | (1 << 7) | (1 << 12) | (1 << 17) | ((uint)gRates[RATE_CTS].uCode << 20);
	if(uRate & WIFI_RATE_MCS)
	{
		SetFastRates(pDescriptor, uRate, uBytes, bAnswer);
		return;
	}
	static const byte Steps[4] = { 0, 1, 3, 11 };
	const uint uFirst = FindRate(uRate);
	const uint uLowest = (uFirst >= FIRST_OFDM && !(gLink.uBasicRates & 1)) ? FIRST_OFDM : 0;	//An access point without the old rates.
	uint uTries = 0;
	uint uCodes = 0;
	uint uTimes[4] = { 0, 0, 0, 0 };
	for(uint uStep = 0; uStep < (bAnswer ? 4u : 1u); uStep++)
	{
		uint uIndex = (uFirst >= Steps[uStep]) ? uFirst - Steps[uStep] : 0;
		if(uIndex < uLowest || uStep == 3)
		{
			uIndex = uLowest;
		}
		else if(uFirst >= FIRST_OFDM && uIndex < FIRST_OFDM)
		{
			uIndex = FIRST_OFDM;
		}
		const RATE *pRate = &gRates[uIndex];
		const bool bShort = gLink.bShortPreamble && uIndex > 0 && uIndex < FIRST_OFDM;
		uTries |= (bAnswer ? 4u : 1u) << (16 + 4 * uStep);
		uCodes |= (uint)(pRate->uCode | (bShort ? 4 : 0)) << (8 * uStep);
		uTimes[uStep] = AirTime(pRate->uRate, uBytes, bShort) + (bAnswer ? 10 + AirTime(pRate->uAnswer, 14, bShort) : 0);
		if(gLink.bProtect && uIndex >= FIRST_OFDM)
		{
			uTimes[uStep] |= 0x8000;
			pDescriptor->TX_CONTROL(11) |= TX_CTS;
		}
	}
	pDescriptor->TX_CONTROL(13) = uTries;
	pDescriptor->TX_CONTROL(14) = uCodes;
	pDescriptor->TX_CONTROL(15) = uTimes[0] | (uTimes[1] << 16);
	pDescriptor->TX_CONTROL(16) = uTimes[2] | (uTimes[3] << 16);
}

static bool Send(void *pContext, const byte *pFrame, uint uBytes, uint uRate)
{
	(void)pContext;
	const bool bData = (pFrame[0] & 0x0C) == 0x08;
	const uint uHeader = HeaderBytes(pFrame, uBytes);
	const uint uFill = (4 - uHeader % 4) % 4;
	if(uBytes + uFill > TX_BUFFER_BYTES - sizeof(TXDESCRIPTOR) || FreeBuffers() <= (bData ? TX_KEEP / 2 : 0))
	{
		return false;
	}
	const uint uBuffer = (gTxFirst + gTxGiven + gTxWaiting) % TX_BUFFERS;
	TXDESCRIPTOR *pDescriptor = gTx[uBuffer].pDescriptor;
	byte *pOut = gTx[uBuffer].pFrame;
	memcpy(pOut, pFrame, uHeader);
	memset(pOut + uHeader, 0, uFill);
	memcpy(pOut + uHeader + uFill, pFrame + uHeader, uBytes - uHeader);

	const bool bAnswer = !(pFrame[4] & 1);
	memset(pDescriptor, 0, sizeof(TXDESCRIPTOR));
	pDescriptor->uInfo = TX_INFO;
	pDescriptor->Parts[0].uAddress = DeviceAddress(pOut);
	pDescriptor->Parts[0].uLength = (uBytes + uFill) << 16;
	pDescriptor->TX_CONTROL(11) = (uBytes + FRAME_CHECKSUM) | TX_POWER | TX_UNBLOCK | TX_INTERRUPT;
	pDescriptor->TX_CONTROL(12) = bAnswer ? 0 : TX_NO_ANSWER;
	pDescriptor->TX_CONTROL(19) = TX_NOT_SOUNDING;
	SetRates(pDescriptor, uRate, uBytes + FRAME_CHECKSUM, bAnswer);
	if(uHeader >= 24)
	{
		//How long the others have to be silent after it, for the confirmation.
		const uint uAnswer = bAnswer ? 10 + AirTime(AnswerRate(uRate), 14, false) : 0;
		pOut[2] = (byte)uAnswer;
		pOut[3] = (byte)(uAnswer >> 8);
	}
	gTxWaiting++;
	gFramesOut++;
	GiveFrames();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte *RxBuffer(const RXQUEUE *pQueue, uint uBuffer)
{
	return pQueue->pBuffers + uBuffer * RX_BUFFER_BYTES;
}

static void GiveBuffer(const RXQUEUE *pQueue, uint uBuffer)
{
	byte *pBuffer = RxBuffer(pQueue, uBuffer);
	memset(pBuffer, 0, sizeof(RXSTATUS));
	gChip.AddReceiveBuffer(DeviceAddress(pBuffer), pQueue == &gRx[1]);
}

//One buffer that the card has filled.
static void ReadFrame(RXQUEUE *pQueue, byte *pBuffer)
{
	const RXSTATUS *pStatus = (const RXSTATUS *)pBuffer;
	byte *pFrame = pBuffer + sizeof(RXSTATUS);
	uint uBytes = pStatus->uLength & RX_LENGTH;
	const bool bPart = pQueue->bSkip || (pStatus->uLength & RX_MORE);
	pQueue->bSkip = (pStatus->uLength & RX_MORE) != 0;
	if(bPart || (pStatus->uInfo >> 16) != ATHEROS || (pStatus->uDone & (RX_BAD_CHECKSUM | RX_BAD_SIGNAL)) || uBytes < 10 + FRAME_CHECKSUM
		|| uBytes > RX_BUFFER_BYTES - sizeof(RXSTATUS))
	{
		gFramesDamaged++;
		return;
	}
	uBytes -= FRAME_CHECKSUM;
	const uint uHeader = HeaderBytes(pFrame, uBytes);
	const uint uFill = (4 - uHeader % 4) % 4;
	if(uFill && uHeader + uFill <= uBytes)
	{
		memmove(pFrame + uFill, pFrame, uHeader);
		pFrame += uFill;
		uBytes -= uFill;
	}
	if(uBytes > WIFI_MAX_FRAME)
	{
		gFramesDamaged++;
		return;
	}
	gFramesIn++;
	gLastFrame = GetTickCount();
	const uint uSignal = pStatus->uSignal >> 24;
	const bool bUnknown = uSignal == RX_NO_SIGNAL || ((pStatus->uDone & RX_GROUPED) && (pStatus->uDone & RX_MORE_GROUPED));
	const WIFIRECEIVED Info = { bUnknown ? 0 : gChip.NoiseFloor() + (int)(signed char)uSignal, gChannel };
	Wifi::Input(pFrame, uBytes, &Info);
}

//Everything that has arrived. The buffers go back at once.
static void ReadFrames(RXQUEUE *pQueue)
{
	const uint uChannel = gChannel;
	for(uint uCount = 0; uCount < pQueue->uCount; uCount++)
	{
		const uint uBuffer = pQueue->uNext;
		byte *pBuffer = RxBuffer(pQueue, uBuffer);
		if(!(*(volatile uint *)&((RXSTATUS *)pBuffer)->uDone & RX_DONE))
		{
			return;
		}
		KeepOrder();
		pQueue->uNext = (uBuffer + 1) % pQueue->uCount;
		ReadFrame(pQueue, pBuffer);
		if(gChannel != uChannel)
		{
			return; //WifiStation has changed it because of the frame: all buffers were given again.
		}
		GiveBuffer(pQueue, uBuffer);
	}
	Wifi::Wake(); //There can be more.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Interrupt(struct regs *r)
{
	(void)r;
	if(!gListening)
	{
		return;
	}
	gInterrupts++;
	const uint uReasons = gChip.TakeInterrupt();
	if(uReasons & CHIP_FAILED)
	{
		gFailed = true;
	}
	if(uReasons)
	{
		Wifi::Wake();
	}
}

//After this, the interrupt does not use the card.
static void StopListening(void)
{
	if(!gListening)
	{
		return; //The chip sleeps.
	}
	gListening = false;
	gChip.ForbidInterrupts();
	gChip.StopTransfers();
}

//Starts the radio on a channel, with empty queues.
static bool StartChannel(uint uChannel)
{
	StopListening();
	gTxFirst = gTxGiven = gTxWaiting = gTxChains = gStatusNext = 0;
	memset(gStatus, 0, STATUS_COUNT * sizeof(TXSTATUS));
	gChannel = 0;
	if(!gChip.Reset(uChannel, gNetwork->uMac, DeviceAddress(gStatus), STATUS_COUNT * sizeof(TXSTATUS), RX_BUFFER_BYTES - sizeof(RXSTATUS)))
	{
		return false;
	}
	gChannel = uChannel;
	gChip.SetLink(&gLink);
	for(uint uQueue = 0; uQueue < 2; uQueue++)
	{
		gRx[uQueue].uNext = 0;
		gRx[uQueue].bSkip = false;
		for(uint uBuffer = 0; uBuffer < gRx[uQueue].uCount; uBuffer++)
		{
			GiveBuffer(&gRx[uQueue], uBuffer);
		}
	}
	gLastFrame = GetTickCount();
	gChip.AllowInterrupts(gVector != 0);
	gListening = true;
	gChip.StartReceiving();
	return true;
}

static bool SetChannel(void *pContext, uint uChannel)
{
	(void)pContext;
	if(uChannel == gChannel)
	{
		return true;
	}
	//What WifiStation has sent on this channel must go out before. Like that it is away for a moment.
	const uint uStart = GetTickCount();
	while((gTxGiven || gTxWaiting) && GetTickCount() - uStart < DRAIN_TIME)
	{
		FinishFrames();
		Sleep(1);
	}
	return StartChannel(uChannel);
}

static bool SetLink(void *pContext, const WIFILINK *pLink)
{
	(void)pContext;
	gLink = *pLink;
	gChip.SetLink(pLink);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Work(void *pContext, uint uNow)
{
	(void)pContext;
	if(!gVector && gListening && (gChip.TakeInterrupt() & CHIP_FAILED))
	{
		gFailed = true;
	}
	ReadFrames(&gRx[1]);
	ReadFrames(&gRx[0]);
	FinishFrames();
	gChip.Calibrate(uNow);
	if(!gReported && uNow - gStarted >= REPORT_TIME)
	{
		gReported = true; //For someone who has to find out why there is no connection.
		Serial->Log("Wi-Fi: in the first %u seconds, %u frames were received, %u damaged ones, and %u were sent, %u of them without an answer. %u interrupts, noise %d dBm.",
			REPORT_TIME / 1000, gFramesIn, gFramesDamaged, gFramesOut, gFramesLost, gInterrupts, gChip.NoiseFloor());
	}
	if(gFailed)
	{
		Serial->Log("Wi-Fi: the card has lost its connection to the memory.");
		return WIFI_ADAPTER_BROKEN;
	}
	if(gTxGiven && (int)(uNow - gTx[gTxFirst].uStarted) > STUCK_TIME)
	{
		Serial->Log("Wi-Fi: the card does not send anymore.");
		return WIFI_ADAPTER_BROKEN;
	}
	if(gLink.bJoined && !gLink.bScan && (int)(uNow - gLastFrame) > SILENT_TIME)
	{
		Serial->Log("Wi-Fi: the card does not hear anything, so the radio starts again.");
		if(!StartChannel(gChannel))
		{
			return WIFI_ADAPTER_BROKEN;
		}
	}
	return (gVector && gInterrupts) ? WORK_TIME : POLL_TIME;
}

static bool Start(void *pContext)
{
	(void)pContext;
	const uint uStart = GetTickCount();
	StopListening();
	memset(&gLink, 0, sizeof(gLink));
	gLink.bScan = true;
	gFailed = gReported = false;
	gInterrupts = gFramesIn = gFramesDamaged = gFramesOut = gFramesLost = 0;
	if(!gChip.PowerOn() || !StartChannel(gChannels[0]))
	{
		return false;
	}
	gStarted = GetTickCount();
	Serial->Log("Wi-Fi: %s has started, that took %u ms.", gNetwork->sName, gStarted - uStart);
	return true;
}

static void Stop(void *pContext)
{
	(void)pContext;
	StopListening();
	gChip.PowerOff();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Shares the memory out.
static void PrepareBuffers(void)
{
	byte *pAt = (byte *)(((uintptr_t)gMemory + ALIGN - 1) & ~(uintptr_t)(ALIGN - 1));
	gRx[0].pBuffers = pAt;
	gRx[0].uCount = RX_BUFFERS - RX_URGENT;
	gRx[1].pBuffers = pAt + gRx[0].uCount * RX_BUFFER_BYTES;
	gRx[1].uCount = RX_URGENT;
	pAt += RX_BUFFERS * RX_BUFFER_BYTES;
	for(uint uBuffer = 0; uBuffer < TX_BUFFERS; uBuffer++, pAt += TX_BUFFER_BYTES)
	{
		gTx[uBuffer].pDescriptor = (TXDESCRIPTOR *)pAt;
		gTx[uBuffer].pFrame = pAt + sizeof(TXDESCRIPTOR);
	}
	gStatus = (TXSTATUS *)pAt;
}

bool StartDriver(DRIVERSTART *pStart)
{
	if(gNetwork)
	{
		return false; //There is only room for one of these.
	}
	const PCIDEVICE *pPci = pStart->pPci;
	NETDEVICE *pNetwork = pStart->pNetwork;
	PCI::PowerOn(pPci);
	PCI::Enable(pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	if(!gChip.Open(pPci))
	{
		return false;
	}
	gMemory = (byte *)calloc(MEMORY_BYTES, 1);
	if(!gMemory)
	{
		return false;
	}
	PrepareBuffers();

	memcpy(pNetwork->uMac, gChip.Data()->uMac, 6);
	const byte *pMac = pNetwork->uMac;
	if((pMac[0] & 1) || !(pMac[0] | pMac[1] | pMac[2] | pMac[3] | pMac[4] | pMac[5]))
	{
		Serial->Log("Wi-Fi: the card has no address, so it gets another one at each start.");
		Random::Get(pNetwork->uMac, 6);
		pNetwork->uMac[0] = (pNetwork->uMac[0] & 0xFC) | 0x02;
	}
	pNetwork->sName = "Atheros AR9485 (Wi-Fi)";

	gVector = IRQ_AllocateVector("Wi-Fi", Interrupt, false);
	if(gVector && !PCI::EnableMsi(pPci, Scheduler::GetCpu(0)->uApicId, gVector))
	{
		IRQ_FreeVector(gVector);
		gVector = 0;
	}
	gNetwork = pNetwork;

	WIFIDEVICE Device;
	memset(&Device, 0, sizeof(Device));
	Device.pNetwork = pNetwork;
	Device.pContext = pNetwork;
	Device.pChannels = gChannels;
	Device.uChannels = sizeof(gChannels);
	Device.Ht.uStreams = 1;			//It has one antenna.
	Device.Ht.bShortGi = true;
	Device.Ht.uAmpdu = 0x17;		//Groups of up to 64 KB, 4 microseconds between their frames.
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
