# DiskTools: checking, formatting and installing

What [`scandisk`, `defrag`, `diskman`, `format` and `install`](../Guide/Applications.md) share. None of the classes displays or asks anything: that is for the application.

In `Build.bat`: `DiskTools`.

| Include | What it has |
|---|---|
| `DiskTools/PhysicalDisks.h` | The hard disks of the PC, formatting and wiping them |
| `DiskTools/DiskChecker.h` | Checks the file system of a disk, and repairs it |
| `DiskTools/BlockMap.h` | Which blocks of a disk are used |
| `DiskTools/Installer.h` | Puts TediOS on a disk |

**`PhysicalDisks::Format()` and `Wipe()` erase a disk. Ask the user first.**

## PhysicalDisks

```cpp
#include "Common/Application/API.h"
#include "Common/DiskTools/PhysicalDisks.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	PHYSICALDISK Disks[PHYSICALDISK_MAX];
	const uint uCount = PhysicalDisks::List(Disks, PHYSICALDISK_MAX);
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		char sLine[128];
		PhysicalDisks::Describe(&Disks[uIndex], sLine, sizeof(sLine));
		printf("\n%s", sLine);			//C:  255.94 MB  Virtual HD
	}
	return 0;
}
```

| Member | What it does |
|---|---|
| `static uint List(PHYSICALDISK *pOut, uint uMax)` | The hard disks, at most `uMax`, in the order of the controllers. Returns how many. `PHYSICALDISK_MAX` is 16 |
| `static void Describe(const PHYSICALDISK *pDisk, char *sOut, int iMaxOut)` | A line like `C:  255.94 MB  Virtual HD`, with `--` instead of the letter when the disk is not formatted |
| `static bool Find(const char *sName, PHYSICALDISK *pOut)` | A disk by its letter, `D` or `D:`, or by its number in `List()` counted from 1, like `2`. `false` if there is none |
| `static bool Format(PHYSICALDISK *pDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData, char *sError, uint uErrorSize)` | Erases the disk and makes it an empty TediOS disk. `pDisk->cLetter` is its new letter then. `false` with the reason in `sError` |
| `static bool Wipe(PHYSICALDISK *pDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData, char *sError, uint uErrorSize)` | Overwrites the whole disk with zeros. It has no letter after that. Ctrl+C stops it, and `Keyboard::KillCommand()` stays `true` |

The disk that TediOS runs from is never formatted or wiped. `pCallback` is a [DISKPROGRESSCALLBACK](../API/Disks.md#diskprogresscallback), or `NULL`.

| Member of `PHYSICALDISK` | Meaning |
|---|---|
| `ushort uChannel`<br>`ushort uDisk` | Its place, see [Disks](../API/Disks.md) |
| `char cLetter` | The drive letter of the file system on it, 0 if it is not formatted |
| `bool bSystem` | TediOS runs from it |
| `ATADISKINFO Info` | The model, the size and more |

## DiskChecker

Checks in small steps, so that the application can draw and read keys in between. Checking only reads.

```cpp
DiskChecker *pChecker = new DiskChecker();
uint uResult = pChecker->Start('C') ? CHECK_MORE : CHECK_FAILED;
while(uResult == CHECK_MORE || uResult == CHECK_RESTARTED)
{
	uResult = pChecker->Step();
}
if(uResult == CHECK_FAILED)
{
	printf("\n%s", pChecker->ErrorText());
}
for(uint uIndex = 0; uIndex < pChecker->DescribedProblems(); uIndex++)
{
	printf("\n%s", pChecker->GetProblem(uIndex)->sText);
}
delete pChecker;
```

| Member | What it does |
|---|---|
| `bool Start(char cDrive)` | Begins, also a second time. `false` if the disk can not be checked, see `ErrorText()` |
| `uint Step()` | Checks a little more, and returns a `CHECK_*` |
| `void CheckAgain()` | From the first area, but remembers the bad blocks |
| `uint Area()`<br>`bool IsChecked(uint uArea)`<br>`uint Percent()` | The `CHECKAREA_*` that it works on, or `CHECKAREA_COUNT` at the end. Whether an area is done: damage can stop the check before the last one. And how far it is |
| `const CHECKTOTALS *Totals()` | The numbers of the disk, see `CHECKTOTALS` |
| `uint ProblemCount()`<br>`uint ProblemCount(uint uArea)` | All problems, or those of an area |
| `uint DescribedProblems()`<br>`const CHECKPROBLEM *GetProblem(uint uIndex)` | Those that have a description, at most `CHECK_MAX_PROBLEMS` (200) |
| `const char *FixText(uint uProblem)` | What `Fix()` will do, or `NULL` if this can not be repaired |
| `uint Fix(uint uProblem, bool bSave)` | Repairs one problem, and returns a `FIX_*`. With `bSave`, lost blocks become files in the directory `Found` of the disk, instead of free space |
| `const char *FixError()`<br>`const char *ErrorText()` | Why repairing failed, and why checking failed |
| `bool SetBadBlocks(const uint *pBlocks, uint uCount)` | The blocks that could not be read, when the application has read the whole disk. They are copied |
| `char Drive()`<br>`const char *Root()` | The letter, and a path like `C:\` |
| `uint RootBlock()` | The first block that is not of the boot area or the map |
| `uint BlockState(uint uBlock)`<br>`BlockMap *Map()` | The value of a block in the map, and the whole [map](#blockmap) |
| `uint ItemCount()`<br>`const CHECKITEM *GetItem(uint uItem)` | Every file and directory, after a check without problems. 0 is the root directory. For applications that move files |
| `uint Changes()` | What `FileSystem::GetChanges()` was when the disk was checked |

When another application writes to the disk, the check waits until that is done and starts again, at most `CHECK_MAX_RESTARTS` (20) times.

| Result of `Step()` | Meaning |
|---|---|
| `CHECK_MORE` | Call it again |
| `CHECK_RESTARTED` | The same, but it started from the first area again, because the disk was changed |
| `CHECK_DONE` | Everything is checked, or as much as the damage allows |
| `CHECK_FAILED` | It could not be checked, see `ErrorText()` |

| Result of `Fix()` | Meaning |
|---|---|
| `FIX_DONE` | It is repaired |
| `FIX_CHECK_AGAIN` | Also repaired, but check the disk again before anything else is repaired |
| `FIX_CHANGED` | Another application has changed the disk: check it again |
| `FIX_FAILED` | See `FixError()` |

| Area | What is checked |
|---|---|
| `CHECKAREA_SUPERBLOCK` | The [superblock](../Kernel/SFS-Format.md#the-superblock) |
| `CHECKAREA_MAP` | The map of the blocks |
| `CHECKAREA_DIRECTORIES` | All files and directories |
| `CHECKAREA_LOST` | Blocks that are used, but by no file |
| `CHECKAREA_SURFACE` | Whether every block can be read. Not by `Step()`: the application does that, and calls `SetBadBlocks()` |

| Member of `CHECKPROBLEM` | Meaning |
|---|---|
| `uint uArea`<br>`uint uKind` | The `CHECKAREA_*` and the `PROBLEM_*` |
| `char *sText` | What is wrong, for the user |
| `uint uItem` | The file or directory, for `GetItem()` |
| `uint uBlock`<br>`uint uPrevious`<br>`uint uOther` | For some kinds, see below |

| Kind | What is wrong |
|---|---|
| `PROBLEM_NOT_FIXABLE` | Something that `Fix()` can not repair |
| `PROBLEM_SUPERBLOCK` | The superblock |
| `PROBLEM_NOT_RESERVED` | Blocks of the boot area and the map are not marked as reserved |
| `PROBLEM_RESERVED` | Blocks for files are |
| `PROBLEM_NAME`, `PROBLEM_SAME_NAME` | The name of `uItem` is not valid, or another one in its directory has it |
| `PROBLEM_ATTRIBUTES` | Those of `uItem` |
| `PROBLEM_NO_BLOCKS`, `PROBLEM_SIZE` | `uItem` has no blocks, or its size does not match them |
| `PROBLEM_CHAIN` | The blocks of `uItem` do not end as they should. `uPrevious` is the last good one, or 0 |
| `PROBLEM_CROSSED` | `uBlock` of `uItem` also belongs to `uOther`. `uPrevious` is the block before it |
| `PROBLEM_BAD_BLOCK` | `uBlock` can not be read |
| `PROBLEM_LOST` | Blocks that belong to nothing |

| Member of `CHECKITEM` | Meaning |
|---|---|
| `char sName[FILE_MAX_NAME]`<br>`bool bDirectory` | Its name, and what it is |
| `uint uParent` | The index of its directory. The root directory, 0, has itself. `CHECK_NO_ITEM` stands for none |
| `uint uEntryBlock`<br>`uint uEntryIndex` | Where its directory entry is. The root directory has none |
| `uint uFirstBlock`<br>`uint uBlocks` | Its first block, and how many belong to it and to nothing else |
| `uint uNameHash` | Of the name in capitals, to find two with the same name |

| Member of `CHECKTOTALS` | Meaning |
|---|---|
| `uint uBlockSize` | In bytes |
| `uint uTotalBlocks`<br>`uint uFreeBlocks`<br>`uint uUsedBlocks` | Used by files and directories, or lost |
| `uint uBadBlocks`<br>`uint uLostBlocks` | Can not be read, and belong to nothing |
| `uint uFiles`<br>`uint uDirectories` | Without the root directory |

For the library itself: `CHECK_BUFFER_SIZE` (65536) holds a block of any size, and after `CHECK_WAIT_TIME` (100) milliseconds it looks if somebody still writes. After
`CHECK_QUIET_WAITS` (5) times without writing it starts again, and after `CHECK_MAX_WAITS` (600) in all it gives up.

## BlockMap

The map says for each block of a disk if it is free, or which one comes next. That of a disk of 2 TB has 1 GB, so only the parts that were used last are in memory.

| Member | What it does |
|---|---|
| `bool Open(const char *sRoot, const SUPERBLOCK *pSB)` | `false` if there is not enough memory. The superblock must have been checked |
| `void Close()` | Frees the memory |
| `uint Get(uint uBlock)` | The value of a block. When the disk can not be read, `Failed()` is `true` and this is `SFSMAP_RESERVED` |
| `void Set(uint uBlock, uint uValue)` | Only in memory: for what the application has just written to the disk with `FileSystem::Repair()` or `MoveBlocks()` |
| `void Forget()` | Everything has to be read again, because another application has written to the disk |
| `uint PieceCount()`<br>`uint PieceEntries()`<br>`bool ReadPiece(uint uPiece)` | To read the whole map in order: how many pieces it has, how many blocks are in one, a power of 2, and reading one now |
| `bool Failed()`<br>`uint FailedBlock()` | The disk could not be read, and the block of the map where that was |

`BLOCKMAP_MEMORY` (16 MB) is the most that is in memory, in pieces of `BLOCKMAP_PIECE` (65536) bytes. `BLOCKMAP_NO_SLOT` is a piece that is not there.

## Installer

```cpp
char sError[256];
const char cSource = Installer::FindSource('D');
if(!cSource || !Installer::Install(cSource, 'D', NULL, NULL, sError, sizeof(sError)))	//D: was formatted before.
{
	return 1;
}
```

| Member | What it does |
|---|---|
| `static char FindSource(char cTarget)` | Where TediOS comes from: the CD if it is in the drive, otherwise the first other disk that has it, not `cTarget`. 0 if there is none |
| `static bool HasTediOS(char cDisk)` | The disk has what TediOS is installed from: the kernel and the boot loader |
| `static bool Install(char cSource, char cTarget, INSTALLPROGRESS pProgress, void *pUserData, char *sError, uint uErrorSize)` | Copies everything to a formatted disk. `false` with the reason in `sError` |
| `static bool IsInstalled(char cDisk)` | TediOS was installed on this disk. `false` for a CD or a USB stick that it can be installed from, and when an installation did not finish |
| `static char FindInstalled()` | The letter of the first disk where that is so, 0 if there is none |

[Installing](../Guide/Installing.md) says what is replaced on a disk that has TediOS already, and what is kept. `pProgress` can be `NULL`. It is an `INSTALLPROGRESS`, `void OnProgress(uint uPercent, const char *sWhat, void *pUserData)`,
and is called before each file. `sWhat` is `NULL` at the end.

| Constant | Value |
|---|---|
| `INSTALL_APPS_DIRECTORY`, `INSTALL_SYSTEM_DIRECTORY` | `Apps`, `System` |
| `INSTALL_DEVELOPMENT_DIRECTORY`, `INSTALL_APPDATA_DIRECTORY` | `Development`, `AppData` |
| `INSTALL_DOCUMENTATION_DIRECTORY`, `INSTALL_BOOT_DIRECTORY` | `Documentation`, `boot` |
| `INSTALL_KERNEL_FILE` | `KERNEL.BIN` |
| `INSTALL_BOOT_FILE`, `INSTALL_UEFI_FILE` | `boot\DISKBOOT.BIN`, `boot\EFIBOOT.BIN`, the boot loaders |
| `INSTALL_MARKER_DIRECTORY`, `INSTALL_MARKER_FILE` | `AppData\Install`, `AppData\Install\Install.yaml`: written last, `IsInstalled()` looks for it |
