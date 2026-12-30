////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_PREFERENCES_CPP_
#define _API_PREFERENCES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Preferences.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "File.h"
#include "FileSystem.h"
#include "Applications.h"
#include "Time.h"
#include "SettingsFile.h"
#include "Preferences.h"
#include "../../TimeZone.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_DIRECTORY	"System"
#define PREFERENCES_NAME		"Preferences.yaml"
#define PREFERENCES_FILE		PREFERENCES_DIRECTORY "\\" PREFERENCES_NAME
#define DEFAULT_SHORT_TIME		"hh:mm tt"
#define DEFAULT_LONG_TIME		"hh:mm:ss tt"
#define DEFAULT_SHORT_DATE		"yyyy-MM-dd"
#define DEFAULT_LONG_DATE		"dddd, MMMM d, yyyy"

static const char * const gDays[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char * const gMonths[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
	"November", "December" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Preferences::Preferences(void)
{
	this->sPath[0] = '\0';
	this->uFileSize = 0;
	memset(&this->Modified, 0, sizeof(this->Modified));
	this->iCount = 0;
	this->Refresh();
}

bool Preferences::Refresh(bool bAlways)
{
	SYSFILEINFO Info;
	if(!this->sPath[0] || !FileSystem::GetFileInfo(this->sPath, &Info))
	{
		if(!FindSystemFile(PREFERENCES_FILE, this->sPath) || !FileSystem::GetFileInfo(this->sPath, &Info))
		{
			const bool bHad = this->iCount > 0;
			this->sPath[0] = '\0';
			this->uFileSize = 0;
			memset(&this->Modified, 0, sizeof(this->Modified));
			this->iCount = 0;
			return bHad;
		}
	}
	if(!bAlways && Info.uSize == this->uFileSize && memcmp(&Info.Modified, &this->Modified, sizeof(this->Modified)) == 0)
	{
		return false;
	}
	this->uFileSize = Info.uSize;
	this->Modified = Info.Modified;
	this->Load();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Preferences::VALUE *Preferences::Find(const char *sName)
{
	for(int iValue = 0; iValue < this->iCount; iValue++)
	{
		if(strcmp(this->Values[iValue].sName, sName) == 0)
		{
			return &this->Values[iValue];
		}
	}
	return NULL;
}

void Preferences::Load(void)
{
	this->iCount = 0;
	char *sText = SettingsFile::Read(this->sPath);
	if(!sText)
	{
		return;
	}
	char *pNext = sText, *sName, *sValue;
	while(SettingsFile::Next(&pNext, &sName, &sValue) && this->iCount < PREFERENCES_MAX_VALUES)
	{
		if(strlen(sName) < PREFERENCES_NAME_SIZE && strlen(sValue) < PREFERENCES_VALUE_SIZE)
		{
			VALUE *pValue = &this->Values[this->iCount++];
			strcpy(pValue->sName, sName);
			strcpy(pValue->sValue, sValue);
			pValue->bChanged = false;
		}
	}
	delete [] sText;
}

void Preferences::Set(const char *sName, const char *sValue)
{
	VALUE *pValue = this->Find(sName);
	if(pValue && strcmp(pValue->sValue, sValue) == 0)
	{
		return;
	}
	if(strlen(sName) >= PREFERENCES_NAME_SIZE || strlen(sValue) >= PREFERENCES_VALUE_SIZE || (!pValue && this->iCount == PREFERENCES_MAX_VALUES))
	{
		return;
	}
	if(!pValue)
	{
		pValue = &this->Values[this->iCount++];
		strcpy(pValue->sName, sName);
	}
	strcpy(pValue->sValue, sValue);
	pValue->bChanged = true;
}

bool Preferences::Save(void)
{
	SETTING Changes[PREFERENCES_MAX_VALUES];
	uint uCount = 0;
	for(int iValue = 0; iValue < this->iCount; iValue++)
	{
		if(this->Values[iValue].bChanged)
		{
			Changes[uCount].sName = this->Values[iValue].sName;
			Changes[uCount++].sValue = this->Values[iValue].sValue;
		}
	}
	if(uCount == 0)
	{
		return true;
	}
	char sNew[APPLICATION_MAX_PATH];
	strcpy(sNew, this->sPath);
	if(!sNew[0]) //There is no file yet.
	{
		if(!FindSystemFile(PREFERENCES_DIRECTORY, sNew) || strlen(sNew) + strlen(PREFERENCES_NAME) + 2 > sizeof(sNew))
		{
			return false;
		}
		strcat(sNew, "\\" PREFERENCES_NAME);
	}
	if(!SettingsFile::Write(sNew, Changes, uCount))
	{
		return false;
	}
	this->Refresh(true);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *Preferences::Get(const char *sName, const char *sDefault) const
{
	for(int iValue = 0; iValue < this->iCount; iValue++)
	{
		if(strcmp(this->Values[iValue].sName, sName) == 0)
		{
			return this->Values[iValue].sValue[0] ? this->Values[iValue].sValue : sDefault;
		}
	}
	return sDefault;
}

int Preferences::GetInt(const char *sName, int iDefault, int iMin, int iMax) const
{
	const char *sValue = this->Get(sName, "");
	const bool bMinus = (*sValue == '-');
	sValue += bMinus ? 1 : 0;
	const uint uLength = strlen(sValue);
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		if(sValue[uChar] < '0' || sValue[uChar] > '9')
		{
			return iDefault;
		}
	}
	if(uLength == 0 || uLength > 9)
	{
		return iDefault;
	}
	const int iValue = bMinus ? -atoi(sValue) : atoi(sValue);
	return (iValue < iMin || iValue > iMax) ? iDefault : iValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Formats are as in C#. What is between two ' is copied, so that it can have those letters.
void Preferences::Format(const char *sFormat, const SystemDate *pDate, const SystemTime *pTime, char *sOut, uint uSize)
{
	uint uLength = 0;
	bool bQuoted = false;
	sOut[0] = '\0';
	while(*sFormat && uLength + 1 < uSize)
	{
		const char cField = *sFormat;
		if(cField == '\'')
		{
			bQuoted = !bQuoted;
			sFormat++;
			continue;
		}

		//At most 4 characters are one field in a date, and 2 in a time: "hhh" is "hh" and "h".
		const bool bDate = !bQuoted && pDate && (cField == 'y' || cField == 'M' || cField == 'd');
		const bool bTime = !bQuoted && pTime && (cField == 'h' || cField == 'H' || cField == 'm' || cField == 's');
		const uint uMost = bDate ? 4 : bTime ? 2 : 1;
		uint uField = 1;
		while(uField < uMost && sFormat[uField] == cField)
		{
			uField++;
		}

		const char *sName = NULL;
		int iValue = -1;
		switch((bDate || bTime) ? cField : '\0')
		{
			case 'h': iValue = (pTime->Hour % 12) ? pTime->Hour % 12 : 12; break;
			case 'H': iValue = pTime->Hour; break;
			case 'm': iValue = pTime->Minute; break;
			case 's': iValue = pTime->Second; break;
			case 'y': iValue = (uField <= 2) ? pDate->Year % 100 : pDate->Year; break;
			case 'M':
				iValue = pDate->Month;
				sName = (uField >= 3) ? gMonths[(uint)(pDate->Month - 1) % 12] : NULL;
				break;
			case 'd':
				iValue = pDate->Date;
				sName = (uField >= 3) ? gDays[(uint)pDate->Day % 7] : NULL;
				break;
		}

		char *sEnd = sOut + uLength;
		const uint uLeft = uSize - uLength;
		if(sName)
		{
			snprintf(sEnd, uLeft, "%s", sName);
			if(uField == 3 && uLeft > 3)
			{
				sEnd[3] = '\0';
			}
		}
		else if(iValue >= 0)
		{
			snprintf(sEnd, uLeft, (uField == 1) ? "%d" : (uField == 2) ? "%02d" : "%04d", iValue);
		}
		else if(!bQuoted && pTime && sFormat[0] == 't' && sFormat[1] == 't')
		{
			snprintf(sEnd, uLeft, "%s", (pTime->Hour < 12) ? "AM" : "PM");
			uField = 2;
		}
		else{
			snprintf(sEnd, uLeft, "%c", cField);
		}
		sFormat += uField;
		uLength += strlen(sEnd);
	}
}

void Preferences::FormatTime(const SystemTime *pTime, bool bSeconds, char *sOut, uint uSize) const
{
	Format(bSeconds ? this->Get("longTime", DEFAULT_LONG_TIME) : this->Get("shortTime", DEFAULT_SHORT_TIME), NULL, pTime, sOut, uSize);
}

void Preferences::FormatDate(const SystemDate *pDate, bool bLong, char *sOut, uint uSize) const
{
	Format(bLong ? this->Get("longDate", DEFAULT_LONG_DATE) : this->Get("shortDate", DEFAULT_SHORT_DATE), pDate, NULL, sOut, uSize);
}

void Preferences::FormatFileTime(const SYSFILETIME *pTime, char *sOut, uint uSize) const
{
	SYSFILETIME Local;
	this->ToLocalTime(pTime, &Local);
	this->FormatLocalTime(&Local, sOut, uSize);
}

void Preferences::FormatLocalTime(const SYSFILETIME *pTime, char *sOut, uint uSize) const
{
	sOut[0] = '\0';
	if(!pTime->uYear)
	{
		return;
	}
	const int iDay = (DayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) + 4) % 7; //1970-01-01 was a Thursday.
	const SystemDate Date = { pTime->uYear, pTime->uMonth, pTime->uDay, iDay };
	const SystemTime Time = { pTime->uHour, pTime->uMinute, pTime->uSecond };
	this->FormatDate(&Date, false, sOut, uSize);
	const uint uLength = strlen(sOut);
	if(uLength + 2 < uSize)
	{
		sOut[uLength] = ' ';
		this->FormatTime(&Time, false, sOut + uLength + 1, uSize - uLength - 1);
	}
}

uint Preferences::FileTimeWidth(void) const
{
	const SYSFILETIME Longest = { 2026, 9, 30, 22, 59, 59, 0 }; //A Wednesday in September: the longest names, and only two digits.
	char sText[PREFERENCES_TEXT_SIZE];
	this->FormatLocalTime(&Longest, sText, sizeof(sText));
	return strlen(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The time zone.

static TIMEZONE ZoneOf(const Preferences *pPreferences)
{
	TIMEZONE Zone;
	Zone.iMinutes = TimeZoneParseOffset(pPreferences->Get("timeZone", ""));
	Zone.uSummer = TimeZoneParseSummer(pPreferences->Get("summerTime", "none"));
	return Zone;
}

int Preferences::UtcOffset(uint uTime) const
{
	const TIMEZONE Zone = ZoneOf(this);
	return TimeZoneOffset(&Zone, uTime);
}

void Preferences::ToLocalTime(const SYSFILETIME *pUtc, SYSFILETIME *pLocal) const
{
	const long long iUtc = FileTimeToSeconds(pUtc);
	if(!iUtc)
	{
		*pLocal = *pUtc;
		return;
	}
	const TIMEZONE Zone = ZoneOf(this);
	SecondsToFileTime(iUtc + TimeZoneOffset(&Zone, iUtc) * 60, pLocal);
}

void Preferences::ToUtcTime(const SYSFILETIME *pLocal, SYSFILETIME *pUtc) const
{
	const long long iLocal = FileTimeToSeconds(pLocal);
	if(!iLocal)
	{
		*pUtc = *pLocal;
		return;
	}
	const TIMEZONE Zone = ZoneOf(this);
	SecondsToFileTime(TimeZoneToUtc(&Zone, iLocal), pUtc);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
