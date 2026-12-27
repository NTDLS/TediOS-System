////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DIAGNOSTICS_H_
#define _DIAGNOSTICS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    For looking into the system while it runs, from a process: memory, threads, crashes and hardware. See the system calls from SYS_LOG_READ on, and
        "Documentation/Kernel/Diagnostics.md".

    All of it is for any process. TediOS protects processes from the mistakes of others, and not from somebody who wants to look.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct regs;

namespace Diagnostics {
	//For the current process, which ends because of an error. r is what CrashProcess() got.
	void ProcessCrashed(const char *sReason, const struct regs *r, uintptr_t uFaultAddress);
	uint ListCrashes(CRASHINFO *pOut, uint uMaxCount);

	void SetRestart(uint uSeconds);		//After the blue screen, see SYS_CRASH_SETRESTART.
	uint RestartTime(void);

	uint Trace(uint uThread, ui64 *pOut, uint uMaxCount);
	uint ListModules(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount);

	//pOut and pIn must be memory of the kernel. uSpace is a process or MEMORYSPACE_*.
	uint Read(uint uSpace, uintptr_t uAddress, void *pOut, uint uBytes);
	bool Write(uint uSpace, uintptr_t uAddress, const void *pIn, uint uBytes);

	uint ListPci(PCIINFO *pOut, uint uMaxCount);
	bool ReadHardware(uint uWhat, uint uAddress, ui64 *pOut);
	bool WriteHardware(uint uWhat, uint uAddress, ui64 uValue);
	//For the exceptions of the kernel: a CPU that does not have an MSR refuses the instruction. True if it was that, and the kernel goes on.
	bool HandleFault(struct regs *r);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
