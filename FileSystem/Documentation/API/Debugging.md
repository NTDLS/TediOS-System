# Debugging

`API/ProcessDebugger.h`. `ProcessDebugger` stops another process, looks at its memory and registers, and lets it go on. The debugger of
[Visual Dev](../Guide/VisualDev.md#debugging) is made with it.

It knows nothing about source: only addresses. The library [Debugger](../Libraries/Debugger.md) finds the lines and variables. To look at a process without stopping it, use
[Diagnostics](Diagnostics.md).

## Example

It prints the addresses of the first 20 steps of an application, and lets it go on:

```cpp
#include "Common/STDLib.H"
#include "Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	char sPath[APPLICATION_MAX_PATH];
	uint uId;
	ProcessDebugger Target;
	if(!FindSystemFile("Apps\\Utility\\IPConfig.bxe", sPath) || !Target.Expect(sPath) || StartApplication(sPath, "", &uId) != PROCESS_EXITED)
	{
		return 1;
	}
	DEBUGEVENT Event;
	uint uSteps = 0;
	while(Target.Wait(WAIT_FOREVER, &Event) && Event.uType != DEBUGEVENT_EXITED)
	{
		printf("%llX %s\n", Event.uAddress, Event.sReason);
		if(!((uSteps++ < 20) ? Target.Step(Event.uThread) : Target.Continue()))
		{
			break;
		}
	}
	return 0;
}
```

## Members

| Member | What it does |
|---|---|
| `bool Expect(const char *sPath)` | Debugs the next process with this file. `sPath` is complete. `false` if 16 are debugged already |
| `bool Attach(uint uProcess)` | Debugs a process that runs already, by its id. It goes on until `Break()` or a breakpoint, and there is no `DEBUGEVENT_STARTED`. `false` if there is none, or something debugs it already |
| `bool Wait(uint uTimeout, DEBUGEVENT *pOut)` | The next thing that happens. `false` if the time was up. All threads of the process are stopped after it |
| `bool Continue()` | All threads go on |
| `bool Step(uint uThread, ui64 uFrom = 0, ui64 uTo = 0, bool bOnly = false)` | One instruction of this thread. With a range: until it is outside of it, so that a line with a loop is one step. `bOnly`: the other threads stay stopped |
| `bool Break()` | Stops it. `false` if it is stopped already |
| `void End(bool bTerminate = true)` | Ends the process, or lets it go on by itself. Remove the breakpoints first then |
| `bool IsOpen() const` | Between `Expect()` or `Attach()` and `End()`, or the end of the process |
| `uint Read(ui64 uAddress, void *pOut, uint uBytes)` | Returns how many bytes there are. Memory that the process does not have is no error |
| `bool Write(ui64 uAddress, const void *pIn, uint uBytes)` | Also to code, and to values that can not be changed otherwise |
| `bool GetRegisters(uint uThread, DEBUGREGISTERS *pOut)`<br>`bool SetRegisters(uint uThread, const DEBUGREGISTERS *pIn)` | Those of the FPU can only be read, and none can be changed before the first instruction of a thread |
| `uint ListThreads(DEBUGTHREAD *pOut, uint uMaxCount)` | The newest first |
| `uint ListModules(DEBUGMODULE *pOut, uint uMaxCount)` | The application, and then its libraries, with the place of each in the memory |

The process can be started in any way after `Expect()`: with `StartApplication()`, with [`PipedProcess`](Applications.md), or by another application that this one has started, like `Cmd`.
**It is terminated when the process that debugs it exits**, but not after `Attach()`: then it goes on.

## What happens

`DEBUGEVENT::uType`. `uThread` is the thread that it happened to, and `uAddress` where it is.

| Type | When |
|---|---|
| `DEBUGEVENT_STARTED` | It is loaded with its libraries, and has not executed anything yet. Set breakpoints now |
| `DEBUGEVENT_BREAKPOINT` | An `int 3` at `uAddress`. `rip` is behind it |
| `DEBUGEVENT_STEP` | The step is done. `uPrevious` is the address of its last instruction: that says whether it was a call or a return |
| `DEBUGEVENT_CRASH` | It has done something wrong, or has called `Abort()`: `sReason`. With `bMemory` it was an access to `uMemory`, with `bWrite` to write there. It is terminated when it continues |
| `DEBUGEVENT_BREAK` | `Break()`. A thread that waits in the kernel stays there: `DEBUGTHREAD::bInSystemCall`, with the registers of the system call |
| `DEBUGEVENT_EXITED` | `uResult` is one of `PROCESSRESULT`, with `iExitCode`. The object is closed |

## Breakpoints

A breakpoint is the byte 0xCC, `int 3`, instead of the first byte of an instruction. Applications share the memory of their code: the first `Write()` to a page gives the process a
copy of its own, so others that run the same file do not stop.

To go on after one: write the original byte back, set `uAddress` of the registers back by 1, make one `Step()` with `bOnly`, and write the 0xCC again. The other threads can not
run over the place in the meantime.
