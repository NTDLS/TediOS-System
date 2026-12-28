////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHIP_CPP_
#define _CHIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Chip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REQUEST_REGISTERS		0x05
#define FROM_CHIP				(USB_IN | USB_VENDOR_REQUEST)
#define TO_CHIP					USB_VENDOR_REQUEST
#define REQUEST_TRIES			10

//The power.
#define REG_ISOLATION			0x000
#define ISOLATION_ANALOG		0x20
#define REG_FUNCTIONS			0x002	//Which parts run. The second byte has the processor.
#define FUNCTION_BASEBAND		0x01
#define FUNCTION_BASEBAND_ALL	0x02
#define FUNCTION_USB			0x04
#define FUNCTION_PROCESSOR		0x04	//In REG_FUNCTIONS + 1.
#define FUNCTION_LOADER			0x1000	//For ReadMemory(), in both bytes.
#define REG_POWER				0x004	//4 bytes.
#define POWER_ON				0x01	//In REG_POWER + 1, both go back to 0 when it is done.
#define POWER_OFF				0x02
#define POWER_RESUME			0x04
#define POWER_SUSPEND			0x08
#define POWER_SUSPEND_PCI		0x10
#define POWER_DOWN				0x80
#define POWER_RELEASE			0x01	//In REG_POWER + 2.
#define POWER_READY				0x00020000
#define REG_CLOCK				0x008
#define CLOCK_LOADER			0x0022
#define CLOCK_MAC				0x08	//In REG_CLOCK + 1.
#define REG_ANALOG				0x010
#define REG_LOCK				0x01C
#define REG_RADIO_POWER			0x01F
#define REG_RADIO_POWER_B		0x076	//A second radio, which this chip does not have. Everybody turns it on all the same.
#define RADIO_POWER_ON			0x07
#define REG_REGULATOR			0x020
#define REG_CRYSTAL				0x02C
#define REG_MEMORY				0x030
#define MEMORY_VALID			0x80000000
#define REG_PINS				0x040
#define REG_PINS_MODE			0x043
#define REG_PIN_INTERRUPT		0x048
#define REG_LED					0x04E
#define LED_OWN					0x20
#define LED_OFF					0x08
#define REG_LED_SWITCH			0x04F
#define BLINK_TIME				400		//Milliseconds. Less than WORK_TIME, so each call of Work() changes the light.
#define REG_SYSTEM_INTERRUPTS	0x058
#define REG_SWITCHES			0x067
#define REG_MULTI				0x068
#define MULTI_BLUETOOTH			0x00040000
#define REG_REGULATOR_MODE		0x07C
#define REG_MEMORY_ACCESS		0x0CF
#define REG_SYSTEM				0x0F0
#define SYSTEM_BLUETOOTH		0x01000000

//The processor.
#define REG_PROGRAM				0x080
#define PROGRAM_SENDING			0x00000001
#define PROGRAM_STARTED			0x00000002
#define PROGRAM_GOOD			0x00000004	//Its checksum is right.
#define PROGRAM_RUNS			0x00000040
#define PROGRAM_THERE			0x00000080
#define PROGRAM_RESET			0x08		//In REG_PROGRAM + 2.
#define PROGRAM_ADDRESS			0x1000
#define PROGRAM_PAGE			4096
#define PROGRAM_BLOCK			196
#define PROGRAM_HEADER			32
#define PROGRAM_SIGNATURE		0x210
#define PROGRAM_MAX_BYTES		0x8000
#define REG_BOXES_FULL			0x1CC
#define REG_BOX					0x1D0
#define BOXES					4
#define COMMAND_CONNECTED		0x01
#define COMMAND_CALIBRATE		0x45

//The MAC.
#define REG_CONTROL				0x100
#define CONTROL_TRANSFERS		0x043F		//Everything but the two below.
#define CONTROL_RADIO			0xC0
#define CONTROL_OFF				0xEA		//What it is while the MAC has no power.
#define REG_MODE				0x102
#define MODE_NO_LINK			0
#define MODE_STATION			2
#define REG_QUEUES				0x10C
#define QUEUES_COLLECT			0x04
#define REG_BOUNDARY			0x114
#define REG_INTERRUPTS			0x0B0
#define REG_INTERRUPTS_MORE		0x0B8
#define REG_PAGE_LINK			0x1E0
#define REG_PAGES				0x200
#define REG_SEND_CONTROL		0x208
#define REG_SEND_CHECK			0x20D
#define REG_PAGES_NORMAL		0x214
#define REG_BEACON_1			0x228
#define REG_COLLECT				0x280
#define REG_RECEIVE_STATUS		0x288
#define REG_BURST				0x290
#define REG_EARLY				0x2BC
#define REG_SEND_FLAGS			0x420
#define REG_SEQUENCES			0x423
#define REG_BOUNDARY_BEACON		0x424
#define REG_BOUNDARY_MANAGEMENT	0x425
#define REG_REPEATS				0x42A
#define REG_FALLBACK			0x430
#define REG_FALLBACK_ANSWERS	0x438
#define REG_BASIC_RATES			0x440
#define REG_RATES_5				0x444
#define REG_5GHZ				0x454
#define REG_GROUP_TIME			0x456
#define REG_BOUNDARY_BEACON_1	0x457
#define REG_GROUP_BYTES			0x458
#define REG_BOUNDARY_LOOP		0x45D
#define REG_FAST_ACCESS			0x460
#define REG_ANSWER_RATE			0x480
#define REG_SIDE_CHANNELS		0x483
#define REG_RATES_2				0x48C
#define REG_QUEUE_EMPTY			0x41A
#define REG_QUEUE_CONTROL		0x4C6
#define REG_GROUP_SINGLE		0x4C7
#define REG_GROUP_COUNT			0x4CA
#define REG_BLOCK_ANSWER		0x4CC
#define REG_ACCESS_VO			0x500		//How long each kind of frame waits for the air.
#define REG_ACCESS_VI			0x504
#define REG_ACCESS_BE			0x508
#define REG_ACCESS_BK			0x50C
#define REG_BEACON_CONFIG		0x510
#define REG_WAIT_POINT			0x512
#define REG_GAP_CCK				0x514
#define REG_GAP_OFDM			0x516
#define REG_SLOT				0x51B
#define REG_PAUSE				0x522
#define REG_BEACON_TIMES		0x540
#define REG_BEACON				0x550
#define BEACON_NO_CLOCK			0x10		//The clock does not follow the beacons.
#define REG_CLOCK_RESET			0x553
#define REG_BEACON_INTERVAL		0x554
#define REG_BEACON_EARLY		0x558
#define REG_BEACON_DMA			0x559
#define REG_MICROSECOND			0x55C
#define REG_SENDING				0x5F8
#define REG_FILTER				0x608
#define FILTER_ALWAYS			0xF620400E	//For this adapter or for all, with what the radio says about them and with their checksum.
#define FILTER_OUR_DATA			0x00000040	//Only of the access point at REG_ACCESS_POINT.
#define FILTER_OUR_BEACONS		0x00000080
#define REG_LARGEST				0x60C
#define REG_REPORT_SIZE			0x60F
#define REG_ADDRESS				0x610
#define REG_ACCESS_POINT		0x618
#define REG_GROUP_ADDRESSES		0x620
#define REG_MICROSECOND_ACCESS	0x638
#define REG_GAP_MAC				0x63A
#define REG_GAP_ALL				0x428
#define REG_CONFIRM_TIME		0x640
#define REG_RESERVED_TIME		0x652
#define REG_PROTOCOL			0x668
#define PROTOCOL_SHORT_PREAMBLE	0x00020000
#define REG_KEYS				0x670
#define KEYS_FORGET				0xC0000000
#define REG_ENCRYPTION			0x680
#define REG_FILTER_MANAGEMENT	0x6A0
#define REG_FILTER_CONTROL		0x6A2
#define REG_FILTER_DATA			0x6A4
#define REG_NUMBER				0x6A8
#define REG_USB_SPEED			0xFE17
#define REG_USB_POWER			0xFE58

#define PAGES_SEND				243			//Of its memory, for frames that are sent. The others are for beacons.
#define PAGES_ALL				255
#define PAGES_PUBLIC			219			//Every kind of frame can use them, the rest is shared out.
#define PAGES_BEACON_1			(PAGES_SEND + 8 + 1)
#define RECEIVE_BYTES			0x3E80

#define ACCESS_BE				0x0000A400	//An access point that does not know the kinds of traffic: no turn for several frames.
#define GAP_2GHZ				10			//Microseconds.
#define GAP_5GHZ				16
#define SLOT_SHORT				9
#define SLOT_LONG				20

//The baseband, always 4 bytes.
#define BB_CONTROL				0x808
#define BB_CCK					0x10000000
#define BB_OFDM					0x20000000
#define BB_SEND_PATH			0x80C
#define BB_WIDTH_LIMIT			0x848
#define BB_GAIN					0x81C
#define BB_FREQUENCY			0x860
#define BB_ANTENNA				0x878
#define BB_WIDTH				0x8AC
#define BB_RADIO_READ			0x8B0
#define BB_BUFFER_CLOCK			0x8C4
#define BB_CCK_PATH				0xA04
#define BB_RADIO_MODE			0xC00
#define BB_SEND_SCALE			0xC1C
#define BB_SEND_SCALE_B			0xE1C
#define BB_POWER_CCK			0xC20
#define BB_POWER_OFDM_LOW		0xC24
#define BB_POWER_OFDM_HIGH		0xC28
#define BB_POWER_N_LOW			0xC2C		//802.11n and 802.11ac, the chip wants to know them all.
#define BB_POWER_N_HIGH			0xC30
#define BB_POWER_AC_LOW			0xC3C
#define BB_POWER_AC_MIDDLE		0xC40
#define BB_POWER_AC_HIGH		0xC44
#define BB_FIRST_GAIN			0xC50
#define BB_POWER_TRAINING		0xC54
#define BB_RADIO_WRITE			0xC90
#define BB_SWITCHES				0xCB0
#define BB_SWITCHES_INVERT		0xCB4
#define BB_RADIO_VALUE			0xD08
#define BB_RADIO_VALUE_FAST		0xD04

#define RADIO_CHANNEL			0x18
#define RADIO_TEMPERATURE		0x42
#define RADIO_BITS				0xFFFFF
#define RADIO_WAIT				0xF8		//Above this, a table does not mean a register but a time.
#define MAX_POWER				0x3F

//What was measured in the factory.
#define MEMORY_POWER_CCK		16			//For groups of channels.
#define MEMORY_POWER_2GHZ		22
#define MEMORY_POWER_2GHZ_MORE	27
#define MEMORY_POWER_5GHZ		34
#define MEMORY_POWER_5GHZ_MORE	48
#define MEMORY_CRYSTAL			0xB9
#define MEMORY_TEMPERATURE		0xBA
#define MEMORY_SENDER			0xBC
#define MEMORY_RECEIVER_2GHZ	0xBD
#define MEMORY_RECEIVER_5GHZ	0xBF
#define MEMORY_BOARD			0xC1
#define MEMORY_SWING_2GHZ		0xC6
#define MEMORY_SWING_5GHZ		0xC7
#define MEMORY_ADDRESS			0x107
#define DEFAULT_POWER_2GHZ		0x2D
#define DEFAULT_POWER_5GHZ		0xFE

#define CALIBRATE_TIME			2000
#define CALIBRATE_DIFFERENCE	4

#define RATES_BASIC_2GHZ		0x00F		//Bits of WifiStation::RateBit(): 1, 2, 5.5 and 11 MBit/s.
#define RATES_ANSWER_2GHZ		0x15D		//The ones that the chip may answer with.
#define RATES_ANSWER_5GHZ		0x150
#define RATES_ASK				0x1FD		//Up to 24 MBit/s.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Is5Ghz(uint uChannel)
{
	return uChannel > 14;
}

//A number of 4 bits with a sign.
static int Signed4(uint uValue)
{
	return (uValue & 8) ? (int)(uValue & 15) - 16 : (int)(uValue & 15);
}

//Waits for at least this time.
static void Pause(uint uMicroseconds)
{
	Sleep((uMicroseconds + 999) / 1000);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Chip::Request(byte uType, uint uRegister, void *pData, uint uBytes)
{
	for(uint uTry = 0; uTry < REQUEST_TRIES && !this->bBroken; uTry++)
	{
		if(UsbControl(this->pUsb, uType, REQUEST_REGISTERS, uRegister, 0, pData, uBytes) == (int)uBytes)
		{
			return true;
		}
		if(this->pUsb->bGone)
		{
			break;
		}
		Sleep(10);
	}
	if(!this->bBroken && !this->pUsb->bGone)
	{
		Serial->Log("Wi-Fi: the adapter does not answer at register 0x%03x.", uRegister);
	}
	this->bBroken = true;
	return false;
}

uint Chip::Read8(uint uRegister)
{
	byte uValue = 0xFF;
	return this->Request(FROM_CHIP, uRegister, &uValue, sizeof(uValue)) ? uValue : 0xFF;
}

uint Chip::Read16(uint uRegister)
{
	ushort uValue = 0xFFFF;
	return this->Request(FROM_CHIP, uRegister, &uValue, sizeof(uValue)) ? uValue : 0xFFFF;
}

uint Chip::Read32(uint uRegister)
{
	uint uValue = 0xFFFFFFFF;
	return this->Request(FROM_CHIP, uRegister, &uValue, sizeof(uValue)) ? uValue : 0xFFFFFFFF;
}

bool Chip::Write8(uint uRegister, uint uValue)
{
	byte uData = uValue;
	return this->Request(TO_CHIP, uRegister, &uData, sizeof(uData));
}

bool Chip::Write16(uint uRegister, uint uValue)
{
	ushort uData = uValue;
	return this->Request(TO_CHIP, uRegister, &uData, sizeof(uData));
}

bool Chip::Write32(uint uRegister, uint uValue)
{
	return this->Request(TO_CHIP, uRegister, &uValue, sizeof(uValue));
}

bool Chip::Change8(uint uRegister, uint uClear, uint uSet)
{
	return this->Write8(uRegister, (this->Read8(uRegister) & ~uClear) | uSet);
}

bool Chip::Change16(uint uRegister, uint uClear, uint uSet)
{
	return this->Write16(uRegister, (this->Read16(uRegister) & ~uClear) | uSet);
}

bool Chip::Change32(uint uRegister, uint uClear, uint uSet)
{
	return this->Write32(uRegister, (this->Read32(uRegister) & ~uClear) | uSet);
}

//Waits until 4 bytes have uValue in the bits of uMask. uTimeout is in milliseconds.
bool Chip::WaitFor(uint uRegister, uint uMask, uint uValue, uint uTimeout)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		const bool bLate = (GetTickCount() - uStart >= uTimeout);
		if((this->Read32(uRegister) & uMask) == uValue && !this->bBroken)
		{
			return true;
		}
		if(bLate || this->bBroken)
		{
			return false;
		}
		Sleep(1);
	}
}

uint Chip::ReadRadio(uint uRegister)
{
	const bool bFast = (this->Read32(BB_RADIO_MODE) & 4) != 0;
	(void)this->Change32(BB_RADIO_READ, 0xFF, uRegister);
	return this->Read32(bFast ? BB_RADIO_VALUE_FAST : BB_RADIO_VALUE) & RADIO_BITS;
}

bool Chip::WriteRadio(uint uRegister, uint uValue)
{
	return this->Write32(BB_RADIO_WRITE, (uRegister << 20) | (uValue & RADIO_BITS));
}

bool Chip::ChangeRadio(uint uRegister, uint uClear, uint uSet)
{
	return this->WriteRadio(uRegister, (this->ReadRadio(uRegister) & ~uClear) | uSet);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Chip::ReadMemoryByte(byte *pOut)
{
	if(this->uMemoryAt >= CHIP_MEMORY_BYTES)
	{
		return false;
	}
	(void)this->Change32(REG_MEMORY, 0x0003FF00 | MEMORY_VALID, this->uMemoryAt << 8);
	for(uint uTry = 0; uTry < 100 && !this->bBroken; uTry++)
	{
		const uint uValue = this->Read32(REG_MEMORY);
		if(uValue & MEMORY_VALID)
		{
			*pOut = (byte)uValue;
			this->uMemoryAt++;
			return true;
		}
	}
	return false;
}

//The memory can only be written once, so it is a list of changes: each one has a place, and which of the 4 words there follow.
bool Chip::ReadMemory(void)
{
	memset(this->Memory, 0xFF, sizeof(this->Memory));
	this->uMemoryAt = 0;
	(void)this->Write8(REG_MEMORY_ACCESS, 0x69);
	const uint uFunctions = this->Read16(REG_FUNCTIONS);
	if(!(uFunctions & FUNCTION_LOADER))
	{
		(void)this->Write16(REG_FUNCTIONS, uFunctions | FUNCTION_LOADER);
	}
	const uint uClock = this->Read16(REG_CLOCK);
	if((uClock & CLOCK_LOADER) != CLOCK_LOADER)
	{
		(void)this->Write16(REG_CLOCK, uClock | CLOCK_LOADER);
	}

	byte uHeader = 0xFF;
	bool bResult = this->ReadMemoryByte(&uHeader);
	while(bResult && uHeader != 0xFF)
	{
		uint uPlace = uHeader >> 4;
		if((uHeader & 0x1F) == 0x0F) //A place above 15 has a second byte.
		{
			const uint uLow = uHeader >> 5;
			bResult = this->ReadMemoryByte(&uHeader);
			if(!bResult || (uHeader & 0x0F) == 0x0F)
			{
				continue; //Nothing follows, and the loop looks at this byte as the next one.
			}
			uPlace = ((uHeader & 0xF0) >> 1) | uLow;
		}
		for(uint uWord = 0; uWord < 4 && bResult; uWord++)
		{
			const uint uAt = uPlace * 8 + uWord * 2;
			if(!(uHeader & (1 << uWord)))
			{
				bResult = uAt + 1 < CHIP_MEMORY_BYTES && this->ReadMemoryByte(&this->Memory[uAt]) && this->ReadMemoryByte(&this->Memory[uAt + 1]);
			}
		}
		bResult = bResult && this->ReadMemoryByte(&uHeader);
	}
	(void)this->Write8(REG_MEMORY_ACCESS, 0);
	return bResult && !this->bBroken;
}

//0xFF means that nobody has written it.
uint Chip::MemoryValue(uint uAt, uint uDefault) const
{
	return (this->Memory[uAt] != 0xFF) ? this->Memory[uAt] : uDefault;
}

bool Chip::Open(USBDEVICE *pDevice, uint uPipeCount, byte *pMac)
{
	memset(this, 0, sizeof(*this));
	this->pUsb = pDevice;
	this->uPipes = uPipeCount;
	if(!this->ReadMemory())
	{
		Serial->Log("Wi-Fi: the memory of the adapter can not be read, at byte %u.", this->uMemoryAt);
		return false;
	}
	memcpy(pMac, &this->Memory[MEMORY_ADDRESS], 6);

	const uint uSender = this->MemoryValue(MEMORY_SENDER, 0);
	const bool bAmplifier2 = (uSender & 0x10) != 0;
	this->bAmplifier5 = (uSender & 0x01) != 0;
	this->bReceiver2 = (this->MemoryValue(MEMORY_RECEIVER_2GHZ, 0) & 0x08) != 0;
	this->bReceiver5 = (this->MemoryValue(MEMORY_RECEIVER_5GHZ, 0) & 0x08) != 0;
	const bool bBluetooth = (this->Read32(REG_MULTI) & MULTI_BLUETOOTH) != 0;
	this->uCondition = (this->bAmplifier5 ? 1 : 0) | (this->bReceiver5 ? 2 : 0) | (bBluetooth ? CHIP_BLUETOOTH : 0);
	if(!this->uCondition && !bAmplifier2 && !this->bReceiver2)
	{
		this->uCondition = CHIP_PLAIN;
	}
	const uint uBoard = this->MemoryValue(MEMORY_BOARD, 0) >> 5;
	this->bOtherLed = (uBoard >= 2 && uBoard <= 4); //A card in a laptop.
	Serial->Log("Wi-Fi: the adapter has kind %u, board %u, amplifiers %u%u%u%u, %u of %u bytes of its memory are used.", this->uCondition, uBoard,
		bAmplifier2, this->bReceiver2, this->bAmplifier5, this->bReceiver5, this->uMemoryAt, CHIP_MEMORY_BYTES);
	return !this->bBroken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is the MAC running already? It keeps its power when the PC restarts, or while another system is started.
bool Chip::IsOn(void)
{
	return (this->Read8(REG_CLOCK + 1) & CLOCK_MAC) && this->Read8(REG_CONTROL) != CONTROL_OFF;
}

bool Chip::PowerOn(void)
{
	(void)this->Change8(REG_POWER + 1, POWER_SUSPEND | POWER_DOWN, 0);
	(void)this->Change8(REG_PIN_INTERRUPT + 2, 0x01, 0);
	(void)this->Change8(REG_POWER + 1, POWER_SUSPEND | POWER_SUSPEND_PCI, 0);
	(void)this->Change8(REG_REGULATOR, 0, 0x01);
	(void)this->Change8(REG_SWITCHES, 0x10, 0);
	Pause(1000);
	(void)this->Change8(REG_ISOLATION, ISOLATION_ANALOG, 0);
	(void)this->Change8(REG_POWER + 1, POWER_RESUME | POWER_SUSPEND | POWER_SUSPEND_PCI, 0);
	if(!this->WaitFor(REG_POWER, POWER_READY, POWER_READY, 1000))
	{
		Serial->Log("Wi-Fi: the chip has no power, 0x%08x.", this->Read32(REG_POWER));
		return false;
	}
	(void)this->Change8(REG_POWER + 2, 0, POWER_RELEASE);
	(void)this->Change8(REG_POWER + 1, POWER_DOWN, 0);
	(void)this->Change8(REG_POWER + 1, POWER_SUSPEND | POWER_SUSPEND_PCI, 0);
	(void)this->Change8(REG_POWER + 1, 0, POWER_ON);
	if(!this->WaitFor(REG_POWER, POWER_ON << 8, 0, 1000))
	{
		Serial->Log("Wi-Fi: the MAC does not start, 0x%08x.", this->Read32(REG_POWER));
		return false;
	}

	//The pins and the clock.
	(void)this->Change8(REG_LED_SWITCH, 0, 0x01);
	(void)this->Change8(REG_SWITCHES, 0, 0x30);
	(void)this->Change8(0x025, 0x40, 0);
	(void)this->Change8(REG_PIN_INTERRUPT + 1, 0, 0x02);
	(void)this->Change8(0x063, 0, 0x02);
	(void)this->Change8(0x062, 0x02, 0);
	(void)this->Change8(REG_SYSTEM_INTERRUPTS, 0, 0x01);
	(void)this->Change8(REG_SYSTEM_INTERRUPTS + 2, 0, 0x02);
	(void)this->Change8(REG_CRYSTAL + 2, 0xFF, 0x82);
	(void)this->Change8(REG_ANALOG, 0, 0x40);

	(void)this->Write16(REG_CONTROL, 0);
	(void)this->Change16(REG_CONTROL, 0, CONTROL_TRANSFERS);
	if(this->Read32(REG_SYSTEM) & SYSTEM_BLUETOOTH)
	{
		(void)this->Change8(REG_REGULATOR_MODE, 0, 0x40);
	}
	return !this->bBroken;
}

void Chip::PowerOff(void)
{
	(void)this->Write8(REG_CONTROL, 0);
	(void)this->Write8(REG_PAUSE, 0xFF);
	(void)this->WaitFor(REG_SENDING, 0xFFFFFFFF, 0, 50);
	(void)this->Change8(REG_FUNCTIONS, FUNCTION_BASEBAND, 0);
	(void)this->Change8(REG_FUNCTIONS, FUNCTION_BASEBAND_ALL, 0);
	(void)this->Write8(REG_CONTROL, 0x03);
	(void)this->Change8(REG_CONTROL + 1, 0x02, 0);
	(void)this->Change8(REG_CLOCK_RESET, 0, 0x20);
	if(this->Read8(REG_PROGRAM) & PROGRAM_THERE)
	{
		this->ResetProcessor();
	}
	(void)this->Change8(REG_FUNCTIONS + 1, FUNCTION_PROCESSOR, 0);
	(void)this->Write8(REG_PROGRAM, 0);

	(void)this->Write8(REG_RADIO_POWER, 0);
	(void)this->Change8(REG_LED_SWITCH, 0x01, 0);
	(void)this->Change8(REG_PIN_INTERRUPT + 1, 0x02, 0);
	(void)this->Change8(REG_POWER + 2, 0, POWER_RELEASE);
	(void)this->Change8(REG_POWER + 1, 0, POWER_OFF);
	if(!this->WaitFor(REG_POWER, POWER_OFF << 8, 0, 50))
	{
		return;
	}
	(void)this->Change8(REG_ISOLATION, 0, ISOLATION_ANALOG);
	(void)this->Change8(REG_REGULATOR, 0x01, 0);
	(void)this->Change8(REG_POWER + 1, POWER_SUSPEND_PCI, POWER_SUSPEND);
	(void)this->Change8(REG_PIN_INTERRUPT + 2, 0, 0x01);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Chip::ResetProcessor(void)
{
	(void)this->Change8(REG_LOCK, 0x02, 0);
	(void)this->Change8(REG_LOCK + 1, 0x01, 0);
	(void)this->Change8(REG_FUNCTIONS + 1, FUNCTION_PROCESSOR, 0);
	(void)this->Change8(REG_LOCK, 0x02, 0);
	(void)this->Change8(REG_LOCK + 1, 0, 0x01);
	(void)this->Change8(REG_FUNCTIONS + 1, 0, FUNCTION_PROCESSOR);
}

//Sends the program once. Returns whether the chip says that it is complete.
bool Chip::SendFirmware(const byte *pData, uint uBytes)
{
	(void)this->Change8(REG_PROGRAM, 0, PROGRAM_GOOD); //Writing it clears it.
	for(uint uPage = 0; uPage * PROGRAM_PAGE < uBytes; uPage++)
	{
		const uint uStart = uPage * PROGRAM_PAGE;
		const uint uEnd = (uBytes - uStart < PROGRAM_PAGE) ? uBytes : uStart + PROGRAM_PAGE;
		(void)this->Change32(REG_PROGRAM, 0x00070000, uPage << 16);
		for(uint uAt = uStart; uAt < uEnd;)
		{
			const uint uLeft = uEnd - uAt;
			const uint uPart = (uLeft > PROGRAM_BLOCK) ? PROGRAM_BLOCK : (uLeft > 4) ? 4 : 1;
			if(!this->Request(TO_CHIP, PROGRAM_ADDRESS + uAt - uStart, const_cast<byte *>(pData + uAt), uPart))
			{
				return false;
			}
			uAt += uPart;
		}
	}
	return this->WaitFor(REG_PROGRAM, PROGRAM_GOOD, PROGRAM_GOOD, 250);
}

bool Chip::LoadFirmware(const byte *pFirmware, uint uBytes)
{
	if(uBytes <= PROGRAM_HEADER || uBytes > PROGRAM_MAX_BYTES || (pFirmware[0] | (pFirmware[1] << 8)) >> 4 != PROGRAM_SIGNATURE)
	{
		Serial->Log("Wi-Fi: this is not a program for the adapter.");
		return false;
	}
	this->uFirmwareVersion = pFirmware[4] | (pFirmware[5] << 8);
	if(this->Read8(REG_PROGRAM) & PROGRAM_THERE)
	{
		(void)this->Write8(REG_PROGRAM, 0);
		this->ResetProcessor();
	}
	(void)this->Change8(REG_PROGRAM, 0, PROGRAM_SENDING);
	(void)this->Change8(REG_PROGRAM + 2, PROGRAM_RESET, 0);
	bool bSent = false;
	for(uint uTry = 0; uTry < 3 && !bSent && !this->bBroken; uTry++)
	{
		bSent = this->SendFirmware(pFirmware + PROGRAM_HEADER, uBytes - PROGRAM_HEADER);
	}
	if(!bSent)
	{
		Serial->Log("Wi-Fi: the adapter does not accept its program, 0x%08x.", this->Read32(REG_PROGRAM));
		return false;
	}
	(void)this->Change8(REG_PROGRAM, PROGRAM_SENDING, 0);
	(void)this->Change32(REG_PROGRAM, PROGRAM_RUNS, PROGRAM_STARTED);
	this->ResetProcessor();
	if(!this->WaitFor(REG_PROGRAM, PROGRAM_RUNS, PROGRAM_RUNS, 500))
	{
		Serial->Log("Wi-Fi: the program of the adapter does not start, 0x%08x.", this->Read32(REG_PROGRAM));
		return false;
	}
	this->bFirmware = true;
	this->uBox = 0;
	return true;
}

//A message for the program of the chip, up to 7 bytes.
bool Chip::Tell(uint uCommand, const byte *pData, uint uBytes)
{
	if(!this->bFirmware || uBytes > 7)
	{
		return false;
	}
	for(uint uTry = 0; this->Read8(REG_BOXES_FULL) & (1 << this->uBox); uTry++)
	{
		if(uTry == 100 || this->bBroken)
		{
			Serial->Log("Wi-Fi: the program of the adapter does not take messages anymore.");
			return false;
		}
		Sleep(2);
	}
	byte Message[8];
	memset(Message, 0, sizeof(Message));
	Message[0] = uCommand;
	memcpy(Message + 1, pData, uBytes);
	uint uWords[2];
	memcpy(uWords, Message, sizeof(uWords));
	if(uBytes > 3)
	{
		(void)this->Write32(REG_BOX + 0x20 + this->uBox * 4, uWords[1]);
	}
	(void)this->Write32(REG_BOX + this->uBox * 4, uWords[0]); //This one starts it.
	this->uBox = (this->uBox + 1) % BOXES;
	return !this->bBroken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Chip::Matches(const CHIPTABLE *pTable) const
{
	const byte *pCondition = pTable->uConditions;
	pCondition += (*pCondition == CHIP_ELSE) ? 1 : 0;
	if(!*pCondition)
	{
		return true;
	}
	for(; *pCondition; pCondition++)
	{
		if(*pCondition == this->uCondition)
		{
			return true;
		}
	}
	return false;
}

//After a table that was used: the first that is not for its other cases.
const CHIPTABLE *Chip::NextTable(const CHIPTABLE *pTable) const
{
	const bool bUsed = this->Matches(pTable);
	pTable++;
	while(bUsed && pTable->uConditions[0] == CHIP_ELSE)
	{
		pTable++;
	}
	return pTable;
}

//The memory for frames is a chain of pages.
bool Chip::WritePageLink(uint uPage, uint uNext)
{
	(void)this->Write32(REG_PAGE_LINK, 0x40000000 | (uPage << 8) | uNext);
	for(uint uTry = 0; uTry < 20 && !this->bBroken; uTry++)
	{
		if(!(this->Read32(REG_PAGE_LINK) & 0xC0000000))
		{
			return true;
		}
	}
	return false;
}

//Shares out the memory of the chip, and says which pipe is for which frames.
bool Chip::StartMemory(void)
{
	bool bResult = true;
	for(uint uPage = 0; uPage < PAGES_ALL && bResult; uPage++)
	{
		//Those for beacons are a ring.
		bResult = this->WritePageLink(uPage, (uPage == PAGES_SEND) ? 0xFF : (uPage == PAGES_ALL - 1) ? PAGES_SEND + 1 : uPage + 1);
	}
	if(!bResult)
	{
		Serial->Log("Wi-Fi: the memory of the chip can not be used.");
		return false;
	}
	const uint uQueues = (this->uPipes >= 3) ? 3 : this->uPipes;
	const uint uEach = (PAGES_SEND - PAGES_PUBLIC) / uQueues;
	const uint uHigh = uEach + (PAGES_SEND - PAGES_PUBLIC) % uQueues;
	(void)this->Write8(REG_PAGES_NORMAL, (uQueues >= 2) ? uEach : 0);
	(void)this->Write32(REG_PAGES, 0x80000000 | (PAGES_PUBLIC << 16) | (((uQueues >= 3) ? uEach : 0) << 8) | uHigh);
	(void)this->Write8(REG_BOUNDARY_BEACON, PAGES_SEND + 1);
	(void)this->Write8(REG_BOUNDARY_MANAGEMENT, PAGES_SEND + 1);
	(void)this->Write8(REG_BOUNDARY_LOOP, PAGES_SEND + 1);
	(void)this->Write8(REG_BOUNDARY, PAGES_SEND + 1);
	(void)this->Write8(REG_SEND_CONTROL + 1, PAGES_SEND + 1);
	(void)this->Write8(REG_BOUNDARY_BEACON_1, PAGES_BEACON_1);
	(void)this->Write8(REG_BEACON_1 + 1, PAGES_BEACON_1);
	(void)this->Change8(REG_BEACON_1 + 2, 0, 0x02);
	(void)this->Write16(REG_QUEUES, (uQueues == 1) ? 0xFFF0 : (uQueues == 2) ? 0xFAF0 : 0xF5B0);
	(void)this->Write16(REG_BOUNDARY + 2, RECEIVE_BYTES - 1);
	(void)this->Change8(REG_SEND_CHECK, 0, 0x02); //Frames with a wrong header are dropped.
	return !this->bBroken;
}

void Chip::WriteAddress(uint uRegister, const byte *pAddress)
{
	(void)this->Write32(uRegister, pAddress[0] | (pAddress[1] << 8) | (pAddress[2] << 16) | ((uint)pAddress[3] << 24));
	(void)this->Write16(uRegister + 4, pAddress[4] | (pAddress[5] << 8));
}

void Chip::StartMac(const byte *pMac)
{
	(void)this->Write8(REG_REPORT_SIZE, 4);
	(void)this->Write32(REG_INTERRUPTS, 0);
	(void)this->Write32(REG_INTERRUPTS_MORE, 0);
	(void)this->Change8(REG_MODE, 0x0F, MODE_NO_LINK); //Also the part for a second access point.
	this->WriteAddress(REG_ADDRESS, pMac);

	(void)this->Write32(REG_GROUP_ADDRESSES, 0xFFFFFFFF); //All that are for groups: the network stack looks itself.
	(void)this->Write32(REG_GROUP_ADDRESSES + 4, 0xFFFFFFFF);
	(void)this->Write16(REG_FILTER_CONTROL, 0);
	(void)this->Write16(REG_FILTER_DATA, 0);
	(void)this->Write16(REG_FILTER_MANAGEMENT, 0x7F6A); //Not what only access points get.
	this->uFilter = FILTER_ALWAYS | FILTER_OUR_DATA | FILTER_OUR_BEACONS;
	(void)this->Write32(REG_FILTER, this->uFilter);
	(void)this->Write16(REG_REPEATS, 0x3030);

	(void)this->Write16(REG_GAP_ALL, 0x100A);
	(void)this->Write16(REG_GAP_MAC, 0x100A);
	(void)this->Write16(REG_GAP_CCK, 0x100A);
	(void)this->Write16(REG_GAP_OFDM, 0x100A);
	(void)this->Write32(REG_ACCESS_BE, 0x005EA42B);
	(void)this->Write32(REG_ACCESS_BK, 0x0000A44F);
	(void)this->Write32(REG_ACCESS_VI, 0x005EA324);
	(void)this->Write32(REG_ACCESS_VO, 0x002FA226);
	(void)this->Write8(REG_MICROSECOND, 80);
	(void)this->Write8(REG_MICROSECOND_ACCESS, 80);
	(void)this->Change8(REG_SEND_FLAGS, 0, 0x80);
	(void)this->Write8(REG_CONFIRM_TIME, 0x80);
}

//How frames are put together, for the USB and for the air.
void Chip::StartCollecting(void)
{
	(void)this->Change32(REG_SEND_CONTROL, 0xF0, 6 << 4);
	(void)this->Write8(REG_BEACON_1, 6 << 1);
	(void)this->Write16(REG_COLLECT, 0x1001);
	(void)this->Change8(REG_QUEUES, 0, QUEUES_COLLECT);

	(void)this->Write8(REG_BEACON, BEACON_NO_CLOCK);
	(void)this->Write8(REG_BEACON + 1, BEACON_NO_CLOCK);
	(void)this->Write16(REG_BEACON_TIMES, 0x6404);
	(void)this->Write8(REG_BEACON_EARLY, 0x05);
	(void)this->Write8(REG_BEACON_DMA, 0x02);
	(void)this->Write16(REG_BEACON_CONFIG, 0x660F);

	(void)this->Write8(0xF050, 0x01);
	(void)this->Write16(REG_RECEIVE_STATUS, 0x7400);
	(void)this->Write8(REG_RECEIVE_STATUS + 1, 0xF5);
	(void)this->Write8(REG_GROUP_TIME, 0x5E);
	(void)this->Write32(REG_GROUP_BYTES, 0x8000FFFF);
	(void)this->Write8(REG_MICROSECOND, 80);
	(void)this->Write8(REG_MICROSECOND_ACCESS, 80);
	const bool bHighSpeed = !(this->Read8(REG_USB_SPEED) & 0x30);
	(void)this->Change8(REG_BURST, 0x30, 0x0E | (bHighSpeed ? 0x10 : 0x20));
	(void)this->Change8(REG_GROUP_SINGLE, 0, 0x80);
	(void)this->Write8(REG_LARGEST, 0x18);
	(void)this->Write8(REG_WAIT_POINT, 0);
	(void)this->Write16(REG_GROUP_COUNT, 0x1F1F);
	(void)this->Write8(REG_SEND_FLAGS, 0x80);
	(void)this->Write32(REG_FAST_ACCESS, 0x03087777);
	(void)this->Change8(REG_LOCK, 0, 0x60);
	(void)this->Write32(REG_RATES_5, 0x00000010);
	(void)this->Write32(REG_RATES_5 + 4, 0xFFFFF000);
	(void)this->Write32(REG_RATES_5 + 8, 0x00000010);
	(void)this->Write32(REG_RATES_5 + 12, 0x003FF000);
	(void)this->Write32(REG_RATES_2, 0x00000015);
	(void)this->Write32(REG_RATES_2 + 4, 0x003FF000);
	(void)this->Write32(REG_RATES_2 + 8, 0x00000015);
	(void)this->Write32(REG_RATES_2 + 12, 0xFFCFF000);
	(void)this->Change8(REG_CONTROL, 0, CONTROL_RADIO);
}

void Chip::StartBaseband(void)
{
	(void)this->Change8(REG_FUNCTIONS, 0, FUNCTION_USB);
	(void)this->Change8(REG_FUNCTIONS, 0, FUNCTION_BASEBAND | FUNCTION_BASEBAND_ALL);
	(void)this->Write8(REG_RADIO_POWER, RADIO_POWER_ON);
	(void)this->Write8(REG_RADIO_POWER_B, RADIO_POWER_ON);
	for(const CHIPTABLE *pTable = gBasebandTable; pTable->pValues; pTable = this->NextTable(pTable))
	{
		for(uint uEntry = 0; uEntry < pTable->uCount && this->Matches(pTable); uEntry++)
		{
			(void)this->Write32(pTable->pRegisters[uEntry], pTable->pValues[uEntry]);
		}
	}
	for(const CHIPTABLE *pTable = gGainTable; pTable->pValues; pTable = this->NextTable(pTable))
	{
		for(uint uEntry = 0; uEntry < pTable->uCount && this->Matches(pTable); uEntry++)
		{
			(void)this->Write32(BB_GAIN, pTable->pValues[uEntry]);
		}
	}
	(void)this->Write32(BB_FIRST_GAIN, 0x22);
	(void)this->Write32(BB_FIRST_GAIN, 0x20);
	const uint uCrystal = this->MemoryValue(MEMORY_CRYSTAL, 0x20) & 0x3F;
	(void)this->Change32(REG_CRYSTAL, 0x00FFF000, (uCrystal | (uCrystal << 6)) << 12);
}

void Chip::StartRadio(void)
{
	for(const CHIPTABLE *pTable = gRadioTable; pTable->pValues; pTable = this->NextTable(pTable))
	{
		for(uint uEntry = 0; uEntry < pTable->uCount && this->Matches(pTable); uEntry++)
		{
			if(pTable->pRegisters[uEntry] > RADIO_WAIT)
			{
				Pause(pTable->pValues[uEntry]);
				continue;
			}
			(void)this->WriteRadio(pTable->pRegisters[uEntry], pTable->pValues[uEntry]);
		}
	}
}

void Chip::FinishStart(void)
{
	(void)this->Write32(REG_KEYS, KEYS_FORGET);
	(void)this->Write16(REG_ENCRYPTION, 0); //WifiStation does it.
	(void)this->Write8(REG_LED, 0x82);
	(void)this->Change32(BB_ANTENNA, 0, 0x2000);
	(void)this->Write8(REG_SEQUENCES, 0xFF); //The chip numbers the frames.
	(void)this->Write32(REG_BLOCK_ANSWER, 0x0201FFFF);
	(void)this->Write8(REG_RESERVED_TIME, 0);
	(void)this->Change8(REG_PINS, 0x20, 0);
	for(uint uTry = 0; uTry < 8; uTry++) //Each time that a frame is sent again, it is one rate slower.
	{
		(void)this->Write8(REG_FALLBACK + uTry, uTry + 1);
		(void)this->Write8(REG_FALLBACK_ANSWERS + uTry, uTry + 1);
	}
	(void)this->Change8(REG_QUEUE_CONTROL, 0x08, 0);
	(void)this->Write8(REG_EARLY + 3, 0x01);
	(void)this->Write8(0x070, 0);
	(void)this->Write8(0x03E, 0);
	(void)this->Write8(REG_USB_POWER, 0);
	(void)this->Write8(REG_PAUSE, 0); //If it kept its power, PowerOff() has left something there.
}

//The first channel is 1.
bool Chip::Start(const byte *pMac, const byte *pFirmware, uint uBytes)
{
	if(this->IsOn())
	{
		Serial->Log("Wi-Fi: the chip was running already.");
		this->PowerOff();
	}
	if(!this->PowerOn() || !this->LoadFirmware(pFirmware, uBytes))
	{
		return false;
	}
	for(uint uEntry = 0; uEntry < gMacTableCount; uEntry++)
	{
		(void)this->Write8(gMacTable[uEntry].uRegister, gMacTable[uEntry].uValue);
	}
	if(!this->StartMemory())
	{
		return false;
	}
	this->StartMac(pMac);
	this->StartCollecting();
	this->StartBaseband();
	this->StartRadio();
	this->uChannel = 0;
	(void)this->SetChannel(1);
	this->FinishStart();
	this->SetLed(true); //It has power and a driver. Blink() goes on from here.
	this->bLight = true;
	this->uBlinked = GetTickCount();
	Serial->Log("Wi-Fi: the chip runs, with version %u of its program, 0x%08x 0x%05x.", this->uFirmwareVersion, this->Read32(REG_PROGRAM),
		this->ReadRadio(RADIO_CHANNEL));
	return !this->bBroken;
}

void Chip::Stop(void)
{
	if(!this->pUsb->bGone)
	{
		this->SetLed(false);
		this->PowerOff();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The rates that it answers with, at most the one that it was asked with.
void Chip::SetBasicRates(uint uRates)
{
	(void)this->Change32(REG_BASIC_RATES, 0xFFFFF, uRates);
}

void Chip::SetBand(bool b5Ghz)
{
	if(!b5Ghz)
	{
		(void)this->Change32(BB_CONTROL, 0, BB_CCK | BB_OFDM);
		(void)this->Change32(BB_SWITCHES, 0xF000, 0x7000);
		(void)this->Change32(BB_SWITCHES, 0x00F0, 0x0070);
		if(this->bReceiver2)
		{
			(void)this->Change32(BB_SWITCHES_INVERT, 0, 0x00100000);
			(void)this->Change32(BB_SWITCHES_INVERT, 0x00400000, 0);
			(void)this->Change32(BB_SWITCHES, 0x0005, 0x0002);
			(void)this->Change32(BB_SWITCHES, 0x0500, 0x0200);
		}
	}
	else{
		(void)this->Change32(BB_SWITCHES, 0xF000, 0x5000);
		(void)this->Change32(BB_SWITCHES, 0x00F0, 0x0040);
	}
	if(b5Ghz == this->bReceiver2) //The other amplifier for receiving is not used.
	{
		(void)this->Change32(BB_SWITCHES_INVERT, 0x00100000, 0);
		(void)this->Change32(BB_SWITCHES_INVERT, 0x00400000, 0);
		(void)this->Change32(BB_SWITCHES, 0, 0x0007);
		(void)this->Change32(BB_SWITCHES, 0, 0x0700);
	}
	if(b5Ghz)
	{
		(void)this->Write8(REG_5GHZ, 0x80);
		uint uTries = 0;
		while((this->Read16(REG_QUEUE_EMPTY) & 0x30) != 0x30 && uTries < 100 && !this->bBroken)
		{
			uTries++;
		}
		(void)this->Change32(BB_CONTROL, BB_CCK, BB_OFDM);
		(void)this->Change32(BB_SEND_SCALE, 0x0F00, 0x0100);
		(void)this->Change32(BB_SEND_PATH, 0xF0, 0);
		(void)this->Change32(BB_CCK_PATH, 0, 0x0F000000);
	}
	else{
		(void)this->Change32(BB_SEND_SCALE, 0x0F00, 0);
		(void)this->Change32(BB_SEND_PATH, 0xF0, 0x10);
		(void)this->Change32(BB_CCK_PATH, 0x0F000000, 0x01000000);
	}
	this->SetBasicRates(b5Ghz ? RATES_ANSWER_5GHZ : RATES_BASIC_2GHZ);
	if(!b5Ghz)
	{
		(void)this->Write8(REG_5GHZ, 0);
	}

	static const ushort uScales[4] = { 0x200, 0x16A, 0x101, 0x0B6 }; //0, -3, -6 and -9 dB.
	const uint uSwing = this->MemoryValue(b5Ghz ? MEMORY_SWING_5GHZ : MEMORY_SWING_2GHZ, 0);
	(void)this->Change32(BB_SEND_SCALE, 0xFFE00000, (uint)uScales[uSwing & 3] << 21);
	(void)this->Change32(BB_SEND_SCALE_B, 0xFFE00000, (uint)uScales[(uSwing >> 2) & 3] << 21);
}

//The same power for 4 rates. More than the most is the most, and so is less than nothing: that is not written in a good adapter.
static uint FourTimes(int iPower)
{
	const uint uPower = (byte)iPower;
	return ((uPower < MAX_POWER) ? uPower : MAX_POWER) * 0x01010101u;
}

//How strong the signal is, for each rate. The factory has measured it for groups of channels.
void Chip::SetPower(void)
{
	static const byte uGroups2[5] = { 2, 5, 8, 11, 14 };	//The last channel of each.
	static const byte uGroups5[14] = { 42, 48, 58, 64, 106, 114, 122, 130, 138, 144, 155, 161, 171, 177 };
	const bool b5Ghz = Is5Ghz(this->uChannel);
	const byte *pGroups = b5Ghz ? uGroups5 : uGroups2;
	const uint uGroups = b5Ghz ? sizeof(uGroups5) : sizeof(uGroups2);
	uint uGroup = 0;
	while(uGroup + 1 < uGroups && this->uChannel > pGroups[uGroup])
	{
		uGroup++;
	}
	const int iBase = b5Ghz ? this->MemoryValue(MEMORY_POWER_5GHZ + uGroup, DEFAULT_POWER_5GHZ) : this->MemoryValue(MEMORY_POWER_2GHZ + uGroup, DEFAULT_POWER_2GHZ);
	const uint uMore = this->Memory[b5Ghz ? MEMORY_POWER_5GHZ_MORE : MEMORY_POWER_2GHZ_MORE];
	const uint uOfdm = FourTimes(iBase + Signed4(uMore));
	const uint uFast = FourTimes(iBase + Signed4(uMore >> 4));
	if(!b5Ghz)
	{
		(void)this->Write32(BB_POWER_CCK, FourTimes(this->MemoryValue(MEMORY_POWER_CCK + uGroup, DEFAULT_POWER_2GHZ)));
	}
	(void)this->Write32(BB_POWER_OFDM_LOW, uOfdm);
	(void)this->Write32(BB_POWER_OFDM_HIGH, uOfdm);
	(void)this->Write32(BB_POWER_N_LOW, uFast);
	(void)this->Write32(BB_POWER_N_HIGH, uFast);
	(void)this->Write32(BB_POWER_AC_LOW, b5Ghz ? uFast : 0);
	(void)this->Write32(BB_POWER_AC_MIDDLE, b5Ghz ? uFast : 0);
	(void)this->Write32(BB_POWER_AC_HIGH, b5Ghz ? uFast & 0xFFFF : 0);

	int iPower = uFast & 0xFF;
	uint uTraining = 0;
	for(uint uStep = 0; uStep < 3; uStep++)
	{
		iPower -= 10 - uStep * 2;
		iPower = (iPower < 2) ? 2 : iPower;
		uTraining |= iPower << (uStep * 8);
	}
	(void)this->Change32(BB_POWER_TRAINING, 0x00FFFFFF, uTraining);
}

//All channels are 20 MHz wide.
bool Chip::SetChannel(uint uNew)
{
	const uint uOld = this->uChannel;
	this->uChannel = uNew;
	if(!uOld || Is5Ghz(uOld) != Is5Ghz(uNew))
	{
		this->SetBand(Is5Ghz(uNew));
	}
	const uint uFrequency = (uNew < 36) ? 0x12D40000 : (uNew <= 48) ? 0x09280000 : (uNew <= 64) ? 0x08A60000 : (uNew <= 116) ? 0x08A40000 : 0x08240000;
	const uint uPart = (uNew < 36) ? 0 : (uNew <= 64) ? 0x10100 : (uNew <= 140) ? 0x30100 : 0x50100;
	(void)this->Change32(BB_FREQUENCY, 0x1FFE0000, uFrequency);
	(void)this->ChangeRadio(RADIO_CHANNEL, 0x70300, uPart);
	(void)this->ChangeRadio(RADIO_CHANNEL, 0x000FF, uNew);

	(void)this->Change16(REG_PROTOCOL, 0x180, 0);
	(void)this->Write8(REG_SIDE_CHANNELS, 0);
	(void)this->Change32(BB_WIDTH, 0x003003C3, 0x00300200);
	(void)this->Change32(BB_BUFFER_CLOCK, 0x40000000, 0);
	(void)this->Change32(BB_WIDTH_LIMIT, 0x03C00000, 0x02000000);
	(void)this->ChangeRadio(RADIO_CHANNEL, 0xC00, 0xC00);
	this->SetPower();
	if(this->bBroken)
	{
		this->uChannel = 0;
	}
	return !this->bBroken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Chip::SetLed(bool bOn)
{
	if(!this->bOtherLed)
	{
		(void)this->Write8(REG_LED, LED_OWN | (bOn ? 0 : LED_OFF));
	}
	else if(bOn)
	{
		(void)this->Change8(REG_LED, 0x0F, 0x60);
	}
	else{
		(void)this->Change8(REG_LED, 0x6F, LED_OFF);
		(void)this->Change8(REG_PINS_MODE, 0x01, 0);
	}
}

//An adapter without a light looks as if it had no power, so the light says that the driver runs. With a connection it stays on, see Join().
void Chip::Blink(uint uNow)
{
	if(this->Link.bJoined || uNow - this->uBlinked < BLINK_TIME)
	{
		return;
	}
	this->uBlinked = uNow;
	this->bLight = !this->bLight;
	this->SetLed(this->bLight);
}

//The access point has accepted this system.
void Chip::Join(const WIFILINK *pNew)
{
	(void)this->Change8(REG_MODE, 3, MODE_STATION);
	(void)this->Write16(REG_NUMBER, 0xC000 | pNew->uNumber);
	this->WriteAddress(REG_ACCESS_POINT, pNew->uAddress);
	(void)this->Write16(REG_BEACON_INTERVAL, pNew->uBeaconTime);
	(void)this->Write16(REG_FILTER_CONTROL, 0x0100);
	(void)this->Write16(REG_FILTER_DATA, 0xFFFF);
	(void)this->Write8(REG_PAUSE, 0);
	(void)this->Write8(REG_CLOCK_RESET, 0x01);
	(void)this->Change8(REG_BEACON, BEACON_NO_CLOCK, 0);

	const uint uSlot = (pNew->bShortSlot || Is5Ghz(pNew->uChannel)) ? SLOT_SHORT : SLOT_LONG;
	const uint uGap = Is5Ghz(pNew->uChannel) ? GAP_5GHZ : GAP_2GHZ;
	(void)this->Write8(REG_SLOT, uSlot);
	(void)this->Write32(REG_ACCESS_BE, ACCESS_BE | (3 * uSlot + uGap));
	(void)this->Write8(REG_ACCESS_BK, 7 * uSlot + uGap);
	(void)this->Write8(REG_ACCESS_VI, 2 * uSlot + uGap);
	(void)this->Write8(REG_ACCESS_VO, 2 * uSlot + uGap);

	const byte uMessage[3] = { 1, 0, 0 }; //Connected, with the number 0 of WriteHeader().
	(void)this->Tell(COMMAND_CONNECTED, uMessage, sizeof(uMessage));
	this->SetLed(true);
	this->uTemperature = this->Memory[MEMORY_TEMPERATURE];
	this->bMeasuring = this->bCalibrating = false;
	this->uCalibrated = GetTickCount();
}

void Chip::Leave(void)
{
	(void)this->Change8(REG_MODE, 3, MODE_NO_LINK);
	(void)this->Change8(REG_BEACON, 0, BEACON_NO_CLOCK);
	(void)this->Write8(REG_CLOCK_RESET, 0x01);
	(void)this->Write16(REG_FILTER_DATA, 0);
	(void)this->Write16(REG_FILTER_CONTROL, 0);
	(void)this->Write32(REG_ACCESS_VO, 0x002F3217);
	(void)this->Write32(REG_ACCESS_VI, 0x005E4317);
	(void)this->Write32(REG_ACCESS_BE, 0x00105320);
	(void)this->Write32(REG_ACCESS_BK, 0x0000A444);
	if(this->Link.bJoined)
	{
		const byte uMessage[3] = { 0, 0, 0 };
		(void)this->Tell(COMMAND_CONNECTED, uMessage, sizeof(uMessage));
		this->SetLed(false);
	}
}

bool Chip::SetLink(const WIFILINK *pNew)
{
	const WIFILINK Old = this->Link;
	const bool bOld = Old.bJoining || Old.bJoined;
	const bool bNew = pNew->bJoining || pNew->bJoined;
	const bool bSame = bOld && bNew && memcmp(Old.uAddress, pNew->uAddress, sizeof(Old.uAddress)) == 0;
	if(bOld && !bSame)
	{
		this->Leave();
	}

	const uint uNewFilter = (this->uFilter & ~FILTER_OUR_BEACONS) | (pNew->bScan ? 0 : FILTER_OUR_BEACONS);
	if(uNewFilter != this->uFilter)
	{
		this->uFilter = uNewFilter;
		(void)this->Write32(REG_FILTER, uNewFilter);
	}
	if(bNew && !bSame) //Its first message about the keys can come right after its answer, so it has to be received from now on.
	{
		this->WriteAddress(REG_ACCESS_POINT, pNew->uAddress);
		(void)this->Write16(REG_FILTER_DATA, 0xFFFF);
		(void)this->Write8(REG_PAUSE, 0);
	}
	if(pNew->bJoined && !(bSame && Old.bJoined && Old.uNumber == pNew->uNumber))
	{
		this->Join(pNew);
	}
	else if(pNew->bJoined && pNew->bShortSlot != Old.bShortSlot && !Is5Ghz(pNew->uChannel))
	{
		(void)this->Write8(REG_SLOT, pNew->bShortSlot ? SLOT_SHORT : SLOT_LONG);
		(void)this->Write8(REG_ACCESS_BE, 3 * (pNew->bShortSlot ? SLOT_SHORT : SLOT_LONG) + GAP_2GHZ);
	}
	if(bNew && !pNew->bScan) //SetBand() has changed them, if there was a search.
	{
		(void)this->Change32(REG_PROTOCOL, PROTOCOL_SHORT_PREAMBLE, pNew->bShortPreamble ? PROTOCOL_SHORT_PREAMBLE : 0);
		const uint uAnswers = Is5Ghz(pNew->uChannel) ? RATES_ANSWER_5GHZ : RATES_ANSWER_2GHZ;
		const uint uRates = (pNew->uBasicRates & uAnswers) ? pNew->uBasicRates & uAnswers : uAnswers;
		this->SetBasicRates(uRates);
		uint uHighest = 0;
		for(uint uRate = 0; uRate < CHIP_RATES; uRate++)
		{
			uHighest = (uRates & RATES_ASK & (1u << uRate)) ? uRate : uHighest;
		}
		(void)this->Write8(REG_ANSWER_RATE, uHighest);
	}
	this->Link = *pNew;
	return !this->bBroken;
}

//It measures its temperature, and 2 seconds later the result is there. When it changed, the program of the chip calibrates the radio.
void Chip::Calibrate(uint uNow)
{
	if(!this->Link.bJoined || this->Link.bScan || uNow - this->uCalibrated < CALIBRATE_TIME)
	{
		return;
	}
	this->uCalibrated = uNow;
	if(!this->bMeasuring)
	{
		this->bMeasuring = this->WriteRadio(RADIO_TEMPERATURE, 0x30000);
		return;
	}
	this->bMeasuring = false;
	const uint uNew = (this->ReadRadio(RADIO_TEMPERATURE) & 0x0FC00) >> 10;
	if(!uNew || this->bBroken)
	{
		return;
	}
	const uint uDifference = (uNew > this->uTemperature) ? uNew - this->uTemperature : this->uTemperature - uNew;
	if(this->uTemperature == 0xFF)
	{
		this->uTemperature = uNew;
	}
	else if(uDifference > CALIBRATE_DIFFERENCE)
	{
		const byte uMessage[3] = { (byte)this->uChannel, (byte)(Is5Ghz(this->uChannel) ? 0x21 : 0x11),
			(byte)((this->bAmplifier5 ? 1 : 0) | (this->bReceiver5 ? 2 : 0)) };
		Serial->Log("Wi-Fi: the radio is calibrated, its temperature went from %u to %u.", this->uTemperature, uNew);
		(void)this->Tell(COMMAND_CALIBRATE, uMessage, sizeof(uMessage));
		this->uTemperature = uNew;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where frames wait, and the kinds of rates that the chip knows.
#define QUEUE_DATA				0x00
#define QUEUE_MANAGEMENT		0x12
#define RATES_11BG				6
#define RATES_11G				7
#define NUMBER_ALL				1			//For frames to everybody. The access point has 0.
#define RATE_11MBIT				3
#define RATE_6MBIT				4

#define REPEAT_COUNT			12

static uint RateIndex(uint uRate)
{
	const uint uBit = WifiStation::RateBit(uRate);
	uint uIndex = 0;
	while(uBit > (1u << uIndex))
	{
		uIndex++;
	}
	return uIndex;
}

void Chip::WriteHeader(byte *pOut, const byte *pFrame, uint uBytes, uint uRate) const
{
	uint uWords[CHIP_HEADER_BYTES / 4];
	memset(uWords, 0, sizeof(uWords));
	const uint uIndex = RateIndex(uRate);
	const bool bGroup = (pFrame[4] & 1) != 0;
	const bool bData = (pFrame[0] & 0x0C) == 0x08;
	const bool b5Ghz = Is5Ghz(this->uChannel);

	uWords[0] = uBytes | (CHIP_HEADER_BYTES << 16) | 0x8C000000 | (bGroup ? 0x01000000 : 0); //The first and last part, and it belongs to the chip now.
	uWords[1] = (bGroup ? NUMBER_ALL : 0) | (((bData && !bGroup) ? QUEUE_DATA : QUEUE_MANAGEMENT) << 8) | ((b5Ghz ? RATES_11G : RATES_11BG) << 16);
	uWords[3] = 0x00000100;				//The rate is from here, not from the program of the chip.
	uWords[4] = uIndex | (0x1F << 8);	//And it can go down to the lowest.
	if(!bGroup)
	{
		uWords[4] |= 0x00020000 | (REPEAT_COUNT << 18);
	}
	if(bData && !bGroup)
	{
		uWords[2] = 0x00010000;			//Not together with others.
		if(uIndex > 0 && uIndex <= RATE_11MBIT && this->Link.bShortPreamble)
		{
			uWords[5] |= 0x10;
		}
		if(this->Link.bProtect && !b5Ghz && uIndex >= RATE_6MBIT)
		{
			//A short frame to itself first, at a rate that the old devices understand: it says how long the air is used.
			uint uAsk = RATE_11MBIT;
			while(uAsk > 0 && !(this->Link.uBasicRates & (1u << uAsk)))
			{
				uAsk--;
			}
			uWords[3] |= 0x00000800;
			uWords[4] |= (0xF << 13) | (uAsk << 24);
			uWords[5] |= (uAsk > 0 && this->Link.bShortPreamble) ? 0x1000 : 0;
		}
	}
	uWords[8] = 0x00008000;				//The chip numbers the frame.

	uint uSum = 0;
	for(uint uWord = 0; uWord < 8; uWord++)
	{
		uSum ^= (uWords[uWord] & 0xFFFF) ^ (uWords[uWord] >> 16);
	}
	uWords[7] = uSum;
	memcpy(pOut, uWords, sizeof(uWords));
}

void Chip::ReadHeader(const byte *pData, uint uLength, CHIPRECEIVED *pOut) const
{
	uint uWords[CHIP_RECEIVED_BYTES / 4];
	memcpy(uWords, pData, sizeof(uWords));
	const uint uReport = ((uWords[0] >> 16) & 15) * 8;
	pOut->uBytes = uWords[0] & 0x3FFF;
	pOut->uOffset = uReport + ((uWords[0] >> 24) & 3);
	pOut->bReport = (uWords[2] & 0x10000000) != 0;
	pOut->bDamaged = (uWords[0] & 0xC000) != 0;
	pOut->iSignal = 0;
	const byte *pRadio = pData + CHIP_RECEIVED_BYTES;
	if(!(uWords[0] & 0x04000000) || uReport < 28 || uLength < CHIP_RECEIVED_BYTES + uReport)
	{
		return;
	}
	if((uWords[3] & 0x7F) > RATE_11MBIT)
	{
		pOut->iSignal = (int)(pRadio[4] >> 1) - 110;
		return;
	}
	static const signed char iGains[8] = { 21, 5, -11, 0, -24, -32, 0, 0 };
	pOut->iSignal = iGains[pRadio[5] >> 5] - 6 - 2 * (pRadio[5] & 0x1F);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
