////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _MAC_CPP_
#define _MAC_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Mac.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers of the core.
#define MAC_CONTROL				0x0120
#define MAC_IRQ_REASON			0x0128
#define MAC_IRQ_MASK			0x012C
#define TEMPLATE_ADDRESS		0x0130
#define TEMPLATE_DATA			0x0134
#define MAC_HARDWARE			0x015C
#define MAC_FILTER				0x0420
#define MAC_FILTER_DATA			0x0422
#define KEY_ADDRESSES			0x043C
#define BEFORE_TARGET_BEACON	0x0612
#define POWER_UP_DELAY			0x06A8
#define RX_RING					0x0220		//The first of the rings of the card, its half for receiving.

#define TX_RING					0x0240		//The one for ordinary data.
#define SEND_STATUS_0			0x0170
#define SEND_STATUS_1			0x0174

#define TX_FRAMES				64			//Each has two descriptors: one for the words in front, one for the frame.
#define TX_BUFFER_BYTES			2560
#define TX_FRAME_AT				128			//Where the frame is in its buffer.
#define TX_MAX_BYTES			(TX_BUFFER_BYTES - TX_FRAME_AT)

#define SEND_ACK				0x00000001
#define SEND_LONG				0x00000002
#define SEND_NUMBER				0x00000010	//The chip numbers the frame.
#define SEND_START				0x00000008
#define SEND_PHY_OFDM			0x0001
#define SEND_PHY_EITHER_ANTENNA	0x00C0
#define SEND_PHY_20MHZ			0x0002
#define SEND_FALLBACK_OFDM		0x01
#define SEND_FASTEST			72			//36 MBit/s: frames at 48 and 54 do not get through, as their signal is not clean enough.

#define RING_CONTROL			(RX_RING + 0x00)
#define RING_INDEX				(RX_RING + 0x04)
#define RING_LOW				(RX_RING + 0x08)
#define RING_HIGH				(RX_RING + 0x0C)
#define RING_STATUS				(RX_RING + 0x10)
#define RING_ON					0x00000001
#define RING_NO_PARITY			0x00000800
#define RING_OFFSET_SHIFT		1
#define RING_POSITION			0x00001FFF
#define RING_LAST				0x10000000	//In the first word of the last descriptor.
#define RING_STARTS				0x80000000u
#define RING_ENDS				0x40000000
#define PCIE_ADDRESS			0x80000000u	//The upper half of an address of the PC, for the card.

#define MAC_ENABLED				0x00000001
#define MAC_KEEP_BAD_PLCP		0x00200000
#define MAC_OTHER_BEACONS		0x00100000
#define MAC_ACCESS_POINT		0x00040000
#define MAC_INFRASTRUCTURE		0x00020000
#define MAC_KEEP_CONTROL		0x00400000
#define MAC_KEEP_BAD			0x00800000
#define MAC_EVERYTHING			0x01000000
#define MAC_SAVE_POWER			0x02000000
#define MAC_AWAKE				0x04000000
#define MAC_NO_POWER_QUEUE		0x40000000
#define IRQ_SUSPENDED			0x00000001
#define IRQ_RINGS				0x00008000
#define IRQ_SENT				0x20000000	//The firmware has something to say about a sent frame.
#define RING_REASONS			0x0020		//Of the first pair of rings.
#define RING_REASON_MASK		0x0024
#define RING_RECEIVED			0x00010000

//Offsets in the shared memory.
#define SHARED_CORE_REVISION	0x0016
#define SHARED_ACK_PHY			0x0022
#define SHARED_SHORT_LIMIT		0x0044
#define SHARED_LONG_LIMIT		0x0046
#define SHARED_PHY_VERSION		0x0050
#define SHARED_PHY_TYPE			0x0052
#define SHARED_BEACON_PHY		0x0054
#define SHARED_PROBE_TIME		0x0074
#define SHARED_HARDWARE_LOW		0x00C0
#define SHARED_HARDWARE_HIGH	0x00C2
#define SHARED_PROBE_PHY		0x0188
#define SCRATCH_MIN_WINDOW		3
#define SCRATCH_MAX_WINDOW		4
#define SCRATCH_SHORT_LIMIT		6
#define SCRATCH_LONG_LIMIT		7

#define PHY_CONTROL_DEFAULT		0xFCC0		//CCK, strongest, either antenna.

#define RX_BUFFERS				128
#define RX_BUFFER_BYTES			4096
#define RING_BYTES				8192		//The ring has to start at a multiple of this.
#define RX_HEADER				38
#define PLCP_BYTES				6
#define CHECKSUM_BYTES			4

#define RX_WRONG_CHECKSUM		0x00000001
#define RX_PADDED				0x00000004

typedef struct _tag_Descriptor {
	uint uControl;
	uint uBytes;
	uint uLow;
	uint uHigh;
} DESCRIPTOR;

//What the firmware writes in front of a frame, from version 598 on.
typedef struct _tag_Rx_Header {
	ushort uLength;
	ushort uPad;
	ushort uPhy0;
	ushort uPhy1;
	byte uPad2;
	signed char cPower0;
	signed char cPower1;
	signed char cPower2;
	ushort uPhy4;
	ushort uPhy5;
	uint uStatus;
	ushort uTime;
	ushort uChannel;
} RXHEADER;

//The words in front of a frame, from version 598 of the firmware on.
typedef struct __attribute__((packed)) _tag_Tx_Header {
	uint uControl;
	ushort uFrameControl;
	ushort uTime;
	ushort uPhy;
	ushort uPhy1;				//Bandwidth and modulation.
	ushort uPhy1Fallback;
	ushort uPhy1Request;
	ushort uPhy1RequestFallback;
	byte uRate;
	byte uRequestRate;
	byte uExtraTypes;
	byte uChannel;
	byte uVector[16];
	byte uReceiver[6];
	ushort uTimeFallback;
	byte uRequestPlcpFallback[6];
	ushort uRequestDurationFallback;
	byte uPlcpFallback[6];
	ushort uDurationFallback;
	ushort uMimoLength;
	ushort uMimoFallback;
	uint uTimeout;
	ushort uAntenna;
	ushort uPreload;
	ushort uPad;
	ushort uCookie;				//Comes back with what the firmware says about the frame.
	ushort uState;
	ushort uMaxFrames;
	ushort uMaxBytes;
	ushort uMaxBytesFallback;
	ushort uMinBytes;
	byte uRequestPlcp[6];
	byte uRequestFrame[16];
	ushort uPad2;
	byte uPlcp[6];
} TXHEADER;

typedef char TXHEADERSIZE[(sizeof(TXHEADER) == 118 && sizeof(TXHEADER) <= TX_FRAME_AT) ? 1 : -1];	//The firmware expects 118 bytes.

static DESCRIPTOR *gTxRing;
static byte *gTxBuffers;
static uint gTxFirst, gTxNext;		//Frames, not descriptors.
static Chip *gChip;
static DESCRIPTOR *gRing;
static byte *gBuffers;
static uint gNext;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Filter(uint uWhich, const byte *pAddress)
{
	gChip->Write16(MAC_FILTER, (ushort)(uWhich | 0x20));
	for(uint uPart = 0; uPart < 3; uPart++)
	{
		gChip->Write16(MAC_FILTER_DATA, pAddress ? (ushort)(pAddress[uPart * 2] | (pAddress[uPart * 2 + 1] << 8)) : 0);
	}
}

static void FillDescriptor(uint uBuffer)
{
	byte *pBuffer = gBuffers + uBuffer * RX_BUFFER_BYTES;
	memset(pBuffer, 0, RX_HEADER);
	gRing[uBuffer].uControl = RING_STARTS | RING_ENDS | ((uBuffer == RX_BUFFERS - 1) ? RING_LAST : 0);
	gRing[uBuffer].uBytes = RX_BUFFER_BYTES;
	gRing[uBuffer].uLow = DeviceAddress(pBuffer);
	gRing[uBuffer].uHigh = PCIE_ADDRESS;
}

//What the program of the firmware has to know: retries, contention windows, and the speeds of the answers.
static void SetUpFirmware(const byte *pAddress)
{
	gChip->SetShared(SHARED_CORE_REVISION, (ushort)gChip->CoreRevision());
	const uint uHardware = gChip->Read(MAC_HARDWARE);
	gChip->SetShared(SHARED_HARDWARE_LOW, (ushort)uHardware);
	gChip->SetShared(SHARED_HARDWARE_HIGH, (ushort)(uHardware >> 16));
	gChip->SetScratch(SCRATCH_SHORT_LIMIT, 7);
	gChip->SetScratch(SCRATCH_LONG_LIMIT, 4);
	gChip->SetShared(SHARED_SHORT_LIMIT, 3);
	gChip->SetShared(SHARED_LONG_LIMIT, 2);
	gChip->SetShared(SHARED_PROBE_TIME, 1);		//So the firmware never answers a search.
	gChip->SetScratch(SCRATCH_MIN_WINDOW, 15);
	gChip->SetScratch(SCRATCH_MAX_WINDOW, 1023);
	gChip->SetShared(SHARED_PHY_TYPE, 7);
	gChip->SetShared(SHARED_PHY_VERSION, 1);
	gChip->SetShared(SHARED_BEACON_PHY, PHY_CONTROL_DEFAULT);
	gChip->SetShared(SHARED_ACK_PHY, PHY_CONTROL_DEFAULT);
	gChip->SetShared(SHARED_PROBE_PHY, PHY_CONTROL_DEFAULT);

	//For each speed, where the program finds the one to answer with.
	static const byte uOfdm[] = { 0x0B, 0x0F, 0x0A, 0x0E, 0x09, 0x0D, 0x08, 0x0C };
	static const byte uCck[] = { 0x0A, 0x04, 0x07, 0x0E };
	for(uint uRate = 0; uRate < sizeof(uOfdm); uRate++)
	{
		const uint uAt = 0x480 + uOfdm[uRate] * 2;
		gChip->SetShared(uAt + 0x20, gChip->GetShared(uAt));
	}
	for(uint uRate = 0; uRate < sizeof(uCck); uRate++)
	{
		const uint uAt = 0x4C0 + uCck[uRate] * 2;
		gChip->SetShared(uAt + 0x20, gChip->GetShared(uAt));
	}

	//The address of the card: the program answers frames to it.
	byte uBoth[12] = {};
	memcpy(uBoth, pAddress, 6);
	for(uint uAt = 0; uAt < sizeof(uBoth); uAt += 4)
	{
		gChip->Write(TEMPLATE_ADDRESS, 0x20 + uAt);
		gChip->Write(TEMPLATE_DATA, uBoth[uAt] | (uBoth[uAt + 1] << 8) | (uBoth[uAt + 2] << 16) | ((uint)uBoth[uAt + 3] << 24));
	}
	Filter(3, NULL);
	Filter(0, pAddress);
	gChip->Write16(KEY_ADDRESSES, 50);
}

static bool IsOfdm(uint uRate)
{
	return uRate == 12 || uRate == 18 || uRate >= 24 ? uRate != 22 : false;
}

//The code of a rate, as the chip and the other side know it.
static byte RateCode(uint uRate)
{
	static const struct { byte uRate, uCode; } Codes[] = { { 2, 0x0A }, { 4, 0x14 }, { 11, 0x37 }, { 22, 0x6E }, { 12, 0x0B }, { 18, 0x0F }, { 24, 0x0A },
		{ 36, 0x0E }, { 48, 0x09 }, { 72, 0x0D }, { 96, 0x08 }, { 108, 0x0C } };
	for(uint uAt = 0; uAt < sizeof(Codes) / sizeof(Codes[0]); uAt++)
	{
		if(Codes[uAt].uRate == uRate)
		{
			return Codes[uAt].uCode;
		}
	}
	return 0x0A;
}

//What is sent in front of the frame itself: its rate and length.
static void Plcp(byte *pOut, uint uBytes, uint uRate)
{
	if(IsOfdm(uRate))
	{
		const uint uWord = RateCode(uRate) | (uBytes << 5);
		pOut[0] = (byte)uWord;
		pOut[1] = (byte)(uWord >> 8);
		pOut[2] = (byte)(uWord >> 16);
		pOut[3] = 0;
		return;
	}
	const uint uTime = (uBytes * 16 + uRate - 1) / uRate;		//In microseconds.
	pOut[0] = RateCode(uRate);
	pOut[1] = (uRate == 22 && (uBytes * 16 % uRate) && (uBytes * 8 % 11) < 4) ? 0x84 : 0x04;
	pOut[2] = (byte)uTime;
	pOut[3] = (byte)(uTime >> 8);
}

static ushort ModulationWord(uint uRate)
{
	static const struct { byte uRate; ushort uWord; } Words[] = { { 12, 0x0000 }, { 18, 0x0200 }, { 24, 0x0800 }, { 36, 0x0A00 }, { 48, 0x1000 }, { 72, 0x1200 },
		{ 96, 0x1900 }, { 108, 0x1A00 } };
	for(uint uAt = 0; uAt < sizeof(Words) / sizeof(Words[0]); uAt++)
	{
		if(Words[uAt].uRate == uRate)
		{
			return (ushort)(SEND_PHY_20MHZ | Words[uAt].uWord);
		}
	}
	return SEND_PHY_20MHZ;
}

//The rate to try when the first does not get through.
static uint Slower(uint uRate)
{
	static const byte Rates[] = { 2, 4, 11, 22 };
	static const byte Ofdm[] = { 12, 18, 24, 36, 48, 72, 96, 108 };
	for(uint uAt = 1; uAt < sizeof(Ofdm); uAt++)
	{
		if(Ofdm[uAt] == uRate)
		{
			return Ofdm[uAt - 1];
		}
	}
	for(uint uAt = 1; uAt < sizeof(Rates); uAt++)
	{
		if(Rates[uAt] == uRate)
		{
			return Rates[uAt - 1];
		}
	}
	return (uRate == 12) ? 11 : uRate;
}

//How long the others have to be silent after a frame, for its confirmation.
static uint AnswerTime(uint uRate)
{
	if(IsOfdm(uRate))
	{
		const uint uBits = (uRate >= 48) ? 96 : (uRate >= 24) ? 48 : 24;		//In each symbol.
		return 10 + 20 + 4 * ((16 + 6 + 8 * 14 + uBits - 1) / uBits) + 6;
	}
	return 10 + 192 + 14 * 16 / ((uRate >= 4) ? 4 : 2);
}

static uint CardPosition(void)
{
	return ((gChip->Read(TX_RING + 0x10) & RING_POSITION) / sizeof(DESCRIPTOR)) / 2 % TX_FRAMES;
}

bool Mac::HasRoom(void)
{
	Reap();
	return (gTxNext + 2) % TX_FRAMES != gTxFirst && (gTxNext + 1) % TX_FRAMES != gTxFirst;
}

bool Mac::Send(const byte *pFrame, uint uBytes, uint uRate, uint uChannel)
{
	if(uBytes < 10 || uBytes > TX_MAX_BYTES || !HasRoom())
	{
		return false;
	}
	uRate = (uRate > SEND_FASTEST) ? SEND_FASTEST : uRate;
	byte *pBuffer = gTxBuffers + gTxNext * TX_BUFFER_BYTES;
	TXHEADER *pHeader = (TXHEADER *)pBuffer;
	byte *pOut = pBuffer + TX_FRAME_AT;
	memset(pHeader, 0, sizeof(TXHEADER));
	memcpy(pOut, pFrame, uBytes);

	const bool bConfirm = !(pFrame[4] & 1);
	const uint uFallback = Slower(uRate);
	if(uBytes >= 24)
	{
		const uint uSilent = bConfirm ? AnswerTime(uRate) : 0;
		pOut[2] = (byte)uSilent;
		pOut[3] = (byte)(uSilent >> 8);
	}
	pHeader->uControl = SEND_LONG | SEND_NUMBER | SEND_START | (bConfirm ? SEND_ACK : 0);
	pHeader->uFrameControl = (ushort)(pOut[0] | (pOut[1] << 8));
	pHeader->uPhy = (ushort)(SEND_PHY_EITHER_ANTENNA | (IsOfdm(uRate) ? SEND_PHY_OFDM : 0));
	pHeader->uPhy1 = ModulationWord(uRate);
	pHeader->uPhy1Fallback = ModulationWord(uFallback);
	pHeader->uRate = RateCode(uRate);
	pHeader->uExtraTypes = IsOfdm(uFallback) ? SEND_FALLBACK_OFDM : 0;
	pHeader->uChannel = (byte)uChannel;
	memcpy(pHeader->uReceiver, pOut + 4, 6);
	pHeader->uDurationFallback = (ushort)(bConfirm ? AnswerTime(uFallback) : 0);
	pHeader->uCookie = (ushort)(0x2000 | (gTxNext * 2));
	Plcp(pHeader->uPlcp, uBytes + CHECKSUM_BYTES, uRate);
	Plcp(pHeader->uPlcpFallback, uBytes + CHECKSUM_BYTES, uFallback);

	DESCRIPTOR *pFirst = &gTxRing[gTxNext * 2];
	pFirst[0].uControl = RING_STARTS;
	pFirst[0].uBytes = sizeof(TXHEADER);
	pFirst[0].uLow = DeviceAddress(pHeader);
	pFirst[0].uHigh = PCIE_ADDRESS;
	pFirst[1].uControl = RING_ENDS | 0x20000000 | ((gTxNext == TX_FRAMES - 1) ? RING_LAST : 0);
	pFirst[1].uBytes = uBytes;
	pFirst[1].uLow = DeviceAddress(pOut);
	pFirst[1].uHigh = PCIE_ADDRESS;
	gTxNext = (gTxNext + 1) % TX_FRAMES;
	KeepOrder();
	gChip->Write(TX_RING + 0x04, gTxNext * 2 * sizeof(DESCRIPTOR));
	return true;
}

//What the firmware says about sent frames has to be taken out, or it stops saying it.
void Mac::Reap(void)
{
	gTxFirst = CardPosition();
	for(uint uCount = 0; uCount < TX_FRAMES && (gChip->Read(SEND_STATUS_0) & 1); uCount++)
	{
		(void)gChip->Read(SEND_STATUS_1);
	}
}

void Mac::AllowInterrupts(void)
{
	gChip->Write(RING_REASON_MASK, RING_RECEIVED);
	gChip->Write(MAC_IRQ_MASK, IRQ_RINGS | IRQ_SENT);
}

//Before the frames are read: one that arrives after this interrupts again.
void Mac::TakeInterrupt(void)
{
	const uint uReasons = gChip->Read(MAC_IRQ_REASON) & (IRQ_RINGS | IRQ_SENT);
	if(uReasons)
	{
		gChip->Write(MAC_IRQ_REASON, uReasons);
	}
	const uint uRing = gChip->Read(RING_REASONS);
	if(uRing)
	{
		gChip->Write(RING_REASONS, uRing);
	}
}

void Mac::SetAccessPoint(const byte *pAddress, bool bScan)
{
	Filter(3, pAddress);
	const uint uControl = gChip->Read(MAC_CONTROL);
	gChip->Write(MAC_CONTROL, (bScan || !pAddress) ? (uControl | MAC_OTHER_BEACONS) : (uControl & ~(uint)MAC_OTHER_BEACONS));
}

bool Mac::Start(Chip *pChip, const byte *pAddress)
{
	gChip = pChip;
	if(!gRing)
	{
		byte *pRing = (byte *)calloc(2 * RING_BYTES, 1);
		gBuffers = (byte *)calloc(RX_BUFFERS, RX_BUFFER_BYTES);
		if(!pRing || !gBuffers)
		{
			return false;
		}
		gRing = (DESCRIPTOR *)(((uintptr_t)pRing + RING_BYTES - 1) & ~(uintptr_t)(RING_BYTES - 1));
	}
	SetUpFirmware(pAddress);

	uint uControl = gChip->Read(MAC_CONTROL);
	uControl &= ~(uint)(MAC_ENABLED | MAC_ACCESS_POINT | MAC_KEEP_CONTROL | MAC_KEEP_BAD_PLCP | MAC_KEEP_BAD | MAC_EVERYTHING | MAC_SAVE_POWER);
	uControl |= MAC_INFRASTRUCTURE | MAC_OTHER_BEACONS | MAC_NO_POWER_QUEUE | MAC_AWAKE;
	gChip->Write(MAC_CONTROL, uControl);
	gChip->Write16(BEFORE_TARGET_BEACON, 50);
	gChip->Write(0x0100, 0x01000000);
	gChip->Write(0x0188, 0x80000000);
	gChip->Write(0x018C, 0x02000000);
	gChip->Write(MAC_IRQ_REASON, 0x00004000);
	gChip->Write(MAC_IRQ_MASK, 0);			//Until AllowInterrupts().
	gChip->Write16(POWER_UP_DELAY, 0x0E74);

	for(uint uBuffer = 0; uBuffer < RX_BUFFERS; uBuffer++)
	{
		FillDescriptor(uBuffer);
	}
	if(!gTxRing)
	{
		byte *pRing = (byte *)calloc(2 * RING_BYTES, 1);
		gTxBuffers = (byte *)calloc(TX_FRAMES, TX_BUFFER_BYTES);
		if(!pRing || !gTxBuffers)
		{
			return false;
		}
		gTxRing = (DESCRIPTOR *)(((uintptr_t)pRing + RING_BYTES - 1) & ~(uintptr_t)(RING_BYTES - 1));
	}
	memset(gTxRing, 0, TX_FRAMES * 2 * sizeof(DESCRIPTOR));
	gTxFirst = gTxNext = 0;
	gNext = 0;
	KeepOrder();
	gChip->Write(TX_RING + 0x00, RING_ON | RING_NO_PARITY);
	gChip->Write(TX_RING + 0x08, DeviceAddress(gTxRing));
	gChip->Write(TX_RING + 0x0C, PCIE_ADDRESS);
	gChip->Write(RING_CONTROL, (RX_HEADER << RING_OFFSET_SHIFT) | RING_ON | RING_NO_PARITY);
	gChip->Write(RING_LOW, DeviceAddress(gRing));
	gChip->Write(RING_HIGH, PCIE_ADDRESS);
	gChip->Write(RING_INDEX, RX_BUFFERS * sizeof(DESCRIPTOR));
	return true;
}

//Stopping takes until the frame that is on the way is over.
void Mac::Run(bool bRun)
{
	if(bRun)
	{
		gChip->Write(MAC_CONTROL, gChip->Read(MAC_CONTROL) | MAC_ENABLED);
		gChip->Write(MAC_IRQ_REASON, IRQ_SUSPENDED);
		(void)gChip->Read(MAC_IRQ_REASON);
		return;
	}
	if(!(gChip->Read(MAC_CONTROL) & MAC_ENABLED))
	{
		return;
	}
	gChip->Write(MAC_CONTROL, gChip->Read(MAC_CONTROL) & ~(uint)MAC_ENABLED);
	(void)gChip->Read(MAC_CONTROL);
	const ui64 uStart = GetMicroseconds();
	while(!(gChip->Read(MAC_IRQ_REASON) & IRQ_SUSPENDED))
	{
		if(GetMicroseconds() - uStart > 40000)
		{
			Serial->Log("Wi-Fi: the MAC does not stop.");
			return;
		}
		gChip->Pause(10);
	}
}

bool Mac::Receive(MACFRAME *pOut)
{
	for(;;)
	{
		const uint uCard = ((gChip->Read(RING_STATUS) & RING_POSITION) / sizeof(DESCRIPTOR)) % RX_BUFFERS;
		if(gNext == uCard)
		{
			return false;
		}
		KeepOrder();
		byte *pBuffer = gBuffers + gNext * RX_BUFFER_BYTES;
		const RXHEADER *pHeader = (const RXHEADER *)pBuffer;
		const uint uBytes = pHeader->uLength;
		const uint uSkip = ((pHeader->uStatus & RX_PADDED) ? 2 : 0) + PLCP_BYTES;
		if(!(pHeader->uStatus & RX_WRONG_CHECKSUM) && uBytes >= uSkip + 10 + CHECKSUM_BYTES && uBytes <= RX_BUFFER_BYTES - RX_HEADER)
		{
			pOut->pFrame = pBuffer + RX_HEADER + uSkip;
			pOut->uBytes = uBytes - uSkip - CHECKSUM_BYTES;
			const int iPower = (pHeader->cPower0 > pHeader->cPower1) ? pHeader->cPower0 : pHeader->cPower1;
			pOut->iSignal = (iPower > pHeader->cPower2) ? iPower : pHeader->cPower2;
			return true;
		}
		Release();
	}
}

//Gives the buffer of the last frame back to the card.
void Mac::Release(void)
{
	memset(gBuffers + gNext * RX_BUFFER_BYTES, 0, RX_HEADER);
	KeepOrder();
	gChip->Write(RING_INDEX, gNext * sizeof(DESCRIPTOR));
	gNext = (gNext + 1) % RX_BUFFERS;
}

void Mac::Stop(void)
{
	gChip->Write(MAC_IRQ_MASK, 0);
	Run(false);
	gChip->Write(TX_RING + 0x00, 0);
	gChip->Write(RING_CONTROL, 0);
	const ui64 uStart = GetMicroseconds();
	while((gChip->Read(RING_STATUS) & 0xF0000000u) && GetMicroseconds() - uStart < 10000)
	{
		gChip->Pause(10);
	}
	gChip->Write(RING_LOW, 0);
	gChip->Write(RING_HIGH, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
