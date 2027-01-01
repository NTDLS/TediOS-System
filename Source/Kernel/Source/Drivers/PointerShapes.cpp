////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _POINTERSHAPES_CPP_
#define _POINTERSHAPES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The shapes of the mouse pointer, see PointerShapes.h. A .cur file is a list of pictures, each with its hot spot. A picture is a bitmap
        without the header of a file: its height is doubled, because a mask of one bit for each pixel follows the colors.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "PointerShapes.h"
#include "GraphicsScreen.h"
#include "../Core/Scheduler.h"
#include "../FileSystems/SimpleFileSystem.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CUR_TYPE			2
#define CUR_HEADER_SIZE		6
#define CUR_ENTRY_SIZE		16
#define BITMAP_HEADER_SIZE	40
#define MAX_FILE_SIZE		(64 * 1024)

static const byte sFileArrow[] = {
#embed "Pointers/Arrow.cur"
};
static const byte sFileIBeam[] = {
#embed "Pointers/IBeam.cur"
};
static const byte sFileHand[] = {
#embed "Pointers/Hand.cur"
};
static const byte sFileBusy[] = {
#embed "Pointers/Busy.cur"
};
static const byte sFileWorking[] = {
#embed "Pointers/Working.cur"
};
static const byte sFileSizeWE[] = {
#embed "Pointers/SizeWE.cur"
};
static const byte sFileSizeNS[] = {
#embed "Pointers/SizeNS.cur"
};
static const byte sFileSizeNWSE[] = {
#embed "Pointers/SizeNWSE.cur"
};
static const byte sFileSizeNESW[] = {
#embed "Pointers/SizeNESW.cur"
};
static const byte sFileMove[] = {
#embed "Pointers/Move.cur"
};
static const byte sFileNotAllowed[] = {
#embed "Pointers/NotAllowed.cur"
};
static const byte sFileCross[] = {
#embed "Pointers/Cross.cur"
};
static const byte sFileHelp[] = {
#embed "Pointers/Help.cur"
};
static const byte sFileUp[] = {
#embed "Pointers/Up.cur"
};
static const byte sFilePencil[] = {
#embed "Pointers/Pencil.cur"
};
static const byte sFileFill[] = {
#embed "Pointers/Fill.cur"
};
static const byte sFileDropper[] = {
#embed "Pointers/Dropper.cur"
};
static const byte sFileEraser[] = {
#embed "Pointers/Eraser.cur"
};
static const byte sFileGrabOpen[] = {
#embed "Pointers/GrabOpen.cur"
};
static const byte sFileGrabClosed[] = {
#embed "Pointers/GrabClosed.cur"
};
static const byte sFileZoomIn[] = {
#embed "Pointers/ZoomIn.cur"
};
static const byte sFileZoomOut[] = {
#embed "Pointers/ZoomOut.cur"
};
static const byte sFileSplitColumn[] = {
#embed "Pointers/SplitColumn.cur"
};
static const byte sFileSplitRow[] = {
#embed "Pointers/SplitRow.cur"
};
static const byte sFileDragCopy[] = {
#embed "Pointers/DragCopy.cur"
};
static const byte sFileDragLink[] = {
#embed "Pointers/DragLink.cur"
};

typedef struct _tag_Built_In_Shape {
	const char *sName;
	const byte *pFile;
	uint uBytes;
} BUILTINSHAPE;

//In the order of POINTER_*.
static const BUILTINSHAPE gBuiltIn[POINTER_COUNT] = {
	{ "Arrow", sFileArrow, sizeof(sFileArrow) },
	{ "IBeam", sFileIBeam, sizeof(sFileIBeam) },
	{ "Hand", sFileHand, sizeof(sFileHand) },
	{ "Busy", sFileBusy, sizeof(sFileBusy) },
	{ "Working", sFileWorking, sizeof(sFileWorking) },
	{ "SizeWE", sFileSizeWE, sizeof(sFileSizeWE) },
	{ "SizeNS", sFileSizeNS, sizeof(sFileSizeNS) },
	{ "SizeNWSE", sFileSizeNWSE, sizeof(sFileSizeNWSE) },
	{ "SizeNESW", sFileSizeNESW, sizeof(sFileSizeNESW) },
	{ "Move", sFileMove, sizeof(sFileMove) },
	{ "NotAllowed", sFileNotAllowed, sizeof(sFileNotAllowed) },
	{ "Cross", sFileCross, sizeof(sFileCross) },
	{ "Help", sFileHelp, sizeof(sFileHelp) },
	{ "Up", sFileUp, sizeof(sFileUp) },
	{ "Pencil", sFilePencil, sizeof(sFilePencil) },
	{ "Fill", sFileFill, sizeof(sFileFill) },
	{ "Dropper", sFileDropper, sizeof(sFileDropper) },
	{ "Eraser", sFileEraser, sizeof(sFileEraser) },
	{ "GrabOpen", sFileGrabOpen, sizeof(sFileGrabOpen) },
	{ "GrabClosed", sFileGrabClosed, sizeof(sFileGrabClosed) },
	{ "ZoomIn", sFileZoomIn, sizeof(sFileZoomIn) },
	{ "ZoomOut", sFileZoomOut, sizeof(sFileZoomOut) },
	{ "SplitColumn", sFileSplitColumn, sizeof(sFileSplitColumn) },
	{ "SplitRow", sFileSplitRow, sizeof(sFileSplitRow) },
	{ "DragCopy", sFileDragCopy, sizeof(sFileDragCopy) },
	{ "DragLink", sFileDragLink, sizeof(sFileDragLink) },
};

static POINTERSHAPE gShapes[POINTER_COUNT];

static uint Read16(const byte *p) { return p[0] | (p[1] << 8); }
static uint Read32(const byte *p) { return Read16(p) | (Read16(p + 2) << 16); }

////////////////////////////////////////////////////////////////////////////////////////////////////////

//The largest picture of the file that is not too large. False if there is none, or the file is damaged: it can be anything.
static bool Decode(const byte *pFile, uint uBytes, POINTERSHAPE *pOut)
{
	if(uBytes < CUR_HEADER_SIZE || Read16(pFile) != 0 || Read16(pFile + 2) != CUR_TYPE)
	{
		return false;
	}
	const uint uCount = Read16(pFile + 4);
	bool bFound = false;
	pOut->uWidth = 0;

	for(uint uEntry = 0; uEntry < uCount && CUR_HEADER_SIZE + (uEntry + 1) * CUR_ENTRY_SIZE <= uBytes; uEntry++)
	{
		const byte *pEntry = pFile + CUR_HEADER_SIZE + uEntry * CUR_ENTRY_SIZE;
		const uint uOffset = Read32(pEntry + 12);
		if(uOffset >= uBytes || uBytes - uOffset < BITMAP_HEADER_SIZE)
		{
			continue;
		}
		const byte *pHeader = pFile + uOffset;
		const uint uLeft = uBytes - uOffset;
		const uint uHeader = Read32(pHeader);
		const uint uWidth = Read32(pHeader + 4);
		const uint uHeight = Read32(pHeader + 8) / 2;
		const uint uBits = Read16(pHeader + 14);
		//A PNG picture has another start, and is not read.
		if(uHeader < BITMAP_HEADER_SIZE || uHeader > uLeft || Read32(pHeader + 16) != 0
			|| uWidth < 1 || uWidth > POINTER_MAX_SIZE || uHeight < 1 || uHeight > POINTER_MAX_SIZE || uWidth <= pOut->uWidth
			|| (uBits != 1 && uBits != 4 && uBits != 8 && uBits != 24 && uBits != 32))
		{
			continue;
		}

		uint uColors = 0;
		if(uBits <= 8)
		{
			uColors = Read32(pHeader + 32);
			if(uColors == 0 || uColors > (1u << uBits))
			{
				uColors = 1u << uBits;
			}
		}
		const uint uLine = ((uWidth * uBits + 31) / 32) * 4;
		const uint uMaskLine = ((uWidth + 31) / 32) * 4;
		if(uHeader + uColors * 4 + (uLine + uMaskLine) * uHeight > uLeft)
		{
			continue;
		}
		const byte *pPalette = pHeader + uHeader;
		const byte *pColors = pPalette + uColors * 4;
		const byte *pMask = pColors + uLine * uHeight;

		bool bAlpha = false;
		for(uint uY = 0; uY < uHeight; uY++)
		{
			const byte *pRow = pColors + (uHeight - 1 - uY) * uLine; //From the bottom up.
			const byte *pMaskRow = pMask + (uHeight - 1 - uY) * uMaskLine;
			for(uint uX = 0; uX < uWidth; uX++)
			{
				uint uColor;
				if(uBits == 32)
				{
					uColor = Read32(pRow + uX * 4);
					bAlpha = bAlpha || (uColor >> 24) != 0;
				}
				else if(uBits == 24)
				{
					uColor = pRow[uX * 3] | (pRow[uX * 3 + 1] << 8) | (pRow[uX * 3 + 2] << 16);
				}
				else{
					const uint uIndex = (pRow[uX * uBits / 8] >> (8 - uBits - (uX * uBits) % 8)) & ((1u << uBits) - 1);
					uColor = (uIndex < uColors) ? (Read32(pPalette + uIndex * 4) & 0x00FFFFFF) : 0;
				}
				const bool bClear = (pMaskRow[uX / 8] & (0x80 >> (uX % 8))) != 0;
				if(uBits != 32)
				{
					uColor |= bClear ? 0 : 0xFF000000;
				}
				pOut->uPixels[uY * uWidth + uX] = uColor;
			}
		}
		//32 bits without any alpha: only the mask says what can be seen.
		if(uBits == 32 && !bAlpha)
		{
			for(uint uY = 0; uY < uHeight; uY++)
			{
				const byte *pMaskRow = pMask + (uHeight - 1 - uY) * uMaskLine;
				for(uint uX = 0; uX < uWidth; uX++)
				{
					if(!(pMaskRow[uX / 8] & (0x80 >> (uX % 8))))
					{
						pOut->uPixels[uY * uWidth + uX] |= 0xFF000000;
					}
				}
			}
		}

		pOut->uWidth = uWidth;
		pOut->uHeight = uHeight;
		pOut->uHotX = (Read16(pEntry + 4) < uWidth) ? Read16(pEntry + 4) : 0;
		pOut->uHotY = (Read16(pEntry + 6) < uHeight) ? Read16(pEntry + 6) : 0;
		bFound = true;
	}
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

void PointerShapes::Load(void)
{
	static byte sFile[MAX_FILE_SIZE];
	static POINTERSHAPE Shape;
	static MUTEX Lock; //For the two above.

	char sDirectory[APPLICATION_MAX_PATH];
	if(!ReadPreference("pointers", sDirectory, sizeof(sDirectory)))
	{
		sDirectory[0] = '\0';
	}

	MutexGuard Guard(&Lock);
	for(uint uShape = 0; uShape < POINTER_COUNT; uShape++)
	{
		uint uBytes = 0;
		if(sDirectory[0])
		{
			char sPath[APPLICATION_MAX_PATH];
			snprintf(sPath, sizeof(sPath), "%s\\%s.cur", sDirectory, gBuiltIn[uShape].sName);
			uBytes = ReadSystemFile(sPath, sFile, sizeof(sFile));
		}
		if((uBytes && Decode(sFile, uBytes, &Shape)) || Decode(gBuiltIn[uShape].pFile, gBuiltIn[uShape].uBytes, &Shape))
		{
			Graphics->ReplacePointerShape(&gShapes[uShape], &Shape);
		}
	}
}

const POINTERSHAPE *PointerShapes::Get(uint uShape)
{
	return &gShapes[(uShape < POINTER_COUNT) ? uShape : POINTER_ARROW];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
