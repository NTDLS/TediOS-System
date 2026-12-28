////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CALIBRATION_CPP_
#define _CALIBRATION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Reads the calibration data of a card, see Calibration.h. How it is stored is from FreeBSD, ar9300_eeprom.c.

    It is a list of records that starts at one of a few addresses and goes down from there, also inside of a record. Each has a header of 4 bytes, the data and a
        checksum. The data are pieces: how many bytes stay as they are, how many follow, and those. The first record changes a template, each one after it what is
        there by then.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Chip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HEADER_BYTES		4
#define CHECKSUM_BYTES		2
#define MAX_RECORDS			100
#define MAX_RECORD_BYTES	1024

#define PACKED_NOT			0		//All of the data.
#define PACKED_PIECES		3

#define MAX_POWER			63

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads the bytes below an address.
class ByteReader {
public:
	ByteReader(Chip *pUseChip, bool bUseInside) : pChip(pUseChip), bInside(bUseInside), uWordAt(0xFFFFFFFF), uWord(0) {}
	bool Read(int iAddress, byte *pOut, uint uBytes);
	bool IsInside(void) const { return bInside; }
private:
	Chip *pChip;
	bool bInside;					//In the chip, not in the memory next to it.
	uint uWordAt;
	uint uWord;						//The last one that was read, because a read takes long.
};

bool ByteReader::Read(int iAddress, byte *pOut, uint uBytes)
{
	const uint uWordBytes = bInside ? 4 : 2;
	for(uint uByte = 0; uByte < uBytes; uByte++, iAddress--)
	{
		if(iAddress < 0)
		{
			return false;
		}
		const uint uAt = (uint)iAddress / uWordBytes;
		if(uAt != uWordAt)
		{
			uWordAt = 0xFFFFFFFF;
			if(!(bInside ? pChip->ReadInside(uAt, &uWord) : pChip->ReadOutside(uAt, &uWord)))
			{
				return false;
			}
			uWordAt = uAt;
		}
		pOut[uByte] = (byte)(uWord >> (8 * ((uint)iAddress % uWordBytes)));
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts the pieces of a record where they belong. False if one of them does not fit.
static bool Unpack(const byte *pIn, uint uBytes, CALIBRATION *pOut)
{
	uint uTo = 0;
	for(uint uAt = 0; uAt + 2 <= uBytes; )
	{
		const uint uLength = pIn[uAt + 1];
		uTo += pIn[uAt];
		uAt += 2;
		if(uTo + uLength > sizeof(CALIBRATION) || uAt + uLength > uBytes)
		{
			return false;
		}
		memcpy((byte *)pOut + uTo, pIn + uAt, uLength);
		uTo += uLength;
		uAt += uLength;
	}
	return true;
}

static bool UseTemplate(uint uTemplate, CALIBRATION *pOut)
{
	for(uint uIndex = 0; uIndex < gCalibrationTemplateCount; uIndex++)
	{
		if(gCalibrationTemplates[uIndex].uTemplate == uTemplate)
		{
			memset(pOut, 0, sizeof(CALIBRATION));
			memcpy(pOut, gCalibrationTemplates[uIndex].uData, CALIBRATION_2GHZ_BYTES);
			return true;
		}
	}
	return false;
}

//The data of one record with a good checksum. pRecord has the header, and room for the rest.
static bool UseRecord(const byte *pRecord, uint uLength, CALIBRATION *pOut)
{
	const uint uPacked = pRecord[0] >> 5;
	const uint uTemplate = (pRecord[0] & 0x1F) | ((pRecord[1] >> 2) & 0x20);
	const byte *pData = pRecord + HEADER_BYTES;
	if(uPacked == PACKED_NOT && uLength == sizeof(CALIBRATION))
	{
		memcpy(pOut, pData, uLength);
		return true;
	}
	return uPacked == PACKED_PIECES && (!uTemplate || UseTemplate(uTemplate, pOut)) && Unpack(pData, uLength, pOut);
}

//The records from an address on. Returns how many were good.
static uint ReadRecords(ByteReader *pReader, int iAddress, byte *pBuffer, CALIBRATION *pOut)
{
	const byte uBlank = pReader->IsInside() ? 0 : 0xFF;
	uint uGood = 0;
	for(uint uRecord = 0; uRecord < MAX_RECORDS; uRecord++)
	{
		if(!pReader->Read(iAddress, pBuffer, HEADER_BYTES) || (pBuffer[0] == uBlank && pBuffer[1] == uBlank && pBuffer[2] == uBlank && pBuffer[3] == uBlank))
		{
			break;
		}
		const uint uLength = ((pBuffer[1] << 4) & 0x7F0) | (pBuffer[2] >> 4);
		if(uLength >= MAX_RECORD_BYTES)
		{
			iAddress -= HEADER_BYTES;
			continue;
		}
		if(!pReader->Read(iAddress - HEADER_BYTES, pBuffer + HEADER_BYTES, uLength + CHECKSUM_BYTES))
		{
			break;
		}
		uint uSum = 0;
		for(uint uByte = 0; uByte < uLength; uByte++)
		{
			uSum += pBuffer[HEADER_BYTES + uByte];
		}
		const byte *pSum = pBuffer + HEADER_BYTES + uLength;
		if((uSum & 0xFFFF) == (uint)(pSum[0] | (pSum[1] << 8)) && UseRecord(pBuffer, uLength, pOut))
		{
			uGood++;
		}
		iAddress -= HEADER_BYTES + uLength + CHECKSUM_BYTES;
	}
	return uGood;
}

bool Calibration::Read(Chip *pChip, CALIBRATION *pOut)
{
	static const struct {
		bool bInside;
		int iAddress;
	} Places[] = { { false, 0x3FF }, { false, 0xFFF }, { false, 0x1FF }, { true, 0x1FF }, { true, 0x3FF } };

	byte *pBuffer = (byte *)malloc(HEADER_BYTES + MAX_RECORD_BYTES + CHECKSUM_BYTES);
	if(!pBuffer)
	{
		return false;
	}
	uint uGood = 0;
	for(uint uPlace = 0; uPlace < sizeof(Places) / sizeof(Places[0]) && !uGood; uPlace++)
	{
		ByteReader Reader(pChip, Places[uPlace].bInside);
		memset(pOut, 0, sizeof(CALIBRATION));
		uGood = ReadRecords(&Reader, Places[uPlace].iAddress, pBuffer, pOut);
		if(uGood)
		{
			Serial->Log("Wi-Fi: the calibration data is in the memory %s the chip, at %x: %u records, template %u, gains %02x, features %02x, options %02x, switch %02x.",
				Places[uPlace].bInside ? "in" : "next to", Places[uPlace].iAddress, uGood, pOut->uTemplate, pOut->uGains, pOut->uFeatures, pOut->uOptions, pOut->uSwitch);
		}
	}
	free(pBuffer);
	return uGood != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The value at uX on the line between the two known points around it, rounded. Outside of all points, that of the nearest.
static int Interpolate(int iX, const byte *pX, const int *pY, uint uPoints)
{
	int iLow = -1;
	int iHigh = -1;
	for(uint uPoint = 0; uPoint < uPoints; uPoint++)
	{
		if(pX[uPoint] <= iX && (iLow < 0 || pX[uPoint] > pX[iLow]))
		{
			iLow = (int)uPoint;
		}
		if(pX[uPoint] >= iX && (iHigh < 0 || pX[uPoint] < pX[iHigh]))
		{
			iHigh = (int)uPoint;
		}
	}
	if(iLow < 0 || iHigh < 0 || pX[iLow] == pX[iHigh])
	{
		return pY[(iLow < 0) ? iHigh : iLow];
	}
	const int iDouble = 2 * (pY[iHigh] - pY[iLow]) * (iX - pX[iLow]) / (pX[iHigh] - pX[iLow]);
	return pY[iLow] + iDouble / 2 + iDouble % 2;
}

void Calibration::GetMeasured(const CALIBRATION *pData, uint uMHz, int *pCorrection, int *pTemperature)
{
	int iCorrections[CALIBRATION_PIERS];
	int iTemperatures[CALIBRATION_PIERS];
	for(uint uPier = 0; uPier < CALIBRATION_PIERS; uPier++)
	{
		iCorrections[uPier] = pData->Measured[0][uPier].iCorrection;
		iTemperatures[uPier] = pData->Measured[0][uPier].uTemperature;
	}
	*pCorrection = Interpolate((int)uMHz - CALIBRATION_BASE, pData->uMeasuredAt, iCorrections, CALIBRATION_PIERS);
	*pTemperature = Interpolate((int)uMHz - CALIBRATION_BASE, pData->uMeasuredAt, iTemperatures, CALIBRATION_PIERS);
}

//How much power all countries allow for a kind of rates. That is less than each of them, but nobody has to say where the PC is.
static uint Limit(const CALIBRATION *pData, uint uAt, uint uKind)
{
	uint uLimit = MAX_POWER;
	for(uint uIndex = 0; uIndex < CALIBRATION_LIMITS && pData->uLimitKinds[uIndex]; uIndex++)
	{
		if((pData->uLimitKinds[uIndex] & LIMIT_KIND) != uKind)
		{
			continue;
		}
		const byte *pAt = pData->uLimitAt[uIndex];
		const byte *pPower = pData->uLimitPower[uIndex];
		uint uPower = MAX_POWER;
		for(uint uEdge = 0; uEdge < CALIBRATION_EDGES && pAt[uEdge] != 0xFF; uEdge++)
		{
			if(uAt == pAt[uEdge])
			{
				uPower = pPower[uEdge] & 0x3F;
				break;
			}
			if(uEdge && uAt < pAt[uEdge])
			{
				if(pAt[uEdge - 1] < uAt && (pPower[uEdge - 1] & 0xC0))
				{
					uPower = pPower[uEdge - 1] & 0x3F;
				}
				break;
			}
		}
		if(uPower && uPower < uLimit)
		{
			uLimit = uPower;
		}
	}
	return uLimit;
}

//The powers of some rates, from the points where they were measured.
static void AddPowers(const CALIBRATION *pData, uint uAt, uint uKind, const byte *pAt, const byte *pPowers, uint uPoints, uint uRates, byte *pOut)
{
	const uint uLimit = Limit(pData, uAt, uKind);
	for(uint uRate = 0; uRate < uRates; uRate++)
	{
		int iPowers[CALIBRATION_PIERS];
		for(uint uPoint = 0; uPoint < uPoints; uPoint++)
		{
			iPowers[uPoint] = pPowers[uPoint * uRates + uRate];
		}
		const uint uPower = (uint)Interpolate((int)uAt, pAt, iPowers, uPoints);
		pOut[uRate] = (byte)((uPower < uLimit) ? uPower : uLimit);
	}
}

void Calibration::GetPowers(const CALIBRATION *pData, uint uMHz, byte *pOut)
{
	const uint uAt = uMHz - CALIBRATION_BASE;
	AddPowers(pData, uAt, LIMIT_KIND_OFDM, pData->uOfdmAt, pData->uOfdmPower[0], CALIBRATION_PIERS, 4, pOut);
	AddPowers(pData, uAt, LIMIT_KIND_CCK, pData->uCckAt, pData->uCckPower[0], 2, 4, pOut + POWER_CCK);
	AddPowers(pData, uAt, LIMIT_KIND_HT20, pData->uHt20At, pData->uHt20Power[0], CALIBRATION_PIERS, 14, pOut + POWER_HT20);
	AddPowers(pData, uAt, LIMIT_KIND_HT40, pData->uHt40At, pData->uHt40Power[0], CALIBRATION_PIERS, 14, pOut + POWER_HT40);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
