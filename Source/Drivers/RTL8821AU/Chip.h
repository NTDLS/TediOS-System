////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHIP_H_
#define _CHIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The chip Realtek RTL8821A on USB: its registers, how it is started, how it changes the channel, and what stands in front of a frame. The other files of this
        driver move the frames.

    The chip has four parts, and all are reached with requests to the device:
        - The MAC: it has most registers. It repeats frames that nobody confirmed, confirms those that arrive, and leaves out those for others.
        - A small processor. Its program is not in the chip: this driver sends it, from "System\Drivers\RTL8821AU.fw".
        - The baseband, which makes a signal of the bits and the other way around. Its registers are those from 0x800 on.
        - The radio, with registers that only the baseband can reach: ReadRadio() and WriteRadio().
    What is different for each adapter was measured in the factory, like how much power it needs for each channel. It is in a small memory: ReadMemory().

    There is no public manual. What to do in which order is from the driver "rtwn" of FreeBSD, see Tables.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"
#include "../../Common/Wifi/WifiStation.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHIP_MEMORY_BYTES	512
#define CHIP_HEADER_BYTES	40		//In front of a frame that is sent.
#define CHIP_RATES			12		//From 1 to 54 MBit/s, in the order of WifiStation::RateBit().

//When a table is for an adapter. Only one can be true.
#define CHIP_AMPLIFIERS		0x03	//It has an amplifier for sending and one for receiving at 5 GHz.
#define CHIP_PLAIN			0x04
#define CHIP_BLUETOOTH		0x08
#define CHIP_ELSE			0x80	//At first: only if the table before was not used.

typedef struct _tag_Chip_Byte {
	ushort uRegister;
	byte uValue;
} CHIPBYTE;

typedef struct _tag_Chip_Table {
	const ushort *pRegisters;		//NULL if all go to the same one.
	const uint *pValues;			//NULL after the last table.
	uint uCount;
	byte uConditions[4];			//Until the first 0. None: for all adapters.
} CHIPTABLE;

extern const CHIPBYTE gMacTable[];
extern const uint gMacTableCount;
extern const CHIPTABLE gBasebandTable[];
extern const CHIPTABLE gGainTable[];
extern const CHIPTABLE gRadioTable[];

//What the chip says about a frame that it received, in front of it.
typedef struct _tag_Chip_Received {
	uint uBytes;					//Of the frame, with its checksum.
	uint uOffset;					//Where it starts, after these words.
	bool bReport;					//Not a frame, but a message of the chip.
	bool bDamaged;
	int iSignal;					//In dBm, 0 if it is not known.
} CHIPRECEIVED;

#define CHIP_RECEIVED_BYTES	24

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Chip {
public:
	//Reads what the adapter is. uPipes: how many it has for frames that are sent.
	bool Open(USBDEVICE *pDevice, uint uPipeCount, byte *pMac);
	bool Start(const byte *pMac, const byte *pFirmware, uint uBytes);
	void Stop(void);

	bool SetChannel(uint uNew);
	bool SetLink(const WIFILINK *pNew);
	void Blink(uint uNow);			//Again and again: the light blinks while there is no connection.
	void Calibrate(uint uNow);		//Again and again while there is a connection: the radio changes with its temperature.

	void WriteHeader(byte *pOut, const byte *pFrame, uint uBytes, uint uRate) const;
	//How many bytes there have to be of pData for the answer: with less than CHIP_RECEIVED_BYTES, it is not called. The signal is only known with uLength of all.
	void ReadHeader(const byte *pData, uint uLength, CHIPRECEIVED *pOut) const;

	bool IsBroken(void) const { return this->bBroken; }
	uint PipeCount(void) const { return this->uPipes; }

private:
	USBDEVICE *pUsb;
	uint uPipes;
	bool bBroken;					//A request failed. Everything after it is not sent.
	bool bFirmware;
	uint uFirmwareVersion;
	uint uBox;						//The next of 4 for a message to the processor.
	uint uFilter;					//Which frames are received.
	uint uChannel;
	WIFILINK Link;

	byte Memory[CHIP_MEMORY_BYTES];
	uint uMemoryAt;
	byte uCondition;				//CHIP_*, 0 if it is none of them.
	bool bAmplifier5;
	bool bReceiver5;
	bool bReceiver2;
	bool bOtherLed;
	bool bLight;					//What Blink() did last.
	uint uBlinked;					//When.

	uint uTemperature;				//At the last calibration, 0xFF if it is not known.
	bool bMeasuring;
	bool bCalibrating;
	uint uCalibrated;				//When Calibrate() did something last.

	bool Request(byte uType, uint uRegister, void *pData, uint uBytes);
	uint Read8(uint uRegister);
	uint Read16(uint uRegister);
	uint Read32(uint uRegister);
	bool Write8(uint uRegister, uint uValue);
	bool Write16(uint uRegister, uint uValue);
	bool Write32(uint uRegister, uint uValue);
	bool Change8(uint uRegister, uint uClear, uint uSet);
	bool Change16(uint uRegister, uint uClear, uint uSet);
	bool Change32(uint uRegister, uint uClear, uint uSet);
	bool WaitFor(uint uRegister, uint uMask, uint uValue, uint uTimeout);
	uint ReadRadio(uint uRegister);
	bool WriteRadio(uint uRegister, uint uValue);
	bool ChangeRadio(uint uRegister, uint uClear, uint uSet);

	bool ReadMemoryByte(byte *pOut);
	bool ReadMemory(void);
	uint MemoryValue(uint uAt, uint uDefault) const;

	bool IsOn(void);
	bool PowerOn(void);
	void PowerOff(void);
	void ResetProcessor(void);
	bool SendFirmware(const byte *pData, uint uBytes);
	bool LoadFirmware(const byte *pFirmware, uint uBytes);
	bool Tell(uint uCommand, const byte *pData, uint uBytes);

	bool Matches(const CHIPTABLE *pTable) const;
	const CHIPTABLE *NextTable(const CHIPTABLE *pTable) const;
	bool WritePageLink(uint uPage, uint uNext);
	bool StartMemory(void);
	void StartMac(const byte *pMac);
	void StartCollecting(void);
	void StartBaseband(void);
	void StartRadio(void);
	void FinishStart(void);

	void SetBasicRates(uint uRates);
	void SetBand(bool b5Ghz);
	void SetPower(void);
	void SetLed(bool bOn);
	void WriteAddress(uint uRegister, const byte *pAddress);
	void Join(const WIFILINK *pNew);
	void Leave(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
