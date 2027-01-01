////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WATCHDOG_CPP_
#define _WATCHDOG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Watchdog.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"
#include "Watchdog.h"
#include "GDT.H"
#include "KernelLog.h"
#include "Locks.h"
#include "Scheduler.h"
#include "Smp.h"
#include "System.h"
#include "../Drivers/Display.h"
#include "../Drivers/TextScreen.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HANG_TIME			5000000u	//Microseconds without a sign of life: longer than any call of the BIOS.
#define DRAW_TIME			250000u		//Microseconds between two updates of the counts.
#define BEAT_TIME			500			//Milliseconds that the thread sleeps.
#define NMI_TIME			100000u		//Microseconds that a CPU gets to answer.
#define WATCHDOG_STACK_SIZE	8192
#define MAX_CALLS			8
#define MAX_STACK			32768		//The largest stack of a kernel thread.
#define VECTOR_NMI			2
#define REPORT_LINE			1			//The line of the screen where the report starts.

typedef struct _tag_Cpu_State {
	volatile uint uBeats;				//Its timer interrupts.
	uint uSeen[MAX_CPUS];				//uBeats as each CPU saw it last,
	ui64 uSince[MAX_CPUS];				//	and when that changed.
	ui64 uDrawn;						//When it displayed its count.
	volatile bool bAnswered;			//Where it was, from the non-maskable interrupt:
	uintptr_t uCalls[MAX_CALLS];
	bool bInProcess;
} CPUSTATE;

static CPUSTATE gStates[MAX_CPUS];
static volatile bool gRuns;
static volatile uint gReported;			//Only the first hang is reported: what follows comes from it.
static volatile uint gThreadBeats;
static volatile ui64 gThreadTime;		//When the thread ran last.
static uint gReportLine;
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The address and those that called it, as far as the frames are on this stack.
static void Walk(uintptr_t *pOut, uint uCount, uintptr_t uFrame, uintptr_t uStack)
{
	uintptr_t uLowest = uStack;
	for(uint uCall = 0; uCall < uCount; uCall++)
	{
		pOut[uCall] = 0;
		if(!(uFrame % sizeof(uintptr_t)) && uFrame >= uLowest && uFrame - uStack < MAX_STACK)
		{
			const uintptr_t *pFrame = (const uintptr_t *)uFrame;
			pOut[uCall] = pFrame[1];
			uLowest = uFrame + sizeof(uintptr_t);
			uFrame = pFrame[0];
		}
	}
}

//A line of the report, on the screen and in the log, without any lock: one of them can be what hangs.
static void Write(const char *sText)
{
	TextScreen::Overlay(gReportLine++, 0, sText, 0x4F); //White on red.
	while(*sText)
	{
		KernelLog::Add(*sText++);
	}
	KernelLog::Add('\n');
}

static void WriteCalls(const char *sWho, const uintptr_t *pCalls)
{
	char sText[200];
	int iLength = snprintf(sText, sizeof(sText), "%s:", sWho);
	for(uint uCall = 0; uCall < MAX_CALLS && pCalls[uCall] && iLength < (int)sizeof(sText); uCall++)
	{
		iLength += snprintf(sText + iLength, sizeof(sText) - iLength, " %X", (uint)pCalls[uCall]);
	}
	Write(sText);
}

//Asks the other CPUs where they are, and writes all of it.
static void Report(const char *sWhat, uint uOwn, ui64 uNow)
{
	if(AtomicExchange(&gReported, 1))
	{
		return;
	}
	gReportLine = REPORT_LINE;
	char sText[160];
	snprintf(sText, sizeof(sText), "HANG: %s. Seen by CPU %u, %u s after the start. Photograph this.", sWhat, uOwn, (uint)(uNow / 1000000));
	Write(sText);
	snprintf(sText, sizeof(sText), "Threads ran last %u ms ago.", (uint)((uNow - gThreadTime) / 1000));
	Write(sText);

	const uint uCpus = Scheduler::CpuCount();
	for(uint uCpu = 0; uCpu < uCpus; uCpu++)
	{
		if(uCpu == uOwn)
		{
			//Through the interrupt to what it interrupted.
			const uintptr_t uFrame = (uintptr_t)__builtin_frame_address(0);
			Walk(gStates[uCpu].uCalls, MAX_CALLS, uFrame, uFrame);
		}
		else{
			gStates[uCpu].bAnswered = false;
			Smp::SendNmi(Scheduler::GetCpu(uCpu)->uApicId);
			const ui64 uStart = GetMicroseconds();
			while(!gStates[uCpu].bAnswered && GetMicroseconds() - uStart < NMI_TIME)
			{
				__asm__ __volatile__ ("pause" : : : "memory");
			}
		}
		char sWho[64];
		const PERCPU *pCpu = Scheduler::GetCpu(uCpu);
		snprintf(sWho, sizeof(sWho), "CPU %u%s%s, %u locks", uCpu, (uCpu == uOwn) ? " (this one)" : "",
			(pCpu->pCurrent == pCpu->pIdle) ? " idle" : "", pCpu->uLocksHeld);
		if(uCpu != uOwn && !gStates[uCpu].bAnswered)
		{
			snprintf(sText, sizeof(sText), "%s: no answer", sWho);
			Write(sText);
		}
		else{
			if(uCpu != uOwn && gStates[uCpu].bInProcess)
			{
				strcat(sWho, " in a process");
			}
			WriteCalls(sWho, gStates[uCpu].uCalls);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Watchdog::HandleNmi(const struct regs *r)
{
	if(!gReported)
	{
		return false;
	}
	CPUSTATE *pState = &gStates[GDT_CpuIndex()];
	pState->bInProcess = (r->cs & 3) == 3;
	pState->uCalls[0] = r->rip;
	Walk(pState->uCalls + 1, MAX_CALLS - 1, pState->bInProcess ? 0 : r->rbp, r->rsp);
	pState->bAnswered = true;
	return true;
}

void Watchdog::Tick(void)
{
	if(!gRuns)
	{
		return;
	}
	const uint uOwn = GDT_CpuIndex();
	CPUSTATE *pOwn = &gStates[uOwn];
	pOwn->uBeats++;
	const ui64 uNow = GetMicroseconds();

#if KERNEL_HEARTBEAT
	if(uNow - pOwn->uDrawn >= DRAW_TIME)
	{
		pOwn->uDrawn = uNow;
		char sText[32];
		snprintf(sText, sizeof(sText), " CPU%u %05u ", uOwn, pOwn->uBeats % 100000);
		//At the right of the top line, where the console seldom has text.
		const uint uWidth = TextScreen::Width();
		const uint uRight = 12 * (Scheduler::CpuCount() - uOwn) + 9;
		TextScreen::Overlay(0, (uWidth > uRight) ? uWidth - uRight : 0, sText, 0x1F);
		if(uOwn == 0)
		{
			snprintf(sText, sizeof(sText), " T %05u ", gThreadBeats % 100000);
			TextScreen::Overlay(0, (uWidth > 9) ? uWidth - 9 : 0, sText, 0x2F);
		}
		Display::Changed(0, 0, 0x4000, 16);
	}
#endif

	const uint uCpus = Scheduler::CpuCount();
	for(uint uCpu = 0; uCpu < uCpus; uCpu++)
	{
		CPUSTATE *pState = &gStates[uCpu];
		if(uCpu == uOwn)
		{
			continue;
		}
		if(pState->uSeen[uOwn] != pState->uBeats || !pState->uSince[uOwn])
		{
			pState->uSeen[uOwn] = pState->uBeats;
			pState->uSince[uOwn] = uNow;
		}
		else if(uNow - pState->uSince[uOwn] >= HANG_TIME)
		{
			char sWhat[64];
			snprintf(sWhat, sizeof(sWhat), "CPU %u gets no timer interrupts", uCpu);
			Report(sWhat, uOwn, uNow);
		}
	}
	if(uNow > gThreadTime && uNow - gThreadTime >= HANG_TIME)
	{
		Report("no thread has run", uOwn, uNow);
	}
}

static void WatchdogThread(void *pArgument)
{
	(void)pArgument;
	(void)Bkl::ReleaseAll(); //It must run while others have the kernel lock.
	for(;;)
	{
		gThreadBeats++;
		gThreadTime = GetMicroseconds();
		(void)Scheduler::Sleep(BEAT_TIME, false);
	}
}

bool Watchdog::Start(void)
{
	gThreadTime = GetMicroseconds();
	if(!Scheduler::CreateThread("Watchdog", WatchdogThread, NULL, WATCHDOG_STACK_SIZE))
	{
		return false;
	}
	gRuns = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
