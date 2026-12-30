////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _RDPSERV_RDPNAMES_CPP_
#define _RDPSERV_RDPNAMES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of RdpNames.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Text/TextBuffer.h"
#include "Common/Utf8.H"
#include "RdpNames.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TICKS_PER_SECOND	10000000ull		//Times of Windows are in units of 100 nanoseconds,
#define DAYS_BEFORE_1970	134774			//	since 1601.
#define SECONDS_PER_DAY		86400

#define MARK_SIZE			5				//"~3F2A"
#define MAX_ENDING			12				//Of a name, like ".html". Something longer is not one.
#define MAX_OTHERS			65536

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Days since 1970. The year starts with March here, so that the day that a leap year adds is the last one.
static int DaysOf(int iYear, int iMonth, int iDay)
{
	iYear -= (iMonth <= 2) ? 1 : 0;
	const int iEra = iYear / 400;
	const int iYearOfEra = iYear % 400;
	const int iDayOfYear = (153 * (iMonth + ((iMonth > 2) ? -3 : 9)) + 2) / 5 + iDay - 1;
	return iEra * 146097 + iYearOfEra * 365 + iYearOfEra / 4 - iYearOfEra / 100 + iDayOfYear - 719468;
}

static void DateOf(int iDays, int *pYear, int *pMonth, int *pDay)
{
	iDays += 719468;
	const int iEra = iDays / 146097;
	const int iDayOfEra = iDays % 146097;
	const int iYearOfEra = (iDayOfEra - iDayOfEra / 1460 + iDayOfEra / 36524 - iDayOfEra / 146096) / 365;
	const int iDayOfYear = iDayOfEra - (365 * iYearOfEra + iYearOfEra / 4 - iYearOfEra / 100);
	const int iMonth = (5 * iDayOfYear + 2) / 153;
	*pDay = iDayOfYear - (153 * iMonth + 2) / 5 + 1;
	*pMonth = iMonth + ((iMonth < 10) ? 3 : -9);
	*pYear = iYearOfEra + iEra * 400 + ((*pMonth <= 2) ? 1 : 0);
}

void RdpTimes::FromWindows(ui64 uTime, SYSFILETIME *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	const si64 iUtc = (si64)(uTime / TICKS_PER_SECOND) - (si64)DAYS_BEFORE_1970 * SECONDS_PER_DAY;
	if(iUtc < 0 || iUtc / SECONDS_PER_DAY > DaysOf(9999, 1, 1))
	{
		pOut->uYear = 1970; //Something without a time.
		pOut->uMonth = 1;
		pOut->uDay = 1;
		return;
	}
	int iYear, iMonth, iDay;
	DateOf((int)(iUtc / SECONDS_PER_DAY), &iYear, &iMonth, &iDay);
	const uint uSeconds = (uint)(iUtc % SECONDS_PER_DAY);
	pOut->uYear = (ushort)iYear;
	pOut->uMonth = (byte)iMonth;
	pOut->uDay = (byte)iDay;
	pOut->uHour = (byte)(uSeconds / 3600);
	pOut->uMinute = (byte)(uSeconds / 60 % 60);
	pOut->uSecond = (byte)(uSeconds % 60);
}

ui64 RdpTimes::ToWindows(const SYSFILETIME *pTime)
{
	if(pTime->uYear < 1970 || pTime->uYear > 9999 || pTime->uMonth < 1 || pTime->uMonth > 12 || pTime->uDay < 1 || pTime->uDay > 31)
	{
		return 0;
	}
	const si64 iUtc = (si64)DaysOf(pTime->uYear, pTime->uMonth, pTime->uDay) * SECONDS_PER_DAY + pTime->uHour * 3600 + pTime->uMinute * 60 + pTime->uSecond;
	return (ui64)(iUtc + (si64)DAYS_BEFORE_1970 * SECONDS_PER_DAY) * TICKS_PER_SECOND;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RdpNames::RdpNames(void)
{
	this->pOthers = NULL;
	this->uOthers = 0;
	this->uRoom = 0;
}

RdpNames::~RdpNames(void)
{
	for(uint uOther = 0; uOther < this->uOthers; uOther++)
	{
		free(this->pOthers[uOther].sPath);
		free(this->pOthers[uOther].pUnits);
	}
	free(this->pOthers);
}

//The first uLength characters of the path.
const RdpNames::OTHERNAME *RdpNames::Find(const char *sPath, uint uLength) const
{
	for(uint uOther = 0; uOther < this->uOthers; uOther++)
	{
		if(strnicmp(this->pOthers[uOther].sPath, sPath, uLength) == 0 && !this->pOthers[uOther].sPath[uLength])
		{
			return &this->pOthers[uOther];
		}
	}
	return NULL;
}

bool RdpNames::Remember(const char *sPath, const byte *pUnits, uint uUnits)
{
	if(this->uOthers == this->uRoom)
	{
		const uint uNew = this->uRoom ? this->uRoom * 2 : 32;
		OTHERNAME *pNew = (uNew <= MAX_OTHERS) ? (OTHERNAME *)realloc(this->pOthers, uNew * sizeof(OTHERNAME)) : NULL;
		if(!pNew)
		{
			return false;
		}
		this->pOthers = pNew;
		this->uRoom = uNew;
	}
	OTHERNAME *pOther = &this->pOthers[this->uOthers];
	pOther->sPath = CopyString(sPath);
	pOther->pUnits = (byte *)malloc(uUnits * 2);
	pOther->uUnits = uUnits;
	if(!pOther->sPath || !pOther->pUnits)
	{
		free(pOther->sPath);
		free(pOther->pUnits);
		return false;
	}
	memcpy(pOther->pUnits, pUnits, uUnits * 2);
	this->uOthers++;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RdpNames::Units(uint uCode, ushort *pOut)
{
	if(uCode >= 0x10000)
	{
		pOut[0] = (ushort)(0xD800 + ((uCode - 0x10000) >> 10));
		pOut[1] = (ushort)(0xDC00 + (uCode & 0x3FF));
		return 2;
	}
	pOut[0] = (ushort)uCode;
	return 1;
}

static uint UnitAt(const byte *pUnits, uint uUnit)
{
	return pUnits[uUnit * 2] | (pUnits[uUnit * 2 + 1] << 8);
}

//The character that starts at *puUnit, and moves past it. Not zero and no control character: what a name can not have becomes '_', and
//	*pbSame false.
static uint NameCharacter(const byte *pUnits, uint uUnits, uint *puUnit, bool *pbSame)
{
	uint uCode = UnitAt(pUnits, (*puUnit)++);
	if(uCode >= 0xD800 && uCode < 0xDC00 && *puUnit < uUnits && (UnitAt(pUnits, *puUnit) & 0xFC00) == 0xDC00)
	{
		uCode = 0x10000 + ((uCode - 0xD800) << 10) + (UnitAt(pUnits, (*puUnit)++) - 0xDC00);
	}
	if(uCode < ' ' || uCode == 0x7F || (uCode >= 0xD800 && uCode < 0xE000))
	{
		*pbSame = false;
		return '_';
	}
	return uCode;
}

bool RdpNames::FromWindows(const char *sDirectory, const byte *pUnits, uint uUnits, char *sOut)
{
	bool bSame = true;
	uint uLength = 0;
	uint uEnding = 0;			//Where the last "." is, in units.
	uint uMark = 5381;
	for(uint uUnit = 0; uUnit < uUnits;)
	{
		const uint uCode = UnitAt(pUnits, uUnit);
		if(uCode == '\\' || uCode == '/' || uCode == ':' || uCode == 0)
		{
			return false;
		}
		uEnding = (uCode == '.') ? uUnit : uEnding;
		uMark = uMark * 33 + uCode;
		char sCharacter[UTF8_MAX_BYTES];
		const uint uBytes = Utf8Encode(NameCharacter(pUnits, uUnits, &uUnit, &bSame), sCharacter);
		if(uLength + uBytes < FILE_MAX_NAME)
		{
			memcpy(sOut + uLength, sCharacter, uBytes);
			uLength += uBytes;
		}
		else{
			bSame = false;
		}
	}
	sOut[uLength] = '\0';
	if(!uUnits || strcmp(sOut, ".") == 0 || strcmp(sOut, "..") == 0)
	{
		return false;
	}
	if(bSame)
	{
		return true;
	}

	//The start, a number made from the whole name, and the ending.
	char sEnding[MAX_ENDING * UTF8_MAX_BYTES + 1];
	uint uEndingLength = 0;
	const bool bEnding = uEnding && uUnits - uEnding <= MAX_ENDING;
	for(uint uUnit = uEnding; bEnding && uUnit < uUnits;)
	{
		uEndingLength += Utf8Encode(NameCharacter(pUnits, uUnits, &uUnit, &bSame), sEnding + uEndingLength);
	}
	sEnding[uEndingLength] = '\0';
	const uint uStart = (uEndingLength && uLength > uEndingLength && strcmp(sOut + uLength - uEndingLength, sEnding) == 0)
		? uLength - uEndingLength : uLength;
	const uint uMost = FILE_MAX_NAME - 1 - MARK_SIZE - uEndingLength;
	uint uKeep = (uStart < uMost) ? uStart : uMost;
	while(uKeep > 0 && Utf8IsContinuation(sOut[uKeep]))
	{
		uKeep--; //Not half of a character.
	}
	for(uint uTry = 0; uTry < 100; uTry++)
	{
		char sPath[APPLICATION_MAX_PATH + FILE_MAX_NAME];
		snprintf(sOut + uKeep, FILE_MAX_NAME - uKeep, "~%04X%s", (uMark + uTry) & 0xFFFF, sEnding);
		snprintf(sPath, sizeof(sPath), "%s%s%s", sDirectory, sDirectory[1] ? "\\" : "", sOut);
		const OTHERNAME *pOther = this->Find(sPath, strlen(sPath));
		if(!pOther)
		{
			return this->Remember(sPath, pUnits, uUnits);
		}
		if(pOther->uUnits == uUnits && memcmp(pOther->pUnits, (void *)pUnits, uUnits * 2) == 0)
		{
			return true;
		}
	}
	return false;
}

void RdpNames::ToWindows(const char *sPath, RdpWriter *pOut) const
{
	uint uAt = 0;
	while(sPath[uAt] == '\\')
	{
		pOut->Word('\\');
		const uint uName = ++uAt;
		bool bMark = false; //Most names are not in the table.
		for(; sPath[uAt] && sPath[uAt] != '\\'; uAt++)
		{
			bMark = bMark || sPath[uAt] == '~';
		}
		const OTHERNAME *pOther = bMark ? this->Find(sPath, uAt) : NULL;
		if(pOther)
		{
			pOut->Bytes(pOther->pUnits, pOther->uUnits * 2);
			continue;
		}
		for(uint uChar = uName; uChar < uAt;)
		{
			ushort uUnits[2];
			const uint uCount = Units(Utf8Next(sPath, &uChar, uAt), uUnits);
			for(uint uUnit = 0; uUnit < uCount; uUnit++)
			{
				pOut->Word(uUnits[uUnit]);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
