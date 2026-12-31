////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SYSTEM_H_
#define _API_SYSTEM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The PC, and ending the process.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GetMemoryInfo(SYSMEMORYINFO *pOut); //The memory of the PC, from the kernel.
void GetRandomBytes(void *pOut, uint uBytes); //That nobody can guess, like for keys. For a game, rand() is enough.
bool IsUefi(void); //Has the PC started TightOS with UEFI? Otherwise with a BIOS.
//Of the TightOS that runs: TIGHTOS_VERSION_MAJOR() and TIGHTOS_VERSION_MINOR() of it. The one that the application was built for is TIGHTOS_ABI_MAJOR and
//	TIGHTOS_ABI_MINOR, and it only runs on that one or a newer one.
uint GetSystemVersion(void);
void Reboot(void); //At once, without asking the forms. Does not return.
void ShutDown(bool bRestart); //Returns at once. The forms are asked to close first, and have 15 seconds for it. Turns off, or restarts.
void Abort(const char *sReason); //Terminates the process as crashed, does not return.
extern "C" void Exit(int iExitCode); //Terminates the process, does not return.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
