////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DIAGNOSTICS_CPP_
#define _API_DIAGNOSTICS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Diagnostics.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Diagnostics.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Diagnostics::ReadLog(uint uLog, ui64 uFrom, char *pOut, uint uBytes, KERNELLOGINFO *pInfo)
{
	return SysCall(SYS_LOG_READ, uLog, uFrom, (uintptr_t)pOut, uBytes, (uintptr_t)pInfo);
}

uint Diagnostics::ListCrashes(CRASHINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_CRASH_LIST, (uintptr_t)pOut, uMaxCount);
}

void Diagnostics::SetCrashRestart(uint uSeconds)
{
	SysCall(SYS_CRASH_SETRESTART, uSeconds);
}

void Diagnostics::CrashKernel(const char *sReason)
{
	SysCall(SYS_CRASH_KERNEL, (uintptr_t)sReason);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Diagnostics::ListThreads(THREADINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_THREAD_LIST, (uintptr_t)pOut, uMaxCount);
}

uint Diagnostics::ListModules(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount)
{
	return SysCall(SYS_MODULE_LIST, uProcess, (uintptr_t)pOut, uMaxCount);
}

uint Diagnostics::ListPciDevices(PCIINFO *pOut, uint uMaxCount)
{
	return SysCall(SYS_PCI_LIST, (uintptr_t)pOut, uMaxCount);
}

uint Diagnostics::TraceThread(uint uThread, ui64 *pOut, uint uMaxCount)
{
	return SysCall(SYS_THREAD_TRACE, uThread, (uintptr_t)pOut, uMaxCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Diagnostics::ReadMemory(uint uSpace, ui64 uAddress, void *pOut, uint uBytes)
{
	return SysCall(SYS_MEMORY_READ, uSpace, uAddress, (uintptr_t)pOut, uBytes);
}

bool Diagnostics::WriteMemory(uint uSpace, ui64 uAddress, const void *pIn, uint uBytes)
{
	return SysCall(SYS_MEMORY_WRITE, uSpace, uAddress, (uintptr_t)pIn, uBytes) != 0;
}

bool Diagnostics::ReadHardware(uint uWhat, uint uAddress, ui64 *pOut)
{
	return SysCall(SYS_HARDWARE_READ, uWhat, uAddress, (uintptr_t)pOut) != 0;
}

bool Diagnostics::WriteHardware(uint uWhat, uint uAddress, ui64 uValue)
{
	return SysCall(SYS_HARDWARE_WRITE, uWhat, uAddress, uValue) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
