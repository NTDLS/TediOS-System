////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BCM57765_CPP_
#define _BCM57765_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Broadcom BCM57765 with 1 Gbit/s, the network card of MacBook Pros of 2011 and 2012. PCI Express.

    What the registers do, and in which order the chip is started, is from the driver "bge" of FreeBSD, see System\Drivers\BCM57765.license.txt.
        There are three rings in memory: of empty buffers for the chip, of the frames that it has put into them, and of frames to send. The chip
        writes how far it is into the status block, and is told how far we are through its "mailboxes".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Broadcom BCM57765", DRIVERKIND_NETWORK, {
	{ DRIVERBUS_PCI, { 0x14E4, 0x16B4 } }
}};

//In the configuration space.
#define PCI_COMMAND_WORD		0x04
#define PCI_CAPABILITIES		0x34
#define PCI_MISC_HOST			0x68
#define PCI_DMA_CONTROL			0x6C
#define PCI_STATE				0x70
#define PCI_WINDOW_ADDRESS		0x7C		//A window into the memory of the chip.
#define PCI_WINDOW_DATA			0x84
#define PCI_REVISION			0xFC		//Of the chip itself.
#define MISC_HOST_CLEAR_INT		0x01
#define MISC_HOST_MASK_INT		0x02
#define MISC_HOST_WORD_SWAP		0x08
#define MISC_HOST_STATE_RW		0x10
#define MISC_HOST_INDIRECT		0x80
#define MISC_HOST_TAGGED		0x200		//The status block has a number, which we give back to be interrupted again.

//Registers.
#define MBX_INTERRUPT			0x0204
#define MBX_RX_PRODUCER			0x026C
#define MBX_JUMBO_PRODUCER		0x0274
#define MBX_RETURN_CONSUMER		0x0284		//4 of them, 8 bytes apart.
#define MBX_TX_PRODUCER			0x0304
#define MAC_MODE				0x0400
#define MAC_STATUS				0x0404
#define MAC_EVENTS				0x0408
#define MAC_ADDRESS				0x0410
#define TX_BACKOFF				0x0438
#define RX_MTU					0x043C
#define MI_COMMAND				0x044C		//Talks to the PHY.
#define MI_STATUS				0x0450
#define MI_MODE					0x0454
#define TX_MODE					0x045C
#define TX_LENGTHS				0x0464
#define RX_MODE					0x0468
#define MULTICAST_FILTER		0x0470
#define RX_RULES				0x0500
#define RX_LOW_FRAMES			0x0504
#define SEND_DATA_MODE			0x0C00
#define SEND_STATS_CONTROL		0x0C08
#define SEND_STATS_MASK			0x0C0C
#define SEND_COMPLETION_MODE	0x1000
#define SEND_SELECTOR_MODE		0x1400
#define SEND_BD_MODE			0x1800
#define SEND_BD_COMPLETION_MODE	0x1C00
#define RX_PLACEMENT_MODE		0x2000
#define RX_PLACEMENT_CONFIG		0x2010
#define RX_PLACEMENT_STATS		0x2014
#define RX_PLACEMENT_STATS_MASK	0x2018
#define RX_DATA_BD_MODE			0x2400
#define JUMBO_RING				0x2440		//A ring control block: address high and low, length and flags, address in the chip.
#define RX_RING					0x2450
#define RX_COMPLETION_MODE		0x2800
#define RX_BD_MODE				0x2C00
#define RX_BD_THRESHOLD			0x2C18
#define JUMBO_BD_THRESHOLD		0x2C1C
#define RX_BD_LOW				0x2D00
#define JUMBO_BD_LOW			0x2D04
#define RX_BD_COMPLETION_MODE	0x3000
#define PAD_RANDOM				0x3668
#define COALESCING_MODE			0x3C00
#define COALESCING_RX_TICKS		0x3C08
#define COALESCING_TX_TICKS		0x3C0C
#define COALESCING_RX_FRAMES	0x3C10
#define COALESCING_TX_FRAMES	0x3C14
#define COALESCING_RX_IN_INT	0x3C20
#define COALESCING_TX_IN_INT	0x3C24
#define STATUS_ADDRESS			0x3C38		//High, then low.
#define MEMORY_ARBITER			0x4000
#define BUFFER_MODE				0x4400
#define BUFFER_READ_LOW			0x4410
#define BUFFER_RX_LOW			0x4414
#define BUFFER_HIGH				0x4418
#define DESCRIPTOR_LOW			0x4434
#define DESCRIPTOR_HIGH			0x4438
#define READ_DMA_MODE			0x4800
#define READ_DMA_RESERVED		0x4900
#define WRITE_DMA_MODE			0x4C00
#define QUEUE_RESET				0x5C00
#define MODE_CONTROL			0x6800
#define MISC_CONFIG				0x6804
#define LOCAL_CONTROL			0x6808
#define FASTBOOT_ADDRESS		0x6894
#define MESSAGE_MODE			0x6000		//Of the interrupt as a message (MSI).
#define NVRAM_ARBITER			0x7020

//In the memory of the chip, seen from WINDOW on.
#define WINDOW					0x8000
#define CHIP_SEND_RINGS			0x0100		//Ring control blocks of 16 bytes.
#define CHIP_RETURN_RINGS		0x0200
#define CHIP_STATISTICS			0x0300		//Up to CHIP_FIRMWARE.
#define CHIP_FIRMWARE			0x0B50		//The mailbox of the program that starts the chip.
#define CHIP_MAC_HIGH			0x0C14
#define CHIP_MAC_LOW			0x0C18
#define CHIP_TX_DESCRIPTORS		0x4000
#define CHIP_RX_DESCRIPTORS		0x6000
#define CHIP_JUMBO_DESCRIPTORS	0x7000
#define FIRMWARE_MAGIC			0x4B657654u

#define ENABLE					0x02		//Of all the registers named "mode".
#define MAC_HALF_DUPLEX			0x02
#define MAC_PORT_MASK			0x0C
#define MAC_PORT_MII			0x04		//10 and 100 Mbit/s.
#define MAC_PORT_GMII			0x08		//1000 Mbit/s.
#define RETURN_ERROR			0x0400
#define RING_DISABLED			0x0002

#define PHY_ADDRESS				1
#define PHY_CONTROL				0
#define PHY_STATE				1
#define PHY_ID_HIGH				2
#define PHY_ID_LOW				3
#define PHY_ADVERTISE			4
#define PHY_ADVERTISE_1000		9
#define PHY_SPEED				0x19		//Of Broadcom: what the two sides agreed on.

#define RX_ENTRIES				512			//Of the ring of empty buffers, which the chip wants.
#define RX_BUFFERS				256			//How many of them are given to it.
#define RETURN_ENTRIES			1024
#define TX_ENTRIES				512
#define BUFFER_SIZE				2048
#define BUFFER_LENGTH			1536		//That the chip is told.
#define RING_ALIGN				4096
#define LINK_TIME				500			//Milliseconds between two looks at the PHY.

typedef struct _tag_Rx_Descriptor {
	uint uAddressHigh;
	uint uAddressLow;
	ushort uLength;
	ushort uIndex;				//Of the buffer. Comes back with the frame.
	ushort uFlags;
	ushort uType;
	uint uChecksums;
	ushort uVlan;
	ushort uError;
	uint uReserved;
	uint uOpaque;
} RXDESCRIPTOR;

typedef struct _tag_Tx_Descriptor {
	uint uAddressHigh;
	uint uAddressLow;
	ushort uFlags;
	ushort uLength;
	ushort uVlan;
	ushort uSegment;
} TXDESCRIPTOR;

typedef struct _tag_Status {
	uint uState;
	uint uTag;
	ushort uUnused[4];
	ushort uReturnProducer;		//Up to here the chip has put frames.
	ushort uTxConsumer;			//Up to here it has sent.
	uint uMore[3];
} STATUS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static PCIDEVICE gPci;
static volatile byte *gPages[16];
static byte gMac[6];
static volatile STATUS *gStatus;
static RXDESCRIPTOR *gRxRing;
static volatile RXDESCRIPTOR *gReturnRing;
static TXDESCRIPTOR *gTxRing;
static byte *gRxBuffers;
static byte *gTxBuffers;
static uint gRxProducer;
static uint gReturnConsumer;
static uint gTxProducer;
static uint gLinkSpeed;			//0 without a link.
static NETDEVICE *gNetwork;
static uint gVector;			//Of the message, 0 if the card uses its interrupt line.
static volatile uint gTag;		//Of the status block that we have last read.
static volatile bool gReady;	//The card has started.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Read(uint uRegister)
{
	return *(volatile uint *)(gPages[uRegister >> 12] + (uRegister & 0xFFF));
}

static void Write(uint uRegister, uint uValue)
{
	*(volatile uint *)(gPages[uRegister >> 12] + (uRegister & 0xFFF)) = uValue;
}

static void Set(uint uRegister, uint uBits)
{
	Write(uRegister, Read(uRegister) | uBits);
}

static void Wait(uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart < uMicroseconds)
	{
	}
}

//False if the bits of the register do not become that in time.
static bool WaitBits(uint uRegister, uint uBits, uint uWanted, uint uMilliseconds)
{
	const ui64 uStart = GetMicroseconds();
	while((Read(uRegister) & uBits) != uWanted)
	{
		if(GetMicroseconds() - uStart > (ui64)uMilliseconds * 1000)
		{
			return false;
		}
		Wait(10);
	}
	return true;
}

//The memory of the chip through the configuration space, which also works while it starts.
static uint ReadChip(uint uAt)
{
	PCI::Write(&gPci, PCI_WINDOW_ADDRESS, uAt);
	const uint uValue = PCI::Read(&gPci, PCI_WINDOW_DATA);
	PCI::Write(&gPci, PCI_WINDOW_ADDRESS, 0);
	return uValue;
}

static void WriteChip(uint uAt, uint uValue)
{
	PCI::Write(&gPci, PCI_WINDOW_ADDRESS, uAt);
	PCI::Write(&gPci, PCI_WINDOW_DATA, uValue);
	PCI::Write(&gPci, PCI_WINDOW_ADDRESS, 0);
}

//Where the capability for PCI Express is, 0 without one.
static uint ExpressCapability(void)
{
	uint uAt = PCI::Read(&gPci, PCI_CAPABILITIES) & 0xFC;
	for(uint uStep = 0; uStep < 32 && uAt; uStep++)
	{
		const uint uValue = PCI::Read(&gPci, (byte)uAt);
		if((uValue & 0xFF) == 0x10)
		{
			return uAt;
		}
		uAt = (uValue >> 8) & 0xFC;
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadPhy(uint uRegister, ushort *pValue)
{
	Write(MI_COMMAND, 0x08000000u | 0x20000000u | (PHY_ADDRESS << 21) | (uRegister << 16));
	if(!WaitBits(MI_COMMAND, 0x20000000u, 0, 5))
	{
		return false;
	}
	Wait(5);
	const uint uValue = Read(MI_COMMAND);
	*pValue = (ushort)uValue;
	return !(uValue & 0x10000000u);
}

static bool WritePhy(uint uRegister, uint uValue)
{
	Write(MI_COMMAND, 0x04000000u | 0x20000000u | (PHY_ADDRESS << 21) | (uRegister << 16) | (uValue & 0xFFFF));
	return WaitBits(MI_COMMAND, 0x20000000u, 0, 5);
}

//Resets the PHY and lets it agree with the other side about the speed. That takes a few seconds, which nobody waits for.
static bool StartPhy(void)
{
	ushort uHigh = 0, uLow = 0, uControl = 0x8000;
	if(!ReadPhy(PHY_ID_HIGH, &uHigh) || !ReadPhy(PHY_ID_LOW, &uLow) || uHigh == 0xFFFF || !uHigh)
	{
		return false;
	}
	(void)WritePhy(PHY_CONTROL, 0x8000);
	for(uint uTry = 0; uTry < 100 && (uControl & 0x8000); uTry++)
	{
		Sleep(1);
		(void)ReadPhy(PHY_CONTROL, &uControl);
	}
	return !(uControl & 0x8000) && WritePhy(PHY_ADVERTISE, 0x01E1) && WritePhy(PHY_ADVERTISE_1000, 0x0300) && WritePhy(PHY_CONTROL, 0x1200);
}

//Looks whether there is a link, and sets the MAC for its speed.
static void CheckLink(void)
{
	ushort uState = 0, uSpeed = 0;
	(void)ReadPhy(PHY_STATE, &uState);	//The first time it says whether the link was ever gone.
	uint uLink = 0;
	bool bHalf = false;
	if(ReadPhy(PHY_STATE, &uState) && (uState & 0x0004) && ReadPhy(PHY_SPEED, &uSpeed))
	{
		const uint uMode = (uSpeed >> 8) & 7;
		uLink = (uMode >= 6) ? 1000 : (uMode == 5 || uMode == 3) ? 100 : uMode ? 10 : 0;
		bHalf = uMode == 6 || uMode == 3 || uMode == 1;
	}
	if(uLink == gLinkSpeed)
	{
		return;
	}
	gLinkSpeed = uLink;
	if(uLink)
	{
		Write(MAC_MODE, (Read(MAC_MODE) & ~(uint)(MAC_PORT_MASK | MAC_HALF_DUPLEX)) | ((uLink == 1000) ? MAC_PORT_GMII : MAC_PORT_MII)
			| (bHalf ? MAC_HALF_DUPLEX : 0));
		Serial->Log("Network: the Broadcom card has a link with %u Mbit/s.", uLink);
	}
	gNetwork->uSpeed = uLink;
	Network::SetLink(gNetwork, uLink != 0);
}

static void Interrupt(struct regs *r)
{
	(void)r;
	Network::Interrupt(gNetwork, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Reset(void)
{
	Set(NVRAM_ARBITER, 0x02);
	(void)WaitBits(NVRAM_ARBITER, 0x200, 0x200, 200);	//The program of the chip is not in its flash memory now.
	const uint uCommand = PCI::Read(&gPci, PCI_COMMAND_WORD);
	const uint uMisc = MISC_HOST_INDIRECT | MISC_HOST_MASK_INT | MISC_HOST_WORD_SWAP | MISC_HOST_STATE_RW;
	const uint uMacMode = Read(MAC_MODE) & (MAC_HALF_DUPLEX | MAC_PORT_MASK);
	PCI::Write(&gPci, PCI_MISC_HOST, uMisc);
	Write(FASTBOOT_ADDRESS, 0);
	WriteChip(CHIP_FIRMWARE, FIRMWARE_MAGIC);
	Write(MISC_CONFIG, 1u << 29);
	Write(MISC_CONFIG, (1u << 29) | (0x41 << 1) | 1);
	Sleep(100);

	const uint uExpress = ExpressCapability();
	if(uExpress)
	{
		//No reordering and no snooping, requests of up to 4 KB, and the errors from before are forgotten.
		const uint uControl = PCI::Read(&gPci, (byte)(uExpress + 8)) & 0xFFFF;
		PCI::WritePart(&gPci, (byte)(uExpress + 8), (uControl & ~0x7810u) | 0x5000, 2);
		PCI::WritePart(&gPci, (byte)(uExpress + 10), 0x000F, 2);
	}
	PCI::Write(&gPci, PCI_MISC_HOST, uMisc);
	PCI::Write(&gPci, PCI_STATE, 0x60);
	PCI::WritePart(&gPci, PCI_COMMAND_WORD, uCommand & 0xFFFF, 2);
	Write(MEMORY_ARBITER, ENABLE);
	Write(MODE_CONTROL, 0x34);	//The order of the bytes.
	Write(MAC_MODE, (Read(MAC_MODE) & ~(uint)(MAC_HALF_DUPLEX | MAC_PORT_MASK)) | uMacMode);
	Wait(40);
	//The program says that it is done by inverting what we wrote.
	const ui64 uStart = GetMicroseconds();
	while(ReadChip(CHIP_FIRMWARE) != ~FIRMWARE_MAGIC)
	{
		if(GetMicroseconds() - uStart > 1000000)
		{
			Serial->Log("Network: the program of the Broadcom card does not answer, it says %x.", ReadChip(CHIP_FIRMWARE));
			return false;
		}
		Sleep(1);
	}
	Sleep(10);
	return true;
}

static void InitializeChip(uint uRevision)
{
	PCI::Write(&gPci, PCI_MISC_HOST, MISC_HOST_WORD_SWAP | MISC_HOST_CLEAR_INT | MISC_HOST_MASK_INT | MISC_HOST_INDIRECT | MISC_HOST_TAGGED);
	for(uint uAt = CHIP_STATISTICS; uAt < CHIP_FIRMWARE; uAt += 4)
	{
		Write(WINDOW + uAt, 0);
	}
	const bool bFirst = (uRevision >> 8) == 0x577850;	//A0 to A2.
	if(!bFirst)
	{
		Set(PAD_RANDOM, 1u << 18);
	}
	const uint uExpress = ExpressCapability();
	const uint uPayload = uExpress ? 128u << (PCI::Read(&gPci, (byte)(uExpress + 4)) & 7) : 128;
	uint uDma = (6u << 24) | (7u << 28) | ((uPayload >= 256 ? 7u : 3u) << 19);
	uDma &= bFirst ? ~0x380u : ~0u;
	PCI::Write(&gPci, PCI_DMA_CONTROL, uDma);
	//The descriptors of frames to send are in our memory.
	Write(MODE_CONTROL, 0x34 | 0x00020000u | 0x00100000u);
	PCI::WritePart(&gPci, PCI_COMMAND_WORD, PCI::Read(&gPci, PCI_COMMAND_WORD) & 0xFFFF & ~0x10u, 2);
	Write(MISC_CONFIG, 0x41 << 1);
	Write(MI_MODE, 0x8000);
}

static void SetRing(uint uBlock, const volatile void *pRing, uint uLengthAndFlags, uint uInChip)
{
	Write(uBlock, 0);
	Write(uBlock + 4, pRing ? DeviceAddress((void *)pRing) : 0);
	Write(uBlock + 8, uLengthAndFlags);
	Write(uBlock + 12, uInChip);
}

//The rings and all the parts of the chip that move frames.
static bool InitializeParts(void)
{
	PCI::Write(&gPci, PCI_WINDOW_ADDRESS, 0);
	Write(BUFFER_READ_LOW, 0);
	Write(BUFFER_RX_LOW, 0x2A);
	Write(BUFFER_HIGH, 0xA0);
	Write(DESCRIPTOR_LOW, 5);
	Write(DESCRIPTOR_HIGH, 10);
	Write(BUFFER_MODE, ENABLE | 0x10);
	if(!WaitBits(BUFFER_MODE, ENABLE, ENABLE, 20))
	{
		return false;
	}
	Write(QUEUE_RESET, 0xFFFFFFFFu);
	Write(QUEUE_RESET, 0);
	if(!WaitBits(QUEUE_RESET, 0xFFFFFFFFu, 0, 20))
	{
		return false;
	}

	SetRing(RX_RING, gRxRing, (RX_ENTRIES << 16) | (BUFFER_LENGTH << 2), CHIP_RX_DESCRIPTORS);
	Write(MBX_RX_PRODUCER, 0);
	SetRing(JUMBO_RING, NULL, RING_DISABLED | 0x0001, CHIP_JUMBO_DESCRIPTORS);
	Write(MBX_JUMBO_PRODUCER, 0);
	Write(RX_BD_THRESHOLD, 8);
	Write(JUMBO_BD_THRESHOLD, 32);
	Write(RX_BD_LOW, 32);
	Write(JUMBO_BD_LOW, 16);

	for(uint uRing = 0; uRing < 2; uRing++)
	{
		SetRing(WINDOW + CHIP_SEND_RINGS + uRing * 16, NULL, RING_DISABLED, 0);
	}
	SetRing(WINDOW + CHIP_SEND_RINGS, gTxRing, TX_ENTRIES << 16, CHIP_TX_DESCRIPTORS);
	for(uint uRing = 0; uRing < 4; uRing++)
	{
		SetRing(WINDOW + CHIP_RETURN_RINGS + uRing * 16, NULL, RING_DISABLED, 0);
		Write(MBX_RETURN_CONSUMER + uRing * 8, 0);
	}
	SetRing(WINDOW + CHIP_RETURN_RINGS, gReturnRing, RETURN_ENTRIES << 16, 0);

	Write(TX_BACKOFF, (gMac[0] + gMac[1] + gMac[2] + gMac[3] + gMac[4] + gMac[5]) & 0x3FF);
	Write(TX_LENGTHS, 0x2620);
	Write(RX_RULES, 0x08);
	Write(RX_PLACEMENT_CONFIG, 0x181);
	Write(RX_PLACEMENT_STATS_MASK, 0x007FFFFF);
	Write(RX_PLACEMENT_STATS, 1);

	//When it writes the status block and interrupts: at once for a few frames, else after so many microseconds.
	Write(COALESCING_MODE, 0);
	if(!WaitBits(COALESCING_MODE, ENABLE, 0, 20))
	{
		return false;
	}
	Write(COALESCING_RX_TICKS, 30);
	Write(COALESCING_TX_TICKS, 150);
	Write(COALESCING_RX_FRAMES, 5);
	Write(COALESCING_TX_FRAMES, 32);
	Write(COALESCING_RX_IN_INT, 1);
	Write(COALESCING_TX_IN_INT, 1);
	Write(STATUS_ADDRESS, 0);
	Write(STATUS_ADDRESS + 4, DeviceAddress((void *)gStatus));
	Write(COALESCING_MODE, 0x100 | ENABLE);		//A status block of 32 bytes.

	Write(RX_BD_COMPLETION_MODE, ENABLE | 0x04);
	Write(RX_PLACEMENT_MODE, ENABLE);
	//Both engines, the statistics, and frames go to the host.
	Write(MAC_MODE, 0x00200000u | 0x00400000u | 0x00001000u | 0x00008000u | 0x00000800u | 0x00004000u | 0x00800000u | MAC_PORT_MII);
	Wait(40);
	Set(LOCAL_CONTROL, 0x08);
	Write(WRITE_DMA_MODE, ENABLE | 0x3FC | 0x20000000u);
	Wait(40);
	Set(READ_DMA_RESERVED, 0x04);
	Write(READ_DMA_MODE, ENABLE | 0x3FC | 0x00030000u);
	Wait(40);
	static const ushort uEnable[] = { RX_COMPLETION_MODE, RX_BD_MODE, RX_DATA_BD_MODE, SEND_BD_COMPLETION_MODE, SEND_COMPLETION_MODE,
		SEND_DATA_MODE, SEND_BD_MODE, SEND_SELECTOR_MODE };
	for(uint uPart = 0; uPart < sizeof(uEnable) / sizeof(uEnable[0]); uPart++)
	{
		Write(uEnable[uPart], ENABLE);
	}
	Write(SEND_STATS_MASK, 0x007FFFFF);
	Write(SEND_STATS_CONTROL, 3);
	Write(MAC_STATUS, 0x00401018u);
	Write(MI_STATUS, 0);
	Write(MAC_EVENTS, 0);		//The link is asked for at the PHY.
	return true;
}

//Gives an empty buffer to the chip. The mailbox has to be written after this.
static void Post(uint uBuffer)
{
	RXDESCRIPTOR *pDesc = &gRxRing[gRxProducer];
	memset(pDesc, 0, sizeof(RXDESCRIPTOR));
	pDesc->uAddressLow = DeviceAddress(gRxBuffers + uBuffer * BUFFER_SIZE);
	pDesc->uLength = BUFFER_LENGTH;
	pDesc->uIndex = (ushort)uBuffer;
	pDesc->uFlags = 0x0004;		//The only part of the frame.
	gRxProducer = (gRxProducer + 1) % RX_ENTRIES;
}

static bool Start(uint uRevision)
{
	if(!Reset())
	{
		return false;
	}
	InitializeChip(uRevision);
	memset((void *)gStatus, 0, sizeof(STATUS));
	memset(gRxRing, 0, RX_ENTRIES * sizeof(RXDESCRIPTOR));
	memset((void *)gReturnRing, 0, RETURN_ENTRIES * sizeof(RXDESCRIPTOR));
	memset(gTxRing, 0, TX_ENTRIES * sizeof(TXDESCRIPTOR));
	gRxProducer = gReturnConsumer = gTxProducer = 0;
	gLinkSpeed = 0;
	gTag = 0;
	if(!InitializeParts())
	{
		Serial->Log("Network: a part of the Broadcom card does not start.");
		return false;
	}

	Write(RX_MTU, 1522);
	Write(MAC_ADDRESS, ((uint)gMac[0] << 8) | gMac[1]);
	Write(MAC_ADDRESS + 4, ((uint)gMac[2] << 24) | ((uint)gMac[3] << 16) | ((uint)gMac[4] << 8) | gMac[5]);
	for(uint uWord = 0; uWord < 4; uWord++)
	{
		Write(MULTICAST_FILTER + uWord * 4, 0);
	}
	for(uint uBuffer = 0; uBuffer < RX_BUFFERS; uBuffer++)
	{
		Post(uBuffer);
	}
	KeepOrder();
	Write(MBX_RX_PRODUCER, gRxProducer);
	Write(MBX_TX_PRODUCER, 0);
	Set(TX_MODE, 0x100 | ENABLE);
	Wait(100);
	Set(RX_MODE, ENABLE);
	Wait(10);
	Write(RX_LOW_FRAMES, 1);
	Set(MODE_CONTROL, 0x00010000u);	//The host is ready.
	PCI::Write(&gPci, PCI_MISC_HOST, MISC_HOST_WORD_SWAP | MISC_HOST_CLEAR_INT | MISC_HOST_INDIRECT | MISC_HOST_TAGGED);
	Write(MBX_INTERRUPT, 1);		//Until EnableInterrupts().
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool BroadcomSend(const byte *pFrame, uint uLength, uint uQueue)
{
	(void)uQueue;
	const uint uNext = (gTxProducer + 1) % TX_ENTRIES;
	if(!gReady || uLength > ETH_MAX_FRAME || uNext == gStatus->uTxConsumer)
	{
		return false;
	}
	byte *pBuffer = gTxBuffers + gTxProducer * BUFFER_SIZE;
	memcpy(pBuffer, pFrame, uLength);
	if(uLength < ETH_MIN_FRAME)
	{
		memset(pBuffer + uLength, 0, ETH_MIN_FRAME - uLength);
		uLength = ETH_MIN_FRAME;
	}
	TXDESCRIPTOR *pDesc = &gTxRing[gTxProducer];
	pDesc->uAddressHigh = 0;
	pDesc->uAddressLow = DeviceAddress(pBuffer);
	pDesc->uLength = (ushort)uLength;
	pDesc->uFlags = 0x0004;			//The only part of the frame.
	pDesc->uVlan = 0;
	pDesc->uSegment = 0;
	gTxProducer = uNext;
	KeepOrder();
	Write(MBX_TX_PRODUCER, uNext);
	return true;
}

static uint BroadcomReceive(byte *pOut, uint uQueue)
{
	(void)uQueue;
	while(gReturnConsumer != gStatus->uReturnProducer)
	{
		volatile RXDESCRIPTOR *pDesc = &gReturnRing[gReturnConsumer];
		const uint uBuffer = pDesc->uIndex;
		uint uLength = pDesc->uLength;
		const bool bBad = (pDesc->uFlags & RETURN_ERROR) || uBuffer >= RX_BUFFERS || uLength < 4 + 14 || uLength > ETH_MAX_FRAME + 4;
		if(!bBad)
		{
			uLength -= 4;				//The CRC.
			memcpy(pOut, gRxBuffers + uBuffer * BUFFER_SIZE, uLength);
		}
		gReturnConsumer = (gReturnConsumer + 1) % RETURN_ENTRIES;
		Write(MBX_RETURN_CONSUMER, gReturnConsumer);
		if(uBuffer < RX_BUFFERS)
		{
			Post(uBuffer);
			KeepOrder();
			Write(MBX_RX_PRODUCER, gRxProducer);
		}
		if(!bBad)
		{
			return uLength;
		}
	}
	return 0;
}

static void BroadcomAcknowledge(void)
{
	//Before the frames are taken: what is newer than this number interrupts again.
	gTag = gStatus->uTag;
	gStatus->uState &= ~1u;
}

static void BroadcomEnableInterrupts(uint uQueue)
{
	(void)uQueue;
	if(gReady)
	{
		Write(MBX_INTERRUPT, gTag << 24);
	}
}

static void BroadcomDisableInterrupts(uint uQueue)
{
	(void)uQueue;
	if(gReady)
	{
		Write(MBX_INTERRUPT, 1);
		(void)Read(MBX_INTERRUPT);
	}
}

static bool BroadcomReadLink(uint *pSpeed)
{
	*pSpeed = gLinkSpeed;
	return gLinkSpeed != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Starts the card, which takes about a second, and then watches its cable. Only this looks at the PHY.
static void CardThread(void *pArgument)
{
	const uint uRevision = (uint)(uintptr_t)pArgument;
	const uint uStart = GetTickCount();
	if(!Start(uRevision))
	{
		return;
	}
	if(!StartPhy())
	{
		Serial->Log("Network: the PHY of the Broadcom card does not answer.");
		return;
	}
	if(gVector)
	{
		(void)PCI::EnableMsi(&gPci, Scheduler::GetCpu(0)->uApicId, gVector);	//Again, the reset may have taken it.
		Write(MESSAGE_MODE, (Read(MESSAGE_MODE) & ~0x20u) | ENABLE);
	}
	gReady = true;
	Write(MBX_INTERRUPT, 0);
	Serial->Log("Network: Broadcom BCM57765, revision %x, started in %u ms.", uRevision, GetTickCount() - uStart);
	for(;;)
	{
		CheckLink();
		Sleep(LINK_TIME);
	}
}

bool StartDriver(DRIVERSTART *pStart)
{
	NETDEVICE *pDevice = pStart->pNetwork;
	gPci = *pStart->pPci;
	gNetwork = pDevice;
	const uintptr_t uBase = PCI::MemoryBase(&gPci);
	for(uint uPage = 0; uPage < 16; uPage++)
	{
		gPages[uPage] = uBase ? (volatile byte *)Paging_MapRegisters(uBase + uPage * 4096) : NULL;
		if(!gPages[uPage])
		{
			Serial->Log("Network: the registers of the Broadcom card are at an address that TightOS can not use.");
			return false;
		}
	}
	PCI::PowerOn(&gPci);
	PCI::Enable(&gPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	const uint uRevision = PCI::Read(&gPci, PCI_REVISION);

	//Where the firmware of the computer has put the address, else what is in the MAC.
	PCI::Write(&gPci, PCI_MISC_HOST, MISC_HOST_WORD_SWAP | MISC_HOST_INDIRECT | MISC_HOST_MASK_INT);
	uint uHigh = ReadChip(CHIP_MAC_HIGH);
	uint uLow = ReadChip(CHIP_MAC_LOW);
	if((uHigh >> 16) != 0x484B)
	{
		uHigh = Read(MAC_ADDRESS);
		uLow = Read(MAC_ADDRESS + 4);
	}
	gMac[0] = (byte)(uHigh >> 8);
	gMac[1] = (byte)uHigh;
	gMac[2] = (byte)(uLow >> 24);
	gMac[3] = (byte)(uLow >> 16);
	gMac[4] = (byte)(uLow >> 8);
	gMac[5] = (byte)uLow;
	if((gMac[0] & 1) || !(gMac[0] | gMac[1] | gMac[2] | gMac[3] | gMac[4] | gMac[5]))
	{
		Serial->Log("Network: the Broadcom card has no MAC address.");
		return false;
	}

	byte *pRings = (byte *)calloc((RX_ENTRIES + RETURN_ENTRIES) * sizeof(RXDESCRIPTOR) + TX_ENTRIES * sizeof(TXDESCRIPTOR) + 4 * RING_ALIGN, 1);
	gRxBuffers = (byte *)calloc(RX_BUFFERS, BUFFER_SIZE);
	gTxBuffers = (byte *)calloc(TX_ENTRIES, BUFFER_SIZE);
	if(!pRings || !gRxBuffers || !gTxBuffers)
	{
		return false;
	}
	pRings += (RING_ALIGN - DeviceAddress(pRings) % RING_ALIGN) % RING_ALIGN;
	gStatus = (volatile STATUS *)pRings;
	gRxRing = (RXDESCRIPTOR *)(pRings + RING_ALIGN);
	gReturnRing = (volatile RXDESCRIPTOR *)(gRxRing + RX_ENTRIES);
	gTxRing = (TXDESCRIPTOR *)(gReturnRing + RETURN_ENTRIES);

	pDevice->sName = "Broadcom BCM57765";
	memcpy(pDevice->uMac, gMac, sizeof(gMac));
	pDevice->bNoLink = true;		//Until CardThread() finds one.
	gVector = IRQ_AllocateVector("Network", Interrupt, false);
	if(gVector && !PCI::EnableMsi(&gPci, Scheduler::GetCpu(0)->uApicId, gVector))
	{
		IRQ_FreeVector(gVector);
		gVector = 0;
	}
	if(gVector)
	{
		pDevice->bOwnInterrupts = true;
		pDevice->uIrq = NO_IRQ;
	}
	else
	{
		pDevice->uIrq = PCI::Irq(&gPci);
	}
	pDevice->EnableInterrupts = BroadcomEnableInterrupts;
	pDevice->DisableInterrupts = BroadcomDisableInterrupts;
	pDevice->Acknowledge = BroadcomAcknowledge;
	pDevice->Send = BroadcomSend;
	pDevice->Receive = BroadcomReceive;
	pDevice->ReadLink = BroadcomReadLink;
	return Scheduler::CreateThread("Broadcom", CardThread, (void *)(uintptr_t)uRevision, 16384) != NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
