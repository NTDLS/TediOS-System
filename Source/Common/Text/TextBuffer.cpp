////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_TEXTBUFFER_CPP_
#define _TEXT_TEXTBUFFER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TextBuffer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextBuffer::TextBuffer(void)
{
	this->pText = NULL;
	this->uLength = 0;
	this->uSize = 0;
}

TextBuffer::~TextBuffer(void)
{
	free(this->pText);
}

//It doubles, so that adding many small pieces stays fast. There is always room for the null.
bool TextBuffer::Reserve(uint uMore)
{
	const uint uNeeded = this->uLength + uMore + 1;
	if(uNeeded <= this->uSize)
	{
		return true;
	}
	uint uNew = this->uSize ? this->uSize * 2 : 64;
	if(uNew < uNeeded)
	{
		uNew = uNeeded;
	}
	char *pNew = (char *)realloc(this->pText, uNew);
	if(!pNew)
	{
		return false;
	}
	this->pText = pNew;
	this->uSize = uNew;
	return true;
}

void TextBuffer::Add(const char *pText, uint uLength)
{
	if(this->Reserve(uLength))
	{
		memcpy(this->pText + this->uLength, pText, uLength);
		this->uLength += uLength;
		this->pText[this->uLength] = '\0';
	}
}

void TextBuffer::Add(const char *sText)
{
	this->Add(sText, strlen(sText));
}

void TextBuffer::Add(char cChar)
{
	this->Add(&cChar, 1);
}

void TextBuffer::AddNumber(uint uValue)
{
	char sNumber[16];
	snprintf(sNumber, sizeof(sNumber), "%u", uValue);
	this->Add(sNumber);
}

void TextBuffer::AddHtml(const char *sText)
{
	const char *pEnd = sText + strlen(sText);
	while(sText < pEnd)
	{
		const uint uCode = Charset::NextUTF8(&sText, pEnd);
		if(uCode >= 128 || uCode == '&' || uCode == '<' || uCode == '>' || uCode == '"')
		{
			this->Add("&#");
			this->AddNumber(uCode);
			this->Add(';');
		}
		else{
			this->Add((char)uCode);
		}
	}
}

void TextBuffer::Clear(void)
{
	this->Cut(0);
}

void TextBuffer::Cut(uint uLength)
{
	if(this->pText && uLength <= this->uLength)
	{
		this->uLength = uLength;
		this->pText[uLength] = '\0';
	}
}

char *TextBuffer::Take(void)
{
	char *pTaken = this->pText;
	this->pText = NULL;
	this->uLength = 0;
	this->uSize = 0;
	return pTaken;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *CopyString(const char *sText)
{
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
	}
	return sCopy;
}

void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText, uSize - 1);
	sOut[uSize - 1] = '\0';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//0x80 to 0x9F of Windows-1252, the rest is the same as Unicode.
static const ushort gWindows[32] = {
	0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
	0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178
};

//The names of characters in HTML, like &eacute;.
static const struct {
	const char *sName;
	ushort uCode;
} gEntities[] = {
	{ "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 }, { "AMP", '&' }, { "LT", '<' },
	{ "GT", '>' }, { "QUOT", '"' }, { "iexcl", 0xA1 }, { "cent", 0xA2 }, { "pound", 0xA3 }, { "curren", 0xA4 }, { "yen", 0xA5 },
	{ "brvbar", 0xA6 }, { "sect", 0xA7 }, { "uml", 0xA8 }, { "copy", 0xA9 }, { "ordf", 0xAA }, { "laquo", 0xAB }, { "not", 0xAC },
	{ "shy", 0xAD }, { "reg", 0xAE }, { "macr", 0xAF }, { "deg", 0xB0 }, { "plusmn", 0xB1 }, { "sup2", 0xB2 }, { "sup3", 0xB3 },
	{ "acute", 0xB4 }, { "micro", 0xB5 }, { "para", 0xB6 }, { "middot", 0xB7 }, { "cedil", 0xB8 }, { "sup1", 0xB9 }, { "ordm", 0xBA },
	{ "raquo", 0xBB }, { "frac14", 0xBC }, { "frac12", 0xBD }, { "frac34", 0xBE }, { "iquest", 0xBF }, { "Agrave", 0xC0 },
	{ "Aacute", 0xC1 }, { "Acirc", 0xC2 }, { "Atilde", 0xC3 }, { "Auml", 0xC4 }, { "Aring", 0xC5 }, { "AElig", 0xC6 }, { "Ccedil", 0xC7 },
	{ "Egrave", 0xC8 }, { "Eacute", 0xC9 }, { "Ecirc", 0xCA }, { "Euml", 0xCB }, { "Igrave", 0xCC }, { "Iacute", 0xCD }, { "Icirc", 0xCE },
	{ "Iuml", 0xCF }, { "ETH", 0xD0 }, { "Ntilde", 0xD1 }, { "Ograve", 0xD2 }, { "Oacute", 0xD3 }, { "Ocirc", 0xD4 }, { "Otilde", 0xD5 },
	{ "Ouml", 0xD6 }, { "times", 0xD7 }, { "Oslash", 0xD8 }, { "Ugrave", 0xD9 }, { "Uacute", 0xDA }, { "Ucirc", 0xDB }, { "Uuml", 0xDC },
	{ "Yacute", 0xDD }, { "szlig", 0xDF }, { "agrave", 0xE0 }, { "aacute", 0xE1 }, { "acirc", 0xE2 }, { "atilde", 0xE3 }, { "auml", 0xE4 },
	{ "aring", 0xE5 }, { "aelig", 0xE6 }, { "ccedil", 0xE7 }, { "egrave", 0xE8 }, { "eacute", 0xE9 }, { "ecirc", 0xEA }, { "euml", 0xEB },
	{ "igrave", 0xEC }, { "iacute", 0xED }, { "icirc", 0xEE }, { "iuml", 0xEF }, { "eth", 0xF0 }, { "ntilde", 0xF1 }, { "ograve", 0xF2 },
	{ "oacute", 0xF3 }, { "ocirc", 0xF4 }, { "otilde", 0xF5 }, { "ouml", 0xF6 }, { "divide", 0xF7 }, { "oslash", 0xF8 }, { "ugrave", 0xF9 },
	{ "uacute", 0xFA }, { "ucirc", 0xFB }, { "uuml", 0xFC }, { "yacute", 0xFD }, { "yuml", 0xFF }, { "OElig", 0x152 }, { "oelig", 0x153 },
	{ "Scaron", 0x160 }, { "scaron", 0x161 }, { "ensp", 0x2002 }, { "emsp", 0x2003 }, { "thinsp", 0x2009 }, { "zwnj", 0x200C },
	{ "zwj", 0x200D }, { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "sbquo", 0x201A },
	{ "ldquo", 0x201C }, { "rdquo", 0x201D }, { "bdquo", 0x201E }, { "dagger", 0x2020 }, { "Dagger", 0x2021 }, { "bull", 0x2022 },
	{ "hellip", 0x2026 }, { "permil", 0x2030 }, { "prime", 0x2032 }, { "lsaquo", 0x2039 }, { "rsaquo", 0x203A }, { "euro", 0x20AC },
	{ "trade", 0x2122 }, { "larr", 0x2190 }, { "uarr", 0x2191 }, { "rarr", 0x2192 }, { "darr", 0x2193 }, { "harr", 0x2194 },
	{ "minus", 0x2212 }, { "infin", 0x221E }, { "asymp", 0x2248 }, { "ne", 0x2260 }, { "equiv", 0x2261 }, { "le", 0x2264 }, { "ge", 0x2265 },
	{ "spades", 0x2660 }, { "clubs", 0x2663 }, { "hearts", 0x2665 }, { "diams", 0x2666 }, { "alpha", 0x3B1 }, { "beta", 0x3B2 },
	{ "gamma", 0x3B3 }, { "delta", 0x3B4 }, { "epsilon", 0x3B5 }, { "lambda", 0x3BB }, { "mu", 0x3BC }, { "pi", 0x3C0 }, { "sigma", 0x3C3 },
	{ "tau", 0x3C4 }, { "phi", 0x3C6 }, { "omega", 0x3C9 }, { "Omega", 0x3A9 }, { "Sigma", 0x3A3 }, { "radic", 0x221A }
};

uint Charset::FromWindows(byte uByte)
{
	return (uByte >= 0x80 && uByte < 0xA0) ? gWindows[uByte - 0x80] : uByte;
}

uint Charset::NextUTF8(const char **ppText, const char *pEnd)
{
	const byte *pText = (const byte *)*ppText;
	const uint uFirst = pText[0];
	const uint uMore = (uFirst >= 0xC2 && uFirst < 0xE0) ? 1 : (uFirst >= 0xE0 && uFirst < 0xF0) ? 2 : (uFirst >= 0xF0 && uFirst < 0xF5) ? 3 : 0;
	uint uCode = uFirst & (0x3F >> uMore);
	for(uint uByte = 1; uByte <= uMore; uByte++)
	{
		if(*ppText + uByte >= pEnd || (pText[uByte] & 0xC0) != 0x80)
		{
			(*ppText)++;
			return FromWindows((byte)uFirst); //Cut off, or not UTF-8 at all.
		}
		uCode = (uCode << 6) | (pText[uByte] & 0x3F);
	}
	*ppText += uMore + 1;
	return uMore ? uCode : FromWindows((byte)uFirst);
}

uint Charset::Entity(const char **ppText, const char *pTextEnd)
{
	const char *pText = *ppText + 1;
	if(pText < pTextEnd && *pText == '#')
	{
		pText++;
		const bool bHex = pText < pTextEnd && ToLower(*pText) == 'x';
		pText += bHex ? 1 : 0;
		uint uCode = 0;
		uint uDigits = 0;
		for(; pText < pTextEnd && (bHex ? isxdigit(*pText) : isdigit(*pText)) && uDigits < 8; pText++, uDigits++)
		{
			const char cDigit = ToLower(*pText);
			uCode = uCode * (bHex ? 16 : 10) + (isdigit(cDigit) ? cDigit - '0' : cDigit - 'a' + 10);
		}
		if(!uDigits)
		{
			return 0;
		}
		*ppText = pText + ((pText < pTextEnd && *pText == ';') ? 1 : 0);
		return (uCode >= 0x80 && uCode < 0xA0) ? Charset::FromWindows((byte)uCode) : uCode ? uCode : '?';
	}

	char sName[12];
	uint uLength = 0;
	while(pText < pTextEnd && IsLetterOrDigit(*pText) && uLength < sizeof(sName) - 1)
	{
		sName[uLength++] = *pText++;
	}
	sName[uLength] = '\0';
	const bool bEnded = pText < pTextEnd && *pText == ';';
	for(uint uEntity = 0; uLength && uEntity < sizeof(gEntities) / sizeof(gEntities[0]); uEntity++)
	{
		//Without the ";" only the old ones count, so that most addresses with a "&" stay as they are.
		if(strcmp(gEntities[uEntity].sName, sName) == 0 && (bEnded || gEntities[uEntity].uCode < 0x100))
		{
			*ppText = pText + (bEnded ? 1 : 0);
			return gEntities[uEntity].uCode;
		}
	}
	return 0;
}

void Charset::AddText(TextBuffer *pOut, uint uCode)
{
	AddUTF8(pOut, (uCode < ' ' || (uCode >= 0x7F && uCode < 0xA0)) ? ' ' : uCode);
}

void Charset::AddUTF8(TextBuffer *pOut, uint uCode)
{
	if(uCode < 0x80)
	{
		pOut->Add((char)uCode);
	}
	else if(uCode < 0x800)
	{
		pOut->Add((char)(0xC0 | (uCode >> 6)));
		pOut->Add((char)(0x80 | (uCode & 0x3F)));
	}
	else if(uCode < 0x10000)
	{
		pOut->Add((char)(0xE0 | (uCode >> 12)));
		pOut->Add((char)(0x80 | ((uCode >> 6) & 0x3F)));
		pOut->Add((char)(0x80 | (uCode & 0x3F)));
	}
	else if(uCode < 0x110000)
	{
		pOut->Add((char)(0xF0 | (uCode >> 18)));
		pOut->Add((char)(0x80 | ((uCode >> 12) & 0x3F)));
		pOut->Add((char)(0x80 | ((uCode >> 6) & 0x3F)));
		pOut->Add((char)(0x80 | (uCode & 0x3F)));
	}
}

void Charset::ToText(TextBuffer *pOut, const char *sText)
{
	const char *pEnd = sText + strlen(sText);
	while(sText < pEnd)
	{
		const uint uCode = NextUTF8(&sText, pEnd);
		if(uCode == '\t' || uCode == '\n' || uCode == '\r')
		{
			pOut->Add((char)uCode);
		}
		else{
			AddText(pOut, uCode);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
