////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_URL_CPP_
#define _HTTP_URL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Url.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../HttpText.h"

#include "Url.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char gHex[] = "0123456789ABCDEF";

static void AddPercent(TextBuffer *pOut, char cChar)
{
	pOut->Add('%');
	pOut->Add(gHex[((byte)cChar) >> 4]);
	pOut->Add(gHex[((byte)cChar) & 15]);
}

//The length of "http" in "http:...", 0 if it does not start with a scheme.
static uint SchemeLength(const char *sUrl)
{
	uint uLength = 0;
	while(IsLetterOrDigit(sUrl[uLength]) || (uLength && (sUrl[uLength] == '+' || sUrl[uLength] == '-' || sUrl[uLength] == '.')))
	{
		uLength++;
	}
	return (uLength > 1 && sUrl[uLength] == ':' && IsLetter(sUrl[0])) ? uLength : 0; //One letter is a disk.
}

bool Url::Is(const char *sUrl, const char *sScheme)
{
	const uint uLength = strlen(sScheme);
	return strnicmp(sUrl, sScheme, uLength) == 0 && sUrl[uLength] == ':';
}

bool Url::IsWeb(const char *sUrl)
{
	return Is(sUrl, "http") || Is(sUrl, "https");
}

//Where the path starts in "http://name/path": after the name. At the end if there is none.
static uint PathStart(const char *sUrl)
{
	uint uAt = SchemeLength(sUrl) + 1;
	if(sUrl[uAt] == '/' && sUrl[uAt + 1] == '/')
	{
		uAt += 2;
		while(sUrl[uAt] && sUrl[uAt] != '/' && sUrl[uAt] != '?' && sUrl[uAt] != '#')
		{
			uAt++;
		}
	}
	return uAt;
}

//Removes "." and "..", from uPath until the ? or #.
static void CleanPath(char *sUrl, uint uPath)
{
	char *pOut = sUrl + uPath;
	const char *pIn = pOut;
	while(*pIn == '/')
	{
		uint uLength = 1;
		while(pIn[uLength] && pIn[uLength] != '/' && pIn[uLength] != '?' && pIn[uLength] != '#')
		{
			uLength++;
		}
		const bool bLast = (pIn[uLength] != '/');
		if(uLength == 2 && pIn[1] == '.')
		{
			if(bLast)
			{
				*pOut++ = '/';
			}
		}
		else if(uLength == 3 && pIn[1] == '.' && pIn[2] == '.')
		{
			while(pOut > sUrl + uPath && *--pOut != '/')
			{
			}
			if(bLast)
			{
				*pOut++ = '/';
			}
		}
		else{
			memmove(pOut, pIn, uLength);
			pOut += uLength;
		}
		pIn += uLength;
	}
	memmove(pOut, pIn, strlen(pIn) + 1);
}

bool Url::Resolve(const char *sBase, const char *sLink, char *sOut)
{
	//Without the spaces around it and the line breaks in it.
	while(*sLink && (byte)*sLink <= ' ')
	{
		sLink++;
	}
	uint uLength = strlen(sLink);
	while(uLength && (byte)sLink[uLength - 1] <= ' ')
	{
		uLength--;
	}

	TextBuffer Result;
	const uint uScheme = SchemeLength(sLink);
	const uint uBasePath = PathStart(sBase);
	if(uScheme)
	{
		for(uint uChar = 0; uChar < uScheme; uChar++)
		{
			Result.Add(ToLower(sLink[uChar]));
		}
		sLink += uScheme;
		uLength -= uScheme;
	}
	else if(sLink[0] == '/' && sLink[1] == '/')
	{
		Result.Add(sBase, SchemeLength(sBase) + 1);
	}
	else if(sLink[0] == '/')
	{
		Result.Add(sBase, uBasePath);
	}
	else{
		//Until the #, the ?, or the last / of the path.
		uint uKeep = uBasePath;
		uint uSlash = uBasePath;
		while(sBase[uKeep] && sBase[uKeep] != '#' && (sBase[uKeep] != '?' || sLink[0] == '#' || !uLength))
		{
			if(sBase[uKeep] == '/')
			{
				uSlash = uKeep + 1;
			}
			uKeep++;
		}
		const bool bInDirectory = uLength && sLink[0] != '#' && sLink[0] != '?';
		Result.Add(sBase, bInDirectory ? uSlash : uKeep);
		if(bInDirectory && uSlash == uBasePath)
		{
			Result.Add('/');
		}
	}

	bool bQuery = false;
	const bool bPath = !uScheme || Url::Is(Result.Text(), "file") || strncmp(Result.Text(), "http", 4) == 0;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const char cChar = sLink[uChar];
		bQuery = bQuery || cChar == '?' || cChar == '#';
		if(cChar == '\r' || cChar == '\n' || cChar == '\t')
		{
			continue;
		}
		if((byte)cChar <= ' ' || (byte)cChar >= 0x7F || cChar == '"' || cChar == '<' || cChar == '>')
		{
			AddPercent(&Result, cChar);
		}
		else{
			Result.Add((cChar == '\\' && bPath && !bQuery) ? '/' : cChar);
		}
	}
	if(Result.Length() + 2 > URL_MAX)
	{
		return false;
	}
	strcpy(sOut, Result.Text());

	//The name without capitals, and at least "/" as the path.
	if(Url::IsWeb(sOut) || Url::Is(sOut, "file"))
	{
		const uint uPath = PathStart(sOut);
		for(uint uChar = 0; uChar < uPath; uChar++)
		{
			sOut[uChar] = ToLower(sOut[uChar]);
		}
		if(sOut[uPath] != '/')
		{
			memmove(sOut + uPath + 1, sOut + uPath, strlen(sOut + uPath) + 1);
			sOut[uPath] = '/';
		}
		CleanPath(sOut, uPath);
	}
	return sOut[0] != '\0';
}

bool Url::FromTyped(const char *sText, const char *sSearch, char *sOut)
{
	while(*sText == ' ')
	{
		sText++;
	}
	if(IsLetter(sText[0]) && sText[1] == ':' && (sText[2] == '\\' || sText[2] == '/' || !sText[2]))
	{
		return FromPath(sText, sOut);
	}
	if(IsWeb(sText) || Is(sText, "file") || Is(sText, "about"))
	{
		return Resolve("http://x/", sText, sOut);
	}
	uint uWord = 0;
	bool bDot = false;
	while(sText[uWord] && sText[uWord] != ' ' && sText[uWord] != '/')
	{
		bDot = bDot || sText[uWord] == '.' || sText[uWord] == ':';
		uWord++;
	}
	TextBuffer Address;
	const int iWords = InStr("%s", sSearch);
	if(iWords >= 0 && !bDot && strcmpi(sText, "localhost") != 0 && sText[uWord] != '/')
	{
		Address.Add(sSearch, iWords);
		Encode(&Address, sText);
		Address.Add(sSearch + iWords + 2);
	}
	else{
		Address.Add("http://");
		Address.Add(sText);
	}
	return *sText && Resolve("http://x/", Address.Text(), sOut);
}

bool Url::FromPath(const char *sPath, char *sOut)
{
	TextBuffer Address;
	Address.Add("file:///");
	for(; *sPath; sPath++)
	{
		if(*sPath == '%' || *sPath == '#' || *sPath == '?')
		{
			AddPercent(&Address, *sPath);
		}
		else{
			Address.Add(*sPath == '\\' ? '/' : *sPath);
		}
	}
	return Resolve("file:///", Address.Text(), sOut);
}

bool Url::ToPath(const char *sUrl, char *sOut)
{
	const char *pPath = sUrl + PathStart(sUrl);
	pPath += (*pPath == '/') ? 1 : 0;
	uint uLength = 0;
	while(*pPath && *pPath != '?' && *pPath != '#' && uLength < APPLICATION_MAX_PATH - 1)
	{
		char cChar = *pPath++;
		if(cChar == '%' && HexValue(pPath[0]) >= 0 && HexValue(pPath[1]) >= 0)
		{
			cChar = (char)(HexValue(pPath[0]) * 16 + HexValue(pPath[1]));
			pPath += 2;
		}
		sOut[uLength++] = (cChar == '/') ? '\\' : cChar;
	}
	sOut[uLength] = '\0';
	return Is(sUrl, "file") && uLength > 2 && sOut[1] == ':' && sOut[2] == '\\';
}

uint Url::DefaultPort(const char *sUrl)
{
	return Is(sUrl, "https") ? 443 : 80;
}

//The user or password of an address, where "%40" is a "@". False if it is too long.
static bool DecodeUser(const char *pFrom, uint uLength, char *sOut)
{
	uint uOut = 0;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		char c = pFrom[uChar];
		if(c == '%' && uChar + 2 < uLength && HexValue(pFrom[uChar + 1]) >= 0 && HexValue(pFrom[uChar + 2]) >= 0)
		{
			c = (char)(HexValue(pFrom[uChar + 1]) * 16 + HexValue(pFrom[uChar + 2]));
			uChar += 2;
		}
		if(uOut + 1 >= URL_MAX_USER || !c)
		{
			return false;
		}
		sOut[uOut++] = c;
	}
	sOut[uOut] = '\0';
	return true;
}

bool Url::Parse(const char *sUrl, WEBADDRESS *pOut)
{
	memset(pOut, 0, sizeof(WEBADDRESS));
	const uint uScheme = SchemeLength(sUrl);
	if(!IsWeb(sUrl) || sUrl[uScheme + 1] != '/' || sUrl[uScheme + 2] != '/')
	{
		return false;
	}
	pOut->bSecure = Is(sUrl, "https");
	const char *pName = sUrl + uScheme + 3;
	const char *pPath = sUrl + PathStart(sUrl);

	//"user:password@" is before the last "@".
	for(const char *pAt = pPath; pAt-- > pName; )
	{
		if(*pAt != '@')
		{
			continue;
		}
		const char *pColon = pName;
		while(pColon < pAt && *pColon != ':')
		{
			pColon++;
		}
		if(!DecodeUser(pName, pColon - pName, pOut->sUser) || (pColon < pAt && !DecodeUser(pColon + 1, pAt - pColon - 1, pOut->sPassword)))
		{
			return false;
		}
		pName = pAt + 1;
		break;
	}

	uint uHost = 0;
	for(; pName < pPath && *pName != ':'; pName++)
	{
		if((!IsLetterOrDigit(*pName) && *pName != '.' && *pName != '-' && *pName != '_') || uHost + 1 >= URL_MAX_HOST)
		{
			return false;
		}
		pOut->sHost[uHost++] = *pName;
	}
	pOut->uPort = pOut->bSecure ? 443 : 80;
	if(pName + 1 < pPath) //A ":" without a number is allowed.
	{
		pOut->uPort = 0;
		for(pName++; pName < pPath; pName++)
		{
			if(!isdigit(*pName) || pOut->uPort > 65535)
			{
				return false;
			}
			pOut->uPort = pOut->uPort * 10 + (uint)(*pName - '0');
		}
	}
	if(!uHost || !pOut->uPort || pOut->uPort > 65535)
	{
		return false;
	}

	//What does not belong into an address would end up in the request.
	uint uOut = 0;
	if(*pPath != '/')
	{
		pOut->sPath[uOut++] = '/';
	}
	for(; *pPath && *pPath != '#'; pPath++)
	{
		if(uOut + 4 > URL_MAX)
		{
			return false;
		}
		if((byte)*pPath <= ' ' || (byte)*pPath >= 0x7F)
		{
			pOut->sPath[uOut++] = '%';
			pOut->sPath[uOut++] = gHex[(byte)*pPath >> 4];
			pOut->sPath[uOut++] = gHex[(byte)*pPath & 15];
		}
		else{
			pOut->sPath[uOut++] = *pPath;
		}
	}
	pOut->sPath[uOut] = '\0';
	return true;
}

void Url::Format(const WEBADDRESS *pAddress, char *sOut, uint uSize)
{
	char sPort[16] = "";
	if(pAddress->uPort != (pAddress->bSecure ? 443u : 80u))
	{
		snprintf(sPort, sizeof(sPort), ":%u", pAddress->uPort);
	}
	snprintf(sOut, uSize, "%s%s%s%s", pAddress->bSecure ? "https://" : "http://", pAddress->sHost, sPort, pAddress->sPath);
}

bool Url::SameServer(const WEBADDRESS *pFirst, const WEBADDRESS *pSecond)
{
	return pFirst->bSecure == pSecond->bSecure && pFirst->uPort == pSecond->uPort && strcmpi(pFirst->sHost, pSecond->sHost) == 0;
}

const char *Url::Fragment(const char *sUrl)
{
	const int iFragment = IndexOf(sUrl, '#');
	return (iFragment >= 0) ? sUrl + iFragment + 1 : NULL;
}

bool Url::SamePage(const char *sUrl, const char *sOther)
{
	while(*sUrl && *sUrl != '#' && *sUrl == *sOther)
	{
		sUrl++;
		sOther++;
	}
	return (!*sUrl || *sUrl == '#') && (!*sOther || *sOther == '#');
}

void Url::FileName(const char *sUrl, char *sOut, uint uSize)
{
	const char *pPath = sUrl + PathStart(sUrl);
	const char *pName = pPath;
	for(; *pPath && *pPath != '?' && *pPath != '#'; pPath++)
	{
		if(*pPath == '/')
		{
			pName = pPath + 1;
		}
	}
	uint uLength = 0;
	for(; pName < pPath && uLength < uSize - 1; pName++)
	{
		const bool bAllowed = IsLetterOrDigit(*pName) || *pName == '.' || *pName == '-' || *pName == '_' || *pName == '(' || *pName == ')';
		sOut[uLength++] = bAllowed ? *pName : '_';
	}
	sOut[uLength] = '\0';
	if(!uLength || sOut[0] == '.')
	{
		CopyText(sOut, uSize, "page.html");
	}
}

void Url::Encode(TextBuffer *pOut, const char *sText)
{
	for(; *sText; sText++)
	{
		if(IsLetterOrDigit(*sText) || *sText == '-' || *sText == '_' || *sText == '.' || *sText == '*')
		{
			pOut->Add(*sText);
		}
		else if(*sText == ' ')
		{
			pOut->Add('+');
		}
		else if(*sText == '\n')
		{
			pOut->Add("%0D%0A");
		}
		else{
			TextBuffer Bytes;
			Charset::AddUTF8(&Bytes, Charset::FromFont((byte)*sText));
			for(uint uByte = 0; uByte < Bytes.Length(); uByte++)
			{
				AddPercent(pOut, Bytes.Text()[uByte]);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
