# Threads

`API/Threads.h`, `API/Mutex.h`, `API/MutexGuard.h` and `API/Event.h`. The threads of a process run at the same time, on every CPU, and
share its memory, files and console.

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

static Mutex gLock;					//These two work as globals.
static uint guTotal;

static int Count(void *pArgument)
{
	const uint uStep = (uint)(uintptr_t)pArgument;
	uint uSum = 0;
	for(uint uNumber = 0; uNumber < 1000000; uNumber += uStep)
	{
		uSum++;
	}
	MutexGuard Guard(&gLock);		//Until the end of the function.
	guTotal += uSum;
	return 0;
}

extern "C" int ApplicationMain(void)
{
	const uint uThreads = GetCpuCount();
	uint *pIds = (uint *)calloc(uThreads, sizeof(uint));
	for(uint uThread = 0; pIds && uThread < uThreads; uThread++)
	{
		CreateThread(Count, (void *)(uintptr_t)(uThread + 1), &pIds[uThread]);
	}
	for(uint uThread = 0; pIds && uThread < uThreads; uThread++)
	{
		int iExitCode;
		if(pIds[uThread])
		{
			WaitThread(pIds[uThread], WAIT_FOREVER, &iExitCode);
		}
	}
	printf("\n%u threads counted %u", uThreads, guTotal);
	free(pIds);
	return 0;
}
```

## Functions

| Function | What it does |
|---|---|
| `bool CreateThread(THREADPROC pProc, void *pArgument, uint *pId, uint uStackSize = THREAD_STACK_SIZE)` | Runs `int Function(void *pArgument)` in a new thread. `false` if there is no memory |
| `uint WaitThread(uint uId, uint uTimeout, int *pExitCode)` | Waits until it has ended, and frees it. `PROCESS_EXITED`, `PROCESS_RUNNING` if the time was up or after Ctrl+C, or `PROCESS_NOT_FOUND` |
| `void ExitThread(int iExitCode)` | Ends this thread, like returning from its function |
| `uint GetThreadId()` | The id of this thread |
| `void SetThreadData(void *pData, void (*pFree)(void *pData) = NULL)`<br>`void *GetThreadData()` | One pointer that this thread has for itself, `NULL` at the start. `WaitThread()` calls `pFree(pData)` when the thread has ended. An application with [Newlib](../Libraries/Newlib.md) can not use it: `errno` is there |
| `ui64 GetThreadCpuTime(void)` | The CPU time that this thread has used, in microseconds |
| `void GetThreadStack(void **ppLowest, uintptr_t *pBytes)` | The addresses that the stack of this thread can use: the lowest one, and how many bytes. That of the first thread grows down to there as it is used |
| `void YieldThread()` | Lets another thread run, if one is ready |
| `uint GetCpuCount()` | How many threads can run at once |
| `uint GetCpuInfo(SYSCPUINFO *pOut, uint uMaxCount)` | Fills a `SYSCPUINFO` for each CPU, and returns how many there are: `uTime` and `uIdleTime` (`ui64`), in milliseconds since the start. The difference between two calls tells how busy it was |
| `bool GetInterruptInfo(uint uIndex, SYSINTERRUPTINFO *pOut)` | Fills a `SYSINTERRUPTINFO`: a kind of interrupt, the CPU that gets it, and how often each CPU got it. False after the last |
| `bool SetInterruptCpu(uint uIrq, uint uCpu)` | That CPU handles the interrupts of a device from now on. False if that is not possible |
| `uint GetCpuFeatures()` | What applications can use: `CPUFEATURE_SSE2`, which every 64-bit processor has. The kernel keeps the SSE registers of every thread |

- The process exits when `ApplicationMain()` returns, or when any thread calls `Exit()`. Wait for your threads first.
- Wait once for each thread. Without that, its stack stays until the process exits.
- A stack is `THREAD_STACK_SIZE`, 64 KB, and at least 4 KB.
- There is no function that ends another thread. Use a variable that it looks at, or an `Event`.
- `malloc()`, `new` and `printf()` work in all threads. An object like a `File` is for one thread at a time.
- Threads do not touch [forms and controls](../Forms/Application.md#long-work).

## Variables of a thread

`thread_local` in C++, `_Thread_local` in C, and `__thread` in both give each thread its own copy of a global variable. This works in applications, not in libraries:

```cpp
static __thread uint guErrors;	//Each thread starts with 0.
```

The register FS holds an address that is different for each thread, and the compiler reads the variables just below it. `CreateThread()` reserves the memory and fills it
in, and calls [`SYS_THREAD_SETBASE`](SystemCalls.md). For the first thread, `SetThreadVariables()` does it before `main()`, so it needs [Newlib](../Libraries/Newlib.md).

## Mutex

Only one thread at a time can hold it.

| Member | What it does |
|---|---|
| `void Lock()` | Waits until it is free, and takes it |
| `bool TryLock()` | Takes it if it is free, otherwise `false` |
| `void Unlock()` | Gives it back. Only the thread that has it |

It is not recursive: a thread that locks it twice waits for itself, forever. `MutexGuard Guard(&Lock)` locks it, and unlocks it at the end of
the block.

## Event

A signal that stays on until it is reset. All threads that wait for it go on.

| Member | What it does |
|---|---|
| `void Set()`<br>`void Reset()` | Turns it on and off |
| `bool IsSet()` | It is on |
| `bool Wait(uint uTimeout = WAIT_FOREVER)` | Waits until it is on. `false` if the time was up, or after Ctrl+C |

A `Mutex` or `Event` that is not global or static starts with what was in its memory. Clear it: `memset(&Lock, 0, sizeof(Lock))`. A member of an
object needs that in the constructor.

## Atomic functions

Each changes a `volatile uint` in one step, and returns what it was:

| Function | What it does |
|---|---|
| `uint AtomicAdd(volatile uint *pValue, uint uAdd)` | Adds |
| `uint AtomicSwap(volatile uint *pValue, uint uValue)` | Sets it |
| `uint AtomicCompareSwap(volatile uint *pValue, uint uExpected, uint uNew)` | Sets it only if it is `uExpected` |

## Variables of a thread

| Function | What it does |
|---|---|
| `void SetThreadVariables(const void *pStart, uint uStartBytes, uint uBytes, uint uAlignment)` | Only for the start of an application that has `thread_local` variables, before anything uses them: how they start, and their size with those that start as zeros. Every thread gets a copy, this one at once. The start of an application does it by itself, see `link.ld` |

## Suspending threads

For a garbage collector, or whatever else has to look at what other threads have while they stand still.

```cpp
bool SuspendThread(uint uId);
bool ResumeThread(uint uId);
bool GetThreadRegisters(uint uId, DEBUGREGISTERS *pOut);
```

| Function | What it does |
|---|---|
| `SuspendThread()` | Stops another thread of the application. Returns once it runs none of its own code. `false` if there is no such thread, it is the caller, or the caller is being suspended itself |
| `ResumeThread()` | Lets it go on. A thread that was suspended twice needs this twice. `false` if it was not suspended |
| `GetThreadRegisters()` | The registers of a suspended thread. `uGeneral` is rax, rdx, rcx, rbx, rsi, rdi, rbp, rsp and r8 to r15, `uAddress` is rip. `false` if it is not suspended |

- A thread is never stopped inside the kernel: a system call that it is in finishes, and can still write to memory of the application, then the thread
  waits before it returns.
- It can hold a lock, also that of the heap. While another thread is suspended, do not allocate, free or print, or do anything else that can need one of
  its locks.
- A function can use the 128 bytes below its stack pointer (rsp), so a garbage collector looks at the stack from `rsp - 128`.
- For a thread inside a system call, the registers are those it made the call with. Its `Xmm` values can be old: a call is a function call, so the
  compiler keeps nothing in them.
- The application can end while threads are suspended.

`suspendtest` tests them.
