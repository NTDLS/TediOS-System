////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _CHIP_H_
#define _CHIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The chip Broadcom BCM4331. It has several "cores" inside, each with registers of its own and a "wrapper" that switches it on and off. The card shows 4 KB of
        registers of one core and 4 KB of its wrapper at a time, and PCI configuration says which. A table in the chip lists the cores.

    The core for Wi-Fi has a processor, which needs a program of Broadcom: the file System\Drivers\BCM4331.fw, see BCM4331.license.txt.

    What to do in which order is from the drivers "bcma" and "b43" of Linux.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"
#include "b43.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The parts of BCM4331.fw: each has its length in front, 4 bytes, and then a file of b43.
typedef struct _tag_Firmware {
	const byte *pCode;				//The program.
	uint uCodeBytes;
	const byte *pValues;			//Values of registers, for all channels.
	uint uValuesBytes;
	const byte *pBandValues;		//And for 2.4 GHz.
	uint uBandValuesBytes;
} FIRMWARE;

class Chip {
public:
	//Maps the registers, and finds the core for Wi-Fi.
	bool Open(const PCIDEVICE *pPci);
	//Switches the core on, with its clocks.
	bool PowerOn(void);
	//Loads the program and the values, and waits until the program runs.
	bool LoadFirmware(const FIRMWARE *pFirmware);
	void PowerOff(void);

	//The calibration values of the card, which Open() has read.
	struct ssb_sprom *Calibration(void);

	//For Radio: the registers of the core for Wi-Fi and of the first core, its memory and its clocks.
	uint Read(uint uRegister);
	ushort Read16(uint uRegister);
	void Write(uint uRegister, uint uValue);
	void Write16(uint uRegister, ushort uValue);
	uint ReadCommon(uint uRegister);
	void WriteCommon(uint uRegister, uint uValue);
	void SetShared(uint uOffset, ushort uValue);
	ushort GetShared(uint uOffset);
	void Pause(uint uMicroseconds);
	void ForceClock(bool bForce);
	void SetMacPhyClock(bool bOn);
	void PllControl(uint uRequest, uint uState, bool bOn);
	void SetScratch(uint uWord, ushort uValue);
	uint CoreRevision(void);
	//Lets the core for Wi-Fi reach the interrupt of the card.
	void RouteInterrupt(void);

private:
	volatile byte *pRegisters;
	PCIDEVICE Pci;
	uint uCore;						//Where the core for Wi-Fi and its wrapper are in the chip.
	uint uWrapper;
	uint uCoreRevision;
	struct ssb_sprom Sprom;

	void ReadCalibration(void);
	void SetAmplifierLines(bool bOn);

	uint ReadWrapper(uint uRegister);
	void WriteWrapper(uint uRegister, uint uValue);
	void Select(uint uAt, uint uItsWrapper);
	bool FindCores(void);
	bool Wait(uint uRegister, uint uMask, uint uValue, uint uMicroseconds);
	void Disable(void);
	bool WriteValues(const byte *pFile, uint uBytes);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
