////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DIAGNOSTICS_H_
#define _API_DIAGNOSTICS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Looking into the system while it runs: the log of the kernel, crashes, threads, memory and hardware. McpServ uses all of it. Every application can do this,
        TightOS does not keep it from anybody.

    What an address is, a function or a line, is in the symbols of the file that it belongs to: see ListModules(), and System\Kernel.sym for the kernel. DebugFile of
        the library Debugger reads those.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Diagnostics {
	//The log of the kernel, KERNELLOG_CURRENT or KERNELLOG_PREVIOUS. Its bytes are counted from the start of the system. Returns how many it wrote to pOut, from
	//	uFrom or the oldest one that is left. pInfo is as the log was before that.
	uint ReadLog(uint uLog, ui64 uFrom, char *pOut, uint uBytes, KERNELLOGINFO *pInfo);

	uint ListCrashes(CRASHINFO *pOut, uint uMaxCount);	//Processes that crashed, the newest first. The kernel remembers MAX_CRASHES.
	void SetCrashRestart(uint uSeconds);				//Restart by itself, this long after an error of the kernel. 0 for never.
	void CrashKernel(const char *sReason);				//The blue screen, for a test. Does not return.

	//These return how many there are, also those that did not fit.
	uint ListThreads(THREADINFO *pOut, uint uMaxCount);	//Of all processes and the kernel.
	uint ListModules(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount);	//The application and its libraries, at most BINARY_MAX_LIBRARIES + 1.
	uint ListPciDevices(PCIINFO *pOut, uint uMaxCount);

	//Where a thread is, and the return addresses of its callers: first in the kernel, then in its process. Returns how many.
	uint TraceThread(uint uThread, ui64 *pOut, uint uMaxCount);

	//Any memory: uSpace is the id of a process, MEMORYSPACE_KERNEL or MEMORYSPACE_DEVICE. Read() returns how many bytes are there. At most DEBUG_MAX_DATA.
	uint ReadMemory(uint uSpace, ui64 uAddress, void *pOut, uint uBytes);
	bool WriteMemory(uint uSpace, ui64 uAddress, const void *pIn, uint uBytes);

	//I/O ports, PCI registers and registers of the CPU: HARDWARE_*. False if there is nothing like that.
	bool ReadHardware(uint uWhat, uint uAddress, ui64 *pOut);
	bool WriteHardware(uint uWhat, uint uAddress, ui64 uValue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
