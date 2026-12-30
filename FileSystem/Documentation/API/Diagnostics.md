# Looking into the system

`API/Diagnostics.h`. `Diagnostics` has what is needed to find out what the system does, while it runs: the log of the kernel, crashes, every thread, memory and hardware.
[`mcpserv`](../Guide/McpServ.md) is made with it.

Every application can use all of it, for every process and the kernel. How the kernel does it is in [Diagnostics](../Kernel/Diagnostics.md).

## Example

It displays the processes that have crashed, and what the threads of the kernel wait for:

```cpp
#include "Common/STDLib.H"
#include "Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	CRASHINFO *pCrashes = (CRASHINFO *)malloc(MAX_CRASHES * sizeof(CRASHINFO));	//Too much for the stack.
	if(!pCrashes)
	{
		return 1;
	}
	const uint uCrashes = Diagnostics::ListCrashes(pCrashes, MAX_CRASHES);
	for(uint iCrash = 0; iCrash < uCrashes; iCrash++)
	{
		printf("%s: %s at %llX\n", pCrashes[iCrash].sPath, pCrashes[iCrash].sReason, pCrashes[iCrash].Registers.uAddress);
	}
	free(pCrashes);

	THREADINFO Threads[100];
	uint uThreads = Diagnostics::ListThreads(Threads, 100);
	uThreads = (uThreads < 100) ? uThreads : 100;	//It also counts those that did not fit.
	for(uint iThread = 0; iThread < uThreads; iThread++)
	{
		if(!Threads[iThread].uProcess && Threads[iThread].uState == THREADSTATE_WAITING)
		{
			printf("%u %s waits for %llX\n", Threads[iThread].uId, Threads[iThread].sName, Threads[iThread].uQueue);
		}
	}
	return 0;
}
```

## Members

All of them are in the namespace `Diagnostics`.

| Member | What it does |
|---|---|
| `uint ReadLog(uint uLog, ui64 uFrom, char *pOut, uint uBytes, KERNELLOGINFO *pInfo)` | The log of the kernel: `KERNELLOG_CURRENT`, or `KERNELLOG_PREVIOUS` for the time before the last restart. Its bytes are counted from the start of the system. Starts at `uFrom`, or at the oldest one that is left. Returns how many it wrote to `pOut`. `pInfo` is as the log was before that |
| `uint ListCrashes(CRASHINFO *pOut, uint uMaxCount)` | The processes that crashed, the newest first, also when they are gone. Returns how many there are, at most `MAX_CRASHES` |
| `void SetCrashRestart(uint uSeconds)` | After an error of the kernel, restart by itself after this time. 0 stays at the blue screen, as at the start of the system |
| `void CrashKernel(const char *sReason)` | The blue screen, for a test. Does not return |
| `uint ListThreads(THREADINFO *pOut, uint uMaxCount)` | All threads of the processes and the kernel. Returns how many there are, also those that did not fit |
| `uint ListModules(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount)` | The application and then its libraries, with their places in the memory, see [Debugging](Debugging.md). At most `BINARY_MAX_LIBRARIES + 1` |
| `uint ListPciDevices(PCIINFO *pOut, uint uMaxCount)` | All PCI devices, also those without a driver. Returns how many there are |
| `uint TraceThread(uint uThread, ui64 *pOut, uint uMaxCount)` | Where a thread is, then the return addresses of its callers: first in the kernel, then in its process. The thread is not stopped |
| `uint ReadMemory(uint uSpace, ui64 uAddress, void *pOut, uint uBytes)` | Returns how many bytes there are, less when not all of it exists. At most `DEBUG_MAX_DATA` (64 KB) |
| `bool WriteMemory(uint uSpace, ui64 uAddress, const void *pIn, uint uBytes)` | Also code. A mistake in the kernel stops the system |
| `bool ReadHardware(uint uWhat, uint uAddress, ui64 *pOut)`<br>`bool WriteHardware(uint uWhat, uint uAddress, ui64 uValue)` | One register, `uWhat` is a `HARDWARE_*`. `false` when there is nothing like that |

`uSpace` is the id of a process, or:

| Constant | Value | Meaning |
|---|---|---|
| `MEMORYSPACE_KERNEL` | 0 | The kernel, which has all physical memory at its own address |
| `MEMORYSPACE_DEVICE` | 0xFFFFFFFF | The registers of a device, at their physical address: one of `uBars`. It moves 1, 2 or 4 bytes at a time, as many as the address and the rest can be divided by, and 8 when it is exactly those |

| `uWhat` | Value | `uAddress` |
|---|---|---|
| `HARDWARE_PORT8`<br>`HARDWARE_PORT16`<br>`HARDWARE_PORT32` | 1, 2, 3 | An I/O port |
| `HARDWARE_PCI` | 4 | `HARDWARE_PCI_ADDRESS(uBus, uDevice, uFunction, uOffset)`: a register of 32 bits |
| `HARDWARE_MSR` | 5 | A register of the CPU that the call runs on. `false` if it does not have that one |
| `HARDWARE_CONTROL` | 6 | 0, 2, 3 or 4 for CR0, CR2, CR3 or CR4. Only to read |

An address is a number. Its name is in the symbols of the file that it belongs to: [`DebugFile`](../Libraries/Debugger.md#debugfile) reads those, also of `System\Kernel.sym`.

## Structures

| Member of `KERNELLOGINFO` | Meaning |
|---|---|
| `ui64 uFirst` | The oldest byte that is left |
| `ui64 uEnd` | After the last one: `uFrom` for what is new after this. 0 if there is no such log |
| `bool bCrashed` | It ends with an error of the kernel |

| Member of `CRASHINFO` | Meaning |
|---|---|
| `uint uProcess`<br>`uint uThread` | Their ids |
| `ui64 uTime` | `GetTickCount64()` |
| `char sPath[PROCESSINFO_PATH]`<br>`char sReason[DEBUG_MAX_REASON]` | The application, and why |
| `bool bMemory`<br>`bool bWrite`<br>`ui64 uMemory` | It tried to use memory at `uMemory`, and that was to write |
| `DEBUGREGISTERS Registers` | Without those of the FPU |
| `uint uFrames`<br>`CRASHFRAME Frames[MAX_CRASH_FRAMES]` | Where it was, then its callers. Up to 24 |

| Member of `CRASHFRAME` | Meaning |
|---|---|
| `ui64 uAddress` | In the memory of the process |
| `ui64 uOffset` | In the file: an address of its symbols |
| `char sModule[LIBRARY_NAME_SIZE]` | The library, empty for the application |

| Member of `THREADINFO` | Meaning |
|---|---|
| `uint uId`<br>`uint uProcess`<br>`char sName[24]` | `uProcess` is 0 for the kernel |
| `uint uState` | `THREADSTATE_READY` (1) waits for a CPU, `THREADSTATE_RUNNING` (2), `THREADSTATE_WAITING` (3), `THREADSTATE_ENDED` (4). `THREADSTATE` is the `enum` |
| `uint uCpu`<br>`ui64 uCpuTime` | The CPU that runs it or ran it last, and how long it ran, in milliseconds |
| `uint uSysCall` | The `SYS_*` that it is in, `SYSCALL_INVALID` for none |
| `uint uMutexes` | How many mutexes of the kernel it has now |
| `ui64 uQueue`<br>`uint uGeneration` | The address of what it waits for in the kernel, and how often that was woken. `uQueue` is 0 if it does not wait |
| `bool bInterruptible` | Ctrl+C ends the wait |
| `bool bTimed`<br>`int iTimeLeft` | The wait ends by itself, in this many milliseconds |

| Member of `PCIINFO` | Meaning |
|---|---|
| `byte uBus`<br>`byte uDevice`<br>`byte uFunction` | Its place |
| `ushort uVendor`<br>`ushort uDeviceId` | What it is: a driver looks for these |
| `byte uClass`<br>`byte uSubClass`<br>`byte uInterface`<br>`byte uRevision` | Its kind, like 2 for the network |
| `byte uInterrupt` | The IRQ that the BIOS assigned, 0xFF if none |
| `uint uBars[6]` | Where its registers are, as it has them: with the flags in the lowest bits |

`HARDWAREKIND` is the `enum` of `HARDWARE_*`. The system calls are in [SystemCalls.md](SystemCalls.md#looking-into-the-system).
