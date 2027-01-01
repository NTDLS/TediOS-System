# Disks

`API/ATADisks.h`: the physical IDE, SATA, NVMe and USB disks, and those on a SCSI controller of Hyper-V, for applications like `diskman`. Channels 0 and 1 are IDE with up to two disks each, and each other disk is disk 0 of a further channel. A disk on USB or of Hyper-V can be taken out: its channel is empty then. To use files on them, see [Files](Files.md).

**`ZeroDisk()`, `WriteSectors()` and `FormatDisk()` erase a disk. Ask the user first.**

## ATADisks

| Member | What it does |
|---|---|
| `bool GetDisk(ushort uChannel, ushort uDisk, ATADISKINFO *pOut)` | One disk, as an `ATADISKINFO`. `false` if there is none |
| `void GetADI(ATAATTACHEDINFO *pADI)`<br>`void DestroyADI(ATAATTACHEDINFO *pADI)` | All channels and their disks, and freeing that again |
| `bool ZeroDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData)` | Writes zeros everywhere. Ctrl+C stops it: it then returns `false`, and `Keyboard::KillCommand()` is `true` |
| `void Debug()` | Prints what the driver knows about the controller |
| `bool ReadSectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, void *pOut)` | Sectors of 512 bytes as they are on the disk, at most `ATA_RAW_SECTORS` (128) at once |
| `bool WriteSectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, const void *pData)` | Writes them. The disk loses its drive letter, and open files on it are closed, until `Rescan()`. `false` for the disk that TightOS started from |
| `bool Rescan(ushort uChannel, ushort uDisk)` | Looks for a file system on the disk again, which gives it a drive letter |

```cpp
#include "Common/Application/API.h"
#include "Common/String.H"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	ATAATTACHEDINFO All;
	ATADisks::GetADI(&All);
	for(ushort uChannel = 0; uChannel < All.uChannels; uChannel++)
	{
		for(ushort uDisk = 0; uDisk < All.Channel[uChannel].uMaxDisks; uDisk++)
		{
			const ATADISKINFO *pDisk = &All.Channel[uChannel].Disk[uDisk];
			if(pDisk->bPresent)
			{
				char sSize[32];
				printf("\nChannel %u, disk %u: %s, %s", uChannel, uDisk, pDisk->sModel,
					FriendlySize(sSize, sizeof(sSize), pDisk->uCapacity, 1));
			}
		}
	}
	ATADisks::DestroyADI(&All);
	return 0;
}
```

| Member of `ATAATTACHEDINFO` | Meaning |
|---|---|
| `ATACHANNELINFO *Channel`<br>`ushort uChannels` | The channels, and how many there are |

| Member of `ATACHANNELINFO` | Meaning |
|---|---|
| `ATADISKINFO *Disk`<br>`ushort uMaxDisks` | The disks, and how many to look at. Not all of them have to be there: see their `bPresent` |
| `ushort uDisks` | How many are there |
| `bool bPresent` | The channel is there |

| Structure | Members |
|---|---|
| `ATADISKINFO` | `sModel`, `sSerialNumber`, `sFirmwareRev`, `uHeads`, `uSectorsPerTrack`, `uBytesPerSector`, `uCylinders`, `uSectors`, `uCapacity` in bytes, `bPresent`, and `uReserved[ATADISK_BUS]`: how it is connected, `ATADISKBUS_IDE`, `_SATA`, `_NVME`, `_USB` or `_VIRTUAL` |

`ATA_DISKS_PER_CHANNEL` is 2. Disks that are used through the BIOS are not in here.

## Formatting

| Member of `FileSystem` | What it does |
|---|---|
| `bool FormatDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData)` | Formats it with the [Simple File System](../Kernel/SFS-Format.md), and gives it a letter |
| `bool GetDisk(const char *sPath, SYSSFSDISKINFO *pOut)` | The `SYSSFSDISKINFO` of a path: `cIdentifier` (the letter), `uChannel`, `uDisk`, `uCapacity` |
| `bool ReadBlocks(const char *sPath, uint uBlock, uint uCount, void *pOut)` | Blocks of the disk [as they are](../Kernel/SFS-Format.md), at most `SFS_MAX_READ_BLOCKS` (64). The structures are in `Common/SFSFormat.H`. Block 0 starts with the superblock, which has the size of a block: use a buffer of 8 KB for that one |
| `uint GetChanges(const char *sPath)` | A number that changes when anything is written to the disk |
| `bool Repair(const char *sPath, struct _tag_SFS_Repair *pRepair)` | One change to the map, a directory entry or a block, as an `SFSREPAIR`. For `scandisk`, see [Repairing a disk](../Kernel/SFS-Format.md#repairing-a-disk) |
| `bool MoveBlocks(const char *sPath, struct _tag_SFS_Move *pMove)` | Moves blocks of a file or directory to free ones, as an `SFSMOVE`. For `defrag`, see [Moving files](../Kernel/SFS-Format.md#moving-files) |
| `bool Recover(ushort uChannel, ushort uDisk, bool bWrite)` | Makes a damaged [superblock](../Kernel/SFS-Format.md#the-superblock) again. With `bWrite` `false` it only says if a disk without a letter can be recovered |
| `bool WriteBootCode(const char *sPath, const void *pCode, uint uBytes, bool bUefi)` | Writes the boot loader `boot\diskboot.bin` to the disk, or with `bUefi` `boot\efiboot.bin`. `install` does this last. The one for [UEFI](../Kernel/Boot.md#uefi) needs space at the end of the disk, that disks of an older version do not have: `SFSERROR_DISK_FULL`. With 0 bytes it only looks for that space |

## DISKPROGRESSCALLBACK

`void Progress(float fPercentComplete, void *pUserData)`. The library calls it now and then, with the `pUserData` that you gave. It can be
`NULL`.

## The settings of the disk cache

`Common/IOCacheSettings.h` reads [`System\IOCache.yaml`](../Kernel/DiskCache.md), for the kernel and `iocache`.

| Function | What it does |
|---|---|
| `void DefaultIOCacheSettings(SYSIOCACHESETTINGS *pOut)` | The settings without a file: on, with an automatic size, written after 2 seconds, nothing excluded |
| `bool ParseIOCacheSettings(char *sText, IOCACHEFILE *pOut)` | Reads the text of the file, which it changes. `false` with the error, and the defaults in `Settings`, if something is wrong |

| Member of `IOCACHEFILE` | Meaning |
|---|---|
| `SYSIOCACHESETTINGS Settings` | For `SYS_SFS_SETCACHE`. The defaults where the file says nothing |
| `uint uErrorLine`<br>`const char *sError` | The error and its line, from 1. The line is 0 if it is about the whole file, and `sError` is `NULL` if there is none |

`IOCACHE_SETTINGS_FILE` is the path of the file, and `IOCACHE_SETTINGS_SIZE` (8192) the most bytes that it can have.
