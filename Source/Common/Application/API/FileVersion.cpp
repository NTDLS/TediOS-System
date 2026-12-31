////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILEVERSION_CPP_
#define _API_FILEVERSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileVersion, see FileVersion.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "ElfSection.h"
#include "FileVersion.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VERSION_MAXIMUM	4096	//Of the whole section.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileVersion::Read(const char *sPath, FILEVERSION *pOut)
{
	memset(pOut, 0, sizeof(FILEVERSION));
	File Input(sPath, FILE_READ);
	uint uBytes = 0;
	byte *pData = Input.IsOpen() ? ElfSection::Read(&Input, FILEVERSION_SECTION, VERSION_MAXIMUM, &uBytes) : NULL;
	if(!pData)
	{
		return false;
	}
	char *sParts[] = { pOut->sNumber, pOut->sName, pOut->sPublisher, pOut->sDescription, pOut->sUrl };
	const uint uRooms[] = { sizeof(pOut->sNumber), sizeof(pOut->sName), sizeof(pOut->sPublisher), sizeof(pOut->sDescription), sizeof(pOut->sUrl) };
	uint uPlace = 0;
	for(uint uPart = 0; uPart < 5 && uPlace < uBytes; uPart++)
	{
		//There is a 0 after the section, so this stays inside of it.
		const char *sText = (const char *)pData + uPlace;
		snprintf(sParts[uPart], uRooms[uPart], "%s", sText);
		uPlace += strlen(sText) + 1;
	}
	free(pData);
	return pOut->sNumber[0] != 0;
}

//The next part of a number, and moves past it and the dot.
static uint NextPart(const char **ppText)
{
	uint uNumber = 0;
	while(**ppText >= '0' && **ppText <= '9')
	{
		uNumber = uNumber * 10 + (uint)(*(*ppText)++ - '0');
	}
	*ppText += (**ppText == '.') ? 1 : 0;
	return uNumber;
}

int FileVersion::Compare(const char *sLeft, const char *sRight)
{
	for(uint uPart = 0; uPart < 3; uPart++)
	{
		const uint uLeft = NextPart(&sLeft);
		const uint uRight = NextPart(&sRight);
		if(uLeft != uRight)
		{
			return (uLeft < uRight) ? -1 : 1;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
