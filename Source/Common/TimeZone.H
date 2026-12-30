////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TIMEZONE_H_
#define _TIMEZONE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    File times are in UTC, the clock of the PC has the time of the user. This converts between the two, for the kernel and for applications.
        The zone is in "System\Preferences.yaml": "timeZone: -05:00" and "summerTime: us" (or "eu", or "none").

    Applications use Preferences::ToLocalTime() and ToUtcTime() instead.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SysCall.H"
#include "Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TIMEZONE_DAY_SECONDS	86400

enum SUMMERTIME {
	SUMMERTIME_NONE = 0,
	SUMMERTIME_AMERICA,		//From the second Sunday of March to the first of November, at 2:00 of each zone.
	SUMMERTIME_EUROPE		//From the last Sunday of March to that of October, at 1:00 UTC.
};

typedef struct _tag_Time_Zone {
	int iMinutes;			//Ahead of UTC, without summer time.
	uint uSummer;			//SUMMERTIME_*
} TIMEZONE;

//The days since 1970-01-01.
inline int CivilDayNumber(int iYear, int iMonth, int iDay)
{
	iYear -= (iMonth <= 2) ? 1 : 0;
	const int iMonths = (iMonth + 9) % 12;
	return iYear * 365 + iYear / 4 - iYear / 100 + iYear / 400 + (iMonths * 153 + 2) / 5 + iDay - 1 - 719468;
}

//The other way.
inline void CivilDate(uint uDays, uint *uYear, uint *uMonth, uint *uDay)
{
	const uint uEra = (uDays + 719468) / 146097;				//400-year periods since 0000-03-01.
	const uint uDayOfEra = uDays + 719468 - uEra * 146097;
	const uint uYearOfEra = (uDayOfEra - uDayOfEra / 1460 + uDayOfEra / 36524 - uDayOfEra / 146096) / 365;
	const uint uDayOfYear = uDayOfEra - (365 * uYearOfEra + uYearOfEra / 4 - uYearOfEra / 100);
	const uint uMonthIndex = (5 * uDayOfYear + 2) / 153;		//March is 0.
	*uDay = uDayOfYear - (153 * uMonthIndex + 2) / 5 + 1;
	*uMonth = (uMonthIndex < 10) ? uMonthIndex + 3 : uMonthIndex - 9;
	*uYear = uYearOfEra + uEra * 400 + (*uMonth <= 2 ? 1 : 0);
}

//Seconds since 1970 of a file time, in the zone that it is in. 0 for one that has no date.
inline long long FileTimeToSeconds(const SYSFILETIME *pTime)
{
	if(!pTime->uYear || !pTime->uMonth || !pTime->uDay)
	{
		return 0;
	}
	return (long long)CivilDayNumber(pTime->uYear, pTime->uMonth, pTime->uDay) * TIMEZONE_DAY_SECONDS
		+ pTime->uHour * 3600 + pTime->uMinute * 60 + pTime->uSecond;
}

//The other way. Times before 1970 become 1 January 1970.
inline void SecondsToFileTime(long long iSeconds, SYSFILETIME *pOut)
{
	iSeconds = (iSeconds > 0) ? iSeconds : 0;
	const uint uSeconds = (uint)(iSeconds % TIMEZONE_DAY_SECONDS);
	uint uYear, uMonth, uDay;
	CivilDate((uint)(iSeconds / TIMEZONE_DAY_SECONDS), &uYear, &uMonth, &uDay);
	pOut->uYear = (ushort)uYear;
	pOut->uMonth = (byte)uMonth;
	pOut->uDay = (byte)uDay;
	pOut->uHour = (byte)(uSeconds / 3600);
	pOut->uMinute = (byte)(uSeconds / 60 % 60);
	pOut->uSecond = (byte)(uSeconds % 60);
	pOut->uReserved = 0;
}

//The first Sunday from this day on, as a day number.
inline int TimeZoneSundayFrom(int iYear, int iMonth, int iDay)
{
	const int iFirst = CivilDayNumber(iYear, iMonth, iDay);
	return iFirst + (7 - (iFirst + 4) % 7) % 7;
}

//The minutes that the clock of the user is ahead of UTC, at a time in seconds since 1970 in UTC.
inline int TimeZoneOffset(const TIMEZONE *pZone, long long iUtc)
{
	if(pZone->uSummer == SUMMERTIME_NONE || iUtc <= 0)
	{
		return pZone->iMinutes;
	}
	//America changes at 2:00 of each zone, which is 1:00 in winter time when the summer ends. Europe changes everywhere at 1:00 UTC.
	const bool bAmerica = (pZone->uSummer == SUMMERTIME_AMERICA);
	const int iMinute = (int)(iUtc / 60) + (bAmerica ? pZone->iMinutes : 0);
	uint uYear, uMonth, uDay;
	CivilDate((uint)(iMinute / 1440), &uYear, &uMonth, &uDay);
	const int iStart = bAmerica ? TimeZoneSundayFrom(uYear, 3, 8) * 1440 + 120 : TimeZoneSundayFrom(uYear, 3, 25) * 1440 + 60;
	const int iEnd = (bAmerica ? TimeZoneSundayFrom(uYear, 11, 1) : TimeZoneSundayFrom(uYear, 10, 25)) * 1440 + 60;
	return pZone->iMinutes + ((iMinute >= iStart && iMinute < iEnd) ? 60 : 0);
}

//From the time of the user to UTC, both in seconds since 1970.
inline long long TimeZoneToUtc(const TIMEZONE *pZone, long long iLocal)
{
	//The offset depends on the time in UTC, so the first one can be wrong in the hours around the start or end of summer time.
	const long long iAbout = iLocal - TimeZoneOffset(pZone, iLocal) * 60;
	return iLocal - TimeZoneOffset(pZone, iAbout) * 60;
}

//The value of "timeZone", like "-05:00", "+5:30" or "-5", in minutes. 0 if it is something else.
inline int TimeZoneParseOffset(const char *sText)
{
	const bool bMinus = (*sText == '-');
	sText += (*sText == '-' || *sText == '+') ? 1 : 0;
	int iParts[2] = { 0, 0 };
	uint uPart = 0;
	uint uDigits = 0;
	for(; *sText; sText++)
	{
		if(*sText == ':' && uPart == 0 && uDigits > 0)
		{
			uPart = 1;
			uDigits = 0;
		}
		else if(*sText >= '0' && *sText <= '9' && uDigits++ < 2)
		{
			iParts[uPart] = iParts[uPart] * 10 + (*sText - '0');
		}
		else{
			return 0;
		}
	}
	if(uDigits == 0 || iParts[0] > 14 || iParts[1] > 59)
	{
		return 0;
	}
	const int iMinutes = iParts[0] * 60 + iParts[1];
	return bMinus ? -iMinutes : iMinutes;
}

//The value of "summerTime".
inline uint TimeZoneParseSummer(const char *sText)
{
	const char cFirst = sText[0] ? (char)(sText[0] | 0x20) : '\0';
	const char cSecond = sText[0] && sText[1] ? (char)(sText[1] | 0x20) : '\0';
	if(!cSecond || sText[2])
	{
		return SUMMERTIME_NONE;
	}
	return (cFirst == 'u' && cSecond == 's') ? SUMMERTIME_AMERICA : (cFirst == 'e' && cSecond == 'u') ? SUMMERTIME_EUROPE : SUMMERTIME_NONE;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
