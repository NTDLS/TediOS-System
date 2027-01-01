////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_WALLPAPER_CPP_
#define _FILETOOLS_WALLPAPER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The wallpaper of the desktop, see Wallpaper.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Forms/Forms.h"

#include "Wallpaper.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CORNER_MARGIN	24	//Of the screen, between the picture in the corner and the edges.

//In the file, and what the user reads.
static const char * const gModes[WALLPAPER_MODES] = { "fill", "fit", "stretch", "center", "tile", "bottomRight" };
static const char * const gModeNames[WALLPAPER_MODES] = { "Fill", "Fit", "Stretch", "Center", "Tile", "Bottom right" };

////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SettingsPath(char *sOut)
{
	AppSettings::GetPath("Explore", "Settings.yaml", sOut);
}

//A pixel of the picture over the color: uAlpha of it, 0 to 255.
static uint Over(uint uColor, uint uPixel, uint uOpacity)
{
	const uint uAlpha = (ARGB_ALPHA(uPixel) * uOpacity + 50) / 100;
	if(uAlpha == 0)
	{
		return uColor;
	}
	uint uOut = 0;
	for(int iShift = 0; iShift <= 16; iShift += 8)
	{
		const uint uPart = (((uPixel >> iShift) & 0xFF) * uAlpha + ((uColor >> iShift) & 0xFF) * (255 - uAlpha) + 127) / 255;
		uOut |= uPart << iShift;
	}
	return uOut;
}

//Where a pixel of the target is in the picture, on one side: a box of pixels whose average it gets when the picture is made
//	smaller, and otherwise the two pixels around it, and how much of the second one (of 256).
static void Sample(int iTarget, int iTargetSize, int iSourceSize, int *pFirst, int *pEnd, uint *pPart)
{
	if(iSourceSize > iTargetSize)
	{
		*pFirst = (int)((ui64)iTarget * iSourceSize / iTargetSize);
		*pEnd = (int)((ui64)(iTarget + 1) * iSourceSize / iTargetSize);
		*pPart = 0;
		return;
	}
	//The middle of the target pixel in the picture, in 1/256 pixels, from the middle of the first one.
	int iAt = (int)((ui64)(2 * iTarget + 1) * iSourceSize * 128 / iTargetSize) - 128;
	iAt = (iAt < 0) ? 0 : iAt;
	*pFirst = iAt >> 8;
	*pPart = (*pFirst + 1 < iSourceSize) ? (uint)(iAt & 0xFF) : 0;
	*pEnd = *pFirst + (*pPart ? 2 : 1);
}

//The whole picture in rTo of pOut, which can reach past its edges. Every pixel of the picture is put over the color first, so that
//	what is transparent does not give its color to what is beside it.
static void Draw(Image *pOut, const Rect &rTo, const Image *pPicture, uint uOpacity, uint uColor)
{
	const Rect rArea = rTo.Intersect(Rect(0, 0, pOut->Width(), pOut->Height()));
	const int iWidth = pPicture->Width();
	const int iHeight = pPicture->Height();
	const bool bNarrower = iWidth > rTo.iWidth;
	const bool bLower = iHeight > rTo.iHeight;
	for(int iY = rArea.iY; iY < rArea.Bottom(); iY++)
	{
		int iTop, iBottom;
		uint uPartY;
		Sample(iY - rTo.iY, rTo.iHeight, iHeight, &iTop, &iBottom, &uPartY);
		uint *pRow = pOut->Pixels() + iY * pOut->Width();
		for(int iX = rArea.iX; iX < rArea.Right(); iX++)
		{
			int iLeft, iRight;
			uint uPartX;
			Sample(iX - rTo.iX, rTo.iWidth, iWidth, &iLeft, &iRight, &uPartX);
			ui64 uRed = 0, uGreen = 0, uBlue = 0, uWeight = 0;
			for(int iSourceY = iTop; iSourceY < iBottom; iSourceY++)
			{
				const uint *pSource = pPicture->Pixels() + iSourceY * iWidth;
				const uint uWeightY = bLower ? 256 : (iSourceY == iTop ? 256 - uPartY : uPartY);
				for(int iSourceX = iLeft; iSourceX < iRight; iSourceX++)
				{
					const uint uWeightX = bNarrower ? 256 : (iSourceX == iLeft ? 256 - uPartX : uPartX);
					const uint uPixel = Over(uColor, pSource[iSourceX], uOpacity);
					const uint uBoth = uWeightX * uWeightY;
					uRed += (ui64)((uPixel >> 16) & 0xFF) * uBoth;
					uGreen += (ui64)((uPixel >> 8) & 0xFF) * uBoth;
					uBlue += (ui64)(uPixel & 0xFF) * uBoth;
					uWeight += uBoth;
				}
			}
			if(uWeight)
			{
				pRow[iX] = (uint)((uRed + uWeight / 2) / uWeight) << 16 | (uint)((uGreen + uWeight / 2) / uWeight) << 8
					| (uint)((uBlue + uWeight / 2) / uWeight);
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

void Wallpaper::Load(WALLPAPER *pOut)
{
	pOut->sPath[0] = '\0';
	pOut->uMode = WALLPAPER_FILL;
	pOut->uOpacity = 100;
	char sPath[APPLICATION_MAX_PATH];
	SettingsPath(sPath);
	DataDocument Settings;
	if(!Settings.Load(sPath))
	{
		return;
	}
	//A path that starts with "\\" is on the disk of the file, like the one that TightOS comes with.
	const char *sPicture = Settings.GetText("wallpaper", "");
	const bool bOnDisk = sPicture[0] == '\\' && sPath[0] && sPath[1] == ':';
	snprintf(pOut->sPath, sizeof(pOut->sPath), "%.*s%s", bOnDisk ? 2 : 0, sPath, sPicture);
	const char *sMode = Settings.GetText("wallpaperMode", "");
	for(uint uMode = 0; uMode < WALLPAPER_MODES; uMode++)
	{
		if(strcmpi(gModes[uMode], sMode) == 0)
		{
			pOut->uMode = uMode;
		}
	}
	const int iOpacity = Settings.GetInt("wallpaperOpacity", 100);
	pOut->uOpacity = (iOpacity < 1) ? 1 : (iOpacity > 100) ? 100 : (uint)iOpacity;
}

bool Wallpaper::Save(const WALLPAPER *pWallpaper)
{
	char sPath[APPLICATION_MAX_PATH];
	SettingsPath(sPath);
	char sOpacity[12];
	snprintf(sOpacity, sizeof(sOpacity), "%u", pWallpaper->uOpacity);
	const SETTING Settings[] = {
		{ "wallpaper", pWallpaper->sPath },
		{ "wallpaperMode", gModes[(pWallpaper->uMode < WALLPAPER_MODES) ? pWallpaper->uMode : WALLPAPER_FILL] },
		{ "wallpaperOpacity", sOpacity }
	};
	return SettingsFile::Write(sPath, Settings, 3);
}

const char *Wallpaper::ModeName(uint uMode)
{
	return (uMode < WALLPAPER_MODES) ? gModeNames[uMode] : "";
}

bool Wallpaper::Render(Image *pOut, int iWidth, int iHeight, const WALLPAPER *pWallpaper, uint uColor, int iScreenWidth)
{
	pOut->Clear();
	Image Picture;
	if(!pWallpaper->sPath[0] || !Picture.Load(pWallpaper->sPath))
	{
		return false;
	}
	return Render(pOut, iWidth, iHeight, &Picture, pWallpaper->uMode, pWallpaper->uOpacity, uColor, iScreenWidth);
}

bool Wallpaper::Render(Image *pOut, int iWidth, int iHeight, const Image *pPicture, uint uMode, uint uOpacity, uint uColor,
	int iScreenWidth)
{
	pOut->Clear();
	if(!pPicture || pPicture->IsEmpty() || iScreenWidth <= 0 || !pOut->Create(iWidth, iHeight, uColor))
	{
		return false;
	}

	//The size that the picture has on pOut.
	const int iSourceWidth = pPicture->Width();
	const int iSourceHeight = pPicture->Height();
	int iToWidth = (int)((ui64)iSourceWidth * iWidth / iScreenWidth);
	int iToHeight = (int)((ui64)iSourceHeight * iWidth / iScreenWidth);
	if(uMode == WALLPAPER_STRETCH)
	{
		iToWidth = iWidth;
		iToHeight = iHeight;
	}
	else if(uMode == WALLPAPER_FILL || uMode == WALLPAPER_FIT)
	{
		//As wide as the desktop, or as high: the one that covers it, or the one that stays inside.
		const bool bByWidth = ((ui64)iWidth * iSourceHeight >= (ui64)iHeight * iSourceWidth) == (uMode == WALLPAPER_FILL);
		iToWidth = bByWidth ? iWidth : (int)((ui64)iSourceWidth * iHeight / iSourceHeight);
		iToHeight = bByWidth ? (int)((ui64)iSourceHeight * iWidth / iSourceWidth) : iHeight;
	}
	iToWidth = (iToWidth > 0) ? iToWidth : 1;
	iToHeight = (iToHeight > 0) ? iToHeight : 1;

	if(uMode == WALLPAPER_TILE)
	{
		for(int iY = 0; iY < iHeight; iY += iToHeight)
		{
			for(int iX = 0; iX < iWidth; iX += iToWidth)
			{
				Draw(pOut, Rect(iX, iY, iToWidth, iToHeight), pPicture, uOpacity, uColor);
			}
		}
		return true;
	}
	int iX = (iWidth - iToWidth) / 2;
	int iY = (iHeight - iToHeight) / 2;
	if(uMode == WALLPAPER_BOTTOMRIGHT)
	{
		const int iMargin = (int)((ui64)CORNER_MARGIN * iWidth / iScreenWidth);
		iX = iWidth - iToWidth - iMargin;
		iY = iHeight - iToHeight - iMargin;
	}
	Draw(pOut, Rect(iX, iY, iToWidth, iToHeight), pPicture, uOpacity, uColor);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
