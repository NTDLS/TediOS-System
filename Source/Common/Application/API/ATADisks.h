////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_ATADISKS_H_
#define _API_ATADISKS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The physical disks.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_ATA_Channel_Info {
	ATADISKINFO *Disk;
	ushort uDisks;
	ushort uMaxDisks;
	bool bPresent;
} ATACHANNELINFO, *LPATACHANNELINFO;

typedef struct _tag_ATA_Attached_Info {
	ATACHANNELINFO *Channel;
	ushort uChannels;
} ATAATTACHEDINFO, *LPATAATTACHEDINFO;

//Called by the functions below, never by the kernel.
typedef void (*DISKPROGRESSCALLBACK)(float fPercentComplete, void *pUserData);

namespace ATADisks {
	void GetADI(ATAATTACHEDINFO *pADI); //Must be freed with DestroyADI().
	void DestroyADI(ATAATTACHEDINFO *pADI);
	bool GetDisk(ushort uChannel, ushort uDisk, ATADISKINFO *pOut);
	bool ZeroDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData); //CTRL+C stops it: false, and Keyboard::KillCommand() is true.
	void Debug(void);

	//Sectors of 512 bytes as they are on the disk, at most ATA_RAW_SECTORS at once. The disk that TightOS started from can be read only.
	bool ReadSectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, void *pOut);
	//The disk loses its drive letter, and what was on it. Call Rescan() when all is written.
	bool WriteSectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, const void *pData);
	bool Rescan(ushort uChannel, ushort uDisk);	//Looks for a file system on the disk again.
};


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
