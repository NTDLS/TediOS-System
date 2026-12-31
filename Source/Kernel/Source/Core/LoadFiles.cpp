////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOADFILES_CPP_
#define _LOADFILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of LoadFiles.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/Elf.h"

#include "ElfImage.h"
#include "LoadFiles.h"
#include "MemoryManager.h"

#include "../FileSystems/Drives.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MEMORY_HANDLE		0x20000000u		//Of a file in the set, plus its number. FileManager has no handles like that.
#define MAX_FILE_SIZE		(256u * ONEMEGABYTE)
#define MAX_SET_FILES		256				//An application looks for each of its libraries in two directories.

typedef struct _tag_Loaded_File {
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	bool bExists;
	byte *pData;
	uint uRead;					//How much of the file pData has, from its start.
	struct _tag_Loaded_File *pNext;
} LOADEDFILE;

struct _tag_Load_Set {
	LOADEDFILE *pFirst;			//The last one that was read.
	uint uCount;
	char sMissing[APPLICATION_MAX_PATH];
};

static LOADSET *gpSet;			//Of the thread that has gStorageLock.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LOADSET *LoadFiles::Begin(const char *sApplication)
{
	return Drives::Has(sApplication) ? (LOADSET *)calloc(1, sizeof(LOADSET)) : NULL;
}

void LoadFiles::Use(LOADSET *pSet)
{
	gpSet = pSet;
}

bool LoadFiles::IsMissing(const LOADSET *pSet)
{
	return pSet && pSet->sMissing[0];
}

void LoadFiles::End(LOADSET *pSet)
{
	while(pSet && pSet->pFirst)
	{
		LOADEDFILE *pFile = pSet->pFirst;
		pSet->pFirst = pFile->pNext;
		if(pFile->pData)
		{
			free(pFile->pData);
		}
		free(pFile);
	}
	if(pSet)
	{
		free(pSet);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads at a place in an open file of a drive.
static bool ReadPlace(uint uHandle, ui64 uOffset, void *pOut, uint uBytes)
{
	return Drives::SeekFile(uHandle, uOffset) && Drives::ReadFile(uHandle, pOut, uBytes) == uBytes;
}

//How much of an ELF file the loader reads: up to the end of its last segment. What comes after that, like the sections for tools or the files that
//	a setup carries, stays on the drive. Of a file that is not ELF, the header is enough to say so.
static ui64 LoadedBytes(uint uHandle, ui64 uSize)
{
	ELFHEADER Header;
	if(uSize < sizeof(Header))
	{
		return uSize;
	}
	if(!ReadPlace(uHandle, 0, &Header, sizeof(Header)))
	{
		return 0;
	}
	const uint uTable = Header.uSegments * sizeof(ELFSEGMENT);
	if(memcmp(Header.Magic, (void *)ELF_MAGIC, sizeof(Header.Magic)) != 0 || Header.uSegments > ELF_MAX_SEGMENTS
		|| Header.uSegmentBytes != sizeof(ELFSEGMENT) || Header.uSegmentOffset > uSize || uTable > uSize - Header.uSegmentOffset)
	{
		return sizeof(Header);
	}
	ui64 uEnd = Header.uSegmentOffset + uTable;
	uEnd = (uEnd > sizeof(Header)) ? uEnd : sizeof(Header);
	for(uint uSegment = 0; uSegment < Header.uSegments; uSegment++)
	{
		ELFSEGMENT Segment;
		if(!ReadPlace(uHandle, Header.uSegmentOffset + uSegment * sizeof(Segment), &Segment, sizeof(Segment)))
		{
			return 0;
		}
		//One that is not all in the file is refused when the file is loaded.
		if(Segment.uOffset <= uSize && Segment.uFileBytes <= uSize - Segment.uOffset && Segment.uOffset + Segment.uFileBytes > uEnd)
		{
			uEnd = Segment.uOffset + Segment.uFileBytes;
		}
	}
	return uEnd;
}

//The part of a file of a drive that is loaded, and how long that is. NULL if it could not be read.
static byte *ReadLoaded(const char *sPath, ui64 uSize, uint *puRead)
{
	const uint uHandle = Drives::OpenFile(sPath, FILE_READ);
	if(!uHandle)
	{
		return NULL;
	}
	const ui64 uBytes = LoadedBytes(uHandle, uSize);
	byte *pData = (uBytes && uBytes <= MAX_FILE_SIZE) ? (byte *)malloc((uint)uBytes) : NULL;
	if(pData && !ReadPlace(uHandle, 0, pData, (uint)uBytes))
	{
		free(pData);
		pData = NULL;
	}
	(void)Drives::CloseFile(uHandle);
	*puRead = pData ? (uint)uBytes : 0;
	return pData;
}

bool LoadFiles::Fetch(LOADSET *pSet)
{
	if(!IsMissing(pSet) || pSet->uCount >= MAX_SET_FILES)
	{
		return false;
	}
	LOADEDFILE *pFile = (LOADEDFILE *)calloc(1, sizeof(LOADEDFILE));
	if(!pFile)
	{
		return false;
	}
	strcpy(pFile->sPath, pSet->sMissing);
	pSet->sMissing[0] = '\0';
	const bool bIsFile = Drives::GetFileInfo(pFile->sPath, &pFile->Info) && !(pFile->Info.uAttributes & FILEATTRIB_DIRECTORY);
	if(bIsFile && pFile->Info.uSize)
	{
		pFile->pData = ReadLoaded(pFile->sPath, pFile->Info.uSize, &pFile->uRead);
		pFile->bExists = pFile->pData != NULL;
	}
	pFile->pNext = pSet->pFirst;
	pSet->pFirst = pFile;
	pSet->uCount++;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Finds a file of a drive in the set. If it is not there, this remembers that it is missing.
static LOADEDFILE *Find(const char *sPath)
{
	LOADEDFILE *pFile = gpSet ? gpSet->pFirst : NULL;
	while(pFile && strcmpi(pFile->sPath, sPath) != 0)
	{
		pFile = pFile->pNext;
	}
	if(!pFile && gpSet && !gpSet->sMissing[0] && strlen(sPath) < APPLICATION_MAX_PATH)
	{
		strcpy(gpSet->sMissing, sPath);
	}
	return (pFile && pFile->bExists) ? pFile : NULL;
}

//The number of a file in the set, counted from the oldest one: that does not change when there are more.
static LOADEDFILE *FromHandle(uint uHandle)
{
	uint uNumber = gpSet ? gpSet->uCount : 0;
	for(LOADEDFILE *pFile = gpSet ? gpSet->pFirst : NULL; pFile; pFile = pFile->pNext, uNumber--)
	{
		if((MEMORY_HANDLE | uNumber) == uHandle)
		{
			return pFile;
		}
	}
	return NULL;
}

bool LoadFiles::GetInfo(const char *sPath, SYSFILEINFO *pOut)
{
	if(!Drives::Has(sPath))
	{
		return Files->GetFileInfo(sPath, pOut);
	}
	const LOADEDFILE *pFile = Find(sPath);
	if(pFile)
	{
		*pOut = pFile->Info;
	}
	return pFile != NULL;
}

uint LoadFiles::Open(const char *sPath)
{
	if(!Drives::Has(sPath))
	{
		return Files->OpenFile(sPath, FILE_READ);
	}
	const LOADEDFILE *pFile = Find(sPath);
	uint uNumber = gpSet ? gpSet->uCount : 0;
	for(LOADEDFILE *pOther = gpSet ? gpSet->pFirst : NULL; pOther && pOther != pFile; pOther = pOther->pNext)
	{
		uNumber--;
	}
	return pFile ? (MEMORY_HANDLE | uNumber) : 0;
}

bool LoadFiles::ReadAt(uint uHandle, ui64 uOffset, void *pOut, uint uBytes)
{
	if((uHandle & ~0xFFFFu) != MEMORY_HANDLE)
	{
		return Files->SeekFile(uHandle, uOffset) && Files->ReadFile(uHandle, pOut, uBytes) == uBytes;
	}
	const LOADEDFILE *pFile = FromHandle(uHandle);
	if(!pFile || uOffset > pFile->uRead || uBytes > pFile->uRead - uOffset)
	{
		return false;
	}
	memcpy(pOut, pFile->pData + uOffset, uBytes);
	return true;
}

void LoadFiles::Close(uint uHandle)
{
	if((uHandle & ~0xFFFFu) != MEMORY_HANDLE)
	{
		(void)Files->CloseFile(uHandle);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
