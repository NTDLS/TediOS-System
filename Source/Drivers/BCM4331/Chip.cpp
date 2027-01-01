////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _CHIP_CPP_
#define _CHIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Chip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//PCI configuration: which core, and which wrapper, the card shows.
#define PCI_CORE_WINDOW			0x80
#define PCI_WRAPPER_WINDOW		0xAC
#define PCI_INTERRUPT_CORES		0x94
#define WIFI_CORE_NUMBER_BIT	0x02		//The core for Wi-Fi is the second in the table.

#define REGISTER_PAGE			0x1000
#define REGISTER_PAGES			4
#define WRAPPER					0x1000		//Where the wrapper is in the registers.

#define CORES_BASE				0x18000000	//The first core, which knows where the table of them is.
#define CHIP_ID					0x0000
#define CHIP_TABLE				0x00FC
#define TABLE_WORDS				1024
#define CORE_WIFI				0x812

#define ENTRY_VALID				0x00000001
#define ENTRY_KIND				0x0000000E
#define ENTRY_CORE				0x00000000
#define ENTRY_END				0x0000000E
#define ENTRY_ADDRESS_MASK		0x00000006
#define ENTRY_ADDRESS			0x00000004
#define ADDRESS_64				0x00000008
#define ADDRESS_SIZE			0x00000030	//All set: the size is in the next word.
#define ADDRESS_TYPE			0x000000C0
#define ADDRESS_CORE			0x00000000
#define ADDRESS_WRAPPER			0x00000080	//This bit is set for both kinds of wrappers.
#define ADDRESS_PORT			0x00000F00

//In the wrapper.
//More of the first core.
#define CHIP_CONTROL			0x0028
#define CHIP_STATE				0x002C
#define OTP_LAYOUT				0x001C
#define SPROM_CONTROL			0x0190
#define SPROM_AT				0x0800
#define SPROM_MAX_WORDS			230
#define STATE_SPROM				0x00000002
#define AMPLIFIERS_ON			0x00000010
#define AMPLIFIERS_ON_GPIO		0x00000080
#define AMPLIFIERS_ON_2			0x00001000

#define CONTROL_MAC_PHY_CLOCK	0x0010
#define MAC_GPIO_MASK			0x049E

#define WRAPPER_CONTROL			0x0408
#define WRAPPER_STATE			0x0500
#define WRAPPER_RESET			0x0800
#define WRAPPER_RESET_STATE		0x0804
#define CONTROL_CLOCK			0x0001
#define CONTROL_FORCE_CLOCK		0x0002
#define CONTROL_PHY_CLOCK		0x0004
#define CONTROL_PHY_RESET		0x0008
#define CONTROL_PHY_20MHZ		0x0040
#define CONTROL_2GHZ			0x2000

//In the core for Wi-Fi.
#define MAC_CONTROL				0x0120
#define MAC_IRQ_REASON			0x0128
#define MEMORY_CONTROL			0x0160
#define MEMORY_DATA				0x0164
#define MEMORY_DATA_HIGH		0x0166
#define CLOCK_CONTROL			0x01E0
#define RADIO_CONTROL			0x03D8
#define RADIO_DATA				0x03DA
#define PHY_VERSION				0x03E0

#define CLOCK_FORCE_FAST		0x00000002
#define CLOCK_PLL_REQUEST		0x00000300
#define CLOCK_HAVE_FAST			0x00020000
#define CLOCK_PLL_STATE			0x03000000

#define MAC_RUN					0x00000002
#define MAC_JUMP_START			0x00000004
#define MAC_MEMORY				0x00000100
#define MAC_REGISTERS			0x00000400
#define MAC_INFRASTRUCTURE		0x00020000
#define MAC_2GHZ				0x80000000u
#define IRQ_SUSPENDED			0x00000001

//The memories of the core.
#define MEMORY_CODE				0x01000000	//Counts up after each word.
#define MEMORY_SHARED			0x00010000
#define MEMORY_SCRATCH			0x00020000

#define FILE_HEADER				8			//Of a file of b43.
#define VALUE_32_BITS			0x8000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint BigEndian(const byte *pAt)
{
	return ((uint)pAt[0] << 24) | ((uint)pAt[1] << 16) | ((uint)pAt[2] << 8) | pAt[3];
}

uint Chip::Read(uint uRegister)
{
	return *(volatile uint *)(this->pRegisters + uRegister);
}

ushort Chip::Read16(uint uRegister)
{
	return *(volatile ushort *)(this->pRegisters + uRegister);
}

void Chip::Write(uint uRegister, uint uValue)
{
	*(volatile uint *)(this->pRegisters + uRegister) = uValue;
}

void Chip::Write16(uint uRegister, ushort uValue)
{
	*(volatile ushort *)(this->pRegisters + uRegister) = uValue;
}

uint Chip::ReadWrapper(uint uRegister)
{
	return this->Read(WRAPPER + uRegister);
}

//Reading it back makes sure that it has arrived.
void Chip::WriteWrapper(uint uRegister, uint uValue)
{
	this->Write(WRAPPER + uRegister, uValue);
	(void)this->ReadWrapper(uRegister);
}

void Chip::Select(uint uAt, uint uItsWrapper)
{
	PCI::Write(&this->Pci, PCI_CORE_WINDOW, uAt);
	if(uItsWrapper)
	{
		PCI::Write(&this->Pci, PCI_WRAPPER_WINDOW, uItsWrapper);
	}
}

void Chip::Pause(uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart < uMicroseconds);
}

//Until the bits of the mask have this value. False if that takes too long.
bool Chip::Wait(uint uRegister, uint uMask, uint uValue, uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while((this->Read(uRegister) & uMask) != uValue)
	{
		if(GetMicroseconds() - uStart > uMicroseconds)
		{
			return false;
		}
		this->Pause(10);
	}
	return true;
}

//Reads the table of the cores, logs them, and takes the one for Wi-Fi.
bool Chip::FindCores(void)
{
	this->Select(CORES_BASE, 0);
	const uint uChip = this->Read(CHIP_ID);
	const uint uTable = this->Read(CHIP_TABLE);
	Serial->Log("Wi-Fi: chip %x revision %u.", uChip & 0xFFFF, (uChip >> 16) & 0x0F);

	this->Select(uTable, 0);
	uint uId = 0, uRevision = 0, uAt = 0, uItsWrapper = 0;
	for(uint uWord = 0; uWord <= TABLE_WORDS; uWord++)
	{
		const uint uEntry = (uWord < TABLE_WORDS) ? this->Read(uWord * 4) : ENTRY_END | ENTRY_VALID;
		if(!(uEntry & ENTRY_VALID))
		{
			continue;
		}
		const bool bEnd = (uEntry & ENTRY_KIND) == ENTRY_END;
		if(bEnd || (uEntry & ENTRY_KIND) == ENTRY_CORE)
		{
			if(uId)
			{
				Serial->Log("Wi-Fi: core %x revision %u at %x, wrapper %x.", uId, uRevision, uAt, uItsWrapper);
				if(uId == CORE_WIFI)
				{
					this->uCore = uAt;
					this->uWrapper = uItsWrapper;
					this->uCoreRevision = uRevision;
				}
			}
			if(bEnd)
			{
				break;
			}
			uId = (uEntry >> 8) & 0xFFF;
			uRevision = this->Read(++uWord * 4) >> 24;
			uAt = uItsWrapper = 0;
		}
		else if((uEntry & ENTRY_ADDRESS_MASK) == ENTRY_ADDRESS)
		{
			if(uEntry & ADDRESS_64)
			{
				uWord++;
			}
			if((uEntry & ADDRESS_SIZE) == ADDRESS_SIZE && (this->Read(++uWord * 4) & ADDRESS_64))
			{
				uWord++;
			}
			if((uEntry & ADDRESS_TYPE) == ADDRESS_CORE && !(uEntry & ADDRESS_PORT) && !uAt)
			{
				uAt = uEntry & 0xFFFFF000;
			}
			else if((uEntry & ADDRESS_WRAPPER) && !uItsWrapper)
			{
				uItsWrapper = uEntry & 0xFFFFF000;
			}
		}
	}
	return this->uCore && this->uWrapper;
}

bool Chip::Open(const PCIDEVICE *pPci)
{
	this->Pci = *pPci;
	this->uCore = this->uWrapper = 0;
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	if(!uAddress)
	{
		return false;
	}
	for(uint uPage = 0; uPage < REGISTER_PAGES; uPage++)
	{
		if(!Paging_MapRegisters(uAddress + uPage * REGISTER_PAGE))
		{
			return false;
		}
	}
	this->pRegisters = (volatile byte *)RegistersToPointer(uAddress);
	if(!this->FindCores())
	{
		return false;
	}
	this->ReadCalibration();
	return true;
}

//Holds the core in reset, with its clock off.
void Chip::Disable(void)
{
	if(this->ReadWrapper(WRAPPER_RESET) & 1)
	{
		return;
	}
	const ui64 uStart = GetMicroseconds();
	while(this->ReadWrapper(WRAPPER_RESET_STATE) && GetMicroseconds() - uStart < 300000);
	this->WriteWrapper(WRAPPER_RESET, 1);
	this->Pause(1);
	this->WriteWrapper(WRAPPER_CONTROL, 0);
	this->Pause(10);
}

uint Chip::ReadCommon(uint uRegister)
{
	this->Select(CORES_BASE, 0);
	const uint uValue = this->Read(uRegister);
	this->Select(this->uCore, 0);
	return uValue;
}

void Chip::WriteCommon(uint uRegister, uint uValue)
{
	this->Select(CORES_BASE, 0);
	this->Write(uRegister, uValue);
	(void)this->Read(uRegister);
	this->Select(this->uCore, 0);
}

//The chip shares these lines with the memory for its calibration values: the amplifiers of the card need them otherwise.
void Chip::SetAmplifierLines(bool bOn)
{
	const uint uPackage = (this->ReadCommon(CHIP_ID) >> 20) & 0x0F;
	const uint uChipRevision = (this->ReadCommon(CHIP_ID) >> 16) & 0x0F;
	uint uValue = this->ReadCommon(CHIP_CONTROL) & ~(uint)(AMPLIFIERS_ON | AMPLIFIERS_ON_2 | AMPLIFIERS_ON_GPIO);
	if(bOn)
	{
		uValue |= AMPLIFIERS_ON;
		if(uPackage == 9 || uPackage == 11)
		{
			uValue |= AMPLIFIERS_ON_GPIO;
		}
		else if(uChipRevision > 0)
		{
			uValue |= AMPLIFIERS_ON_2;
		}
	}
	this->WriteCommon(CHIP_CONTROL, uValue);
}

//From the memory of the card, or from the one in the chip that can only be written once.
void Chip::ReadCalibration(void)
{
	memset(&this->Sprom, 0, sizeof(this->Sprom));
	const uint uState = this->ReadCommon(CHIP_STATE);
	uint uOffset = SPROM_AT;
	if(!(uState & STATE_SPROM) || !(this->ReadCommon(SPROM_CONTROL) & 1))
	{
		uOffset += (this->ReadCommon(OTP_LAYOUT) & 0x0FFF) >> 3;
	}

	ushort uWords[SPROM_MAX_WORDS];
	this->SetAmplifierLines(false);
	for(uint uWord = 0; uWord < SPROM_MAX_WORDS; uWord++)
	{
		this->Select(CORES_BASE, 0);
		uWords[uWord] = this->Read16(uOffset + uWord * 2);
	}
	this->Select(this->uCore, 0);
	this->SetAmplifierLines(true);

	const uint uRevision = ((uWords[219] & 0xFF) >= 8 && (uWords[219] & 0xFF) <= 9) ? (uWords[219] & 0xFF) : (uWords[229] & 0xFF);
	if(uRevision < 8 || uRevision > 11)
	{
		Serial->Log("Wi-Fi: the calibration values of the card are not where they were expected (chip state %x, %x at %x).", uState, uRevision, uOffset);
		return;
	}
	this->Sprom.revision = (u8)uRevision;
	for(uint uPart = 0; uPart < 3; uPart++)
	{
		this->Sprom.il0mac[uPart * 2] = (u8)(uWords[0x8C / 2 + uPart] >> 8);
		this->Sprom.il0mac[uPart * 2 + 1] = (u8)uWords[0x8C / 2 + uPart];
	}
	static const ushort uCores[] = { 0xC0, 0xE0, 0x100, 0x120 };
	for(uint uCoreAt = 0; uCoreAt < 4; uCoreAt++)
	{
		const ushort *pCore = uWords + uCores[uCoreAt] / 2;
		struct ssb_sprom_core_pwr_info *pPower = &this->Sprom.core_pwr_info[uCoreAt];
		pPower->itssi_2g = (u8)(pCore[0] >> 8);
		pPower->maxpwr_2g = (u8)pCore[0];
		pPower->pa_2g[0] = pCore[1];
		pPower->pa_2g[1] = pCore[2];
		pPower->pa_2g[2] = pCore[3];
	}
	const ushort uFem = uWords[0xAE / 2];
	this->Sprom.fem.ghz2.tssipos = uFem & 1;
	this->Sprom.fem.ghz2.extpa_gain = (uFem >> 1) & 3;
	this->Sprom.fem.ghz2.pdet_range = (uFem >> 3) & 0x1F;
	this->Sprom.fem.ghz2.tr_iso = (uFem >> 8) & 7;
	this->Sprom.fem.ghz2.antswlut = uFem >> 11;
	Serial->Log("Wi-Fi: calibration values of revision %u at %x, strongest signal %u %u %u.", uRevision, uOffset,
		this->Sprom.core_pwr_info[0].maxpwr_2g, this->Sprom.core_pwr_info[1].maxpwr_2g, this->Sprom.core_pwr_info[2].maxpwr_2g);
}

struct ssb_sprom *Chip::Calibration(void)
{
	return &this->Sprom;
}

void Chip::ForceClock(bool bForce)
{
	const uint uControl = this->ReadWrapper(WRAPPER_CONTROL);
	this->WriteWrapper(WRAPPER_CONTROL, bForce ? (uControl | CONTROL_FORCE_CLOCK) : (uControl & ~(uint)CONTROL_FORCE_CLOCK));
}

void Chip::SetMacPhyClock(bool bOn)
{
	const uint uControl = this->ReadWrapper(WRAPPER_CONTROL);
	this->WriteWrapper(WRAPPER_CONTROL, bOn ? (uControl | CONTROL_MAC_PHY_CLOCK) : (uControl & ~(uint)CONTROL_MAC_PHY_CLOCK));
}

//Asks for clocks, and waits until they are there. Or gives them back.
void Chip::PllControl(uint uRequest, uint uState, bool bOn)
{
	if(!bOn)
	{
		this->Write(CLOCK_CONTROL, this->Read(CLOCK_CONTROL) & ~uRequest);
		(void)this->Read(CLOCK_CONTROL);
		return;
	}
	this->Write(CLOCK_CONTROL, this->Read(CLOCK_CONTROL) | uRequest);
	if(!this->Wait(CLOCK_CONTROL, uState, uState, 100000))
	{
		Serial->Log("Wi-Fi: the clocks of the radio do not come (%x).", this->Read(CLOCK_CONTROL));
	}
}

//The registers of the core must not be read before this: a core that is off does not answer, which can stop the PC.
bool Chip::PowerOn(void)
{
	this->Select(this->uCore, this->uWrapper);
	const uint uFlags = CONTROL_PHY_CLOCK | CONTROL_2GHZ;
	this->Disable();
	this->WriteWrapper(WRAPPER_CONTROL, CONTROL_CLOCK | CONTROL_FORCE_CLOCK | uFlags);
	this->WriteWrapper(WRAPPER_RESET, 0);
	this->Pause(1);
	this->WriteWrapper(WRAPPER_CONTROL, CONTROL_CLOCK | uFlags);
	this->Pause(1);
	Serial->Log("Wi-Fi: the core is on, its state is %x.", this->ReadWrapper(WRAPPER_STATE));

	this->Write(CLOCK_CONTROL, this->Read(CLOCK_CONTROL) | CLOCK_FORCE_FAST);
	this->Pause(64);
	if(!this->Wait(CLOCK_CONTROL, CLOCK_HAVE_FAST, CLOCK_HAVE_FAST, 15000))
	{
		Serial->Log("Wi-Fi: the fast clock does not come (%x).", this->Read(CLOCK_CONTROL));
		return false;
	}

	//Resets the part that drives the radio.
	this->WriteWrapper(WRAPPER_CONTROL, this->ReadWrapper(WRAPPER_CONTROL) | CONTROL_PHY_RESET | CONTROL_PHY_20MHZ);
	this->Pause(2);
	uint uControl = this->ReadWrapper(WRAPPER_CONTROL);
	uControl = (uControl & ~(uint)(CONTROL_PHY_RESET | CONTROL_PHY_CLOCK)) | CONTROL_FORCE_CLOCK;
	this->WriteWrapper(WRAPPER_CONTROL, uControl);
	this->Pause(1);
	this->WriteWrapper(WRAPPER_CONTROL, (uControl & ~(uint)CONTROL_FORCE_CLOCK) | CONTROL_PHY_CLOCK);
	this->Pause(1);

	this->Write(CLOCK_CONTROL, this->Read(CLOCK_CONTROL) | CLOCK_PLL_REQUEST);
	if(!this->Wait(CLOCK_CONTROL, CLOCK_PLL_STATE, CLOCK_PLL_STATE, 100000))
	{
		Serial->Log("Wi-Fi: the clocks of the radio do not come (%x).", this->Read(CLOCK_CONTROL));
		return false;
	}

	ushort uRadio[3];
	for(uint uPart = 0; uPart < 3; uPart++)
	{
		this->Write16(RADIO_CONTROL, (ushort)uPart);
		uRadio[uPart] = this->Read16(RADIO_DATA);
	}
	const ushort uPhy = this->Read16(PHY_VERSION);
	Serial->Log("Wi-Fi: PHY of type %u revision %u, radio %x revision %u.", (uPhy >> 8) & 0x0F, uPhy & 0x0F, (uRadio[2] << 8) | uRadio[1], uRadio[0] & 0x0F);
	return true;
}

//The memory that the program and the driver both use. The offset is in bytes and even.
void Chip::SetShared(uint uOffset, ushort uValue)
{
	this->Write(MEMORY_CONTROL, MEMORY_SHARED | (uOffset >> 2));
	this->Write16((uOffset & 2) ? MEMORY_DATA_HIGH : MEMORY_DATA, uValue);
}

void Chip::SetScratch(uint uWord, ushort uValue)
{
	this->Write(MEMORY_CONTROL, MEMORY_SCRATCH | uWord);
	this->Write16(MEMORY_DATA, uValue);
}

void Chip::RouteInterrupt(void)
{
	PCI::Write(&this->Pci, PCI_INTERRUPT_CORES, PCI::Read(&this->Pci, PCI_INTERRUPT_CORES) | (WIFI_CORE_NUMBER_BIT << 8));
}

uint Chip::CoreRevision(void)
{
	return this->uCoreRevision;
}

ushort Chip::GetShared(uint uOffset)
{
	this->Write(MEMORY_CONTROL, MEMORY_SHARED | (uOffset >> 2));
	return this->Read16((uOffset & 2) ? MEMORY_DATA_HIGH : MEMORY_DATA);
}

//A list of registers with their values, of 16 or 32 bits.
bool Chip::WriteValues(const byte *pFile, uint uBytes)
{
	if(uBytes < FILE_HEADER || pFile[0] != 'i')
	{
		return false;
	}
	const uint uCount = BigEndian(pFile + 4);
	uint uAt = FILE_HEADER;
	for(uint uValue = 0; uValue < uCount; uValue++)
	{
		if(uAt + 4 > uBytes)
		{
			return false;
		}
		const uint uWhere = ((uint)pFile[uAt] << 8) | pFile[uAt + 1];
		const uint uRegister = uWhere & ~(uint)VALUE_32_BITS;
		const uint uSize = (uWhere & VALUE_32_BITS) ? 4 : 2;
		uAt += 2;
		if(uRegister >= REGISTER_PAGE || uAt + uSize > uBytes)
		{
			return false;
		}
		if(uSize == 4)
		{
			this->Write(uRegister, BigEndian(pFile + uAt));
		}
		else
		{
			this->Write16(uRegister, (ushort)(((uint)pFile[uAt] << 8) | pFile[uAt + 1]));
		}
		uAt += uSize;
	}
	return uAt == uBytes;
}

bool Chip::LoadFirmware(const FIRMWARE *pFirmware)
{
	if(pFirmware->uCodeBytes < FILE_HEADER || pFirmware->pCode[0] != 'u')
	{
		return false;
	}
	this->Write(MAC_CONTROL, MAC_REGISTERS | MAC_MEMORY | MAC_2GHZ | MAC_INFRASTRUCTURE | MAC_JUMP_START);

	for(uint uWord = 0; uWord < 64; uWord++)
	{
		this->Write(MEMORY_CONTROL, MEMORY_SCRATCH | uWord);
		this->Write16(MEMORY_DATA, 0);
	}
	for(uint uOffset = 0; uOffset < 4096; uOffset += 2)
	{
		this->SetShared(uOffset, 0);
	}

	this->Write(MEMORY_CONTROL, MEMORY_CODE);
	for(uint uAt = FILE_HEADER; uAt + 4 <= pFirmware->uCodeBytes; uAt += 4)
	{
		this->Write(MEMORY_DATA, BigEndian(pFirmware->pCode + uAt));
		this->Pause(10);
	}

	this->Write(MAC_IRQ_REASON, 0xFFFFFFFF);
	this->Write(MAC_CONTROL, (this->Read(MAC_CONTROL) & ~(uint)MAC_JUMP_START) | MAC_RUN);
	if(!this->Wait(MAC_IRQ_REASON, 0xFFFFFFFF, IRQ_SUSPENDED, 1000000))
	{
		Serial->Log("Wi-Fi: the firmware does not answer (%x).", this->Read(MAC_IRQ_REASON));
		return false;
	}
	const uint uDate = this->GetShared(4), uTime = this->GetShared(6);
	Serial->Log("Wi-Fi: the firmware %u.%u of 20%02u-%02u-%02u %02u:%02u runs.", this->GetShared(0), this->GetShared(2), (uDate >> 12) & 0x0F, (uDate >> 8) & 0x0F,
		uDate & 0xFF, (uTime >> 11) & 0x1F, (uTime >> 5) & 0x3F);

	this->Write16(MAC_GPIO_MASK, this->Read16(MAC_GPIO_MASK) | 0x000F);
	if(!this->WriteValues(pFirmware->pValues, pFirmware->uValuesBytes) || !this->WriteValues(pFirmware->pBandValues, pFirmware->uBandValuesBytes))
	{
		Serial->Log("Wi-Fi: the values of the firmware are damaged.");
		return false;
	}
	Serial->Log("Wi-Fi: the values are written.");
	return true;
}

//Stops the program, and switches the core off.
void Chip::PowerOff(void)
{
	this->Write(MAC_CONTROL, (this->Read(MAC_CONTROL) & ~(uint)MAC_RUN) | MAC_JUMP_START);
	this->Disable();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
