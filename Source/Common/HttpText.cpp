////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTPTEXT_CPP_
#define _HTTPTEXT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of HttpText.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "STDLib.H"
#include "String.H"
#include "HttpText.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool HttpFindHeader(const char *pHeaders, const char *sName, char *sOut, uint uSize)
{
	const uint uName = strlen(sName);
	for(const char *p = pHeaders; *p; p++)
	{
		if(*p != '\n' || strnicmp(p + 1, sName, uName) != 0 || p[1 + uName] != ':')
		{
			continue;
		}
		p += uName + 2;
		while(*p == ' ' || *p == '\t')
		{
			p++;
		}
		uint uLength = 0;
		while(p[uLength] && p[uLength] != '\r' && p[uLength] != '\n' && uLength + 1 < uSize)
		{
			sOut[uLength] = p[uLength];
			uLength++;
		}
		while(uLength && (sOut[uLength - 1] == ' ' || sOut[uLength - 1] == '\t'))
		{
			uLength--;
		}
		sOut[uLength] = '\0';
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint HttpDecode(const char *pText, uint uLength, char *sOut, uint uSize)
{
	uint uOut = 0;
	for(uint uAt = 0; uAt < uLength && uOut + 1 < uSize; uAt++)
	{
		char c = pText[uAt];
		if(c == '+')
		{
			c = ' ';
		}
		else if(c == '%' && uAt + 2 < uLength && HexValue(pText[uAt + 1]) >= 0 && HexValue(pText[uAt + 2]) >= 0)
		{
			c = (char)(HexValue(pText[uAt + 1]) * 16 + HexValue(pText[uAt + 2]));
			uAt += 2;
		}
		if(c) //A null would end the text too early.
		{
			sOut[uOut++] = c;
		}
	}
	sOut[uOut] = '\0';
	return uOut;
}

int HexValue(char c)
{
	if(c >= '0' && c <= '9')
	{
		return c - '0';
	}
	c = ToLower(c);
	return (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
