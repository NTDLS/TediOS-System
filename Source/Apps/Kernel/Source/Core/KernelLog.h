////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _KERNELLOG_H_
#define _KERNELLOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The log of the kernel in memory, for SYS_LOG_READ: the same text as on COM1, but it is also there without a serial port. SerialPort.cpp writes it.

    The memory of a PC usually keeps what is in it when it restarts without being turned off. So the log is at the same place each time, and the one of
        the time before is copied first. That is how to find out why the kernel has stopped, when the blue screen is not there any more.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.H"
#include "../../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KERNELLOG_SIZE			(256u * 1024)	//Must be a power of 2.
#define KERNELLOG_MEMORY		(KERNELLOG_SIZE + 4096u)	//With what it knows about itself.

namespace KernelLog {
	//Once there is memory: pMemory is KERNELLOG_MEMORY bytes at a place that is the same after a restart, or NULL. Until then, a small buffer has the log.
	void UseMemory(void *pMemory);
	void Add(char c);						//From everywhere, also on the blue screen.
	uint Read(uint uLog, ui64 uFrom, char *pOut, uint uBytes);	//pOut must be memory of the kernel.
	bool GetInfo(uint uLog, KERNELLOGINFO *pOut);
	void Crashed(void);						//It ends with an error of the kernel.
	void Keep(void);						//Before a restart: what is still in the cache of the CPU goes to the memory.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
