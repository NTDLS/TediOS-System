////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_CLIPBOARD_CPP_
#define _API_CLIPBOARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Clipboard.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "Clipboard.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Set(const char *pData, uint uBytes, uint uKind, uint *pChange)
{
	const uint uChange = SysCall(SYS_CLIPBOARD_SET, (uintptr_t)pData, uBytes, uKind);
	if(pChange)
	{
		*pChange = uChange;
	}
	return uChange != 0;
}

bool Clipboard::SetText(const char *pText, uint uLength, uint *pChange)
{
	return Set(pText, uLength, CLIPBOARD_TEXT, pChange);
}

void Clipboard::Clear(void)
{
	(void)Set(NULL, 0, CLIPBOARD_TEXT, NULL);
}

uint Clipboard::Changes(void)
{
	return SysCall(SYS_CLIPBOARD_GETCHANGES);
}

//Another application can copy something between the two calls: then it starts again.
static char *Get(uint uKind, uint *pLength)
{
	uint uSize = SysCall(SYS_CLIPBOARD_GET, 0, 0, uKind);
	*pLength = 0;
	while(uSize)
	{
		char *pText = (char *)malloc(uSize + 1);
		if(!pText)
		{
			return NULL;
		}
		const uint uNow = SysCall(SYS_CLIPBOARD_GET, (uintptr_t)pText, uSize, uKind);
		if(uNow && uNow <= uSize)
		{
			pText[uNow] = '\0';
			*pLength = uNow;
			return pText;
		}
		free(pText);
		uSize = uNow;
	}
	return NULL;
}

char *Clipboard::GetText(uint *pLength)
{
	return Get(CLIPBOARD_TEXT, pLength);
}

bool Clipboard::HasText(void)
{
	return SysCall(SYS_CLIPBOARD_GET, 0, 0, CLIPBOARD_TEXT) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char *PackedPaths::Pack(const char *const *sPaths, uint uCount, bool bMove, uint *pBytes)
{
	uint uBytes = 2;
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		uBytes += strlen(sPaths[uPath]) + 1;
	}
	char *pData = uCount ? (char *)malloc(uBytes + 1) : NULL;
	if(!pData)
	{
		return NULL;
	}
	pData[0] = bMove ? CLIPFILES_MOVE : CLIPFILES_COPY;
	pData[1] = '\n';
	uint uAt = 2;
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		strcpy(pData + uAt, sPaths[uPath]);
		uAt += strlen(sPaths[uPath]);
		pData[uAt++] = '\n';
	}
	*pBytes = uBytes;
	return pData;
}

//The pointers and then the paths, in one piece.
char **PackedPaths::Unpack(const char *pData, uint uBytes, uint *pCount)
{
	*pCount = 0;
	uint uLines = 0;
	for(uint uAt = 0; uAt < uBytes; uAt++)
	{
		uLines += pData[uAt] == '\n';
	}
	char **sPaths = (uLines > 1) ? (char **)malloc(uLines * sizeof(char *) + uBytes) : NULL;
	if(sPaths)
	{
		char *sText = (char *)(sPaths + uLines);
		memcpy(sText, pData, uBytes);
		uint uStart = 2;
		for(uint uAt = 2; uAt < uBytes; uAt++)
		{
			if(sText[uAt] == '\n')
			{
				sText[uAt] = '\0';
				sPaths[(*pCount)++] = sText + uStart;
				uStart = uAt + 1;
			}
		}
	}
	return sPaths;
}

bool Clipboard::SetFiles(const char *const *sPaths, uint uCount, bool bMove, uint *pChange)
{
	uint uBytes;
	char *pData = PackedPaths::Pack(sPaths, uCount, bMove, &uBytes);
	const bool bResult = pData && Set(pData, uBytes, CLIPBOARD_FILES, pChange);
	free(pData);
	return bResult;
}

char **Clipboard::GetFiles(uint *pCount, bool *pMove)
{
	uint uBytes;
	char *pData = Get(CLIPBOARD_FILES, &uBytes);
	*pMove = pData && pData[0] == CLIPFILES_MOVE;
	char **sPaths = PackedPaths::Unpack(pData, uBytes, pCount);
	free(pData);
	return sPaths;
}

bool Clipboard::HasFiles(void)
{
	return SysCall(SYS_CLIPBOARD_GET, 0, 0, CLIPBOARD_FILES) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Clipboard::SetPicture(const uint *pPixels, int iWidth, int iHeight, uint *pChange)
{
	if(iWidth <= 0 || iHeight <= 0 || (ui64)iWidth * iHeight > (CLIPBOARD_MAX_SIZE - sizeof(CLIPPICTURE)) / sizeof(uint))
	{
		return false;
	}
	const uint uBytes = (uint)iWidth * iHeight * sizeof(uint);
	CLIPPICTURE *pData = (CLIPPICTURE *)malloc(sizeof(CLIPPICTURE) + uBytes);
	if(!pData)
	{
		return false;
	}
	pData->uWidth = iWidth;
	pData->uHeight = iHeight;
	memcpy(pData + 1, pPixels, uBytes);
	const bool bResult = Set((const char *)pData, sizeof(CLIPPICTURE) + uBytes, CLIPBOARD_PICTURE, pChange);
	free(pData);
	return bResult;
}

uint *Clipboard::GetPicture(int *pWidth, int *pHeight)
{
	uint uBytes;
	char *pData = Get(CLIPBOARD_PICTURE, &uBytes);
	CLIPPICTURE Size;
	if(!pData || uBytes < sizeof(Size))
	{
		free(pData);
		return NULL;
	}
	memcpy(&Size, pData, sizeof(Size));
	const uint uLeft = uBytes - sizeof(Size);
	if(!Size.uWidth || !Size.uHeight || (ui64)Size.uWidth * Size.uHeight * sizeof(uint) != uLeft)
	{
		free(pData);
		return NULL;
	}
	memmove(pData, pData + sizeof(Size), uLeft); //So that it is one block, for free().
	*pWidth = (int)Size.uWidth;
	*pHeight = (int)Size.uHeight;
	return (uint *)pData;
}

bool Clipboard::HasPicture(void)
{
	return SysCall(SYS_CLIPBOARD_GET, 0, 0, CLIPBOARD_PICTURE) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
