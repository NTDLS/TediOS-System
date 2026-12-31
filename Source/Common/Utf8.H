////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _UTF8_H_
#define _UTF8_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Text is UTF-8 everywhere in TightOS. This reads and writes its characters, and knows code page 437, which the font of the BIOS and
        the text mode of VGA have.

    Lengths and positions in a text are in bytes. To go over it by characters:

        for(uint uByte = 0; uByte < uLength; )
        {
            const uint uCharacter = Utf8Next(sText, &uByte, uLength);	//A code point.
        }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define UTF8_MAX_BYTES		4			//Of one character.
#define UTF8_REPLACEMENT	0xFFFDu		//Stands for bytes that are no UTF-8.
#define UNICODE_LAST		0x10FFFFu

//Whether this byte goes on with a character, and does not start one.
inline bool Utf8IsContinuation(char cByte)
{
	return ((byte)cByte & 0xC0) == 0x80;
}

//The character that starts at *puByte, which moves behind it. uLength is that of the text: nothing after it is read. Without a length
//	the text ends with a 0, which is returned as the character 0. Damage gives UTF8_REPLACEMENT for one byte.
inline uint Utf8Next(const char *sText, uint *puByte, uint uLength = 0xFFFFFFFFu)
{
	const uint uAt = *puByte;
	if(uAt >= uLength)
	{
		return 0;
	}
	const byte *pText = (const byte *)sText + uAt;
	const byte uFirst = pText[0];
	*puByte = uAt + 1;
	if(uFirst < 0x80)
	{
		return uFirst;
	}
	const uint uMore = (uFirst >= 0xF0) ? 3 : (uFirst >= 0xE0) ? 2 : 1;
	if(uFirst < 0xC2 || uFirst > 0xF4 || uMore >= uLength - uAt)
	{
		return UTF8_REPLACEMENT;
	}
	uint uCode = uFirst & (0x3F >> uMore);
	for(uint uNext = 1; uNext <= uMore; uNext++) //A 0 ends this too.
	{
		if((pText[uNext] & 0xC0) != 0x80)
		{
			return UTF8_REPLACEMENT;
		}
		uCode = (uCode << 6) | (pText[uNext] & 0x3F);
	}
	//Not more bytes than needed, and no halves of UTF-16.
	if(uCode < ((uMore == 1) ? 0x80u : (uMore == 2) ? 0x800u : 0x10000u) || uCode > UNICODE_LAST || (uCode >= 0xD800 && uCode <= 0xDFFF))
	{
		return UTF8_REPLACEMENT;
	}
	*puByte = uAt + 1 + uMore;
	return uCode;
}

//Writes a character to sOut, which has room for UTF8_MAX_BYTES, and returns how many bytes it is. No 0 is added.
inline uint Utf8Encode(uint uCode, char *sOut)
{
	if(uCode > UNICODE_LAST || (uCode >= 0xD800 && uCode <= 0xDFFF))
	{
		uCode = UTF8_REPLACEMENT;
	}
	if(uCode < 0x80)
	{
		sOut[0] = (char)uCode;
		return 1;
	}
	const uint uBytes = (uCode < 0x800) ? 2 : (uCode < 0x10000) ? 3 : 4;
	for(uint uByte = uBytes - 1; uByte > 0; uByte--)
	{
		sOut[uByte] = (char)(0x80 | (uCode & 0x3F));
		uCode >>= 6;
	}
	sOut[0] = (char)((0xF00 >> uBytes) | uCode);
	return uBytes;
}

//Where the character before this position starts.
inline uint Utf8Before(const char *sText, uint uByte)
{
	for(uint uBack = 1; uBack <= UTF8_MAX_BYTES && uBack <= uByte; uBack++)
	{
		if(!Utf8IsContinuation(sText[uByte - uBack]))
		{
			return uByte - uBack;
		}
	}
	return uByte ? uByte - 1 : 0;
}

//How many characters the first uBytes bytes of a text are, or all of it up to its 0.
inline uint Utf8Length(const char *sText, uint uBytes = 0xFFFFFFFFu)
{
	uint uCharacters = 0;
	for(uint uByte = 0; uByte < uBytes && sText[uByte]; uByte++)
	{
		uCharacters += Utf8IsContinuation(sText[uByte]) ? 0 : 1;
	}
	return uCharacters;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Code page 437.

//The character of Unicode for a byte of code page 437, with the pictures that it has for the bytes below a space.
inline uint Cp437ToUnicode(byte uByte)
{
	static const ushort First[32] = {
		0x0020, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,
		0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC
	};
	static const ushort Last[129] = { 0x2302,
		0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
		0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
		0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
		0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
		0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
		0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
		0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4, 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
		0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0
	};
	return (uByte < 32) ? First[uByte] : (uByte < 127) ? uByte : Last[uByte - 127];
}

//The byte of code page 437 that looks like a character, or '?' if there is none.
inline byte UnicodeToCp437(uint uCode)
{
	if(uCode >= 32 && uCode < 127)
	{
		return (byte)uCode;
	}
	for(uint uByte = 1; uByte < 256; uByte++)
	{
		if(Cp437ToUnicode((byte)uByte) == uCode)
		{
			return (byte)uByte;
		}
	}
	//What looks like it, for what a text screen does not have.
	static const struct {
	ushort uFirst;
	const char *sSame;
} Similar[] = {
	{ 0x2010, "------" }, { 0x2018, "''''\"\"\"\"" }, { 0x2026, "." }, { 0x2032, "'\"" }, { 0x2039, "<>" }, { 0x2212, "-" }, { 0x2044, "/" },
	{ 0x2713, "\xFB\xFB" }, { 0x2717, "xx" }, { 0x276F, ">" }, { 0x25CF, "\x07" }, { 0x25AA, "\xFE\xFE" }, { 0x25B6, "\x10\x10\x10" },
	{ 0x25C0, "\x11\x11\x11" }, { 0x25C6, "\x04\x04" }, { 0x2605, "**" }, { 0x2581, "____\xDC\xDC\xDC" }, { 0x2589, "\xDB\xDB\xDB" },
	{ 0x00A9, "c" }, { 0x00AE, "r" }, { 0x00B4, "'" }, { 0x00D7, "x" }, { 0x00D8, "O" }, { 0x00F8, "o" }, { 0x00C0, "AAAA" }, { 0x00C8, "E" },
	{ 0x00CA, "EEIIII" }, { 0x00D2, "OOOO" }, { 0x00D9, "UUU" }, { 0x00E3, "a" }, { 0x00F5, "o" }, { 0x20AC, "E" }, { 0x2122, "t" },
	//Lines: heavy, dashed and round ones as the light ones.
	{ 0x2501, "\xC4\xB3\xB3\xC4\xC4\xB3\xB3\xC4\xC4\xB3\xB3" }, { 0x250D, "\xDA\xDA\xDA" }, { 0x2511, "\xBF\xBF\xBF" }, { 0x2515, "\xC0\xC0\xC0" },
	{ 0x2519, "\xD9\xD9\xD9" }, { 0x251D, "\xC3\xC3\xC3\xC3\xC3\xC3\xC3" }, { 0x2525, "\xB4\xB4\xB4\xB4\xB4\xB4\xB4" },
	{ 0x252D, "\xC2\xC2\xC2\xC2\xC2\xC2\xC2" }, { 0x2535, "\xC1\xC1\xC1\xC1\xC1\xC1\xC1" },
	{ 0x253D, "\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC5\xC4\xC4\xB3\xB3" }, { 0x256D, "\xDA\xBF\xD9\xC0" },
	{ 0x2574, "\xC4\xB3\xC4\xB3\xC4\xB3\xC4\xB3\xC4\xB3\xC4\xB3" }
};

	for(uint uRange = 0; uRange < sizeof(Similar) / sizeof(Similar[0]); uRange++)
	{
		const uint uAt = uCode - Similar[uRange].uFirst;
		for(uint uCharacter = 0; uCode >= Similar[uRange].uFirst && Similar[uRange].sSame[uCharacter]; uCharacter++)
		{
			if(uCharacter == uAt)
			{
				return (byte)Similar[uRange].sSame[uAt];
			}
		}
	}
	return '?';
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
