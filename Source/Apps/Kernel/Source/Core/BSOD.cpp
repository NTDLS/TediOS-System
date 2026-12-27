////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BSOD_CPP_
#define _BSOD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Blue Screen of Death, for errors that the kernel can not recover from.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/STDLib.H"

#include "BSOD.h"
#include "Diagnostics.h"
#include "DriverLoader.h"
#include "KernelLog.h"
#include "../HyperV/SyntheticVideo.h"
#include "Smp.h"
#include "System.h"

#include "../Drivers/Consoles.h"
#include "../Drivers/GraphicsScreen.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/TextScreen.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_KERNEL_STACK	32768	//The largest stack of a kernel thread, see Loader.cpp and Network.cpp.
#define MAX_CALLERS			24

//Prints an address of kernel code. With where it is in the file of a driver, if it is in one: "objdump -d" displays that place.
void PrintCodeAddress(uintptr_t uAddress)
{
	uint uOffset;
	const char *sDriver = DriverLoader::FindAddress(uAddress, &uOffset);
	printf(" %p", (void *)uAddress);
	if(sDriver)
	{
		printf(" (%s at 0x%x)", sDriver, uOffset);
	}
}

void PrintCallers(uintptr_t uFrame, uintptr_t uStack)
{
	printf("\nCalled from:");
	//The frame of a caller is higher on the same stack. The first one that is not belongs to the process that called the
	//	kernel, whose stack can not be trusted.
	uintptr_t uLowest = uStack;
	for(uint uCaller = 0; uCaller < MAX_CALLERS && !(uFrame % sizeof(uintptr_t)) && uFrame >= uLowest && uFrame - uStack < MAX_KERNEL_STACK; uCaller++)
	{
		const uintptr_t *pFrame = (const uintptr_t *)uFrame;
		PrintCodeAddress(pFrame[1]);
		uLowest = uFrame + sizeof(uintptr_t);
		uFrame = pFrame[0];
	}
}

void BSODEx(const char *sFile, const char *sProc, uint ulLine, const char *sText, bool bCallers)
{
    StopInterrupts();
	Smp::StopOthers();
	TextScreen::StopDrawing();
	Consoles::Panic(); //Its console comes to the front, in text mode.
	SerialPort::CloseAll(ALL_PROCESSES); //For the log.

	printf("\n");
	Console->SetColor(WHITE, BLUE);
	Console->HideCursor();

	printf(" A critical kernel level error has occurred. The system has been halted.\n");
    Console->DrawHRule();

	printf("\n\tFile: %s\n\tProc: %s\n\tLine: %u -> %s\n",
		sFile, sProc, ulLine, sText);
	if(bCallers)
	{
		const uintptr_t uFrame = (uintptr_t)__builtin_frame_address(0);
		PrintCallers(uFrame, uFrame);
		printf("\n");
	}
	const uint uRestart = Diagnostics::RestartTime();
	if(uRestart)
	{
		printf("\n\tIt restarts in %u seconds. The log is kept.\n", uRestart);
	}
	SyntheticVideo::ShowAll();
	KernelLog::Crashed();
	if(uRestart)
	{
		Delay(uRestart * 1000);
		Reboot();
	}

	Hang();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
