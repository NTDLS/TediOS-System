////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_APPLICATIONICON_CPP_
#define _IMAGING_APPLICATIONICON_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ApplicationIcon, see ApplicationIcon.h. The file can be anything that has the name of an application, so nothing in it is trusted.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Elf.h"
#include "ApplicationIcon.h"
#include "PNG.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SECTIONS		256
#define MAX_NAME_BYTES		(64 * 1024)
#define MAX_ICON_BYTES		(4 * 1024 * 1024)	//Of all sizes together.
#define PNG_WIDTH_PLACE		16					//Where a PNG file has its width, the highest byte first.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A part of the file, for free(). NULL if it is not all there, or larger than uMaximum. There is a 0 after it.
static byte *ReadPart(File *pFile, ui64 uPlace, ui64 uBytes, uint uMaximum)
{
	if(!uBytes || uBytes > uMaximum || !pFile->Seek(uPlace))
	{
		return NULL;
	}
	byte *pData = (byte *)malloc((uint)uBytes + 1);
	if(pData && pFile->Read(pData, (uint)uBytes) != (uint)uBytes)
	{
		free(pData);
		return NULL;
	}
	if(pData)
	{
		pData[uBytes] = 0;
	}
	return pData;
}

//The section with the icons, for free(). NULL if there is none.
static byte *ReadSection(File *pFile, uint *pBytes)
{
	ELFHEADER Header;
	if(pFile->Read(&Header, sizeof(Header)) != sizeof(Header) || memcmp(Header.Magic, (void *)ELF_MAGIC, sizeof(Header.Magic)) != 0
		|| Header.uClass != ELF_CLASS_64 || Header.uSectionBytes != sizeof(ELFSECTION) || Header.uSections > MAX_SECTIONS
		|| Header.uSectionNames >= Header.uSections)
	{
		return NULL;
	}
	ELFSECTION *pSections = (ELFSECTION *)ReadPart(pFile, Header.uSectionOffset, Header.uSections * sizeof(ELFSECTION), MAX_SECTIONS * sizeof(ELFSECTION));
	if(!pSections)
	{
		return NULL;
	}
	const ELFSECTION *pNames = &pSections[Header.uSectionNames];
	const ui64 uNameBytes = pNames->uBytes;
	char *sNames = (char *)ReadPart(pFile, pNames->uOffset, uNameBytes, MAX_NAME_BYTES);
	byte *pIcons = NULL;
	for(uint uSection = 0; sNames && !pIcons && uSection < Header.uSections; uSection++)
	{
		const ELFSECTION *pSection = &pSections[uSection];
		if(pSection->uName < uNameBytes && strcmp(sNames + pSection->uName, APPLICATIONICON_SECTION) == 0)
		{
			pIcons = ReadPart(pFile, pSection->uOffset, pSection->uBytes, MAX_ICON_BYTES);
			*pBytes = pIcons ? (uint)pSection->uBytes : 0;
		}
	}
	free(sNames);
	free(pSections);
	return pIcons;
}

//Each pixel is the average of those that it replaces. Transparent ones have no color, so they count by their alpha.
static bool MakeSmaller(const Image *pFrom, int iWidth, int iHeight, Image *pOut)
{
	if(!pOut->Create(iWidth, iHeight))
	{
		return false;
	}
	for(int iY = 0; iY < iHeight; iY++)
	{
		const int iTop = iY * pFrom->Height() / iHeight;
		const int iBottom = (iY + 1) * pFrom->Height() / iHeight;
		for(int iX = 0; iX < iWidth; iX++)
		{
			const int iLeft = iX * pFrom->Width() / iWidth;
			const int iRight = (iX + 1) * pFrom->Width() / iWidth;
			ui64 uAlpha = 0, uRed = 0, uGreen = 0, uBlue = 0;
			for(int iFromY = iTop; iFromY < iBottom; iFromY++)
			{
				for(int iFromX = iLeft; iFromX < iRight; iFromX++)
				{
					const uint uColor = pFrom->GetPixel(iFromX, iFromY);
					const uint uPart = ARGB_ALPHA(uColor);
					uAlpha += uPart;
					uRed += (ui64)((uColor >> 16) & 0xFF) * uPart;
					uGreen += (ui64)((uColor >> 8) & 0xFF) * uPart;
					uBlue += (ui64)(uColor & 0xFF) * uPart;
				}
			}
			const uint uPixels = (uint)((iBottom - iTop) * (iRight - iLeft));
			if(uAlpha)
			{
				pOut->SetPixel(iX, iY, ARGB((uint)(uAlpha / uPixels), (uint)(uRed / uAlpha), (uint)(uGreen / uAlpha), (uint)(uBlue / uAlpha)));
			}
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//pFrom, made smaller if it is larger than iSize pixels.
static bool MakeFit(Image *pFrom, int iSize, Image *pOut)
{
	const int iLarger = (pFrom->Width() > pFrom->Height()) ? pFrom->Width() : pFrom->Height();
	const int iMost = (iLarger > iSize) ? iSize : iLarger;
	const int iWidth = (int)((si64)pFrom->Width() * iMost / iLarger);
	const int iHeight = (int)((si64)pFrom->Height() * iMost / iLarger);
	return MakeSmaller(pFrom, iWidth ? iWidth : 1, iHeight ? iHeight : 1, pOut);
}

bool ApplicationIcon::Load(const char *sPath, int iSize, Image *pOut)
{
	pOut->Clear();
	Image Found;
	const int iExtension = LastIndexOf(sPath, '.');
	if(iExtension >= 0 && strcmpi(sPath + iExtension, ".png") == 0)
	{
		return Found.Load(sPath) && MakeFit(&Found, iSize, pOut);
	}
	File Input(sPath, FILE_READ);
	uint uBytes = 0;
	byte *pIcons = Input.IsOpen() ? ReadSection(&Input, &uBytes) : NULL;
	Input.Close();
	if(!pIcons)
	{
		return false;
	}

	//The smallest that is large enough, otherwise the largest.
	const byte *pBest = NULL;
	uint uBestBytes = 0;
	uint uBestWidth = 0;
	for(uint uPlace = 0; uPlace + sizeof(uint) <= uBytes; )
	{
		const byte *pIcon = pIcons + uPlace + sizeof(uint);
		const uint uIconBytes = *(const uint *)(pIcons + uPlace);
		if(uIconBytes > uBytes - uPlace - sizeof(uint))
		{
			break;
		}
		if(uIconBytes >= PNG_WIDTH_PLACE + 4 && IsPNG(pIcon, uIconBytes))
		{
			const byte *pWidth = pIcon + PNG_WIDTH_PLACE;
			const uint uWidth = ((uint)pWidth[0] << 24) | ((uint)pWidth[1] << 16) | ((uint)pWidth[2] << 8) | pWidth[3];
			if(!pBest || ((uBestWidth < (uint)iSize) ? uWidth > uBestWidth : (uWidth >= (uint)iSize && uWidth < uBestWidth)))
			{
				pBest = pIcon;
				uBestBytes = uIconBytes;
				uBestWidth = uWidth;
			}
		}
		uPlace += (sizeof(uint) + uIconBytes + APPLICATIONICON_ALIGNMENT - 1) & ~(APPLICATIONICON_ALIGNMENT - 1);
	}

	const bool bOK = pBest && Found.LoadMemory(pBest, uBestBytes) && MakeFit(&Found, iSize, pOut);
	free(pIcons);
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One of a file as it was then. After a change there is a new one: the old image can still be displayed somewhere.
typedef struct _tag_Known_Icon {
	char *sPath;
	int iSize;
	ui64 uBytes;
	SYSFILETIME Modified;
	Image *pImage;			//NULL if the application has none.
	struct _tag_Known_Icon *pNext;
} KNOWNICON;

//All zero at the start: no constructors.
static Mutex KnownLock;
static KNOWNICON *pKnownIcons;

const Image *ApplicationIcon::Get(const char *sPath, int iSize)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return NULL;
	}
	MutexGuard Guard(&KnownLock);
	for(KNOWNICON *pKnown = pKnownIcons; pKnown; pKnown = pKnown->pNext)
	{
		if(pKnown->iSize == iSize && pKnown->uBytes == Info.uSize && memcmp(&pKnown->Modified, &Info.Modified, sizeof(SYSFILETIME)) == 0
			&& strcmpi(pKnown->sPath, sPath) == 0)
		{
			return pKnown->pImage;
		}
	}

	KNOWNICON *pNew = (KNOWNICON *)malloc(sizeof(KNOWNICON));
	char *sCopy = pNew ? (char *)malloc(strlen(sPath) + 1) : NULL;
	if(!sCopy)
	{
		free(pNew);
		return NULL; //Not remembered, so it is tried again.
	}
	strcpy(sCopy, sPath);
	pNew->sPath = sCopy;
	pNew->iSize = iSize;
	pNew->uBytes = Info.uSize;
	pNew->Modified = Info.Modified;
	pNew->pImage = new Image();
	if(!ApplicationIcon::Load(sPath, iSize, pNew->pImage))
	{
		delete pNew->pImage;
		pNew->pImage = NULL;
	}
	pNew->pNext = pKnownIcons;
	pKnownIcons = pNew;
	return pNew->pImage;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//See GetNamed() for what sIcon can be.
static const Image *GetOne(const char *sIcon, const char *sNamedIn, int iSize)
{
	if(!sIcon[0])
	{
		return NULL;
	}
	char sPath[APPLICATION_MAX_PATH];
	if(sIcon[1] == ':')
	{
		snprintf(sPath, sizeof(sPath), "%s", sIcon);
	}
	else if(sIcon[0] == '\\')
	{
		snprintf(sPath, sizeof(sPath), "%c:%s", sNamedIn[0], sIcon);
	}
	else{
		const int iName = LastIndexOf(sNamedIn, '\\') + 1;
		snprintf(sPath, sizeof(sPath), "%.*s%s", iName, sNamedIn, sIcon);
	}
	return ApplicationIcon::Get(sPath, iSize);
}

//Neither is wider than iSize, so the wider one is the better one.
const Image *ApplicationIcon::GetNamed(const char *sSmall, const char *sLarge, const char *sNamedIn, int iSize)
{
	const Image *pSmall = GetOne(sSmall, sNamedIn, iSize);
	const Image *pLarge = GetOne(sLarge, sNamedIn, iSize);
	return (pLarge && (!pSmall || pLarge->Width() > pSmall->Width())) ? pLarge : pSmall;
}

////////
#endif
