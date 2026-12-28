////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CALIBRATION_H_
#define _CALIBRATION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What was measured in the factory for each card: how its antennas are connected, and how much power it can send with on which channel. Its address is there too.

    It is in a small memory on the card or in the chip itself, as the difference to one of the templates in Tables.cpp.
    Frequencies are one byte: how many MHz above 2300. Powers are in half dB. The names after "FreeBSD:" are from ar9300eep.h there.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Common/Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CALIBRATION_2GHZ_BYTES	418		//The part before that for 5 GHz.
#define CALIBRATION_BYTES		1088
#define CALIBRATION_CHAINS		3		//Antennas with a radio of their own. This chip only has the first.
#define CALIBRATION_PIERS		3
#define CALIBRATION_SPURS		5
#define CALIBRATION_LIMITS		12
#define CALIBRATION_EDGES		4
#define CALIBRATION_BASE		2300	//MHz.

//Features.
#define CALIBRATION_REGULATOR	0x10	//The chip makes one of its voltages itself.
//Options.
#define CALIBRATION_WEAK_PINS	0x01	//Less current for the radio's outputs.
#define CALIBRATION_THERMOMETER	0x06	//0: the chip decides. Otherwise one more than the chain whose thermometer counts.

//What the kinds of rates are in the low bits of uLimitKinds. The others say for which countries.
#define LIMIT_KIND				0x0F
#define LIMIT_KIND_CCK			1		//1 to 11 MBit/s.
#define LIMIT_KIND_OFDM			2		//6 to 54 MBit/s.
#define LIMIT_KIND_HT20			5
#define LIMIT_KIND_HT40			7

typedef struct _tag_Calibration_Measured {
	signed char iCorrection;
	byte uVoltage;
	byte uTemperature;
	byte uReceive[3];
} __attribute__((packed)) CALIBRATIONMEASURED;

typedef struct _tag_Calibration {
	byte uVersion;
	byte uTemplate;
	byte uMac[6];
	byte uCustomer[20];
	//FreeBSD: base_eep_header.
	ushort uCountry[2];
	byte uChains;
	byte uBands[2];
	byte uSwitch;						//How the PC turns the radio off: rf_silent.
	byte uReserved1[6];
	byte uFeatures;						//CALIBRATION_REGULATOR...
	byte uOptions;						//CALIBRATION_WEAK_PINS...
	byte uPins[4];
	byte uGains;						//Which tables: that for receiving in the low 4 bits, that for sending above.
	uint uRegulator;
	//FreeBSD: modal_header_2g.
	uint uAntennas;
	uint uAntennas2;
	ushort uAntennaChain[CALIBRATION_CHAINS];
	byte uAttenuation[CALIBRATION_CHAINS];
	byte uAttenuationMargin[CALIBRATION_CHAINS];
	signed char iTemperatureSlope;
	signed char iVoltageSlope;
	byte uSpurs[CALIBRATION_SPURS];		//Frequencies on which the card disturbs itself. Until the first 0.
	byte uReserved2[15];
	byte uAmplifierBias;
	byte uReserved3[28];
	//FreeBSD: base_ext1.
	byte uAntennaSwitching;
	byte uReserved4[13];
	//How far the power is off, on some frequencies.
	byte uMeasuredAt[CALIBRATION_PIERS];
	CALIBRATIONMEASURED Measured[CALIBRATION_CHAINS][CALIBRATION_PIERS];
	//How much power each rate can have without errors.
	byte uCckAt[2];
	byte uOfdmAt[CALIBRATION_PIERS];
	byte uHt20At[CALIBRATION_PIERS];
	byte uHt40At[CALIBRATION_PIERS];
	byte uCckPower[2][4];
	byte uOfdmPower[CALIBRATION_PIERS][4];
	byte uHt20Power[CALIBRATION_PIERS][14];
	byte uHt40Power[CALIBRATION_PIERS][14];
	//How much of it the countries allow.
	byte uLimitKinds[CALIBRATION_LIMITS];
	byte uLimitAt[CALIBRATION_LIMITS][CALIBRATION_EDGES];
	byte uLimitPower[CALIBRATION_LIMITS][CALIBRATION_EDGES];	//The upper two bits: it is also for the frequencies up to the next one.

	byte u5GHz[CALIBRATION_BYTES - CALIBRATION_2GHZ_BYTES];
} __attribute__((packed)) CALIBRATION;

typedef struct _tag_Calibration_Template {
	byte uTemplate;
	byte uData[CALIBRATION_2GHZ_BYTES];
} CALIBRATIONTEMPLATE;

extern const CALIBRATIONTEMPLATE gCalibrationTemplates[];
extern const uint gCalibrationTemplateCount;

class Chip;

namespace Calibration {
	//Finds the data and reads it. False if there is none that is whole.
	bool Read(Chip *pChip, CALIBRATION *pOut);

	//The values that hold on one frequency (MHz).
	#define POWER_RATES		36		//OFDM 6 to 24, 36, 48, 54, CCK 1 to 5.5, 5.5 short, 11, 11 short, then 14 for HT20 and 14 for HT40.
	#define POWER_CCK		4
	#define POWER_HT20		8
	#define POWER_HT40		22
	void GetPowers(const CALIBRATION *pData, uint uMHz, byte *pOut);
	void GetMeasured(const CALIBRATION *pData, uint uMHz, int *pCorrection, int *pTemperature);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
