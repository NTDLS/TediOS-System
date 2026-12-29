////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FONTS_FONT_CPP_
#define _FONTS_FONT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Font.h. stb_truetype.h does the real work: see README.txt.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#pragma GCC optimize ("O2")

#include "../STDLib.H"
#include "../sprintf.H"
#include "../Float.H"
#include "../Application/API.h"
#include "Font.h"
#include "../Utf8.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//SSE2 has an instruction for it.
static double SquareRoot(double dValue)
{
	double dRoot;
	__asm__("sqrtsd %1, %0" : "=x"(dRoot) : "x"(dValue));
	return dRoot;
}

//Only the functions that are used here are compiled in, and those do not need the last three.
#define STBTT_ifloor(x)		((int)floor(x))
#define STBTT_iceil(x)		((int)ceil(x))
#define STBTT_sqrt(x)		SquareRoot(x)
#define STBTT_fabs(x)		fabs(x)
#define STBTT_malloc(x, u)	((void)(u), malloc(x))
#define STBTT_free(x, u)	((void)(u), free(x))
#define STBTT_assert(x)		((void)0)
#define STBTT_strlen(x)		strlen(x)
#define STBTT_memcpy		memcpy
#define STBTT_memset		memset
#define STBTT_pow(x, y)		(0.0)
#define STBTT_fmod(x, y)	(0.0)
#define STBTT_cos(x)		(0.0)
#define STBTT_acos(x)		(0.0)

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#pragma GCC diagnostic pop

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FONTS_DIRECTORY		"System\\Fonts"
#define FONT_EXTENSION		".ttf"
#define BOLD_ENDING			"_Bold"
#define FALLBACK_FONT		"DejaVuSansMono"	//For the characters that a font does not have. It has many.
#define MAX_FONT_FILE		(16 * 1024 * 1024)
#define MAX_GLYPH			1024	//Pixels. No character comes close to it.
#define PIXELS_PER_INCH		96
#define POINTS_PER_INCH		72
#define TABLE_ENTRY_SIZE	16		//In the list of tables at the start of a font, after FIRST_TABLE bytes.
#define FIRST_TABLE			12
#define TABLE_HEAD			0x68656164	//"head"

//The file of a font, which all its sizes use.
typedef struct _tag_Font_Face {
	char sFile[FONT_MAX_NAME + 8];	//Without the directory and the extension.
	byte *pData;
	stbtt_fontinfo Info;
	struct _tag_Font_Face *pNext;
} FONTFACE;

//All zero at the start: no constructors.
static Mutex FontsLock;
static FONTFACE *pFaceList;
static Font *pFontList;

//For what is not negative.
static int Round(float fValue)
{
	return STBTT_ifloor(fValue + 0.5f);
}

//"Cascadia Mono" is "CascadiaMono". Only letters, digits and _, so that a name can not leave the directory of the fonts.
static bool FileOfName(const char *sName, char *sOut)
{
	int iLength = 0;
	for(; sName && *sName; sName++)
	{
		const char c = *sName;
		if(c == ' ')
		{
			continue;
		}
		if(iLength >= FONT_MAX_NAME - 1 || !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return false;
		}
		sOut[iLength++] = c;
	}
	sOut[iLength] = '\0';
	return iLength > 0;
}

//The complete path of the file of a font. False when there is no directory with fonts.
static bool PathOf(const char *sFile, char *sOut)
{
	char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile(FONTS_DIRECTORY, sDirectory))
	{
		return false;
	}
	return snprintf(sOut, APPLICATION_MAX_PATH, "%s\\%s" FONT_EXTENSION, sDirectory, sFile) < APPLICATION_MAX_PATH;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The sum of a table, as the font has it in its list of tables.
static uint ChecksumOf(byte *pTable, uint uLength)
{
	uint uSum = 0;
	uint uByte = 0;
	for(; uByte + 4 <= uLength; uByte += 4)
	{
		uSum += ttULONG(pTable + uByte);
	}
	for(uint uShift = 24; uByte < uLength; uByte++, uShift -= 8)
	{
		uSum += (uint)pTable[uByte] << uShift;
	}
	return uSum;
}

//Whether every table is in the file, without a change. stb_truetype trusts the file, so a damaged one would read past its end, and no
//	form could be opened when it is the font of the user.
static bool IsUndamaged(const byte *pData, uint uSize)
{
	if(uSize < FIRST_TABLE)
	{
		return false;
	}
	const uint uTables = ttUSHORT((byte *)pData + 4);
	if(FIRST_TABLE + uTables * TABLE_ENTRY_SIZE > uSize)
	{
		return false;
	}
	for(uint uTable = 0; uTable < uTables; uTable++)
	{
		byte *pEntry = (byte *)pData + FIRST_TABLE + uTable * TABLE_ENTRY_SIZE;
		const uint uOffset = ttULONG(pEntry + 8);
		const uint uLength = ttULONG(pEntry + 12);
		if(uOffset > uSize || uLength > uSize - uOffset)
		{
			return false;
		}
		//Not of "head", which has a sum of the whole file: fonts, like Roboto, do not agree on how that one counts.
		const bool bHead = (ttULONG(pEntry) == TABLE_HEAD);
		if(!bHead && ChecksumOf((byte *)pData + uOffset, uLength) != ttULONG(pEntry + 4))
		{
			return false;
		}
	}
	return true;
}

static void FreeFace(FONTFACE *pFace)
{
	free(pFace->pData);
	free(pFace);
}

//Reads the file of a font. NULL if it is not there, or not a font. FreeFace() it.
static FONTFACE *ReadFace(const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	File Input;
	if(strlen(sFile) >= sizeof(((FONTFACE *)0)->sFile) || !PathOf(sFile, sPath) || !Input.Open(sPath, FILE_READ) || Input.Size() > MAX_FONT_FILE)
	{
		return NULL;
	}
	const uint uSize = (uint)Input.Size();
	FONTFACE *pFace = (FONTFACE *)malloc(sizeof(FONTFACE));
	if(!pFace)
	{
		return NULL;
	}
	memset(pFace, 0, sizeof(FONTFACE));
	strcpy(pFace->sFile, sFile);
	pFace->pData = (byte *)malloc(uSize + 1);
	if(!pFace->pData || Input.Read(pFace->pData, uSize) != uSize || !IsUndamaged(pFace->pData, uSize)
		|| !stbtt_InitFont(&pFace->Info, pFace->pData, 0))
	{
		FreeFace(pFace);
		return NULL;
	}
	return pFace;
}

//The font with this file, if it was read before. The lock must be held.
static FONTFACE *FindFace(const char *sFile)
{
	FONTFACE *pFace = pFaceList;
	while(pFace && strcmpi(pFace->sFile, sFile) != 0)
	{
		pFace = pFace->pNext;
	}
	return pFace;
}

//The same, but reads it when it was not. The lock must be held.
static FONTFACE *GetFace(const char *sFile)
{
	FONTFACE *pFace = FindFace(sFile);
	if(!pFace)
	{
		pFace = ReadFace(sFile);
		if(pFace)
		{
			pFace->pNext = pFaceList;
			pFaceList = pFace;
		}
	}
	return pFace;
}

//In the units of the font.
static int AdvanceOf(const stbtt_fontinfo *pInfo, int iCodePoint)
{
	int iAdvance;
	int iBearing;
	stbtt_GetCodepointHMetrics(pInfo, iCodePoint, &iAdvance, &iBearing);
	return iAdvance;
}

static bool IsFixed(const stbtt_fontinfo *pInfo)
{
	const int iAdvance = AdvanceOf(pInfo, 'W');
	return iAdvance > 0 && AdvanceOf(pInfo, 'i') == iAdvance && AdvanceOf(pInfo, '.') == iAdvance;
}

static float ScaleOf(const stbtt_fontinfo *pInfo, int iSize)
{
	return stbtt_ScaleForMappingEmToPixels(pInfo, (float)(iSize * PIXELS_PER_INCH) / POINTS_PER_INCH);
}

//The name that the font has in its file. The name of the file when Get() would not find the font by it.
static void NameOf(const FONTFACE *pFace, char *sOut)
{
	int iBytes = 0;
	const char *pName = stbtt_GetFontNameString(&pFace->Info, &iBytes, STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
		STBTT_MS_LANG_ENGLISH, 1);
	int iLength = 0;
	for(int iByte = 0; pName && iByte + 1 < iBytes && iLength < FONT_MAX_NAME - 1; iByte += 2)
	{
		sOut[iLength++] = pName[iByte] ? '?' : pName[iByte + 1]; //UTF-16, the high byte is first.
	}
	sOut[iLength] = '\0';

	char sFile[FONT_MAX_NAME];
	if(!FileOfName(sOut, sFile) || strcmpi(sFile, pFace->sFile) != 0)
	{
		strncpy(sOut, pFace->sFile, FONT_MAX_NAME - 1);
		sOut[FONT_MAX_NAME - 1] = '\0';
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Font *Font::Get(const char *sName, int iSize, bool bBold)
{
	char sFile[FONT_MAX_NAME];
	if(!FileOfName(sName, sFile) || iSize < FONT_MIN_SIZE || iSize > FONT_MAX_SIZE)
	{
		return NULL;
	}
	MutexGuard Guard(&FontsLock);

	FONTFACE *pFace = NULL;
	if(bBold)
	{
		char sBold[FONT_MAX_NAME + 8];
		snprintf(sBold, sizeof(sBold), "%s" BOLD_ENDING, sFile);
		pFace = GetFace(sBold);
		bBold = pFace != NULL;
	}
	pFace = pFace ? pFace : GetFace(sFile);
	if(!pFace)
	{
		return NULL;
	}
	for(Font *pFont = pFontList; pFont; pFont = pFont->pNext)
	{
		char sOther[FONT_MAX_NAME];
		if(pFont->iSize == iSize && pFont->bBold == bBold && FileOfName(pFont->sName, sOther) && strcmpi(sOther, sFile) == 0)
		{
			return pFont;
		}
	}

	Font *pFont = new Font();
	if(!pFont)
	{
		return NULL;
	}
	strncpy(pFont->sName, sName, FONT_MAX_NAME - 1);
	pFont->sName[FONT_MAX_NAME - 1] = '\0';
	pFont->iSize = iSize;
	pFont->bBold = bBold;
	const bool bRendered = pFont->Render(&pFace->Info);
	if(!bRendered)
	{
		delete pFont;
		return NULL;
	}
	pFont->pNext = pFontList;
	pFontList = pFont;
	return pFont;
}

//Makes the pictures of the characters of ASCII at once: threads need no lock to draw those. The lock must be held.
bool Font::Render(const void *pFontInfo)
{
	const stbtt_fontinfo *pFontFile = (const stbtt_fontinfo *)pFontInfo;
	const float fScale = ScaleOf(pFontFile, this->iSize);
	int iAscent;
	int iDescent;	//Below the line, so it is negative.
	int iGap;
	stbtt_GetFontVMetrics(pFontFile, &iAscent, &iDescent, &iGap);
	this->pInfo = pFontFile;
	this->iBaseLine = STBTT_iceil(iAscent * fScale);
	this->iHeight = this->iBaseLine + STBTT_iceil(-iDescent * fScale) + ((iGap > 0) ? Round(iGap * fScale) : 0);

	//Characters start at a whole pixel. With a fixed width they are made a little wider or narrower for it, so that lines of characters
	//	for drawing have no gaps.
	this->bFixedWidth = IsFixed(pFontFile);
	this->fScaleX = fScale;
	this->fScaleY = fScale;
	this->iFixedAdvance = 0;
	if(this->bFixedWidth)
	{
		const int iAdvance = AdvanceOf(pFontFile, 'W');
		this->iFixedAdvance = Round(iAdvance * fScale);
		this->iFixedAdvance = (this->iFixedAdvance < 1) ? 1 : this->iFixedAdvance;
		this->fScaleX = (float)this->iFixedAdvance / iAdvance;
	}

	memset(this->pCache, 0, sizeof(this->pCache));
	for(uint uCharacter = 0; uCharacter < FONT_CHARACTERS; uCharacter++)
	{
		this->MakeGlyph(uCharacter, &this->Glyphs[uCharacter]);
	}
	return true;
}

//The picture of a character. Without memory it has none. The lock must be held.
void Font::MakeGlyph(uint uCharacter, FONTGLYPH *pGlyph) const
{
	const stbtt_fontinfo *pSource = (const stbtt_fontinfo *)this->pInfo;
	float fX = this->fScaleX;
	float fY = this->fScaleY;
	int iGlyph = (uCharacter < 32) ? 0 : stbtt_FindGlyphIndex(pSource, uCharacter);
	if(iGlyph == 0 && uCharacter >= 32)
	{
		FONTFACE *pFallback = GetFace(FALLBACK_FONT);
		const int iOther = pFallback ? stbtt_FindGlyphIndex(&pFallback->Info, uCharacter) : 0;
		if(iOther)
		{
			pSource = &pFallback->Info;
			iGlyph = iOther;
			fY = ScaleOf(pSource, this->iSize);
			const int iOtherAdvance = AdvanceOf(pSource, 'W');
			fX = (this->bFixedWidth && iOtherAdvance > 0) ? (float)this->iFixedAdvance / iOtherAdvance : fY;
		}
	}
	int iAdvance;
	int iBearing;
	stbtt_GetGlyphHMetrics(pSource, iGlyph, &iAdvance, &iBearing);

	memset(pGlyph, 0, sizeof(FONTGLYPH));
	pGlyph->iAdvance = (short)(this->bFixedWidth ? this->iFixedAdvance : Round(iAdvance * fX));
	if(uCharacter < 32)
	{
		return; //Not the box of a missing character: these are rarely meant to be seen.
	}
	int iLeft;
	int iTop;
	int iRight;
	int iBottom;
	stbtt_GetGlyphBitmapBox(pSource, iGlyph, fX, fY, &iLeft, &iTop, &iRight, &iBottom);
	if(iRight - iLeft > MAX_GLYPH || iBottom - iTop > MAX_GLYPH || iLeft < -MAX_GLYPH || iTop < -MAX_GLYPH || iRight > MAX_GLYPH || iBottom > MAX_GLYPH)
	{
		return; //The file is damaged.
	}
	pGlyph->iLeft = (short)iLeft;
	pGlyph->iTop = (short)(this->iBaseLine + iTop);
	const int iWidth = iRight - iLeft;
	const int iRows = iBottom - iTop;
	byte *pPicture = (iWidth > 0 && iRows > 0) ? (byte *)calloc(iWidth * iRows, 1) : NULL;
	if(pPicture)
	{
		stbtt_MakeGlyphBitmap(pSource, pPicture, iWidth, iRows, iWidth, fX, fY, iGlyph);
		pGlyph->pAlpha = pPicture;
		pGlyph->iWidth = (short)iWidth;
		pGlyph->iHeight = (short)iRows;
	}
}

const FONTGLYPH *Font::Glyph(uint uCharacter) const
{
	if(uCharacter < FONT_CHARACTERS)
	{
		return &this->Glyphs[uCharacter];
	}
	MutexGuard Guard(&FontsLock);
	CACHED **pList = &this->pCache[uCharacter % FONT_CACHE_LISTS];
	for(CACHED *pKnown = *pList; pKnown; pKnown = pKnown->pNext)
	{
		if(pKnown->uCharacter == uCharacter)
		{
			return &pKnown->Glyph;
		}
	}
	CACHED *pNew = (CACHED *)malloc(sizeof(CACHED));
	if(!pNew)
	{
		return &this->Glyphs['?'];
	}
	pNew->uCharacter = uCharacter;
	this->MakeGlyph(uCharacter, &pNew->Glyph);
	pNew->pNext = *pList;
	*pList = pNew;
	return &pNew->Glyph;
}

int Font::TextWidth(const char *sText, int iLength) const
{
	int iWidth = 0;
	const uint uLength = (iLength < 0) ? 0xFFFFFFFFu : (uint)iLength;
	for(uint uByte = 0; sText && uByte < uLength && sText[uByte] && sText[uByte] != '\n';)
	{
		iWidth += this->Glyph(Utf8Next(sText, &uByte, uLength))->iAdvance;
	}
	return iWidth;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool EndsWith(const char *sName, const char *sEnding)
{
	const uint uName = strlen(sName);
	const uint uEnding = strlen(sEnding);
	return uName > uEnding && strcmpi(sName + uName - uEnding, sEnding) == 0;
}

uint Font::List(FONTINFO *pOut, uint uMaxCount)
{
	char sDirectory[APPLICATION_MAX_PATH];
	if(!FindSystemFile(FONTS_DIRECTORY, sDirectory))
	{
		return 0;
	}
	MutexGuard Guard(&FontsLock);
	uint uCount = 0;
	uint uPosition = 0;
	SYSFILEINFO Entry;
	uint uRead;
	while(uCount < uMaxCount && (uRead = FileSystem::ReadDirectory(sDirectory, &uPosition, &Entry, 1)) != 0 && uRead != FILE_ERROR)
	{
		if((Entry.uAttributes & FILEATTRIB_DIRECTORY) || !EndsWith(Entry.sName, FONT_EXTENSION))
		{
			continue;
		}
		Entry.sName[strlen(Entry.sName) - strlen(FONT_EXTENSION)] = '\0';
		if(EndsWith(Entry.sName, BOLD_ENDING) || strlen(Entry.sName) >= FONT_MAX_NAME)
		{
			continue;
		}
		//One that is not used yet is not kept.
		FONTFACE *pKept = FindFace(Entry.sName);
		FONTFACE *pFace = pKept ? pKept : ReadFace(Entry.sName);
		if(!pFace)
		{
			continue;
		}
		FONTINFO Info;
		NameOf(pFace, Info.sName);
		Info.bFixedWidth = IsFixed(&pFace->Info);
		if(!pKept)
		{
			FreeFace(pFace);
		}
		char sBold[FONT_MAX_NAME + 8];
		char sPath[APPLICATION_MAX_PATH];
		SYSFILEINFO Bold;
		snprintf(sBold, sizeof(sBold), "%s" BOLD_ENDING, Entry.sName);
		Info.bHasBold = PathOf(sBold, sPath) && FileSystem::GetFileInfo(sPath, &Bold);

		uint uAt = uCount++;
		while(uAt > 0 && strcmpi(pOut[uAt - 1].sName, Info.sName) > 0)
		{
			pOut[uAt] = pOut[uAt - 1];
			uAt--;
		}
		pOut[uAt] = Info;
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
