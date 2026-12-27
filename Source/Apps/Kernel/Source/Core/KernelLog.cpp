////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNELLOG_CPP_
#define _KERNELLOG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See KernelLog.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "KernelLog.h"
#include "MemoryManager.h"
#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EARLY_SIZE		16384u				//Must be a power of 2.
#define LOG_MAGIC		0x31474F4C534F4554ull	//"TEOSLOG1"
#define COPY_BYTES		1024u				//At a time, because interrupts are off.

//At the start of the memory that stays. The text is right behind it, a circle.
typedef struct _tag_Kept_Log {
	ui64 uMagic;
	volatile ui64 uEnd;						//All bytes that were ever added.
	volatile ui64 uCheck;					//The complement of that. If it is wrong, this is not a log.
	volatile ui64 uCrashed;
	char Text[KERNELLOG_SIZE];
} KEPTLOG;

static SPINLOCK gLock;						//For the current log. The previous one does not change.
static char gEarly[EARLY_SIZE];
static ui64 gEnd;
static KEPTLOG *gKept;						//NULL while gEarly has the log.
static char *gPrevious;						//KERNELLOG_SIZE bytes, NULL if there is none.
static ui64 gPreviousEnd;
static bool gPreviousCrashed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static inline uint SizeOf(uint uLog)
{
	return (uLog == KERNELLOG_PREVIOUS || gKept) ? KERNELLOG_SIZE : EARLY_SIZE;
}

//With gLock.
static void AddToKept(char c)
{
	gKept->Text[gKept->uEnd % KERNELLOG_SIZE] = c;
	gKept->uEnd++;
	gKept->uCheck = ~gKept->uEnd;
}

void KernelLog::UseMemory(void *pMemory)
{
	KEPTLOG *pKept = (KEPTLOG *)pMemory;
	if(!pKept)
	{
		return;
	}
	if(pKept->uMagic == LOG_MAGIC && pKept->uCheck == ~pKept->uEnd && pKept->uEnd)
	{
		gPrevious = (char *)malloc(KERNELLOG_SIZE);
		if(gPrevious)
		{
			memcpy(gPrevious, pKept->Text, KERNELLOG_SIZE);
			gPreviousEnd = pKept->uEnd;
			gPreviousCrashed = pKept->uCrashed == 1;
		}
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gLock);
	pKept->uMagic = LOG_MAGIC;
	pKept->uCrashed = 0;
	pKept->uEnd = (gEnd > EARLY_SIZE) ? gEnd - EARLY_SIZE : 0;
	const ui64 uEarlyEnd = gEnd;
	gKept = pKept;
	while(pKept->uEnd < uEarlyEnd)
	{
		AddToKept(gEarly[pKept->uEnd % EARLY_SIZE]);
	}
	pKept->uCheck = ~pKept->uEnd;
	Spin_Release(&gLock);
	Irq_Restore(uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void KernelLog::Add(char c)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gLock);
	if(gKept)
	{
		AddToKept(c);
	}
	else{
		gEarly[gEnd++ % EARLY_SIZE] = c;
	}
	Spin_Release(&gLock);
	Irq_Restore(uFlags);
}

bool KernelLog::GetInfo(uint uLog, KERNELLOGINFO *pOut)
{
	memset(pOut, 0, sizeof(*pOut));
	if(uLog > KERNELLOG_PREVIOUS)
	{
		return false;
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gLock);
	pOut->uEnd = (uLog == KERNELLOG_PREVIOUS) ? gPreviousEnd : gKept ? gKept->uEnd : gEnd;
	Spin_Release(&gLock);
	Irq_Restore(uFlags);
	pOut->uFirst = (pOut->uEnd > SizeOf(uLog)) ? pOut->uEnd - SizeOf(uLog) : 0;
	pOut->bCrashed = uLog == KERNELLOG_PREVIOUS && gPreviousCrashed;
	return pOut->uEnd != 0;
}

uint KernelLog::Read(uint uLog, ui64 uFrom, char *pOut, uint uBytes)
{
	uint uDone = 0;
	KERNELLOGINFO Info;
	while(uDone < uBytes && GetInfo(uLog, &Info))
	{
		const ui64 uStart = (uFrom + uDone < Info.uFirst) ? Info.uFirst : uFrom + uDone;
		if(uStart >= Info.uEnd || (uDone && uStart != uFrom + uDone))
		{
			break; //All of it, or it was overwritten meanwhile.
		}
		uFrom = uDone ? uFrom : uStart;
		uint uPart = (uBytes - uDone < COPY_BYTES) ? uBytes - uDone : COPY_BYTES;
		uPart = (Info.uEnd - uStart < uPart) ? (uint)(Info.uEnd - uStart) : uPart;
		const char *pText = (uLog == KERNELLOG_PREVIOUS) ? gPrevious : gKept ? gKept->Text : gEarly;
		const uint uFlags = Irq_Save();
		Spin_Acquire(&gLock);
		for(uint uByte = 0; uByte < uPart; uByte++)
		{
			pOut[uDone + uByte] = pText[(uStart + uByte) % SizeOf(uLog)];
		}
		Spin_Release(&gLock);
		Irq_Restore(uFlags);
		uDone += uPart;
	}
	return uDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void KernelLog::Crashed(void)
{
	if(gKept)
	{
		gKept->uCrashed = 1;
	}
	Keep();
}

void KernelLog::Keep(void)
{
	__asm__ __volatile__ ("wbinvd" : : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
