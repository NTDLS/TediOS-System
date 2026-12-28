////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHIP_H_
#define _CHIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The chip Atheros AR9485: its registers, how it is started, how it changes the channel, and how it calibrates itself. AR9485.cpp moves the frames.

    The chip has no processor of its own, so there is no firmware. Its registers are in the memory of the PC:
        - The bus and the clocks: 0x4000 and 0x7000. These also answer while the rest of the chip sleeps.
        - The part that reads and writes the memory of the PC: 0x0000, its queues for sending: 0x0800 and 0x1000.
        - The MAC: 0x8000. It repeats frames that nobody confirmed, confirms those that arrive, and leaves out those for others.
        - The baseband, which makes a signal of the bits and the other way around: 0x9800 to 0xB000.
        - The radio: 0x16000.
    A change of the channel is a reset: everything is written again, and the chip calibrates itself for the new frequency. That takes some milliseconds.

    There is no public manual. What to do in which order is from the driver "ath" of FreeBSD, see Tables.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Kernel/Source/Core/Driver.h"
#include "../../Common/Wifi/WifiStation.h"
#include "Calibration.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Chip_Word {
	uint uRegister;
	uint uValue;
} CHIPWORD;

#define SEND_GAIN_TABLES	7
#define SEND_GAIN_WORDS		69

extern const CHIPWORD gStartTable[];
extern const uint gStartTableCount;
extern const CHIPWORD gReceiveGainTable[];
extern const uint gReceiveGainTableCount;
extern const CHIPWORD *const gSendGainTables[SEND_GAIN_TABLES];

//Why the chip interrupted.
#define CHIP_WORK			0x01		//Frames have come, or were sent.
#define CHIP_FAILED			0x02		//It lost the connection to the memory. Only a new start helps.

#define CHIP_IQ_GAINS		8

class Chip {
public:
	//Finds the registers, wakes the chip and reads its calibration data. Before the first process.
	bool Open(const PCIDEVICE *pPci);
	const CALIBRATION *Data(void) const { return &this->Card; }

	bool PowerOn(void);
	void PowerOff(void);				//It sleeps until PowerOn().
	//Sets everything up for a channel. After it, the chip does not receive until StartReceiving(), and does not interrupt.
	bool Reset(uint uChannel, const byte *pMac, uint uStatusRing, uint uStatusRingBytes, uint uBufferBytes);
	void SetLink(const WIFILINK *pLink);
	void Calibrate(uint uNow);			//What is due. From time to time while it is on.
	int NoiseFloor(void) const { return this->iNoiseFloor; }	//In dBm. The chip says how much stronger a frame was.

	//The queues take the physical addresses of buffers and descriptors.
	void AddReceiveBuffer(uint uAddress, bool bUrgent);
	void StartReceiving(void);
	void StartSending(uint uAddress);
	void StopTransfers(void);

	void AllowInterrupts(bool bMsi);
	void ForbidInterrupts(void);
	uint TakeInterrupt(void);			//CHIP_*. In the interrupt, or without interrupts from time to time.

	//The two memories with the calibration data. uWord is a number of words: 4 bytes in the chip, 2 next to it.
	bool ReadInside(uint uWord, uint *pOut);
	bool ReadOutside(uint uWord, uint *pOut);

private:
	volatile byte *pRegisters;
	CALIBRATION Card;
	uint uBusSetup;						//For AR_WA, which each reset forgets.
	uint uMsi;							//For AR_PCIE_MSI, which each interrupt changes. 0 without.
	uint uFrequency;					//MHz.
	bool bJoined;
	int iNoiseFloor;
	uint uNextNoise;
	bool bMeasuringNoise;
	bool bMeasuringIq;

	uint Read(uint uRegister);
	void Write(uint uRegister, uint uValue);
	void Change(uint uRegister, uint uMask, uint uBits);
	void Set(uint uRegister, uint uBits) { this->Change(uRegister, 0, uBits); }
	void Clear(uint uRegister, uint uBits) { this->Change(uRegister, uBits, 0); }
	uint GetPart(uint uRegister, uint uMask);
	void SetPart(uint uRegister, uint uMask, uint uValue);	//uValue is moved to the bits of the mask.
	void Pause(uint uMicroseconds);
	bool Wait(uint uRegister, uint uMask, uint uValue, uint uMicroseconds);
	void WriteUntilSet(uint uRegister, uint uValue);
	void WriteTable(const CHIPWORD *pTable, uint uCount);

	void ResetParts(bool bAll);
	bool RestartClock(void);
	bool Wake(void);
	void StartPll(void);
	void StartSynthesizer(void);

	void WriteTables(void);
	void SetTiming(void);
	void AvoidSpurs(void);
	void AvoidSpursCck(void);
	void SetBoard(void);
	void SetRegulator(void);
	void SetPower(void);
	void SetFrequency(void);
	void SetMac(const byte *pMac);
	void SetQueues(void);
	void SetTransfers(uint uStatusRing, uint uStatusRingBytes, uint uBufferBytes);

	bool CalibrateStart(void);
	bool CorrectSending(void);
	bool ReadSendingError(uint uGain, int *pMagnitude, int *pPhase);
	void CorrectReceiving(void);
	void WriteNoiseLimit(int iLimit);
	void LoadNoiseFloor(void);
	void MeasureNoiseFloor(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
