////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_TIME_CPP_
#define _API_TIME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Time.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Preferences.h"
#include "../../TimeZone.H"
#include "Time.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetTime(SystemTime *pOut)
{
	SysCall(SYS_TIME_GETTIME, (uintptr_t)pOut);
}

void GetDate(SystemDate *pOut)
{
	SysCall(SYS_TIME_GETDATE, (uintptr_t)pOut);
}

void GetUtcTime(SYSFILETIME *pOut)
{
	SysCall(SYS_TIME_GETUTC, (uintptr_t)pOut);
}

//The way that the user wants to see it, see Preferences.h.
void PrintTime(void)
{
	SystemTime Time;
	GetTime(&Time);
	const Preferences Prefs;
	char sTime[PREFERENCES_TEXT_SIZE];
	Prefs.FormatTime(&Time, true, sTime, sizeof(sTime));
	printf("%s", sTime);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PrintDate(void)
{
	SystemDate Date;
	GetDate(&Date);
	const Preferences Prefs;
	char sDate[PREFERENCES_TEXT_SIZE];
	Prefs.FormatDate(&Date, true, sDate, sizeof(sDate));
	printf("%s", sDate);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The year is counted from March, so that the leap day is its last.
int DayNumber(int iYear, int iMonth, int iDay)
{
	return CivilDayNumber(iYear, iMonth, iDay);
}

void DateOfDay(uint uDays, SystemDate *pOut)
{
	uint uYear, uMonth, uDay;
	CivilDate(uDays, &uYear, &uMonth, &uDay);
	pOut->Year = uYear;
	pOut->Month = uMonth;
	pOut->Date = uDay;
	pOut->Day = (uDays + 4) % 7; //1970-01-01 was a Thursday.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GetTickCount(void)
{
	return (uint)SysCall(SYS_TIME_GETTICKS);
}

ui64 GetTickCount64(void)
{
	return SysCall(SYS_TIME_GETTICKS);
}

bool Sleep(uint uMilliseconds)
{
	return SysCall(SYS_TIME_SLEEP, uMilliseconds) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
