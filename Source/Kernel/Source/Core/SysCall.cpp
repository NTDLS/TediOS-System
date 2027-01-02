////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNEL_SYSCALL_CPP_
#define _KERNEL_SYSCALL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Handles the system calls that processes make with the instruction "syscall".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Acpi.h"
#include "../../../Common/STDLib.H"

#include "Efi.h"
#include "Debugging.h"
#include "Diagnostics.h"
#include "KernelLog.h"
#include "DriverLoader.h"
#include "SysCall.H"
#include "GDT.H"
#include "IoApic.h"
#include "IRQ.H"
#include "LineEditor.h"
#include "Loader.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Pipes.h"
#include "Ipc.h"
#include "FileWatch.h"
#include "Power.h"
#include "Clipboard.h"
#include "Processor.h"
#include "Random.h"
#include "Scheduler.h"
#include "System.h"
#include "VirtualMemory.h"

#include "../Drivers/Backlight.h"
#include "../Drivers/ATADisks.h"
#include "../Drivers/Clock.h"
#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/PointerShapes.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/Mouse.h"
#include "../Drivers/PS2Controller.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

#include "../FileSystems/DiskCache.h"
#include "../FileSystems/Drives.h"
#include "../FileSystems/FileManager.h"
#include "../FileSystems/SimpleFileSystem.h"

#include "../Network/Network.h"
#include "../Network/Wifi.h"
#include "../Desktop/Desktops.h"
#include "../Desktop/RemoteScreen.h"
#include "../Sound/Mixer.h"
#include "../Drivers/Display.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers of the processor for "syscall".
#define MSR_EFER			0xC0000080u
#define MSR_STAR			0xC0000081u	//The selectors.
#define MSR_LSTAR			0xC0000082u	//The address of the kernel.
#define MAX_DEBUG_THREADS	256			//Of SYS_DEBUG_LISTTHREADS.
#define MSR_SYSCALL_MASK	0xC0000084u	//The flags that it turns off.
#define MSR_KERNEL_GS		0xC0000102u	//What SWAPGS exchanges with the address in GS.
#define EFER_SYSCALL		0x001u

#define FLAG_TRAP			0x00100u
#define FLAG_INTERRUPTS		0x00200u
#define FLAG_DIRECTION		0x00400u
#define FLAG_IO_LEVEL		0x03000u
#define FLAG_NESTED			0x04000u
#define FLAG_ALIGNMENT		0x40000u

static void WriteMsr(uint uRegister, ui64 uValue)
{
	__asm__ __volatile__ ("wrmsr" : : "c" (uRegister), "a" ((uint)uValue), "d" ((uint)(uValue >> 32)) : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Tells the processor what "syscall" and "sysret" do. It starts syscall_entry with interrupts off, and without the flags that
//	a process could disturb the kernel with: single steps, the direction of copies, nested tasks and alignment checks.
bool SysCall_InstallCpu()
{
	uint uLow, uHigh;
	__asm__ __volatile__ ("rdmsr" : "=a" (uLow), "=d" (uHigh) : "c" (MSR_EFER));
	WriteMsr(MSR_EFER, ((ui64)uHigh << 32) | uLow | EFER_SYSCALL);

	//"syscall" uses the first selector for code and the one after it for the stack. "sysret" adds 16 to the second one for
	//	64-bit code, and 8 for the stack.
	WriteMsr(MSR_STAR, ((ui64)USER_CODE32_SELECTOR << 48) | ((ui64)KERNEL_CODE_SELECTOR << 32));
	WriteMsr(MSR_LSTAR, (uintptr_t)syscall_entry);
	WriteMsr(MSR_SYSCALL_MASK, FLAG_TRAP | FLAG_INTERRUPTS | FLAG_DIRECTION | FLAG_IO_LEVEL | FLAG_NESTED | FLAG_ALIGNMENT);
	WriteMsr(MSR_KERNEL_GS, (uintptr_t)GDT_SysCallStack());

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Through a copy: the memory of a process must not be used with the KLOCK of the memory manager.
static void GetMemoryInfo(SYSMEMORYINFO *pOut)
{
	MEMORYMANAGERPAGES Pages;
	SYSMEMORYINFO Info;
	memset(&Info, 0, sizeof(Info));

	Mem->GetPhysicalInfo(&Info.Physical);
	Mem->GetStatusInfo(&Info.Status);
	Mem->GetPageInfo(&Pages);

	Info.uPageCount = Pages.uCount - Pages.uHardware;
	Info.uManagerPages = Pages.uManagerPages;
	Info.uUsedPages = Pages.uUsed;
	Info.uPageSize = Pages.uSize;
	memcpy(pOut, &Info, sizeof(Info));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool GetATADisk(ushort uChannel, ushort uDisk, ATADISKINFO *pOut)
{
	ATADISKINFO *pDisk = ATA->Disk(uChannel, uDisk);
	if(!pDisk)
	{
		return false;
	}
	memcpy(pOut, pDisk, sizeof(ATADISKINFO));
	pOut->uReserved[ATADISK_BUS] = ATA->Kind(uChannel); //ATAKIND has the values of ATADISKBUS_*.
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ZeroATASectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount)
{
	ATADISKINFO *pDisk = ATA->Disk(uChannel, uDisk);
	if(!pDisk || uCount < 1 || uCount > 255
		|| uStartSector >= pDisk->uSectors || uCount > pDisk->uSectors - uStartSector)
	{
		return false;
	}

	(void)SFS->SyncDisk(uChannel, uDisk); //What the write cache has would be written over this later.
	bool bResult = ATA->ZeroSectors(uChannel, uDisk, uStartSector, uCount);
	SFS->DiskChanged(uChannel, uDisk); //This can destroy its file system.
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Reads or writes sectors of a disk as they are. Through a buffer of the kernel: drivers need memory that does not move.
static bool RawATASectors(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, byte *pMemory, bool bWrite)
{
	static byte *pBuffer = NULL; //With gStorageLock.
	ATADISKINFO *pDisk = ATA->Disk(uChannel, uDisk);
	if(!pDisk || uCount < 1 || uCount > ATA_RAW_SECTORS
		|| uStartSector >= pDisk->uSectors || uCount > pDisk->uSectors - uStartSector)
	{
		return false;
	}
	if(!pBuffer && !(pBuffer = (byte *)malloc(ATA_RAW_SECTORS * SECTOR_SIZE)))
	{
		return false;
	}

	(void)SFS->SyncDisk(uChannel, uDisk); //What the write cache has is read, and is not written over what comes now.
	if(!bWrite)
	{
		if(!ATA->ReadSectors(uChannel, uDisk, uStartSector, uCount, pBuffer))
		{
			return false;
		}
		memcpy(pMemory, pBuffer, uCount * SECTOR_SIZE);
		return true;
	}

	SFSENUMDISK *pVolume = SFS->GetDisk(uChannel, uDisk);
	if(pVolume && pVolume->cIdentifier && pVolume->cIdentifier == SFS->BootDisk())
	{
		return false;
	}
	SFS->DetachDisk(uChannel, uDisk); //Its file system is no longer what the kernel knows of it.
	memcpy(pBuffer, pMemory, uCount * SECTOR_SIZE);
	return ATA->WriteSectors(uChannel, uDisk, uStartSector, uCount, pBuffer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Looks for a file system on the disk again.
static bool RescanATADisk(ushort uChannel, ushort uDisk)
{
	ATADISKINFO *pDisk = ATA->Disk(uChannel, uDisk);
	SFSENUMDISK *pVolume = SFS->GetDisk(uChannel, uDisk);
	if(!pDisk || (pVolume && pVolume->cIdentifier && pVolume->cIdentifier == SFS->BootDisk()))
	{
		return false;
	}
	SFS->DetachDisk(uChannel, uDisk);
	SFS->AttachDisk(uChannel, uDisk, pDisk->uSectors);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool GetSFSDisk(const char *sPath, SYSSFSDISKINFO *pOut)
{
	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk)
	{
		return false;
	}
	pOut->cIdentifier = pDisk->cIdentifier;
	pOut->uChannel = pDisk->uChannel;
	pOut->uDisk = pDisk->uDisk;
	pOut->uCapacity = (ui64)pDisk->uSectors * SECTOR_SIZE;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool GetConsoleInfo(uint uId, SYSCONSOLEINFO *pOut)
{
	MutexGuard Guard(&gDisplayLock);
	VCONSOLE *pConsole = Consoles::FindShown(uId);
	if(!pConsole)
	{
		return false;
	}
	pConsole->Text.GetHostInfo(pOut);
	pOut->bGraphics = pConsole->uGraphicsWidth != 0;
	pOut->uResult = pConsole->uResult;
	pOut->iExitCode = pConsole->iExitCode;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WaitForInput(void)
{
	(void)PS2Controller::WaitForInput(true, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Never trust a pointer from a process. These terminate the process if the pointer is not valid, and then do not return.
*/
static void RequireInput(struct regs *r, uintptr_t uAddress, uintptr_t uBytes)
{
	if(!IsProcessRange(uAddress, uBytes, false))
	{
		CrashProcess("Invalid pointer passed to the kernel", r, 0);
	}
}

//For what the kernel writes. The kernel could also write to the code of a library, which every process has.
static void RequireOutput(struct regs *r, uintptr_t uAddress, uintptr_t uBytes)
{
	if(!IsProcessRange(uAddress, uBytes, true))
	{
		CrashProcess("Invalid pointer passed to the kernel", r, 0);
	}
}

//The same for structures that the kernel only writes to: cleared first, so that their reserved fields, and those that are not written, are 0.
static void RequireRecords(struct regs *r, uintptr_t uAddress, uintptr_t uBytes)
{
	RequireOutput(r, uAddress, uBytes);
	memset((void *)uAddress, 0, uBytes);
}

//The reserved fields of what a process passes in are 0: a later version can give them a meaning, and an application that does not know it must not set it.
template <class TRecord> static bool IsReservedClear(const TRecord &Record)
{
	for(uint uField = 0; uField < sizeof(Record.uReserved) / sizeof(Record.uReserved[0]); uField++)
	{
		if(Record.uReserved[uField])
		{
			return false;
		}
	}
	return true;
}

//Flags and values that have no meaning yet are refused, for the same reason.
#define FILE_OPEN_FLAGS		(FILE_READ | FILE_WRITE | FILE_CREATE | FILE_TRUNCATE | FILE_APPEND | FILE_SHARED)
#define FORM_FLAGS			(FORM_BOTTOM | FORM_TOPMOST | FORM_NOTASKBAR | FORM_NOACTIVATE | FORM_NOMOUSE | FORM_NOMAXIMIZE)

//With gDisplayLock.
static bool DrawGraphics(struct regs *r, uintptr_t uAddress)
{
	GRAPHICSIMAGE Image;
	RequireInput(r, uAddress, sizeof(GRAPHICSIMAGE));
	memcpy(&Image, (const void *)uAddress, sizeof(GRAPHICSIMAGE)); //Another thread of the process could change it.

	GRAPHICSMODE Mode;
	if(!IsReservedClear(Image) || !Graphics->IsValid(&Image) || !Graphics->GetCurrentMode(&Mode))
	{
		return false;
	}

	//From the first line of the image to the last line that is drawn. This can not overflow, the screen is too small.
	RequireInput(r, (uintptr_t)Image.pPixels, (Image.uY + Image.uHeight) * Mode.uWidth * sizeof(uint));
	Graphics->Draw(&Image);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Returns the length of the text, or uMaxLength if it is longer: then the rest is not checked.
static uint RequireText(struct regs *r, uintptr_t uAddress, uint uMaxLength = 0xFFFFFFFFu)
{
	uint uLength = 0;
	for(;;)
	{
		//As much of it as is in the same page. The check has to walk the page tables.
		const uint uPart = MEMORY_PAGE_SIZE - ((uAddress + uLength) % MEMORY_PAGE_SIZE);
		RequireInput(r, uAddress + uLength, uPart);
		for(const uint uEnd = uLength + uPart; uLength < uEnd; uLength++)
		{
			if(uLength == uMaxLength || !((const char *)uAddress)[uLength])
			{
				return uLength;
			}
		}
	}
}

static bool ReadDiskBlocks(struct regs *r, const char *sPath, uint uBlock, uint uCount, uintptr_t uOut)
{
	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk || uCount > SFS_MAX_READ_BLOCKS)
	{
		return false;
	}
	RequireOutput(r, uOut, uCount * pDisk->SB.uBlockSize);
	return Files->ReadBlocks(pDisk, uBlock, uCount, (void *)uOut);
}

static bool RepairDisk(struct regs *r, const char *sPath, uintptr_t uAddress)
{
	SFSREPAIR Repair;
	RequireOutput(r, uAddress, sizeof(SFSREPAIR));
	memcpy(&Repair, (const void *)uAddress, sizeof(SFSREPAIR)); //Another thread of the process could change it.

	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk || !IsReservedClear(Repair))
	{
		return false;
	}
	const bool bResult = Files->Repair(pDisk, &Repair);
	memcpy((void *)uAddress, &Repair, sizeof(SFSREPAIR));
	return bResult;
}

static bool MoveDiskBlocks(struct regs *r, const char *sPath, uintptr_t uAddress)
{
	SFSMOVE Move;
	RequireOutput(r, uAddress, sizeof(SFSMOVE));
	memcpy(&Move, (const void *)uAddress, sizeof(SFSMOVE));

	SFSENUMDISK *pDisk = SFS->GetDisk(sPath);
	if(!pDisk || !IsReservedClear(Move))
	{
		return false;
	}
	const bool bResult = Files->MoveBlocks(pDisk, &Move);
	memcpy((void *)uAddress, &Move, sizeof(SFSMOVE));
	return bResult;
}

//The paths of a call, as the kernel uses them: complete ones stay in the memory of the process, the others are copies here.
struct CALLPATHS
{
	const char *sFirst;		//The path in the first parameter, NULL if the call has none.
	const char *sSecond;	//The new name of SYS_FILE_RENAME.
	char sFirstFull[APPLICATION_MAX_PATH];
	char sSecondFull[APPLICATION_MAX_PATH];
};

//A path without a drive letter is relative to the current directory of the process, or if it starts with '\', to the root of that disk. Returns
//	the complete path in sFull, without "." and "..", or "" if it is too long. The kernel's own paths do not come through here: those without a
//	letter are on the disk that TightOS started from.
static const char *CompletePath(struct regs *r, uintptr_t uAddress, char *sFull)
{
	const uint uLength = RequireText(r, uAddress, APPLICATION_MAX_PATH);
	const char *sPath = (const char *)uAddress;
	if(!uLength || (uLength > 1 && sPath[1] == ':'))
	{
		return sPath;
	}
	char sCopy[APPLICATION_MAX_PATH]; //Another thread of the process could change it.
	if(uLength >= APPLICATION_MAX_PATH)
	{
		sFull[0] = '\0';
		return sFull;
	}
	memcpy(sCopy, sPath, uLength);
	sCopy[uLength] = '\0';

	GetProcessDirectory(sFull, APPLICATION_MAX_PATH);
	if(!sFull[0])
	{
		return sCopy[0] == '\0' ? sFull : (const char *)uAddress; //No current directory: like a path of the kernel.
	}
	uint uOut = strlen(sFull);
	if(sCopy[0] == '\\' || sCopy[0] == '/')
	{
		uOut = 2;
	}
	else if(sFull[uOut - 1] == '\\')
	{
		uOut--;
	}

	for(const char *sPart = sCopy; *sPart;)
	{
		uint uPart = 0;
		while(sPart[uPart] && sPart[uPart] != '\\' && sPart[uPart] != '/')
		{
			uPart++;
		}
		if(uPart == 2 && sPart[0] == '.' && sPart[1] == '.')
		{
			while(uOut > 2 && sFull[--uOut] != '\\')
			{
			}
		}
		else if(uPart && !(uPart == 1 && sPart[0] == '.'))
		{
			if(uOut + 1 + uPart >= APPLICATION_MAX_PATH)
			{
				sFull[0] = '\0';
				return sFull;
			}
			sFull[uOut++] = '\\';
			memcpy(sFull + uOut, sPart, uPart);
			uOut += uPart;
		}
		sPart += uPart + (sPart[uPart] ? 1 : 0);
	}
	if(uOut <= 2)
	{
		sFull[uOut++] = '\\'; //The root is "C:\".
	}
	sFull[uOut] = '\0';
	return sFull;
}

//Completes the paths of the system calls that have some. All of them have their first one in the first parameter.
static void CompletePaths(struct regs *r, CALLPATHS *pPaths)
{
	pPaths->sFirst = NULL;
	pPaths->sSecond = NULL;
	switch(r->rax)
	{
		case SYS_FILE_RENAME:
			pPaths->sSecond = CompletePath(r, r->rdx, pPaths->sSecondFull);
			//Falls through.
		case SYS_FILE_OPEN:
		case SYS_FILE_GETINFO:
		case SYS_FILE_DELETE:
		case SYS_FILE_SETTIME:
		case SYS_FILE_SETATTRIBUTES:
		case SYS_FILE_WATCH:
		case SYS_DIR_CREATE:
		case SYS_DIR_DELETE:
		case SYS_DIR_READ:
		case SYS_SFS_GETDISK:
		case SYS_SFS_GETFREE:
		case SYS_SFS_WRITEBOOT:
		case SYS_SFS_READBLOCKS:
		case SYS_SFS_GETCHANGES:
		case SYS_SFS_REPAIR:
		case SYS_SFS_MOVE:
		case SYS_PROCESS_RUN:
		case SYS_PROCESS_START:
		case SYS_CONSOLE_START:
		case SYS_PIPE_START:
		case SYS_CHANNEL_START:
		case SYS_PROCESS_SETDIRECTORY:
		case SYS_DEBUG_EXPECT:
			pPaths->sFirst = CompletePath(r, r->rsi, pPaths->sFirstFull);
			break;
		case SYS_SFS_SYNC: //Without a path, all disks.
			pPaths->sFirst = r->rsi ? CompletePath(r, r->rsi, pPaths->sFirstFull) : NULL;
			break;
	}
}

//The directory that a call which starts a process has as its last argument, "" for NULL, in sOut (APPLICATION_MAX_PATH). False if it is too long.
static bool CopyStartDirectory(struct regs *r, char *sOut)
{
	sOut[0] = '\0';
	if(!r->r9)
	{
		return true;
	}
	const uint uLength = RequireText(r, r->r9, APPLICATION_MAX_PATH);
	if(uLength >= APPLICATION_MAX_PATH)
	{
		return false;
	}
	memcpy(sOut, (const void *)r->r9, uLength);
	sOut[uLength] = '\0';
	return true;
}

//The system calls that start a process. The texts are copied first: another thread of the process can change them or free their memory, and it
//	may only crash for that where nothing is half done, and where the thread has what is allocated.
static uint StartProcess(struct regs *r, const char *sFile, const char *sArguments)
{
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, sFile, sizeof(sPath) - 1);
	sPath[sizeof(sPath) - 1] = '\0';
	char sDirectory[APPLICATION_MAX_PATH];
	if(!CopyStartDirectory(r, sDirectory))
	{
		return PROCESS_NO_DIRECTORY;
	}

	if(r->rax == SYS_PROCESS_RUN)
	{
		RequireOutput(r, r->r10, sizeof(int));
		return RunApplication(sPath, sArguments, (int *)r->r10, r->r8, sDirectory);
	}
	if(r->rax == SYS_PIPE_START)
	{
		RequireOutput(r, r->r8, sizeof(uint));
		return Pipes::Start(sPath, sArguments, r->r10, (uint *)r->r8, sDirectory);
	}

	RequireOutput(r, r->r10, sizeof(uint));
	SYSCONSOLESTART Options;
	const bool bHosted = r->rax == SYS_CONSOLE_START;
	const bool bOptions = bHosted && r->r8;
	if(bOptions)
	{
		RequireInput(r, r->r8, sizeof(SYSCONSOLESTART));
		memcpy(&Options, (const void *)r->r8, sizeof(SYSCONSOLESTART));
		if(!IsReservedClear(Options))
		{
			return PROCESS_INVALID;
		}
	}
	return StartApplication(sPath, sArguments, (uint *)r->r10, bHosted, bOptions ? &Options : NULL, NULL, INPUT_NONE, 0, sDirectory);
}

//The same, with a copy of the arguments.
static uint StartProcess(struct regs *r, const char *sFile)
{
	const uint uLength = RequireText(r, r->rdx, PROCESS_MAX_ARGUMENTS);
	if(uLength >= PROCESS_MAX_ARGUMENTS)
	{
		return PROCESS_LONG_ARGUMENTS;
	}
	THREAD *pThread = Scheduler::Current();
	char *sArguments = (char *)malloc(uLength + 1);
	if(!sArguments)
	{
		return PROCESS_NO_MEMORY;
	}
	pThread->pCallMemory = sArguments;
	memcpy(sArguments, (const void *)r->rdx, uLength);
	sArguments[uLength] = '\0';
	const uint uResult = StartProcess(r, sFile, sArguments);
	pThread->pCallMemory = NULL;
	free(sArguments);
	return uResult;
}

static uint StartChannelProcess(struct regs *r, const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, sFile, sizeof(sPath) - 1);
	sPath[sizeof(sPath) - 1] = '\0';
	const uint uLength = RequireText(r, r->rdx, PROCESS_MAX_ARGUMENTS);
	if(uLength >= PROCESS_MAX_ARGUMENTS)
	{
		return PROCESS_LONG_ARGUMENTS;
	}
	RequireOutput(r, r->r10, sizeof(uint));
	RequireOutput(r, r->r8, sizeof(uint));
	char sDirectory[APPLICATION_MAX_PATH];
	if(!CopyStartDirectory(r, sDirectory))
	{
		return PROCESS_NO_DIRECTORY;
	}
	THREAD *pThread = Scheduler::Current();
	char *sArguments = (char *)malloc(uLength + 1);
	if(!sArguments)
	{
		return PROCESS_NO_MEMORY;
	}
	pThread->pCallMemory = sArguments;
	memcpy(sArguments, (const void *)r->rdx, uLength);
	sArguments[uLength] = '\0';
	const uint uResult = Ipc::Start(sPath, sArguments, (uint *)r->r10, (uint *)r->r8, sDirectory);
	pThread->pCallMemory = NULL;
	free(sArguments);
	return uResult;
}

//The message of the process is copied before and after, so that a bad pointer never ends it while the lock of the channels is held.
static uint SendMessageCall(struct regs *r, uint uChannel, uintptr_t uMessage, uint uTimeout)
{
	CHANNELMESSAGE Message;
	RequireInput(r, uMessage, sizeof(Message));
	memcpy(&Message, (const void *)uMessage, sizeof(Message));
	if(Message.uBytes > CHANNEL_MAX_BYTES || Message.uHandles > CHANNEL_MAX_HANDLES || !IsReservedClear(Message))
	{
		return CHANNEL_INVALID;
	}
	uint uHandles[CHANNEL_MAX_HANDLES];
	if(Message.uBytes) //Without any, the pointer can be NULL.
	{
		RequireInput(r, (uintptr_t)Message.pData, Message.uBytes);
	}
	if(Message.uHandles)
	{
		RequireInput(r, (uintptr_t)Message.pHandles, Message.uHandles * sizeof(uint));
		memcpy(uHandles, Message.pHandles, Message.uHandles * sizeof(uint));
	}

	byte *pData = (byte *)malloc(Message.uBytes + 1);
	if(!pData)
	{
		return CHANNEL_NO_MEMORY;
	}
	THREAD *pThread = Scheduler::Current();
	pThread->pCallMemory = pData;
	memcpy(pData, Message.pData, Message.uBytes);
	const uint uResult = Ipc::Send(uChannel, pData, Message.uBytes, uHandles, Message.uHandles, uTimeout);
	pThread->pCallMemory = NULL;
	if(uResult != CHANNEL_OK)
	{
		free(pData);
	}
	return uResult;
}

static uint ReceiveMessageCall(struct regs *r, uint uChannel, uintptr_t uMessage, uint uTimeout)
{
	CHANNELMESSAGE Message;
	RequireOutput(r, uMessage, sizeof(Message));
	memcpy(&Message, (const void *)uMessage, sizeof(Message));
	if(!IsReservedClear(Message))
	{
		return CHANNEL_INVALID;
	}
	const uint uBytes = (Message.uBytes > CHANNEL_MAX_BYTES) ? CHANNEL_MAX_BYTES : Message.uBytes;
	const uint uRoom = (Message.uHandles > CHANNEL_MAX_HANDLES) ? CHANNEL_MAX_HANDLES : Message.uHandles;
	if(uBytes)
	{
		RequireOutput(r, (uintptr_t)Message.pData, uBytes);
	}
	if(uRoom)
	{
		RequireOutput(r, (uintptr_t)Message.pHandles, uRoom * sizeof(uint));
	}

	IPCRECEIVED Received;
	Received.uBytes = uBytes;
	Received.uHandles = uRoom;
	const uint uResult = Ipc::Receive(uChannel, &Received, uTimeout);
	if(uResult == CHANNEL_OK)
	{
		THREAD *pThread = Scheduler::Current();
		pThread->pCallMemory = Received.pData;
		memcpy(Message.pData, Received.pData, Received.uBytes);
		memcpy(Message.pHandles, Received.uHandle, Received.uHandles * sizeof(uint));
		pThread->pCallMemory = NULL;
		free(Received.pData);
	}
	if(uResult == CHANNEL_OK || uResult == CHANNEL_TOO_SMALL)
	{
		((CHANNELMESSAGE *)uMessage)->uBytes = Received.uBytes;
		((CHANNELMESSAGE *)uMessage)->uHandles = Received.uHandles;
	}
	return uResult;
}

//The items are copied, so that the memory of the process is not used while the locks of the network are held.
static uint PollCall(struct regs *r, uintptr_t uItems, uint uCount, uint uTimeout)
{
	if(uCount > NETPOLL_MAX)
	{
		return NET_ERROR;
	}
	if(uCount)
	{
		RequireOutput(r, uItems, uCount * sizeof(NETPOLL));
	}
	NETPOLL *pItems = (NETPOLL *)malloc(uCount * sizeof(NETPOLL) + 1);
	if(!pItems)
	{
		return NET_ERROR;
	}
	THREAD *pThread = Scheduler::Current();
	pThread->pCallMemory = pItems;
	memcpy(pItems, (const void *)uItems, uCount * sizeof(NETPOLL));
	const uint uResult = Network::Poll(pItems, uCount, uTimeout, CurrentProcessId());
	memcpy((void *)uItems, pItems, uCount * sizeof(NETPOLL));
	pThread->pCallMemory = NULL;
	free(pItems);
	return uResult;
}

static uint CreateForm(struct regs *r, uintptr_t uAddress)
{
	FORMCREATE Create;
	RequireOutput(r, uAddress, sizeof(FORMCREATE));
	memcpy(&Create, (const void *)uAddress, sizeof(FORMCREATE));
	Create.sTitle[FORM_TITLE_SIZE - 1] = '\0';
	return (!IsReservedClear(Create) || (Create.uFlags & ~FORM_FLAGS)) ? 0 : Desktops::CreateForm(&Create);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
	Called by "syscall_entry" in "Start.asm". Whatever is left in r->rax is returned to the process.
*/
static uintptr_t Dispatch(struct regs *r, const CALLPATHS *pPaths);

//The system calls for files and disks. They have gStorageLock, see FileManager.h.
static bool IsStorageCall(uintptr_t uCall)
{
	const uintptr_t uGroup = uCall & SYS_GROUP_MASK;
	return uGroup == SYS_GROUP_ATA || uGroup == SYS_GROUP_SFS || uGroup == SYS_GROUP_FILE;
}

//Is it a call for a file of a disk that another process has? Then ServedCall() does it, without gStorageLock: see Drives.h.
static bool IsServedCall(struct regs *r, const CALLPATHS *pPaths)
{
	switch(r->rax)
	{
		case SYS_FILE_CLOSE:
		case SYS_FILE_READ:
		case SYS_FILE_WRITE:
		case SYS_FILE_SEEK:
		case SYS_FILE_SETSIZE:
		case SYS_FILE_GETSIZE:
		case SYS_FILE_LOCK:
		case SYS_FILE_SYNC:
			return Drives::IsHandle(r->rsi);
		case SYS_FILE_RENAME:
			return Drives::Has(pPaths->sFirst) || Drives::Has(pPaths->sSecond);
		case SYS_SFS_SYNC:
			if(!r->rsi)
			{
				return false;
			}
			//Falls through.
		case SYS_SFS_GETFREE:
		case SYS_FILE_OPEN:
		case SYS_FILE_GETINFO:
		case SYS_FILE_DELETE:
		case SYS_FILE_SETTIME:
		case SYS_FILE_SETATTRIBUTES:
		case SYS_DIR_CREATE:
		case SYS_DIR_DELETE:
		case SYS_DIR_READ:
		case SYS_FILE_WATCH:
			return Drives::Has(pPaths->sFirst);
	}
	return false;
}

static uintptr_t ServedCall(struct regs *r, const CALLPATHS *pPaths)
{
	const uintptr_t uP1 = r->rsi;
	const uintptr_t uP2 = r->rdx;
	const uintptr_t uP3 = r->r10;
	const char *sPath = pPaths->sFirst;
	switch(r->rax)
	{
		case SYS_FILE_WATCH:
		{
			SYSFILEINFO Info;
			const bool bDirectory = !(uP2 & ~FILEWATCH_SUBTREE) && Drives::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
			return bDirectory ? FileWatch::Create(sPath, uP2) : 0;
		}
		case SYS_FILE_OPEN:
			return (uP2 & ~FILE_OPEN_FLAGS) ? 0 : Drives::OpenFile(sPath, uP2);
		case SYS_FILE_CLOSE:
			return Drives::CloseFile(uP1);
		case SYS_FILE_READ:
			RequireOutput(r, uP2, uP3);
			return Drives::ReadFile(uP1, (void *)uP2, uP3);
		case SYS_FILE_WRITE:
			RequireInput(r, uP2, uP3);
			return Drives::WriteFile(uP1, (const void *)uP2, uP3);
		case SYS_FILE_SEEK:
			return Drives::SeekFile(uP1, uP2);
		case SYS_FILE_SETSIZE:
			return Drives::SetFileSize(uP1, uP2);
		case SYS_FILE_GETSIZE:
			return Drives::GetFileSize(uP1);
		case SYS_FILE_LOCK:
			return (r->r8 > FILE_LOCK_EXCLUSIVE) ? false : Drives::LockFile(uP1, uP2, uP3, r->r8, r->r9);
		case SYS_FILE_SYNC:
			return Drives::SyncFile(uP1);
		case SYS_FILE_GETINFO:
			RequireRecords(r, uP2, sizeof(SYSFILEINFO));
			return Drives::GetFileInfo(sPath, (SYSFILEINFO *)uP2);
		case SYS_FILE_DELETE:
			return Drives::DeleteFile(sPath);
		case SYS_DIR_CREATE:
			return Drives::CreateDirectory(sPath);
		case SYS_DIR_DELETE:
			return Drives::DeleteDirectory(sPath);
		case SYS_FILE_RENAME:
			return Drives::Rename(sPath, pPaths->sSecond);
		case SYS_FILE_SETTIME:
			RequireInput(r, uP2, sizeof(SYSFILETIME));
			return Drives::SetFileTime(sPath, (const SYSFILETIME *)uP2);
		case SYS_FILE_SETATTRIBUTES:
			return (uP2 & ~FILEATTRIB_ALL) ? false : Drives::SetAttributes(sPath, uP2);
		case SYS_DIR_READ:
		{
			const uint uMaxCount = (r->r8 < 1024) ? r->r8 : 1024; //The size of the buffer must not overflow.
			RequireOutput(r, uP2, sizeof(uint));
			RequireRecords(r, uP3, uMaxCount * sizeof(SYSFILEINFO));
			return Drives::ReadDirectory(sPath, (uint *)uP2, (SYSFILEINFO *)uP3, uMaxCount);
		}
		case SYS_SFS_GETFREE:
			RequireOutput(r, uP2, sizeof(ui64));
			return Drives::GetFreeSpace(sPath, (ui64 *)uP2);
	}
	return true; //SYS_SFS_SYNC: the write cache has nothing of it.
}

//The system calls for the network. They have gNetworkLock, except those of TCP: these take the lock of a lane themselves, see Network.h.
static bool IsNetworkCall(uintptr_t uCall)
{
	return (uCall & SYS_GROUP_MASK) == SYS_GROUP_NETWORK;
}

static bool TakesOwnLock(uintptr_t uCall)
{
	return uCall == SYS_NET_CONNECT || uCall == SYS_NET_LISTEN || uCall == SYS_NET_ACCEPT || uCall == SYS_NET_SEND || uCall == SYS_NET_RECEIVE
		|| uCall == SYS_NET_CLOSE || uCall == SYS_NET_GETPEER;
}

//For the log (Scroll Lock): how often each system call ran, and how long it waited for locks. Several CPUs count at once.
#define STAT_GROUPS		0x40	//The numbers of the groups of system calls are below this.
#define STAT_PER_GROUP	0x40	//And each has less calls than this.
#define STAT_CALLS		(STAT_GROUPS * STAT_PER_GROUP)
static volatile uint gCalls[STAT_CALLS];
static ui64 gWaited[STAT_CALLS];	//Microseconds.

static void CountCall(uint uCall, ui64 uWaited)
{
	if((uCall >> 8) >= STAT_GROUPS || (uCall & 0xFF) >= STAT_PER_GROUP)
	{
		return; //There is no such call.
	}
	const uint uIndex = (uCall >> 8) * STAT_PER_GROUP + (uCall & 0xFF);
	(void)AtomicAdd(&gCalls[uIndex], 1);
	if(uWaited)
	{
		(void)__atomic_fetch_add(&gWaited[uIndex], uWaited, __ATOMIC_RELAXED);
	}
}

void SysCall_DumpStats(void)
{
	const struct {
		const char *sName;
		const MUTEX *pLock;
	} Locks[] = {
		{ "storage", &gStorageLock }, { "drives", &gDrivesLock }, { "network", &gNetworkLock }, { "network question", &gNetQuestionLock }, { "display", &gDisplayLock },
		{ "pipes", &gPipesLock }, { "sound", &gSoundLock }
	};
	for(uint uLock = 0; uLock < sizeof(Locks) / sizeof(Locks[0]); uLock++)
	{
		Serial->Log("Lock \"%s\": threads waited %u times for it, %llu us together.", Locks[uLock].sName, Locks[uLock].pLock->uWaits,
			Locks[uLock].pLock->uWaited);
	}
	Network::DumpStats();
	Serial->Log("System calls that waited for locks:");
	static bool bShown[STAT_CALLS]; //Too large for the stack.
	memset(bShown, 0, sizeof(bShown));
	for(uint uRank = 0; uRank < 12; uRank++)
	{
		int iBest = -1;
		for(uint uCall = 0; uCall < STAT_CALLS; uCall++)
		{
			if(!bShown[uCall] && gCalls[uCall] && (iBest < 0 || gWaited[uCall] > gWaited[iBest]))
			{
				iBest = (int)uCall;
			}
		}
		if(iBest < 0 || !gWaited[iBest])
		{
			break;
		}
		bShown[iBest] = true;
		const uint uNumber = ((uint)iBest / STAT_PER_GROUP << 8) | ((uint)iBest % STAT_PER_GROUP);
		Serial->Log("  call 0x%04x (%s): %u times, waited %llu us, %llu us each.", uNumber,
			IsStorageCall(uNumber) ? "storage" : IsNetworkCall(uNumber) ? "network" : "other", gCalls[iBest],
			gWaited[iBest], gWaited[iBest] / gCalls[iBest]);
	}
}

//Memory for a list that is made with locks: those must not be held while the memory of a process is used. The number of items, and what fits, are the
//	results of the functions that fill it.
template <class TItem> class ListCopy {
public:
	ListCopy(struct regs *r, uintptr_t uOut, uint uMaxCount, uint uLimit)
	{
		this->uCount = (uMaxCount < uLimit) ? uMaxCount : uLimit;
		if(this->uCount)
		{
			RequireOutput(r, uOut, this->uCount * sizeof(TItem));
		}
		this->pOut = (TItem *)uOut;
		this->pItems = (TItem *)calloc(this->uCount + 1, sizeof(TItem));
		this->uCount = this->pItems ? this->uCount : 0;
		Scheduler::Current()->pCallMemory = this->pItems; //If the process ends in the call.
	}
	~ListCopy()
	{
		Scheduler::Current()->pCallMemory = NULL;
		if(this->pItems)
		{
			free(this->pItems);
		}
	}
	uint Finish(uint uFound)	//Returns uFound.
	{
		memcpy(this->pOut, this->pItems, ((uFound < this->uCount) ? uFound : this->uCount) * sizeof(TItem));
		return uFound;
	}

	TItem *pItems;
	uint uCount;
private:
	TItem *pOut;
};

#define MAX_LISTED_THREADS	4096
#define MAX_LISTED_DEVICES	1024
#define MAX_LISTED_CONNECTIONS	4096
#define MAX_TRACED_CALLS	256
#define MAX_FORM_TEXT		(1024u * 1024)

//SYS_DEBUG_READ and SYS_DEBUG_WRITE. Through a copy, because they have the lock of the other process.
static uint DebugMemory(struct regs *r, uint uId, uintptr_t uAddress, uintptr_t uOwn, uint uBytes, bool bWrite)
{
	if(!uBytes || uBytes > DEBUG_MAX_DATA)
	{
		return 0;
	}
	if(bWrite)
	{
		RequireInput(r, uOwn, uBytes);
	}
	else{
		RequireOutput(r, uOwn, uBytes);
	}
	void *pCopy = malloc(uBytes);
	if(!pCopy)
	{
		return 0;
	}
	uint uResult;
	if(bWrite)
	{
		memcpy(pCopy, (const void *)uOwn, uBytes);
		uResult = Debugging::Write(uId, uAddress, pCopy, uBytes);
	}
	else{
		uResult = Debugging::Read(uId, uAddress, pCopy, uBytes);
		memcpy((void *)uOwn, pCopy, uResult);
	}
	free(pCopy);
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Dispatch() for the calls that can change a file, which the watches of SYS_FILE_WATCH then learn about.
static uintptr_t DispatchWatched(struct regs *r, const CALLPATHS *pPaths)
{
	const uint uCall = (uint)r->rax;
	const char *sFirst = NULL;
	const char *sSecond = NULL;
	switch(uCall)
	{
		case SYS_FILE_RENAME:
			sSecond = pPaths->sSecond;
			//Falls through.
		case SYS_FILE_OPEN:
		case SYS_FILE_DELETE:
		case SYS_DIR_CREATE:
		case SYS_DIR_DELETE:
		case SYS_FILE_SETTIME:
		case SYS_FILE_SETATTRIBUTES:
			sFirst = pPaths->sFirst;
			break;
		case SYS_FILE_CLOSE:
		case SYS_FILE_WRITE:
		case SYS_FILE_SETSIZE:
			break;
		default:
			return Dispatch(r, pPaths);
	}
	FileWatch::CHANGE Change; //A copy: the process can change its own while the call runs.
	FileWatch::Before(&Change, uCall, r->rsi, r->rdx, sFirst, sSecond);
	const uintptr_t uResult = Dispatch(r, pPaths);
	FileWatch::After(&Change, uResult);
	return uResult;
}

extern "C" void SysCall_Handler(struct regs *r)
{
	//No system call has the kernel lock: each takes the locks of what it uses, see Locks.h. The first ones here only read a value.
	Scheduler::Current()->bInterrupted = false; //CTRL+C from here on also ends a wait that starts after it. What came before is in KillCommand().
	switch(r->rax)
	{
		case SYS_KBD_GETBREAK:
			r->rax = KBD->KillCommand();
			break;
		case SYS_TIME_GETTICKS:
			r->rax = GetTickCount64();
			break;
		case SYS_PROCESS_GETID:
			r->rax = CurrentProcessId();
			break;
		case SYS_THREAD_GETID:
			r->rax = Scheduler::Current()->uId;
			break;
		case SYS_THREAD_SETBASE:
			r->rax = Scheduler::SetThreadBase(r->rsi);
			break;
		case SYS_THREAD_CPUCOUNT:
			r->rax = Scheduler::CpuCount();
			break;
		case SYS_THREAD_YIELD:
			Scheduler::Yield(); //ReturnToProcess() below switches.
			r->rax = 0;
			break;
		case SYS_SFS_GETERROR:
			r->rax = Files->LastError(); //Of this thread.
			break;
		default:
		{
			const uint uCall = (uint)r->rax;
			const ui64 uBefore = Scheduler::Current()->uMutexWaited;
			CALLPATHS Paths;
			CompletePaths(r, &Paths);
			r->rax = DispatchWatched(r, &Paths);
			CountCall(uCall, Scheduler::Current()->uMutexWaited - uBefore);
			break;
		}
	}

	//A thread that was woken meanwhile can run now, on the way back to the process.
	Scheduler::ReturnToProcess();
	EndIfKilled();
	Debugging::BeforeReturn();
	Debugging::ParkIfSuspended();
	Bkl::AssertFree("a system call");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Answers the calls that only ask what a path is, from the names that the file system remembers, without gStorageLock. Compilers ask that millions of
//	times, mostly about headers that are not there. False if it takes the lock after all.
//
//	Only for a process with one thread: another one could take the memory of the call away, which waits for gStorageLock otherwise.
static bool NameCall(struct regs *r, const CALLPATHS *pPaths, uintptr_t *uResult)
{
	const bool bInfo = (r->rax == SYS_FILE_GETINFO);
	if((!bInfo && (r->rax != SYS_FILE_OPEN || (r->rdx & ~(uintptr_t)FILE_SHARED) != FILE_READ)) || CurrentProcess()->uLiveThreads > 1)
	{
		return false;
	}

	SYSFILEINFO Info;
	uint uError;
	//A file that is there still has to be opened, with the lock.
	if(!Files->CachedLookup(pPaths->sFirst, &Info, &uError) || (!bInfo && uError == SFSERROR_NONE))
	{
		return false;
	}
	if(bInfo && uError == SFSERROR_NONE)
	{
		RequireRecords(r, r->rdx, sizeof(SYSFILEINFO));
		memcpy((void *)r->rdx, &Info, sizeof(SYSFILEINFO));
	}
	Scheduler::Current()->uFileError = uError;
	*uResult = bInfo && uError == SFSERROR_NONE;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The system calls that can need a lock. This takes the ones of files, disks and the network, for the others the functions that it calls do.
static uintptr_t Dispatch(struct regs *r, const CALLPATHS *pPaths)
{
	const uintptr_t uP1 = r->rsi;
	const uintptr_t uP2 = r->rdx;
	const uintptr_t uP3 = r->r10;
	const uintptr_t uP4 = r->r8;
	const uintptr_t uP5 = r->r9;

	THREAD *pThread = Scheduler::Current();
	pThread->uSysCall = r->rax;
	uintptr_t uResult = 0;

	//The disk drivers wait in the middle of their work. A process that crashes in the call gives the lock back.
	//A call for a file or the network can use the pixels of a form of its process, to read a picture to it, or memory that it has committed. While one
	//	runs in another thread, these must not go away, so the calls that free pixels or take memory away wait for it.
	bool bStorage = IsStorageCall(r->rax);
	if(bStorage && IsServedCall(r, pPaths))
	{
		uResult = ServedCall(r, pPaths);
		pThread->uSysCall = NO_SYSCALL;
		return uResult;
	}
	if(bStorage && NameCall(r, pPaths, &uResult))
	{
		pThread->uSysCall = NO_SYSCALL;
		return uResult;
	}
	const bool bNetwork = IsNetworkCall(r->rax) && !TakesOwnLock(r->rax);
	bool bAllNetwork = false;
	const bool bQuestion = (r->rax == SYS_NET_CONFIGURE || r->rax == SYS_NET_PING || r->rax == SYS_NET_RESOLVE);
	if(bStorage)
	{
		Scheduler::Lock(&gStorageLock);
	}
	else if(bNetwork)
	{
		if(bQuestion)
		{
			Scheduler::Lock(&gNetQuestionLock); //First: a call that waits for its answer has this one, and not the other.
		}
		Scheduler::Lock(&gNetworkLock);
	}
	else if((r->rax == SYS_FORM_DESTROY || r->rax == SYS_FORM_SETBOUNDS || r->rax == SYS_MEM_DECOMMIT || r->rax == SYS_MEM_PROTECT
		|| r->rax == SYS_MEM_RELEASE) && CurrentProcess()->uLiveThreads > 1)
	{
		Scheduler::Lock(&gStorageLock);
		Network::LockAll();
		bStorage = true;
		bAllNetwork = true;
	}

	switch(r->rax)
	{
		//Memory:
		case SYS_MEM_GROWHEAP:
			uResult = GrowProcessHeap(uP1);
			break;
		case SYS_MEM_RESERVE:
			uResult = VirtualMemory::Reserve(uP1, uP2, uP3);
			break;
		case SYS_MEM_COMMIT:
			uResult = VirtualMemory::Commit(uP1, uP2, uP3);
			break;
		case SYS_MEM_DECOMMIT:
			uResult = VirtualMemory::Decommit(uP1, uP2);
			break;
		case SYS_MEM_PROTECT:
			uResult = VirtualMemory::Protect(uP1, uP2, uP3);
			break;
		case SYS_MEM_RELEASE:
			uResult = VirtualMemory::Release(uP1, uP2);
			break;
		case SYS_CHANNEL_CREATE:
			RequireOutput(r, uP1, 2 * sizeof(uint));
			uResult = Ipc::CreateChannel((uint *)uP1);
			break;
		case SYS_CHANNEL_START:
			uResult = StartChannelProcess(r, pPaths->sFirst);
			break;
		case SYS_CHANNEL_GETPARENT:
			uResult = CurrentProcess()->uParentChannel;
			break;
		case SYS_CHANNEL_SEND:
			uResult = SendMessageCall(r, uP1, uP2, uP3);
			break;
		case SYS_CHANNEL_RECEIVE:
			uResult = ReceiveMessageCall(r, uP1, uP2, uP3);
			break;
		case SYS_CHANNEL_WAIT:
		{
			uint uChannels[CHANNEL_MAX_WAIT];
			uResult = CHANNEL_WAIT_NONE;
			if(uP2 >= 1 && uP2 <= CHANNEL_MAX_WAIT)
			{
				RequireInput(r, uP1, uP2 * sizeof(uint));
				memcpy(uChannels, (const void *)uP1, uP2 * sizeof(uint));
				uResult = Ipc::Wait(uChannels, uP2, uP3);
			}
			break;
		}
		case SYS_SHARED_CREATE:
			uResult = Ipc::CreateShared(uP1);
			break;
		case SYS_SHARED_MAP:
			uResult = Ipc::Map(uP1, uP2);
			break;
		case SYS_SHARED_DUPLICATE:
			uResult = Ipc::DuplicateShared(uP1);
			break;
		case SYS_SHARED_GETSIZE:
			uResult = Ipc::SharedSize(uP1);
			break;
		case SYS_NET_SHUTDOWN:
			uResult = Network::Shutdown(uP1, CurrentProcessId());
			break;
		case SYS_NET_POLL:
			uResult = PollCall(r, uP1, uP2, uP3);
			break;
		case SYS_HANDLE_CLOSE:
			uResult = Ipc::Close(uP1);
			break;
		case SYS_THREAD_GETCPUTIME:
			RequireOutput(r, uP1, sizeof(ui64));
			*(ui64 *)uP1 = Scheduler::CpuMicroseconds();
			uResult = true;
			break;
		case SYS_THREAD_SUSPEND:
			uResult = Debugging::SuspendThread(uP1);
			break;
		case SYS_THREAD_RESUME:
			uResult = Debugging::ResumeThread(uP1);
			break;
		case SYS_THREAD_GETREGISTERS:
		{
			RequireOutput(r, uP2, sizeof(DEBUGREGISTERS));
			DEBUGREGISTERS Registers;
			uResult = Debugging::GetThreadRegisters(uP1, &Registers);
			if(uResult)
			{
				memcpy((void *)uP2, &Registers, sizeof(Registers));
			}
			break;
		}
		case SYS_MEM_GETINFO:
			RequireRecords(r, uP1, sizeof(SYSMEMORYINFO));
			GetMemoryInfo((SYSMEMORYINFO *)uP1);
			break;

		//Screen:
		case SYS_SCREEN_PUTCH:
			if(Pipes::Current())
			{
				char sCharacter[UTF8_MAX_BYTES];
				Pipes::Write(Pipes::Current(), sCharacter, Utf8Encode(uP1, sCharacter));
				break;
			}
			Console->PutCh((uint)uP1, uP2 != 0);
			break;
		case SYS_SCREEN_PUTS:
			RequireText(r, uP1);
			if(Pipes::Current())
			{
				Pipes::Write(Pipes::Current(), (const char *)uP1, strlen((const char *)uP1));
				break;
			}
			Console->PutS((const char *)uP1);
			break;
		case SYS_SCREEN_GOTOXY:
			Console->GotoXY(uP1, uP2);
			break;
		case SYS_SCREEN_SETATTRIB:
			Console->SetAttributes(uP1);
			break;
		case SYS_SCREEN_CLS:
			Console->Clear();
			break;
		case SYS_SCREEN_SHOWCURSOR:
			if(uP1)
			{
				Console->ShowCursor();
			}
			else{
				Console->HideCursor();
			}
			break;
		case SYS_SCREEN_GETINFO:
			RequireRecords(r, uP1, sizeof(SYSSCREENINFO));
			Console->GetInfo((SYSSCREENINFO *)uP1);
			if(Pipes::Current())
			{
				((SYSSCREENINFO *)uP1)->uX = Pipes::IsLineStart(Pipes::Current()) ? 0 : 1; //It has no screen, but there are lines.
			}
			break;
		case SYS_SCREEN_READ:
			RequireOutput(r, uP1, uP2);
			uResult = Console->ReadPage((void *)uP1, uP2);
			break;
		case SYS_SCREEN_WRITE:
			RequireInput(r, uP1, uP2);
			uResult = Console->WritePage((const void *)uP1, uP2);
			break;

		//Graphics:
		case SYS_GRAPHICS_GETMODE:
			RequireRecords(r, uP2, sizeof(GRAPHICSMODE));
			Display::WaitUntilReady();
		{
			MutexGuard Guard(&gDisplayLock);
			uResult = Graphics->GetMode(uP1, (GRAPHICSMODE *)uP2);
			break;
		}
		case SYS_GRAPHICS_START:
			Display::WaitUntilReady();
			uResult = Consoles::StartGraphics(uP1, uP2);
			break;
		case SYS_GRAPHICS_STOP:
		{
			MutexGuard Guard(&gDisplayLock);
			Graphics->Stop();
			break;
		}
		case SYS_GRAPHICS_DRAW:
			if(Consoles::LockFront())
			{
				uResult = DrawGraphics(r, uP1);
				Scheduler::Unlock(&gDisplayLock);
			}
			break;
		case SYS_GRAPHICS_GETFONT:
		{
			RequireOutput(r, uP1, GRAPHICS_FONT_BYTES);
			MutexGuard Guard(&gDisplayLock);
			uResult = Graphics->GetFont((void *)uP1);
			break;
		}

		//Desktops and forms:
		case SYS_DESKTOP_CREATE:
			Display::WaitUntilReady();
			uResult = Desktops::Create(uP1, uP2, uP3);
			break;
		case SYS_DESKTOP_SETSIZE:
			Display::WaitUntilReady();
			uResult = Desktops::SetSize(uP1, uP2);
			break;
		case SYS_DESKTOP_PREFERENCES:
			LoadTimeZone();	//It may have changed.
			PointerShapes::Load();
			uResult = Desktops::PreferencesChanged();
			break;
		case SYS_REMOTE_START:
			Display::WaitUntilReady();
			uResult = RemoteScreen::Start();
			break;
		case SYS_REMOTE_STOP:
			RemoteScreen::Stop();
			break;
		case SYS_REMOTE_READ:
			RequireOutput(r, uP1, sizeof(SYSSCREENSTATE));
			RequireOutput(r, uP5, SCREEN_TEXT_BYTES);
			if(uP3 > SCREEN_MAX_SIZE || uP4 > SCREEN_MAX_SIZE)
			{
				break;
			}
			if(uP3 && uP4)
			{
				RequireOutput(r, uP2, uP3 * uP4 * sizeof(uint));
			}
			uResult = RemoteScreen::Read((SYSSCREENSTATE *)uP1, (uint *)uP2, uP3, uP4, (SCREENCELL *)uP5);
			break;
		case SYS_REMOTE_POINTER:
			RequireOutput(r, uP2, sizeof(SYSPOINTERIMAGE));
			uResult = RemoteScreen::Pointer(uP1, (SYSPOINTERIMAGE *)uP2);
			break;
		case SYS_REMOTE_SETSIZE:
			uResult = RemoteScreen::SetSize(uP1, uP2);
			break;
		case SYS_REMOTE_INPUT:
		{
			RequireInput(r, uP1, sizeof(SCREENINPUT));
			const SCREENINPUT Input = *(const SCREENINPUT *)uP1; //Another thread can change it meanwhile.
			uResult = IsReservedClear(Input) && RemoteScreen::Input(&Input, uP2 != 0);
			break;
		}
		case SYS_DESKTOP_GETINFO:
			RequireRecords(r, uP1, sizeof(SYSDESKTOPINFO));
			uResult = Desktops::GetInfo((SYSDESKTOPINFO *)uP1);
			break;
		case SYS_DESKTOP_JOIN:
			uResult = Desktops::Join(uP1 != 0);
			break;
		case SYS_DESKTOP_SETWORKAREA:
			uResult = Desktops::SetWorkArea((int)uP1, (int)uP2, uP3, uP4);
			break;
		case SYS_DESKTOP_LIST:
			if(uP2 > 0xFFFFFFFFu / sizeof(SYSFORMINFO))
			{
				CrashProcess("Invalid pointer passed to the kernel", r, 0);
			}
			RequireRecords(r, uP1, uP2 * sizeof(SYSFORMINFO));
			uResult = Desktops::List((SYSFORMINFO *)uP1, uP2);
			break;
		case SYS_FORM_CREATE:
			uResult = CreateForm(r, uP1);
			break;
		case SYS_FORM_DESTROY:
			uResult = Desktops::DestroyForm(uP1);
			break;
		case SYS_FORM_SETBOUNDS:
			uResult = Desktops::SetBounds(uP1, (int)uP2, (int)uP3, uP4, uP5);
			break;
		case SYS_FORM_SETSTATE:
			uResult = Desktops::SetState(uP1, uP2);
			break;
		case SYS_FORM_SETTITLE:
			RequireText(r, uP2);
			uResult = Desktops::SetTitle(uP1, (const char *)uP2);
			break;
		case SYS_FORM_SETICON:
			if(uP2)
			{
				RequireInput(r, uP2, FORM_ICON_SIZE * FORM_ICON_SIZE * sizeof(uint));
			}
			uResult = Desktops::SetIcon(uP1, (const uint *)uP2);
			break;
		case SYS_FORM_SETLAYER:
			uResult = Desktops::SetLayer(uP1, uP2);
			break;
		case SYS_FORM_SETPOINTER:
			uResult = Desktops::SetPointer(uP1, uP2);
			break;
		case SYS_FORM_GETICON:
			RequireOutput(r, uP2, FORM_ICON_SIZE * FORM_ICON_SIZE * sizeof(uint));
			uResult = Desktops::GetIcon(uP1, (uint *)uP2);
			break;
		case SYS_FORM_SETTRAY:
			if(uP2)
			{
				RequireInput(r, uP2, sizeof(SYSTRAYICON));
			}
			uResult = Desktops::SetTray(uP1, (const SYSTRAYICON *)uP2);
			break;
		case SYS_FORM_GETTRAY:
			RequireOutput(r, uP2, sizeof(SYSTRAYICON));
			uResult = Desktops::GetTray(uP1, (SYSTRAYICON *)uP2);
			break;
		case SYS_FORM_CLICKTRAY:
			uResult = Desktops::ClickTray(uP1, uP2, (int)uP3, (int)uP4);
			break;
		case SYS_FORM_ACTIVATE:
			uResult = Desktops::Activate(uP1);
			break;
		case SYS_FORM_GETPIXELS:
			uResult = Desktops::GetPixels(uP1);
			break;
		case SYS_FORM_DRAW:
			uResult = Desktops::Draw(uP1, uP2, uP3, uP4, uP5);
			break;
		case SYS_FORM_WAITEVENT:
			RequireRecords(r, uP1, sizeof(FORMEVENT));
			uResult = Desktops::WaitEvent((FORMEVENT *)uP1, uP2);
			break;

		case SYS_DRAG_START:
			RequireInput(r, uP2, uP3);
			uResult = Desktops::StartDrag(uP1, (const void *)uP2, uP3, uP4);
			break;
		case SYS_DRAG_GET:
			if(uP3)
			{
				RequireOutput(r, uP2, uP3);
			}
			uResult = Desktops::GetDrag(uP1, (void *)uP2, uP3);
			break;
		case SYS_FORM_SETPREVIEW:
			if(!uP2)
			{
				uResult = Desktops::SetPreview(uP1, NULL);
				break;
			}
			RequireInput(r, uP2, sizeof(FORMPREVIEW));
			{
				const FORMPREVIEW Preview = *(const FORMPREVIEW *)uP2; //Another thread can change it meanwhile.
				uResult = IsReservedClear(Preview) && Desktops::SetPreview(uP1, &Preview);
			}
			break;
		case SYS_DESKTOP_CAPTURE:
			if(!uP3 || !uP4 || uP3 > SCREEN_MAX_SIZE || uP4 > SCREEN_MAX_SIZE)
			{
				break;
			}
			RequireOutput(r, uP2, uP3 * uP4 * sizeof(uint));
			uResult = Desktops::Capture(uP1, (uint *)uP2, uP3, uP4);
			break;

		//Keyboard:
		case SYS_KBD_GETTEXT:
			RequireOutput(r, uP1, uP2);
			RequireOutput(r, uP3, sizeof(LINEINPUT));
			uResult = IsReservedClear(*(const LINEINPUT *)uP3) && !(((const LINEINPUT *)uP3)->uFlags & ~(LINEINPUT_TAB | LINEINPUT_TABBED | LINEINPUT_BACK | LINEINPUT_INSERT))
				&& Editor->GetText((char *)uP1, uP2, (LINEINPUT *)uP3);
			break;
		case SYS_KBD_HASKEY:
			uResult = KBD->CanGetKey();
			break;
		case SYS_KBD_GETKEY:
			RequireOutput(r, uP1, sizeof(KEYPRESS));
			uResult = KBD->GetLastKey((KEYPRESS *)uP1);
			if(!uResult && uP2)
			{
				uResult = KBD->GetNextKey((KEYPRESS *)uP1);
			}
			break;
		case SYS_KBD_GETBREAK:
			uResult = KBD->KillCommand();
			break;
		case SYS_KBD_SETBREAK:
			uResult = KBD->KillCommand(uP1 != 0);
			break;
		case SYS_KBD_BREAKASKEY:
			uResult = CurrentProcess()->bBreakAsKey;
			CurrentProcess()->bBreakAsKey = uP1 != 0;
			break;
		case SYS_KBD_GETSTATE:
			RequireOutput(r, uP1, sizeof(KEYSTATE));
			uResult = KBD->GetState((KEYSTATE *)uP1);
			break;

		//Mouse:
		case SYS_MOUSE_SHOWPOINTER:
			uResult = Mouse->IsPresent() && Consoles::LockFront();
			if(uResult)
			{
				Graphics->ShowPointer(uP1 != 0);
				Scheduler::Unlock(&gDisplayLock);
			}
			break;
		case SYS_MOUSE_GETEVENT:
			RequireOutput(r, uP1, sizeof(MOUSEEVENT));
			uResult = Mouse->GetEvent((MOUSEEVENT *)uP1);
			break;
		case SYS_MOUSE_CAPTURE:
		{
			MutexGuard Guard(&gDisplayLock);
			uResult = Mouse->Capture(uP1 != 0);
			break;
		}
		case SYS_MOUSE_GETMOTION:
			RequireRecords(r, uP1, sizeof(MOUSEMOTION));
			uResult = Mouse->GetMotion((MOUSEMOTION *)uP1);
			break;

		case SYS_INPUT_WAIT:
			WaitForInput();
			break;

		//Serial ports:
		case SYS_SERIAL_OPEN:
			uResult = uP1 < SERIAL_PORTS && SerialPorts[uP1].Open();
			break;
		case SYS_SERIAL_CLOSE:
			if(uP1 < SERIAL_PORTS && SerialPorts[uP1].IsOpenBy(CurrentProcessId()))
			{
				SerialPorts[uP1].Close();
			}
			break;
		case SYS_SERIAL_READ:
			RequireOutput(r, uP2, uP3);
			uResult = (uP1 < SERIAL_PORTS && SerialPorts[uP1].IsOpenBy(CurrentProcessId()))
				? SerialPorts[uP1].Read((void *)uP2, uP3) : 0;
			break;
		case SYS_SERIAL_WRITE:
			RequireInput(r, uP2, uP3);
			uResult = uP1 < SERIAL_PORTS && SerialPorts[uP1].IsOpenBy(CurrentProcessId())
				&& SerialPorts[uP1].Write((const void *)uP2, uP3);
			break;
		case SYS_SERIAL_WAIT:
			SerialPort::WaitForData(uP1);
			break;

		//Time:
		case SYS_TIME_GETTIME:
			RequireOutput(r, uP1, sizeof(SystemTime));
			GetTime((SystemTime *)uP1);
			break;
		case SYS_TIME_GETDATE:
			RequireOutput(r, uP1, sizeof(SystemDate));
			GetDate((SystemDate *)uP1);
			break;
		case SYS_TIME_GETTICKS:
			uResult = GetTickCount64();
			break;
		case SYS_TIME_GETUTC:
			RequireOutput(r, uP1, sizeof(SYSFILETIME));
			GetUtcFileTime((SYSFILETIME *)uP1);
			break;

		case SYS_TIME_SLEEP:
			uResult = (!KBD->KillCommand() && Scheduler::Sleep(uP1, true)) ? 1 : 0;
			break;

		//Physical disks:
		case SYS_ATA_GETCHANNELCOUNT:
			uResult = ATA->ChannelCount();
			break;
		case SYS_ATA_GETCHANNEL:
			RequireRecords(r, uP2, sizeof(SYSCHANNELINFO));
			uResult = ATA->GetChannelInfo(uP1, (SYSCHANNELINFO *)uP2);
			break;
		case SYS_ATA_GETDISK:
			RequireRecords(r, uP3, sizeof(ATADISKINFO));
			uResult = GetATADisk(uP1, uP2, (ATADISKINFO *)uP3);
			break;
		case SYS_ATA_ZEROSECTORS:
			uResult = ZeroATASectors(uP1, uP2, uP3, uP4);
			break;
		case SYS_ATA_READSECTORS:
		case SYS_ATA_WRITESECTORS:
		{
			const bool bWrite = r->rax == SYS_ATA_WRITESECTORS;
			if(uP4 >= 1 && uP4 <= ATA_RAW_SECTORS)
			{
				if(bWrite)
				{
					RequireInput(r, uP5, uP4 * SECTOR_SIZE);
				}
				else{
					RequireOutput(r, uP5, uP4 * SECTOR_SIZE);
				}
			}
			uResult = RawATASectors(uP1, uP2, uP3, uP4, (byte *)uP5, bWrite);
			break;
		}
		case SYS_ATA_RESCAN:
			uResult = RescanATADisk(uP1, uP2);
			break;
		case SYS_ATA_DEBUG:
			ATA->Debug();
			break;

		//File system:
		case SYS_SFS_GETDISK:
			RequireRecords(r, uP2, sizeof(SYSSFSDISKINFO));
			uResult = GetSFSDisk(pPaths->sFirst, (SYSSFSDISKINFO *)uP2);
			break;
		case SYS_SFS_FORMATSTEP:
			RequireOutput(r, uP4, sizeof(uint));
			uResult = SFS->FormatStep(uP1, uP2, uP3, (uint *)uP4);
			break;
		case SYS_SFS_LISTDISKS:
			RequireRecords(r, uP1, ((uP2 > 32) ? 32 : uP2) * sizeof(SYSDISKINFO));
			uResult = Files->ListDisks((SYSDISKINFO *)uP1, (uP2 > 32) ? 32 : uP2);
			break;
		case SYS_SFS_GETFREE:
			RequireOutput(r, uP2, sizeof(ui64));
			uResult = Files->GetFreeSpace(pPaths->sFirst, (ui64 *)uP2);
			break;
		case SYS_SFS_WRITEBOOT:
			if(uP3)
			{
				RequireInput(r, uP2, uP3);
			}
			uResult = Files->WriteBootCode(pPaths->sFirst, (const byte *)uP2, uP3, uP4 != 0);
			break;

		case SYS_SFS_READBLOCKS:
			uResult = ReadDiskBlocks(r, pPaths->sFirst, uP2, uP3, uP4);
			break;
		case SYS_SFS_GETCHANGES:
		{
			const SFSENUMDISK *pDisk = SFS->GetDisk(pPaths->sFirst);
			uResult = pDisk ? pDisk->uChanges : 0;
			break;
		}
		case SYS_SFS_REPAIR:
			uResult = RepairDisk(r, pPaths->sFirst, uP2);
			break;
		case SYS_SFS_MOVE:
			uResult = MoveDiskBlocks(r, pPaths->sFirst, uP2);
			break;
		case SYS_SFS_SYNC:
			uResult = Files->Sync(pPaths->sFirst);
			break;
		case SYS_SFS_GETCACHE:
			RequireRecords(r, uP1, sizeof(SYSIOCACHEINFO));
			IOCache->GetInfo((SYSIOCACHEINFO *)uP1);
			break;
		case SYS_SFS_SETCACHE:
		{
			RequireInput(r, uP1, sizeof(SYSIOCACHESETTINGS));
			const SYSIOCACHESETTINGS Settings = *(const SYSIOCACHESETTINGS *)uP1; //The process can change it meanwhile.
			uResult = IsReservedClear(Settings) && Files->SetCache(&Settings);
			break;
		}
		case SYS_SFS_RECOVER:
			uResult = Files->Recover(uP1, uP2, uP3 != 0);
			break;

		//Files and directories:
		case SYS_FILE_OPEN:
			uResult = (uP2 & ~FILE_OPEN_FLAGS) ? 0 : Files->OpenFile(pPaths->sFirst, uP2);
			break;
		case SYS_FILE_CLOSE:
			uResult = Files->CloseFile(uP1);
			break;
		case SYS_FILE_READ:
			RequireOutput(r, uP2, uP3);
			uResult = Files->ReadFile(uP1, (void *)uP2, uP3);
			break;
		case SYS_FILE_WRITE:
			RequireInput(r, uP2, uP3);
			uResult = Files->WriteFile(uP1, (const void *)uP2, uP3);
			break;
		case SYS_FILE_SEEK:
			uResult = Files->SeekFile(uP1, uP2);
			break;
		case SYS_FILE_SETSIZE:
			uResult = Files->SetFileSize(uP1, uP2);
			break;
		case SYS_FILE_GETSIZE:
			uResult = Files->GetFileSize(uP1);
			break;
		case SYS_FILE_LOCK:
			uResult = (uP4 <= FILE_LOCK_EXCLUSIVE) && Files->LockFile(uP1, uP2, uP3, uP4, uP5);
			break;
		case SYS_FILE_SYNC:
			uResult = Files->SyncFile(uP1);
			break;
		case SYS_FILE_WAITUNLOCK:
			uResult = Files->WaitUnlock(uP1);
			break;
		case SYS_FILE_GETINFO:
			RequireRecords(r, uP2, sizeof(SYSFILEINFO));
			uResult = Files->GetFileInfo(pPaths->sFirst, (SYSFILEINFO *)uP2);
			break;
		case SYS_FILE_DELETE:
			uResult = Files->DeleteFile(pPaths->sFirst);
			break;
		case SYS_DIR_CREATE:
			uResult = Files->CreateDirectory(pPaths->sFirst);
			break;
		case SYS_DIR_DELETE:
			uResult = Files->DeleteDirectory(pPaths->sFirst);
			break;
		case SYS_FILE_RENAME:
			uResult = Files->Rename(pPaths->sFirst, pPaths->sSecond);
			break;
		case SYS_FILE_SETTIME:
			RequireInput(r, uP2, sizeof(SYSFILETIME));
			uResult = Files->SetFileTime(pPaths->sFirst, (const SYSFILETIME *)uP2);
			break;
		case SYS_FILE_SETATTRIBUTES:
			uResult = !(uP2 & ~FILEATTRIB_ALL) && Files->SetAttributes(pPaths->sFirst, uP2);
			break;
		case SYS_DIR_READ:
		{
			const uint uMaxCount = (uP4 < 1024) ? uP4 : 1024; //The size of the buffer must not overflow.
			RequireOutput(r, uP2, sizeof(uint));
			RequireRecords(r, uP3, uMaxCount * sizeof(SYSFILEINFO));
			uResult = Files->ReadDirectory(pPaths->sFirst, (uint *)uP2, (SYSFILEINFO *)uP3, uMaxCount);
			break;
		}
		case SYS_FILE_WATCH:
		{
			SYSFILEINFO Info;
			const bool bDirectory = !(uP2 & ~FILEWATCH_SUBTREE) && Files->GetFileInfo(pPaths->sFirst, &Info)
				&& (Info.uAttributes & FILEATTRIB_DIRECTORY);
			uResult = bDirectory ? FileWatch::Create(pPaths->sFirst, uP2) : 0;
			break;
		}

		//Processes:
		case SYS_PROCESS_RUN:
		case SYS_PROCESS_START:
		case SYS_CONSOLE_START:
		case SYS_PIPE_START:
			uResult = StartProcess(r, pPaths->sFirst);
			break;
		case SYS_PROCESS_GETARGUMENTS:
			RequireOutput(r, uP1, uP2);
			uResult = GetProcessArguments((char *)uP1, uP2);
			break;
		case SYS_ENV_GET:
			RequireText(r, uP1);
			if(uP3) //Otherwise only the length is asked for.
			{
				RequireOutput(r, uP2, uP3);
			}
			uResult = GetProcessEnv((const char *)uP1, (char *)uP2, uP3);
			break;
		case SYS_ENV_SET:
			RequireText(r, uP1);
			RequireText(r, uP2);
			uResult = SetProcessEnv((const char *)uP1, (const char *)uP2);
			break;
		case SYS_ENV_ENUM:
			if(uP3)
			{
				RequireOutput(r, uP2, uP3);
			}
			uResult = EnumProcessEnv(uP1, (char *)uP2, uP3);
			break;
		//Network:
		case SYS_NET_GETINFO:
			RequireRecords(r, uP1, sizeof(SYSNETINFO));
			uResult = Network::GetInfo((SYSNETINFO *)uP1);
			break;
		case SYS_NET_CONFIGURE:
		{
			RequireInput(r, uP1, sizeof(SYSNETINFO));
			const SYSNETINFO Info = *(const SYSNETINFO *)uP1; //The process can change it meanwhile.
			uResult = IsReservedClear(Info) && Network::Configure(&Info);
			break;
		}
		case SYS_NET_PING:
			uResult = Network::Ping(uP1, uP2, uP3);
			break;
		case SYS_NET_RESOLVE:
		{
			RequireText(r, uP1);
			RequireOutput(r, uP2, sizeof(uint));
			//Copies, because the memory of the process can be gone after the wait: the pixels of a form.
			char sName[256];
			uint uAddress = 0;
			strncpy(sName, (const char *)uP1, sizeof(sName) - 1);
			sName[sizeof(sName) - 1] = '\0'; //Too long for a name then, and refused.
			uResult = Network::Resolve(sName, &uAddress);
			if(uResult)
			{
				RequireOutput(r, uP2, sizeof(uint));
				*(uint *)uP2 = uAddress;
			}
			break;
		}
		case SYS_NET_CONNECT:
			uResult = (uP4 & ~NET_NOWAIT) ? 0 : Network::Connect(uP1, uP2, uP3, uP4, CurrentProcessId());
			break;
		case SYS_NET_LISTEN:
			uResult = Network::Listen(uP1, CurrentProcessId());
			break;
		case SYS_NET_ACCEPT:
			uResult = Network::Accept(uP1, uP2, CurrentProcessId());
			break;
		case SYS_NET_SEND:
			RequireInput(r, uP2, uP3);
			uResult = (uP4 & ~NET_NOWAIT) ? NET_ERROR : Network::Send(uP1, (const void *)uP2, uP3, uP4, CurrentProcessId());
			break;
		case SYS_NET_RECEIVE:
			RequireOutput(r, uP2, uP3);
			uResult = Network::Receive(uP1, (void *)uP2, uP3, uP4, CurrentProcessId());
			break;
		case SYS_NET_CLOSE:
			uResult = Network::Close(uP1, CurrentProcessId());
			break;
		case SYS_POWER_GETINFO:
			RequireRecords(r, uP1, sizeof(SYSPOWERINFO));
			uResult = Acpi::GetPowerInfo((SYSPOWERINFO *)uP1);
			break;
		case SYS_POWER_SETBRIGHTNESS:
			uResult = Backlight::Set((uint)uP1);
			Acpi::WakeThread(); //It tells the other applications.
			break;
		case SYS_NET_GETPEER:
			RequireRecords(r, uP2, sizeof(SYSNETPEER));
			uResult = Network::GetPeer(uP1, (SYSNETPEER *)uP2, CurrentProcessId());
			break;
		case SYS_NET_UDP_OPEN:
			uResult = Network::UdpOpen(uP1, CurrentProcessId());
			break;
		case SYS_NET_UDP_SEND:
			RequireInput(r, uP4, uP5);
			uResult = Network::UdpSend(uP1, uP2, uP3, (const void *)uP4, uP5, CurrentProcessId());
			break;
		case SYS_NET_UDP_RECEIVE:
			RequireOutput(r, uP2, uP3);
			if(uP5)
			{
				RequireRecords(r, uP5, sizeof(SYSNETPEER));
			}
			uResult = Network::UdpReceive(uP1, (void *)uP2, uP3, uP4, (SYSNETPEER *)uP5, CurrentProcessId());
			break;

		case SYS_PROCESS_GETPATH:
			RequireOutput(r, uP1, uP2);
			GetProcessPath((char *)uP1, uP2);
			break;
		case SYS_PROCESS_GETDIRECTORY:
			RequireOutput(r, uP1, uP2);
			GetProcessDirectory((char *)uP1, uP2);
			break;
		case SYS_INSTANCE_CLAIM:
			RequireText(r, uP1);
			uResult = ClaimInstance((const char *)uP1);
			break;
		case SYS_INSTANCE_SETKEY:
			RequireText(r, uP1);
			uResult = SetInstanceKey((const char *)uP1);
			break;
		case SYS_PROCESS_SETDIRECTORY:
			uResult = SetProcessDirectory(pPaths->sFirst);
			break;
		case SYS_PIPE_READ:
			RequireOutput(r, uP2, uP3);
			uResult = Pipes::Read(uP1, (void *)uP2, uP3, uP4);
			break;
		case SYS_PIPE_CLOSE:
			RequireOutput(r, uP2, sizeof(int));
			uResult = Pipes::Close(uP1, (int *)uP2);
			break;
		case SYS_PIPE_GETINPUT:
			RequireOutput(r, uP1, uP2);
			uResult = Pipes::GetInput((void *)uP1, uP2);
			break;
		case SYS_CLIPBOARD_SET:
			if(uP2)
			{
				RequireInput(r, uP1, uP2);
			}
			uResult = Clipboard::Set((const void *)uP1, uP2, uP3);
			break;
		case SYS_CLIPBOARD_GET:
			if(uP2)
			{
				RequireOutput(r, uP1, uP2);
			}
			uResult = Clipboard::Get((void *)uP1, uP2, uP3);
			break;
		case SYS_SOUND_OPEN:
			uResult = Mixer::Open(uP1);
			break;
		case SYS_SOUND_WRITE:
		{
			const uint uFrames = (uP3 > SOUND_MAX_BUFFER) ? SOUND_MAX_BUFFER : uP3;
			RequireInput(r, uP2, uFrames * SOUND_FRAME_BYTES);
			uResult = Mixer::Write(uP1, (const short *)uP2, uFrames);
			break;
		}
		case SYS_SOUND_PENDING:
			uResult = Mixer::Pending(uP1);
			break;
		case SYS_SOUND_CONTROL:
			uResult = Mixer::Control(uP1, uP2, uP3);
			break;
		case SYS_SOUND_CLOSE:
			uResult = Mixer::Close(uP1, uP2 != 0);
			break;
		case SYS_SOUND_SETVOLUME:
			uResult = Mixer::SetVolume(uP1, uP2 != 0);
			break;
		case SYS_SOUND_GETSTATE:
			RequireRecords(r, uP1, sizeof(SYSSOUNDSTATE));
			Mixer::GetState((SYSSOUNDSTATE *)uP1);
			break;
		case SYS_SOUND_LISTEN:
			uResult = (uP1 <= SOUNDLISTEN_TOO) && Mixer::Listen(uP1);
			break;
		case SYS_SOUND_READ:
		{
			const uint uFrames = (uP2 > SOUND_MAX_BUFFER) ? SOUND_MAX_BUFFER : uP2;
			RequireOutput(r, uP1, uFrames * SOUND_FRAME_BYTES);
			uResult = Mixer::Read((short *)uP1, uFrames);
			break;
		}
		case SYS_DRIVE_CREATE:
		{
			RequireOutput(r, uP1, sizeof(SYSDISKINFO));
			MutexGuard Guard(&gStorageLock); //For the letters of the other disks.
			uResult = IsReservedClear(*(const SYSDISKINFO *)uP1) ? Drives::Create((SYSDISKINFO *)uP1, uP2 != 0) : 0;
			break;
		}
		case SYS_DRIVE_REMOVE:
			uResult = Drives::Remove(uP1);
			break;
		case SYS_DRIVE_SETSPACE:
			uResult = Drives::SetSpace(uP1, uP2, uP3);
			break;
		case SYS_DRIVE_NEXT:
			RequireOutput(r, uP2, sizeof(DRIVEREQUEST));
			RequireOutput(r, uP3, DRIVE_MAX_DATA);
			uResult = Drives::Next(uP1, (DRIVEREQUEST *)uP2, (void *)uP3, uP4);
			break;
		case SYS_DRIVE_ANSWER:
		{
			RequireInput(r, uP2, sizeof(DRIVEANSWER));
			const DRIVEANSWER Answer = *(const DRIVEANSWER *)uP2; //The process can change it meanwhile.
			if(uP3 && Answer.uBytes <= DRIVE_MAX_DATA)
			{
				RequireInput(r, uP3, Answer.uBytes);
			}
			uResult = IsReservedClear(Answer) && Drives::Answer(uP1, &Answer, (Answer.uBytes <= DRIVE_MAX_DATA) ? (const void *)uP3 : NULL);
			break;
		}
		case SYS_CLIPBOARD_GETCHANGES:
			uResult = Clipboard::Changes();
			break;
		case SYS_PIPE_GETSTATE:
			uResult = Pipes::GetState();
			break;
		case SYS_INPUT_CREATE:
			uResult = Pipes::CreateInput(uP1);
			break;
		case SYS_INPUT_WRITE:
			RequireInput(r, uP2, uP3);
			uResult = Pipes::WriteInput(uP1, (const void *)uP2, uP3);
			break;
		case SYS_INPUT_END:
			Pipes::EndInput(uP1);
			break;

		//Libraries:
		case SYS_DRIVER_LIST:
		{
			const uint uMaxCount = (uP2 > 1024) ? 1024 : uP2;
			if(uMaxCount > 0)
			{
				RequireRecords(r, uP1, uMaxCount * sizeof(DRIVERLISTITEM));
			}
			uResult = DriverLoader::List((DRIVERLISTITEM *)uP1, uMaxCount);
			break;
		}
		case SYS_LIBRARY_LIST:
		{
			const uint uMaxCount = (uP2 > 1024) ? 1024 : uP2; //So that the size can not overflow.
			if(uMaxCount > 0)
			{
				RequireRecords(r, uP1, uMaxCount * sizeof(LIBRARYINFO));
			}
			MutexGuard Guard(&gStorageLock);
			uResult = Libraries::List((LIBRARYINFO *)uP1, uMaxCount);
			break;
		}
		case SYS_LIBRARY_GETFAILED:
			RequireOutput(r, uP1, uP2);
			GetFailedLibrary((char *)uP1, uP2);
			break;
		case SYS_SYSTEM_GETVERSION:
			uResult = TIGHTOS_VERSION(TIGHTOS_ABI_MAJOR, TIGHTOS_ABI_MINOR);
			break;
		case SYS_PROCESS_GETFAILEDVERSION:
			uResult = GetFailedVersion();
			break;
		case SYS_SYSTEM_ISUEFI:
			uResult = Efi::Info() != NULL;
			break;

		case SYS_SYSTEM_GETBOOTDISK:
			uResult = (uintptr_t)(byte)SFS->BootDisk();
			break;
		case SYS_CONSOLE_GETINFO:
			RequireRecords(r, uP2, sizeof(SYSCONSOLEINFO));
			uResult = GetConsoleInfo(uP1, (SYSCONSOLEINFO *)uP2);
			break;
		case SYS_CONSOLE_READ:
		{
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = Consoles::FindShown(uP1);
			SYSSCREENINFO Info;
			if(pConsole && uP3 <= CONSOLE_HISTORY_LINES + TEXT_MAX_CELLS) //The size can not overflow.
			{
				pConsole->Text.GetInfo(&Info);
				RequireOutput(r, uP4, uP3 * Info.uWidth * sizeof(SCREENCELL));
				uResult = pConsole->Text.ReadLines(uP2, uP3, (SCREENCELL *)uP4);
			}
			break;
		}
		case SYS_CONSOLE_SENDKEY:
		{
			RequireInput(r, uP2, sizeof(KEYPRESS));
			const KEYPRESS Key = *(const KEYPRESS *)uP2; //SendKey() has a KLOCK.
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = Consoles::FindHosted(uP1);
			uResult = pConsole && Consoles::SendKey(pConsole, &Key);
			break;
		}
		case SYS_CONSOLE_BREAK:
		{
			MutexGuard Guard(&gDisplayLock);
			VCONSOLE *pConsole = Consoles::FindHosted(uP1);
			if(pConsole)
			{
				Consoles::BreakHosted(pConsole);
			}
			uResult = (pConsole != NULL);
			break;
		}
		case SYS_CONSOLE_ATTACH:
		{
			RequireOutput(r, uP2, sizeof(uint));
			uint uId = 0;
			uResult = Consoles::Attach(uP1, &uId);
			*(uint *)uP2 = uId;
			break;
		}
		case SYS_CONSOLE_DETACH:
			uResult = Consoles::Detach(uP1);
			break;
		case SYS_CONSOLE_WAIT:
			uResult = Consoles::WaitForChange(uP1, uP2);
			break;
		case SYS_PROCESS_WAIT:
			RequireOutput(r, uP3, sizeof(int));
			uResult = WaitProcess(uP1, uP2, (int *)uP3);
			break;
		case SYS_PROCESS_KILL:
			uResult = KillProcess(uP1);
			break;
		case SYS_PROCESS_SHOW:
			uResult = ShowProcess(uP1);
			break;
		case SYS_PROCESS_LIST:
		{
			const uint uMaxCount = (uP2 > 1024) ? 1024 : uP2; //So that the size can not overflow.
			if(uMaxCount > 0)
			{
				RequireOutput(r, uP1, uMaxCount * sizeof(PROCESSINFO));
			}
			//Through a copy, because the list has a KLOCK.
			PROCESSINFO *pList = uMaxCount ? (PROCESSINFO *)calloc(uMaxCount, sizeof(PROCESSINFO)) : NULL;
			uResult = ListProcesses(pList, pList ? uMaxCount : 0);
			if(pList)
			{
				memcpy((void *)uP1, pList, ((uResult < uMaxCount) ? uResult : uMaxCount) * sizeof(PROCESSINFO));
				free(pList);
			}
			break;
		}
		case SYS_RANDOM_GET:
			RequireOutput(r, uP1, uP2);
			Random::Get((void *)uP1, uP2);
			break;
		case SYS_CPU_GETFEATURES:
			uResult = CPUFEATURE_SSE2; //Every 64-bit processor has it.
			break;
		case SYS_CPU_GETINFO:
		{
			uResult = Scheduler::CpuCount();
			const uint uFilled = (uP2 < uResult) ? uP2 : uResult;
			if(uFilled > 0)
			{
				RequireRecords(r, uP1, uFilled * sizeof(SYSCPUINFO));
			}
			for(uint uCpu = 0; uCpu < uFilled; uCpu++)
			{
				((SYSCPUINFO *)uP1)[uCpu].uTime = GetTickCount64();
				((SYSCPUINFO *)uP1)[uCpu].uIdleTime = Scheduler::IdleTime(uCpu);
			}
			break;
		}
		case SYS_INTERRUPT_GETINFO:
			RequireRecords(r, uP2, sizeof(SYSINTERRUPTINFO));
			uResult = IRQ_GetInfo(uP1, (SYSINTERRUPTINFO *)uP2);
			break;
		case SYS_INTERRUPT_SETCPU:
			uResult = uP1 < 16 && uP2 < MAX_CPUS && IoApic::SetTarget(uP1, uP2);
			break;
		case SYS_PROCESS_GETID:
			uResult = CurrentProcessId();
			break;

		//Threads:
		case SYS_THREAD_CREATE:
			RequireOutput(r, uP4, sizeof(uint));
			uResult = CreateProcessThread(uP1, uP2, uP3, (uint *)uP4);
			break;
		case SYS_THREAD_EXIT:
			ExitProcessThread((int)uP1);
			break;
		case SYS_THREAD_WAIT:
			RequireOutput(r, uP3, sizeof(int));
			uResult = WaitProcessThread(uP1, uP2, (int *)uP3);
			break;
		case SYS_THREAD_WAITON:
			RequireInput(r, uP1, sizeof(uint));
			uResult = (uP1 % 4 == 0) ? WaitOnAddress(uP1, uP2, uP3) : WAITON_WOKEN;
			break;
		case SYS_THREAD_WAKE:
			WakeAddress(uP1);
			break;

		//System:
		case SYS_REBOOT:
			Scheduler::Lock(&gStorageLock); //What the write cache has goes to the disks first.
			(void)IOCache->Flush(NULL);
			Reboot();
			Hang();
			break;
		case SYS_SHUTDOWN:
			Power::ShutDown(uP1 != 0);
			break;
		case SYS_EXIT:
			ExitProcess(uP1); //Does not return.
			break;
		//Debugging:
		case SYS_DEBUG_EXPECT:
			uResult = Debugging::Expect(pPaths->sFirst);
			break;
		case SYS_DEBUG_WAIT:
		{
			RequireOutput(r, uP3, sizeof(DEBUGEVENT));
			DEBUGEVENT Event; //The calls have a KLOCK when they fill it in, like the next ones.
			uResult = Debugging::Wait(uP1, uP2, &Event);
			if(uResult)
			{
				*(DEBUGEVENT *)uP3 = Event;
			}
			break;
		}
		case SYS_DEBUG_CONTINUE:
		{
			RequireInput(r, uP2, sizeof(DEBUGCONTINUE));
			const DEBUGCONTINUE Continue = *(const DEBUGCONTINUE *)uP2;
			uResult = IsReservedClear(Continue) && !(Continue.uFlags & ~(DEBUGCONTINUE_STEP | DEBUGCONTINUE_ONLY)) && Debugging::Continue(uP1, &Continue);
			break;
		}
		case SYS_DEBUG_BREAK:
			uResult = Debugging::Break(uP1);
			break;
		case SYS_DEBUG_END:
			Debugging::End(uP1, uP2 != 0);
			break;
		case SYS_DEBUG_READ:
		case SYS_DEBUG_WRITE:
			uResult = DebugMemory(r, uP1, uP2, uP3, (uint)uP4, r->rax == SYS_DEBUG_WRITE);
			break;
		case SYS_DEBUG_GETREGISTERS:
		{
			RequireOutput(r, uP3, sizeof(DEBUGREGISTERS));
			DEBUGREGISTERS Registers;
			uResult = Debugging::GetRegisters(uP1, uP2, &Registers);
			if(uResult)
			{
				*(DEBUGREGISTERS *)uP3 = Registers;
			}
			break;
		}
		case SYS_DEBUG_SETREGISTERS:
		{
			RequireInput(r, uP3, sizeof(DEBUGREGISTERS));
			const DEBUGREGISTERS Registers = *(const DEBUGREGISTERS *)uP3;
			uResult = Debugging::SetRegisters(uP1, uP2, &Registers);
			break;
		}
		case SYS_DEBUG_LISTTHREADS:
		{
			const uint uMaxCount = (uP3 > MAX_DEBUG_THREADS) ? MAX_DEBUG_THREADS : uP3;
			RequireOutput(r, uP2, uMaxCount * sizeof(DEBUGTHREAD));
			DEBUGTHREAD *pList = (DEBUGTHREAD *)calloc(MAX_DEBUG_THREADS, sizeof(DEBUGTHREAD));
			if(pList)
			{
				uResult = Debugging::ListThreads(uP1, pList, uMaxCount);
				memcpy((void *)uP2, pList, ((uResult < uMaxCount) ? uResult : uMaxCount) * sizeof(DEBUGTHREAD));
				free(pList);
			}
			break;
		}
		case SYS_DEBUG_LISTMODULES:
		{
			const uint uMaxCount = (uP3 > BINARY_MAX_LIBRARIES + 1) ? BINARY_MAX_LIBRARIES + 1 : uP3;
			RequireRecords(r, uP2, uMaxCount * sizeof(DEBUGMODULE));
			uResult = Debugging::ListModules(uP1, (DEBUGMODULE *)uP2, uMaxCount);
			break;
		}

		//Looking into the system, see Diagnostics.h:
		case SYS_LOG_READ:
		{
			RequireOutput(r, uP5, sizeof(KERNELLOGINFO));
			KERNELLOGINFO Info;
			(void)KernelLog::GetInfo(uP1, &Info);
			ListCopy<char> Copy(r, uP3, uP4, KERNELLOG_SIZE);
			uResult = Copy.Finish(KernelLog::Read(uP1, uP2, Copy.pItems, Copy.uCount));
			memcpy((void *)uP5, &Info, sizeof(Info));
			break;
		}
		case SYS_CRASH_LIST:
		{
			ListCopy<CRASHINFO> Copy(r, uP1, uP2, MAX_CRASHES);
			uResult = Copy.Finish(Diagnostics::ListCrashes(Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_CRASH_SETRESTART:
			Diagnostics::SetRestart(uP1);
			break;
		case SYS_CRASH_KERNEL:
		{
			char sReason[DEBUG_MAX_REASON];
			RequireText(r, uP1);
			strncpy(sReason, (const char *)uP1, sizeof(sReason) - 1);
			sReason[sizeof(sReason) - 1] = '\0';
			BSOD(sReason);
			break;
		}
		case SYS_THREAD_LIST:
		{
			ListCopy<THREADINFO> Copy(r, uP1, uP2, MAX_LISTED_THREADS);
			uResult = Copy.Finish(Scheduler::ListThreads(Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_THREAD_TRACE:
		{
			ListCopy<ui64> Copy(r, uP2, uP3, MAX_TRACED_CALLS);
			uResult = Copy.Finish(Diagnostics::Trace(uP1, Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_MODULE_LIST:
		{
			ListCopy<DEBUGMODULE> Copy(r, uP2, uP3, BINARY_MAX_LIBRARIES + 1);
			uResult = Copy.Finish(Diagnostics::ListModules(uP1, Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_MEMORY_READ:
		{
			ListCopy<byte> Copy(r, uP3, uP4, DEBUG_MAX_DATA);
			uResult = Copy.Finish(Diagnostics::Read(uP1, uP2, Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_MEMORY_WRITE:
			if(uP4 && uP4 <= DEBUG_MAX_DATA)
			{
				RequireInput(r, uP3, uP4);
				void *pCopy = malloc(uP4);
				if(pCopy)
				{
					memcpy(pCopy, (const void *)uP3, uP4);
					uResult = Diagnostics::Write(uP1, uP2, pCopy, uP4);
					free(pCopy);
				}
			}
			break;
		case SYS_PCI_LIST:
		{
			ListCopy<PCIINFO> Copy(r, uP1, uP2, MAX_LISTED_DEVICES);
			uResult = Copy.Finish(Diagnostics::ListPci(Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_HARDWARE_READ:
		{
			RequireOutput(r, uP3, sizeof(ui64));
			ui64 uValue;
			uResult = Diagnostics::ReadHardware(uP1, uP2, &uValue);
			*(ui64 *)uP3 = uValue;
			break;
		}
		case SYS_HARDWARE_WRITE:
			uResult = Diagnostics::WriteHardware(uP1, uP2, uP3);
			break;
		case SYS_NET_LIST:
		{
			ListCopy<NETCONNECTIONINFO> Copy(r, uP1, uP2, MAX_LISTED_CONNECTIONS);
			uResult = Copy.Finish(Network::List(Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_WIFI_GETSTATUS:
			RequireRecords(r, uP1, sizeof(WIFISTATUS));
			uResult = Wifi::GetStatus((WIFISTATUS *)uP1);
			break;
		case SYS_WIFI_SEARCH:
			uResult = Wifi::Search();
			break;
		case SYS_WIFI_LIST:
		{
			ListCopy<WIFINETWORK> Copy(r, uP1, uP2, WIFI_MAX_FOUND);
			uResult = Copy.Finish(Wifi::List(Copy.pItems, Copy.uCount));
			break;
		}
		case SYS_WIFI_CONNECT:
		{
			RequireInput(r, uP1, sizeof(WIFICONNECT));
			WIFICONNECT Request = *(const WIFICONNECT *)uP1; //The process can change its own meanwhile.
			Request.sName[WIFI_MAX_NAME] = Request.sPassword[WIFI_MAX_PASSWORD] = '\0';
			uResult = IsReservedClear(Request) && Wifi::Connect(&Request);
			memset(&Request, 0, sizeof(Request));
			break;
		}
		case SYS_WIFI_DISCONNECT:
			uResult = Wifi::Disconnect();
			break;
		case SYS_WIFI_FORGET:
			RequireText(r, uP1);
			uResult = Wifi::Forget((const char *)uP1);
			break;
		case SYS_DEBUG_ATTACH:
			uResult = Debugging::Attach(uP1);
			break;
		case SYS_REMOTE_CAPTURE:
			RequireOutput(r, uP1, sizeof(SYSSCREENSTATE));
			if(uP5)
			{
				RequireOutput(r, uP5, SCREEN_TEXT_BYTES);
			}
			if(uP3 > SCREEN_MAX_SIZE || uP4 > SCREEN_MAX_SIZE)
			{
				break;
			}
			if(uP3 && uP4)
			{
				RequireOutput(r, uP2, uP3 * uP4 * sizeof(uint));
			}
			uResult = RemoteScreen::Capture((SYSSCREENSTATE *)uP1, (uint *)uP2, uP3, uP4, (SCREENCELL *)uP5);
			break;
		case SYS_FORM_DESCRIBE:
		{
			ListCopy<char> Copy(r, uP2, uP3, MAX_FORM_TEXT);
			uResult = Copy.Finish(Desktops::Describe(uP1, Copy.pItems, Copy.uCount, uP4));
			break;
		}
		case SYS_FORM_ANSWER:
			if(uP3 <= MAX_FORM_TEXT)
			{
				RequireInput(r, uP2, uP3);
				uResult = Desktops::Answer(uP1, (const char *)uP2, uP3);
			}
			break;
		case SYS_FORM_REQUESTCLOSE:
			uResult = Desktops::RequestClose(uP1);
			break;

		case SYS_ABORT:
			RequireText(r, uP1);
			CrashProcess((const char *)uP1, r, 0); //Does not return.
			break;

		default:
			uResult = SYSCALL_INVALID;
			break;
	}

	if(bAllNetwork)
	{
		Network::UnlockAll();
	}
	if(bNetwork)
	{
		Scheduler::Unlock(&gNetworkLock);
	}
	if(bQuestion)
	{
		Scheduler::Unlock(&gNetQuestionLock);
	}
	if(bStorage)
	{
		Scheduler::Unlock(&gStorageLock);
	}
	pThread->uSysCall = NO_SYSCALL;
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
