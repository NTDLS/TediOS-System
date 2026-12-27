////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DIAGNOSTICS_CPP_
#define _DIAGNOSTICS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Diagnostics.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"
#include "../../../../Common/String.H"

#include "Debugging.h"
#include "Diagnostics.h"
#include "ISR.H"
#include "Images.h"
#include "Libraries.h"
#include "Loader.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Ports.h"
#include "Scheduler.h"
#include "System.h"

#include "../Drivers/PCI.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LISTED_DEVICES	256

static MUTEX gCrashLock;					//For the crashes. Nothing else is locked with it, except by ListCrashes().
static CRASHINFO gCrashes[MAX_CRASHES];		//A circle.
static uint gCrashCount;					//All that there ever were.
static MUTEX gDeviceLock;					//For the page tables of registers.
static volatile uint gRestart;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which file has the code at an address of a process, and where in it.
static void FindModule(PROCESS *pProcess, CRASHFRAME *pFrame)
{
	uint uOffset;
	const char *sLibrary = Libraries::Find(Images::LibrariesOf(pProcess->pImage), pFrame->uAddress, &uOffset);
	pFrame->uOffset = sLibrary ? uOffset : pFrame->uAddress;
	strncpy(pFrame->sModule, sLibrary ? sLibrary : "", sizeof(pFrame->sModule) - 1);
}

//Follows the frame pointers of a process: each frame starts with that of the caller, and the return address is behind it. Returns how many.
static uint TraceProcess(PROCESS *pProcess, uintptr_t uAddress, uintptr_t uFrame, ui64 *pOut, uint uMaxCount)
{
	uint uCount = 0;
	uintptr_t uLast = 0;
	MutexGuard Guard(&pProcess->Lock);
	while(uCount < uMaxCount && uAddress >= PROCESS_IMAGE_ADDRESS && uAddress < PROCESS_FORMS_LIMIT)
	{
		pOut[uCount++] = uAddress;
		uintptr_t uNext[2];
		if(uFrame <= uLast || uFrame % sizeof(uintptr_t) || Paging_ReadSpace(pProcess->pDirectory, uFrame, uNext, sizeof(uNext)) != sizeof(uNext))
		{
			break;
		}
		uLast = uFrame;
		uFrame = uNext[0];
		uAddress = uNext[1];
	}
	return uCount;
}

void Diagnostics::ProcessCrashed(const char *sReason, const struct regs *r, uintptr_t uFaultAddress)
{
	PROCESS *pProcess = CurrentProcess();
	CRASHINFO *pInfo = (CRASHINFO *)calloc(sizeof(CRASHINFO), 1);
	if(!pInfo)
	{
		return;
	}
	pInfo->uProcess = pProcess->uId;
	pInfo->uThread = Scheduler::Current()->uId;
	pInfo->uTime = GetTickCount();
	strncpy(pInfo->sPath, pProcess->sPath, sizeof(pInfo->sPath) - 1);
	strncpy(pInfo->sReason, sReason, sizeof(pInfo->sReason) - 1);
	pInfo->bMemory = r->int_no == INT_PAGE_FAULT;
	pInfo->bWrite = pInfo->bMemory && (r->err_code & 2);
	pInfo->uMemory = uFaultAddress;
	if(Debugging::CopyRegisters(Scheduler::Current(), &pInfo->Registers)) //Not r: that is of the kernel, if it was in a system call.
	{
		ui64 uAddresses[MAX_CRASH_FRAMES];
		pInfo->uFrames = TraceProcess(pProcess, pInfo->Registers.uAddress, pInfo->Registers.uGeneral[DEBUG_REGISTER_RBP], uAddresses, MAX_CRASH_FRAMES);
		for(uint uFrame = 0; uFrame < pInfo->uFrames; uFrame++)
		{
			pInfo->Frames[uFrame].uAddress = uAddresses[uFrame];
			FindModule(pProcess, &pInfo->Frames[uFrame]);
		}
	}
	{
		MutexGuard Guard(&gCrashLock);
		memcpy(&gCrashes[gCrashCount++ % MAX_CRASHES], pInfo, sizeof(*pInfo));
	}
	free(pInfo);
}

//pOut is memory of the process, which can be gone by then: the process ends then, and gives back the mutex.
uint Diagnostics::ListCrashes(CRASHINFO *pOut, uint uMaxCount)
{
	MutexGuard Guard(&gCrashLock);
	const uint uCount = (gCrashCount < MAX_CRASHES) ? gCrashCount : MAX_CRASHES;
	for(uint uCrash = 0; uCrash < uCount && uCrash < uMaxCount; uCrash++)
	{
		memcpy(&pOut[uCrash], &gCrashes[(gCrashCount - 1 - uCrash) % MAX_CRASHES], sizeof(CRASHINFO));
	}
	return uCount;
}

void Diagnostics::SetRestart(uint uSeconds)
{
	gRestart = uSeconds;
}

uint Diagnostics::RestartTime(void)
{
	return gRestart;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Diagnostics::Trace(uint uThread, ui64 *pOut, uint uMaxCount)
{
	uint uProcess;
	uint uCount = Scheduler::TraceThread(uThread, pOut, uMaxCount, &uProcess);
	PROCESS *pProcess = uProcess ? HoldProcess(uProcess) : NULL;
	if(pProcess)
	{
		DEBUGREGISTERS Registers;
		if(Debugging::CopyRegisters(pProcess, uThread, &Registers))
		{
			uCount += TraceProcess(pProcess, Registers.uAddress, Registers.uGeneral[DEBUG_REGISTER_RBP], pOut + uCount, uMaxCount - uCount);
		}
		ReleaseProcess(pProcess);
	}
	return uCount;
}

uint Diagnostics::ListModules(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount)
{
	PROCESS *pProcess = HoldProcess(uProcess);
	if(!pProcess)
	{
		return 0;
	}
	const uint uCount = Images::ListModules(pProcess->pImage, pOut, uMaxCount);
	ReleaseProcess(pProcess);
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Memory

//Between registers and memory, in pieces that a device takes: some only know 32 bits at a time.
static void MoveRegisters(volatile byte *pTo, const volatile byte *pFrom, uint uBytes)
{
	while(uBytes)
	{
		const uintptr_t uAlign = (uintptr_t)pTo | (uintptr_t)pFrom | uBytes;
		const uint uPart = !(uAlign & 7) && uBytes == 8 ? 8 : !(uAlign & 3) ? 4 : !(uAlign & 1) ? 2 : 1;
		switch(uPart)
		{
			case 8: *(volatile ui64 *)pTo = *(const volatile ui64 *)pFrom; break;
			case 4: *(volatile uint *)pTo = *(const volatile uint *)pFrom; break;
			case 2: *(volatile ushort *)pTo = *(const volatile ushort *)pFrom; break;
			default: *pTo = *pFrom; break;
		}
		pTo += uPart;
		pFrom += uPart;
		uBytes -= uPart;
	}
}

//Memory of the kernel or registers of a device, up to the end of the page. NULL if nothing is there. *pBytes is how many of them it has.
static byte *GetKernelMemory(uint uSpace, uintptr_t uAddress, uint *pBytes)
{
	const uint uRest = MEMORY_PAGE_SIZE - (uint)(uAddress % MEMORY_PAGE_SIZE);
	*pBytes = (*pBytes < uRest) ? *pBytes : uRest;
	if(uSpace == MEMORYSPACE_DEVICE)
	{
		MutexGuard Guard(&gDeviceLock);
		return (byte *)Paging_MapRegisters(uAddress);
	}
	return Paging_IsKernelPage(uAddress) ? (byte *)uAddress : NULL;
}

uint Diagnostics::Read(uint uSpace, uintptr_t uAddress, void *pOut, uint uBytes)
{
	uint uDone = 0;
	if(uSpace != MEMORYSPACE_KERNEL && uSpace != MEMORYSPACE_DEVICE)
	{
		PROCESS *pProcess = HoldProcess(uSpace);
		if(pProcess)
		{
			{
				MutexGuard Guard(&pProcess->Lock);
				uDone = Paging_ReadSpace(pProcess->pDirectory, uAddress, pOut, uBytes);
			}
			ReleaseProcess(pProcess);
		}
		return uDone;
	}
	while(uDone < uBytes)
	{
		uint uPart = uBytes - uDone;
		const byte *pFrom = GetKernelMemory(uSpace, uAddress + uDone, &uPart);
		if(!pFrom)
		{
			break;
		}
		if(uSpace == MEMORYSPACE_DEVICE)
		{
			MoveRegisters((byte *)pOut + uDone, pFrom, uPart);
		}
		else{
			memcpy((byte *)pOut + uDone, pFrom, uPart);
		}
		uDone += uPart;
	}
	return uDone;
}

bool Diagnostics::Write(uint uSpace, uintptr_t uAddress, const void *pIn, uint uBytes)
{
	if(uSpace != MEMORYSPACE_KERNEL && uSpace != MEMORYSPACE_DEVICE)
	{
		PROCESS *pProcess = HoldProcess(uSpace);
		bool bOK = false;
		if(pProcess)
		{
			{
				MutexGuard Guard(&pProcess->Lock);
				bOK = Paging_WriteSpace(pProcess->pDirectory, uAddress, pIn, uBytes);
			}
			ReleaseProcess(pProcess);
		}
		return bOK;
	}
	for(uint uDone = 0; uDone < uBytes; )
	{
		uint uPart = uBytes - uDone;
		byte *pTo = GetKernelMemory(uSpace, uAddress + uDone, &uPart);
		if(!pTo)
		{
			return false;
		}
		if(uSpace == MEMORYSPACE_DEVICE)
		{
			MoveRegisters(pTo, (const byte *)pIn + uDone, uPart);
		}
		else{
			memcpy(pTo, (const byte *)pIn + uDone, uPart);
		}
		uDone += uPart;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Hardware

uint Diagnostics::ListPci(PCIINFO *pOut, uint uMaxCount)
{
	PCIDEVICE *pDevices = (PCIDEVICE *)malloc(MAX_LISTED_DEVICES * sizeof(PCIDEVICE));
	if(!pDevices)
	{
		return 0;
	}
	const uint uCount = PCI::List(pDevices, MAX_LISTED_DEVICES);
	for(uint uDevice = 0; uDevice < uCount && uDevice < uMaxCount; uDevice++)
	{
		const PCIDEVICE *pDevice = &pDevices[uDevice];
		PCIINFO Info;
		memset(&Info, 0, sizeof(Info));
		Info.uBus = pDevice->uBus;
		Info.uDevice = pDevice->uDevice;
		Info.uFunction = pDevice->uFunction;
		Info.uInterrupt = pDevice->uInterrupt;
		Info.uVendor = pDevice->uVendor;
		Info.uDeviceId = pDevice->uDeviceId;
		Info.uClass = pDevice->uClass;
		Info.uSubClass = pDevice->uSubClass;
		Info.uInterface = PCI::Interface(pDevice);
		Info.uRevision = PCI::Read(pDevice, 0x08) & 0xFF;
		memcpy(Info.uBars, pDevice->uBars, sizeof(Info.uBars));
		memcpy(&pOut[uDevice], &Info, sizeof(Info));
	}
	free(pDevices);
	return uCount;
}

//The device of a HARDWARE_PCI_ADDRESS(). False if there is none.
static bool FindPciDevice(uint uAddress, PCIDEVICE *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	pOut->uBus = (byte)(uAddress >> 16);
	pOut->uDevice = (uAddress >> 11) & 31;
	pOut->uFunction = (uAddress >> 8) & 7;
	return !(uAddress >> 24) && (PCI::Read(pOut, 0) & 0xFFFF) != 0xFFFF;
}

//The addresses of the two instructions that can fail, see HandleFault(). uGood becomes 0 then.
extern "C" const byte Diagnostics_ReadMsr[];
extern "C" const byte Diagnostics_WriteMsr[];

static bool __attribute__((noinline, noclone)) ReadMsr(uint uAddress, ui64 *pOut)
{
	uint uLow, uHigh;
	uintptr_t uGood = 1;
	__asm__ __volatile__ ("Diagnostics_ReadMsr: rdmsr" : "=a" (uLow), "=d" (uHigh), "+b" (uGood) : "c" (uAddress));
	*pOut = ((ui64)uHigh << 32) | uLow;
	return uGood != 0;
}

static bool __attribute__((noinline, noclone)) WriteMsr(uint uAddress, ui64 uValue)
{
	uintptr_t uGood = 1;
	__asm__ __volatile__ ("Diagnostics_WriteMsr: wrmsr" : "+b" (uGood) : "c" (uAddress), "a" ((uint)uValue), "d" ((uint)(uValue >> 32)) : "memory");
	return uGood != 0;
}

bool Diagnostics::HandleFault(struct regs *r)
{
	if(r->int_no != INT_PROTECTION || (r->rip != (uintptr_t)Diagnostics_ReadMsr && r->rip != (uintptr_t)Diagnostics_WriteMsr))
	{
		return false;
	}
	r->rip += 2; //Both have two bytes.
	r->rax = 0;
	r->rdx = 0;
	r->rbx = 0;
	return true;
}

bool Diagnostics::ReadHardware(uint uWhat, uint uAddress, ui64 *pOut)
{
	*pOut = 0;
	switch(uWhat)
	{
		case HARDWARE_PORT8: *pOut = inportb((ushort)uAddress); return uAddress <= 0xFFFF;
		case HARDWARE_PORT16: *pOut = inportw((ushort)uAddress); return uAddress <= 0xFFFF;
		case HARDWARE_PORT32: *pOut = inportl((ushort)uAddress); return uAddress <= 0xFFFF;
		case HARDWARE_PCI:
		{
			PCIDEVICE Device;
			if(!FindPciDevice(uAddress, &Device))
			{
				return false;
			}
			*pOut = PCI::Read(&Device, uAddress & 0xFC);
			return true;
		}
		case HARDWARE_MSR:
			return ReadMsr(uAddress, pOut);
		case HARDWARE_CONTROL:
		{
			uintptr_t uValue = 0;
			switch(uAddress)
			{
				case 0: __asm__ __volatile__ ("mov %%cr0, %0" : "=r" (uValue)); break;
				case 2: __asm__ __volatile__ ("mov %%cr2, %0" : "=r" (uValue)); break;
				case 3: __asm__ __volatile__ ("mov %%cr3, %0" : "=r" (uValue)); break;
				case 4: __asm__ __volatile__ ("mov %%cr4, %0" : "=r" (uValue)); break;
				default: return false;
			}
			*pOut = uValue;
			return true;
		}
	}
	return false;
}

bool Diagnostics::WriteHardware(uint uWhat, uint uAddress, ui64 uValue)
{
	if(uWhat >= HARDWARE_PORT8 && uWhat <= HARDWARE_PORT32 && uAddress <= 0xFFFF)
	{
		switch(uWhat)
		{
			case HARDWARE_PORT8: outportb((ushort)uAddress, (byte)uValue); break;
			case HARDWARE_PORT16: outportw((ushort)uAddress, (ushort)uValue); break;
			default: outportl((ushort)uAddress, (uint)uValue); break;
		}
		return true;
	}
	PCIDEVICE Device;
	if(uWhat == HARDWARE_PCI && FindPciDevice(uAddress, &Device))
	{
		PCI::Write(&Device, uAddress & 0xFC, (uint)uValue);
		return true;
	}
	return uWhat == HARDWARE_MSR && WriteMsr(uAddress, uValue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
