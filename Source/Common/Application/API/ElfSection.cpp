////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_ELFSECTION_CPP_
#define _API_ELFSECTION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ElfSection, see ElfSection.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../Elf.h"
#include "ElfSection.h"
#include "Heap.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SECTIONS		256
#define MAX_NAME_BYTES		(64 * 1024)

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

byte *ElfSection::Read(File *pFile, const char *sName, uint uMaximum, uint *pBytes)
{
	*pBytes = 0;
	ELFHEADER Header;
	if(!pFile->Seek(0) || pFile->Read(&Header, sizeof(Header)) != sizeof(Header)
		|| memcmp(Header.Magic, (void *)ELF_MAGIC, sizeof(Header.Magic)) != 0 || Header.uClass != ELF_CLASS_64
		|| Header.uSectionBytes != sizeof(ELFSECTION) || Header.uSections > MAX_SECTIONS || Header.uSectionNames >= Header.uSections)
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
	byte *pFound = NULL;
	for(uint uSection = 0; sNames && !pFound && uSection < Header.uSections; uSection++)
	{
		const ELFSECTION *pSection = &pSections[uSection];
		if(pSection->uName < uNameBytes && strcmp(sNames + pSection->uName, sName) == 0)
		{
			pFound = ReadPart(pFile, pSection->uOffset, pSection->uBytes, uMaximum);
			*pBytes = pFound ? (uint)pSection->uBytes : 0;
		}
	}
	free(sNames);
	free(pSections);
	return pFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
