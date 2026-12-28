////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    uchar.h. wchar_t has 32 bits here, so char32_t is the same, and char16_t needs two for a character above U+FFFF. The state keeps the second one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <uchar.h>
#include <wchar.h>

#define SECOND_PENDING	-1		//In __count: __value.__wch is the second half of a character.

extern "C" size_t mbrtoc32(char32_t *pOut, const char *sText, size_t uBytes, mbstate_t *pState)
{
	static mbstate_t OwnState;
	wchar_t cCharacter = 0;
	const size_t uResult = mbrtowc(sText ? &cCharacter : NULL, sText, uBytes, pState ? pState : &OwnState);
	if(sText && pOut && uResult != (size_t)-1 && uResult != (size_t)-2)
	{
		*pOut = (char32_t)cCharacter;
	}
	return uResult;
}

extern "C" size_t c32rtomb(char *sOut, char32_t cCharacter, mbstate_t *pState)
{
	static mbstate_t OwnState;
	return wcrtomb(sOut, (wchar_t)cCharacter, pState ? pState : &OwnState);
}

extern "C" size_t mbrtoc16(char16_t *pOut, const char *sText, size_t uBytes, mbstate_t *pState)
{
	static mbstate_t OwnState;
	mbstate_t *pUsed = pState ? pState : &OwnState;
	if(pUsed->__count == SECOND_PENDING)
	{
		if(pOut)
		{
			*pOut = (char16_t)pUsed->__value.__wch;
		}
		pUsed->__count = 0;
		return (size_t)-3;
	}
	char32_t cCharacter = 0;
	const size_t uResult = mbrtoc32(&cCharacter, sText, uBytes, pUsed);
	if(!sText || uResult == (size_t)-1 || uResult == (size_t)-2)
	{
		return uResult;
	}
	if(cCharacter > 0xFFFF)
	{
		cCharacter -= 0x10000;
		pUsed->__value.__wch = 0xDC00 + (cCharacter & 0x3FF);
		pUsed->__count = SECOND_PENDING;
		cCharacter = 0xD800 + (cCharacter >> 10);
	}
	if(pOut)
	{
		*pOut = (char16_t)cCharacter;
	}
	return uResult;
}

extern "C" size_t c16rtomb(char *sOut, char16_t cCharacter, mbstate_t *pState)
{
	static mbstate_t OwnState;
	mbstate_t *pUsed = pState ? pState : &OwnState;
	if(sOut && cCharacter >= 0xD800 && cCharacter < 0xDC00) //The first half: nothing to write yet.
	{
		pUsed->__value.__wch = cCharacter;
		pUsed->__count = SECOND_PENDING;
		return 0;
	}
	char32_t cWhole = cCharacter;
	if(pUsed->__count == SECOND_PENDING)
	{
		pUsed->__count = 0;
		if(cCharacter < 0xDC00 || cCharacter > 0xDFFF)
		{
			return (size_t)Newlib::Fail(EILSEQ);
		}
		cWhole = 0x10000 + ((char32_t)(pUsed->__value.__wch - 0xD800) << 10) + (cCharacter - 0xDC00);
	}
	return c32rtomb(sOut, cWhole, pUsed);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
