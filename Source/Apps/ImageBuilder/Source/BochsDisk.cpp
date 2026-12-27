////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BOCHSDISK_CPP_
#define _BOCHSDISK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See BochsDisk.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"

#include "Common/BuildTools/Files.h"
#include "BochsDisk.h"
#include "ImageWriter.h"

#define SECTOR_SIZE	512
#define VERSION		0x00020000	//2.0

typedef struct _tag_Bochs_Header {
	char sMagic[32];
	char sType[16];
	char sSubtype[16];
	uint uVersion;
	uint uHeaderSize;
	uint uExtents;
	uint uBitmapSize;		//Of each extent, in bytes.
	uint uExtentSize;
	uint uReserved;
	ui64 uDiskSize;
	byte Reserved[416];
} BOCHSHEADER;				//512 bytes.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The bitmap has a bit for each sector.
static uint GetExtentSize(uint uBitmapSize)
{
	return uBitmapSize * 8 * SECTOR_SIZE;
}

void BochsDisk::Create(const String &Path, uint uCylinders, uint uHeads, uint uSectors)
{
	const ui64 uSize = (ui64)uCylinders * uHeads * uSectors * SECTOR_SIZE;
	if(!uSize)
	{
		FailBuild("The size of the disk is not valid.");
	}
	if(Files::Exists(Path))
	{
		FailBuild("It already exists.");
	}

	//The disk is divided into extents, each with a bitmap of its sectors. Like bximage, this doubles the number of extents and their size in turn, until
	//	the disk fits.
	uint uExtents = 512;
	uint uBitmapSize = 1;
	for(bool bMoreExtents = true; (ui64)uExtents * GetExtentSize(uBitmapSize) < uSize; bMoreExtents = !bMoreExtents)
	{
		uExtents *= bMoreExtents ? 2 : 1;
		uBitmapSize *= bMoreExtents ? 1 : 2;
	}

	BOCHSHEADER Header;
	memset(&Header, 0, sizeof(Header));
	strcpy(Header.sMagic, "Bochs Virtual HD Image");
	strcpy(Header.sType, "Redolog");
	strcpy(Header.sSubtype, "Growing");
	Header.uVersion = VERSION;
	Header.uHeaderSize = sizeof(Header);
	Header.uExtents = uExtents;
	Header.uBitmapSize = uBitmapSize;
	Header.uExtentSize = GetExtentSize(uBitmapSize);
	Header.uDiskSize = uSize;

	//Where each extent is in the file: nowhere, nothing has been written yet.
	const uint uPlaces = uExtents * sizeof(uint);
	byte *pPlaces = (byte *)malloc(uPlaces);
	if(!pPlaces)
	{
		FailBuild("There is not enough memory.");
	}
	memset(pPlaces, 0xFF, uPlaces);
	ImageWriter Writer(Path);
	Writer.WriteAt(0, &Header, sizeof(Header));
	Writer.WriteAt(sizeof(Header), pPlaces, uPlaces);
	Writer.Finish(sizeof(Header) + uPlaces);
	free(pPlaces);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
