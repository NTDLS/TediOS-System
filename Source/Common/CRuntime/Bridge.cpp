////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The parts of the C runtime that TightOS does: memory, text, the time and the end of the process. The names of the C functions are
        given with asm(), because TightOS has C++ functions with the same names, like malloc().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Application/API/Preferences.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" void *CMalloc(size_t uBytes) asm("malloc");
extern "C" void *CCalloc(size_t uCount, size_t uSize) asm("calloc");
extern "C" void *CRealloc(void *p, size_t uBytes) asm("realloc");
extern "C" void CFree(void *p) asm("free");
extern "C" void CAbort(void) asm("abort") __attribute__((noreturn));
extern "C" void CExit(int iCode) asm("exit") __attribute__((noreturn));
extern "C" void CAssertFail(const char *sCondition, const char *sFile, int iLine) asm("__assert_fail") __attribute__((noreturn));
extern "C" long long CTime(long long *pOut) asm("time");
extern "C" int CSnprintf(char *sOut, size_t uMaxSize, const char *sFormat, ...) asm("snprintf");
extern "C" int CVsnprintf(char *sOut, size_t uMaxSize, const char *sFormat, va_list Arguments) asm("vsnprintf");

void *CMalloc(size_t uBytes)					{ return malloc(uBytes); }
void *CCalloc(size_t uCount, size_t uSize)		{ return calloc(uCount, uSize); }
void *CRealloc(void *p, size_t uBytes)			{ return realloc(p, uBytes); }
void CFree(void *p)								{ free(p); }
void CExit(int iCode)							{ Exit(iCode); for(;;); }

void CAbort(void)
{
	Abort("abort() was called");
	for(;;);
}

void CAssertFail(const char *sCondition, const char *sFile, int iLine)
{
	char sReason[256];
	snprintf(sReason, sizeof(sReason), "assert(%s) failed in %s, line %d", sCondition, sFile, iLine);
	Abort(sReason);
	for(;;);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CVsnprintf(char *sOut, size_t uMaxSize, const char *sFormat, va_list Arguments)
{
	return vsnprintf(sOut, (uint)uMaxSize, sFormat, Arguments);
}

int CSnprintf(char *sOut, size_t uMaxSize, const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	const int iLength = CVsnprintf(sOut, uMaxSize, sFormat, Arguments);
	va_end(Arguments);
	return iLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Seconds since 1970 in UTC.
long long CTime(long long *pOut)
{
	SYSFILETIME Now;
	GetUtcTime(&Now);
	const long long iUtc = (long long)DayNumber(Now.uYear, Now.uMonth, Now.uDay) * 86400 + Now.uHour * 3600 + Now.uMinute * 60 + Now.uSecond;
	if(pOut)
	{
		*pOut = iUtc;
	}
	return iUtc;
}
